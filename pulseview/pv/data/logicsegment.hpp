/*
 * This file is part of the LogicAnalyzer project.
 * LogicAnaylzer is based on Pulseview.
 *
 * Copyright (C) 2012 Joel Holdsworth <joel@airwebreathe.org.uk>
 * Copyright (C) 2026 Q2H2
 * Copyright (C) 2026 WeAct Studio
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, see <http://www.gnu.org/licenses/>.
 */

#ifndef PULSEVIEW_PV_DATA_LOGICSEGMENT_HPP
#define PULSEVIEW_PV_DATA_LOGICSEGMENT_HPP

#include "segment.hpp"

#include <array>
#include <functional>
#include <vector>

#include <QObject>

#include <libsigrok/logic_filter.h>

using std::enable_shared_from_this;
using std::pair;
using std::shared_ptr;
using std::vector;

namespace sigrok {
	class Logic;
}

namespace LogicSegmentTest {
struct Pow2;
struct Basic;
struct LargeData;
struct Pulses;
struct LongPulses;
}

namespace pv {
namespace data {
class Logic;

class LogicSegment : public Segment, public enable_shared_from_this<LogicSegment>
{
	Q_OBJECT

public:
	typedef pair<int64_t, bool> EdgePair;

	static const unsigned int ScaleStepCount = 10;
	static const int MipMapScalePower;
	static const int MipMapScaleFactor;
	static const float LogMipMapScaleFactor;
	static const uint64_t MipMapDataUnit;

private:
	struct MipMapLevel
	{
		uint64_t length;
		uint64_t data_length;
		void *data;
	};

public:
	LogicSegment(pv::data::Logic& owner, uint32_t segment_id,
		unsigned int unit_size, uint64_t samplerate,
		uint64_t max_samples = 0);

	virtual ~LogicSegment();

	void set_complete() override;

	/**
	 * Using enable_shared_from_this prevents the normal use of shared_ptr
	 * instances by users of LogicSegment instances. Instead, shared_ptrs may
	 * only be created by the instance itself.
	 * See https://en.cppreference.com/w/cpp/memory/enable_shared_from_this
	 */
	shared_ptr<const LogicSegment> get_shared_ptr() const;

	void append_payload(shared_ptr<sigrok::Logic> logic);
	void append_payload(void *data, uint64_t data_size);
	void append_payload_decode(void *data, uint64_t data_size);
	/**
	 * Appends sample data for a single channel where each byte
	 * represents one sample - if it's 0 the state is low, if 1 high.
	 * Other values are not permitted.
	 * Assumes that all channels are having samples added and in the
	 * order of 0..n, not n..0.
	 * Also assumes the the number of samples added for each channel
	 * is constant for every invokation for 0..n. The number of samples
	 * hence may only change when index is 0.
	 */
	void append_subsignal_payload(unsigned int index, void *data,
		uint64_t data_size, vector<uint8_t>& destination);

	void get_samples(int64_t start_sample, int64_t end_sample, uint8_t* dest) const;

	/**
	 * Copy the glitch-filtered samples of a range, one sample per unit_size
	 * bytes, in the same layout get_samples() produces. The raw data is what
	 * the file keeps and what gets exported; this is what the decoder and the
	 * measurement cursors look at.
	 */
	void get_samples_filtered(uint64_t start_sample, uint64_t count,
		uint8_t *dest) const;

	/**
	 * Per-channel glitch filter width in samples, 0 turning a channel off.
	 * A width change drops whatever was filtered so far and rebuilds it,
	 * which is why it is only accepted while no capture is running.
	 */
	void set_filter_widths(const uint8_t *widths, unsigned int channels);
	bool has_filter() const;
	unsigned int filter_width(unsigned int channel) const;

	/**
	 * Told 0..100 while a width change rebuilds the data. Runs on the thread
	 * that called set_filter_widths(), which is the one that has to keep the
	 * window painting, so it is not free of re-entrancy.
	 */
	void set_progress_callback(std::function<void(int)> callback);

	/**
	 * Check if a range of samples has no transitions (all samples identical).
	 * Uses mip-map level 0 for fast O(range/16) checking.
	 * @param[in] start Start sample index.
	 * @param[in] count Number of samples to check.
	 * @return true if all samples in the range are identical (no transitions),
	 *         false if any transition exists or mip-map data unavailable.
	 */
	bool is_range_constant(uint64_t start, uint64_t count) const;

	/**
	 * Parses a logic data segment to generate a list of transitions
	 * in a time interval to a given level of detail.
	 * @param[out] edges The vector to place the edges into.
	 * @param[in] start The start sample index.
	 * @param[in] end The end sample index.
	 * @param[in] min_length The minimum number of samples that
	 * can be resolved at this level of detail.
	 * @param[in] sig_index The index of the signal.
	 */
	void get_subsampled_edges(vector<EdgePair> &edges,
		uint64_t start, uint64_t end,
		float min_length, int sig_index, bool first_change_only = false);

	void get_surrounding_edges(vector<EdgePair> &dest,
		uint64_t origin_sample, float min_length, int sig_index);

	bool find_nearest_edge_right(uint64_t origin_sample, int sig_index,
		EdgePair &result);

	bool find_nearest_edge_left(uint64_t origin_sample, int sig_index,
		EdgePair &result);

	/**
	 * Finds the span that any of the given channels actually changes in.
	 *
	 * A capture is usually much longer than its interesting part: the board
	 * runs, then something happens, then it idles again. Fitting the view to
	 * the whole capture shows two flat lines and a sliver in between.
	 *
	 * The mip map already marks every block that contains a change, so this
	 * walks blocks rather than samples. The answer is block-accurate, which is
	 * all a fit needs since the caller puts a margin around it.
	 *
	 * The blocks that change are grouped into runs, with a gap of a few
	 * blocks breaking a run, and the busiest run is the answer. Taking the
	 * first and last block instead would let a single edge at the start of
	 * the capture stretch the extents back over the whole of it.
	 *
	 * @param[in] sig_mask Bit per channel to look at.
	 * @param[out] first First sample of the run that changes most.
	 * @param[out] last One past the last sample of that run.
	 * @return False when nothing changes at all.
	 */
	bool get_change_extents(uint64_t sig_mask, uint64_t &first,
		uint64_t &last) const;

private:
	uint64_t unpack_sample(const uint8_t *ptr) const;
	void pack_sample(uint8_t *ptr, uint64_t value);

	bool reallocate_mipmap_level(MipMapLevel &m);
	bool wch_reallocate_mipmap_level(MipMapLevel &m, uint16_t level);
	void append_payload_to_mipmap();
	void append_payload_to_mipmap_decode();

	/*
	 * The filter runs as the samples arrive: a sample is settled once the
	 * widest width after it has been appended, so the tail is carried in the
	 * state until more data arrives. filtered_ holds what is settled and
	 * therefore trails sample_count_ by at most that width while a capture
	 * is running; set_complete() fills the tail so reads never run short.
	 */
	void advance_filter_locked();
	void finalize_filter_locked();
	void rebuild_filter_locked();
	void rebuild_mipmap_from_filtered_locked();
	void free_mipmaps_locked();
	/**
	 * @param pct_from Report progress from this percentage, or -1 to stay
	 *                 silent. Silence is what the capture path wants: it
	 *                 appends a few blocks at a time and a callback there
	 *                 would fire once per sample batch.
	 */
	void advance_mipmap_from_filtered_locked(int pct_from = -1, int pct_to = 100);
	void advance_higher_mipmaps_locked();
	void report_progress(int percent)
	{
		if (progress_callback_)
			progress_callback_(percent);
	}
	uint64_t get_unpacked_sample(uint64_t index) const;

	template <class T> void downsampleTmain(const T*&in, T &acc, T &prev);
	template <class T> void downsampleT(const uint8_t *in, uint8_t *&out, uint64_t len);
	void downsampleGeneric(const uint8_t *in, uint8_t *&out, uint64_t len);

private:
	uint64_t get_subsample(int level, uint64_t offset) const;

	static uint64_t pow2_ceil(uint64_t x, unsigned int power);

private:
	Logic& owner_;
	std::function<void(int)> progress_callback_;
	uint64_t mipmapAppendLength_[ScaleStepCount];
	struct MipMapLevel mip_map_[ScaleStepCount];
	uint64_t last_append_sample_;
	uint64_t last_append_accumulator_;
	uint64_t last_append_extra_;
	
	friend struct LogicSegmentTest::Pow2;
	friend struct LogicSegmentTest::Basic;
	friend struct LogicSegmentTest::LargeData;
	friend struct LogicSegmentTest::Pulses;
	friend struct LogicSegmentTest::LongPulses;
	uint64_t samplerate_;

	std::array<uint8_t, SR_LOGIC_FILTER_MAX_CHANNELS> filter_width_{};
	unsigned int filter_channels_ = 0;
	uint16_t filter_active_ = 0;
	struct sr_logic_filter_state filter_state_;
	std::vector<uint8_t> filtered_;
	uint64_t filtered_samples_ = 0;
};

} // namespace data
} // namespace pv

#endif // PULSEVIEW_PV_DATA_LOGICSEGMENT_HPP
