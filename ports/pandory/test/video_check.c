/**
 *    Name:        video_check.c
 *    Description: runtime/src/video.c's tile layers and sprite cells against the first version of them (the pen of
 *                 each pixel found alone, below), over random scroll, flip, bank, WIDE and tile data: every bitmap
 *                 and every tiles_shown / sprites_shown table must come out the same
 *    Created:     13-11-2026
 *
 *    license:BSD-3-Clause
 *    cc -std=gnu11 -O2 -Iruntime/include -Iruntime/src ports/pandory/test/video_check.c -o video_check && ./video_check
 *    (from the repository's folder; it prints OK, or the first draw that differs)
 */

#include "../../../runtime/src/video.c"
#include <stdio.h>
#include <stdlib.h>
tmnt_machine tmnt_board;
uint8_t game_tiles[GAME_TILES_SIZE];
uint8_t game_sprites[GAME_SPRITES_SIZE];
/* The pen of a map pixel (0-511, 0-255), its colour and its tile's code (k052109.cpp's get_tile_info, tmnt.cpp's
   callback) */
static int ref_tile_pixel(int map, int x, int y, int *colour, int *tile)
{
	const uint8_t *ram = tmnt_board.tile_ram;
	const int index = (y >> 3) * 64 + (x >> 3);
	int attribute = ram[COLOUR_RAM + map * 0x800 + index];
	int code = ram[CODE_RAM + map * 0x800 + index] + 256 * ram[CODE_RAM_2 + map * 0x800 + index];
	int bank = tmnt_board.char_rom_bank[(attribute & 0x0C) >> 2];
	int row = y & 7;
	const int column = x & 7;
	const uint8_t *data;

	if (!(ram[REG_ADDRESS_MAP] & 0x40))
		attribute = (attribute & 0xF3) | ((bank & 3) << 2);
	bank >>= 2;
	if ((attribute & 0x02) && (ram[REG_FLIP] & 0x04))
		row = 7 - row;
	code |= ((attribute & 0x03) << 8) | ((attribute & 0x10) << 6) | ((attribute & 0x0C) << 9) | (bank << 13);
	*colour = k_colour_base[map] + ((attribute & 0xE0) >> 5);
	*tile = code % TILES;
	data = &game_tiles[(size_t)(code % TILES) * 32u + (size_t)row * 4u];
	return ((data[3] >> (7 - column)) & 1) << 3 | ((data[2] >> (7 - column)) & 1) << 2
		| ((data[1] >> (7 - column)) & 1) << 1 | ((data[0] >> (7 - column)) & 1);
}

/* k052109's tilemap_draw: the map 'map' over the bitmap, all its pixels or only those that are not pen 0 */
static void ref_draw_layer(int map, bool opaque)
{
	const layer *scroll = &g_layers[map];
	const bool flipped = (tmnt_board.tile_ram[REG_FLIP] & 0x01) != 0;
	int rowscroll[MAP_HEIGHT], colscroll[MAP_WIDTH / 8];
	bool same_rows = true, same_cols = true;
	int rows, cols;

	for (int index = 0; index < scroll->rows; index++)
	{
		rowscroll[index] = effective_rowscroll(scroll, index, flipped);
		same_rows = same_rows && rowscroll[index] == rowscroll[0];
	}
	for (int index = 0; index < scroll->cols; index++)
	{
		colscroll[index] = effective_colscroll(scroll, index, flipped);
		same_cols = same_cols && colscroll[index] == colscroll[0];
	}
	/* (k052109's tile_blitter takes the scroll of both rows and columns; else tilemap.cpp, which treats a
	   scroll whose rows, or columns, are all the same as one) */
	const bool mixed = scroll->rows > 1 && scroll->cols > 1;
	rows = same_rows ? 1 : scroll->rows;
	cols = same_cols ? 1 : scroll->cols;

	for (int y = CLIP_TOP; y <= CLIP_BOTTOM; y++)
	{
		uint16_t *line = &g_bitmap[y * BITMAP_WIDTH + BITMAP_LEFT];
		const bool banded = map == 0 && y < CLIP_TOP + g_band_rows;    /* (WIDE: tmnt_video_set_fixed_band) */

		for (int x = CLIP_LEFT - g_left; x <= CLIP_RIGHT + g_right; x++)
		{
			int px, py, colour, pen, tile;
			const int source_x = banded ? x - g_band_dx : x;    /* (the map's column drawn at x) */

			if (banded && (source_x < CLIP_LEFT || source_x > CLIP_RIGHT))
				continue;    /* (the band: the board's 320 columns alone, moved) */
			if (mixed)
			{
				const int band = y / (MAP_HEIGHT / scroll->rows);
				int start_x = scroll->rowscroll[flipped ? scroll->rows - 1 - band : band] & ~7;

				px = wrap(source_x - rowscroll[band], MAP_WIDTH);
				if (!flipped)
					start_x = -start_x;
				py = wrap(y - colscroll[((start_x + (px & ~7)) >> 3) & 0x3F], MAP_HEIGHT);
			}
			else if (rows == 1 && cols == 1)
			{
				px = wrap(source_x - rowscroll[0], MAP_WIDTH);
				py = wrap(y - colscroll[0], MAP_HEIGHT);
			}
			else if (cols == 1)
			{
				py = wrap(y - colscroll[0], MAP_HEIGHT);
				px = wrap(source_x - rowscroll[py / (MAP_HEIGHT / rows)], MAP_WIDTH);
			}
			else
			{
				px = wrap(source_x - rowscroll[0], MAP_WIDTH);
				py = wrap(y - colscroll[px / (MAP_WIDTH / cols)], MAP_HEIGHT);
			}
			if (flipped)
			{
				px = MAP_WIDTH - 1 - px;
				py = MAP_HEIGHT - 1 - py;
			}
			if (x < g_first[map] || x > g_last[map])
			{
				if (opaque)
					line[x] = BLACK_PEN;
				continue;
			}
			pen = ref_tile_pixel(map, px, py, &colour, &tile);
			if (opaque || pen)
				line[x] = (uint16_t)(colour * 16 + pen);
			if (pen && tmnt_video_tiles_shown)
			{
				tmnt_video_tiles_shown[tile] |= (uint8_t)(1 << map);
				if (tmnt_video_tile_palettes)
					tmnt_video_tile_palettes[tile] = (uint8_t)colour;
			}
		}
	}
}

/* A 16 x 16 sprite cell's pen (k051960's spritelayout_reverse: four 8 x 8 quarters) */
static int ref_sprite_pixel(int code, int x, int y)
{
	const uint8_t *data = &game_sprites[(size_t)(code % SPRITES) * 128u + (size_t)((y & 8) * 8 + (x & 8) * 4 + (y & 7) * 4)];
	const int column = x & 7;

	return ((data[3] >> (7 - column)) & 1) << 3 | ((data[2] >> (7 - column)) & 1) << 2
		| ((data[1] >> (7 - column)) & 1) << 1 | ((data[0] >> (7 - column)) & 1);
}

/* drawgfx's transtable for one cell: pen 0 left out, pen 15 a shadow when the sprite casts one */
static void ref_draw_cell(int code, int colour, bool flip_x, bool flip_y, int left, int top, bool shadow)
{
	for (int y = 0; y < 16; y++)
	{
		const int screen_y = top + y;

		if (screen_y < CLIP_TOP || screen_y > CLIP_BOTTOM)
			continue;
		for (int x = 0; x < 16; x++)
		{
			const int screen_x = left + x;
			int pen;
			uint16_t *pixel;

			if (screen_x < CLIP_LEFT - g_left || screen_x > CLIP_RIGHT + g_right)
				continue;
			pen = ref_sprite_pixel(code, flip_x ? 15 - x : x, flip_y ? 15 - y : y);
			if (!pen)
				continue;
			if (tmnt_video_sprites_shown)
			{
				tmnt_video_sprites_shown[code % SPRITES] = 1;
				if (tmnt_video_sprite_palettes)
					tmnt_video_sprite_palettes[code % SPRITES] = (uint8_t)colour;
			}
			pixel = &g_bitmap[screen_y * BITMAP_WIDTH + BITMAP_LEFT + screen_x];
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


static uint64_t rs = 88172645463325252ull;
static uint32_t rnd(void){ rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (uint32_t)(rs >> 11); }
static int rr(int lo, int hi){ return lo + (int)(rnd() % (uint32_t)(hi - lo + 1)); }

static uint16_t init_bitmap[BITMAP_HEIGHT * BITMAP_WIDTH];
static uint16_t out_new[BITMAP_HEIGHT * BITMAP_WIDTH], out_ref[BITMAP_HEIGHT * BITMAP_WIDTH];
static uint8_t ts_new[TILES], ts_ref[TILES], tp_new[TILES], tp_ref[TILES];
static uint8_t ss_new[SPRITES], ss_ref[SPRITES], sp_new[SPRITES], sp_ref[SPRITES];

static void randomize_bitmap(void)
{
	for (size_t i = 0; i < sizeof(init_bitmap) / 2; i++)
		init_bitmap[i] = rnd() % 11 == 0 ? BLACK_PEN : (uint16_t)(rnd() % (2 * PENS));
}

int main(void)
{
	long layer_checks = 0, cell_checks = 0;
	for (size_t i = 0; i < sizeof(game_tiles); i++) game_tiles[i] = (uint8_t)(rnd() % 3 == 0 ? 0 : rnd());
	for (size_t i = 0; i < sizeof(game_sprites); i++) game_sprites[i] = (uint8_t)(rnd() % 3 == 0 ? 0 : rnd());

	for (int iter = 0; iter < 1500; iter++)
	{
		const int track = iter % 2;
		const int wide = rr(0, 3);
		for (size_t i = 0; i < sizeof(tmnt_board.tile_ram); i++) tmnt_board.tile_ram[i] = (uint8_t)rnd();
		tmnt_board.tile_ram[REG_FLIP] = (uint8_t)rnd();
		tmnt_board.tile_ram[REG_ADDRESS_MAP] = (uint8_t)rnd();
		for (int i = 0; i < 4; i++) tmnt_board.char_rom_bank[i] = (uint8_t)rnd();
		for (int m = 0; m < 3; m++)
		{
			g_layers[m].dx = rr(-80, 80);
			g_layers[m].rows = rnd() % 2 ? 1 : 256;
			g_layers[m].cols = rnd() % 2 ? 1 : 64;
			for (int i = 0; i < MAP_HEIGHT; i++) g_layers[m].rowscroll[i] = rr(-700, 700);
			for (int i = 0; i < MAP_WIDTH / 8; i++) g_layers[m].colscroll[i] = rr(-400, 400);
			g_first[m] = wide && rnd() % 3 ? rr(-100, 100) : -0x10000;
			g_last[m] = wide && rnd() % 3 ? rr(300, 500) : 0x10000;
		}
		g_left = wide ? rr(0, 100) : 0;
		g_right = wide ? rr(0, 76) : 0;
		g_band_rows = wide && rnd() % 3 ? rr(0, 30) : 0;
		g_band_dx = wide ? rr(-50, 50) : 0;

		for (int map = 0; map < 3; map++)
			for (int opaque = 0; opaque < 2; opaque++)
			{
				randomize_bitmap();
				memset(ts_new, 0, sizeof(ts_new)); memset(ts_ref, 0, sizeof(ts_ref));
				memset(tp_new, 0, sizeof(tp_new)); memset(tp_ref, 0, sizeof(tp_ref));
				tmnt_video_tiles_shown = track ? ts_new : NULL; tmnt_video_tile_palettes = track ? tp_new : NULL;
				memcpy(g_bitmap, init_bitmap, sizeof(g_bitmap));
				draw_layer(map, opaque);
				memcpy(out_new, g_bitmap, sizeof(g_bitmap));
				tmnt_video_tiles_shown = track ? ts_ref : NULL; tmnt_video_tile_palettes = track ? tp_ref : NULL;
				memcpy(g_bitmap, init_bitmap, sizeof(g_bitmap));
				ref_draw_layer(map, opaque);
				memcpy(out_ref, g_bitmap, sizeof(g_bitmap));
				if (memcmp(out_new, out_ref, sizeof(out_new)) || memcmp(ts_new, ts_ref, sizeof(ts_new))
					|| memcmp(tp_new, tp_ref, sizeof(tp_new)))
				{ printf("LAYER MISMATCH iter %d map %d opaque %d\n", iter, map, opaque); return 1; }
				layer_checks++;
			}

		for (int n = 0; n < 40; n++)
		{
			const int code = rr(0, 16446), colour = rr(0, 63), left = rr(-40, 400), top = rr(-30, 270);
			const bool fx = rnd() & 1, fy = rnd() & 1, shadow = rnd() & 1;
			memset(ss_new, 0, sizeof(ss_new)); memset(ss_ref, 0, sizeof(ss_ref));
			memset(sp_new, 0, sizeof(sp_new)); memset(sp_ref, 0, sizeof(sp_ref));
			randomize_bitmap();
			tmnt_video_sprites_shown = track ? ss_new : NULL; tmnt_video_sprite_palettes = track ? sp_new : NULL;
			memcpy(g_bitmap, init_bitmap, sizeof(g_bitmap));
			draw_cell(code, colour, fx, fy, left, top, shadow);
			memcpy(out_new, g_bitmap, sizeof(g_bitmap));
			tmnt_video_sprites_shown = track ? ss_ref : NULL; tmnt_video_sprite_palettes = track ? sp_ref : NULL;
			memcpy(g_bitmap, init_bitmap, sizeof(g_bitmap));
			ref_draw_cell(code, colour, fx, fy, left, top, shadow);
			memcpy(out_ref, g_bitmap, sizeof(g_bitmap));
			if (memcmp(out_new, out_ref, sizeof(out_new)) || memcmp(ss_new, ss_ref, sizeof(ss_new))
				|| memcmp(sp_new, sp_ref, sizeof(sp_new)))
			{ printf("CELL MISMATCH iter %d n %d code %d fx %d fy %d left %d top %d\n", iter, n, code, fx, fy, left, top); return 1; }
			cell_checks++;
		}
	}
	printf("OK: %ld layer draws and %ld cells identical\n", layer_checks, cell_checks);
	return 0;
}
