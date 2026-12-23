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

#include <algorithm>
#include <array>
#include <cstring>
#include <functional>
#include <memory>
#include <vector>

#include <QObject>

#include <libsigrok/logic_filter.h>

using std::enable_shared_from_this;
using std::min;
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

/*
 * The filtered stream is a second copy of the capture. A vector grown a slice
 * at a time ends up with a capacity close to twice the data it holds, and
 * every growth copies everything that came before; on a long capture the
 * unused tail alone is several hundred megabytes. Fixed size blocks keep the
 * footprint at the data plus part of one block, and appending never touches
 * the blocks that are already full.
 *
 * A block that turned out to hold a single level is dropped and shared with
 * every other such block, which is what Segment does for the raw samples. An
 * idle input then costs a few megabytes for either copy instead of a gigabyte
 * each: without this the filtered copy was the only part of the capture that
 * kept a full buffer.
 */
class FilteredBuffer
{
public:
	~FilteredBuffer()
	{
		clear();
	}

	void clear()
	{
		blocks_.clear();
		samples_ = 0;
		shared_ = 0;
	}

	uint64_t samples() const { return samples_; }

	void append(const uint8_t *src, uint64_t count, unsigned int unit_size)
	{
		while (count) {
			const uint64_t block = samples_ >> kBlockShift;
			const uint64_t offset = samples_ & kBlockMask;
			const uint64_t n = min(count, kBlockSamples - offset);
			uint8_t *p = writable_block(block, unit_size);

			memcpy(p + (size_t)(offset * unit_size), src,
				(size_t)(n * unit_size));
			src += (size_t)(n * unit_size);
			count -= n;
			samples_ += n;

			/* Only a full block can be judged; a partial one is
			 * still being written. */
			if (offset + n == kBlockSamples) {
				share_if_uniform(block, unit_size);
				share_with_previous(block, unit_size);
			}
		}
	}

	/*
	 * Writable space for up to `want` samples at the end of the store, for
	 * callers that make the samples in place. The pointer is good for
	 * min(want, *span) samples (a block boundary may come first), and
	 * commit() then makes `count` of them part of the store. The display
	 * filter writes its output straight in here instead of into a scratch
	 * buffer that append() would copy again.
	 */
	uint8_t *reserve(uint64_t want, unsigned int unit_size, uint64_t *span)
	{
		const uint64_t block = samples_ >> kBlockShift;
		const uint64_t offset = samples_ & kBlockMask;
		uint64_t n = kBlockSamples - offset;

		if (n > want)
			n = want;
		*span = n;

		return writable_block(block, unit_size) +
			(size_t)(offset * unit_size);
	}

	void commit(uint64_t count, unsigned int unit_size)
	{
		if (!count)
			return;

		samples_ += count;

		/* A block that just filled can be judged now. */
		if ((samples_ & kBlockMask) == 0) {
			const uint64_t block = (samples_ >> kBlockShift) - 1;

			share_if_uniform(block, unit_size);
			share_with_previous(block, unit_size);
		}
	}

	/* Makes room for count samples; the contents are left undefined. */
	void grow_to(uint64_t count, unsigned int unit_size)
	{
		while (samples_ < count) {
			const uint64_t block = samples_ >> kBlockShift;
			const uint64_t offset = samples_ & kBlockMask;

			writable_block(block, unit_size);
			samples_ += min(count - samples_, kBlockSamples - offset);
		}
	}

	uint8_t *at(uint64_t index, unsigned int unit_size)
	{
		return blocks_[(size_t)(index >> kBlockShift)].get() +
			(size_t)((index & kBlockMask) * unit_size);
	}

	/*
	 * The continuous run that starts at index, and how many samples it
	 * holds. A read longer than that continues with the next run.
	 */
	const uint8_t *run(uint64_t index, unsigned int unit_size,
		uint64_t *avail) const
	{
		const uint64_t block = index >> kBlockShift;

		if (block >= blocks_.size())
			return nullptr;

		const uint8_t *p = blocks_[(size_t)block].get();

		if (!p)
			return nullptr;

		const uint64_t offset = index & kBlockMask;
		const uint64_t in_block = min(kBlockSamples,
			samples_ - (block << kBlockShift));

		*avail = in_block - offset;
		return p + (size_t)(offset * unit_size);
	}

private:
	static const uint64_t kBlockShift = 20;  // One million samples per block
	static const uint64_t kBlockSamples = 1ull << kBlockShift;
	static const uint64_t kBlockMask = kBlockSamples - 1;

	uint8_t *writable_block(uint64_t block, unsigned int unit_size)
	{
		if (block == blocks_.size()) {
			const size_t bytes = (size_t)(kBlockSamples * unit_size);

			blocks_.push_back(std::shared_ptr<uint8_t>(
				new uint8_t[bytes], std::default_delete<uint8_t[]>()));
		}

		return blocks_[(size_t)block].get();
	}

	std::shared_ptr<uint8_t> &shared_block(uint8_t fill, unsigned int unit_size)
	{
		const size_t bytes = (size_t)(kBlockSamples * unit_size);
		std::shared_ptr<uint8_t> &p = fill ? one_ : zero_;
		size_t &size = fill ? one_size_ : zero_size_;

		if (!p || size != bytes) {
			p = std::shared_ptr<uint8_t>(new uint8_t[bytes],
				std::default_delete<uint8_t[]>());
			memset(p.get(), fill ? 0xFF : 0x00, bytes);
			size = bytes;
		}

		return p;
	}

	/*
	 * Drops a block that holds one level and points it at a shared one.
	 * Eight bytes at a time: the scan runs over the whole capture on an
	 * idle input, and a byte loop there costs a noticeable slice of the
	 * capture time.
	 */
	void share_if_uniform(uint64_t block, unsigned int unit_size)
	{
		uint8_t *p = blocks_[(size_t)block].get();
		const uint8_t first = p[0];

		if (first != 0x00 && first != 0xFF)
			return;

		const uint64_t word = (first == 0xFF) ? ~0ull : 0ull;
		const size_t bytes = (size_t)(kBlockSamples * unit_size);

		for (size_t i = 0; i + 8 <= bytes; i += 8) {
			uint64_t v;

			memcpy(&v, p + i, 8);
			if (v != word)
				return;
		}

		blocks_[(size_t)block] = shared_block(first, unit_size);
		shared_++;
	}

	/*
	 * An idle bus repeats the same block over and over. Holding one copy of
	 * a run that does not change costs a comparison per block and removes
	 * that repetition from memory; without it the filtered copy was the one
	 * part of the capture that never got deduplicated, which is why it could
	 * be twice the size of the raw side for the same samples.
	 */
	void share_with_previous(uint64_t block, unsigned int unit_size)
	{
		if (!block)
			return;

		std::shared_ptr<uint8_t> &prev = blocks_[(size_t)(block - 1)];
		std::shared_ptr<uint8_t> &cur = blocks_[(size_t)block];

		if (prev == cur)
			return;

		if (memcmp(prev.get(), cur.get(),
			(size_t)(kBlockSamples * unit_size)) == 0) {
			cur = prev;
			shared_++;
		}
	}

	vector<std::shared_ptr<uint8_t> > blocks_;
	std::shared_ptr<uint8_t> zero_;
	std::shared_ptr<uint8_t> one_;
	size_t zero_size_ = 0;
	size_t one_size_ = 0;
	uint64_t samples_ = 0;
	uint64_t shared_ = 0;

public:
	uint64_t block_count() const { return blocks_.size(); }
	uint64_t shared_blocks() const { return shared_; }
};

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
	 * Whether the samples this segment is fed already carry the filter.
	 * Set before the capture starts: the driver then hands out the filtered
	 * stream, and keeping a second filtered copy beside it would double the
	 * memory for a result that is already there. The widths still answer
	 * what was applied, so the panel can show them.
	 */
	void set_input_filtered(bool on);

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
	 * First and last sample of anything this channel does at all.
	 *
	 * A capture is usually much longer than its interesting part: the board
	 * runs, then something happens, then it idles again. Fitting the view to
	 * the whole capture shows two flat lines and a sliver in between.
	 *
	 * The mip map already marks every block that contains a change, so this
	 * walks blocks rather than samples. The answer is block-accurate, which is
	 * all a fit needs since the caller puts a margin around it.
	 *
	 * @param[in] sig_mask Bit per channel to look at.
	 * @param[out] first First sample that changes.
	 * @param[out] last One past the last sample that changes.
	 * @return False when nothing changes at all.
	 */
	bool get_change_bounds(uint64_t sig_mask, uint64_t &first,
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
	/* The samples arrive filtered, so filter_active_ stays 0 and no copy is
	 * built. Only the widths are kept, to answer what was applied. */
	bool input_filtered_ = false;
	struct sr_logic_filter_state filter_state_;
	FilteredBuffer filtered_;
	uint64_t filtered_samples_ = 0;
	/*
	 * Scratch the display filter unpacks the packed narrow layouts into,
	 * kept between calls: the filter runs once per block that arrives,
	 * and fresh vectors here zeroed the area (twice) and went back to
	 * the allocator every time. Unused for the byte-per-sample layouts.
	 */
	std::unique_ptr<uint8_t[]> filter_raw_;
	size_t filter_scratch_ = 0;
};

} // namespace data
} // namespace pv

#endif // PULSEVIEW_PV_DATA_LOGICSEGMENT_HPP
