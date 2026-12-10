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
 * Only runs shorter than width+1 are rewritten, so the work tracks how often a
 * channel changes and not how many samples arrive. A run that grows past its
 * width is confirmed and its samples are copied from the raw stream; a run that
 * ends first is replaced by the level that was there before it, which is a
 * backfill over at most `width` positions and happens once per run.
 *
 * Output trails input by `lag` samples, the widest enabled width: the samples
 * of a run that may still be rewritten have to stay reachable until the run
 * ends, and no run can be longer than that without being confirmed. transform()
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
#include <string.h>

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
	uint8_t primed;      /* the run state below describes a real stream */
	uint16_t channels;
	uint16_t enabled;    /* channels with a width above 0 */

	/* The run each channel is in: its level, and how long it has held. */
	uint16_t pend_val;   /* level of the current run, bit per channel */
	uint16_t out_val;    /* last level that was confirmed */
	uint16_t sat;        /* run already longer than the width */
	uint8_t run_len[SR_LOGIC_FILTER_MAX_CHANNELS];   /* saturating at width+1 */
	uint64_t pend_start[SR_LOGIC_FILTER_MAX_CHANNELS];

	/*
	 * Raw samples of the last `lag` positions, and the corrections that
	 * runs which turned out to be too short left on them. A correction is
	 * only ever written for positions that are still in here, and a slot is
	 * cleared when the ring wraps onto it.
	 */
	uint16_t ring[SR_LOGIC_FILTER_SLOTS];
	uint16_t ov_mask[SR_LOGIC_FILTER_SLOTS];
	uint16_t ov_val[SR_LOGIC_FILTER_SLOTS];

	uint16_t prev;       /* previous raw sample, bit per channel */
	uint16_t last_y;     /* previous output, bit per channel */
	uint64_t pos;        /* stream position, used for ring addressing */
};

static inline void sr_logic_filter_reset(struct sr_logic_filter_state *st,
	const uint8_t *widths, unsigned int channels, unsigned int unit_size)
{
	unsigned int i;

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
 * Feeds `samples` samples through the filter, writing at most that many to dst
 * and returning the count actually written. dst[0] corresponds to the oldest
 * sample this call could settle, not to src[0]; the caller advances its output
 * position by the return value. Samples that cannot be settled yet stay in the
 * state and come out on a later call.
 */
static inline uint64_t sr_logic_filter_transform(struct sr_logic_filter_state *st,
	const uint8_t *src, uint8_t *dst, uint64_t samples, unsigned int unit_size)
{
	uint64_t i;
	uint64_t written = 0;
	const uint64_t slots = (uint64_t)st->lag + 1;

	if (!st->active) {
		if (dst != src && samples)
			memcpy(dst, src, (size_t)(samples * unit_size));
		return samples;
	}

	for (i = 0; i < samples; i++, st->pos++) {
		uint16_t w = sr_logic_filter_read(src + i * unit_size, unit_size);
		uint16_t slot = (uint16_t)(st->pos % slots);
		uint16_t diff;

		if (!st->primed) {
			/*
			 * A segment starts without history: the first sample is
			 * taken as given rather than judged against a zero level,
			 * which would otherwise invent an edge at every start.
			 * Its run counts as already settled so that steady data
			 * costs nothing from here on.
			 */
			st->prev = w;
			st->last_y = w;
			st->pend_val = w;
			st->out_val = w;
			st->sat = st->enabled;
			st->primed = 1;
			st->ring[slot] = w;
			st->ov_mask[slot] = 0;
			st->ov_val[slot] = 0;
			continue;
		}

		diff = (uint16_t)((w ^ st->prev) & st->enabled);

		/*
		 * A channel that changed just ended a run. If that run was short
		 * enough to be suppressed, the samples it covers take the level
		 * that was confirmed before it - a backfill over at most `width`
		 * positions, each of which is still in the ring because no run
		 * longer than `lag` can be pending.
		 */
		if (diff) {
			uint16_t bits = diff;

			while (bits) {
				unsigned int c = (unsigned int)sr_ctz16(bits);
				uint16_t bit = (uint16_t)(1u << c);

				bits = (uint16_t)(bits & ~bit);
				/*
				 * A run that was already confirmed is not rewritten, and
				 * the first run of a segment counts as confirmed: without
				 * that check the whole prefix up to the first edge would
				 * be backfilled with the level it already has.
				 */
				if (!(st->sat & bit) && st->run_len[c] <= st->width[c]) {
					uint64_t t;

					for (t = st->pend_start[c]; t < st->pos; t++) {
						uint16_t at = (uint16_t)(t % slots);

						st->ov_mask[at] =
							(uint16_t)(st->ov_mask[at] | bit);
						if (st->out_val & bit)
							st->ov_val[at] =
								(uint16_t)(st->ov_val[at] | bit);
						else
							st->ov_val[at] =
								(uint16_t)(st->ov_val[at] & ~bit);
					}
				}
				st->pend_start[c] = st->pos;
				st->run_len[c] = 0;
				st->sat = (uint16_t)(st->sat & ~bit);
			}
		}

		st->pend_val = w;

		/*
		 * Advance the runs that are still short enough to be rewritten.
		 * Once a run passes its width it is confirmed, its level recorded
		 * and its samples read straight from the ring from then on, so
		 * steady data leaves this loop empty.
		 */
		{
			uint16_t grow = (uint16_t)(st->enabled & ~st->sat);

			while (grow) {
				unsigned int c = (unsigned int)sr_ctz16(grow);
				uint16_t bit = (uint16_t)(1u << c);

				grow = (uint16_t)(grow & ~bit);
				if (st->run_len[c] < SR_LOGIC_FILTER_MAX_WIDTH + 1)
					st->run_len[c]++;
				if (st->run_len[c] > st->width[c]) {
					st->sat = (uint16_t)(st->sat | bit);
					if (w & bit)
						st->out_val = (uint16_t)(st->out_val | bit);
					else
						st->out_val = (uint16_t)(st->out_val & ~bit);
				}
			}
		}

		st->ring[slot] = w;
		st->ov_mask[slot] = 0;
		st->ov_val[slot] = 0;
		st->prev = w;

		if (st->pos + 1 > st->lag) {
			uint64_t t = st->pos - st->lag;
			uint16_t at = (uint16_t)(t % slots);
			uint16_t y = st->ring[at];
			uint16_t mask = st->ov_mask[at];

			if (mask)
				y = (uint16_t)((y & ~mask) | (st->ov_val[at] & mask));

			st->last_y = y;
			if (dst)
				sr_logic_filter_write(dst + written * unit_size, unit_size, y);
			written++;
		}
	}

	return written;
}

#ifdef __cplusplus
}
#endif

#endif
