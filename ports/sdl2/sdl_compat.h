/**
 *    Name:        sdl_compat.h
 *    Description: what the window port uses of SDL2 that SDL 2.0.7 (the Pandory DX's, December 2017) does not have,
 *                 written with what it has; with a newer SDL2 none of this is used and nothing changes
 *    Version:     0.1.0
 *    Created:     13-11-2026
 *
 *    license:BSD-3-Clause
 *
 *    The first SDL2 with each: SDL_PIXELFORMAT_XRGB8888 (2.0.14, the same format as RGB888), SDL_clamp (a newer SDL2's; a
 *    macro here), SDL_CONTROLLER_BUTTON_MISC1 and SDL_GameControllerHasButton (2.0.14), SDL_SetTextureScaleMode
 *    (2.0.12: before it, a texture's filter was the SDL_HINT_RENDER_SCALE_QUALITY of its creation).
 */
#ifndef TMNT_SDL_COMPAT_H
#define TMNT_SDL_COMPAT_H

#include <SDL.h>

#if !SDL_VERSION_ATLEAST(2, 0, 14)
#define SDL_PIXELFORMAT_XRGB8888 SDL_PIXELFORMAT_RGB888
#define TMNT_NO_MISC1_BUTTON
#endif

#ifndef SDL_clamp
#define SDL_clamp(x, a, b) (((x) < (a)) ? (a) : (((x) > (b)) ? (b) : (x)))
#endif

#if !SDL_VERSION_ATLEAST(2, 0, 14)
/* A button the controller's mapping has (before 2.0.14: its binding is not 'none') */
static inline SDL_bool tmnt_controller_has_button(SDL_GameController *pad, SDL_GameControllerButton button)
{
	return SDL_GameControllerGetBindForButton(pad, button).bindType != SDL_CONTROLLER_BINDTYPE_NONE;
}
#define SDL_GameControllerHasButton tmnt_controller_has_button
#endif

#if !SDL_VERSION_ATLEAST(2, 0, 12)
#define TMNT_SCALE_BY_HINT    /* (a texture's filter is chosen as it is created: main.c's frame_texture) */
#endif

/* A texture whose filter is linear or nearest, whatever the SDL2: the 2.0.12's SDL_SetTextureScaleMode, or the
   hint of the creation before it (the hint put back as it was) */
static inline SDL_Texture *tmnt_create_texture(SDL_Renderer *renderer, Uint32 format, int access, int width,
	int height, SDL_bool linear)
{
#ifdef TMNT_SCALE_BY_HINT
	const char *before = SDL_GetHint(SDL_HINT_RENDER_SCALE_QUALITY);
	char *kept = before ? SDL_strdup(before) : NULL;
	SDL_Texture *created;

	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, linear ? "1" : "0");
	created = SDL_CreateTexture(renderer, format, access, width, height);
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, kept ? kept : "0");
	SDL_free(kept);
	return created;
#else
	SDL_Texture *created = SDL_CreateTexture(renderer, format, access, width, height);

	if (created)
		SDL_SetTextureScaleMode(created, linear ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
	return created;
#endif
}

#endif
