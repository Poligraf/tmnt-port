/**
 *    Name:        pandory_scale.h
 *    Description: the picture's size on the Pandory DX's screen (the GPU scales it). Pure, for test/scale_test.c
 *
 *    license:BSD-3-Clause
 */
#ifndef TMNT_PANDORY_SCALE_H
#define TMNT_PANDORY_SCALE_H

#include <stdlib.h>
#include <string.h>

typedef struct
{
	double scale;    /* the height's factor */
	int width, height;
	const char *mode;
} pandory_picture;

/* 'choice' is TMNT_SCALE: unset or "integer": the largest whole factor that fits, unless that leaves the picture
   under 60% of the screen's height (then "fit"); "fit" or "0": the largest that fits; "stretch": the whole screen;
   a number: that factor at most */
static inline pandory_picture pandory_scale(const char *choice, int width, int height, int out_width, int out_height)
{
	const double across = (double)out_width / width, down = (double)out_height / height;
	const double fit = across < down ? across : down;
	const double number = choice ? atof(choice) : 0;
	pandory_picture picture = { fit, 0, 0, "fit" };

	if (choice && !strcmp(choice, "stretch"))
	{
		picture.scale = down;
		picture.width = out_width;
		picture.height = out_height;
		picture.mode = "stretch";
		return picture;
	}
	if (number > 0)
	{
		if (number < fit)
		{
			picture.scale = number;
			picture.mode = "fixed";
		}
	}
	else if (!(choice && (!strcmp(choice, "fit") || !strcmp(choice, "0"))))
	{
		const int whole = (int)fit;

		if (whole >= 1 && whole * height * 5 >= out_height * 3)
		{
			picture.scale = whole;
			picture.mode = "integer";
		}
	}
	picture.width = (int)(width * picture.scale);
	picture.height = (int)(height * picture.scale);
	return picture;
}

#endif
