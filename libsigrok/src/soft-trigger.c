/*
 * This file is part of the libsigrok project.
 *
 * Copyright (C) 2014 Bert Vermeulen <bert@biot.com>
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

#include <config.h>
#include <string.h>
#include <libsigrok/libsigrok.h>
#include "libsigrok-internal.h"

/** @cond PRIVATE */
#define LOG_PREFIX "soft-trigger"
/** @endcond */

/*
 * One trigger stage, with its matches folded into masks over the bits of a
 * sample.
 *
 * The scan used to walk the match list for every sample and call
 * logic_check_match() once per match, a few dozen instructions per sample.
 * At 200 MHz over sixteen channels there are 200 million samples a second,
 * which is about the whole budget a core has for the read loop once the
 * transfer itself is paid for. Every condition a match can express is a bit
 * test on the sample, compared against the previous sample or not, so a
 * stage can be judged with a handful of bitwise operations per sample
 * instead: the masks are built once when the stage is entered and the loop
 * only tests the sample against them.
 *
 * zero_one_*: the bits in zero_one_mask must read zero_one_value.
 * rising_falling_*: the bits in rising_falling_mask must have changed since
 *   the previous sample and now read rising_falling_value (1 rising, 0
 *   falling).
 * edge_mask: the bits in edge_mask must have changed since the previous
 *   sample, either way.
 *
 * A channel may carry more than one match in a stage. They are ANDed, as
 * they were when each was judged on its own: a channel whose matches cannot
 * all hold at once (rising and falling on the same channel, for instance,
 * which is how an always-false condition is written) marks the whole stage
 * never_match.
 */
struct trigger_mask_value {
	uint64_t zero_one_mask;
	uint64_t zero_one_value;
	uint64_t rising_falling_mask;
	uint64_t rising_falling_value;
	uint64_t edge_mask;
	gboolean never_match;
};

/*
 * The four (previous, current) pairs a channel's bit can be in, as a bit
 * mask: bit n stands for previous = n >> 1 and current = n & 1.
 */
#define TRIG_PAIR(prev, cur)	(1u << (((prev) << 1) | (cur)))

/*
 * Fold one stage's matches into masks. Returns SR_OK, or a negative value
 * when the stage cannot be evaluated: no matches at all, a channel outside
 * the sample, or a match type that is not a logic level or an edge.
 */
static int build_trigger_match_masks(struct sr_trigger_stage *stage,
		struct trigger_mask_value *masks, int unitsize)
{
	uint8_t allowed[64];
	struct sr_trigger_match *match;
	GSList *m;
	unsigned int i, bits;
	int idx, bit;
	uint8_t want;

	memset(masks, 0, sizeof(*masks));

	if (!stage || !stage->matches || unitsize < 1 || unitsize > 8)
		return SR_ERR_ARG;

	bits = (unsigned int)unitsize * 8;

	/* A channel without a match allows every pair. */
	memset(allowed, 0x0F, sizeof(allowed));

	for (m = stage->matches; m; m = m->next) {
		match = m->data;
		if (!match || !match->channel || !match->channel->enabled)
			/* Ignore disabled channels with a trigger. */
			continue;

		idx = match->channel->index;
		if (idx < 0 || idx >= (int)bits) {
			/*
			 * A channel the sample cannot carry: the stage can never be
			 * true. That is the answer the scan gave before (it read
			 * whatever bit the index pointed at); an error return here
			 * would be taken by the callers for "no match yet".
			 */
			masks->never_match = TRUE;
			continue;
		}

		switch (match->match) {
		case SR_TRIGGER_ZERO:
			want = TRIG_PAIR(0, 0) | TRIG_PAIR(1, 0);
			break;
		case SR_TRIGGER_ONE:
			want = TRIG_PAIR(0, 1) | TRIG_PAIR(1, 1);
			break;
		case SR_TRIGGER_RISING:
			want = TRIG_PAIR(0, 1);
			break;
		case SR_TRIGGER_FALLING:
			want = TRIG_PAIR(1, 0);
			break;
		case SR_TRIGGER_EDGE:
			want = TRIG_PAIR(0, 1) | TRIG_PAIR(1, 0);
			break;
		default:
			/*
			 * Not a level and not an edge: the stage never matches, as
			 * it never did. Do not turn it into an error the caller
			 * would read as "not triggered yet" for good.
			 */
			masks->never_match = TRUE;
			continue;
		}

		allowed[idx] &= want;
	}

	for (i = 0; i < bits; i++) {
		/*
		 * stl_load_sample() hands back a 64-bit word with channel i in
		 * bit i on either endianness, so that is the bit to set here.
		 */
		bit = (int)i;
		switch (allowed[i]) {
		case 0x0F:
			/* Unconstrained. */
			break;
		case TRIG_PAIR(0, 0) | TRIG_PAIR(1, 0):		/* level 0 */
			masks->zero_one_mask |= 1ULL << bit;
			break;
		case TRIG_PAIR(0, 1) | TRIG_PAIR(1, 1):		/* level 1 */
			masks->zero_one_mask |= 1ULL << bit;
			masks->zero_one_value |= 1ULL << bit;
			break;
		case TRIG_PAIR(0, 1):				/* rising */
			masks->rising_falling_mask |= 1ULL << bit;
			masks->rising_falling_value |= 1ULL << bit;
			break;
		case TRIG_PAIR(1, 0):				/* falling */
			masks->rising_falling_mask |= 1ULL << bit;
			break;
		case TRIG_PAIR(0, 1) | TRIG_PAIR(1, 0):		/* either edge */
			masks->edge_mask |= 1ULL << bit;
			break;
		default:
			/* The matches on this channel contradict each other. */
			masks->never_match = TRUE;
			break;
		}
	}

	return SR_OK;
}

SR_PRIV int logic_channel_unitsize(GSList *channels)
{
	int number = 0;
	struct sr_channel *channel;
	GSList *l;

	for (l = channels; l; l = l->next) {
		channel = l->data;
		if (channel->type == SR_CHANNEL_LOGIC)
			number++;
	}

	return (number + 7) / 8;
}

SR_PRIV struct soft_trigger_logic *soft_trigger_logic_new(
		const struct sr_dev_inst *sdi, struct sr_trigger *trigger,
		uint64_t pre_trigger_samples, int unitsize, gboolean arm_when_full)
{
	struct soft_trigger_logic *stl;

	stl = g_malloc0(sizeof(struct soft_trigger_logic));
	stl->sdi = sdi;
	stl->trigger = trigger;
	/*
	 * The width a sample costs on the wire is not always what the channel
	 * count says: a driver may send eight of sixteen channels one byte at
	 * a time. Use the width the caller reports when it has one.
	 */
	stl->unitsize = unitsize > 0 ? unitsize : logic_channel_unitsize(sdi->channels);
	stl->prev_sample = g_malloc0(stl->unitsize);
	stl->pre_trigger_size = (size_t)stl->unitsize * (size_t)pre_trigger_samples;
	stl->pre_trigger_buffer = g_try_malloc(stl->pre_trigger_size);
	if (pre_trigger_samples > 0 && !stl->pre_trigger_buffer) {
		/*
		 * Error out if g_try_malloc() failed (or was invoked as
		 * g_try_malloc(0)) *and* more than 0 pretrigger samples
		 * were requested.
		 */
		soft_trigger_logic_free(stl);
		return NULL;
	}
	stl->pre_trigger_head = stl->pre_trigger_buffer;
	stl->arm_after_samples = arm_when_full ? (uint64_t)pre_trigger_samples : 0;
	stl->samples_until_armed = stl->arm_after_samples;

	if (stl->pre_trigger_size > 0 && !stl->pre_trigger_buffer) {
		soft_trigger_logic_free(stl);
		return NULL;
	}

	return stl;
}

SR_PRIV void soft_trigger_logic_set_filter(struct soft_trigger_logic *stl,
		const uint8_t *widths, unsigned int channels)
{
	if (!stl)
		return;

	stl->filter_on = 0;
	stl->filter_lag = 0;
	memset(&stl->filter, 0, sizeof(stl->filter));

	if (!widths)
		return;

	/*
	 * A trigger with more than one stage rewinds the scan when a later stage
	 * fails, and the samples it rewinds over would go through the filter a
	 * second time. There is no cheap way to rewind the filter with them, so
	 * the condition is judged on the raw signal instead of judging it
	 * wrongly. The samples themselves are still filtered when asked for.
	 */
	if (stl->trigger && g_slist_length(stl->trigger->stages) > 1) {
		sr_warn("A trigger with %d stages is judged on the raw signal; "
			"the glitch filter applies to the samples only",
			g_slist_length(stl->trigger->stages));
		return;
	}

	sr_logic_filter_reset(&stl->filter, widths,
		channels ? channels : SR_LOGIC_FILTER_MAX_CHANNELS,
		(unsigned int)stl->unitsize);
	stl->filter_on = stl->filter.active;
	stl->filter_lag = stl->filter.lag;
}

/*
 * Start a new frame: drop the pre-trigger window and the stage counters,
 * otherwise the first trigger of the next frame fires on the previous one's
 * leftovers and reports a pre-trigger depth it never had.
 */
SR_PRIV void soft_trigger_logic_reset(struct soft_trigger_logic *stl)
{
	if (!stl)
		return;

	stl->cur_stage = 0;
	stl->count = 0;
	stl->pre_trigger_fill = 0;
	stl->pre_trigger_head = stl->pre_trigger_buffer;
	stl->samples_until_armed = stl->arm_after_samples;
	memset(stl->prev_sample, 0, stl->unitsize);
	/*
	 * Clear what the filter learned but keep its widths, so a new frame
	 * starts from its own first sample instead of inheriting the level the
	 * previous frame ended on.
	 */
	if (stl->filter_on)
		sr_logic_filter_restart(&stl->filter);
}

SR_PRIV void soft_trigger_logic_free(struct soft_trigger_logic *stl)
{
	g_free(stl->pre_trigger_buffer);
	g_free(stl->prev_sample);
	g_free(stl->filter_buf);
	g_free(stl);
}

static void pre_trigger_append(struct soft_trigger_logic *stl,
		uint8_t *buf, int len)
{
	size_t n;

	if (len <= 0)
		return;

	n = (size_t)len;

	/* Avoid uselessly copying more than the pre-trigger size. */
	if (n > stl->pre_trigger_size) {
		buf += n - stl->pre_trigger_size;
		n = stl->pre_trigger_size;
	}

	/* Update the filling level of the pre-trigger circular buffer. */
	stl->pre_trigger_fill = MIN(stl->pre_trigger_fill + n,
	                            stl->pre_trigger_size);

	/* Actually copy data to the pre-trigger circular buffer. */
	while (n > 0) {
		size_t size = MIN((size_t)(stl->pre_trigger_buffer
		                           + stl->pre_trigger_size
		                           - stl->pre_trigger_head), n);

		memcpy(stl->pre_trigger_head, buf, size);
		stl->pre_trigger_head += size;
		if (stl->pre_trigger_head >= stl->pre_trigger_buffer
		                             + stl->pre_trigger_size)
			stl->pre_trigger_head = stl->pre_trigger_buffer;
		buf += size;
		n -= size;
	}
}

/*
 * Hand at most max_bytes of the pre-trigger window to the session, and count
 * the samples that was into *samples_sent.
 *
 * The window can be handed over in several calls: a caller that sets the
 * deferred send gets the match from soft_trigger_logic_check() first and then
 * slices the window itself, so that it can go on reading its device in
 * between. Sent in one go, a window of half a gigabyte keeps the driver from
 * reading for as long as the host takes to store it.
 */
SR_PRIV gsize soft_trigger_logic_send_pre_trigger(struct soft_trigger_logic *stl,
		gsize max_bytes, guint64 *samples_sent)
{
	struct sr_datafeed_packet packet;
	struct sr_datafeed_logic logic;
	gsize sent = 0;

	if (!stl || stl->pre_trigger_fill == 0 ||
			max_bytes < (gsize)stl->unitsize)
		return 0;

	/*
	 * Clear the whole packet: status is read by the datafeed consumers, and
	 * a stack garbage value there makes them drop the pre-trigger block.
	 */
	memset(&packet, 0, sizeof(packet));
	packet.type = SR_DF_LOGIC;
	packet.payload = &logic;
	logic.unitsize = stl->unitsize;

	/*
	 * Where the window starts is settled once, when the trigger fires
	 * (soft_trigger_logic_check()): a buffer that is not full is handed
	 * over from its first byte. It must not be decided here, per call -
	 * the caller sends the window in slices, and after the first slice
	 * `fill` is below `size` even for a full window, so a rewind on every
	 * call sent the front of the buffer again from the second slice on.
	 */
	while (stl->pre_trigger_fill > 0 && sent < max_bytes) {
		size_t size = MIN((size_t)(stl->pre_trigger_buffer
		                           + stl->pre_trigger_size
		                           - stl->pre_trigger_head),
		                  stl->pre_trigger_fill);
		gsize room = max_bytes - sent;

		if (size > room) {
			/* Cut at a whole sample: the stream has to stay aligned. */
			room -= room % (gsize)stl->unitsize;
			size = (size_t)room;
		}
		if (size == 0)
			break;

		logic.length = size;
		logic.data = stl->pre_trigger_head;
		sr_session_send(stl->sdi, &packet);

		stl->pre_trigger_head += size;
		if (stl->pre_trigger_head >= stl->pre_trigger_buffer
		                             + stl->pre_trigger_size)
			stl->pre_trigger_head = stl->pre_trigger_buffer;
		stl->pre_trigger_fill -= size;
		sent += size;
		if (samples_sent)
			*samples_sent += size / stl->unitsize;

		sr_dbg("stl: pre_trigger_send: chunk %zu bytes, pre_trigger_samples %llu",
			size,
			samples_sent ? (unsigned long long)*samples_sent : 0ULL);
	}

	return sent;
}

SR_PRIV gsize soft_trigger_logic_pre_trigger_pending(
		const struct soft_trigger_logic *stl)
{
	return (stl && stl->pre_trigger_fill > 0)
		? (gsize)stl->pre_trigger_fill : 0;
}

SR_PRIV void soft_trigger_logic_set_deferred_send(struct soft_trigger_logic *stl,
		gboolean on)
{
	if (stl)
		stl->defer_send = on;
}

/*
 * The whole window in one go: what the drivers that do not slice it use.
 */
static void pre_trigger_send(struct soft_trigger_logic *stl,
		uint64_t *pre_trigger_samples)
{
	guint64 samples = 0;

	if (pre_trigger_samples)
		*pre_trigger_samples = 0;

	sr_dbg("stl: pre_trigger_send: fill %zu of %zu, unitsize %d",
		stl->pre_trigger_fill, stl->pre_trigger_size, stl->unitsize);

	while (soft_trigger_logic_send_pre_trigger(stl,
			(gsize)stl->pre_trigger_fill, &samples) > 0)
		;

	if (pre_trigger_samples)
		*pre_trigger_samples = samples;
}


/*
 * ---------------------------------------------------------------------------
 * The sample scan
 *
 * A stage's matches are folded into masks (build_trigger_match_masks()), so
 * what a sample has to do is a handful of bit tests:
 *
 *	(v & zo_m) == zo_v
 *	((prev ^ v) & rf_m) == rf_m  &&  (v & rf_m) == rf_v
 *	((prev ^ v) & e_m) == e_m
 *
 * Those are per-lane operations that do not interact between samples, which
 * is what a SIMD register is for: one register holds a block of samples, the
 * same tests run on all of them at once, and the first lane whose tests all
 * come out true is the hit. SSE2 is part of the x86-64 baseline; AVX2 is
 * asked for at run time and used when the CPU has it. Every path returns
 * what the scalar loop would have returned - the masks mean the same in all
 * of them.
 * ---------------------------------------------------------------------------
 */

static inline uint64_t stl_load_sample(const uint8_t *p, int us)
{
	uint64_t v = 0;
#if G_BYTE_ORDER == G_LITTLE_ENDIAN
	memcpy(&v, p, (size_t)us);
#else
	/*
	 * On a big endian host the memcpy would put the first byte at the
	 * top of the word and reverse the channel order within every
	 * byte. Assemble little endian byte order instead, the one the
	 * masks are built for (channel i is bit i).
	 */
	int i;

	for (i = 0; i < us; i++)
		v |= (uint64_t)p[i] << (8 * i);
#endif
	return v;
}

static inline gboolean stl_sample_matches(uint64_t value, uint64_t prev,
		const struct trigger_mask_value *m)
{
	if (m->zero_one_mask && (value & m->zero_one_mask) != m->zero_one_value)
		return FALSE;
	if (m->rising_falling_mask &&
			(((prev ^ value) & m->rising_falling_mask) != m->rising_falling_mask ||
			 (value & m->rising_falling_mask) != m->rising_falling_value))
		return FALSE;
	if (m->edge_mask && ((prev ^ value) & m->edge_mask) != m->edge_mask)
		return FALSE;
	return TRUE;
}

#if G_BYTE_ORDER == G_LITTLE_ENDIAN
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#define STL_HAVE_SSE2 1
#include <emmintrin.h>
#endif
#if defined(__GNUC__) && (defined(__x86_64__) || defined(__i386__)) && !defined(STL_NO_AVX2)
#define STL_HAVE_AVX2 1
#include <immintrin.h>
#endif

#if defined(__aarch64__) || defined(_M_ARM64)
#define STL_HAVE_NEON 1
#include <arm_neon.h>
#endif
#endif

/*
 * Index of the lowest set bit of a non-zero mask. The x86 vector scans
 * below are the only users; the fallback keeps compilers without the
 * builtin (MSVC) building the baseline path.
 */
static inline int stl_ctz32(unsigned int v)
{
#if defined(__GNUC__) || defined(__clang__)
	return __builtin_ctz(v);
#else
	int n = 0;

	while (!(v & 1u)) {
		v >>= 1;
		n++;
	}
	return n;
#endif
}

#if defined(STL_HAVE_SSE2)
/*
 * Eight 16-bit samples (16 channels) per block. p points at the first sample
 * of the range; the sample before it has to be readable, because each lane's
 * "previous sample" is loaded one sample back from the block.
 * Returns the index of the first matching sample in [0, n), or n.
 */
static int stl_scan_sse2_u16(const uint8_t *p, int n,
		const struct trigger_mask_value *m)
{
	const __m128i zo_m = _mm_set1_epi16((short)(uint16_t)m->zero_one_mask);
	const __m128i zo_v = _mm_set1_epi16((short)(uint16_t)m->zero_one_value);
	const __m128i rf_m = _mm_set1_epi16((short)(uint16_t)m->rising_falling_mask);
	const __m128i rf_v = _mm_set1_epi16((short)(uint16_t)m->rising_falling_value);
	const __m128i e_m = _mm_set1_epi16((short)(uint16_t)m->edge_mask);
	int i = 0;
	uint64_t prev;

	for (; i + 8 <= n; i += 8) {
		const __m128i v = _mm_loadu_si128((const __m128i *)(p + (size_t)i * 2));
		const __m128i pv = _mm_loadu_si128((const __m128i *)(p + (size_t)i * 2 - 2));
		const __m128i x = _mm_xor_si128(v, pv);
		__m128i ok = _mm_cmpeq_epi16(_mm_and_si128(v, zo_m), zo_v);
		int lanes;

		ok = _mm_and_si128(ok, _mm_cmpeq_epi16(_mm_and_si128(x, rf_m), rf_m));
		ok = _mm_and_si128(ok, _mm_cmpeq_epi16(_mm_and_si128(v, rf_m), rf_v));
		ok = _mm_and_si128(ok, _mm_cmpeq_epi16(_mm_and_si128(x, e_m), e_m));

		lanes = _mm_movemask_epi8(ok);
		if (lanes)
			return i + (stl_ctz32((unsigned int)lanes) >> 1);
	}

	prev = stl_load_sample(p + (size_t)i * 2 - 2, 2);
	for (; i < n; i++) {
		uint64_t value = stl_load_sample(p + (size_t)i * 2, 2);

		if (stl_sample_matches(value, prev, m))
			return i;
		prev = value;
	}
	return n;
}

/* Sixteen 8-bit samples (8 channels) per block. */
static int stl_scan_sse2_u8(const uint8_t *p, int n,
		const struct trigger_mask_value *m)
{
	const __m128i zo_m = _mm_set1_epi8((char)(uint8_t)m->zero_one_mask);
	const __m128i zo_v = _mm_set1_epi8((char)(uint8_t)m->zero_one_value);
	const __m128i rf_m = _mm_set1_epi8((char)(uint8_t)m->rising_falling_mask);
	const __m128i rf_v = _mm_set1_epi8((char)(uint8_t)m->rising_falling_value);
	const __m128i e_m = _mm_set1_epi8((char)(uint8_t)m->edge_mask);
	int i = 0;
	uint64_t prev;

	for (; i + 16 <= n; i += 16) {
		const __m128i v = _mm_loadu_si128((const __m128i *)(p + i));
		const __m128i pv = _mm_loadu_si128((const __m128i *)(p + i - 1));
		const __m128i x = _mm_xor_si128(v, pv);
		__m128i ok = _mm_cmpeq_epi8(_mm_and_si128(v, zo_m), zo_v);
		int lanes;

		ok = _mm_and_si128(ok, _mm_cmpeq_epi8(_mm_and_si128(x, rf_m), rf_m));
		ok = _mm_and_si128(ok, _mm_cmpeq_epi8(_mm_and_si128(v, rf_m), rf_v));
		ok = _mm_and_si128(ok, _mm_cmpeq_epi8(_mm_and_si128(x, e_m), e_m));

		lanes = _mm_movemask_epi8(ok);
		if (lanes)
			return i + stl_ctz32((unsigned int)lanes);
	}

	prev = stl_load_sample(p + i - 1, 1);
	for (; i < n; i++) {
		uint64_t value = p[i];

		if (stl_sample_matches(value, prev, m))
			return i;
		prev = value;
	}
	return n;
}
#endif /* STL_HAVE_SSE2 */

#if defined(STL_HAVE_NEON)
/*
 * AArch64 always carries NEON, so these two are compiled in on the ARM builds
 * and need no probing. Same masks, same answer as the scalar loop: eight
 * 16-bit (or sixteen 8-bit) samples to a vector, the first lane whose four
 * tests all hold is the hit.
 */
static int stl_scan_neon_u16(const uint8_t *p, int n,
		const struct trigger_mask_value *m)
{
	const uint16x8_t zo_m = vdupq_n_u16((uint16_t)m->zero_one_mask);
	const uint16x8_t zo_v = vdupq_n_u16((uint16_t)m->zero_one_value);
	const uint16x8_t rf_m = vdupq_n_u16((uint16_t)m->rising_falling_mask);
	const uint16x8_t rf_v = vdupq_n_u16((uint16_t)m->rising_falling_value);
	const uint16x8_t e_m = vdupq_n_u16((uint16_t)m->edge_mask);
	int i = 0;
	uint64_t prev;

	for (; i + 8 <= n; i += 8) {
		const uint16x8_t v = vld1q_u16((const uint16_t *)(const void *)
			(p + (size_t)i * 2));
		const uint16x8_t pv = vld1q_u16((const uint16_t *)(const void *)
			(p + (size_t)i * 2 - 2));
		const uint16x8_t x = veorq_u16(v, pv);
		uint16x8_t ok = vceqq_u16(vandq_u16(v, zo_m), zo_v);

		ok = vandq_u16(ok, vceqq_u16(vandq_u16(x, rf_m), rf_m));
		ok = vandq_u16(ok, vceqq_u16(vandq_u16(v, rf_m), rf_v));
		ok = vandq_u16(ok, vceqq_u16(vandq_u16(x, e_m), e_m));

		if (vmaxvq_u16(ok) != 0) {
			uint16_t lanes[8];
			int j;

			vst1q_u16(lanes, ok);
			for (j = 0; j < 8; j++)
				if (lanes[j])
					return i + j;
		}
	}

	prev = stl_load_sample(p + (size_t)i * 2 - 2, 2);
	for (; i < n; i++) {
		uint64_t value = stl_load_sample(p + (size_t)i * 2, 2);

		if (stl_sample_matches(value, prev, m))
			return i;
		prev = value;
	}
	return n;
}

/* Sixteen 8-bit samples (8 channels) per block. */
static int stl_scan_neon_u8(const uint8_t *p, int n,
		const struct trigger_mask_value *m)
{
	const uint8x16_t zo_m = vdupq_n_u8((uint8_t)m->zero_one_mask);
	const uint8x16_t zo_v = vdupq_n_u8((uint8_t)m->zero_one_value);
	const uint8x16_t rf_m = vdupq_n_u8((uint8_t)m->rising_falling_mask);
	const uint8x16_t rf_v = vdupq_n_u8((uint8_t)m->rising_falling_value);
	const uint8x16_t e_m = vdupq_n_u8((uint8_t)m->edge_mask);
	int i = 0;
	uint64_t prev;

	for (; i + 16 <= n; i += 16) {
		const uint8x16_t v = vld1q_u8(p + i);
		const uint8x16_t pv = vld1q_u8(p + i - 1);
		const uint8x16_t x = veorq_u8(v, pv);
		uint8x16_t ok = vceqq_u8(vandq_u8(v, zo_m), zo_v);

		ok = vandq_u8(ok, vceqq_u8(vandq_u8(x, rf_m), rf_m));
		ok = vandq_u8(ok, vceqq_u8(vandq_u8(v, rf_m), rf_v));
		ok = vandq_u8(ok, vceqq_u8(vandq_u8(x, e_m), e_m));

		if (vmaxvq_u8(ok) != 0) {
			uint8_t lanes[16];
			int j;

			vst1q_u8(lanes, ok);
			for (j = 0; j < 16; j++)
				if (lanes[j])
					return i + j;
		}
	}

	prev = stl_load_sample(p + i - 1, 1);
	for (; i < n; i++) {
		uint64_t value = p[i];

		if (stl_sample_matches(value, prev, m))
			return i;
		prev = value;
	}
	return n;
}
#endif /* STL_HAVE_NEON */

#if defined(STL_HAVE_AVX2)
/*
 * AVX2 is not part of the baseline, so these two live in functions compiled
 * for it and are only called once the CPU has been asked.
 */
__attribute__((target("avx2")))
static int stl_scan_avx2_u16(const uint8_t *p, int n,
		const struct trigger_mask_value *m)
{
	const __m256i zo_m = _mm256_set1_epi16((short)(uint16_t)m->zero_one_mask);
	const __m256i zo_v = _mm256_set1_epi16((short)(uint16_t)m->zero_one_value);
	const __m256i rf_m = _mm256_set1_epi16((short)(uint16_t)m->rising_falling_mask);
	const __m256i rf_v = _mm256_set1_epi16((short)(uint16_t)m->rising_falling_value);
	const __m256i e_m = _mm256_set1_epi16((short)(uint16_t)m->edge_mask);
	int i = 0;
	uint64_t prev;

	for (; i + 16 <= n; i += 16) {
		const __m256i v = _mm256_loadu_si256((const __m256i *)(p + (size_t)i * 2));
		const __m256i pv = _mm256_loadu_si256((const __m256i *)(p + (size_t)i * 2 - 2));
		const __m256i x = _mm256_xor_si256(v, pv);
		__m256i ok = _mm256_cmpeq_epi16(_mm256_and_si256(v, zo_m), zo_v);
		int lanes;

		ok = _mm256_and_si256(ok, _mm256_cmpeq_epi16(_mm256_and_si256(x, rf_m), rf_m));
		ok = _mm256_and_si256(ok, _mm256_cmpeq_epi16(_mm256_and_si256(v, rf_m), rf_v));
		ok = _mm256_and_si256(ok, _mm256_cmpeq_epi16(_mm256_and_si256(x, e_m), e_m));

		lanes = _mm256_movemask_epi8(ok);
		if (lanes)
			return i + (stl_ctz32((unsigned int)lanes) >> 1);
	}

	prev = stl_load_sample(p + (size_t)i * 2 - 2, 2);
	for (; i < n; i++) {
		uint64_t value = stl_load_sample(p + (size_t)i * 2, 2);

		if (stl_sample_matches(value, prev, m))
			return i;
		prev = value;
	}
	return n;
}

__attribute__((target("avx2")))
static int stl_scan_avx2_u8(const uint8_t *p, int n,
		const struct trigger_mask_value *m)
{
	const __m256i zo_m = _mm256_set1_epi8((char)(uint8_t)m->zero_one_mask);
	const __m256i zo_v = _mm256_set1_epi8((char)(uint8_t)m->zero_one_value);
	const __m256i rf_m = _mm256_set1_epi8((char)(uint8_t)m->rising_falling_mask);
	const __m256i rf_v = _mm256_set1_epi8((char)(uint8_t)m->rising_falling_value);
	const __m256i e_m = _mm256_set1_epi8((char)(uint8_t)m->edge_mask);
	int i = 0;
	uint64_t prev;

	for (; i + 32 <= n; i += 32) {
		const __m256i v = _mm256_loadu_si256((const __m256i *)(p + i));
		const __m256i pv = _mm256_loadu_si256((const __m256i *)(p + i - 1));
		const __m256i x = _mm256_xor_si256(v, pv);
		__m256i ok = _mm256_cmpeq_epi8(_mm256_and_si256(v, zo_m), zo_v);
		int lanes;

		ok = _mm256_and_si256(ok, _mm256_cmpeq_epi8(_mm256_and_si256(x, rf_m), rf_m));
		ok = _mm256_and_si256(ok, _mm256_cmpeq_epi8(_mm256_and_si256(v, rf_m), rf_v));
		ok = _mm256_and_si256(ok, _mm256_cmpeq_epi8(_mm256_and_si256(x, e_m), e_m));

		lanes = _mm256_movemask_epi8(ok);
		if (lanes)
			return i + stl_ctz32((unsigned int)lanes);
	}

	prev = stl_load_sample(p + i - 1, 1);
	for (; i < n; i++) {
		uint64_t value = p[i];

		if (stl_sample_matches(value, prev, m))
			return i;
		prev = value;
	}
	return n;
}

/*
 * Asked once; the answer cannot change while the process runs. Atomic, as
 * in sr_logic_filter_have_avx2(): two read threads can get here at the same
 * moment and both write the same answer.
 */
static gboolean stl_have_avx2(void)
{
	static int state;	/* 0 unknown, 1 no, 2 yes */

	if (!__atomic_load_n(&state, __ATOMIC_RELAXED)) {
		const char *const disable = g_getenv("U3_DISABLE_AVX2");
		int answer;

		/* Set to a non-empty value: take the baseline path, the
		 * same answer instruction_support() gives the GUI. */
		__builtin_cpu_init();
		answer = (!(disable && *disable) &&
				__builtin_cpu_supports("avx2")) ? 2 : 1;
		__atomic_store_n(&state, answer, __ATOMIC_RELAXED);
	}
	return __atomic_load_n(&state, __ATOMIC_RELAXED) == 2;
}
#endif /* STL_HAVE_AVX2 */

/*
 * First sample in [k, nsamp) that satisfies the stage's masks, or nsamp when
 * none does. prev_value is the sample before index 0 (carried over from the
 * previous buffer); from index 1 on the previous sample is in the buffer
 * itself. Not called for a stage that can never match.
 */
static int scan_stage(const uint8_t *samples, int k, int nsamp, int us,
		uint64_t prev_value, const struct trigger_mask_value *masks)
{
	if (masks->never_match)
		return nsamp;

	if (k == 0) {
		if (stl_sample_matches(stl_load_sample(samples, us), prev_value, masks))
			return 0;
		k = 1;
	}
	if (k >= nsamp)
		return nsamp;

#if G_BYTE_ORDER == G_LITTLE_ENDIAN
#if defined(STL_HAVE_NEON)
	if (us == 2)
		return k + stl_scan_neon_u16(samples + (size_t)k * 2,
				nsamp - k, masks);
	if (us == 1)
		return k + stl_scan_neon_u8(samples + (size_t)k,
				nsamp - k, masks);
#endif
	if (us == 2) {
#if defined(STL_HAVE_AVX2)
		if (stl_have_avx2())
			return k + stl_scan_avx2_u16(samples + (size_t)k * 2,
					nsamp - k, masks);
#endif
#if defined(STL_HAVE_SSE2)
		return k + stl_scan_sse2_u16(samples + (size_t)k * 2,
				nsamp - k, masks);
#endif
	}
	if (us == 1) {
#if defined(STL_HAVE_AVX2)
		if (stl_have_avx2())
			return k + stl_scan_avx2_u8(samples + (size_t)k,
					nsamp - k, masks);
#endif
#if defined(STL_HAVE_SSE2)
		return k + stl_scan_sse2_u8(samples + (size_t)k,
				nsamp - k, masks);
#endif
	}
#endif

	{
		uint64_t prev = stl_load_sample(samples + (size_t)(k - 1) * us, us);

		for (; k < nsamp; k++) {
			uint64_t value = stl_load_sample(samples + (size_t)k * us, us);

			if (stl_sample_matches(value, prev, masks))
				return k;
			prev = value;
		}
	}
	return nsamp;
}

/* Returns the offset (in samples) within buf of where the trigger
 * occurred, or -1 if not triggered. */
SR_PRIV int soft_trigger_logic_check(struct soft_trigger_logic *stl,
		uint8_t *buf, int len, uint64_t *pre_trigger_samples)
{
	struct trigger_mask_value masks;
	int offset;
	int k;
	int armed = 0;
	uint64_t count;
	gboolean force_scalar = FALSE;
	int us;
	int nsamp;
	int shift = 0;
	uint64_t prev_value = 0;
	/* The sample before index 0 of this call's scan; see the rewind below. */
	uint64_t entry_prev_value = 0;
	const uint8_t *samples;
	uint8_t *out = NULL;

	offset = -1;

	/*
	 * Swallow samples until the pre-trigger window is full. Matching from
	 * the very first sample fires on whatever the signal happens to be
	 * right after the start - with an edge trigger that is the first edge
	 * - and the pre-trigger depth then is whatever was collected, usually
	 * nothing.
	 */
	if (stl->samples_until_armed) {
		uint64_t avail = (uint64_t)len / stl->unitsize;
		int fill = avail <= stl->samples_until_armed ? len :
				(int)(stl->samples_until_armed * stl->unitsize);

		pre_trigger_append(stl, buf, fill);
		stl->samples_until_armed -= fill / stl->unitsize;
		if (stl->samples_until_armed == 0)
			sr_dbg("stl: armed: fill %d bytes, pre_trigger_fill %zu of %zu",
				fill, stl->pre_trigger_fill, stl->pre_trigger_size);
		if (stl->filter_on) {
			/*
			 * The samples swallowed here still have to move the filter
			 * on, otherwise matching would start from a level the
			 * signal left long ago. No output is collected: matching
			 * only begins after the window is full, and the first
			 * `lag` matches after that are lost, which is the same as
			 * widening the pre-trigger window by that much.
			 */
			uint16_t last_y;

			sr_logic_filter_transform(&stl->filter, buf, NULL,
				(uint64_t)(fill / stl->unitsize),
				(unsigned int)stl->unitsize);
			last_y = stl->filter.last_y;
			stl->prev_sample[0] = (uint8_t)(last_y & 0xFF);
			if (stl->unitsize >= 2)
				stl->prev_sample[1] = (uint8_t)(last_y >> 8);
		} else if (fill >= stl->unitsize) {
			/* Carry the last swallowed sample over as the edge reference. */
			memcpy(stl->prev_sample, buf + fill - stl->unitsize,
				stl->unitsize);
		}
		if (stl->count < 1)
			stl->count = 1;
		buf += fill;
		len -= fill;
		armed = fill;
		if (len <= 0)
			return -1;
	}


	us = stl->unitsize;
	count = stl->count;
	memcpy(&prev_value, stl->prev_sample, (size_t)us);
	entry_prev_value = prev_value;

	/*
	 * With the glitch filter on, the samples the trigger judges are the
	 * filter's output. The filter is a streaming state machine that
	 * carries over from call to call, so running it over the whole
	 * buffer at once hands out the same samples in the same order as
	 * feeding it one sample at a time - which is what this used to do,
	 * one call per sample, 200 million calls a second at 200 MHz. One
	 * call per buffer does the same job.
	 *
	 * The output trails the input by the filter's lag: the sample
	 * written for an input position belongs to the position `lag`
	 * before it. `shift` maps an index in the filtered output back to
	 * the position the unfiltered scan would have reported.
	 */
	nsamp = (len + us - 1) / us;
	samples = buf;
	if (stl->filter_on) {
		uint64_t written;
		const size_t need = (size_t)nsamp * (size_t)us;

		/*
		 * The scratch buffer lives in the trigger state and only ever
		 * grows: one block sized allocation per call would hand a
		 * large mapping back to the system every time and fault it
		 * in again on the next block.
		 */
		if (stl->filter_buf_size < need) {
			g_free(stl->filter_buf);
			stl->filter_buf = g_try_malloc(need);
			stl->filter_buf_size = stl->filter_buf ? need : 0;
		}
		out = stl->filter_buf;
		if (!out) {
			stl->count = count;
			sr_err("Failed to allocate the trigger filter buffer");
			return SR_ERR_MALLOC;
		}
		written = sr_logic_filter_transform(&stl->filter, buf, out,
				(uint64_t)nsamp, (unsigned int)us);
		samples = out;
		shift = (int)((uint64_t)nsamp - written) - (int)stl->filter_lag;
		nsamp = (int)written;
	}

	k = 0;
	while (k < nsamp) {
		/*
		 * The masks of the stage about to be scanned do not change
		 * while samples are scanned: a stage change or a rewind leaves
		 * the loop below and comes back through here. That is what lets
		 * the compiler keep the masks in registers for the whole scan.
		 */
		GSList *l_stage;
		gboolean last_stage;
		uint64_t zo_m, zo_v, rf_m, rf_v, e_m;
		gboolean never, matched;
		const uint8_t *sp;
		const uint8_t *end;

		l_stage = g_slist_nth(stl->trigger->stages, stl->cur_stage);
		if (!l_stage || !l_stage->data ||
				build_trigger_match_masks(l_stage->data, &masks, us) < 0) {
			stl->count = count;
			/* No matches supplied, client error. */
			return SR_ERR_ARG;
		}
		last_stage = (l_stage->next == NULL);
		zo_m = masks.zero_one_mask;
		zo_v = masks.zero_one_value;
		rf_m = masks.rising_falling_mask;
		rf_v = masks.rising_falling_value;
		e_m = masks.edge_mask;
		never = masks.never_match;

		matched = FALSE;

		if (stl->cur_stage == 0 && count >= 1 && !force_scalar) {
			/*
			 * The first stage does not fall back on a sample that
			 * fails it, so this is one scan for the first sample
			 * that satisfies the masks - the shape a vector scan
			 * wants. scan_stage() walks a register of samples at
			 * a time where the CPU has the instructions for it.
			 */
			int hit = scan_stage(samples, k, nsamp, us, prev_value, &masks);
			int last = hit < nsamp ? hit : nsamp - 1;

			count += last - k + 1;
			prev_value = stl_load_sample(samples + (size_t)last * us, us);
			k = hit;
			matched = (hit < nsamp);
		} else {
			/*
			 * Later stages (a sample that fails them falls back
			 * on the first one), the first sample of a fresh state
			 * (count == 0: no edge can be judged yet) and the pass
			 * after such a fall-back are judged one sample at a
			 * time, the way the scan always was.
			 */
			force_scalar = FALSE;
			sp = samples + (size_t)k * (size_t)us;
			end = samples + (size_t)nsamp * (size_t)us;

			for (; k < nsamp; k++, sp += us) {
				uint64_t value;

#if G_BYTE_ORDER == G_LITTLE_ENDIAN
				/*
				 * Copying a whole 64-bit word out of the buffer is
				 * one load on every machine this runs on, where a
				 * memcpy whose length is only known at run time is
				 * not. It reads past the sample, so it is only done
				 * where a whole word still fits; the masks address
				 * nothing outside the sample, so the rest of the
				 * word is no matter.
				 */
				if ((size_t)(end - sp) >= sizeof(value))
					memcpy(&value, sp, sizeof(value));
				else
#endif
				{
					value = 0;
					memcpy(&value, sp, (size_t)us);
				}

				count++;
				if (never)
					/* The matches on a channel contradict each other. */
					matched = FALSE;
				else if (zo_m && (value & zo_m) != zo_v)
					matched = FALSE;
				else if (count == 1 && (rf_m || e_m))
					/* No previous sample yet for an edge to be seen against. */
					matched = FALSE;
				else if (rf_m &&
						(((prev_value ^ value) & rf_m) != rf_m ||
						 (value & rf_m) != rf_v))
					matched = FALSE;
				else if (e_m && ((prev_value ^ value) & e_m) != e_m)
					matched = FALSE;
				else
					matched = TRUE;

				prev_value = value;

				if (matched)
					break;

				if (stl->cur_stage > 0) {
					/*
					 * We had a match at an earlier stage, but failed on
					 * the current stage. However, we may have a match on
					 * this stage in the next bit -- trigger on 0001 will
					 * fail on seeing 00001, so we need to go back to
					 * stage 0 -- but at the next sample from the one that
					 * matched originally, which the counter increment at
					 * the end of the loop takes care of.
					 */
					k -= stl->cur_stage;
					if (k < 0)
						/* Went back past this buffer: start over
						 * at its first sample. */
						k = -1;
					/* Reset trigger stage. */
					stl->cur_stage = 0;
					k++;	/* the step the loop would have taken */
					/*
					 * The rescan starts at sample k, whose previous
					 * sample is k - 1. prev_value holds the sample
					 * that failed, which is at or after k (it is k
					 * itself for the first rewind), so it is not the
					 * right reference: take it from the buffer, or
					 * from where this call entered at index 0.
					 */
					prev_value = k > 0
						? stl_load_sample(samples + (size_t)(k - 1) * us, us)
						: entry_prev_value;
					/* The rescan starts from a previous sample that
					 * is not the last one scanned, so it stays scalar. */
					force_scalar = TRUE;
					break;
				}
			}
		}

		if (matched) {
			const int sample_pos = k + shift;

			if (!last_stage) {
				/* Advance to next stage. */
				stl->cur_stage++;
				k++;
				continue;
			}

			/*
			 * Matched on last stage. The pre-trigger data ends
			 * where the settled sample sits, not where the
			 * filter has read up to: those last `lag` raw
			 * samples belong after the mark and the caller
			 * sends them from the buffer.
			 */
			{
				int mark_bytes = sample_pos > 0
					? sample_pos * us : 0;

				pre_trigger_append(stl, buf, mark_bytes);

				/*
				 * The window is handed over from here on, in one go or in slices.
				 * A buffer that is not full keeps its samples from the first byte,
				 * not from where the last append left the head: settle that once,
				 * now. Doing it per slice made every slice after the first start
				 * over at the front of the buffer.
				 */
				if (stl->pre_trigger_fill < stl->pre_trigger_size)
					stl->pre_trigger_head = stl->pre_trigger_buffer;

				/* Fire trigger. */
				offset = sample_pos > 0 ? sample_pos : 0;

				if (stl->defer_send) {
					/*
					 * The caller hands the window over itself,
					 * slice by slice, and sends the trigger
					 * packet once it is out.
					 */
					if (pre_trigger_samples)
						*pre_trigger_samples = 0;
				} else {
					pre_trigger_send(stl, pre_trigger_samples);
					std_session_send_df_trigger(stl->sdi);
				}
			}
			k = nsamp;
			break;
		}
	}

	stl->count = count;
	memcpy(stl->prev_sample, &prev_value, (size_t)us);

	if (offset > -1)
		/* The caller's buffer still starts where it was handed over. */
		offset += armed / us;

	if (offset == -1)
		pre_trigger_append(stl, buf, len);

	return offset;
}
