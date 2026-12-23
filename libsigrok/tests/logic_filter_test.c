/*
 * Tests for libsigrok/logic_filter.h.
 *
 * Build and run:
 *   gcc -std=c99 -Wall -Wextra -I libsigrok/include \
 *       -o /i/la_cache/logic_filter_test libsigrok/tests/logic_filter_test.c
 *   /i/la_cache/logic_filter_test
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libsigrok/logic_filter.h>

static int failures;
static int checks;

#define CHECK(cond, ...) do { \
	checks++; \
	if (!(cond)) { \
		failures++; \
		printf("FAIL %s:%d: ", __FILE__, __LINE__); \
		printf(__VA_ARGS__); \
		printf("\n"); \
	} \
} while (0)

/* Straight from the definition, no shortcuts. */
static void reference(const uint8_t *in, uint8_t *out, int n, int width)
{
	int t;

	for (t = 0; t < n; t++) {
		int uniform = 1;
		int k;

		if (width > 0) {
			for (k = 1; k <= width; k++) {
				if (t + k >= n || in[t + k] != in[t]) {
					uniform = 0;
					break;
				}
			}
		}
		if (uniform)
			out[t] = in[t];
		else
			out[t] = t > 0 ? out[t - 1] : in[0];
	}
}

/* Feeds the whole stream in chunks, collects the output into out. */
static void run_chunked_widths(const uint8_t *in, uint8_t *out, int n,
			       const uint8_t *widths, int channels,
			       int unit_size, int chunk)
{
	struct sr_logic_filter_state st;
	int off, out_pos = 0;

	sr_logic_filter_reset(&st, widths, (unsigned int)channels,
		(unsigned int)unit_size);

	for (off = 0; off < n; off += chunk) {
		int count = n - off < chunk ? n - off : chunk;
		uint64_t got = sr_logic_filter_transform(&st, in + off * unit_size,
			out + out_pos * unit_size, (uint64_t)count,
			(unsigned int)unit_size);
		out_pos += (int)got;
	}

	/*
	 * Settle the tail the way sr_logic_filter_apply() does: filtered
	 * channels hold the last settled level, the others keep what they had.
	 */
	while (out_pos < n) {
		uint16_t raw = sr_logic_filter_read(in + out_pos * unit_size,
			(unsigned int)unit_size);
		uint16_t y = (uint16_t)((raw & ~st.enabled) |
			(st.last_y & st.enabled));

		sr_logic_filter_write(out + out_pos * unit_size,
			(unsigned int)unit_size, y);
		out_pos++;
	}
}

static void run_chunked(const uint8_t *in, uint8_t *out, int n, int width,
			int unit_size, int chunk)
{
	uint8_t widths[SR_LOGIC_FILTER_MAX_CHANNELS];

	memset(widths, 0, sizeof(widths));
	if (width > 0)
		widths[0] = (uint8_t)width;

	run_chunked_widths(in, out, n, widths, 16, unit_size, chunk);
}

/*
 * The definition again, this time with one width per channel. Bit b of a
 * sample belongs to channel b, and each channel is judged on its own window.
 */
static void reference_multiwidth(const uint8_t *in, uint8_t *out, int n,
				 const unsigned int *width, int unit_size)
{
	int t, c;

	memset(out, 0, (size_t)n * (size_t)unit_size);
	for (t = 0; t < n; t++) {
		for (c = 0; c < 16; c++) {
			const int byte = c / 8, bit_no = c % 8;
			const unsigned int w = width[c];
			const int here = (in[t * unit_size + byte] >> bit_no) & 1;
			int uniform = 1;
			int value;
			unsigned int k;

			for (k = 1; k <= w; k++) {
				int at;
				int there;

				if (t + (int)k >= n) { uniform = 0; break; }
				at = t + (int)k;
				there = (in[at * unit_size + byte] >> bit_no) & 1;
				if (there != here) { uniform = 0; break; }
			}

			if (uniform)
				value = here;
			else if (t > 0)
				value = (out[(t - 1) * unit_size + byte] >> bit_no) & 1;
			else
				value = here;

			if (value)
				out[t * unit_size + byte] |=
					(uint8_t)(1u << bit_no);
		}
	}
}

static void test_disabled_is_identity(void)
{
	uint8_t in[32], out[32];
	int i;

	for (i = 0; i < 32; i++)
		in[i] = (uint8_t)(i & 1);

	run_chunked(in, out, 32, 0, 1, 8);
	CHECK(memcmp(in, out, 32) == 0, "width 0 must not change samples");
}

static void test_short_pulse_vanishes(void)
{
	uint8_t in[40], out[40];
	int i;

	/* low 10, high 5, low 25; width 5 must swallow the pulse. */
	memset(in, 0, sizeof(in));
	for (i = 10; i < 15; i++)
		in[i] = 1;

	run_chunked(in, out, 40, 5, 1, 40);
	for (i = 0; i < 40; i++)
		CHECK(out[i] == 0, "pulse of width 5 with N=5 survived at %d", i);
}

static void test_width_plus_one_survives_in_place(void)
{
	uint8_t in[40], out[40];
	int i;

	/* low 10, high 6, low 24; width 5 must keep all six and not move them. */
	memset(in, 0, sizeof(in));
	for (i = 10; i < 16; i++)
		in[i] = 1;

	run_chunked(in, out, 40, 5, 1, 40);
	for (i = 0; i < 40; i++) {
		uint8_t want = (i >= 10 && i < 16) ? 1 : 0;
		CHECK(out[i] == want, "N=5 pulse of 6: out[%d]=%d want %d",
			i, out[i], want);
	}
}

static void test_boundary_exact(void)
{
	uint8_t in[40], out[40];
	int width, pulse;

	/* Every width from 1..12 with a pulse of exactly that width must vanish. */
	for (width = 1; width <= 12; width++) {
		memset(in, 0, sizeof(in));
		for (pulse = 10; pulse < 10 + width; pulse++)
			in[pulse] = 1;
		run_chunked(in, out, 40, width, 1, 40);
		CHECK(out[10] == 0 && out[10 + width - 1] == 0,
			"pulse of %d survived N=%d", width, width);
	}
}

static void test_chunk_independence(void)
{
	uint8_t in[200], whole[200], chunked[200];
	int i, width, chunk;

	srand(1234);
	for (i = 0; i < 200; i++)
		in[i] = (uint8_t)(rand() & 1);

	for (width = 1; width <= 10; width++) {
		run_chunked(in, whole, 200, width, 1, 200);
		for (chunk = 1; chunk <= 37; chunk += 5) {
			run_chunked(in, chunked, 200, width, 1, chunk);
			CHECK(memcmp(whole, chunked, 200) == 0,
				"chunk size %d changed the result for N=%d",
				chunk, width);
		}
	}
}

static void test_matches_reference(void)
{
	uint8_t in[256], got[256], want[256];
	int width, trial, i;

	srand(4321);
	for (width = 0; width <= 20; width++) {
		for (trial = 0; trial < 40; trial++) {
			for (i = 0; i < 256; i++)
				in[i] = (uint8_t)(rand() & 1);
			reference(in, want, 256, width);
			run_chunked(in, got, 256, width, 1, 256);
			if (memcmp(got, want, 256) != 0) {
				for (i = 0; i < 256; i++)
					if (got[i] != want[i])
						break;
				CHECK(0, "reference mismatch N=%d trial=%d at %d (%d vs %d)",
					width, trial, i, got[i], want[i]);
			}
		}
	}
}

static void test_channels_are_independent(void)
{
	uint8_t in[64 * 2], out[64 * 2];
	struct sr_logic_filter_state st;
	uint8_t widths[SR_LOGIC_FILTER_MAX_CHANNELS];
	int i;

	/*
	 * Channel 0 filtered with N=4, channel 1 unfiltered. A two sample
	 * pulse on both must vanish on channel 0 and survive on channel 1.
	 */
	memset(widths, 0, sizeof(widths));
	widths[0] = 4;
	sr_logic_filter_reset(&st, widths, 16, 2);

	memset(in, 0, sizeof(in));
	for (i = 20; i < 22; i++) {
		in[i * 2 + 0] |= 0x01;   /* channel 0 high, bit 0 */
		in[i * 2 + 0] |= 0x02;   /* channel 1 high, bit 1 */
	}

	run_chunked(in, out, 64, 4, 2, 64);

	for (i = 0; i < 64; i++) {
		int ch0 = out[i * 2 + 0] & 0x01;
		int ch1 = out[i * 2 + 0] & 0x02;
		CHECK(ch0 == 0, "channel 0 pulse survived at %d", i);
		CHECK((ch1 != 0) == (i >= 20 && i < 22),
			"channel 1 must keep its pulse, index %d", i);
	}
}

static void test_widths_are_per_channel(void)
{
	uint8_t in[64 * 2], out[64 * 2];
	struct sr_logic_filter_state st;
	uint8_t widths[SR_LOGIC_FILTER_MAX_CHANNELS];
	int i;

	/*
	 * Two filtered channels with different widths. A five sample pulse must
	 * vanish on the channel set to 10 and survive on the one set to 1: the
	 * wider channel must not hold the narrower one back.
	 */
	memset(widths, 0, sizeof(widths));
	widths[0] = 10;
	widths[1] = 1;
	sr_logic_filter_reset(&st, widths, 16, 2);
	CHECK(st.lag == 10, "lag must follow the widest width, got %u",
		(unsigned)st.lag);

	memset(in, 0, sizeof(in));
	for (i = 20; i < 25; i++) {
		in[i * 2 + 0] |= 0x01;   /* channel 0 high */
		in[i * 2 + 0] |= 0x02;   /* channel 1 high */
	}

	run_chunked_widths(in, out, 64, widths, 16, 2, 7);

	for (i = 0; i < 64; i++) {
		int ch0 = out[i * 2 + 0] & 0x01;
		int ch1 = out[i * 2 + 0] & 0x02;
		CHECK(ch0 == 0, "channel 0 (N=10) pulse survived at %d", i);
		CHECK((ch1 != 0) == (i >= 20 && i < 25),
			"channel 1 (N=1) must keep its 5 sample pulse, index %d", i);
	}
}

static void test_narrow_width_keeps_short_pulse(void)
{
	uint8_t in[64], out[64];
	struct sr_logic_filter_state st;
	uint8_t widths[SR_LOGIC_FILTER_MAX_CHANNELS];
	int i;

	/*
	 * Width 2 must drop a pulse of 2 and keep one of 3. This is the
	 * off-by-one the rule "N or shorter disappears" rests on.
	 */
	memset(widths, 0, sizeof(widths));
	widths[0] = 2;
	sr_logic_filter_reset(&st, widths, 8, 1);

	memset(in, 0, sizeof(in));
	in[10] = 1; in[11] = 1;                    /* 2 samples: gone */
	for (i = 30; i < 33; i++) in[i] = 1;        /* 3 samples: stays */

	run_chunked_widths(in, out, 64, widths, 8, 1, 5);

	for (i = 0; i < 64; i++) {
		if (i >= 10 && i < 12)
			CHECK(out[i] == 0, "2 sample pulse survived at %d", i);
		else if (i >= 30 && i < 33)
			CHECK(out[i] == 1, "3 sample pulse lost at %d", i);
		else
			CHECK(out[i] == 0, "unexpected level at %d", i);
	}
}

/* Every width above zero in the same run: each channel on its own width. */
static void test_mixed_widths_random(void)
{
	uint8_t in[256 * 2], out[256 * 2], want[256 * 2];
	uint8_t widths[SR_LOGIC_FILTER_MAX_CHANNELS];
	unsigned int w[16];
	unsigned int maxw = 0;
	int i;

	srand(4242);
	memset(widths, 0, sizeof(widths));
	for (i = 0; i < 16; i++) {
		w[i] = (unsigned int)(rand() % 8);   /* 0..7, several enabled */
		widths[i] = (uint8_t)w[i];
		if (w[i] > maxw)
			maxw = w[i];
	}

	for (i = 0; i < 256; i++) {
		in[i * 2 + 0] = (uint8_t)rand();
		in[i * 2 + 1] = (uint8_t)rand();
	}

	reference_multiwidth(in, want, 256, w, 2);
	run_chunked_widths(in, out, 256, widths, 16, 2, 9);

	/*
	 * Only what the filter could settle: the last `lag` samples have no
	 * data after them to judge them and are covered by the tail test.
	 */
	for (i = 0; i < 256 - (int)maxw; i++) {
		const int a = out[i * 2 + 0] | (out[i * 2 + 1] << 8);
		const int b = want[i * 2 + 0] | (want[i * 2 + 1] << 8);

		CHECK(a == b, "mixed widths differ at %d: got %04x want %04x",
			i, a, b);
	}
}

/*
 * The last `lag` samples of a stream have nothing after them to judge them, and
 * both the filter and the definition above leave them at the last settled
 * level. That tail is checked separately so that a real disagreement inside
 * the stream is not hidden by it.
 */
static void test_mixed_widths_tail(void)
{
	uint8_t in[256 * 2], out[256 * 2];
	uint8_t widths[SR_LOGIC_FILTER_MAX_CHANNELS];
	struct sr_logic_filter_state st;
	unsigned int maxw = 0;
	int i;

	srand(4242);
	memset(widths, 0, sizeof(widths));
	for (i = 0; i < 16; i++) {
		unsigned int w = (unsigned int)(rand() % 8);

		widths[i] = (uint8_t)w;
		if (w > maxw)
			maxw = w;
	}

	for (i = 0; i < 256; i++) {
		in[i * 2 + 0] = (uint8_t)rand();
		in[i * 2 + 1] = (uint8_t)rand();
	}

	run_chunked_widths(in, out, 256, widths, 16, 2, 11);

	sr_logic_filter_reset(&st, widths, 16, 2);
	for (i = 0; i < 256; i++) {
		uint16_t got = (uint16_t)(out[i * 2] | (out[i * 2 + 1] << 8));

		if (i + maxw < 255)
			continue;
		CHECK((got & ~st.enabled) ==
			((in[i * 2] | (in[i * 2 + 1] << 8)) & ~st.enabled),
			"tail channel with width 0 changed at %d", i);
	}
}

static void test_unit_size_two(void)
{
	uint8_t in[128], out[128];
	int i;

	/* Same sequence, one sample per two bytes, high byte must stay put. */
	srand(777);
	for (i = 0; i < 64; i++) {
		in[i * 2] = (uint8_t)(rand() & 1);
		in[i * 2 + 1] = 0;
	}

	run_chunked(in, out, 64, 3, 2, 64);
	for (i = 0; i < 64; i++) {
		CHECK(out[i * 2] <= 1, "sample %d has bits above channel 0", i);
		CHECK(out[i * 2 + 1] == 0, "unit_size 2 must not touch the high byte");
	}
}

/*
 * A caller that only wants the state moved on (the trigger filter feeds
 * blocks with dst == NULL) must get the same state as one that keeps the
 * output: same counts, same carry, same history.
 */
static void test_dst_null_keeps_state(void)
{
	uint8_t in[512 * 2];
	uint8_t out[512 * 2];
	struct sr_logic_filter_state a, b;
	uint8_t widths[SR_LOGIC_FILTER_MAX_CHANNELS];
	int trial, unit, width, c, i, k, wi;
	static const int wt[] = { 1, 6, 11, 25, 60, 100 };

	srand(20261221);
	for (trial = 0; trial < 6; trial++) {
		for (unit = 1; unit <= 2; unit++) {
			for (wi = 0; wi < 6; wi++) {
				width = wt[wi];
				memset(widths, 0, sizeof(widths));
				for (c = 0; c < 16; c++)
					widths[c] = (wi & 1) ?
						(uint8_t)((c + trial) % (width + 1)) :
						(uint8_t)width;
				for (i = 0; i < 512 * 2; i++)
					in[i] = (uint8_t)rand();

				sr_logic_filter_reset(&a, widths, 16, (unsigned int)unit);
				sr_logic_filter_reset(&b, widths, 16, (unsigned int)unit);

				for (k = 0; k < 512; k += 73) {
					uint64_t n = (uint64_t)(512 - k < 73 ? 512 - k : 73);
					uint64_t wa = sr_logic_filter_transform(&a,
						in + (size_t)k * unit, out, n,
						(unsigned int)unit);
					uint64_t wb = sr_logic_filter_transform(&b,
						in + (size_t)k * unit, NULL, n,
						(unsigned int)unit);

					CHECK(wa == wb,
						"dst NULL: written %llu vs %llu (unit %d width %d)",
						(unsigned long long)wa,
						(unsigned long long)wb, unit, width);
				}
				CHECK(a.last_y == b.last_y,
					"dst NULL: carry %04x vs %04x (unit %d width %d)",
					a.last_y, b.last_y, unit, width);
				CHECK(a.pos == b.pos && a.hist_n == b.hist_n,
					"dst NULL: position/history length differ");
				CHECK(memcmp(a.hist, b.hist, sizeof(a.hist)) == 0,
					"dst NULL: history differs (unit %d width %d)",
					unit, width);
			}
		}
	}
}

/*
 * An 8-channel reference for the wide-width test (one byte a sample, all
 * eight bits judged on the same width).
 */
static void reference_8ch(const uint8_t *in, uint8_t *out, int n,
			  unsigned int width)
{
	int t, c, k;

	memset(out, 0, (size_t)n);
	for (t = 0; t < n; t++) {
		for (c = 0; c < 8; c++) {
			const int here = (in[t] >> c) & 1;
			int uniform = 1;
			int value;

			for (k = 1; k <= (int)width; k++) {
				if (t + k >= n ||
				    ((in[t + k] >> c) & 1) != here) {
					uniform = 0;
					break;
				}
			}
			if (uniform)
				value = here;
			else if (t > 0)
				value = (out[t - 1] >> c) & 1;
			else
				value = here;
			if (value)
				out[t] |= (uint8_t)(1u << c);
		}
	}
}

/*
 * Wide uniform widths go through the sliding-window mask builder: every
 * channel on the same width from 16 up to the maximum, random data, several
 * chunk sizes, compared with the definition. Then a subset of channels only,
 * and two large widths mixed (which keeps the pair loop).
 */
static void test_wide_uniform_widths(void)
{
	uint8_t in[384 * 2], out[384 * 2], want[384 * 2];
	uint8_t widths[SR_LOGIC_FILTER_MAX_CHANNELS];
	unsigned int w[16];
	static const unsigned int wide[] = { 16, 17, 24, 33, 50, 64, 99, 100 };
	static const int chunks[] = { 384, 73, 300, 5 };
	int i, ui, wi, ci, bad;
	unsigned int width;

	srand(24680);
	for (i = 0; i < 384 * 2; i++)
		in[i] = (uint8_t)rand();

	for (wi = 0; wi < (int)(sizeof(wide) / sizeof(wide[0])); wi++) {
		width = wide[wi];
		for (i = 0; i < 16; i++)
			w[i] = width;
		memset(widths, (uint8_t)width, sizeof(widths));
		reference_multiwidth(in, want, 384, w, 2);
		for (ci = 0; ci < (int)(sizeof(chunks) / sizeof(chunks[0])); ci++) {
			run_chunked_widths(in, out, 384, widths, 16, 2,
				chunks[ci]);
			bad = 0;
			for (ui = 0; ui < 384 - (int)width; ui++) {
				if (memcmp(out + ui * 2, want + ui * 2, 2)) {
					bad = 1;
					break;
				}
			}
			CHECK(!bad, "wide u16 width %u chunk %d differs at %d",
				width, chunks[ci], ui);
		}

		reference_8ch(in, want, 384, width);
		for (ci = 0; ci < (int)(sizeof(chunks) / sizeof(chunks[0])); ci++) {
			run_chunked_widths(in, out, 384, widths, 16, 1,
				chunks[ci]);
			bad = 0;
			for (ui = 0; ui < 384 - (int)width; ui++) {
				if (out[ui] != want[ui]) {
					bad = 1;
					break;
				}
			}
			CHECK(!bad, "wide u8 width %u chunk %d differs at %d",
				width, chunks[ci], ui);
		}
	}

	/* Every other channel enabled, still one shared width. */
	for (i = 0; i < 16; i++) {
		w[i] = (i & 1) ? 100u : 0u;
		widths[i] = (uint8_t)w[i];
	}
	reference_multiwidth(in, want, 384, w, 2);
	run_chunked_widths(in, out, 384, widths, 16, 2, 77);
	for (ui = 0; ui < 384 - 100; ui++)
		CHECK(memcmp(out + ui * 2, want + ui * 2, 2) == 0,
			"wide partial-channel uniform differs at %d", ui);

	/* Two different large widths: the pair loop stays. */
	for (i = 0; i < 16; i++) {
		w[i] = (i < 8) ? 100u : 60u;
		widths[i] = (uint8_t)w[i];
	}
	reference_multiwidth(in, want, 384, w, 2);
	run_chunked_widths(in, out, 384, widths, 16, 2, 41);
	for (ui = 0; ui < 384 - 100; ui++)
		CHECK(memcmp(out + ui * 2, want + ui * 2, 2) == 0,
			"wide mixed widths differ at %d", ui);
}

int main(void)
{
	test_disabled_is_identity();
	test_short_pulse_vanishes();
	test_width_plus_one_survives_in_place();
	test_boundary_exact();
	test_chunk_independence();
	test_matches_reference();
	test_channels_are_independent();
	test_widths_are_per_channel();
	test_narrow_width_keeps_short_pulse();
	test_mixed_widths_random();
	test_mixed_widths_tail();
	test_unit_size_two();
	test_dst_null_keeps_state();
	test_wide_uniform_widths();

	printf("%d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
