#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <libsigrok/logic_filter.h>

#define SAMPLES (10u * 1000u * 1000u)

static double secs(void)
{
	return (double)clock() / (double)CLOCKS_PER_SEC;
}

static void bench(const char *name, const uint8_t *src, uint8_t *dst,
		  int unit, int width)
{
	struct sr_logic_filter_state st;
	uint8_t widths[SR_LOGIC_FILTER_MAX_CHANNELS];
	double t0, t1, dt;

	memset(widths, 0, sizeof(widths));
	for (int i = 0; i < 16; i++)
		widths[i] = (uint8_t)width;
	sr_logic_filter_reset(&st, widths, 16, (unsigned int)unit);

	t0 = secs();
	sr_logic_filter_transform(&st, src, dst, SAMPLES, (unsigned int)unit);
	t1 = secs();
	dt = t1 - t0;

	printf("%-22s %6.1f MB/s  %.3f s  (%.2f ns/sample)\n", name,
		(double)SAMPLES * unit / dt / 1e6, dt, dt * 1e9 / SAMPLES);
}

int main(void)
{
	uint8_t *src = malloc((size_t)SAMPLES * 2);
	uint8_t *dst = malloc((size_t)SAMPLES * 2);
	size_t i;

	if (!src || !dst)
		return 1;

	/* Steady: one edge every 1000 samples, the usual shape of real data. */
	memset(src, 0, (size_t)SAMPLES * 2);
	for (i = 0; i < SAMPLES; i += 1000) {
		src[i * 2] ^= 0xFF;
		src[i * 2 + 1] ^= 0xFF;
	}
	bench("steady 1/1000 edges", src, dst, 2, 10);

	/* Worst case: every channel toggles every sample. */
	for (i = 0; i < SAMPLES; i++) {
		uint8_t v = (uint8_t)(i & 1 ? 0xFF : 0x00);
		src[i * 2] = v;
		src[i * 2 + 1] = v;
	}
	bench("every sample toggles", src, dst, 2, 10);

	/* Realistic clock: 8 of 16 channels at 1/4 sample rate. */
	memset(src, 0, (size_t)SAMPLES * 2);
	for (i = 0; i < SAMPLES; i++) {
		if ((i & 3) == 0) {
			src[i * 2] ^= 0x0F;
			src[i * 2 + 1] ^= 0x0F;
		}
	}
	bench("4 clocks at fs/4", src, dst, 2, 10);

	free(src);
	free(dst);
	return 0;
}
