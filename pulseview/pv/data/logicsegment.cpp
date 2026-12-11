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

#include "config.h" // For HAVE_UNALIGNED_LITTLE_ENDIAN_ACCESS
#include <QDebug>
#include <extdef.h>
#include <unistd.h>
#include <cassert>
#include <cmath>

#include <iostream>
#include <fstream>

#include "logic.hpp"
#include "logicsegment.hpp"

#include <libsigrokcxx/libsigrokcxx.hpp>
#include <algorithm>
using std::max;
using std::min;
#define MB(n) ((n) * UINT64_C(1000000) * sizeof(char))
#define GB(n) ((n) * UINT64_C(1000000000) * sizeof(char)))
using namespace std;

using std::lock_guard;
using std::recursive_mutex;
using std::max;
using std::min;
using std::shared_ptr;
using std::vector;

/*
 * How much of a rebuild the filtering pass accounts for. It walks every
 * sample, the mip map that follows only every eighth, so the bar moves at
 * roughly the same speed in both halves.
 */
static const int kFilterShare = 70;

using sigrok::Logic;

namespace pv {
namespace data {

const int LogicSegment::MipMapScalePower = 4;
const int LogicSegment::MipMapScaleFactor = 1 << MipMapScalePower;
const float LogicSegment::LogMipMapScaleFactor = logf(MipMapScaleFactor);
const uint64_t LogicSegment::MipMapDataUnit = 8 * 1024; // bytes

LogicSegment::LogicSegment(pv::data::Logic& owner, uint32_t segment_id,
	unsigned int unit_size,	uint64_t samplerate,
	uint64_t max_samples) :
	Segment(segment_id, samplerate, unit_size),
	owner_(owner),
	last_append_sample_(0),
	last_append_accumulator_(0),
	last_append_extra_(0)
{
	samplerate_ = samplerate;
	memset(mipmapAppendLength_, 0, sizeof(mipmapAppendLength_));
	memset(mip_map_, 0, sizeof(mip_map_));
	bad_memory_ = false;

	if (max_samples > 0) {
		uint64_t level_samples = max_samples / MipMapScaleFactor;
		for (unsigned int i = 0; i < ScaleStepCount; i++) {
			uint64_t needed_bytes = ((level_samples + MipMapDataUnit - 1) /
				MipMapDataUnit) * MipMapDataUnit * unit_size_;

			if (needed_bytes == 0) {
				level_samples /= MipMapScaleFactor;
				continue;
			}

			mip_map_[i].data = malloc(needed_bytes);
			if (mip_map_[i].data != nullptr) {
				mip_map_[i].data_length = needed_bytes;
				mipmapAppendLength_[i] = needed_bytes;
			} else {
				qDebug() << "malloc failed for mipmap level" << i
					<< "requested" << needed_bytes << "bytes";
			}

			level_samples /= MipMapScaleFactor;
			if (level_samples == 0)
				break;
		}
	} else {
		/*
		 * No sample count to size the levels from. Leave them empty rather
		 * than reserving a fixed 500 MB for the first level and 100 MB for
		 * each of the others, which is what used to happen here: the mip
		 * map is only an optimisation, and the code that reads it falls
		 * back to walking the samples wherever a level has no data.
		 */
	}
}

LogicSegment::~LogicSegment()
{
	lock_guard<recursive_mutex> lock(mutex_);

	for (MipMapLevel &l : mip_map_){
		free(l.data);
	}
	memset(mipmapAppendLength_, 0, sizeof(mipmapAppendLength_));
	bad_memory_ = false;
}

shared_ptr<const LogicSegment> LogicSegment::get_shared_ptr() const
{
	shared_ptr<const Segment> ptr = nullptr;

	try {
		ptr = shared_from_this();
	} catch (std::exception& e) {
		/* Do nothing, ptr remains a null pointer */
	}
	return ptr ? std::dynamic_pointer_cast<const LogicSegment>(ptr) : nullptr;
}

template <class T>
void LogicSegment::downsampleTmain(const T*&in, T &acc, T &prev)
{
	// Accumulate one sample at a time
	for (uint64_t i = 0; i < MipMapScaleFactor; i++) {
		T sample = *in++;
		acc |= prev ^ sample;
		prev = sample;	
	}
}

template <>
void LogicSegment::downsampleTmain<uint8_t>(const uint8_t*&in, uint8_t &acc, uint8_t &prev)
{
	// Handle 8 bit samples in 32 bit steps
	uint32_t prev32 = prev | prev << 8 | prev << 16 | prev << 24;
	uint32_t acc32 = acc;
	const uint32_t *in32 = (const uint32_t*)in;
	for (uint64_t i = 0; i < MipMapScaleFactor; i += 4) {
		uint32_t sample32 = *in32++;
		acc32 |= prev32 ^ sample32;
		prev32 = sample32;
	}
	// Reduce result back to uint8_t
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
	prev = (prev32 >> 24) & 0xff; // MSB is last
#elif __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
	prev = prev32 & 0xff; // LSB is last
#else
#error Endianness unknown
#endif
	acc |= acc32 & 0xff;
	acc |= (acc32 >> 8) & 0xff;
	acc |= (acc32 >> 16) & 0xff;
	acc |= (acc32 >> 24) & 0xff;
	in = (const uint8_t*)in32;
}

template <>
void LogicSegment::downsampleTmain<uint16_t>(const uint16_t*&in, uint16_t &acc, uint16_t &prev)
{
	// Handle 16 bit samples in 32 bit steps
	uint32_t prev32 = prev | prev << 16;
	uint32_t acc32 = acc;
	const uint32_t *in32 = (const uint32_t*)in;
	for (uint64_t i = 0; i < MipMapScaleFactor; i += 2) {
		uint32_t sample32 = *in32++;
		acc32 |= prev32 ^ sample32;
		prev32 = sample32;
	}
	// Reduce result back to uint16_t
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
	prev = (prev32 >> 16) & 0xffff; // MSB is last
#elif __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
	prev = prev32 & 0xffff; // LSB is last
#else
#error Endian unknown
#endif
	acc |= acc32 & 0xffff;
	acc |= (acc32 >> 16) & 0xffff;
	in = (const uint16_t*)in32;
}

template <class T>
void LogicSegment::downsampleT(const uint8_t *in_, uint8_t *&out_, uint64_t len)
{
	const T *in = (const T*)in_;
	T *out = (T*)out_;
	T prev = last_append_sample_;
	T acc = last_append_accumulator_;

	// Try to complete the previous downsample
	if (last_append_extra_) {
		while (last_append_extra_ < MipMapScaleFactor && len > 0) {
			T sample = *in++;
			acc |= prev ^ sample;
			prev = sample;
			last_append_extra_++;
			len--;
		}
		if (!len) {
			// Not enough samples available to complete downsample
			last_append_sample_ = prev;
			last_append_accumulator_ = acc;
			return;
		}
		// We have a complete downsample
		*out++ = acc;
		acc = 0;
		last_append_extra_ = 0;
	}

	// Handle complete blocks of MipMapScaleFactor samples
	while (len >= MipMapScaleFactor) {
		downsampleTmain<T>(in, acc, prev);
		len -= MipMapScaleFactor;
		// Output downsample
		*out++ = acc;
		acc = 0;
	}

	// Process remainder, not enough for a complete sample
	while (len > 0) {
		T sample = *in++;
		acc |= prev ^ sample;
		prev = sample;
		last_append_extra_++;
		len--;
		
	}
	// Update context
	last_append_sample_ = prev;
	last_append_accumulator_ = acc;
	out_ = (uint8_t *)out;
}

void LogicSegment::downsampleGeneric(const uint8_t *in, uint8_t *&out, uint64_t len)
{
	// Downsample using the generic unpack_sample()
	// which can handle any width between 1 and 8 bytes
	uint64_t prev = last_append_sample_;
	uint64_t acc = last_append_accumulator_;

	// Try to complete the previous downsample
	if (last_append_extra_) {
		while (last_append_extra_ < MipMapScaleFactor && len > 0) {
			const uint64_t sample = unpack_sample(in);
			in += unit_size_;
			acc |= prev ^ sample;
			prev = sample;
			last_append_extra_++;
			len--;	
		}
		if (!len) {
			// Not enough samples available to complete downsample
			last_append_sample_ = prev;
			last_append_accumulator_ = acc;
			return;
		}
		// We have a complete downsample
		pack_sample(out, acc);
		out += unit_size_;
		acc = 0;
		last_append_extra_ = 0;
	}

	// Handle complete blocks of MipMapScaleFactor samples
	while (len >= MipMapScaleFactor) {
		// Accumulate one sample at a time
		for (uint64_t i = 0; i < MipMapScaleFactor; i++) {
			const uint64_t sample = unpack_sample(in);
			in += unit_size_;
			acc |= prev ^ sample;
			prev = sample;	
		}
		len -= MipMapScaleFactor;
		// Output downsample
		pack_sample(out, acc);
		out += unit_size_;
		acc = 0;
	}

	// Process remainder, not enough for a complete sample
	while (len > 0) {
		const uint64_t sample = unpack_sample(in);
		in += unit_size_;
		acc |= prev ^ sample;
		prev = sample;
		last_append_extra_++;
		len--;		
	}

	// Update context
	last_append_sample_ = prev;
	last_append_accumulator_ = acc;
}

inline uint64_t LogicSegment::unpack_sample(const uint8_t *ptr) const
{
// #ifdef HAVE_UNALIGNED_LITTLE_ENDIAN_ACCESS
// 	return *(uint64_t*)ptr;
// #else
	uint64_t value = 0;
	switch (unit_size_) {
	default:
		value |= ((uint64_t)ptr[7]) << 56;
		/* FALLTHRU */
	case 7:
		value |= ((uint64_t)ptr[6]) << 48;
		/* FALLTHRU */
	case 6:
		value |= ((uint64_t)ptr[5]) << 40;
		/* FALLTHRU */
	case 5:
		value |= ((uint64_t)ptr[4]) << 32;
		/* FALLTHRU */
	case 4:
		value |= ((uint32_t)ptr[3]) << 24;
		/* FALLTHRU */
	case 3:
		value |= ((uint32_t)ptr[2]) << 16;
		/* FALLTHRU */
	case 2:
		value |= ptr[1] << 8;
		/* FALLTHRU */
	case 1:
		value |= ptr[0];
		/* FALLTHRU */
	case 0:
		break;
	}
	return value;
// #endif
}

inline void LogicSegment::pack_sample(uint8_t *ptr, uint64_t value)
{
// #ifdef HAVE_UNALIGNED_LITTLE_ENDIAN_ACCESS
// 	*(uint64_t*)ptr = value;
// #else
	switch (unit_size_) {
	default:
		ptr[7] = value >> 56;
		/* FALLTHRU */
	case 7:
		ptr[6] = value >> 48;
		/* FALLTHRU */
	case 6:
		ptr[5] = value >> 40;
		/* FALLTHRU */
	case 5:
		ptr[4] = value >> 32;
		/* FALLTHRU */
	case 4:
		ptr[3] = value >> 24;
		/* FALLTHRU */
	case 3:
		ptr[2] = value >> 16;
		/* FALLTHRU */
	case 2:
		ptr[1] = value >> 8;
		/* FALLTHRU */
	case 1:
		ptr[0] = value;
		/* FALLTHRU */
	case 0:
		break;
	}
// #endif
}

void LogicSegment::append_payload(shared_ptr<sigrok::Logic> logic)
{
	assert(unit_size_ == logic->unit_size());
	assert((logic->data_length() % unit_size_) == 0);
	if (!bad_memory_){
		append_payload(logic->data_pointer(), logic->data_length());
	}
}

void LogicSegment::append_payload(void *data, uint64_t data_size)
{
	assert(unit_size_ > 0);
	assert((data_size % unit_size_) == 0);
	lock_guard<recursive_mutex> lock(mutex_);

	uint64_t prev_sample_count = sample_count_;
	uint64_t sample_count = 0;
	if (channel_num_ < 8)
		sample_count = (uint64_t)(data_size * unit_size_temp);
	else
		sample_count = data_size / unit_size_;

	if (!bad_memory_){
		try{
			if (channel_num_ < 8)
				append_samples(data, data_size);
			else
				append_samples(data, sample_count);
		}catch(...){
			qDebug () << "bad allocation catch";
			bad_memory_ = true;
			Q_EMIT memoryError();
			return;
		}
	}else{
		return;
	}
	// Generate the first mip-map from the data
	if (filter_active_)
		advance_filter_locked();
	append_payload_to_mipmap();
	if (sample_count > 1)
		owner_.notify_samples_added(SharedPtrToSegment(shared_from_this()),
			prev_sample_count + 1, prev_sample_count + 1 + sample_count);
	else
		owner_.notify_samples_added(SharedPtrToSegment(shared_from_this()),
			prev_sample_count + 1, prev_sample_count + 1);
}

void LogicSegment::append_payload_decode(void *data, uint64_t data_size)
{
	assert(unit_size_ > 0);
	assert((data_size % unit_size_) == 0);

	const uint64_t prev_sample_count = sample_count_;
	const uint64_t sample_count = data_size / unit_size_;

	if (!bad_memory_){
		try{
			append_samples(data, sample_count);
		}catch(...){
			qDebug() << __FILE__ << " :" << __LINE__ << ":bad allocation catch";
			bad_memory_ = true;
			Q_EMIT memoryError();
			return;
		}
	}else{
		return;
	}
	// Generate the first mip-map from the data
	append_payload_to_mipmap_decode();
	if (sample_count > 1)
		owner_.notify_samples_added(SharedPtrToSegment(shared_from_this()),
			prev_sample_count + 1, prev_sample_count + 1 + sample_count);
	else
		owner_.notify_samples_added(SharedPtrToSegment(shared_from_this()),
			prev_sample_count + 1, prev_sample_count + 1);
}

void LogicSegment::append_subsignal_payload(unsigned int index, void *data,
	uint64_t data_size, vector<uint8_t>& destination)
{
	if (index == 0)
		destination.resize(data_size * unit_size_, 0);

	// Set the bits for this sub-signal where needed
	// Note: the bytes in *data must either be 0 or 1, nothing else
	unsigned int index_byte_offs = index / 8;
	uint8_t* output_data = destination.data() + index_byte_offs;
	uint8_t* input_data = (uint8_t*)data;

	for (uint64_t i = 0; i < data_size; i++) {
		assert((i * unit_size_ + index_byte_offs) < destination.size());
		*output_data |= (input_data[i] << index);
		output_data += unit_size_;
	}

	if (index == owner_.num_channels() - 1) {
		// We gathered sample data of all sub-signals, let's append it
		append_payload(destination.data(), destination.size());
		destination.clear();
	}
}

void LogicSegment::get_samples(int64_t start_sample,
	int64_t end_sample, uint8_t* dest) const
{
	assert(start_sample >= 0);
	assert(start_sample <= (int64_t)sample_count_);
	assert(end_sample >= 0);
	assert(end_sample <= (int64_t)sample_count_);
	assert(start_sample <= end_sample);
	assert(dest != nullptr);

	lock_guard<recursive_mutex> lock(mutex_);

	get_raw_samples(start_sample, (end_sample - start_sample), dest);
}

bool LogicSegment::has_filter() const
{
	return filter_active_ != 0;
}

unsigned int LogicSegment::filter_width(unsigned int channel) const
{
	return channel < SR_LOGIC_FILTER_MAX_CHANNELS ? filter_width_[channel] : 0;
}

void LogicSegment::set_input_filtered(bool on)
{
	lock_guard<recursive_mutex> lock(mutex_);

	input_filtered_ = on;

	if (!on)
		return;

	/* Whatever was filtered before belongs to a capture that kept raw
	 * samples; this segment has none of them. */
	filtered_.clear();
	filtered_samples_ = 0;
	filter_active_ = 0;
}

void LogicSegment::set_filter_widths(const uint8_t *widths, unsigned int channels)
{
	lock_guard<recursive_mutex> lock(mutex_);

	uint16_t active = 0;
	bool changed = false;

	if (channels == 0)
		channels = channel_num_;
	if (channels > channel_num_)
		channels = channel_num_;
	if (channels > SR_LOGIC_FILTER_MAX_CHANNELS)
		channels = SR_LOGIC_FILTER_MAX_CHANNELS;
	if (channels != filter_channels_) {
		filter_channels_ = channels;
		changed = true;
	}

	for (unsigned int i = 0; i < SR_LOGIC_FILTER_MAX_CHANNELS; i++) {
		uint8_t w = (widths && i < channels) ? widths[i] : 0;

		if (w > SR_LOGIC_FILTER_MAX_WIDTH)
			w = SR_LOGIC_FILTER_MAX_WIDTH;
		if (w != filter_width_[i])
			changed = true;
		filter_width_[i] = w;
		if (w)
			active |= (uint16_t)(1u << i);
	}

	filter_active_ = input_filtered_ ? 0 : active;

	/*
	 * The data already carries the widths, so there is nothing to rebuild and
	 * no copy to keep. Only the stored widths change, to answer what the
	 * capture was taken with.
	 */
	if (input_filtered_)
		return;

	if (!changed)
		return;

	/*
	 * Everything filtered so far was judged with the old widths. Rebuilding
	 * is what makes a width change show up on data that is already there.
	 */
	filtered_.clear();
	filtered_samples_ = 0;
	sr_logic_filter_reset(&filter_state_, filter_width_.data(), filter_channels_,
		unit_size_);

	if (sample_count_ > 0)
		rebuild_filter_locked();
}

void LogicSegment::get_samples_filtered(uint64_t start_sample, uint64_t count,
	uint8_t *dest) const
{
	if (!count || !dest)
		return;

	lock_guard<recursive_mutex> lock(mutex_);

	if (!filter_active_) {
		get_raw_samples(start_sample, count, dest);
		return;
	}

	if (start_sample >= sample_count_)
		return;
	if (count > sample_count_ - start_sample)
		count = sample_count_ - start_sample;

	const uint64_t done = min(count, filtered_samples_ > start_sample
		? filtered_samples_ - start_sample : 0);

	if (done) {
		uint64_t left = done;
		uint64_t index = start_sample;
		uint8_t *dest_ptr = dest;

		while (left) {
			uint64_t avail = 0;
			const uint8_t *src = filtered_.run(index, unit_size_, &avail);

			/*
			 * The store is expected to cover everything it reports as
			 * settled; falling back to the raw samples keeps a caller
			 * from reading past what was copied instead of seeing a hole.
			 */
			if (!src || !avail) {
				get_raw_samples(index, left, dest_ptr);
				break;
			}

			const uint64_t n = min(left, avail);

			memcpy(dest_ptr, src, (size_t)(n * unit_size_));
			dest_ptr += n * unit_size_;
			index += n;
			left -= n;
		}
	}
	if (done < count)
		get_raw_samples(start_sample + done, count - done,
			dest + (size_t)(done * unit_size_));
}

void LogicSegment::set_progress_callback(std::function<void(int)> callback)
{
	lock_guard<recursive_mutex> lock(mutex_);
	progress_callback_ = std::move(callback);
}

void LogicSegment::advance_filter_locked()
{
	if (!filter_active_)
		return;

	const unsigned int us = unit_size_;
	const uint64_t from = filter_state_.pos;

	if (from >= sample_count_)
		return;

	const uint64_t count = sample_count_ - from;

	/*
	 * get_raw_samples() hands back one sample per unit_size bytes even for
	 * the layouts that pack several samples into a byte, which is exactly
	 * the shape the filter works on.
	 *
	 * Fed in slices rather than in one go: a rebuild of a long capture runs
	 * for seconds on the GUI thread, and a single call would keep the
	 * progress bar at zero for all of it. The filter carries its state
	 * across calls by design, so slicing changes nothing but the timing.
	 *
	 * The filter writes into a slice sized scratch buffer and the settled
	 * samples are then copied into the block store: its output runs behind
	 * its input by the lag, so a continuous destination pointer cannot be
	 * assumed to line up with a block boundary.
	 */
	const uint64_t slice = 1u << 20;
	const size_t scratch = (size_t)(min(slice, count) * us);
	std::vector<uint8_t> raw(scratch);
	std::vector<uint8_t> out(scratch);

	for (uint64_t done = 0; done < count; ) {
		const uint64_t part = min(slice, count - done);

		get_raw_samples(from + done, part, raw.data());

		const uint64_t written = sr_logic_filter_transform(&filter_state_,
			raw.data(), out.data(), part, us);

		if (written)
			filtered_.append(out.data(), written, us);

		filtered_samples_ += written;
		done += part;

		report_progress((int)(done * kFilterShare / count));
	}
}

void LogicSegment::finalize_filter_locked()
{
	if (!filter_active_)
		return;

	const unsigned int us = unit_size_;

	if (filtered_samples_ >= sample_count_)
		return;

	/*
	 * The last samples of a capture have nothing after them to judge them.
	 * Each channel falls back on its own width here rather than on the
	 * widest one: a channel set to 1 is settled one sample later, and
	 * freezing it for the whole `lag` would lose the tail of a narrow
	 * channel that sits next to a wide one. Where the remaining samples of a
	 * channel are all the same level, the raw value is right; otherwise the
	 * last settled level stands. A width of 0 keeps its samples untouched.
	 */
	const uint64_t base = filtered_samples_;
	const uint64_t missing = sample_count_ - base;

	filtered_.grow_to(sample_count_, us);

	std::vector<uint8_t> tail((size_t)(missing * us));
	get_raw_samples(base, missing, tail.data());

	for (uint64_t i = 0; i < missing; i++) {
		const uint64_t y = unpack_sample(tail.data() + (size_t)(i * us));
		uint64_t out = y;
		uint16_t decide = filter_state_.enabled;

		while (decide) {
			const unsigned int c = sr_ctz16(decide);
			const uint64_t bit = 1ULL << c;
			const uint64_t w = filter_width_[c];
			bool changes = false;
			uint64_t k;

			decide = (uint16_t)(decide & ~(1u << c));

			for (k = 1; k <= w && i + k < missing; k++) {
				const uint64_t next =
					unpack_sample(tail.data() + (size_t)((i + k) * us));
				if ((next ^ y) & bit) {
					changes = true;
					break;
				}
			}

			if (changes)
				/* A change inside the window: keep the settled level. */
				out = (out & ~bit) | ((uint64_t)filter_state_.last_y & bit);
		}

		pack_sample(filtered_.at(base + i, us), out);
	}
	filtered_samples_ = sample_count_;
}

void LogicSegment::rebuild_filter_locked()
{
	filtered_.clear();
	filtered_samples_ = 0;
	sr_logic_filter_reset(&filter_state_, filter_width_.data(), filter_channels_,
		unit_size_);

	/*
	 * Turning the filter off has to put the mip map back on the raw samples.
	 * The map is what the zoomed-out view and the decoder's constant-range
	 * check read, and leaving it empty would make both fall back to walking
	 * every sample or to answering "not constant" for good.
	 */
	if (!filter_active_) {
		free_mipmaps_locked();
		append_payload_to_mipmap();
		report_progress(100);
		return;
	}

	advance_filter_locked();
	finalize_filter_locked();
	rebuild_mipmap_from_filtered_locked();
	report_progress(100);
}

void LogicSegment::set_complete()
{
	{
		lock_guard<recursive_mutex> lock(mutex_);

		if (filter_active_) {
			finalize_filter_locked();
			advance_mipmap_from_filtered_locked();
		}
	}

	Segment::set_complete();
}

bool LogicSegment::is_range_constant(uint64_t start, uint64_t count) const
{
	if (count == 0)
		return true;

	// Must have mip-map level 0 data
	if (!mip_map_[0].data)
		return false;

	lock_guard<recursive_mutex> lock(mutex_);

	const uint64_t scale = MipMapScaleFactor;  // 16
	const unsigned int usize = unit_size_;

	// Mip-map level 0: every 'scale' samples produce one downsample entry.
	// Each entry is usize bytes. Entry is 0 iff no transition in that block.
	// Entry index = sample_index / scale

	const uint8_t* ds_data = (const uint8_t*)mip_map_[0].data;
	const uint64_t ds_length = mip_map_[0].data_length;

	/*
	 * The blocks below are cut from the mip map, which already carries the
	 * filtered levels; the two partial blocks at either end are read sample
	 * by sample and have to come from the same place, or a glitch that the
	 * map has dropped would still make the range look busy.
	 */
	auto read_level = [this](uint64_t index, uint8_t *buf) {
		if (filter_active_ && index < filtered_samples_) {
			uint64_t avail = 0;
			const uint8_t *p = filtered_.run(index, unit_size_, &avail);

			if (p && avail) {
				memcpy(buf, p, unit_size_);
				return;
			}
		}
		get_raw_samples(index, 1, buf);
	};

	// Range of fully-aligned mip-map blocks
	uint64_t first_full_block = ((start + scale - 1) / scale) * scale;  // ceil to block boundary
	uint64_t last_full_block = ((start + count) / scale) * scale;        // floor to block boundary

	// Check mip-map level 0 for fully-aligned blocks
	if (first_full_block < last_full_block) {
		uint64_t ds_first = first_full_block / scale;
		uint64_t ds_last = last_full_block / scale;

		for (uint64_t ds = ds_first; ds < ds_last; ds++) {
			uint64_t off = ds * usize;
			if (off + usize > ds_length)
				return false;  // Beyond mip-map range, conservative
			for (unsigned int b = 0; b < usize; b++) {
				if (ds_data[off + b] != 0)
					return false;  // Transition found
			}
		}
	}

	// Check head partial block: samples [start, first_full_block)
	// These are < scale samples before the first aligned block.
	// Compare first sample with the last sample in this partial range.
	if (start < first_full_block && first_full_block <= start + count) {
		uint64_t head_end = first_full_block;
		if (head_end > start + count)
			head_end = start + count;

		// Read first and last sample of head range, compare
		uint8_t first_buf[8] = {0}, last_buf[8] = {0};
		if (head_end - start > 1) {
			read_level(start, first_buf);
			read_level(head_end - 1, last_buf);
			for (unsigned int b = 0; b < usize; b++) {
				if (first_buf[b] != last_buf[b])
					return false;
			}
		}
	}

	// Check tail partial block: samples [last_full_block, start+count)
	if (last_full_block < start + count && last_full_block > start) {
		uint64_t tail_start = last_full_block;
		uint64_t tail_end = start + count;

		// Read first and last sample of tail range, compare
		uint8_t first_buf[8] = {0}, last_buf[8] = {0};
		if (tail_end - tail_start > 1) {
			read_level(tail_start, first_buf);
			read_level(tail_end - 1, last_buf);
			for (unsigned int b = 0; b < usize; b++) {
				if (first_buf[b] != last_buf[b])
					return false;
			}
		}
	}

	return true;
}

void LogicSegment::get_subsampled_edges(
	vector<EdgePair> &edges,
	uint64_t start, uint64_t end,
	float min_length, int sig_index, bool first_change_only)
{
	uint64_t index = start;
	unsigned int level;
	bool last_sample;
	bool fast_forward;

	assert(start <= end);
	assert(min_length > 0);
	assert(sig_index >= 0);
	assert(sig_index < 64);

	lock_guard<recursive_mutex> lock(mutex_);

	/*
	 * Make sure we only process as many samples as we have. The last sample
	 * is at count - 1, so an end clamped to the count itself would be read
	 * past the end by get_unpacked_sample() below -- the check inside that
	 * one is an assertion, and a release build drops it.
	 */
	const uint64_t sample_count = get_sample_count();
	if (sample_count == 0)
		return;
	if (start >= sample_count)
		start = sample_count - 1;
	if (end > sample_count - 1)
		end = sample_count - 1;
	if (end < start)
		end = start;

	const uint64_t block_length = (uint64_t)max(min_length, 1.0f);
	const unsigned int min_level = max((int)floorf(logf(min_length) /
		LogMipMapScaleFactor) - 1, 0);
	const uint64_t sig_mask = 1ULL << sig_index;

	// Store the initial state
	last_sample = (get_unpacked_sample(start) & sig_mask) != 0;
	if (!first_change_only)
		edges.emplace_back(index++, last_sample);

	while (index + block_length <= end) {
		//----- Continue to search -----//
		level = min_level;

		// We cannot fast-forward if there is no mip-map data at
		// the minimum level.
		fast_forward = (mip_map_[level].data != nullptr);

		if (min_length < MipMapScaleFactor) {
			// Search individual samples up to the beginning of
			// the next first level mip map block
			const uint64_t final_index = min(end, pow2_ceil(index, MipMapScalePower));

			for (; index < final_index &&
					(index & ~((uint64_t)(~0) << MipMapScalePower)) != 0;
					index++) {

				const bool sample = (get_unpacked_sample(index) & sig_mask) != 0;

				// If there was a change we cannot fast forward
				if (sample != last_sample) {
					fast_forward = false;
					break;
				}
			}
		} else {
			// If resolution is less than a mip map block,
			// round up to the beginning of the mip-map block
			// for this level of detail
			const int min_level_scale_power = (level + 1) * MipMapScalePower;
			index = pow2_ceil(index, min_level_scale_power);
			if (index >= end)
				break;

			// We can fast forward only if there was no change
			const bool sample = (get_unpacked_sample(index) & sig_mask) != 0;
			if (last_sample != sample)
				fast_forward = false;
		}

		if (fast_forward) {

			// Fast forward: This involves zooming out to higher
			// levels of the mip map searching for changes, then
			// zooming in on them to find the point where the edge
			// begins.

			// Slide right and zoom out at the beginnings of mip-map
			// blocks until we encounter a change
			while (true) {
				const int level_scale_power = (level + 1) * MipMapScalePower;
				const uint64_t offset = index >> level_scale_power;

				// Check if we reached the last block at this
				// level, or if there was a change in this block
				if (offset >= mip_map_[level].length ||
					(get_subsample(level, offset) &	sig_mask))
					break;

				if ((offset & ~((uint64_t)(~0) << MipMapScalePower)) == 0) {
					// If we are now at the beginning of a
					// higher level mip-map block ascend one
					// level
					if ((level + 1 >= ScaleStepCount) || (!mip_map_[level + 1].data))
						break;

					level++;
				} else {
					// Slide right to the beginning of the
					// next mip map block
					index = pow2_ceil(index + 1, level_scale_power);
				}
			}

			// Zoom in, and slide right until we encounter a change,
			// and repeat until we reach min_level
			while (true) {
				assert(mip_map_[level].data);

				const int level_scale_power = (level + 1) * MipMapScalePower;
				const uint64_t offset = index >> level_scale_power;

				// Check if we reached the last block at this
				// level, or if there was a change in this block
				if (offset >= mip_map_[level].length ||
						(get_subsample(level, offset) & sig_mask)) {
					// Zoom in unless we reached the minimum
					// zoom
					if (level == min_level)
						break;

					level--;
				} else {
					// Slide right to the beginning of the
					// next mip map block
					index = pow2_ceil(index + 1, level_scale_power);
				}
			}

			// If individual samples within the limit of resolution,
			// do a linear search for the next transition within the
			// block
			if (min_length < MipMapScaleFactor) {
				for (; index < end; index++) {
					const bool sample = (get_unpacked_sample(index) & sig_mask) != 0;
					if (sample != last_sample)
						break;
				}
			}
		}

		//----- Store the edge -----//

		// Take the last sample of the quanization block
		const int64_t final_index = index + block_length;
		if (index + block_length > end)
			break;

		// Store the final state
		const bool final_sample = (get_unpacked_sample(final_index - 1) & sig_mask) != 0;
		edges.emplace_back(index, final_sample);

		index = final_index;
		last_sample = final_sample;

		if (first_change_only)
			break;
	}

	// Add the final state
	if (!first_change_only) {
		const bool end_sample = get_unpacked_sample(end) & sig_mask;
		if (last_sample != end_sample)
			edges.emplace_back(end, end_sample);
		edges.emplace_back(end + 1, end_sample);
	}
}

bool LogicSegment::find_nearest_edge_right(uint64_t origin_sample, int sig_index,
	EdgePair &result)
{
	if (origin_sample >= sample_count_.load())
		return false;

	lock_guard<recursive_mutex> lock(mutex_);

	const uint64_t sig_mask = 1ULL << sig_index;
	const bool origin_level = (get_unpacked_sample(origin_sample) & sig_mask) != 0;

	unsigned int level = 0;
	uint64_t offset = origin_sample >> ((level + 1) * MipMapScalePower);

	while (true) {
		if (!mip_map_[level].data) {
			for (uint64_t i = origin_sample + 1; i < sample_count_; i++) {
				const bool sample = (get_unpacked_sample(i) & sig_mask) != 0;
				if (sample != origin_level) {
					result = EdgePair(i, sample);
					return true;
				}
			}
			return false;
		}

		if (offset >= mip_map_[level].length)
			return false;

		if ((get_subsample(level, offset) & sig_mask) != 0) {
			if (level > 0) {
				level--;
				offset = offset * MipMapScaleFactor;
				if (offset >= mip_map_[level].length)
					offset = mip_map_[level].length > 0 ?
						mip_map_[level].length - 1 : 0;
				continue;
			} else {
				const uint64_t block_start = offset * MipMapScaleFactor;
				const uint64_t block_end = min(block_start + MipMapScaleFactor,
					sample_count_.load());
				for (uint64_t i = max(block_start, origin_sample + 1);
						i < block_end; i++) {
					const bool sample = (get_unpacked_sample(i) & sig_mask) != 0;
					if (sample != origin_level) {
						result = EdgePair(i, sample);
						return true;
					}
				}
				offset++;
				if (offset % MipMapScaleFactor == 0 &&
					level + 1 < ScaleStepCount &&
					mip_map_[level + 1].data) {
					level++;
					offset = offset >> MipMapScalePower;
				}
				continue;
			}
		} else {
			offset++;
			if (offset % MipMapScaleFactor == 0 &&
				level + 1 < ScaleStepCount &&
				mip_map_[level + 1].data) {
				level++;
				offset = offset >> MipMapScalePower;
			}
		}
	}

	return false;
}

bool LogicSegment::find_nearest_edge_left(uint64_t origin_sample, int sig_index,
                                          EdgePair &result)
{
    if (origin_sample == 0 || origin_sample >= sample_count_.load())
        return false;

    lock_guard<recursive_mutex> lock(mutex_);
    const uint64_t sig_mask = 1ULL << sig_index;
    const bool origin_level = (get_unpacked_sample(origin_sample) & sig_mask) != 0;

    // ========== Fix: origin_sample is itself a transition edge, return the adjacent left edge directly ==========
    if (origin_sample > 0)
    {
        bool prev_level = (get_unpacked_sample(origin_sample - 1) & sig_mask) != 0;
        if (prev_level != origin_level)
        {
            result = EdgePair(origin_sample, origin_level);
            return true;
        }
    }

    unsigned int level = 0;
    uint64_t offset = origin_sample >> ((level + 1) * MipMapScalePower);

    while (true)
    {
        if (!mip_map_[level].data)
        {
            // Mipmap not ready, scan sample by sample to the left
            for (int64_t i = static_cast<int64_t>(origin_sample) - 1; i >= 0; --i)
            {
                const bool sample = (get_unpacked_sample(static_cast<uint64_t>(i)) & sig_mask) != 0;
                if (sample != origin_level)
                {
                    result = EdgePair(static_cast<uint64_t>(i) + 1, origin_level);
                    return true;
                }
            }
            return false;
        }

        if (mip_map_[level].length == 0)
            return false;

        if (offset >= mip_map_[level].length)
            offset = mip_map_[level].length - 1;

        if ((get_subsample(level, offset) & sig_mask) != 0)
        {
            if (level > 0)
            {
                level--;
                offset = offset * MipMapScaleFactor + MipMapScaleFactor - 1;

                // ========== Fix: after descending the mipmap has no data, bail out to avoid an out-of-range get_subsample ==========
                if (mip_map_[level].length == 0)
                    return false;

                if (offset >= mip_map_[level].length)
                    offset = mip_map_[level].length - 1;
                continue;
            }
            else
            {
                // level == 0, raw resolution, scan within the block
                const uint64_t block_start = offset * MipMapScaleFactor;
                const uint64_t block_end = min(block_start + MipMapScaleFactor,
                                                    sample_count_.load());
                const uint64_t scan_upper = min(block_end, origin_sample);

                // NOTE: mipmap diff accumulator uses continuous 'prev' across block boundaries,
                // so a transition at block_start-1 -> block_start is reflected in this block's diff.
                // Therefore we must also scan block_start - 1 to find the closest edge.
                int64_t scan_low = static_cast<int64_t>(block_start) - 1;
                if (scan_low < 0)
                    scan_low = 0;
                int64_t i = static_cast<int64_t>(scan_upper) - 1;
                for (; i >= scan_low; --i)
                {
                    const bool sample = (get_unpacked_sample(static_cast<uint64_t>(i)) & sig_mask) != 0;
                    if (sample != origin_level)
                    {
                        result = EdgePair(static_cast<uint64_t>(i) + 1, origin_level);
                        return true;
                    }
                }

                if (offset == 0)
                    return false;

                offset--;
                if (((offset + 1) % MipMapScaleFactor == 0) &&
                    (level + 1 < ScaleStepCount) &&
                    mip_map_[level + 1].data)
                {
                    level++;
                    offset = offset >> MipMapScalePower;
                }
                continue;
            }
        }
        else
        {
            if (offset == 0)
                return false;

            offset--;
            if (((offset + 1) % MipMapScaleFactor == 0) &&
                (level + 1 < ScaleStepCount) &&
                mip_map_[level + 1].data)
            {
                level++;
                offset = offset >> MipMapScalePower;
            }
        }
    }
    return false;
}

bool LogicSegment::get_change_extents(uint64_t sig_mask, uint64_t &first,
	uint64_t &last) const
{
	lock_guard<recursive_mutex> lock(mutex_);

	const uint64_t count = sample_count_.load();
	const uint64_t blocks = mip_map_[0].length;

	if (!count || !mip_map_[0].data || !blocks)
		return false;

	/*
	 * A run is a stretch of blocks that keep changing; a quarter of a
	 * percent of quiet blocks in between is still the same burst. Anything
	 * longer starts a new run, so one edge at the start of the capture no
	 * longer drags the answer across the whole of it.
	 */
	const uint64_t gap_limit = max<uint64_t>(1, blocks / 400);

	uint64_t best_lo = 0, best_hi = 0, best_hits = 0;
	uint64_t run_lo = 0, run_last = 0, run_hits = 0, gap = 0;
	bool in_run = false;

	for (uint64_t i = 0; i < blocks; i++) {
		if (!(get_subsample(0, i) & sig_mask)) {
			if (in_run && ++gap > gap_limit) {
				if (run_hits > best_hits) {
					best_hits = run_hits;
					best_lo = run_lo;
					best_hi = run_last;
				}

				in_run = false;
				run_hits = 0;
				gap = 0;
			}

			continue;
		}

		if (!in_run) {
			in_run = true;
			run_lo = i;
			run_hits = 0;
		}

		gap = 0;
		run_last = i;
		run_hits++;
	}

	if (in_run && run_hits > best_hits) {
		best_hits = run_hits;
		best_lo = run_lo;
		best_hi = run_last;
	}

	if (!best_hits)
		return false;

	first = best_lo * MipMapScaleFactor;
	last = min((best_hi + 1) * MipMapScaleFactor, count);

	return true;
}

void LogicSegment::get_surrounding_edges(vector<EdgePair> &dest,
	uint64_t origin_sample, float min_length, int sig_index)
{
	if (origin_sample >= sample_count_.load()){
		return;
	}

	EdgePair edge;

	if (find_nearest_edge_left(origin_sample, sig_index, edge))
		dest.push_back(edge);

	if (find_nearest_edge_right(origin_sample, sig_index, edge))
		dest.push_back(edge);
}

bool LogicSegment::wch_reallocate_mipmap_level(MipMapLevel &m, uint16_t level)
{
	lock_guard<recursive_mutex> lock(mutex_);
	uint64_t Length = 0;
	void* pData = nullptr;
	int Depth = 0;
	uint64_t mipmapAppendLength = mipmapAppendLength_[level];
	if (m.data_length == 0){
		mipmapAppendLength = 0;
	}
	if (level == 0){
		Depth = 3;
	}else{
		Depth = 2;
	}
	if (samplerate_ > SR_MHZ(500))
		Depth *= 2;
	
	uint64_t new_data_length = ((m.length + MipMapDataUnit - 1) /
		MipMapDataUnit) * MipMapDataUnit * unit_size_;

	if (new_data_length > m.data_length) {
		if (new_data_length > mipmapAppendLength){
			Length = Depth * new_data_length;
			qDebug() << "wch_reallocate_mipmap_level";
			void* old_data = m.data;
			while (!(pData = realloc(old_data, Length))){
				Depth--;
				if (Depth <= 0) break;
				Length = Depth * new_data_length;
			}
			if (pData && Depth > 0){
				m.data = pData;
				mipmapAppendLength = Depth * new_data_length;
				mipmapAppendLength_[level] = mipmapAppendLength;
			}
			if(pData == nullptr){
				qDebug() << __FILE__ << " :" << __LINE__ << ":realloc failed";
				Q_EMIT memoryError();
				return false;
			}
		}
		m.data_length = new_data_length;
	}
	return true;
}

bool LogicSegment::reallocate_mipmap_level(MipMapLevel &m)
{
	lock_guard<recursive_mutex> lock(mutex_);

	uint64_t new_data_length = ((m.length + MipMapDataUnit - 1) /
		MipMapDataUnit) * MipMapDataUnit * unit_size_;

	if (new_data_length > m.data_length) {
		// Padding is added to allow for the uint64_t write word
		void* new_data = realloc(m.data, new_data_length * sizeof(uint64_t));
		if (!new_data) {
			qDebug() << "reallocate_mipmap_level: realloc failed";
			return false;
		}
		m.data = new_data;
		m.data_length = new_data_length;
	}
	return true;
}

bool channel_switch_4(uint8_t* pSoure, uint64_t lBufferSize, uint8_t* pDest)
{
	if (!pDest || !pSoure)
		return false;
	uint64_t indexDest = 0;
	uint64_t indexSource = 0;
	for (; indexSource < lBufferSize; ++indexSource, indexDest += 2) {
		pDest[indexDest] = pSoure[indexSource] & 0x0F;
		pDest[indexDest + 1] = pSoure[indexSource] >> 4;
	}
	return true;
}

bool channel_switch_2(uint8_t* pSoure, uint64_t lBufferSize, uint8_t* pDest)
{
	if (!pDest || !pSoure)
		return false;
	uint64_t indexDest = 0;
	uint64_t indexSource = 0;
	for (; indexSource < lBufferSize; ++indexSource, indexDest += 4) {
		pDest[indexDest + 0] = pSoure[indexSource] & 0x03;
		pDest[indexDest + 1] = (pSoure[indexSource] >> 2) & 0x03;
		pDest[indexDest + 2] = (pSoure[indexSource] >> 4) & 0x03;
		pDest[indexDest + 3] = (pSoure[indexSource] >> 6) & 0x03;
	}
	return true;
}

void LogicSegment::advance_higher_mipmaps_locked()
{
	for (unsigned int level = 1; level < ScaleStepCount; level++) {
		MipMapLevel &m = mip_map_[level];
		const MipMapLevel &ml = mip_map_[level - 1];
		uint64_t prev_length = m.length;

		m.length = ml.length / MipMapScaleFactor;

		if (m.length == prev_length)
			break;

		if (!wch_reallocate_mipmap_level(m, level)) {
			m.length = prev_length;
			return;
		}

		const uint8_t *src_ptr = (uint8_t*)ml.data +
			unit_size_ * prev_length * MipMapScaleFactor;
		const uint8_t *const end_dest_ptr =
			(uint8_t*)m.data + unit_size_ * m.length;

		for (uint8_t *dest_ptr = (uint8_t*)m.data +
				unit_size_ * prev_length;
				dest_ptr < end_dest_ptr;
				dest_ptr += unit_size_) {
			uint64_t accumulator = 0;
			unsigned int diff_counter = MipMapScaleFactor;

			while (diff_counter-- > 0) {
				accumulator |= unpack_sample(src_ptr);
				src_ptr += unit_size_;
			}
			pack_sample(dest_ptr, accumulator);
		}
	}
}

/*
 * The mip map has to be built from what is drawn, not from what is stored: a
 * thumbnail that still shows a glitch while the zoomed waveform does not would
 * be two answers to one question.
 */
void LogicSegment::advance_mipmap_from_filtered_locked(int pct_from, int pct_to)
{
	if (bad_memory_ || !filter_active_)
		return;

	MipMapLevel &m0 = mip_map_[0];
	const uint64_t prev_length = m0.length;
	const uint64_t new_length = filtered_samples_ / MipMapScaleFactor;

	if (new_length == prev_length)
		return;

	m0.length = new_length;
	if (!wch_reallocate_mipmap_level(m0, 0)) {
		m0.length = prev_length;
		return;
	}

	/*
	 * A level 0 entry holds the channels that changed inside the block, the
	 * same answer downsampleT() gives for the raw path. OR-ing the samples
	 * instead marks a channel that merely stays high, and the renderer reads
	 * a set bit as "an edge is in this block": a clock that idles high came
	 * out as a solid band and its fast-forward never skipped anything, which
	 * is what made that view repaint at a full core.
	 */
	uint16_t prev = 0;

	if (prev_length) {
		uint64_t avail = 0;
		const uint8_t *p = filtered_.run(
			prev_length * MipMapScaleFactor - 1, unit_size_, &avail);

		prev = (p && avail) ? (uint16_t)unpack_sample(p) : 0;
	}

	const uint64_t span = new_length - prev_length;
	int reported = pct_from;

	for (uint64_t i = prev_length; i < new_length; i++) {
		const uint64_t first = i * MipMapScaleFactor;
		uint64_t avail = 0;
		const uint8_t *block = filtered_.run(first, unit_size_, &avail);
		uint16_t accumulator = 0;

		/*
		 * The sixteen samples of one entry are laid out as plain 8 or 16
		 * bit values for the two layouts this device produces, and reading
		 * them through unpack_sample() costs a switch per sample on the
		 * loop that walks the whole capture. The generic path stays for
		 * the wider layouts and for the entry that straddles a block
		 * boundary, which is at most one per million samples.
		 */
		if (block && avail >= MipMapScaleFactor && unit_size_ == 2) {
			for (unsigned int k = 0; k < MipMapScaleFactor; k++) {
				uint16_t s;

				memcpy(&s, block + (size_t)k * 2, 2);
				accumulator = (uint16_t)(accumulator | (prev ^ s));
				prev = s;
			}
		} else if (block && avail >= MipMapScaleFactor && unit_size_ == 1) {
			for (unsigned int k = 0; k < MipMapScaleFactor; k++) {
				const uint16_t s = block[k];

				accumulator = (uint16_t)(accumulator | (prev ^ s));
				prev = s;
			}
		} else {
			for (unsigned int k = 0; k < MipMapScaleFactor; k++) {
				const uint64_t index = first + k;
				uint64_t one = 0;
				const uint8_t *p = index < filtered_samples_
					? filtered_.run(index, unit_size_, &one) : nullptr;
				const uint16_t s = (p && one)
					? (uint16_t)unpack_sample(p) : 0;

				accumulator = (uint16_t)(accumulator | (prev ^ s));
				prev = s;
			}
		}

		pack_sample((uint8_t*)m0.data + (size_t)(i * unit_size_),
			accumulator);

		/* One report per percent: the callback redraws the window, and
		 * doing that per block would cost more than the work itself. */
		if (pct_from >= 0) {
			const int percent = pct_from +
				(int)((i - prev_length) * (uint64_t)(pct_to - pct_from) / span);
			if (percent > reported) {
				reported = percent;
				report_progress(percent);
			}
		}
	}

	advance_higher_mipmaps_locked();
}

void LogicSegment::free_mipmaps_locked()
{
	for (unsigned int level = 0; level < ScaleStepCount; level++) {
		free(mip_map_[level].data);
		mip_map_[level].data = nullptr;
		mip_map_[level].data_length = 0;
		mip_map_[level].length = 0;
		mipmapAppendLength_[level] = 0;
	}

	/*
	 * A rebuild starts again at sample 0, so the half finished block the
	 * incremental path was holding describes samples that are about to be
	 * read a second time. Left in place it would shift every block boundary
	 * by that offset and put a wrong entry at the start of the map.
	 */
	last_append_sample_ = 0;
	last_append_accumulator_ = 0;
	last_append_extra_ = 0;
}

void LogicSegment::rebuild_mipmap_from_filtered_locked()
{
	if (bad_memory_)
		return;

	free_mipmaps_locked();
	advance_mipmap_from_filtered_locked(kFilterShare, 100);
}

void LogicSegment::append_payload_to_mipmap()
{
	if (bad_memory_)
		return;

	if (filter_active_) {
		advance_mipmap_from_filtered_locked();
		return;
	}

	MipMapLevel &m0 = mip_map_[0];
	uint64_t prev_length;
	uint8_t *dest_ptr;
	SegmentDataIterator* it;
	uint64_t accumulator;
	unsigned int diff_counter;
	bool res;
	// Expand the data buffer to fit the new samples
	prev_length = m0.length;
	m0.length = sample_count_ / MipMapScaleFactor;

	// Break off if there are no new samples to compute
	if (m0.length == prev_length)
		return;

	res = wch_reallocate_mipmap_level(m0, 0);
	if (res == false) {
		m0.length = prev_length;
		// Mip-map is non-critical, skip but continue appending data
		return;
	}

	dest_ptr = (uint8_t*)m0.data + prev_length * unit_size_;

	// Iterate through the samples to populate the first level mipmap
	const uint64_t start_sample = prev_length * MipMapScaleFactor;
	const uint64_t end_sample = m0.length * MipMapScaleFactor;
	uint64_t len_sample = end_sample - start_sample;
	uint8_t* data_zoom_ptr = NULL;
	uint64_t count = 0;
	/*
	 * The zoom buffer is only for the two layouts that are packed into it
	 * below, and only when it is actually there: it is an auxiliary buffer,
	 * so a failed allocation leaves it null and the packing below would
	 * write through that null. channel_num_ values that do not pack into
	 * it, 16 for instance, take the plain path.
	 */
	const bool use_zoom =
		(channel_num_ == 2 || channel_num_ == 4) && (data_zoom != NULL);
	if (!use_zoom){
		it = begin_sample_iteration(start_sample);
		count = 0;
	}else{
		memset(data_zoom, 0, data_zoom_size_);
		data_zoom_ptr = data_zoom;
		it = begin_sample_iteration_Ex(start_sample, len_sample, data_zoom_ptr);
	}
	while (len_sample > 0){
		count = get_iterator_valid_length(it);
		uint64_t count_temp = count;
		uint8_t *src_ptr = get_iterator_value(it);
		if (use_zoom){
			if (channel_num_ == 4)
				channel_switch_4(src_ptr, count, data_zoom_ptr);
			else
				channel_switch_2(src_ptr, count, data_zoom_ptr);
			src_ptr = data_zoom;
			count = (uint64_t)(count * unit_size_temp);
		}
		count = std::min(count, len_sample);
		// Submit these contiguous samples to downsampling in bulk
		if (unit_size_ == 1)
			downsampleT<uint8_t>(src_ptr, dest_ptr, count);
		else if (unit_size_ == 2)
			downsampleT<uint16_t>(src_ptr, dest_ptr, count);
		else if (unit_size_ == 4)
			downsampleT<uint32_t>(src_ptr, dest_ptr, count);
		else if (unit_size_ == 8)
			downsampleT<uint64_t>(src_ptr, dest_ptr, count);
		else
			downsampleGeneric(src_ptr, dest_ptr, count);
		len_sample -= count;
		// Advance iterator, should move to start of next chunk
		if (channel_num_ < 8)
			count = count_temp;
		continue_sample_iteration(it, count);
		count = 0;
	}
	end_sample_iteration(it);
	// Compute higher level mipmaps
	for (unsigned int level = 1; level < ScaleStepCount; level++) {
		MipMapLevel &m = mip_map_[level];
		const MipMapLevel &ml = mip_map_[level - 1];

		// Expand the data buffer to fit the new samples
		prev_length = m.length;
		m.length = ml.length / MipMapScaleFactor;

		// Break off if there are no more samples to be computed
		if (m.length == prev_length)
			break;

		res = wch_reallocate_mipmap_level(m, level);
		if (res == false) {
			m.length = prev_length;
			return;
		}
		// Subsample the lower level
		const uint8_t* src_ptr = (uint8_t*)ml.data +
			unit_size_ * prev_length * MipMapScaleFactor;
		const uint8_t *const end_dest_ptr =
			(uint8_t*)m.data + unit_size_ * m.length;

		for (dest_ptr = (uint8_t*)m.data +
				unit_size_ * prev_length;
				dest_ptr < end_dest_ptr;
				dest_ptr += unit_size_) {
			accumulator = 0;
			diff_counter = MipMapScaleFactor;
			while (diff_counter-- > 0) {
				accumulator |= unpack_sample(src_ptr);
				src_ptr += unit_size_;
			}
			pack_sample(dest_ptr, accumulator);
		}
	}
}

void LogicSegment::append_payload_to_mipmap_decode()
{
	if (bad_memory_)
		return;

	MipMapLevel &m0 = mip_map_[0];
	uint64_t prev_length;
	uint8_t *dest_ptr;
	SegmentDataIterator* it;
	uint64_t accumulator;
	unsigned int diff_counter;
	bool res;
	// Expand the data buffer to fit the new samples
	prev_length = m0.length;
	m0.length = sample_count_ / MipMapScaleFactor;

	// Break off if there are no new samples to compute
	if (m0.length == prev_length)
		return;

	res = wch_reallocate_mipmap_level(m0, 0);
	if (res == false) {
		m0.length = prev_length;
		// Mip-map is non-critical, skip but continue appending data
		return;
	}

	dest_ptr = (uint8_t*)m0.data + prev_length * unit_size_;

	// Iterate through the samples to populate the first level mipmap
	const uint64_t start_sample = prev_length * MipMapScaleFactor;
	const uint64_t end_sample = m0.length * MipMapScaleFactor;
	uint64_t len_sample = end_sample - start_sample;
	it = begin_sample_iteration(start_sample);
	while (len_sample > 0) {
		// Number of samples available in this chunk
		uint64_t count = get_iterator_valid_length(it);
		// Reduce if less than asked for
		count = std::min(count, len_sample);
		uint8_t *src_ptr = get_iterator_value(it);
		// Submit these contiguous samples to downsampling in bulk
		if (unit_size_ == 1)
			downsampleT<uint8_t>(src_ptr, dest_ptr, count);
		else if (unit_size_ == 2)
			downsampleT<uint16_t>(src_ptr, dest_ptr, count);
		else if (unit_size_ == 4)
			downsampleT<uint32_t>(src_ptr, dest_ptr, count);
		else if (unit_size_ == 8)
			downsampleT<uint64_t>(src_ptr, dest_ptr, count);
		else
			downsampleGeneric(src_ptr, dest_ptr, count);
		len_sample -= count;
		// Advance iterator, should move to start of next chunk
		continue_sample_iteration(it, count);
	}
	end_sample_iteration(it);
	// Compute higher level mipmaps
	for (unsigned int level = 1; level < ScaleStepCount; level++) {
		MipMapLevel &m = mip_map_[level];
		const MipMapLevel &ml = mip_map_[level - 1];

		// Expand the data buffer to fit the new samples
		prev_length = m.length;
		m.length = ml.length / MipMapScaleFactor;

		// Break off if there are no more samples to be computed
		if (m.length == prev_length)
			break;

		res = wch_reallocate_mipmap_level(m, level);
		if (res == false) {
			m.length = prev_length;
			// Mip-map is non-critical, skip but continue appending data
			return;
		}
		// Subsample the lower level
		const uint8_t* src_ptr = (uint8_t*)ml.data +
			unit_size_ * prev_length * MipMapScaleFactor;
		const uint8_t *const end_dest_ptr =
			(uint8_t*)m.data + unit_size_ * m.length;

		for (dest_ptr = (uint8_t*)m.data +
				unit_size_ * prev_length;
				dest_ptr < end_dest_ptr;
				dest_ptr += unit_size_) {
			accumulator = 0;
			diff_counter = MipMapScaleFactor;
			while (diff_counter-- > 0) {
				accumulator |= unpack_sample(src_ptr);
				src_ptr += unit_size_;
			}

			pack_sample(dest_ptr, accumulator);
		}
	}
}

uint64_t LogicSegment::get_unpacked_sample(uint64_t index) const
{
	assert(index < sample_count_);

	// assert(unit_size_ <= 8);  // 8 * 8 = 64 channels
	uint8_t data[8] = {0};

	/*
	 * While a capture is running the last samples of the filter are still
	 * waiting for the data after them; those few read as raw rather than as
	 * the level the previous settled sample had.
	 */
	if (filter_active_ && index < filtered_samples_) {
		uint64_t avail = 0;
		const uint8_t *p = filtered_.run(index, unit_size_, &avail);

		if (p && avail) {
			memcpy(data, p, unit_size_);
			return unpack_sample(data);
		}
	}

	get_raw_samples(index, 1, data);
	return unpack_sample(data);
}

uint64_t LogicSegment::get_subsample(int level, uint64_t offset) const
{
	assert(level >= 0);
	if (!mip_map_[level].data)
		return 0;
	return unpack_sample((uint8_t*)mip_map_[level].data +
		unit_size_ * offset);
}

uint64_t LogicSegment::pow2_ceil(uint64_t x, unsigned int power)
{
	const uint64_t p = UINT64_C(1) << power;
	return (x + p - 1) / p * p;
}

} // namespace data
} // namespace pv