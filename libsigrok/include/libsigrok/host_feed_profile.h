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
 * Where the host's share of "feed" went.
 *
 * The driver's read loop measures how long it spends handing a block of
 * samples to the session. Most of that time is not spent in the driver:
 * sr_session_send() reaches the host's datafeed callback on the same thread
 * and does not return until the host has stored the block. The host
 * (PulseView) splits that work into a few phases and adds the time of each
 * here; the driver takes the sums once per statistics window and prints them
 * on its "Stream:" line, so the feed figure can be read as "0.19 ms of it was
 * the copy into the segment, 0.02 ms the mip-map" instead of one number.
 *
 * Nothing here is needed for a capture to work: with no host adding to the
 * counters they stay zero and every phase prints as 0.00 ms.
 */
#ifndef LIBSIGROK_HOST_FEED_PROFILE_H
#define LIBSIGROK_HOST_FEED_PROFILE_H

#include <libsigrok/libsigrok.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The phases a host can attribute feed time to. */
enum sr_host_feed_phase {
	/** Storing the samples in the segment: block allocation and copy. */
	SR_HOST_FEED_COPY = 0,
	/** The display-side glitch filter, when the host has it enabled. */
	SR_HOST_FEED_FILTER,
	/** Building the mip-map the views draw from. */
	SR_HOST_FEED_MIPMAP,
	/** Telling the signals and views that samples arrived. */
	SR_HOST_FEED_NOTIFY,
	/** Running what is connected to the session's data_received() signal. */
	SR_HOST_FEED_RECEIVED,
	/** Number of phases; not a phase itself. */
	SR_HOST_FEED_PHASE_COUNT
};

/**
 * Add time spent in a feed phase.
 *
 * @param phase One of #sr_host_feed_phase.
 * @param usec Time spent, in microseconds.
 */
SR_API void sr_host_feed_add(int phase, gint64 usec);

/**
 * Read the time accumulated in a feed phase and reset it to zero.
 *
 * @param phase One of #sr_host_feed_phase.
 *
 * @return Microseconds accumulated since the previous call for that phase.
 */
SR_API gint64 sr_host_feed_take(int phase);

#ifdef __cplusplus
}
#endif

#endif
