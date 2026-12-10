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
		int pre_trigger_samples, int unitsize, gboolean arm_when_full)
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
	stl->pre_trigger_size = stl->unitsize * pre_trigger_samples;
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

/*
 * Start a new frame: drop the pre-trigger window and the stage counters,
 * otherwise the first trigger of the next frame fires on the previous one's
 * leftovers and reports a pre-trigger depth it never had.
 */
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
	g_free(stl);
}

static void pre_trigger_append(struct soft_trigger_logic *stl,
		uint8_t *buf, int len)
{
	/* Avoid uselessly copying more than the pre-trigger size. */
	if (len > stl->pre_trigger_size) {
		buf += len - stl->pre_trigger_size;
		len = stl->pre_trigger_size;
	}

	/* Update the filling level of the pre-trigger circular buffer. */
	stl->pre_trigger_fill = MIN(stl->pre_trigger_fill + len,
	                            stl->pre_trigger_size);

	/* Actually copy data to the pre-trigger circular buffer. */
	while (len > 0) {
		size_t size = MIN(stl->pre_trigger_buffer + stl->pre_trigger_size
		                  - stl->pre_trigger_head, len);
		memcpy(stl->pre_trigger_head, buf, size);
		stl->pre_trigger_head += size;
		if (stl->pre_trigger_head >= stl->pre_trigger_buffer
		                             + stl->pre_trigger_size)
			stl->pre_trigger_head = stl->pre_trigger_buffer;
		buf += size;
		len -= size;
	}
}

static void pre_trigger_send(struct soft_trigger_logic *stl,
		int *pre_trigger_samples)
{
	struct sr_datafeed_packet packet;
	struct sr_datafeed_logic logic;

	/*
	 * Clear the whole packet: status is read by the datafeed consumers, and
	 * a stack garbage value there makes them drop the pre-trigger block.
	 */
	memset(&packet, 0, sizeof(packet));
	packet.type = SR_DF_LOGIC;
	packet.payload = &logic;
	logic.unitsize = stl->unitsize;

	if (pre_trigger_samples)
		*pre_trigger_samples = 0;

	/* If pre-trigger buffer not full, rewind head to the first valid sample. */
	if (stl->pre_trigger_fill < stl->pre_trigger_size)
		stl->pre_trigger_head = stl->pre_trigger_buffer;

	/* Send logic packets for the pre-trigger circular buffer content. */
	while (stl->pre_trigger_fill > 0) {
		size_t size = MIN(stl->pre_trigger_buffer + stl->pre_trigger_size
		                  - stl->pre_trigger_head, stl->pre_trigger_fill);
		logic.length = size;
		logic.data = stl->pre_trigger_head;
		sr_session_send(stl->sdi, &packet);
		stl->pre_trigger_head = stl->pre_trigger_buffer;
		stl->pre_trigger_fill -= size;
		if (pre_trigger_samples)
			*pre_trigger_samples += size / stl->unitsize;
	}
}

static gboolean logic_check_match(struct soft_trigger_logic *stl,
		uint8_t *sample, struct sr_trigger_match *match)
{
	int bit, prev_bit;
	gboolean result;

	stl->count++;
	result = FALSE;
	bit = *(sample + match->channel->index / 8)
			& (1 << (match->channel->index % 8));
	if (match->match == SR_TRIGGER_ZERO)
		result = bit == 0;
	else if (match->match == SR_TRIGGER_ONE)
		result = bit != 0;
	else {
		/* Edge matches. */
		if (stl->count == 1)
			/* First sample, don't have enough for an edge match yet. */
			return FALSE;
		prev_bit = *(stl->prev_sample + match->channel->index / 8)
				& (1 << (match->channel->index % 8));
		if (match->match == SR_TRIGGER_RISING)
			result = prev_bit == 0 && bit != 0;
		else if (match->match == SR_TRIGGER_FALLING)
			result = prev_bit != 0 && bit == 0;
		else if (match->match == SR_TRIGGER_EDGE)
			result = prev_bit != bit;
	}

	return result;
}

/* Returns the offset (in samples) within buf of where the trigger
 * occurred, or -1 if not triggered. */
SR_PRIV int soft_trigger_logic_check(struct soft_trigger_logic *stl,
		uint8_t *buf, int len, int *pre_trigger_samples)
{
	struct sr_trigger_stage *stage;
	struct sr_trigger_match *match;
	GSList *l, *l_stage;
	int offset;
	int i;
	int armed = 0;
	gboolean match_found;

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
		stl->count = MAX(stl->count, 1);
		buf += fill;
		len -= fill;
		armed = fill;
		if (len <= 0)
			return -1;
	}

	for (i = 0; i < len; i += stl->unitsize) {
		const uint8_t *sample = buf + i;
		uint8_t filtered[2];
		int sample_pos = i / stl->unitsize;

		if (stl->filter_on) {
			/*
			 * Judge what the filter settled for this position rather
			 * than the raw bytes. The output trails the input by
			 * `lag`, so the settled sample belongs to an earlier
			 * position; reporting that position keeps the trigger
			 * mark on the edge the user sees instead of behind it.
			 */
			uint64_t got = sr_logic_filter_transform(&stl->filter,
				buf + i, filtered, 1, (unsigned int)stl->unitsize);

			if (!got)
				continue;
			sample = filtered;
			sample_pos -= stl->filter_lag;
		}

		l_stage = g_slist_nth(stl->trigger->stages, stl->cur_stage);
		stage = l_stage->data;
		if (!stage->matches)
			/* No matches supplied, client error. */
			return SR_ERR_ARG;

		match_found = TRUE;
		for (l = stage->matches; l; l = l->next) {
			match = l->data;
			if (!match->channel->enabled)
				/* Ignore disabled channels with a trigger. */
				continue;
			if (!logic_check_match(stl, (uint8_t *)sample, match)) {
				match_found = FALSE;
				break;
			}
		}
		memcpy(stl->prev_sample, sample, stl->unitsize);
		if (match_found) {
			/* Matched on the current stage. */
			if (l_stage->next) {
				/* Advance to next stage. */
				stl->cur_stage++;
			} else {
				/*
				 * Matched on last stage. The pre-trigger data ends
				 * where the settled sample sits, not where the
				 * filter has read up to: those last `lag` raw
				 * samples belong after the mark and the caller
				 * sends them from the buffer.
				 */
				int mark_bytes = sample_pos > 0
					? sample_pos * stl->unitsize : 0;

				pre_trigger_append(stl, buf, mark_bytes);
				pre_trigger_send(stl, pre_trigger_samples);

				/* Fire trigger. */
				offset = sample_pos > 0 ? sample_pos : 0;

				std_session_send_df_trigger(stl->sdi);
				break;
			}
		} else if (stl->cur_stage > 0) {
			/*
			 * We had a match at an earlier stage, but failed on the
			 * current stage. However, we may have a match on this
			 * stage in the next bit -- trigger on 0001 will fail on
			 * seeing 00001, so we need to go back to stage 0 -- but
			 * at the next sample from the one that matched originally,
			 * which the counter increment at the end of the loop
			 * takes care of.
			 */
			i -= stl->cur_stage * stl->unitsize;
			if (i < -1)
				i = -1; /* Oops, went back past this buffer. */
			/* Reset trigger stage. */
			stl->cur_stage = 0;
		}
	}

	if (offset > -1)
		/* The caller's buffer still starts where it was handed over. */
		offset += armed / stl->unitsize;

	if (offset == -1)
		pre_trigger_append(stl, buf, len);

	return offset;
}
