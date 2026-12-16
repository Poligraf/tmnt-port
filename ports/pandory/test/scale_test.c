/* cc -std=gnu11 -Wall ports/pandory/test/scale_test.c -o scale_test && ./scale_test */
#include "../pandory_scale.h"

#include <stdio.h>

static int failed;

static void check(const char *choice, int view, int out_width, int out_height, const char *mode, int width, int height)
{
	const pandory_picture got = pandory_scale(choice, view, 224, out_width, out_height);

	if (strcmp(got.mode, mode) || got.width != width || got.height != height)
	{
		printf("FAIL %s %d on %dx%d: %s %dx%d, not %s %dx%d\n", choice ? choice : "(unset)", view, out_width, out_height,
			got.mode, got.width, got.height, mode, width, height);
		failed = 1;
	}
}

int main(void)
{
	check(NULL, 320, 640, 480, "integer", 640, 448);
	check(NULL, 314, 640, 480, "integer", 628, 448);
	check("integer", 320, 1280, 720, "integer", 960, 672);
	check(NULL, 320, 1024, 600, "integer", 640, 448);
	check(NULL, 320, 384, 224, "integer", 320, 224);
	check(NULL, 320, 600, 440, "fit", 600, 420);          /* (1x would be 51% of the height) */
	check("0", 314, 640, 480, "fit", 640, 456);
	check("fit", 320, 1280, 720, "fit", 1028, 720);
	check("stretch", 320, 1280, 720, "stretch", 1280, 720);
	check("1", 320, 640, 480, "fixed", 320, 224);
	check("9", 320, 640, 480, "fit", 640, 448);
	if (!failed)
		printf("scale ok\n");
	return failed;
}
