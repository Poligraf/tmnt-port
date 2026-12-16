/**
 *    Name:        video.c
 *    Description: TMNT's video: the K052109's three tile layers, the K051960's sprites and the palette, drawn
 *                 from the board's memories as the board shows them
 *    Version:     0.1.0
 *    Created:     29-10-2026
 *    Modified:    29-10-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 *    Behavior follows MAME 0.289 pixel for pixel: konami/tmnt.cpp's screen update (Nicola Salmoria), the
 *    K052109's and the K051960's (konami/k052109.cpp, konami/k051960.cpp), and what they use of emu/tilemap.cpp
 *    and emu/drawgfx.cpp (Aaron Giles) and of the palette (util/palette.cpp). tools/core/konami/reference
 *    builds those files into kref, and kref --video-check compares its frames with these. MAME's terms are in
 *    tools/core/konami/reference/mame/LICENSE.
 *
 *    How a frame is made, in a 384 x 264 bitmap of palette pens (lines 16-239 and columns 0-319 shown): layer B
 *    with all its pixels, then the sprites when the priority's bit 0 is set, layer A without its pen 0, the
 *    sprites if they were not drawn yet, and the fixed layer without its pen 0. A layer is a 512 x 256 map of
 *    8 x 8 tiles; the screen's pixel shows the map's pixel its scroll gives (one for the layer, or one a row,
 *    a column, or both, as the K052109's scroll control register says), all of it turned round when the
 *    screen is flipped. A sprite is 1 to 8 x 8 cells of 16 x 16 pixels; its pen 15 shades what is under it
 *    when it casts a shadow. The pens become colours through the palette RAM (xBGR 555), and a shaded pen
 *    takes 0.75 of its colour.
 */
#include "tmnt/video.h"

#include "game/data.h"
#include "tmnt/machine.h"

#ifdef __ARM_NEON
#include <arm_neon.h>
#endif
#include <string.h>

#define BITMAP_LEFT     TMNT_VIDEO_MAX_LEFT    /* the screen's first column in the bitmap: room for WIDE's left side */
#define BITMAP_WIDTH    (BITMAP_LEFT + TMNT_VIDEO_WIDTH + TMNT_VIDEO_MAX_MORE)
#define BITMAP_HEIGHT   264
#define CLIP_LEFT       0
#define CLIP_RIGHT      319
#define CLIP_TOP        16
#define CLIP_BOTTOM     239
#define MAP_WIDTH       512
#define MAP_HEIGHT      256
#define PENS            1024            /* the palette's; the shaded ones follow them */
#define TILES           (GAME_TILES_SIZE / 32)
#define SPRITES         (GAME_SPRITES_SIZE / 128)
#define SHADOW_FACTOR   0.75f           /* tmnt.cpp's video_start */
/* tilemap.cpp's flip sums: the visible area's x0 + x1 + 1 and y0 + y1 + 1 */
#define X_EXTENT        (CLIP_RIGHT + CLIP_LEFT + 1)
#define Y_EXTENT        (CLIP_BOTTOM + CLIP_TOP + 1)

/* the K052109's RAM: colour (attribute), then code for the fixed layer, A and B, its registers among them */
#define COLOUR_RAM      0x0000
#define CODE_RAM        0x2000
#define CODE_RAM_2      0x4000
#define SCROLL_Y        0x1800
#define SCROLL_X        0x1A00
#define REG_ADDRESS_MAP 0x1C00
#define REG_SCROLL      0x1C80
#define REG_FLIP        0x1E80

typedef struct
{
	int dx;                         /* set_scrolldx (the same flipped) */
	int rows, cols;                 /* its scroll: one, a row, a column... (set_scroll_rows, set_scroll_cols) */
	int rowscroll[MAP_HEIGHT];
	int colscroll[MAP_WIDTH / 8];
} layer;

static const int k_colour_base[3] = { 0, 32, 40 };     /* tmnt.cpp's layer_colorbase */
static const int k_sprite_colour_base = 16;

static layer g_layers[3];
static uint8_t g_sprite_buffer[TMNT_SPRITE_RAM_SIZE];  /* the K051960's DMA copy */
static uint16_t g_bitmap[BITMAP_HEIGHT * BITMAP_WIDTH];
static int g_left, g_right, g_left_next, g_right_next;    /* WIDE: the columns drawn more at each side */
static int g_first[3] = { -0x10000, -0x10000, -0x10000 }, g_last[3] = { 0x10000, 0x10000, 0x10000 };
static int g_first_next[3] = { -0x10000, -0x10000, -0x10000 }, g_last_next[3] = { 0x10000, 0x10000, 0x10000 };
                                        /* WIDE: the maps' ends on the screen (the fixed layer's never set) */
#define BLACK_PEN       0xFFFFu         /* (WIDE: past a map's end on layer B) */
static uint32_t g_wide[TMNT_VIDEO_MAX_WIDTH * TMNT_VIDEO_HEIGHT];
static int g_wide_width = TMNT_VIDEO_WIDTH;
static int g_wide_left;    /* (g_left when g_wide was drawn) */
static int g_band_dx, g_band_rows, g_band_dx_next, g_band_rows_next;    /* WIDE: the fixed layer's top rows moved */

uint8_t *tmnt_video_tiles_shown = NULL;
uint8_t *tmnt_video_sprites_shown = NULL;
uint8_t *tmnt_video_tile_palettes = NULL;
uint8_t *tmnt_video_sprite_palettes = NULL;

void tmnt_video_reset(void)
{
	memset(g_layers, 0, sizeof(g_layers));
	g_layers[0].dx = -96;
	g_layers[1].dx = -90;
	g_layers[2].dx = -90;
	for (int index = 0; index < 3; index++)
		g_layers[index].rows = g_layers[index].cols = 1;
	memset(g_sprite_buffer, 0, sizeof(g_sprite_buffer));
}

/* k052109.cpp's update_scroll, for layers A and B */
void tmnt_video_vblank_end(void)
{
	static const int rows_table[4] = { 1, 1, 32, 256 };
	const uint8_t *ram = tmnt_board.tile_ram;

	for (int map = 0; map < 2; map++)
	{
		const int control = (ram[REG_SCROLL] >> (map * 3)) & 7;
		const int rows = rows_table[control & 3];
		const int cols = (control & 4) ? 64 : 1;
		const uint8_t *scroll_y = &ram[SCROLL_Y | (map ? 0x2000 : 0)];
		const uint8_t *scroll_x = &ram[SCROLL_X | (map ? 0x2000 : 0)];
		layer *target = &g_layers[map + 1];

		if (rows == 1 && cols == 1)
		{
			target->rows = target->cols = 1;
			target->rowscroll[0] = scroll_x[0] + 256 * scroll_x[1];
			target->colscroll[0] = scroll_y[12];
		}
		else if (cols == 1)
		{
			const int y = scroll_y[12];
			const int mask = rows == 256 ? 0xFF : 0xF8;

			target->rows = 256;
			target->cols = 1;
			target->colscroll[0] = y;
			for (int offset = 0; offset < 256; offset++)
				target->rowscroll[(offset + y) & 0xFF] = scroll_x[2 * (offset & mask)] + 256 * scroll_x[2 * (offset & mask) + 1];
		}
		else if (rows == 1)
		{
			const int x = scroll_x[0] + 256 * scroll_x[1];

			target->rows = 1;
			target->cols = 64;
			target->rowscroll[0] = x;
			for (int offset = 0; offset < 64; offset++)
				target->colscroll[(offset + x / 8) & 0x3F] = scroll_y[offset];
		}
		else
		{
			const int step = rows == 256 ? 2 : 16;

			target->rows = rows;
			target->cols = 64;
			for (int offset = 0; offset < rows; offset++)
				target->rowscroll[offset] = scroll_x[step * offset] + 256 * scroll_x[step * offset + 1];
			for (int offset = 0; offset < 64; offset++)
				target->colscroll[offset] = scroll_y[offset];
		}
	}
}

/* tilemap.cpp's effective_rowscroll and effective_colscroll: where the map's pixmap starts on the screen */
static int effective_rowscroll(const layer *map, int index, bool flipped)
{
	int value;

	if (flipped)
		index = map->rows - 1 - index;
	value = flipped ? X_EXTENT - MAP_WIDTH - (map->dx - map->rowscroll[index]) : map->dx - map->rowscroll[index];
	return value < 0 ? MAP_WIDTH - (-value) % MAP_WIDTH : value % MAP_WIDTH;
}

static int effective_colscroll(const layer *map, int index, bool flipped)
{
	int value;

	if (flipped)
		index = map->cols - 1 - index;
	value = flipped ? Y_EXTENT - MAP_HEIGHT - (0 - map->colscroll[index]) : 0 - map->colscroll[index];
	return value < 0 ? MAP_HEIGHT - (-value) % MAP_HEIGHT : value % MAP_HEIGHT;
}

static int wrap(int value, int size)
{
	value %= size;
	return value < 0 ? value + size : value;
}

/* The tile row a map pixel (0-511, 0-255) is in, all that its pen depends on but its column: the tile's colour and
   code, and the row's four bytes (k052109.cpp's get_tile_info, tmnt.cpp's callback). The 8 pixels of a tile's row
   share it, so draw_layer reads it once for them (the same pens, a third of the time on a Cortex-A7) */
typedef struct
{
	uint32_t pens;    /* the row's 8 pens, four bits each: the pen at column c is (pens >> 4 * (7 - c)) & 15 */
	int colour, tile;
} tile_row;

/* The four bit planes' bytes of an 8 pixel row as 8 pens in a word: each plane's bits spread to every fourth bit,
   the planes side by side (the first plane's the pens' bit 0) */
static uint32_t spread_bits(uint32_t byte)
{
	byte = (byte | (byte << 12)) & 0x000F000Fu;
	byte = (byte | (byte << 6)) & 0x03030303u;
	return (byte | (byte << 3)) & 0x11111111u;
}

static uint32_t row_pens(const uint8_t *data)
{
	return spread_bits(data[0]) | spread_bits(data[1]) << 1 | spread_bits(data[2]) << 2 | spread_bits(data[3]) << 3;
}

/* Whether a whole tile row is drawn with NEON (on an ARM that has it; off: the same pixels by scalar code) */
static bool g_neon = true;

void tmnt_video_set_neon(bool on)
{
	g_neon = on;
}

#ifdef __ARM_NEON
/* A tile row's 8 pens (row_pens' word) as 8 16-bit values, column 0 first: the word's bytes turned round, each split
   into its two nibbles, the nibbles widened */
static inline uint16x8_t neon_pens(uint32_t pens)
{
	const uint8x8_t bytes = vrev32_u8(vreinterpret_u8_u32(vdup_n_u32(pens)));
	const uint8x8_t high = vshr_n_u8(bytes, 4), low = vand_u8(bytes, vdup_n_u8(15));

	return vmovl_u8(vzip_u8(high, low).val[0]);
}
#endif

static void tile_row_at(int map, int x, int y, tile_row *into)
{
	const uint8_t *ram = tmnt_board.tile_ram;
	const int index = (y >> 3) * 64 + (x >> 3);
	int attribute = ram[COLOUR_RAM + map * 0x800 + index];
	int code = ram[CODE_RAM + map * 0x800 + index] + 256 * ram[CODE_RAM_2 + map * 0x800 + index];
	int bank = tmnt_board.char_rom_bank[(attribute & 0x0C) >> 2];
	int row = y & 7;

	if (!(ram[REG_ADDRESS_MAP] & 0x40))
		attribute = (attribute & 0xF3) | ((bank & 3) << 2);
	bank >>= 2;
	if ((attribute & 0x02) && (ram[REG_FLIP] & 0x04))
		row = 7 - row;
	code |= ((attribute & 0x03) << 8) | ((attribute & 0x10) << 6) | ((attribute & 0x0C) << 9) | (bank << 13);
	into->colour = k_colour_base[map] + ((attribute & 0xE0) >> 5);
	into->tile = code % TILES;
	into->pens = row_pens(&game_tiles[(size_t)into->tile * 32u + (size_t)row * 4u]);
}

/* The pen at a column (0-7) of a tile row */
static int tile_pen(const tile_row *row, int column)
{
	return (int)((row->pens >> (4 * (7 - column))) & 15u);
}

/* What draw_layer works out once for a layer: how its scroll goes (k052109's tile_blitter takes the scroll of both
   rows and columns; else tilemap.cpp, which treats a scroll whose rows, or columns, are all the same as one) */
typedef struct
{
	const layer *scroll;
	bool flipped, mixed;
	int rows, cols;    /* (1 where all the same) */
	int rowscroll[MAP_HEIGHT], colscroll[MAP_WIDTH / 8];
} layer_view;

/* The map's pixel (0-511, 0-255) the screen's column 'source_x' of line y shows, turned round when flipped */
static void locate(const layer_view *view, int y, int source_x, int *map_x, int *map_y)
{
	const layer *scroll = view->scroll;
	int px, py;

	if (view->mixed)
	{
		const int band = y / (MAP_HEIGHT / scroll->rows);
		int start_x = scroll->rowscroll[view->flipped ? scroll->rows - 1 - band : band] & ~7;

		px = wrap(source_x - view->rowscroll[band], MAP_WIDTH);
		if (!view->flipped)
			start_x = -start_x;
		py = wrap(y - view->colscroll[((start_x + (px & ~7)) >> 3) & 0x3F], MAP_HEIGHT);
	}
	else if (view->rows == 1 && view->cols == 1)
	{
		px = wrap(source_x - view->rowscroll[0], MAP_WIDTH);
		py = wrap(y - view->colscroll[0], MAP_HEIGHT);
	}
	else if (view->cols == 1)
	{
		py = wrap(y - view->colscroll[0], MAP_HEIGHT);
		px = wrap(source_x - view->rowscroll[py / (MAP_HEIGHT / view->rows)], MAP_WIDTH);
	}
	else
	{
		px = wrap(source_x - view->rowscroll[0], MAP_WIDTH);
		py = wrap(y - view->colscroll[px / (MAP_WIDTH / view->cols)], MAP_HEIGHT);
	}
	if (view->flipped)
	{
		px = MAP_WIDTH - 1 - px;
		py = MAP_HEIGHT - 1 - py;
	}
	*map_x = px;
	*map_y = py;
}

/* k052109's tilemap_draw: the map 'map' over the bitmap, all its pixels or only those that are not pen 0 */
static void draw_layer(int map, bool opaque)
{
	layer_view view;
	bool same_rows = true, same_cols = true;
	tile_row row_cache = { 0, 0, 0 };
	int cached = -1;    /* (the tile row in row_cache: py * 64 + px / 8) */
	const int first = g_first[map], last = g_last[map];
	const int x_start = CLIP_LEFT - g_left, x_end = CLIP_RIGHT + g_right;

	view.scroll = &g_layers[map];
	view.flipped = (tmnt_board.tile_ram[REG_FLIP] & 0x01) != 0;
	for (int index = 0; index < view.scroll->rows; index++)
	{
		view.rowscroll[index] = effective_rowscroll(view.scroll, index, view.flipped);
		same_rows = same_rows && view.rowscroll[index] == view.rowscroll[0];
	}
	for (int index = 0; index < view.scroll->cols; index++)
	{
		view.colscroll[index] = effective_colscroll(view.scroll, index, view.flipped);
		same_cols = same_cols && view.colscroll[index] == view.colscroll[0];
	}
	view.mixed = view.scroll->rows > 1 && view.scroll->cols > 1;
	view.rows = same_rows ? 1 : view.scroll->rows;
	view.cols = same_cols ? 1 : view.scroll->cols;

	/* A line's pixels go a tile row's width at a time (8 pixels, in the map's order: forward, or back when flipped)
	   when no pixel is left out: no band of WIDE's, and the layer's window covers the columns drawn. Each tile
	   row's tile is read once, as are the line's scroll (the same for all of it but its columns' scroll, which
	   changes by tiles, which 'locate' works out at each) */
	if (!(map == 0 && g_band_rows > 0) && first <= x_start && last >= x_end)
	{
		const int step = view.flipped ? -1 : 1;

		for (int y = CLIP_TOP; y <= CLIP_BOTTOM; y++)
		{
			uint16_t *line = &g_bitmap[y * BITMAP_WIDTH + BITMAP_LEFT];

			for (int x = x_start; x <= x_end;)
			{
				int px, py, column, count;

				locate(&view, y, x, &px, &py);
				column = px & 7;
				count = view.flipped ? column + 1 : 8 - column;
				if (count > x_end - x + 1)
					count = x_end - x + 1;
				if (py * 64 + (px >> 3) != cached)
				{
					cached = py * 64 + (px >> 3);
					tile_row_at(map, px, py, &row_cache);
				}
				if (!tmnt_video_tiles_shown)
				{
					/* (the game's own: no table of the tiles shown to fill. A row of pen 0 leaves a layer without its pen
					   0 as it is; the pens otherwise go to the bitmap without a branch each) */
					uint16_t *pixel = &line[x];
					const uint16_t base = (uint16_t)(row_cache.colour * 16);
					int shift = 4 * (7 - column);

#ifdef __ARM_NEON
					if (g_neon && count == 8 && (opaque || row_cache.pens))
					{
						/* (a whole tile row: its 8 pixels at once, the pens turned round where flipped) */
						uint16x8_t pens = neon_pens(row_cache.pens);
						const uint16x8_t coloured = vaddq_u16(pens, vdupq_n_u16(base));

						if (view.flipped)
						{
							pens = vrev64q_u16(pens);
							pens = vcombine_u16(vget_high_u16(pens), vget_low_u16(pens));
							vst1q_u16(pixel, opaque ? vaddq_u16(pens, vdupq_n_u16(base))
								: vbslq_u16(vceqq_u16(pens, vdupq_n_u16(0)), vld1q_u16(pixel), vaddq_u16(pens, vdupq_n_u16(base))));
						}
						else
							vst1q_u16(pixel, opaque ? coloured
								: vbslq_u16(vceqq_u16(pens, vdupq_n_u16(0)), vld1q_u16(pixel), coloured));
						x += count;
						continue;
					}
#endif
					if (opaque)
						for (int index = 0; index < count; index++, shift -= 4 * step)
							pixel[index] = (uint16_t)(base + ((row_cache.pens >> shift) & 15u));
					else if (row_cache.pens)
						for (int index = 0; index < count; index++, shift -= 4 * step)
						{
							const uint32_t pen = (row_cache.pens >> shift) & 15u;
							const uint16_t kept = pixel[index];

							pixel[index] = pen ? (uint16_t)(base + pen) : kept;
						}
					x += count;
					continue;
				}
				for (int index = 0; index < count; index++, column += step)
				{
					const int pen = tile_pen(&row_cache, column);

					if (opaque || pen)
						line[x + index] = (uint16_t)(row_cache.colour * 16 + pen);
					if (pen)
					{
						tmnt_video_tiles_shown[row_cache.tile] |= (uint8_t)(1 << map);
						if (tmnt_video_tile_palettes)
							tmnt_video_tile_palettes[row_cache.tile] = (uint8_t)row_cache.colour;
					}
				}
				x += count;
			}
		}
		return;
	}

	for (int y = CLIP_TOP; y <= CLIP_BOTTOM; y++)
	{
		uint16_t *line = &g_bitmap[y * BITMAP_WIDTH + BITMAP_LEFT];
		const bool banded = map == 0 && y < CLIP_TOP + g_band_rows;    /* (WIDE: tmnt_video_set_fixed_band) */

		for (int x = x_start; x <= x_end; x++)
		{
			int px, py, pen;
			const int source_x = banded ? x - g_band_dx : x;    /* (the map's column drawn at x) */

			if (banded && (source_x < CLIP_LEFT || source_x > CLIP_RIGHT))
				continue;    /* (the band: the board's 320 columns alone, moved) */
			locate(&view, y, source_x, &px, &py);
			if (x < first || x > last)
			{
				if (opaque)
					line[x] = BLACK_PEN;
				continue;
			}
			if (py * 64 + (px >> 3) != cached)
			{
				cached = py * 64 + (px >> 3);
				tile_row_at(map, px, py, &row_cache);
			}
			pen = tile_pen(&row_cache, px & 7);
			if (opaque || pen)
				line[x] = (uint16_t)(row_cache.colour * 16 + pen);
			if (pen && tmnt_video_tiles_shown)
			{
				tmnt_video_tiles_shown[row_cache.tile] |= (uint8_t)(1 << map);
				if (tmnt_video_tile_palettes)
					tmnt_video_tile_palettes[row_cache.tile] = (uint8_t)row_cache.colour;
			}
		}
	}
}

/* drawgfx's transtable for one cell: pen 0 left out, pen 15 a shadow when the sprite casts one. A 16 x 16 cell is
   four 8 x 8 quarters (k051960's spritelayout_reverse), its pens' bit planes in four bytes a row; the cell's place
   in the ROM and each row's are worked out once, not for each pixel */
static void draw_cell(int code, int colour, bool flip_x, bool flip_y, int left, int top, bool shadow)
{
	const int index = code % SPRITES;
	const uint8_t *cell = &game_sprites[(size_t)index * 128u];
	const int x_from = CLIP_LEFT - g_left - left < 0 ? 0 : CLIP_LEFT - g_left - left;
	const int x_to = CLIP_RIGHT + g_right - left > 15 ? 15 : CLIP_RIGHT + g_right - left;

	for (int y = 0; y < 16; y++)
	{
		const int screen_y = top + y;
		const int source_y = flip_y ? 15 - y : y;
		const uint8_t *row;
		uint32_t pens[2];
		uint16_t *line;

		if (screen_y < CLIP_TOP || screen_y > CLIP_BOTTOM)
			continue;
		row = cell + (size_t)((source_y & 8) * 8 + (source_y & 7) * 4);
		pens[0] = row_pens(row);         /* (the row's left quarter, and right: 32 bytes on) */
		pens[1] = row_pens(row + 32);
		line = &g_bitmap[screen_y * BITMAP_WIDTH + BITMAP_LEFT + left];
		for (int x = x_from; x <= x_to; x++)
		{
			const int source_x = flip_x ? 15 - x : x;
			const int pen = (int)((pens[source_x >> 3] >> (4 * (7 - (source_x & 7)))) & 15u);
			uint16_t *pixel;

			if (!pen)
				continue;
			if (tmnt_video_sprites_shown)
			{
				tmnt_video_sprites_shown[index] = 1;
				if (tmnt_video_sprite_palettes)
					tmnt_video_sprite_palettes[index] = (uint8_t)colour;
			}
			pixel = &line[x];
			if (pen == 15 && shadow)
			{
				if (*pixel < PENS)
					*pixel = (uint16_t)(*pixel + PENS);
			}
			else
				*pixel = (uint16_t)(colour * 16 + pen);
		}
	}
}

/* k051960_sprites_draw, as tmnt.cpp calls it (no priority buffer, priorities 0 to 0) */
static void draw_sprites(void)
{
	static const int x_offset[8] = { 0, 1, 4, 5, 16, 17, 20, 21 };
	static const int y_offset[8] = { 0, 2, 8, 10, 32, 34, 40, 42 };
	static const int width[8] = { 1, 2, 1, 2, 4, 2, 4, 8 };
	static const int height[8] = { 1, 1, 2, 2, 2, 4, 4, 8 };
	int sorted[128];

	for (int index = 0; index < 128; index++)
		sorted[index] = -1;
	for (int offset = 0; offset < TMNT_SPRITE_RAM_SIZE; offset += 8)
		if (g_sprite_buffer[offset] & 0x80)
			sorted[g_sprite_buffer[offset] & 0x7F] = offset;

	for (int priority = 0; priority < 128; priority++)
	{
		const uint8_t *sprite;
		int code, colour, size, w, h, ox, oy;
		bool shadow, flip_x, flip_y;

		if (sorted[priority] < 0)
			continue;
		sprite = &g_sprite_buffer[sorted[priority]];
		code = sprite[2] + ((sprite[1] & 0x1F) << 8);
		colour = sprite[3];
		shadow = !(tmnt_board.shadow_config & 4) && ((tmnt_board.shadow_config & 2) || (colour & 0x80));
		/* tmnt.cpp's sprite callback */
		code |= (colour & 0x10) << 9;
		colour = k_sprite_colour_base + (colour & 0x0F);
		size = (sprite[1] & 0xE0) >> 5;
		w = width[size];
		h = height[size];
		if (w >= 2) code &= ~0x01;
		if (h >= 2) code &= ~0x02;
		if (w >= 4) code &= ~0x04;
		if (h >= 4) code &= ~0x08;
		if (w >= 8) code &= ~0x10;
		if (h >= 8) code &= ~0x20;
		ox = (256 * sprite[6] + sprite[7]) & 0x1FF;
		if (g_left || g_right)
		{
			/* (WIDE: the tenth bit, x from -256 to 767, no wrap at 512) */
			ox |= (sprite[6] & 0x04) << 7;
			if (ox >= 768)
				ox -= 1024;
		}
		oy = 256 - ((256 * sprite[4] + sprite[5]) & 0x1FF);
		flip_x = (sprite[6] & 0x02) != 0;
		flip_y = (sprite[4] & 0x02) != 0;
		/* (the zoom bits, 2-7 of bytes 4 and 6: tmnt never sets them, so the cells keep their 16 pixels) */
		if (tmnt_board.sprite_control & 0x08)
		{
			ox = 512 - 16 * w - ox;
			oy = 256 - 16 * h - oy;
			flip_x = !flip_x;
			flip_y = !flip_y;
		}
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
			{
				const int cell = code + x_offset[flip_x ? w - 1 - x : x] + y_offset[flip_y ? h - 1 - y : y];

				draw_cell(cell, colour, flip_x, flip_y, (g_left || g_right ? ox + 16 * x : (ox + 16 * x) & 0x1FF) - 96,
					oy + 16 * y, shadow);
			}
	}
}

static uint8_t pal5bit(int value)
{
	return (uint8_t)((value << 3) | (value >> 2));
}

static uint8_t shade(uint8_t component)
{
	const int value = (int)((float)component * SHADOW_FACTOR);

	return (uint8_t)(value < 0 ? 0 : value > 255 ? 255 : value);
}

void tmnt_video_set_layer_window(int map, int first, int last)
{
	if (map >= 1 && map <= 2)
	{
		g_first_next[map] = first;
		g_last_next[map] = last;
	}
}

void tmnt_video_set_wide(int left, int right)
{
	g_left_next = left < 0 ? 0 : (left > TMNT_VIDEO_MAX_LEFT ? TMNT_VIDEO_MAX_LEFT : left);
	g_right_next = right < 0 ? 0 : (right > TMNT_VIDEO_MAX_MORE - g_left_next ? TMNT_VIDEO_MAX_MORE - g_left_next : right);
}

void tmnt_video_set_fixed_band(int dx, int rows)
{
	g_band_dx_next = dx;
	g_band_rows_next = rows < 0 ? 0 : (rows > TMNT_VIDEO_HEIGHT ? TMNT_VIDEO_HEIGHT : rows);
}

const uint32_t *tmnt_video_wide_frame(int *width)
{
	*width = g_wide_width;
	return g_wide;
}

int tmnt_video_wide_left(void)
{
	return g_wide_width > TMNT_VIDEO_WIDTH ? g_wide_left : 0;
}

void tmnt_video_vblank_start(tmnt_frame *frame)
{
	g_left = g_left_next;
	g_right = g_right_next;
	g_band_dx = g_left || g_right ? g_band_dx_next : 0;    /* (only with a wider picture) */
	g_band_rows = g_left || g_right ? g_band_rows_next : 0;
	for (int map = 0; map < 3; map++)
	{
		/* (the maps' ends only with a wider picture: the board's own shows them all) */
		g_first[map] = g_left || g_right ? g_first_next[map] : -0x10000;
		g_last[map] = g_left || g_right ? g_last_next[map] : 0x10000;
	}
	if (frame)
	{
		uint32_t pens[2 * PENS];

		for (int entry = 0; entry < PENS; entry++)
		{
			const int raw = tmnt_board.palette[entry * 2] << 8 | tmnt_board.palette[entry * 2 + 1];
			const uint8_t red = pal5bit(raw & 0x1F), green = pal5bit((raw >> 5) & 0x1F), blue = pal5bit((raw >> 10) & 0x1F);

			pens[entry] = (uint32_t)red << 16 | (uint32_t)green << 8 | blue;
			pens[PENS + entry] = (uint32_t)shade(red) << 16 | (uint32_t)shade(green) << 8 | shade(blue);
		}
		/* tmnt.cpp's screen_update */
		draw_layer(2, true);
		if ((tmnt_board.priority & 1) == 1)
			draw_sprites();
		draw_layer(1, false);
		if ((tmnt_board.priority & 1) == 0)
			draw_sprites();
		draw_layer(0, false);
		for (int y = 0; y < TMNT_VIDEO_HEIGHT; y++)
			for (int x = 0; x < TMNT_VIDEO_WIDTH; x++)
			{
				const uint16_t pen = g_bitmap[(CLIP_TOP + y) * BITMAP_WIDTH + BITMAP_LEFT + x];

				frame->pixels[y * TMNT_VIDEO_WIDTH + x] = pen == BLACK_PEN ? 0u : pens[pen % (2 * PENS)];
			}
		/* WIDE's picture: the same with its sides */
		g_wide_width = TMNT_VIDEO_WIDTH + g_left + g_right;
		g_wide_left = g_left;
		for (int y = 0; (g_left || g_right) && y < TMNT_VIDEO_HEIGHT; y++)
			for (int x = 0; x < g_wide_width; x++)
			{
				const uint16_t pen = g_bitmap[(CLIP_TOP + y) * BITMAP_WIDTH + BITMAP_LEFT - g_left + x];

				g_wide[y * TMNT_VIDEO_MAX_WIDTH + x] = pen == BLACK_PEN ? 0u : pens[pen % (2 * PENS)];
			}
	}
	/* the K051960's DMA, unless the 051937 has the sprites off */
	if (!(tmnt_board.sprite_control & 0x10))
		memcpy(g_sprite_buffer, tmnt_board.sprite_ram, sizeof(g_sprite_buffer));
}

uint64_t tmnt_video_hash(const tmnt_frame *frame)
{
	uint64_t hash = 0xcbf29ce484222325ull;

	for (int index = 0; index < TMNT_VIDEO_WIDTH * TMNT_VIDEO_HEIGHT; index++)
		for (int shift = 16; shift >= 0; shift -= 8)
			hash = (hash ^ ((frame->pixels[index] >> shift) & 0xFFu)) * 0x100000001b3ull;
	return hash;
}
