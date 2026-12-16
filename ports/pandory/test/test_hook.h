/**
 *    Name:        test_hook.h
 *    Description: the PC test build's hook (TMNT_PANDORY_TEST, included by ports/sdl/main.c): the cabinet's scancodes
 *                 from a script pushed as SDL's own key events, what the game read of them printed, screenshots
 *
 *    license:BSD-3-Clause
 *
 *    TMNT_TEST_SCRIPT, a file of lines "frame scancode d|u", "frame shot file.bmp", "frame end"
 *    TMNT_TEST_SIZE=WxH, a window of that size
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef TMNT_CONSOLE
#include "../../console/console_internal.h"
#endif

bool tmnt_test_keys[SDL_NUM_SCANCODES];
static bool test_paused;
static char test_shot[512];
static int test_count;

static SDL_Window *test_window(const char *title)
{
	const char *text = getenv("TMNT_TEST_SIZE");
	int width = 640, height = 480;

	if (text)
		sscanf(text, "%dx%d", &width, &height);
	return (SDL_CreateWindow)(title, 0, 0, width, height, 0);
}

static void test_picture(void)
{
	int width = 0, height = 0;
	SDL_Surface *shot;

	if (!test_shot[0])
		return;
	SDL_GetRendererOutputSize(renderer, &width, &height);
	shot = SDL_CreateRGBSurface(0, width, height, 32, 0x00FF0000u, 0x0000FF00u, 0x000000FFu, 0);
	if (shot && SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_RGB888, shot->pixels, shot->pitch) == 0)
		SDL_SaveBMP(shot, test_shot);
	SDL_FreeSurface(shot);
	test_shot[0] = 0;
}

static void test_frame(void)
{
	static struct { int frame; char what[16]; char argument[480]; } lines[2000];
	static int count = -1, next;

	if (count < 0)
	{
		const char *path = getenv("TMNT_TEST_SCRIPT");
		FILE *file = path ? fopen(path, "r") : NULL;

		count = 0;
		while (file && count < 2000 && fscanf(file, "%d %15s", &lines[count].frame, lines[count].what) == 2)
		{
			if (fscanf(file, "%*[ \t]%479[^\n]", lines[count].argument) != 1)
				lines[count].argument[0] = 0;
			count++;
		}
		if (file)
			fclose(file);
		if (path && !count)
			fprintf(stderr, "test: no script in %s\n", path);
	}
	test_count++;
	for (; next < count && lines[next].frame <= test_count; next++)
	{
		if (!strcmp(lines[next].what, "end"))
		{
			fprintf(stderr, "test: end\n");
			exit(3);
		}
		if (!strcmp(lines[next].what, "shot"))
			snprintf(test_shot, sizeof(test_shot), "%s", lines[next].argument);
		else
		{
			const SDL_Scancode code = (SDL_Scancode)atoi(lines[next].what);
			const bool down = lines[next].argument[0] == 'd';

			tmnt_test_keys[code] = down;
			{
				union { Uint8 bytes[sizeof(SDL_KeyboardEvent)]; SDL_KeyboardEvent key; Uint8 pad[64]; } real;

				memset(&real, 0, sizeof(real));
				real.key.type = down ? SDL_KEYDOWN : SDL_KEYUP;
				real.key.state = down ? SDL_PRESSED : SDL_RELEASED;
				real.key.keysym.scancode = code;
				real.key.keysym.sym = SDL_GetKeyFromScancode(code);
				(SDL_PushEvent)((void *)&real);
			}
		}
	}
	fprintf(stderr, "test: %d p1=%02x p2=%02x coins=%02x paused=%d", test_count,
		(unsigned)(uint8_t)~tmnt_board.players[0], (unsigned)(uint8_t)~tmnt_board.players[1],
		(unsigned)(uint8_t)~tmnt_board.coins, test_paused);
#ifdef TMNT_CONSOLE
	fprintf(stderr, " page=%d choice=%d mode=%d", console.page, console.choice, console.mode);
#endif
	fputc('\n', stderr);
}
