/*
 * This file is part of the LogicAnalyzer project.
 *
 * Copyright (C) 2026 WeAct Studio
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * Per-channel glitch filter for logic samples.
 *
 * The rule is stated on the output: y[t] takes the level that the following
 * width+1 raw samples share, and holds the previous output when they do not
 * share one. A pulse of `width` samples or fewer therefore disappears, while a
 * longer one keeps both its width and its position. Nothing moves in time,
 * which is what lets the trigger mark, the cursors and a decoder agree with
 * each other regardless of the width each channel was given.
 *
 * Per channel bit that is
 *
 *   y[t] = S[t] ? x[t] : y[t-1]
 *   S[t] = AND over k = 1..width of (x[t] ^ x[t+k]) == 0
 *
 * with y[-1] = x[0]: a stream starts from its own first level. A channel that
 * is steady has S = 1 and is passed through; a run of equal samples longer
 * than its width keeps its level and its edges; a run that ends inside its
 * width never sets S and is held off.
 *
 * Computed as a mask and then a chain. S[t] is a plain bitwise reduction over
 * w+1 raw samples with no state in it, which is what lets it be built eight
 * samples at a time with SSE2, and the chain that follows is one
 * y ^= (y ^ x) & S per sample. That makes the cost the same for every input:
 * the run-tracking state machine this replaces spent time per edge and cost
 * 20 to 40 ms/MiB on sixteen channels that all glitch, against about a
 * quarter of a millisecond here, quiet or random.
 *
 * Output trails input by `lag` samples, the widest enabled width: x[t] can
 * only be settled once x[t+lag] has arrived. The state carries the raw
 * samples of the last `lag` positions and the previous output; transform()
 * returns how many samples it wrote and the caller keeps the remainder for the
 * next call, so a caller that streams never has to shift timestamps and a
 * caller that owns a growing buffer simply never publishes its last `lag`
 * samples.
 *
 * Header-only inline on purpose: the driver and the GUI must run the same
 * instructions, and neither a new exported symbol nor an ABI change is worth
 * a shared object here.
 */
#ifndef LIBSIGROK_LOGIC_FILTER_H
#define LIBSIGROK_LOGIC_FILTER_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if defined(__SSE2__) || defined(_M_X64) || \
		(defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#define SR_LOGIC_FILTER_SSE2 1
#include <emmintrin.h>
#endif

/*
 * Wider paths. AVX2 is not part of the x86-64 baseline, so the functions that
 * use it are compiled for it on their own (target attribute) and are only
 * reached after the CPU has been asked. AArch64 always has NEON, so that path
 * is compiled straight in on the ARM builds.
 */
#if defined(__GNUC__) && (defined(__x86_64__) || defined(__i386__)) && \
		!defined(SR_LOGIC_FILTER_NO_AVX2)
#define SR_LOGIC_FILTER_AVX2 1
#include <immintrin.h>
#endif

#if (defined(__aarch64__) || defined(_M_ARM64)) && !defined(SR_LOGIC_FILTER_NO_NEON)
#define SR_LOGIC_FILTER_NEON 1
#include <arm_neon.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Sixteen channels: the buffers are sixteen bit wide, one bit per channel, and
 * the device this was written for has no more. A wider part would need those
 * fields widened rather than the limits below raised.
 */
#define SR_LOGIC_FILTER_MAX_CHANNELS 16
#define SR_LOGIC_FILTER_MAX_WIDTH    100
#define SR_LOGIC_FILTER_SLOTS        (SR_LOGIC_FILTER_MAX_WIDTH + 1)

struct sr_logic_filter_state {
	uint8_t width[SR_LOGIC_FILTER_MAX_CHANNELS];
	uint8_t active;      /* any width above 0 */
	uint8_t lag;         /* widest enabled width, 0 when inactive */
	uint16_t channels;
	uint16_t enabled;    /* channels with a width above 0 */

	/*
	 * need[k]: the channels whose width reaches k. Only these have to see
	 * x[t+k] equal to x[t] before x[t] can be settled; a channel with a
	 * narrower width is not consulted at distance k at all. Entry 0 is
	 * unused.
	 */
	uint16_t need[SR_LOGIC_FILTER_MAX_WIDTH + 1];

	/*
	 * The raw samples that have arrived but are not settled yet: always
	 * the last hist_n samples of the stream, oldest first. hist_n is
	 * `lag` once the stream has produced its first output, and at most
	 * `lag` before that.
	 */
	uint16_t hist[SR_LOGIC_FILTER_SLOTS];
	uint32_t hist_n;

	uint16_t last_y;     /* last output sample; the chain's carry */
	uint64_t pos;        /* raw samples fed so far */
};

static inline void sr_logic_filter_reset(struct sr_logic_filter_state *st,
	const uint8_t *widths, unsigned int channels, unsigned int unit_size)
{
	unsigned int i, k;

	(void)unit_size;
	memset(st, 0, sizeof(*st));
	st->channels = (uint16_t)(channels > SR_LOGIC_FILTER_MAX_CHANNELS
		? SR_LOGIC_FILTER_MAX_CHANNELS : channels);
	if (!st->channels)
		st->channels = SR_LOGIC_FILTER_MAX_CHANNELS;

	for (i = 0; i < st->channels; i++) {
		uint8_t w = widths ? widths[i] : 0;
		if (w > SR_LOGIC_FILTER_MAX_WIDTH)
			w = SR_LOGIC_FILTER_MAX_WIDTH;
		st->width[i] = w;
		if (w) {
			st->active = 1;
			st->enabled = (uint16_t)(st->enabled | (1u << i));
			if (w > st->lag)
				st->lag = w;
			for (k = 1; k <= w; k++)
				st->need[k] = (uint16_t)(st->need[k] | (1u << i));
		}
	}
}

/*
 * Drops everything the filter learned about the stream while keeping the
 * widths. Used when a new capture start must not inherit the tail of the last
 * one, which would otherwise make the first samples of a frame depend on the
 * frame before it.
 */
static inline void sr_logic_filter_restart(struct sr_logic_filter_state *st)
{
	uint8_t widths[SR_LOGIC_FILTER_MAX_CHANNELS];
	unsigned int channels = st->channels;

	memcpy(widths, st->width, sizeof(widths));
	sr_logic_filter_reset(st, widths, channels, 1);
}

static inline uint16_t sr_logic_filter_read(const uint8_t *p, unsigned int unit_size)
{
	if (unit_size >= 2)
		return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
	return p[0];
}

/* Index of the lowest set bit. guards against the call with a zero argument. */
static inline unsigned int sr_ctz16(uint16_t v)
{
#if defined(__GNUC__) || defined(__clang__)
	return (unsigned int)__builtin_ctz((unsigned int)v);
#else
	unsigned int n = 0;

	while (!(v & 1u)) {
		v = (uint16_t)(v >> 1);
		n++;
	}
	return n;
#endif
}

static inline void sr_logic_filter_write(uint8_t *p, unsigned int unit_size, uint16_t v)
{
	p[0] = (uint8_t)(v & 0xFF);
	if (unit_size >= 2)
		p[1] = (uint8_t)(v >> 8);
}

/*
 * 16 bit samples are read straight out of the caller's byte buffer, which has
 * no declared type of its own: say so, so that the compiler does not assume a
 * uint16_t pointer cannot point at it.
 */
#if defined(__GNUC__) || defined(__clang__)
typedef uint16_t sr_filter_u16 __attribute__((may_alias));
#else
typedef uint16_t sr_filter_u16;
#endif


/*
 * The scratch the wide-width path keeps is one set per thread, not one per
 * translation unit: two captures running at the same time (two tabs in the
 * host, two boards on one driver) call the same inline function from two
 * threads, and each caller only holds the lock of its own segment or device.
 */
#if defined(__cplusplus) && __cplusplus >= 201103L
#define SR_FILTER_TLS thread_local
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define SR_FILTER_TLS _Thread_local
#elif defined(__GNUC__) || defined(__clang__)
#define SR_FILTER_TLS __thread
#else
#define SR_FILTER_TLS
#endif

#if defined(SR_LOGIC_FILTER_AVX2)
/*
 * Asked once; the answer cannot change while the process runs. The state is
 * written with the atomic builtins: two captures running at the same time
 * (two tabs in the host, two boards on one driver) call this from two
 * threads, and neither holds a lock the other wants. Both sides write the
 * same answer, so a relaxed load and store are all that is needed.
 */
static inline int sr_logic_filter_have_avx2(void)
{
	static int state;	/* 0 unknown, 1 no, 2 yes */

	if (!__atomic_load_n(&state, __ATOMIC_RELAXED)) {
		const char *const disable = getenv("U3_DISABLE_AVX2");
		int answer;

		/* A non-empty value takes the baseline path, the same answer
		 * instruction_support() gives the GUI. */
		__builtin_cpu_init();
		answer = (!(disable && *disable) &&
				__builtin_cpu_supports("avx2")) ? 2 : 1;
		__atomic_store_n(&state, answer, __ATOMIC_RELAXED);
	}
	return __atomic_load_n(&state, __ATOMIC_RELAXED) == 2;
}

#define SR_FILTER_TARGET_AVX2 __attribute__((target("avx2")))

/*
 * The chain over eight 16-bit lanes held in an SSE register, as a prefix
 * scan. s is the channel mask of those lanes: bit c set means the output
 * takes x, clear means it holds the previous output. Every step is bitwise
 * for that reason - a lane's channels can take different branches.
 *
 * Per channel bit, the output at a lane is the raw bit of the nearest lane
 * at or before it whose s bit is set; a lane that finds none has to take
 * the carry that came into the block. log2(8) rounds of "shift the lanes
 * down by 2^r and select the shifted value into the lanes that do not have
 * a value yet" compute the former, and *has_out reports, per bit, which
 * lanes did find a value inside the block. The caller folds the carry into
 * the lanes whose bit is still clear:
 *
 *	val = (val & has) | (carry & ~has)
 *
 * So the scan does not depend on the carry at all, which is what lets the
 * caller run several blocks of a wide register side by side and only chain
 * the cheap folds.
 */
SR_FILTER_TARGET_AVX2
static inline __m128i sr_filter_scan_u16_8(const __m128i x, const __m128i s,
	__m128i *has_out)
{
	__m128i has = s;
	__m128i val = _mm_and_si128(x, s);

	val = _mm_or_si128(_mm_and_si128(val, has),
		_mm_andnot_si128(has, _mm_slli_si128(val, 2)));
	has = _mm_or_si128(has, _mm_slli_si128(has, 2));
	val = _mm_or_si128(_mm_and_si128(val, has),
		_mm_andnot_si128(has, _mm_slli_si128(val, 4)));
	has = _mm_or_si128(has, _mm_slli_si128(has, 4));
	val = _mm_or_si128(_mm_and_si128(val, has),
		_mm_andnot_si128(has, _mm_slli_si128(val, 8)));
	has = _mm_or_si128(has, _mm_slli_si128(has, 8));
	*has_out = has;
	return val;
}

SR_FILTER_TARGET_AVX2
static inline __m128i sr_filter_fold(const __m128i val, const __m128i has,
	const __m128i carry)
{
	return _mm_or_si128(_mm_and_si128(val, has),
		_mm_andnot_si128(has, carry));
}

/* Broadcast the top 16-bit lane of v to all eight lanes. */
SR_FILTER_TARGET_AVX2
static inline __m128i sr_filter_top_u16_8(const __m128i v)
{
	return _mm_shuffle_epi32(_mm_unpackhi_epi16(v, v), 0xFF);
}

/* Broadcast the top 8-bit lane of v to all sixteen lanes. */
SR_FILTER_TARGET_AVX2
static inline __m128i sr_filter_top_u8_16(const __m128i v)
{
	return _mm_shuffle_epi8(v, _mm_set1_epi8(15));
}

/* The same scan for sixteen 8-bit lanes. */
SR_FILTER_TARGET_AVX2
static inline __m128i sr_filter_scan_u8_16(const __m128i x, const __m128i s,
	__m128i *has_out)
{
	__m128i has = s;
	__m128i val = _mm_and_si128(x, s);

	val = _mm_or_si128(_mm_and_si128(val, has),
		_mm_andnot_si128(has, _mm_slli_si128(val, 1)));
	has = _mm_or_si128(has, _mm_slli_si128(has, 1));
	val = _mm_or_si128(_mm_and_si128(val, has),
		_mm_andnot_si128(has, _mm_slli_si128(val, 2)));
	has = _mm_or_si128(has, _mm_slli_si128(has, 2));
	val = _mm_or_si128(_mm_and_si128(val, has),
		_mm_andnot_si128(has, _mm_slli_si128(val, 4)));
	has = _mm_or_si128(has, _mm_slli_si128(has, 4));
	val = _mm_or_si128(_mm_and_si128(val, has),
		_mm_andnot_si128(has, _mm_slli_si128(val, 8)));
	has = _mm_or_si128(has, _mm_slli_si128(has, 8));
	*has_out = has;
	return val;
}

SR_FILTER_TARGET_AVX2
static inline void sr_filter_store_u16_8(const __m128i v, uint8_t *dst,
	unsigned int unit_size)
{
	if (unit_size == 2) {
		_mm_storeu_si128((__m128i *)(void *)dst, v);
	} else if (unit_size == 1) {
		_mm_storel_epi64((__m128i *)(void *)dst, _mm_packus_epi16(v, v));
	} else {
		uint16_t out[8];
		int j;

		_mm_storeu_si128((__m128i *)(void *)out, v);
		for (j = 0; j < 8; j++)
			sr_logic_filter_write(dst + (size_t)j * unit_size,
				unit_size, out[j]);
	}
}

/*
 * Thirty-two 16-bit lanes per iteration: two 256-bit registers build the
 * pass masks (the same per-lane xor/and/or the SSE2 path does for eight),
 * then the four 128-bit quarters are scanned side by side and only the
 * carry folds and the broadcast of the last output run in sequence.
 */
SR_FILTER_TARGET_AVX2
static inline uint16_t sr_filter_chain_u16_avx2(const sr_filter_u16 *p,
	uint64_t m, unsigned int lag, const uint16_t *need, uint16_t y,
	uint8_t *dst, unsigned int unit_size, const uint16_t *sarr)
{
	const __m256i vall = _mm256_set1_epi16((short)0xFFFF);
	uint64_t i = 0;

	if (m >= 32) {
		__m128i carry = _mm_set1_epi16((short)y);

		for (; i + 32 <= m; i += 32) {
			const __m256i a0 = _mm256_loadu_si256(
				(const __m256i *)(p + i));
			const __m256i a1 = _mm256_loadu_si256(
				(const __m256i *)(p + i + 16));
			__m256i s0, s1;

			if (sarr) {
				s0 = _mm256_loadu_si256((const __m256i *)(sarr + i));
				s1 = _mm256_loadu_si256((const __m256i *)(sarr + i + 16));
			} else {
				__m256i bad0 = _mm256_setzero_si256();
				__m256i bad1 = _mm256_setzero_si256();
				unsigned int k;

				for (k = 1; k <= lag; k++) {
					const __m256i nk = _mm256_set1_epi16((short)need[k]);

					bad0 = _mm256_or_si256(bad0, _mm256_and_si256(nk,
						_mm256_xor_si256(a0, _mm256_loadu_si256(
							(const __m256i *)(p + i + k)))));
					bad1 = _mm256_or_si256(bad1, _mm256_and_si256(nk,
						_mm256_xor_si256(a1, _mm256_loadu_si256(
							(const __m256i *)(p + i + 16 + k)))));
				}
				s0 = _mm256_xor_si256(bad0, vall);
				s1 = _mm256_xor_si256(bad1, vall);
			}

			{
				__m128i h0, h1, h2, h3;
				__m128i v0 = sr_filter_scan_u16_8(
					_mm256_castsi256_si128(a0),
					_mm256_castsi256_si128(s0), &h0);
				__m128i v1 = sr_filter_scan_u16_8(
					_mm256_extracti128_si256(a0, 1),
					_mm256_extracti128_si256(s0, 1), &h1);
				__m128i v2 = sr_filter_scan_u16_8(
					_mm256_castsi256_si128(a1),
					_mm256_castsi256_si128(s1), &h2);
				__m128i v3 = sr_filter_scan_u16_8(
					_mm256_extracti128_si256(a1, 1),
					_mm256_extracti128_si256(s1, 1), &h3);

				v0 = sr_filter_fold(v0, h0, carry);
				v1 = sr_filter_fold(v1, h1, sr_filter_top_u16_8(v0));
				v2 = sr_filter_fold(v2, h2, sr_filter_top_u16_8(v1));
				v3 = sr_filter_fold(v3, h3, sr_filter_top_u16_8(v2));
				carry = sr_filter_top_u16_8(v3);

				if (dst) {
					uint8_t *o = dst + i * unit_size;

					sr_filter_store_u16_8(v0, o, unit_size);
					sr_filter_store_u16_8(v1, o + 8 * unit_size, unit_size);
					sr_filter_store_u16_8(v2, o + 16 * unit_size, unit_size);
					sr_filter_store_u16_8(v3, o + 24 * unit_size, unit_size);
				}
			}
		}
		y = (uint16_t)_mm_extract_epi16(carry, 0);
	}

	/* Tail under 32 samples. */
	for (; i < m; i++) {
		const uint16_t xt = p[i];
		uint16_t sj;

		if (sarr) {
			sj = sarr[i];
		} else {
			uint16_t bad = 0;
			unsigned int k;

			for (k = 1; k <= lag; k++)
				bad = (uint16_t)(bad | ((xt ^ p[i + k]) & need[k]));
			sj = (uint16_t)(~bad);
		}
		y = (uint16_t)((y & ~sj) | (xt & sj));
		if (dst) {
			sr_logic_filter_write(dst + i * unit_size, unit_size, y);
		}
	}

	return y;
}

/*
 * Sixty-four 8-bit lanes per iteration: two 256-bit registers for the
 * masks, four 128-bit quarters scanned side by side.
 */
SR_FILTER_TARGET_AVX2
static inline uint16_t sr_filter_chain_u8_avx2(const uint8_t *p, uint64_t m,
	unsigned int lag, const uint16_t *need, uint16_t y, uint8_t *dst,
	const uint8_t *sarr)
{
	const __m256i vall = _mm256_set1_epi8((char)0xFF);
	uint8_t y8 = (uint8_t)y;
	uint64_t i = 0;

	if (m >= 64) {
		__m128i carry = _mm_set1_epi8((char)y8);

		for (; i + 64 <= m; i += 64) {
			const __m256i a0 = _mm256_loadu_si256(
				(const __m256i *)(p + i));
			const __m256i a1 = _mm256_loadu_si256(
				(const __m256i *)(p + i + 32));
			__m256i s0, s1;

			if (sarr) {
				s0 = _mm256_loadu_si256((const __m256i *)(sarr + i));
				s1 = _mm256_loadu_si256((const __m256i *)(sarr + i + 32));
			} else {
				__m256i bad0 = _mm256_setzero_si256();
				__m256i bad1 = _mm256_setzero_si256();
				unsigned int k;

				for (k = 1; k <= lag; k++) {
					const __m256i nk = _mm256_set1_epi8(
						(char)(need[k] & 0xFF));

					bad0 = _mm256_or_si256(bad0, _mm256_and_si256(nk,
						_mm256_xor_si256(a0, _mm256_loadu_si256(
							(const __m256i *)(p + i + k)))));
					bad1 = _mm256_or_si256(bad1, _mm256_and_si256(nk,
						_mm256_xor_si256(a1, _mm256_loadu_si256(
							(const __m256i *)(p + i + 32 + k)))));
				}
				s0 = _mm256_xor_si256(bad0, vall);
				s1 = _mm256_xor_si256(bad1, vall);
			}

			{
				__m128i h0, h1, h2, h3;
				__m128i v0 = sr_filter_scan_u8_16(
					_mm256_castsi256_si128(a0),
					_mm256_castsi256_si128(s0), &h0);
				__m128i v1 = sr_filter_scan_u8_16(
					_mm256_extracti128_si256(a0, 1),
					_mm256_extracti128_si256(s0, 1), &h1);
				__m128i v2 = sr_filter_scan_u8_16(
					_mm256_castsi256_si128(a1),
					_mm256_castsi256_si128(s1), &h2);
				__m128i v3 = sr_filter_scan_u8_16(
					_mm256_extracti128_si256(a1, 1),
					_mm256_extracti128_si256(s1, 1), &h3);

				v0 = sr_filter_fold(v0, h0, carry);
				v1 = sr_filter_fold(v1, h1, sr_filter_top_u8_16(v0));
				v2 = sr_filter_fold(v2, h2, sr_filter_top_u8_16(v1));
				v3 = sr_filter_fold(v3, h3, sr_filter_top_u8_16(v2));
				carry = sr_filter_top_u8_16(v3);

				if (dst) {
					uint8_t *o = dst + i;

					_mm_storeu_si128((__m128i *)(void *)o, v0);
					_mm_storeu_si128((__m128i *)(void *)(o + 16), v1);
					_mm_storeu_si128((__m128i *)(void *)(o + 32), v2);
					_mm_storeu_si128((__m128i *)(void *)(o + 48), v3);
				}
			}
		}
		y8 = (uint8_t)_mm_extract_epi8(carry, 0);
	}

	/* Tail under 64 samples. */
	for (; i < m; i++) {
		const uint8_t xt = p[i];
		uint8_t sj;

		if (sarr) {
			sj = sarr[i];
		} else {
			uint8_t bad = 0;
			unsigned int k;

			for (k = 1; k <= lag; k++)
				bad = (uint8_t)(bad | ((xt ^ p[i + k]) & (uint8_t)need[k]));
			sj = (uint8_t)(~bad);
		}
		y8 = (uint8_t)((y8 & ~sj) | (xt & sj));
		if (dst)
			dst[i] = y8;
	}

	return (uint16_t)y8;
}
#endif /* SR_LOGIC_FILTER_AVX2 */

#if defined(SR_LOGIC_FILTER_NEON)
/*
 * AArch64 carries NEON in the base architecture, so this path is always
 * compiled in there: no probing, no second copy for a fallback.
 *
 * Same prefix scan as the x86 paths: s is the channel mask, and the lanes
 * whose bit never resolves inside the block take the carry in the fold.
 * vextq with a zero vector shifts the whole register by d lanes (the lanes
 * that fall in from the left are the zeros).
 */
static inline uint16x8_t sr_filter_scan_u16_8_neon(const uint16x8_t x,
	const uint16x8_t s, uint16x8_t *has_out)
{
	const uint16x8_t zero = vdupq_n_u16(0);
	uint16x8_t has = s;
	uint16x8_t val = vandq_u16(x, s);

	val = vbslq_u16(has, val, vextq_u16(zero, val, 7));
	has = vorrq_u16(has, vextq_u16(zero, has, 7));
	val = vbslq_u16(has, val, vextq_u16(zero, val, 6));
	has = vorrq_u16(has, vextq_u16(zero, has, 6));
	val = vbslq_u16(has, val, vextq_u16(zero, val, 4));
	has = vorrq_u16(has, vextq_u16(zero, has, 4));
	*has_out = has;
	return val;
}

static inline uint8x16_t sr_filter_scan_u8_16_neon(const uint8x16_t x,
	const uint8x16_t s, uint8x16_t *has_out)
{
	const uint8x16_t zero = vdupq_n_u8(0);
	uint8x16_t has = s;
	uint8x16_t val = vandq_u8(x, s);

	val = vbslq_u8(has, val, vextq_u8(zero, val, 15));
	has = vorrq_u8(has, vextq_u8(zero, has, 15));
	val = vbslq_u8(has, val, vextq_u8(zero, val, 14));
	has = vorrq_u8(has, vextq_u8(zero, has, 14));
	val = vbslq_u8(has, val, vextq_u8(zero, val, 12));
	has = vorrq_u8(has, vextq_u8(zero, has, 12));
	val = vbslq_u8(has, val, vextq_u8(zero, val, 8));
	has = vorrq_u8(has, vextq_u8(zero, has, 8));
	*has_out = has;
	return val;
}

static inline void sr_filter_store_u16_8_neon(const uint16x8_t v, uint8_t *dst,
	unsigned int unit_size)
{
	if (unit_size == 2) {
		vst1q_u16((uint16_t *)(void *)dst, v);
	} else if (unit_size == 1) {
		vst1_u8(dst, vmovn_u16(v));
	} else {
		uint16_t out[8];

		vst1q_u16(out, v);
		for (int j = 0; j < 8; j++)
			sr_logic_filter_write(dst + (size_t)j * unit_size,
				unit_size, out[j]);
	}
}

/*
 * Thirty-two 16-bit lanes per iteration: four vectors scanned side by side,
 * the carry folded in and passed along with a lane broadcast.
 */
static inline uint16_t sr_filter_chain_u16_neon(const sr_filter_u16 *p,
	uint64_t m, unsigned int lag, const uint16_t *need, uint16_t y,
	uint8_t *dst, unsigned int unit_size, const uint16_t *sarr)
{
	uint64_t i = 0;

	if (m >= 32) {
		uint16x8_t carry = vdupq_n_u16(y);

		for (; i + 32 <= m; i += 32) {
			const uint16x8_t a0 = vld1q_u16(
				(const uint16_t *)(const void *)(p + i));
			const uint16x8_t a1 = vld1q_u16(
				(const uint16_t *)(const void *)(p + i + 8));
			const uint16x8_t a2 = vld1q_u16(
				(const uint16_t *)(const void *)(p + i + 16));
			const uint16x8_t a3 = vld1q_u16(
				(const uint16_t *)(const void *)(p + i + 24));
			uint16x8_t sf0, sf1, sf2, sf3;

			if (sarr) {
				sf0 = vld1q_u16(sarr + i);
				sf1 = vld1q_u16(sarr + i + 8);
				sf2 = vld1q_u16(sarr + i + 16);
				sf3 = vld1q_u16(sarr + i + 24);
			} else {
				uint16x8_t bad0 = vdupq_n_u16(0);
				uint16x8_t bad1 = bad0, bad2 = bad0, bad3 = bad0;
				unsigned int k;

				for (k = 1; k <= lag; k++) {
					const uint16x8_t nk = vdupq_n_u16(need[k]);
					const uint16x8_t d0 = veorq_u16(a0, vld1q_u16(
						(const uint16_t *)(const void *)(p + i + k)));
					const uint16x8_t d1 = veorq_u16(a1, vld1q_u16(
						(const uint16_t *)(const void *)(p + i + 8 + k)));
					const uint16x8_t d2 = veorq_u16(a2, vld1q_u16(
						(const uint16_t *)(const void *)(p + i + 16 + k)));
					const uint16x8_t d3 = veorq_u16(a3, vld1q_u16(
						(const uint16_t *)(const void *)(p + i + 24 + k)));

					bad0 = vorrq_u16(bad0, vandq_u16(nk, d0));
					bad1 = vorrq_u16(bad1, vandq_u16(nk, d1));
					bad2 = vorrq_u16(bad2, vandq_u16(nk, d2));
					bad3 = vorrq_u16(bad3, vandq_u16(nk, d3));
				}
				sf0 = vmvnq_u16(bad0);
				sf1 = vmvnq_u16(bad1);
				sf2 = vmvnq_u16(bad2);
				sf3 = vmvnq_u16(bad3);
			}

			{
				uint16x8_t h0, h1, h2, h3;
				uint16x8_t v0 = sr_filter_scan_u16_8_neon(a0, sf0, &h0);
				uint16x8_t v1 = sr_filter_scan_u16_8_neon(a1, sf1, &h1);
				uint16x8_t v2 = sr_filter_scan_u16_8_neon(a2, sf2, &h2);
				uint16x8_t v3 = sr_filter_scan_u16_8_neon(a3, sf3, &h3);

				v0 = vbslq_u16(h0, v0, carry);
				v1 = vbslq_u16(h1, v1, vdupq_laneq_u16(v0, 7));
				v2 = vbslq_u16(h2, v2, vdupq_laneq_u16(v1, 7));
				v3 = vbslq_u16(h3, v3, vdupq_laneq_u16(v2, 7));
				carry = vdupq_laneq_u16(v3, 7);

				if (dst) {
					uint8_t *o = dst + i * unit_size;

					sr_filter_store_u16_8_neon(v0, o, unit_size);
					sr_filter_store_u16_8_neon(v1, o + 8 * unit_size,
						unit_size);
					sr_filter_store_u16_8_neon(v2, o + 16 * unit_size,
						unit_size);
					sr_filter_store_u16_8_neon(v3, o + 24 * unit_size,
						unit_size);
				}
			}
		}
		y = (uint16_t)vgetq_lane_u16(carry, 0);
	}

	/* Tail under 32 samples. */
	for (; i < m; i++) {
		const uint16_t xt = p[i];
		uint16_t sj;

		if (sarr) {
			sj = sarr[i];
		} else {
			uint16_t bad = 0;
			unsigned int k;

			for (k = 1; k <= lag; k++)
				bad = (uint16_t)(bad | ((xt ^ p[i + k]) & need[k]));
			sj = (uint16_t)(~bad);
		}
		y = (uint16_t)((y & ~sj) | (xt & sj));
		if (dst)
			sr_logic_filter_write(dst + i * unit_size, unit_size, y);
	}
	return y;
}

/*
 * Sixty-four 8-bit lanes per iteration: four 16-byte vectors side by side.
 * need[k] only reaches channel 7 here, so its low byte is enough.
 */
static inline uint16_t sr_filter_chain_u8_neon(const uint8_t *p, uint64_t m,
	unsigned int lag, const uint16_t *need, uint16_t y, uint8_t *dst,
	const uint8_t *sarr)
{
	uint8_t y8 = (uint8_t)y;
	uint8_t nm[SR_LOGIC_FILTER_MAX_WIDTH + 1];
	uint64_t i = 0;

	for (unsigned int k = 1; k <= lag; k++)
		nm[k] = (uint8_t)need[k];

	if (m >= 64) {
		uint8x16_t carry = vdupq_n_u8(y8);

		for (; i + 64 <= m; i += 64) {
			const uint8x16_t a0 = vld1q_u8(p + i);
			const uint8x16_t a1 = vld1q_u8(p + i + 16);
			const uint8x16_t a2 = vld1q_u8(p + i + 32);
			const uint8x16_t a3 = vld1q_u8(p + i + 48);
			uint8x16_t sf0, sf1, sf2, sf3;

			if (sarr) {
				sf0 = vld1q_u8(sarr + i);
				sf1 = vld1q_u8(sarr + i + 16);
				sf2 = vld1q_u8(sarr + i + 32);
				sf3 = vld1q_u8(sarr + i + 48);
			} else {
				uint8x16_t bad0 = vdupq_n_u8(0);
				uint8x16_t bad1 = bad0, bad2 = bad0, bad3 = bad0;
				unsigned int k;

				for (k = 1; k <= lag; k++) {
					const uint8x16_t nk = vdupq_n_u8(nm[k]);
					const uint8x16_t d0 = veorq_u8(a0, vld1q_u8(p + i + k));
					const uint8x16_t d1 = veorq_u8(a1, vld1q_u8(p + i + 16 + k));
					const uint8x16_t d2 = veorq_u8(a2, vld1q_u8(p + i + 32 + k));
					const uint8x16_t d3 = veorq_u8(a3, vld1q_u8(p + i + 48 + k));

					bad0 = vorrq_u8(bad0, vandq_u8(nk, d0));
					bad1 = vorrq_u8(bad1, vandq_u8(nk, d1));
					bad2 = vorrq_u8(bad2, vandq_u8(nk, d2));
					bad3 = vorrq_u8(bad3, vandq_u8(nk, d3));
				}
				sf0 = vmvnq_u8(bad0);
				sf1 = vmvnq_u8(bad1);
				sf2 = vmvnq_u8(bad2);
				sf3 = vmvnq_u8(bad3);
			}

			{
				uint8x16_t h0, h1, h2, h3;
				uint8x16_t v0 = sr_filter_scan_u8_16_neon(a0, sf0, &h0);
				uint8x16_t v1 = sr_filter_scan_u8_16_neon(a1, sf1, &h1);
				uint8x16_t v2 = sr_filter_scan_u8_16_neon(a2, sf2, &h2);
				uint8x16_t v3 = sr_filter_scan_u8_16_neon(a3, sf3, &h3);

				v0 = vbslq_u8(h0, v0, carry);
				v1 = vbslq_u8(h1, v1, vdupq_laneq_u8(v0, 15));
				v2 = vbslq_u8(h2, v2, vdupq_laneq_u8(v1, 15));
				v3 = vbslq_u8(h3, v3, vdupq_laneq_u8(v2, 15));
				carry = vdupq_laneq_u8(v3, 15);

				if (dst) {
					vst1q_u8(dst + i, v0);
					vst1q_u8(dst + i + 16, v1);
					vst1q_u8(dst + i + 32, v2);
					vst1q_u8(dst + i + 48, v3);
				}
			}
		}
		y8 = vgetq_lane_u8(carry, 0);
	}

	/* Tail under 64 samples. */
	for (; i < m; i++) {
		const uint8_t xt = p[i];
		uint8_t sj;

		if (sarr) {
			sj = sarr[i];
		} else {
			uint8_t bad = 0;
			unsigned int k;

			for (k = 1; k <= lag; k++)
				bad = (uint8_t)(bad | ((xt ^ p[i + k]) & (uint8_t)need[k]));
			sj = (uint8_t)(~bad);
		}
		y8 = (uint8_t)((y8 & ~sj) | (xt & sj));
		if (dst)
			dst[i] = y8;
	}
	return (uint16_t)y8;
}
#endif /* SR_LOGIC_FILTER_NEON */

#if defined(SR_LOGIC_FILTER_SSE2)
/*
 * The SSE2 fallback (x86-64 without AVX2, and the i386 builds) gets the same
 * prefix scan as the wider paths: eight 16-bit lanes or sixteen 8-bit lanes
 * to a register, all of it plain SSE2 - the fold is a bitwise select, no
 * blend instruction needed.
 */
static inline __m128i sr_filter_scan_u16_8_s2(const __m128i x, const __m128i s,
	__m128i *has_out)
{
	__m128i has = s;
	__m128i val = _mm_and_si128(x, s);

	val = _mm_or_si128(_mm_and_si128(val, has),
		_mm_andnot_si128(has, _mm_slli_si128(val, 2)));
	has = _mm_or_si128(has, _mm_slli_si128(has, 2));
	val = _mm_or_si128(_mm_and_si128(val, has),
		_mm_andnot_si128(has, _mm_slli_si128(val, 4)));
	has = _mm_or_si128(has, _mm_slli_si128(has, 4));
	val = _mm_or_si128(_mm_and_si128(val, has),
		_mm_andnot_si128(has, _mm_slli_si128(val, 8)));
	has = _mm_or_si128(has, _mm_slli_si128(has, 8));
	*has_out = has;
	return val;
}

static inline __m128i sr_filter_scan_u8_16_s2(const __m128i x, const __m128i s,
	__m128i *has_out)
{
	__m128i has = s;
	__m128i val = _mm_and_si128(x, s);

	val = _mm_or_si128(_mm_and_si128(val, has),
		_mm_andnot_si128(has, _mm_slli_si128(val, 1)));
	has = _mm_or_si128(has, _mm_slli_si128(has, 1));
	val = _mm_or_si128(_mm_and_si128(val, has),
		_mm_andnot_si128(has, _mm_slli_si128(val, 2)));
	has = _mm_or_si128(has, _mm_slli_si128(has, 2));
	val = _mm_or_si128(_mm_and_si128(val, has),
		_mm_andnot_si128(has, _mm_slli_si128(val, 4)));
	has = _mm_or_si128(has, _mm_slli_si128(has, 4));
	val = _mm_or_si128(_mm_and_si128(val, has),
		_mm_andnot_si128(has, _mm_slli_si128(val, 8)));
	has = _mm_or_si128(has, _mm_slli_si128(has, 8));
	*has_out = has;
	return val;
}

static inline __m128i sr_filter_fold_s2(const __m128i val, const __m128i has,
	const __m128i carry)
{
	return _mm_or_si128(_mm_and_si128(val, has),
		_mm_andnot_si128(has, carry));
}

static inline __m128i sr_filter_top_u16_8_s2(const __m128i v)
{
	return _mm_shuffle_epi32(_mm_unpackhi_epi16(v, v), 0xFF);
}

static inline __m128i sr_filter_top_u8_16_s2(const __m128i v)
{
	__m128i t = _mm_srli_si128(v, 15);

	t = _mm_unpacklo_epi8(t, t);
	t = _mm_shufflelo_epi16(t, 0);
	return _mm_shuffle_epi32(t, 0);
}

static inline void sr_filter_store_u16_8_s2(const __m128i v, uint8_t *dst,
	unsigned int unit_size)
{
	if (unit_size == 2) {
		_mm_storeu_si128((__m128i *)(void *)dst, v);
	} else if (unit_size == 1) {
		_mm_storel_epi64((__m128i *)(void *)dst, _mm_packus_epi16(v, v));
	} else {
		uint16_t out[8];

		_mm_storeu_si128((__m128i *)(void *)out, v);
		for (int j = 0; j < 8; j++)
			sr_logic_filter_write(dst + (size_t)j * unit_size,
				unit_size, out[j]);
	}
}
#endif /* SR_LOGIC_FILTER_SSE2 */

/*
 * Large-lag path. With every enabled channel on the same width the pass
 * mask is a sliding-window OR of the edges:
 *
 *	e[i] = x[i+1] ^ x[i]
 *	bad[t] = (e[t] | e[t+1] | ... | e[t+lag-1]) & mask
 *
 * (x[t] differs from x[t+k] for some k <= lag exactly when one of those
 * edges is set: the XOR along the way is nonzero for some prefix iff some
 * edge is). Filling that window by doubling takes O(log lag) passes over
 * the block instead of the O(lag) pair loop of the small-width path, which
 * is what makes a width of 100 about as cheap as a width of 10. The mask
 * array built here is what the chain loops consume instead of their pair
 * loop; when the widths differ the pair loop stays.
 *
 * The doubling runs on tiles that stay in the second level cache: over the
 * whole slice every level pass would walk the slice again (log lag passes
 * over megabytes, memory bound), while a 16 Ki sample tile is a few tens of
 * kilobytes and never leaves the cache.
 */
#define SR_FILTER_SLIDING_MIN 16
#define SR_FILTER_SLIDING_TILE 16384

static inline int sr_filter_uniform_mask(const uint16_t *need, unsigned int lag,
	uint16_t *mask_out)
{
	const uint16_t m0 = need[1];
	unsigned int k;

	if (!m0)
		return 0;
	for (k = 2; k <= lag; k++)
		if (need[k] != m0)
			return 0;
	*mask_out = m0;
	return 1;
}

/*
 * Grow-only scratch for the sliding path: two doubling levels of `count`
 * entries, one set per thread (SR_FILTER_TLS). A plain static per
 * translation unit was shared by every segment and every board in the
 * process: two captures filtering at the same time wrote the same
 * buffers. NULL when the allocation fails, and the caller falls back to
 * the pair loop.
 */
static inline uint16_t *sr_filter_scratch_u16(size_t count)
{
	static SR_FILTER_TLS uint16_t *p;
	static SR_FILTER_TLS size_t cap;

	if (cap < count) {
		free(p);
		p = (uint16_t *)malloc(count * sizeof(uint16_t) * 2);
		cap = p ? count : 0;
	}
	return p;
}

static inline uint16_t *sr_filter_out_u16(size_t count)
{
	static SR_FILTER_TLS uint16_t *p;
	static SR_FILTER_TLS size_t cap;

	if (cap < count) {
		free(p);
		p = (uint16_t *)malloc(count * sizeof(uint16_t));
		cap = p ? count : 0;
	}
	return p;
}

static inline const uint16_t *sr_filter_sliding_masks_u16(const sr_filter_u16 *p,
	uint64_t m, unsigned int lag, uint16_t mask)
{
	const uint64_t tile = SR_FILTER_SLIDING_TILE;
	const uint64_t max_edges = tile + lag - 1;
	uint64_t span = 1, r, i, t, base;
	unsigned int levels = 0, j;
	uint16_t *a, *b, *out;

	while ((span << 1) <= lag) {
		span <<= 1;
		levels++;
	}

	a = sr_filter_scratch_u16((size_t)max_edges);
	out = sr_filter_out_u16((size_t)m);
	if (!a || !out)
		return NULL;
	b = a + max_edges;
	r = lag - span;

	for (base = 0; base < m; base += tile) {
		const uint64_t T = (m - base) < tile ? (m - base) : tile;
		const uint64_t nt = T + lag - 1;
		const uint16_t *tp = (const uint16_t *)(const void *)(p + base);
		uint16_t *cur = a, *nxt = b;

		for (i = 0; i < nt; i++)
			a[i] = (uint16_t)(tp[i] ^ tp[i + 1]);

		for (j = 0; j < levels; j++) {
			const uint64_t len = nt - 2 * (1u << j) + 1;
			const uint64_t half = 1u << j;

			for (i = 0; i < len; i++)
				nxt[i] = (uint16_t)(cur[i] | cur[i + half]);
			{
				uint16_t *tmp = cur;

				cur = nxt;
				nxt = tmp;
			}
		}

		for (t = 0; t < T; t++)
			out[base + t] = (uint16_t)(((cur[t] | cur[t + r]) &
				mask) ^ 0xFFFF);
	}
	return out;
}

static inline uint8_t *sr_filter_scratch_u8(size_t count)
{
	static SR_FILTER_TLS uint8_t *p;
	static SR_FILTER_TLS size_t cap;

	if (cap < count) {
		free(p);
		p = (uint8_t *)malloc(count * 2);
		cap = p ? count : 0;
	}
	return p;
}

static inline uint8_t *sr_filter_out_u8(size_t count)
{
	static SR_FILTER_TLS uint8_t *p;
	static SR_FILTER_TLS size_t cap;

	if (cap < count) {
		free(p);
		p = (uint8_t *)malloc(count);
		cap = p ? count : 0;
	}
	return p;
}

static inline const uint8_t *sr_filter_sliding_masks_u8(const uint8_t *p,
	uint64_t m, unsigned int lag, uint8_t mask)
{
	const uint64_t tile = SR_FILTER_SLIDING_TILE;
	const uint64_t max_edges = tile + lag - 1;
	uint64_t span = 1, r, i, t, base;
	unsigned int levels = 0, j;
	uint8_t *a, *b, *out;

	while ((span << 1) <= lag) {
		span <<= 1;
		levels++;
	}

	a = sr_filter_scratch_u8((size_t)max_edges);
	out = sr_filter_out_u8((size_t)m);
	if (!a || !out)
		return NULL;
	b = a + max_edges;
	r = lag - span;

	for (base = 0; base < m; base += tile) {
		const uint64_t T = (m - base) < tile ? (m - base) : tile;
		const uint64_t nt = T + lag - 1;
		const uint8_t *tp = p + base;
		uint8_t *cur = a, *nxt = b;

		for (i = 0; i < nt; i++)
			a[i] = (uint8_t)(tp[i] ^ tp[i + 1]);

		for (j = 0; j < levels; j++) {
			const uint64_t len = nt - 2 * (1u << j) + 1;
			const uint64_t half = 1u << j;

			for (i = 0; i < len; i++)
				nxt[i] = (uint8_t)(cur[i] | cur[i + half]);
			{
				uint8_t *tmp = cur;

				cur = nxt;
				nxt = tmp;
			}
		}

		for (t = 0; t < T; t++)
			out[base + t] = (uint8_t)(((cur[t] | cur[t + r]) &
				mask) ^ 0xFF);
	}
	return out;
}

#if defined(SR_LOGIC_FILTER_AVX2)
/*
 * The same sliding-mask builders with AVX2 intrinsics: sixteen 16-bit (or
 * thirty-two 8-bit) lanes a pass. The plain loops are left to the compiler,
 * which stays on 128-bit vectors here.
 */
SR_FILTER_TARGET_AVX2
static inline const uint16_t *sr_filter_sliding_masks_u16_avx2(
	const sr_filter_u16 *p, uint64_t m, unsigned int lag, uint16_t mask)
{
	const uint64_t tile = SR_FILTER_SLIDING_TILE;
	const uint64_t max_edges = tile + lag - 1;
	uint64_t span = 1, r, i, t, base;
	unsigned int levels = 0, j;
	uint16_t *a, *b, *out;
	const __m256i vmask = _mm256_set1_epi16((short)mask);
	const __m256i vall = _mm256_set1_epi16((short)0xFFFF);

	while ((span << 1) <= lag) {
		span <<= 1;
		levels++;
	}

	a = sr_filter_scratch_u16((size_t)max_edges);
	out = sr_filter_out_u16((size_t)m);
	if (!a || !out)
		return NULL;
	b = a + max_edges;
	r = lag - span;

	for (base = 0; base < m; base += tile) {
		const uint64_t T = (m - base) < tile ? (m - base) : tile;
		const uint64_t nt = T + lag - 1;
		const uint16_t *tp = (const uint16_t *)(const void *)(p + base);
		uint16_t *cur = a, *nxt = b;

		for (i = 0; i + 16 <= nt; i += 16) {
			const __m256i x0 = _mm256_loadu_si256(
				(const __m256i *)(const void *)(tp + i));
			const __m256i x1 = _mm256_loadu_si256(
				(const __m256i *)(const void *)(tp + i + 1));

			_mm256_storeu_si256((__m256i *)(void *)(a + i),
				_mm256_xor_si256(x0, x1));
		}
		for (; i < nt; i++)
			a[i] = (uint16_t)(tp[i] ^ tp[i + 1]);

		for (j = 0; j < levels; j++) {
			const uint64_t half = 1u << j;
			const uint64_t len = nt - 2 * half + 1;

			for (i = 0; i + 16 <= len; i += 16) {
				const __m256i u = _mm256_loadu_si256(
					(const __m256i *)(const void *)(cur + i));
				const __m256i v = _mm256_loadu_si256(
					(const __m256i *)(const void *)(cur + i + half));

				_mm256_storeu_si256((__m256i *)(void *)(nxt + i),
					_mm256_or_si256(u, v));
			}
			for (; i < len; i++)
				nxt[i] = (uint16_t)(cur[i] | cur[i + half]);
			{
				uint16_t *tmp = cur;

				cur = nxt;
				nxt = tmp;
			}
		}

		for (t = 0; t + 16 <= T; t += 16) {
			const __m256i u = _mm256_loadu_si256(
				(const __m256i *)(const void *)(cur + t));
			const __m256i v = _mm256_loadu_si256(
				(const __m256i *)(const void *)(cur + t + r));
			const __m256i w = _mm256_and_si256(_mm256_or_si256(u, v),
				vmask);

			_mm256_storeu_si256((__m256i *)(void *)(out + base + t),
				_mm256_xor_si256(w, vall));
		}
		for (; t < T; t++)
			out[base + t] = (uint16_t)(((cur[t] | cur[t + r]) &
				mask) ^ 0xFFFF);
	}
	return out;
}

SR_FILTER_TARGET_AVX2
static inline const uint8_t *sr_filter_sliding_masks_u8_avx2(const uint8_t *p,
	uint64_t m, unsigned int lag, uint8_t mask)
{
	const uint64_t tile = SR_FILTER_SLIDING_TILE;
	const uint64_t max_edges = tile + lag - 1;
	uint64_t span = 1, r, i, t, base;
	unsigned int levels = 0, j;
	uint8_t *a, *b, *out;
	const __m256i vmask = _mm256_set1_epi8((char)mask);
	const __m256i vall = _mm256_set1_epi8((char)0xFF);

	while ((span << 1) <= lag) {
		span <<= 1;
		levels++;
	}

	a = sr_filter_scratch_u8((size_t)max_edges);
	out = sr_filter_out_u8((size_t)m);
	if (!a || !out)
		return NULL;
	b = a + max_edges;
	r = lag - span;

	for (base = 0; base < m; base += tile) {
		const uint64_t T = (m - base) < tile ? (m - base) : tile;
		const uint64_t nt = T + lag - 1;
		const uint8_t *tp = p + base;
		uint8_t *cur = a, *nxt = b;

		for (i = 0; i + 32 <= nt; i += 32) {
			const __m256i x0 = _mm256_loadu_si256(
				(const __m256i *)(const void *)(tp + i));
			const __m256i x1 = _mm256_loadu_si256(
				(const __m256i *)(const void *)(tp + i + 1));

			_mm256_storeu_si256((__m256i *)(void *)(a + i),
				_mm256_xor_si256(x0, x1));
		}
		for (; i < nt; i++)
			a[i] = (uint8_t)(tp[i] ^ tp[i + 1]);

		for (j = 0; j < levels; j++) {
			const uint64_t half = 1u << j;
			const uint64_t len = nt - 2 * half + 1;

			for (i = 0; i + 32 <= len; i += 32) {
				const __m256i u = _mm256_loadu_si256(
					(const __m256i *)(const void *)(cur + i));
				const __m256i v = _mm256_loadu_si256(
					(const __m256i *)(const void *)(cur + i + half));

				_mm256_storeu_si256((__m256i *)(void *)(nxt + i),
					_mm256_or_si256(u, v));
			}
			for (; i < len; i++)
				nxt[i] = (uint8_t)(cur[i] | cur[i + half]);
			{
				uint8_t *tmp = cur;

				cur = nxt;
				nxt = tmp;
			}
		}

		for (t = 0; t + 32 <= T; t += 32) {
			const __m256i u = _mm256_loadu_si256(
				(const __m256i *)(const void *)(cur + t));
			const __m256i v = _mm256_loadu_si256(
				(const __m256i *)(const void *)(cur + t + r));
			const __m256i w = _mm256_and_si256(_mm256_or_si256(u, v),
				vmask);

			_mm256_storeu_si256((__m256i *)(void *)(out + base + t),
				_mm256_xor_si256(w, vall));
		}
		for (; t < T; t++)
			out[base + t] = (uint8_t)(((cur[t] | cur[t + r]) &
				mask) ^ 0xFF);
	}
	return out;
}

#endif /* SR_LOGIC_FILTER_AVX2 */

/*
 * Settle m outputs from a contiguous array of 16 bit samples, p[0..m-1+lag].
 * `y` is the previous output, the chain's carry; the last output is returned.
 * dst, when not NULL, receives the m outputs as unit_size sized samples.
 */
static inline uint16_t sr_filter_chain_u16(const sr_filter_u16 *p, uint64_t m,
		unsigned int lag, const uint16_t *need, uint16_t y, uint8_t *dst,
		unsigned int unit_size)
{
	uint64_t i = 0;
	uint8_t *o = dst;
	const uint16_t *sarr = NULL;

	if (lag >= SR_FILTER_SLIDING_MIN) {
		uint16_t um;

		if (sr_filter_uniform_mask(need, lag, &um)) {
#if defined(SR_LOGIC_FILTER_AVX2)
			if (sr_logic_filter_have_avx2())
				sarr = sr_filter_sliding_masks_u16_avx2(p, m,
					lag, um);
			else
#endif
			sarr = sr_filter_sliding_masks_u16(p, m, lag, um);
		}
	}

#if defined(SR_LOGIC_FILTER_AVX2)
	if (sr_logic_filter_have_avx2())
		return sr_filter_chain_u16_avx2(p, m, lag, need, y, dst,
			unit_size, sarr);
#endif
#if defined(SR_LOGIC_FILTER_NEON)
	return sr_filter_chain_u16_neon(p, m, lag, need, y, dst, unit_size,
		sarr);
#endif

#ifdef SR_LOGIC_FILTER_SSE2
	{
		const __m128i vall = _mm_set1_epi16((short)0xFFFF);
		__m128i carry = _mm_set1_epi16((short)y);

		for (; i + 8 <= m; i += 8) {
			const __m128i a = _mm_loadu_si128((const __m128i *)(p + i));
			__m128i bad = _mm_setzero_si128();
			__m128i s8;
			__m128i has;
			__m128i val;
			unsigned int k;

			if (sarr) {
				s8 = _mm_loadu_si128((const __m128i *)(sarr + i));
			} else {
				for (k = 1; k <= lag; k++) {
					const __m128i d = _mm_xor_si128(a,
						_mm_loadu_si128((const __m128i *)(p + i + k)));
					bad = _mm_or_si128(bad,
						_mm_and_si128(d, _mm_set1_epi16((short)need[k])));
				}
				/* ~bad, per bit: the pass mask of the eight lanes. */
				s8 = _mm_xor_si128(bad, vall);
			}

			val = sr_filter_scan_u16_8_s2(a, s8, &has);
			val = sr_filter_fold_s2(val, has, carry);
			carry = sr_filter_top_u16_8_s2(val);

			if (o) {
				sr_filter_store_u16_8_s2(val, o, unit_size);
				o += 8 * unit_size;
			}
		}
		/* Lane 0 from the low 32 bits: SSE2, where pextrw is not
		 * available to the compiler on every baseline toolchain. */
		y = (uint16_t)_mm_cvtsi128_si32(carry);
	}
#endif

	for (; i < m; i++) {
		const uint16_t xt = p[i];
		uint16_t sj;

		if (sarr) {
			sj = sarr[i];
		} else {
			uint16_t bad = 0;
			unsigned int k;

			for (k = 1; k <= lag; k++)
				bad = (uint16_t)(bad | ((xt ^ p[i + k]) & need[k]));
			sj = (uint16_t)(~bad);
		}
		y = (uint16_t)((y & ~sj) | (xt & sj));
		if (o) {
			sr_logic_filter_write(o, unit_size, y);
			o += unit_size;
		}
	}

	return y;
}/*
 * The same chain for 8 bit samples (eight channels, one byte a sample), read
 * as a plain uint8_t array: sixteen samples to a register. The masks of
 * need[] only reach channel 7 here, the bits above are never set in a byte.
 */
static inline uint16_t sr_filter_chain_u8(const uint8_t *p, uint64_t m,
		unsigned int lag, const uint16_t *need, uint16_t y, uint8_t *dst)
{
	uint64_t i = 0;
	uint8_t y8 = (uint8_t)y;
	const uint8_t *sarr = NULL;

	if (lag >= SR_FILTER_SLIDING_MIN) {
		uint16_t um;

		if (sr_filter_uniform_mask(need, lag, &um)) {
#if defined(SR_LOGIC_FILTER_AVX2)
			if (sr_logic_filter_have_avx2())
				sarr = sr_filter_sliding_masks_u8_avx2(p, m, lag,
					(uint8_t)um);
			else
#endif
			sarr = sr_filter_sliding_masks_u8(p, m, lag, (uint8_t)um);
		}
	}

#if defined(SR_LOGIC_FILTER_AVX2)
	if (sr_logic_filter_have_avx2())
		return sr_filter_chain_u8_avx2(p, m, lag, need, y, dst, sarr);
#endif
#if defined(SR_LOGIC_FILTER_NEON)
	return sr_filter_chain_u8_neon(p, m, lag, need, y, dst, sarr);
#endif

#ifdef SR_LOGIC_FILTER_SSE2
	{
		const __m128i vall = _mm_set1_epi8((char)0xFF);
		__m128i carry = _mm_set1_epi8((char)y8);

		for (; i + 16 <= m; i += 16) {
			const __m128i a = _mm_loadu_si128((const __m128i *)(p + i));
			__m128i bad = _mm_setzero_si128();
			__m128i s8;
			__m128i has;
			__m128i val;
			unsigned int k;

			if (sarr) {
				s8 = _mm_loadu_si128((const __m128i *)(sarr + i));
			} else {
				for (k = 1; k <= lag; k++) {
					const __m128i d = _mm_xor_si128(a,
						_mm_loadu_si128((const __m128i *)(p + i + k)));
					bad = _mm_or_si128(bad, _mm_and_si128(d,
						_mm_set1_epi8((char)(need[k] & 0xFF))));
				}
				s8 = _mm_xor_si128(bad, vall);
			}

			val = sr_filter_scan_u8_16_s2(a, s8, &has);
			val = sr_filter_fold_s2(val, has, carry);
			carry = sr_filter_top_u8_16_s2(val);

			if (dst)
				_mm_storeu_si128((__m128i *)(void *)(dst + i), val);
		}
		y8 = (uint8_t)_mm_cvtsi128_si32(carry);
	}
#endif

	for (; i < m; i++) {
		const uint8_t xt = p[i];
		uint8_t sj;

		if (sarr) {
			sj = sarr[i];
		} else {
			uint8_t bad = 0;
			unsigned int k;

			for (k = 1; k <= lag; k++)
				bad = (uint8_t)(bad | ((xt ^ p[i + k]) & (uint8_t)need[k]));
			sj = (uint8_t)(~bad);
		}
		y8 = (uint8_t)((y8 & ~sj) | (xt & sj));
		if (dst)
			dst[i] = y8;
	}

	return (uint16_t)y8;
}/* The same chain over samples of any unit_size, read bytewise. */
static inline uint16_t sr_filter_chain_generic(const uint8_t *p, uint64_t m,
		unsigned int lag, const uint16_t *need, uint16_t y, uint8_t *dst,
		unsigned int unit_size)
{
	uint64_t i;

	for (i = 0; i < m; i++) {
		const uint16_t xt = sr_logic_filter_read(p + i * unit_size, unit_size);
		uint16_t bad = 0, sj;
		unsigned int k;

		for (k = 1; k <= lag; k++)
			bad = (uint16_t)(bad | ((xt ^ sr_logic_filter_read(
				p + (i + k) * unit_size, unit_size)) & need[k]));
		sj = (uint16_t)(~bad);
		y = (uint16_t)((y & ~sj) | (xt & sj));
		if (dst)
			sr_logic_filter_write(dst + i * unit_size, unit_size, y);
	}

	return y;
}

/*
 * Feeds `samples` samples through the filter, writing at most that many to dst
 * and returning the count actually written. dst[0] corresponds to the oldest
 * sample this call could settle, not to src[0]; the caller advances its output
 * position by the return value. Samples that cannot be settled yet stay in the
 * state and come out on a later call.
 */
static inline uint64_t sr_logic_filter_transform(struct sr_logic_filter_state *st,
	const uint8_t *src, uint8_t *dst, uint64_t samples, unsigned int unit_size)
{
	const unsigned int lag = st->lag;
	uint64_t total, m, b, c, i;
	uint16_t y;

	if (!st->active) {
		if (dst && dst != src && samples)
			memcpy(dst, src, (size_t)(samples * unit_size));
		return samples;
	}

	if (!samples)
		return 0;

	/*
	 * A stream starts from its own first level: y[-1] is x[0], so the
	 * first output is x[0] whatever S[0] says. Seeding the carry with the
	 * first sample is all that rule needs here.
	 */
	if (st->pos == 0)
		st->last_y = sr_logic_filter_read(src, unit_size);

	total = (uint64_t)st->hist_n + samples;
	if (total <= lag) {
		/* Not enough after the first sample to settle anything yet. */
		const uint32_t room = (uint32_t)(SR_LOGIC_FILTER_SLOTS - st->hist_n);

		/* room >= samples follows from total <= lag; the bound is spelt
		 * out so that the compiler can see the array access is in range. */
		for (i = 0; i < samples && i < room; i++)
			st->hist[st->hist_n + i] =
				sr_logic_filter_read(src + i * unit_size, unit_size);
		st->hist_n += (uint32_t)samples;
		st->pos += samples;
		return 0;
	}

	m = total - lag;                        /* outputs this call settles */
	b = st->hist_n < m ? st->hist_n : m;    /* ... whose window opens in the history */
	c = m - b;                              /* ... whose window sits entirely in src */
	y = st->last_y;

	if (b) {
		/*
		 * The first b windows start in the history and end in src. They
		 * are judged in a small prefix buffer: at most 2*lag samples.
		 */
		uint16_t pre[2 * SR_LOGIC_FILTER_SLOTS];
		const uint64_t pre_len = b + lag;

		for (i = 0; i < st->hist_n; i++)
			pre[i] = st->hist[i];
		for (i = st->hist_n; i < pre_len; i++)
			pre[i] = sr_logic_filter_read(src + (i - st->hist_n) * unit_size,
				unit_size);

		y = sr_filter_chain_u16(pre, b, lag, st->need, y, dst, unit_size);
	}

	if (c) {
		uint8_t *d = dst ? dst + b * unit_size : NULL;

		if (unit_size == 2)
			/* 16 bit samples are a plain uint16 array: masks eight at a time. */
			y = sr_filter_chain_u16((const sr_filter_u16 *)(const void *)src, c,
				lag, st->need, y, d, unit_size);
		else if (unit_size == 1)
			/* 8 bit samples: sixteen to a register. */
			y = sr_filter_chain_u8(src, c, lag, st->need, y, d);
		else
			y = sr_filter_chain_generic(src, c, lag, st->need, y, d, unit_size);
	}

	st->last_y = y;
	st->pos += samples;

	/* What stays pending is the last `lag` samples of what has arrived. */
	if (samples >= lag) {
		for (i = 0; i < lag; i++)
			st->hist[i] = sr_logic_filter_read(
				src + (samples - lag + i) * unit_size, unit_size);
	} else {
		const uint64_t old_keep = (uint64_t)st->hist_n - m;

		for (i = 0; i < old_keep; i++)
			st->hist[i] = st->hist[m + i];
		for (i = 0; i < samples; i++)
			st->hist[old_keep + i] = sr_logic_filter_read(
				src + i * unit_size, unit_size);
	}
	st->hist_n = lag;

	return m;
}
#ifdef __cplusplus
}
#endif

#endif