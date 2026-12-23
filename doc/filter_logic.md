# Glitch filter: the software side

[中文](filter_logic.zh_CN.md) · [Back to README](../README.md)

Notes for whoever maintains the code: what "filtering" means here, where it is defined, and which paths it takes through the software. (The user-facing description is the "Channel filter" section of [usage.md](usage.md).)

## 1. One rule, three call sites

| Use | Implemented in | Who reads the result |
| --- | --- | --- |
| Device-side `logic_filter` | driver `devc->filter_width[]` / `devc->filter` | `filter_output=0`: the trigger decision; `filter_output=1`: the output samples |
| Trigger decision | `soft_trigger_logic.filter` (`soft-trigger.c`) | decides the trigger only, never changes the output |
| Display filter | `filter_*` in PulseView's `LogicSegment` | waveform drawing, mipmap, decoders |

All three use the same function `sr_logic_filter_transform()` and the same state machine `struct sr_logic_filter_state`, both defined in `libsigrok/include/libsigrok/logic_filter.h` (header only, `static inline`).

## 2. The rule

Per channel, with width w (in samples; 0 means the channel is not filtered; `SR_LOGIC_FILTER_MAX_WIDTH` = 100):

```
S[t] = AND over k = 1..w of ( x[t] ^ x[t+k] ) == 0
y[t] = S[t] ? x[t] : y[t-1]          (y[-1] = x[0]: a stream starts at its own first level)
```

* Inside a run of the opposite level no wider than w, S is 0 throughout and the output keeps the previous steady level, so **a glitch of at most w samples is flattened**;
* a run wider than w has S = 1 from its (w+1)-th sample on and passes through unchanged after that;
* channels are independent; each channel of a stream can have its own w.

**Lag**: x[t] can only be decided once x[t+w] has arrived, so the output trails the input by `lag = the largest w among the enabled channels` samples. That is what makes `transform()` incremental:

```
written = sr_logic_filter_transform(st, src, dst, samples, unit_size);
```

`samples` samples go in and at most as many are written to `dst`; **the return value is how many really became final in this call** (`samples - lag` on the first call, `samples` on every later one in steady state). The `≤ lag` samples that are not decided yet stay in the state until next time. Callers take the valid length from `written`; the tail is closed out by the `finalize` rule (§6).

State (16-bit bitmaps, one bit per channel):

* `need[k]`: bitmap of the channels with width ≥ k (only those care about x[t+k]);
* `hist[]` / `hist_n`: the last ≤ lag raw samples not yet decided, oldest first;
* `last_y`: the previous output (the carry along the chain); `pos`: how many raw samples have been fed.

The code is in `sr_filter_chain_u16` / `sr_filter_chain_u8` in `logic_filter.h`, three paths picked by CPU; samples left at the tail that do not fill a vector block go scalar:

* **x86-64 AVX2** (probed at run time with `__builtin_cpu_supports("avx2")`; the function is compiled separately with `__attribute__((target("avx2")))`, GCC/Clang): the mask is computed in 256 bits, 32 samples at a time for u16 and 64 for u8 (two `__m256i`), then the four 128-bit quarter blocks are prefix scanned side by side (see below) and the block carry is chained by broadcasting the block's last output.
* **x86-64 SSE2** (the x86-64 baseline, the fallback when AVX2 is missing): 8 u16 or 16 u8 samples per group for the `S` mask, the same per-bit prefix scan (plain SSE2 bit operations, no blend instruction needed), carry passed by broadcasting the tail lane.
* **AArch64 NEON** (always present on AArch64, available at compile time, no probe): 32 u16 or 64 u8 samples at a time (four vectors side by side), mask plus prefix scan again.
* Any other `unit_size` goes through `sr_filter_chain_generic()`, one sample at a time.

**Large lag (`lag ≥ 16`) with all enabled channels at the same width** (which is what the GUI produces when every channel is given one width) no longer runs `lag` passes of the pair loop for the mask but a sliding-window OR over the edges:

```
e[i] = x[i+1] ^ x[i]                    (x[t] differs from x[t+k] ⇔ at least one of e[t+1..t+k] is 1)
bad[t] = (e[t] | e[t+1] | ... | e[t+lag-1]) & mask
```

worked out on **16 Ki-sample tiles** with a doubling table (`E_j[i] = E_{j-1}[i] | E_{j-1}[i+2^{j-1}]`, the window is the OR of two top-level entries). The working set is a few tens of KB and stays in L2; doing it over the whole range would walk memory once per level and be bandwidth bound. O(log lag) passes instead of O(lag): at w=100 it drops from 1.4–2.3 ns/sample to 0.28–0.5 ns/sample, the same as w=10. Mixed widths fall back to the pair loop. The threshold is `SR_FILTER_SLIDING_MIN`, the tile `SR_FILTER_SLIDING_TILE`; the scratch space is a per-thread buffer (`SR_FILTER_TLS`) that only ever grows (each caller holds the lock of its own segment or device, and several captures can run in parallel). x86 AVX2 does the doubling and the lookups with explicit 256-bit intrinsics; SSE2 and aarch64 use plain loops, which the compiler vectorises.

**Vectorising the chain (AVX2 / NEON / SSE2 fallback) is a per-bit prefix scan.** `S` is a mask over channels, not an all-or-nothing mask over samples: in one beat some of the 16 channels take `x` while others keep the previous beat. For each channel bit, the output at lane j is the raw bit of the nearest lane at or before j whose `S` bit is 1; if the block has none, it is the carry `y` from before the block. So `val = x & S`, `has = S`, and then log₂(block length) rounds, bit by bit:

```
val = has ? val : shift(val, 2^r)        /* shift moves lanes up by 2^r beats and fills the vacated lanes with 0 */
has |= shift(has, 2^r)
```

At the end the bits whose `has` is still 0 fold in the carry: `val = (val & has) | (carry & ~has)`. The scan itself has no carry dependency, so the four quarter blocks of one iteration run side by side (that is where the ILP comes from); only the carry fold and the broadcast of the block's last lane to the next block are serial.

## 3. Trigger decision (libsigrok/src/soft-trigger.c)

Each call of `soft_trigger_logic_check()` hands `soft_trigger_logic` one whole block of new samples:

1. If `filter_on`, the block first goes through one `sr_logic_filter_transform(&stl->filter, buf → out, nsamp)`; matching then runs on `out` (the filtered domain): `samples = out`, `nsamp = written`.
2. `shift = (nsamp original − written) − filter_lag` maps an index of the filtered domain back to an input sample position: a hit lands at `sample_pos = k + shift`, so the trigger marker sits on the edge the user sees rather than `lag` behind it.
3. The pre-trigger window (`pre_trigger_append`) still stores raw bytes and its size counts raw samples.

`filter_on` is set by the driver, which calls `soft_trigger_logic_set_filter(stl, widths, channels)` after `soft_trigger_logic_new()`:

* wch driver: `if (devc->filter_active && !devc->filter_output) soft_trigger_logic_set_filter(...)`;
* with a **multi-stage trigger** (`trigger->stages` has more than one stage) trigger filtering is **not enabled**: re-scanning on a rewind and the state of a streaming filter do not go together (see the usage doc).

With `filter_output=1` the trigger is decided on the stream the driver has already filtered (§5), and stl gets no filter.

## 4. Device-side `logic_filter`

* Settings: `logic_filter` (array of `uint64`, one width per channel, 0–100) and `filter_output` (bool); each of the two `wch-ch32h417` back ends (ch375 / libusb) keeps its own `devc->filter_width[] / filter_active / filter_output / devc->filter`.
* Where they come from: the "filter N samples" field in the GUI channel dialog, or `-c logic_filter=0,10,…` on the command line; `filter_output` can only be given on the command line or in a config.
* While `filter_active` is set, the driver runs `sr_logic_filter_transform(&devc->filter, …)` on every newly read block first.

## 5. `filter_output`: the filtered samples are the output

With `devc->filter_active && devc->filter_output && MODE_LOGIC_ANALYZER`, the read thread does for every block:

```
written = sr_logic_filter_transform(&devc->filter, buffer → filter_buf, cur_sample_count);
work = filter_buf;  cur_sample_count = written;  length = written * unitsize;
```

From there on the trigger decision and `send_data_proc` both work on `work` (the filtered stream). The whole stream, pre-trigger window and samples after the trigger included, is in the filtered domain, so no position has to be translated, but **both ends are `lag` samples short** (the front has to wait for x[t+w], the tail cannot fill the window). The comment in `protocol.c` puts it as "The filter hands out a sample only once the width after it has arrived…".

On a trigger, `drain_device_into_queue()` (the queue that drains the device while the pre-trigger window is fed in slices) has to run the same transform. Otherwise the blocks that end up deferred are raw, unfiltered samples and the state of `devc->filter` goes out of step.

On the PulseView side: `GlobalSettings::Key_General_KeepFilteredOnly` ("keep filtered samples only") → `Session::capture_filtered_` → `LogicSegment::set_input_filtered(true)`, which sets `filter_active_ = 0` in the segment so the display side does not filter a second time.

## 6. Display filter (PulseView: LogicSegment)

Fields (`pulseview/pv/data/logicsegment.hpp`): `filter_width_[16]`, `filter_active_` (bitmap), `filter_state_`, `filtered_` (`FilteredBuffer`, a copy that allocates chunks on demand), `filtered_samples_` (how many are final), `input_filtered_`.

* **In**: in `append_payload()`, `if (filter_active_) advance_filter_locked();` calls `sr_logic_filter_transform` once per `1<<20` samples (`filter_state_` carries state across slices), writes the result straight into the filtered store through `filtered_.reserve()` / `filtered_.commit()` (no scratch copy) and does `filtered_samples_ += written`.
* **Out**: `get_samples_filtered()` (decoders and internal users) takes the part below `filtered_samples_` from `filtered_` and falls back to the raw samples above it (the last `lag` samples have only just arrived and are not decided yet, so they come back as they are); `get_samples()` gives raw samples. Drawing goes through the mipmap, and with `filter_active_` the mipmap is built from `filtered_` (next bullet).
* **Closing the tail**: `set_complete()` → `finalize_filter_locked()`: the last `≤ lag` samples are settled channel by channel. A channel that still sees a change inside its window (only the tail of the window is left) keeps its last steady level; one that sees none keeps the raw value. Then `filtered_samples_ = sample_count_` and `advance_mipmap_from_filtered_locked()`.
* **mipmap**: with `filter_active_` it is always built from `filtered_` (`rebuild_mipmap_from_filtered_locked` / `advance_mipmap_from_filtered_locked`), never from the raw data.
* **Width changes**: when `set_filter_widths()` sees `changed` it calls `rebuild_filter_locked()` (`filtered_` is cleared and redone: `advance` + `finalize` + mipmap rebuild). `Session::apply_channel_filters()` calls it for every segment and reports progress per slice; the GUI's `filter_rebuild_started/progress/finished` signals go to `MainBar::set_filter_rebuild()`, which puts up the overlay "applying filter x%" (on `page_widget_`, because the views are `setUpdatesEnabled(false)` while the rebuild runs). During the rebuild `Session::refilter()` turns refreshing off for all views and repaints when it is done.
* **With a capture running**: if `Session::on_refilter_timeout()` finds a capture still going, it postpones the rebuild. A rebuild takes the segment lock, that blocks the read thread, and at 200 MB/s samples would be dropped. For the same reason the pre-trigger window on a trigger has to be fed in slices inside the device's 16-block buffer (≈1.3 ms at 200 MB/s); with the display filter on, the old measurement of the feed cost was about 1.3–1.7 ms per MB (the `filter` field of the `Stream:` line, now decimal per MB). See the trigger flush in `protocol.c`.

## 7. Performance (4 Mi-sample bench built like `libsigrok/tests/logic_filter_bench.c`, best run)

**Rates are decimal MB throughout (1 MB = 10^6 bytes)**: the MB/s on the driver's `Stream:` line, the per-stage `per MB` times and the `ms/MB` in the GUI's memory warning all use that definition. 16 channels at 200 MHz = 200e6 samples/s × 2 bytes = **400 MB/s**, which is exactly the `need 400.0 MB/s` on that line. Only capacity figures (buffer sizes and the like) keep the binary KiB/MiB convention. Since the host feed profile was added (`libsigrok/include/libsigrok/host_feed_profile.h`), the `feed` figure on the `Stream:` line is followed by what the host itself spent, phase by phase: copy, filter (the display-side glitch filter), mipmap, notify, recv, other. The feed rows further down are still the older whole-feed measurements.

The filter itself (ns per sample; u16 = 16 channels at 2 bytes per sample, u8 = 8 channels at 1 byte per sample):

| Platform / path | w=1 | w=10 | w=100 |
| --- | --- | --- | --- |
| x86-64 Ryzen 7900X, SSE2 (u16) | 0.28 | 0.78 | 0.50 |
| x86-64 Ryzen 7900X, AVX2 (u16) | 0.20 | 0.30 | 0.48 |
| x86-64 Ryzen 7900X, SSE2 (u8) | 0.18 | 0.49 | 0.26 |
| x86-64 Ryzen 7900X, AVX2 (u8) | 0.12 | 0.17 | 0.21 |
| Apple M6, NEON (u16) | 0.12 | 0.32 | 0.28 |
| Apple M6, NEON (u8) | 0.08 | 0.18 | 0.16 |

(w ≥ 16 with all enabled channels at the same width takes the **sliding-window mask** (§2, end), which is why w=100 costs about the same as w=10, sometimes less; w < 16 or mixed widths still use the pair loop. The table is a single call over 4 Mi samples from `logic_filter_bench.c`.)

Conversion: ms/MB = ns/sample × 0.5 (u16, 500 000 samples per MB) or × 1 (u8, 1 000 000 samples per MB). On the 7900X with AVX2 u16 is 0.10 / 0.15 / 0.24 ms/MB (w=1/10/100) and u8 is 0.12 / 0.17 / 0.21; on the M6 with NEON u16 is 0.06 / 0.16 / 0.14 and u8 is 0.08 / 0.18 / 0.16; on the 7900X with SSE2 u16 is 0.14 / 0.39 / 0.25. Against 400 MB/s that makes the single-thread share: AVX2 u16 at w=10 is 0.15 × 400 = 60 ms/s, about 6% of one core; at w=100 about 0.20 × 400 = 80 ms/s, about 8%. The synthetic `stress_bench.c`, called in the GUI's 1 Mi-sample slices, lands in the same range (u16, w=10 / w=100, ms/MB): 7900X 0.079 / 0.105, 4600U 0.12 / 0.24, M6 0.084 / 0.075.

| Path | Cost |
| --- | --- |
| feed with no filter (copy + mipmap) | to be measured again (the old figure, 0.1–0.5 ms/MiB, is of the order of 0.1–0.5 ms/MB) |
| display filter on: feed | to be measured again (old SSE2 figure ~1.5–2.1 ms/MiB ≈ 1.6–2.2 ms/MB) |

## 8. Tests

* `filter_cmp`: old against new implementation over 50 000 random inputs (mixed widths, `unit_size` 1/2, arbitrary slice sizes, restart, `dst == NULL`, single and multi channel), compared sample by sample and by output length.
* `filt8`: speed bench of the 8-bit / 16-bit paths.
* `trigger_equiv_test`: the SIMD trigger scan against the scalar scan.
* `libsigrok/tests/logic_filter_test.c` (in the repository, 2303 checks): against the definition, independence of slicing, per-channel widths, `dst == NULL`, and state equivalence with and without output; all pass on x86-64 (AVX2, SSE2 and with `U3_DISABLE_AVX2` set). `soft_trigger_test.c` covers `soft_trigger_logic_check()` and the pre-trigger hand-over (52 checks). `logic_filter_bench.c` is the speed bench for the same header.
* (These were scratch tools kept in `I:\la_cache` and were removed with the cleanup; when the algorithm changes, rebuild the comparison the way described above.)

## 9. Known limits

* The filter's SIMD is x86-64 AVX2 (probed at run time) with an SSE2 fallback, and AArch64 NEON; there is no AVX-512 and no SVE.
* For large `w` (100, say) the k loop of the mask is O(lag): the scan is already flat under SIMD, so the cost sits in the mask, and NEON and AVX2 both beat scalar there without being the O(log w) sliding-window OR yet.
* `SR_LOGIC_FILTER_MAX_CHANNELS` = 16, so one pass covers 16 channels (`u16` / `u8`, the two sample widths).
* Width is capped at 100 samples (`SR_LOGIC_FILTER_MAX_WIDTH`); `lag` is the largest width.
* A multi-stage trigger gets no trigger filtering (§3).
* With `capture_filtered_` (keep filtered samples only) the width cannot be changed afterwards: `Session::refilter()` returns straight away.
* When the trigger is judged on the filtered stream (`filter_output=1`) the output stream is short by `lag` samples at both ends: that is the filter's own delay, not lost packets.