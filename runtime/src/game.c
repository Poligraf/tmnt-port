/**
 *    Name:        game.c
 *    Description: the game as the ports run it: the board with the assets in place of the ROM, the program on
 *                 it, its frames drawn
 *    Version:     0.1.1
 *    Created:     29-10-2026
 *    Modified:    04-11-2026
 *    Author:      Sebastian Toyos
 *
 *    license:BSD-3-Clause
 */
#include "game/game.h"

#include "game/assets.h"
#include "tmnt/machine.h"
#include "tmnt/program.h"
#include "tmnt/sound_board.h"
#include "tmnt/video.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static tmnt_frame g_frame;
static bool g_draw;

/* The program read its own code as data, which the game does not have */
static void code_read(uint32_t address)
{
	fprintf(stderr, "68000 stopped: the program read its code at %06X as data (frame %llu)\n",
		(unsigned)address & 0xFFFFFFu, (unsigned long long)tmnt_board.frame);
	exit(3);
}

static void vblank_end(void)
{
	if (g_draw)
		tmnt_video_vblank_end();
}

static bool g_skip_video;

void game_skip_video(bool skip)
{
	g_skip_video = skip;
}

static bool g_profile;
static uint64_t g_profile_video_ns;

static uint64_t clock_ns(void)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (uint64_t)now.tv_sec * 1000000000ull + (uint64_t)now.tv_nsec;
}

void game_profile(bool on)
{
	g_profile = on;
}

uint64_t game_profile_video_ns(void)
{
	const uint64_t taken = g_profile_video_ns;

	g_profile_video_ns = 0;
	return taken;
}

static void vblank_start(void)
{
	if (g_draw)
	{
		const uint64_t start = g_profile ? clock_ns() : 0;

		tmnt_video_vblank_start(g_skip_video ? NULL : &g_frame);    /* (NULL: the board's state as ever, no picture) */
		if (g_profile)
			g_profile_video_ns += clock_ns() - start;
	}
}

const char *game_load(const char *place)
{
	const size_t length = strlen(place), tail = sizeof(GAME_PACK_EXTENSION) - 1;

	/* (a pack, tmnt.assets, or a folder of assets) */
	if (length > tail && !strcmp(place + length - tail, GAME_PACK_EXTENSION))
		return assets_load_pack(place);
	return assets_load(place);
}

const char *game_reset(bool service, bool draw)
{
	const char *problem;

	tmnt_reset();
	tmnt_board.program_at = assets_data_at;
	tmnt_board.program_outside = code_read;
	if (service)
		tmnt_board.dsw[2] &= (uint8_t)~TMNT_DSW3_SERVICE;
	if ((problem = tmnt_sound_init()) != NULL)
		return problem;
	tmnt_sound_attach();
	g_draw = draw;
	tmnt_video_reset();
	program_vblank_end = vblank_end;
	program_vblank_start = vblank_start;
	program_reset();
	return NULL;
}

void game_end_frame(void)
{
	tmnt_sound_end_frame(tmnt_board.cycles);
}

const tmnt_frame *game_frame(void)
{
	return &g_frame;
}

const int16_t *game_sound_samples(size_t *count)
{
	return tmnt_sound_mix(count);
}

uint32_t game_sound_rate(void)
{
	return tmnt_sound_mix_rate();
}
