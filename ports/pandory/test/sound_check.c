/**
 *    Name:        sound_check.c
 *    Description: runtime/src/sound_board.c's mix of a frame (mix_taken: the sample numbers of the sources found
 *                 without a 64-bit division each) against the first version of it (sample_at for each), over random
 *                 frames: the same int16 samples, and the same samples taken with and without the hashes
 *    Created:     13-11-2026
 *
 *    license:BSD-3-Clause
 *    cc -std=gnu11 -O2 -no-pie -Iruntime/include -Iruntime/src ports/pandory/test/sound_check.c -o sound_check \
 *       -Wl,--unresolved-symbols=ignore-all && ./sound_check
 *    (from the repository's folder; the Z80, the chips and the ROM's data it does not call are left unresolved)
 */
#include "../../../runtime/src/sound_board.c"
#include <stdio.h>

static uint64_t rs = 0x9E3779B97F4A7C15ull;
static uint32_t rnd(void)
{
	rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17;
	return (uint32_t)(rs >> 11);
}
static float rnd_float(void) { return (float)((int)(rnd() % 20001) - 10000) / 8000.0f; }

/* the first version of the mix, as it was */
static int16_t ref_mix[8192];
static size_t ref_count;

static void ref_mix_taken(uint64_t fm_first, uint64_t pcm_first, uint64_t speech_first, uint64_t title_first)
{
	ref_count = 0;
	for (size_t index = 0; index < g_fm_samples.taken_count / 2; index++)
	{
		const uint64_t at = (fm_first + index) * FM_RATE.den;
		const uint64_t pcm = sample_at(at, PCM_RATE);
		const float mixed = 0.40f * (g_fm_samples.taken[index * 2] + g_fm_samples.taken[index * 2 + 1])
			+ 0.15f * (value_at(&g_pcm_samples, pcm_first, pcm, 0) + value_at(&g_pcm_samples, pcm_first, pcm, 1))
			+ 0.30f * value_at(&g_speech_samples, speech_first, sample_at(at, SPEECH_RATE), 0)
			+ 0.25f * value_at(&g_title_samples, title_first, sample_at(at, TITLE_RATE), 0);

		ref_mix[ref_count++] = clamp16((int)(mixed * 32768.0f));
	}
}

static void fill(samples *source, size_t count)
{
	free(source->taken);
	source->taken = (float *)malloc((count + 1) * sizeof(float));
	source->taken_capacity = count + 1;
	for (size_t index = 0; index < count; index++)
		source->taken[index] = rnd_float();
	source->taken_count = count;
	source->last[0] = rnd_float();
	source->last[1] = rnd_float();
}

int main(void)
{
	long frames = 0;

	for (int iteration = 0; iteration < 20000; iteration++)
	{
		const uint64_t fm_first = (iteration % 3 == 0) ? (((uint64_t)rnd() << 8) | (rnd() % 256)) % 6000000000ull
			: (uint64_t)(rnd() % 4000000u);    /* (up to a day of play: the first version's 64-bit products hold for weeks) */
		const size_t fm = 2u * (size_t)(930 + rnd() % 40), pcm = 2u * (size_t)(rnd() % 600);
		const size_t speech = rnd() % 1500, title = rnd() % 400;
		/* (a source's first sample is about where the frame's is, in its own rate: before it, equal or ahead) */
		const uint64_t pcm_first = fm_first / 2 + (uint64_t)((int)(rnd() % 7) - 3);
		const uint64_t speech_first = (fm_first * 64u * TMNT_SPEECH_CLOCK / 4u) / TMNT_SOUND_CLOCK + (uint64_t)((int)(rnd() % 9) - 4);
		const uint64_t title_first = (fm_first * 64u * TMNT_SPEECH_CLOCK / 32u) / TMNT_SOUND_CLOCK + (uint64_t)((int)(rnd() % 9) - 4);

		g_hashing = iteration & 1;
		fill(&g_fm_samples, fm);
		fill(&g_pcm_samples, pcm);
		fill(&g_speech_samples, speech);
		fill(&g_title_samples, title);
		ref_mix_taken(fm_first, pcm_first, speech_first, title_first);    /* (first: mix_taken moves the sources' last samples on) */
		mix_taken(fm_first, pcm_first, speech_first, title_first);
		if (g_mix_count != ref_count || memcmp(g_mix, ref_mix, ref_count * sizeof(int16_t)))
		{
			printf("MIX MISMATCH iteration %d (fm_first %llu)\n", iteration, (unsigned long long)fm_first);
			return 1;
		}
		frames++;
	}

	/* the cursors alone, over long runs and the largest sample numbers (a day of play) */
	for (int source = 0; source < 3; source++)
	{
		const rate rates[3] = { PCM_RATE, SPEECH_RATE, TITLE_RATE };

		for (int run = 0; run < 400; run++)
		{
			const uint64_t start = ((uint64_t)rnd() << 8 | rnd() % 256) % 6000000000ull;
			cursor at;

			cursor_start(&at, start, rates[source]);
			for (uint64_t index = 0; index < 3000; index++, cursor_next(&at))
				if (at.index != sample_at((start + index) * FM_RATE.den, rates[source]))
				{
					printf("CURSOR MISMATCH source %d start %llu index %llu\n", source, (unsigned long long)start,
						(unsigned long long)index);
					return 1;
				}
		}
	}
	printf("OK: %ld frames' mixes and 1,200 cursor runs identical\n", frames);
	return 0;
}
