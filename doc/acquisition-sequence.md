# U3LogicAnalyzer acquisition sequence (detailed)

[中文](acquisition-sequence.zh_CN.md) · [Back to README](../README.md)

This document walks through **one logic capture of U3LogicAnalyzer (PulseView + libsigrok) from the click on Start to `SR_DF_END`** with UML-style sequence diagrams: which threads are involved, every USB command and response, how the data moves through the buffers at each stage, how the software trigger and the pre-trigger work, and the four ways a capture ends.

- Full version with a table of contents, scrolls sideways: [diagrams/en/acquisition-sequence.html](diagrams/en/acquisition-sequence.html) (open it in a browser)
- Sources: `doc/diagrams/{seq.mjs,specs.en.mjs,text.en.mjs,build.mjs}`; `node doc/diagrams/build.mjs` regenerates SVG and HTML, `node doc/diagrams/png.mjs` the PNGs (needs Edge or Chrome)
- Based on: the workspace sources (`libsigrok/src/hardware/wch-ch32h417-libusb/*`, `libsigrok/src/soft-trigger.c`, `libsigrok/src/session.c`, `pulseview/pv/{session.cpp,toolbars/mainbar.cpp,devices/device.cpp}`) and [protocol.md](protocol.md). Firmware protocol version v2.

> Conventions: the lifelines run left to right as `Qt GUI main thread → PulseView sampling thread → driver control flow → driver read thread ch32h417-read → USB transport → CH32H417 firmware → session/PulseView`. Solid arrows are calls, commands and data sent; dashed arrows are returns, responses and data coming up from the firmware; a self loop is work inside one thread. The numbers in a diagram start again at 1.

## 0. Overview (short, Mermaid)

```mermaid
sequenceDiagram
    autonumber
    participant GUI as Qt GUI main thread
    participant SAMP as sampling thread sample_thread_proc
    participant DRV as driver acquisition_start/finish
    participant RD as read thread ch32h417-read
    participant USB as USB transport (libusb ring / CH375)
    participant DEV as CH32H417 firmware
    participant PV as session -> PulseView
    GUI->>SAMP: click Start → Session::start_capture() → std::thread(sample_thread_proc)
    SAMP->>DRV: sr_session_start() → sr_config_commit() → dev_acquisition_start()
    DRV->>USB: drain leftover responses on EP 0x81 (10 × 1 ms short timeout); drop the old upload ring
    DRV->>DEV: 0xA3 STOP_LOGIC (pre-stop, 64 B, no response)
    DRV->>DEV: 0xA0 [sample width, divider index, key stop] → 0xB0 response
    DRV->>USB: set_buf_upload_ex(1, pipe 2): upload ring up (32×256 KiB = 8 MiB in flight)
    DRV->>DEV: 0xA2 START_LOGIC (no response)
    DEV-->>USB: EP 0x82 continuous bulk IN: raw sample stream (no header, no length)
    DRV->>RD: g_thread_new("ch32h417-read", data_read_thread)
    DRV->>PV: std_session_send_df_header() → SR_DF_HEADER
    DRV->>SAMP: returns SR_OK; 5 ms timer acquisition_check_cb added
    SAMP->>SAMP: set_capture_state(Running|AwaitingTrigger); sr_session_run() blocks
    loop while (!acq_aborted): about one turn per ms, g_usleep(1000) when idle
        RD->>USB: query_buf_upload_ex(pipe 2) → (transfer_count, total_len)
        alt no data / query failed / read failed, ≥ 500 ms in total
            RD->>RD: link_dead = TRUE → end path C
        end
        RD->>USB: read_endpoint(pipe 2, 1 MiB) → length
        RD->>RD: align to whole unitsize; optional filter_output transform
        alt trigger not hit yet
            RD->>RD: soft_trigger_logic_check() → offset ≥ 0: 8 MiB slice flush → SR_DF_TRIGGER → FRAME_BEGIN → data
        else no trigger condition / trigger already hit
            RD->>PV: SR_DF_LOGIC → Session::data_feed_in() → LogicSegment::append_payload()
        end
        opt limit_samples / limit_frames reached
            RD->>DEV: 0xA3 (send_stop_command_once) → acq_aborted = TRUE → thread exits
        end
    end
    SAMP->>DRV: 5 ms timer: acq_aborted → sr_dev_acquisition_stop() → finish_acquisition()
    DRV->>RD: g_thread_join(read_thread)
    DRV->>PV: std_session_send_df_end() → SR_DF_END
    DRV->>USB: stop_upload_ring() tears the upload ring down
    PV-->>SAMP: session over → g_main_loop_quit() → set_capture_state(Stopped)
```

---

## Diagram 0 · Before the capture: enumeration → opening the device → when a setting really goes out

![Diagram 0 Open and configure](diagrams/en/00-open-config.png)

**Stage A "Scan and open"**

| Step | Host action | Device/USB | Notes |
|---|---|---|---|
| 1 | `scan()`: libusb enumerates VID `0x1A86` / PID `0x5537`, the model comes from the serial prefix (`b5` = WeAct Studio Logic Analyzer V2) | — | builds `sdi`, logic mode by default |
| 2 | `sr_dev_open()` → `dev_open()` → `open_device(index)`; `init_comm_params()` flushes the command endpoint first and sets all four timeouts to 500 ms | — | `USB_TIMEOUT` |
| 3 | `g_usleep(50 ms)` → reads the 18-byte device descriptor → `bcdUSB = descr[2] \| descr[3]<<8` | GET_DESCRIPTOR | `bcdUSB ≥ 0x0300` → SuperSpeed; `0x0200` → high speed |
| 4 | picks the rate table from the link and the channel count: USB3 25 rates (`0x00`=200 MHz … `0x18`=4 MHz); USB2 8ch 8 rates (40→4 MHz) / 16ch 6 rates (20→4 MHz) | — | USB2 firmware adds the offset `0x11` / `0x13` before the table lookup |
| 5 | `0xA4 GET_LOGIC_PARAMS` → response `0xB4 [width, divider, key count]` | with response | firmware v1 returns 2 bytes only → `key_available = FALSE`; the count read back is stored as `key_seq = last_key_seq`, the key baseline |

**Stage B "Settings, config_set"**

| Setting | When it really reaches the device | Packet |
|---|---|---|
| samplerate, channel count → `sample_width` (≤8ch: `0x08`, >8ch: `0x10`), trigger, capture_ratio, filter widths, filter_output, key_stop_enabled | **written to devc memory only**, sent with `0xA0` in `acquisition_start()` | — |
| `voltage_threshold` / `buffer_threshold` (one or the other) | at once | `0xA1` len=2, big-endian 16-bit DAC code → `0xB1`; read back with `0xA5` → `0xB5` |
| indicator brightness | at once (firmware ≥ v2) | `0xAF` len=1, percent 0–100 → `0xBF` |
| version | on demand (the first time a capability matters) | `0xAC` → `0xBC [software version, bootloader version]`; ≥2 is needed for key and brightness |
| start on key press (UI option) | only while idle in `Stopped`: QTimer 150 ms → `config_get(KEY_PRESSED)` → `0xA4` (timeout 20 ms for this call) | count ≠ `last_key_seq` → `Session::start_capture()`; stops polling after 3 failures in a row |

Threshold encoding: `0x8000 | (V×10)` is direct mode (buffer board input 1.0–3.3 V, DAC code = `4095 − value×4095÷33`); top bit 0 is divider mode, a table parameter 0–1024 (pin level 0.8–2.3 V, clamped at the ends). Both write the same DAC; one configuration can only use one of them. `0xA5` returns the last 16-bit value written as it is (undecoded, big-endian); after power-up the setting is divider 2.3 V but it reads back 0.

---

## Diagram 1 · Starting a capture: from the click on Start to a ready read thread

![Diagram 1 Starting a capture](diagrams/en/01-startup.png)

Only three commands really go out to the device for a logic capture: **`0xA3` pre-stop (no response) → `0xA0` settings (waits for the `0xB0` response) → `0xA2` start (no response)**. Everything else is preparation and arming on the host side.

| # | Stage | Action / packet | Key detail |
|---|---|---|---|
| 1–2 | stage 0, click Start | `Session::start_capture()`: `stop_capture()` → checks that ≥1 channel is enabled → clears the old segments and trigger flags → `apply_channel_filters()` | starts the new sampling thread `std::thread(&Session::sample_thread_proc)` |
| 3–4 | | `sample_thread_proc`: `read_config(SAMPLERATE)` → `device_->start()` | `sigrok::Session::start()` → `sr_session_start()` |
| 5 | | `sr_config_commit()` → `sr_dev_acquisition_start()` → `ch32h417_libusb_acquisition_start()` | resets `sent_samples / num_frames / frame_open / acq_started / link_stop_reason` |
| 6–9 | stage 1, clear the way | `flush_cmd_endpoint()`: timeout 1 ms → `g_usleep(1 ms)` → up to 10 reads of EP 0x81 (1 ms apart) → 500 ms restored → `g_usleep(1 ms)` | drains the responses the previous session left behind, so later commands do not shift |
| 10–11 | | `set_buf_upload_ex(0, pipe 2)` · `(0, pipe 3)` drops the old upload ring | libusb: `stream_stop()` cancels the URBs in flight; CH375: closes the kernel buffered upload |
| 12–14 | | `0xA3 STOP_LOGIC` len=0, 64 B: `[A3 00 … 00]` | no response; a failure is only a warning and the sequence goes on |
| 15–18 | stage 2, settings | `0xA0` len=3: `[A0 03 W DIV KEY 00 …]` → response `0xB0 01 00 …` (32 B, status `0x00` = success) | table below |
| 19 | stage 3, raise the ring | `set_buf_upload_ex(1, PIPE_LOGIC_DATA=2, 1 MiB)` | libusb: 32 asynchronous bulk INs × 256 KiB = 8 MiB in flight; CH375: kernel buffered upload |
| 20–22 | | `0xA2 START_LOGIC` len=0, 64 B → the device starts streaming raw samples on EP 0x82 | no response; **ring before start**, so the ring catches the data before the read thread is running (8 MiB ≈ 20 ms @ 400 MB/s) |
| 23–25 | stage 4, arm | optional `sr_logic_filter_reset()`; `soft_trigger_logic_new(pre = capture_ratio% × limit_samples)` + `set_deferred_send(TRUE)`; optional `set_filter(stl)`; `send_data_proc = la_send_data_proc`; `stop_sent = FALSE`; `clear_buf_upload(pipe 2)`; `acq_aborted = FALSE` | with no trigger condition `trigger_fired = TRUE` (data goes straight out) |
| 26–27 | | `g_thread_new("ch32h417-read", data_read_thread)`; the read thread allocates its 1 MiB buffer and calls `read_thread_timer_begin()` | Windows: `timeBeginPeriod(1 ms)`, so that `g_usleep(1000)` really is 1 ms |
| 28–31 | | `std_session_send_df_header()` → `SR_DF_HEADER`; `acq_started = TRUE`; `sr_session_source_add(fd=-1, 5 ms, acquisition_check_cb)`; returns `SR_OK` | the sampling thread then does `set_capture_state(Running \| AwaitingTrigger)`, `device_->run()` → `sr_session_run()` blocks in the GLib main loop; the watchdog runs on the sampling thread every 5 ms |

**The three parameter bytes of `0xA0`**

| Byte | Name | Values |
|---|---|---|
| 0 | sample width W | `0x08` = 8 channels, 1 B per sample (bit0–7 → CH0–CH7); `0x10` = 16 channels, 2 B little-endian per sample (low byte CH0–7, high byte CH8–15) |
| 1 | divider index DIV | index into the rate table for the current link and channel count: USB3 25 rates (`0x00`=200 MHz, 0x01=187.5, 0x02=175, 0x03=162.5, 0x04=156.25, 0x05=150, 0x06=137.5, 0x07=125, 0x08=112.5, 0x09=100, 0x0A=93.75, 0x0B=87.5, 0x0C=81.25, 0x0D=78.125, 0x0E=75, 0x0F=68.75, 0x10=50, 0x11=40, 0x12=30, 0x13=20, 0x14=16, 0x15=12, 0x16=8, 0x17=6, 0x18=4); USB2 8ch 8 rates / 16ch 6 rates; **an index out of range drops silently to 4 MHz without an error**, so the host has to check the table itself before sending |
| 2 | KEY | `1` = a press of the board key during the capture stops sampling on the device side; `0` = ignored; firmware v1 does not read this byte |

**Command / response packet format**: a command is a fixed 64 B `[cmd][len][data ≤62][zero padded]`; a response is a fixed 32 B `[cmd|0x10][len=1+payload][status][payload]`, `status 0x00` is success. Commands without a response: `0xA2 / 0xA3 / 0xA8 / 0xA9 / 0xAE`. ADC mode swaps `0xA3/0xA0/0xA2` for `0xA9/0xA6+0xA7/0xA8` and the data goes on EP 0x83.

---

## Diagram 2 · Read thread main loop: one polling cycle of `data_read_thread()`

![Diagram 2 Read thread main loop](diagrams/en/02-read-loop.png)

1. **Statistics window**: ≥ 1 s since the last one → `log_stream_stats()`: delivery rate, time per stage query/read/trigger/feed (per MB, decimal), the longest gap between two reads. The `feed` figure is split further by the host into copy / filter / mipmap / notify / recv / other (`libsigrok/include/libsigrok/host_feed_profile.h`). The result also goes into `SR_CONF_LINK_STATS`.
2. **query**: `query_buf_upload_ex(pipe 2)` → `(transfer_count, total_len)`. libusb only reads the ring's `pending_buffers / pending_bytes` (the completion callback has already staged the data on the libusb event thread); CH375 asks the kernel.
   - `alt [query failed]` / `[transfer_count == 0]`: ≥ **500 ms** since `last_query_time` → `link_dead = TRUE` and leave the loop; otherwise `g_usleep(1000)` → `continue`.
3. With data: `last_query_time = now` → `read_endpoint(pipe 2, buffer, 1 MiB)` → the actual `length` (libusb returns one completed ring buffer of ≤ 256 KiB per call; CH375 ≤ 1 MiB).
   - `alt [read failed]`: ≥ 500 ms since `last_read_time` → `link_dead`; otherwise sleep 1 ms and retry. `[length == 0]` → sleep 1 ms and retry.
4. `last_read_time = now`; a `length` beyond `buffer_size` is clamped; `length −= length % unitsize`; `cur_sample_count = length / unitsize` (bytes at the tail that do not make a whole sample are dropped, so nothing after them is shifted).
5. `opt [filter_active && filter_output]`: `sr_logic_filter_transform(buffer → filter_buf)`. The whole capture enters the "filtered domain": trigger, pre-trigger and output are in the same domain; the filter output trails the input by `lag` (the widest filter width) samples, so the stream is short by lag at the front and at the end.
6. **Lock** `devc->mutex` → `check_trigger:`
   - `alt [trigger_fired == TRUE]` (no trigger condition, or already hit): `opt [!frame_open]` → `SR_DF_FRAME_BEGIN`; `la_send_data_proc()` → `sr_session_send(SR_DF_LOGIC, n × unitsize)` (n clamped to `limit_samples`); downstream `Session::data_feed_in() → feed_in_logic() → LogicSegment::append_payload()` runs synchronously in the read thread; `sent_samples += n; processed_samples += n`.
   - `[trigger not hit yet]`: `soft_trigger_logic_check(stl, …)` → `offset` (diagram 3).
7. **Unlock**; `frame_ended = limit_samples && sent_samples ≥ limit_samples`; `final_frame = limit_frames && num_frames ≥ limit_frames − 1`.
   - `opt [frame_ended]`: `num_frames++`; `sent_samples = 0`; `trigger_fired = FALSE`; `SR_DF_FRAME_END`; `frame_open = FALSE`;
     - `opt [!final_frame and samples left in this block]`: `soft_trigger_logic_reset(stl)` → `goto check_trigger` (cut the next frame out of the same buffer);
     - `opt [final_frame]`: `send_stop_command_once() → 0xA3`; `acq_aborted = TRUE`; frees the buffer; the thread returns (diagram 4, path A).
8. Back to the top of `while (!acq_aborted)`.

> PulseView side: every `MemoryCheckInterval` logic packets, `feed_in_logic()` checks the free memory; below the threshold → `out_of_memory_ = TRUE` → `memory_exhausted` → the UI stops the capture (path D→B). Decoders and the waveform view hang off the same data callback and run in the read thread too, so how fast the client processes the data counts directly in the "worst read gap" the driver measures.

---

## Diagram 3 · Software trigger hit and the sliced flush of the pre-trigger window

![Diagram 3 Software trigger and pre-trigger](diagrams/en/03-trigger.png)

The firmware has no hardware trigger: after `0xA2` the device only samples and uploads; the trigger comparison, the pre-trigger window and the frame cuts are all on the host.

1. `soft_trigger_logic_check(stl, work + processed, len, &pre_trigger_samples)`.
2. While `samples_until_armed > 0`, only the empty pre-trigger ring is filled (`pre_trigger_append`), and the edge reference `prev_sample` is updated with the last sample taken in. `arm_when_full = FALSE` at construction → matching is allowed from the first sample on; a hit before the pre-trigger window is full is accepted as well, and the window counts the data actually there.
3. Match scan: AVX2 → SSE2 → scalar (dispatched at run time), a few bitmask tests per sample (equal / edge / rising / falling) plus the multi-stage trigger state machine → the index of the first hit, `offset`.
   - Glitch filter (when not in `filter_output` mode): the buffer first goes through `sr_logic_filter_transform`, matching runs on the filtered samples, and the output index is shifted back by `lag` into the raw position; a multi-stage trigger cannot rewind the filter state → the trigger falls back to judging the raw signal (one warning in the log), while the session data is still filtered as configured.
4. `alt [offset == −1]`: returns −1 → this block is not sent to the session; the pre-trigger window has been updated → unlock → check the sample limit → read the next block.
5. `alt [offset ≥ 0]` hit:
   - returns `offset` and `pre_trigger_fill`;
   - `loop [pre_trigger_fill > 0]`: `soft_trigger_logic_send_pre_trigger(stl, 8 MiB)` → `SR_DF_LOGIC` slices; `drain_device_into_queue()`: whenever query shows data, `read_endpoint` → (optional filter) → push into the `deferred` queue (not sent to the session).
     - **Why slices**: handing the whole window to the session in one go stops the read thread from reading while the host stores or filter-displays it (0.7 s and more measured); the device buffer is 16 blocks of 16 KiB = **256 KiB** (full in about 1.3 ms at 200 MB/s, 0.66 ms at 400 MB/s); once full, the firmware stops sampling without a word and resets its pointers, and the second half of the data is gone for good. The 8 MiB libusb ring on the host side (about 20 ms @400 MB/s) only covers about another 20 ms. Slices plus a drain between them keep someone pulling on the device buffer.
   - `SR_DF_TRIGGER`; `last_query_time = last_read_time = now`; `SR_DF_FRAME_BEGIN`; `sent_samples += pre_trigger_samples`;
   - the samples of this block from `trigger_offset` on → `SR_DF_LOGIC` (clamped to `limit_samples`); `sent_samples += n; processed_samples += offset + n`;
   - `loop [deferred not empty]`: pop → `SR_DF_LOGIC` (clamped to `limit_samples`); after every ≥ 8 MiB sent, `drain_device_into_queue()` refills;
   - `trigger_fired = TRUE` → later blocks take the "already hit" branch and send directly.
6. The order sent is strictly: pre-trigger window (≤ pre-trigger depth) → `SR_DF_TRIGGER` → data after the trigger point; there is complete data to the right of the trigger point as well. `pre_trigger_samples = capture_ratio% × limit_samples`.

---

## Diagram 4 · The four ways a capture ends

![Diagram 4 End paths](diagrams/en/04-stop-paths.png)

**Path A "Full" — `limit_samples` / `limit_frames` reached (automatic end)**

1. Read thread `send_stop_command_once() → 0xA3` (the only one of this session) → the device stops the EP 0x82 stream and empties the parallel interface buffer (no response); `clear_buf_upload(pipe 2)` drops what was buffered.
2. Read thread: `acq_aborted = TRUE`, frees buffer / filter_buf, `read_thread_timer_end()`, the thread returns.
3. Sampling thread, 5 ms timer `acquisition_check_cb()` sees `acq_aborted` → `sr_dev_acquisition_stop(sdi)` → `ch32h417_libusb_acquisition_stop()` → `finish_acquisition()`:
   - `send_stop_command_once()`: `stop_sent` is already TRUE → **0xA3 is not sent again** (the protocol wants one stop per session);
   - `sr_session_source_remove(timer)` → `g_thread_join(read_thread)`;
   - `std_session_send_df_end()` → `SR_DF_END` (through the data callback into the session: `running = FALSE` → `g_main_loop_quit()`);
   - `stop_upload_ring()`: `set_buf_upload_ex(0, pipe 2)` tears the upload ring down; `soft_trigger_logic_free(stl)`.
4. Sampling thread: `device_->run()` returns → `set_capture_state(Stopped)` → `data_held_ = TRUE, data_saved_ = FALSE` → `free_unused_memory()`; if "repeat capture" is ticked and the capture did not end because the link stopped → `on_notify_acq_done()` → `start_capture()` for another round.

**Path B "The user clicks Stop" — started by the GUI thread, finished in the GLib main loop of the sampling thread**

1. GUI: `Session::stop_capture()` → `device_->stop()` → `sr_session_stop()` → `g_main_context_invoke(session_stop_sync)`.
2. Sampling thread (GLib main loop): `session_stop_sync()` → `sr_dev_acquisition_stop()` → `finish_acquisition()`; if the read thread has not sent 0xA3 yet, it goes out now; then as in path A: remove the timer → join the read thread → `SR_DF_END` → tear down the upload ring → free the trigger logic.
3. GUI: `sampling_thread_.join()` returns once the sampling thread has left the main loop → the button goes back to Start.

**Path C "No data for 500 ms" — board key stop / sample rate beyond what the link carries / board unplugged**

1. Read thread: query fails, `transfer_count == 0` or read fails for ≥ 500 ms → `link_dead = TRUE`, leaves the loop.
2. `key_seq_changed()`: timeout temporarily 20 ms → `0xA4 GET_LOGIC_PARAMS` → `0xB4` reads the key count → 500 ms restored.
   - count ≠ `last_key_seq` → `link_stop_reason = LINK_STOP_NONE` (taken as a key stop, no link problem reported);
   - count unchanged / firmware without a key count → `link_stop_reason = LINK_STOP_NO_DATA`.
3. `send_stop_command_once() → 0xA3`; `clear_buf_upload(pipe 2)`; records `link_rate = bytes received / elapsed`, `stat_rate`, `stat_need = samplerate × unitsize`; `acq_aborted = TRUE`, the thread returns.
4. 5 ms timer → `finish_acquisition()` (same ending as path A) → GUI `report_link_stop_reason()` says why and clears the "repeat capture" flag.
5. If byte 3 of `0xA0` has `KEY = 1`: a press of the board key during the capture stops sampling on the device side and the host only sees the data stop (no notification) → this path, and the key count from `0xA4` tells the causes apart.

**Path D "Out of memory" — PulseView stops the capture itself**

`feed_in_logic()` (in the read thread) checks the free memory every `MemoryCheckInterval` logic packets; below `MemoryStopThreshold` → `out_of_memory_ = TRUE` → `memory_exhausted` signal → the UI stops through path B.

---

## Time constants and buffers

| Item | Value | Notes / source |
|---|---|---|
| Command timeout `USB_TIMEOUT` | 500 ms (all four timeouts) | `protocol.h`; temporarily 1 ms while the command endpoint is drained, 20 ms during the key poll |
| Command / response packet | OUT 64 B fixed · IN 32 B fixed | `doc/protocol.md §2`; the command packet must be filled to 64 B and the response read whole |
| Commands without a response | 0xA2 · 0xA3 · 0xA8 · 0xA9 · 0xAE | return as soon as sent, never wait for a response |
| Poll sleep | `g_usleep(1000)` ≈ 1 ms | the default 15.6 ms tick of Windows needs `timeBeginPeriod(1 ms)` (`read_thread_timer_begin()`) |
| No-data decision | 500 ms | query empty for that long / query failed / read failed; the two clocks `last_query_time` and `last_read_time` are judged separately |
| Read thread buffer `buffer_size` | 1 MiB (`BUFFER_UPLOAD_SIZE`) | the cap of one `read_endpoint()`; with `filter_output` there is a `filter_buf` of the same size |
| libusb upload ring | 32 slots × 256 KiB (16 × 16 KiB burst) = **8 MiB in flight** | about 20 ms of headroom at 400 MB/s; resubmitted at once on every completion |
| CH375 kernel buffer | transfer size 1 MiB | `ch375_set_buf_upload_ex()`; query returns the completed blocks and their total bytes |
| Device buffer | 16 blocks × 16 KiB = **256 KiB** (≈1.3 ms @200 MB/s, ≈0.66 ms @400 MB/s) | two UHSIF lines with 8 blocks each (`DEF_BUFF_SIZE 16384`; `USBSS_EP2_Tx_Th0_Buf / Th1_Buf` 128 KiB each); `usb_endp2uhsif_total ≥ 16` → `LOGIC_ADC_RAMOVER_Process()` stops sampling and resets the pointers, without a notification |
| Pre-trigger flush slice `flush_slice` | 8 MiB | after every slice `drain_device_into_queue()` reads the device into the deferred queue |
| Watchdog timer | 5 ms | `sr_session_source_add(fd=-1, 0, 5, acquisition_check_cb)`, runs in the GLib main loop of the sampling thread |
| Key poll | QTimer 150 ms; command timeout 20 ms; gives up after 3 failures in a row | `mainbar.hpp: KeyPollIntervalMs`, `KEY_POLL_TIMEOUT_MS`; only while idle in `Stopped` |
| Threshold encoding | direct `0x8000 \| V×10` (10–33 → 1.0–3.3 V); divider table 0–1024 (0.8–2.3 V) | `0xA1` two bytes big-endian; one of the two per configuration; `0xA5→0xB5` reads it back unchanged |
| Sample rate tables | USB3 25 rates 200→4 MHz; USB2 8ch 8 rates 40→4 MHz; 16ch 6 rates 20→4 MHz; ADC 5 rates 20 / 16 / 13.33 / 11.43 / 10 MHz | an index out of range drops silently to 4 MHz (USB2 firmware adds `0x11`/`0x13`; ADC starts at +3) |

> The capacity and timing of the device buffer come from the firmware sources (`Software/MCU/CH32H417_Logic_Analyzer_1v1/CH32H417_Logic_Analyzer_APP/Common/`): `DEF_BUFF_SIZE 16384` and `DEF_BUFF_COUNT_8` in `ch32h417_uhsif.h`, `DEF_UHSIF_TXBUF_CNT 8` in `hardware.h`, `DEF_USB_EP2_SS_SIZE 1024 × DEF_ENDP2_IN_BURST_LEVEL 16 × 8 = 128 KiB` in `ch32h417_usbss_device.h` (one each for Th0 / Th1), and `LOGIC_ADC_RAMOVER_Process()` in `ch32h417_logic.c`: `usb_endp2uhsif_total >= 8 * 2` is the overflow. The old value in a driver comment, "0.8 s at 200 MB/s", was wrong (off by about 1000×) and has been corrected.

## Order of the packets on the stream

1. **After the start**: `SR_DF_HEADER` (at the end of `acquisition_start`) → with the trigger armed the host waits for the hit and sends no LOGIC packets meanwhile.
2. **No trigger condition**: `SR_DF_FRAME_BEGIN` → `SR_DF_LOGIC` × N → `SR_DF_FRAME_END` when the frame is full → (another round if another frame follows) → finally `SR_DF_END`.
3. **With a trigger**: after the hit `SR_DF_LOGIC` (pre-trigger window, ≤ pre-trigger depth, 8 MiB slices) → `SR_DF_TRIGGER` → `SR_DF_FRAME_BEGIN` → `SR_DF_LOGIC` (after the trigger point, including what was deferred) → `SR_DF_FRAME_END` → … → `SR_DF_END`.
4. **Frame boundary**: `limit_samples` is samples per frame, `limit_frames` is the number of frames; samples left over in a read block start the next frame in the same buffer through `goto check_trigger` (`soft_trigger_logic_reset()` resets the trigger state).

## Data path and buffer levels (logic mode, USB 3.0 at full width)

```
parallel capture 200 MHz × 16 ch = 400 MB/s (at 8 ch: 1 B per sample = 200 MB/s)
  → device: 16-block FIFO (16 × 16 KiB = 256 KiB, ≈1.3 ms @200 MB/s / ≈0.66 ms @400 MB/s; full = sampling stops, silently)
  → USB 3.0 SuperSpeed bulk IN EP 0x82 (1024 B × 16 burst = 16 KiB per burst)
  → libusb async ring 32 × 256 KiB = 8 MiB (≈20 ms @400 MB/s; CH375: kernel buffer 1 MiB per call)
  → read thread ch32h417-read: every ~1 ms query → read 1 block → align to whole samples
  → (optional) filter_output glitch filter, lag samples behind
  → software trigger SIMD scan (miss: fills the pre-trigger ring; hit: 8 MiB slice flush → SR_DF_TRIGGER)
  → SR_DF_LOGIC → Session::data_feed_in() → LogicSegment::append_payload() (synchronous in the read thread; decoders consume on the same thread; everything stays in memory)
```

## Source index

| File | Contents |
|---|---|
| `libsigrok/src/hardware/wch-ch32h417-libusb/protocol.c` | `acquisition_start/stop`, `data_read_thread`, `finish_acquisition`, command send and receive, key count, wiring of the software trigger |
| `libsigrok/src/hardware/wch-ch32h417-libusb/protocol.h` | constants: `USB_TIMEOUT 500`, `KEY_POLL_TIMEOUT_MS 20`, `BUFFER_UPLOAD_SIZE 1 MiB`, command codes |
| `libsigrok/src/hardware/wch-ch32h417-libusb/libusb_wrapper.{c,h}` | asynchronous bulk IN ring: `LIBUSB_STREAM_BURST 16 KiB`, `RING_CHUNK 256 KiB`, `RING_COUNT 32` |
| `libsigrok/src/hardware/wch-ch32h417-libusb/api.c` | `scan / dev_open / config_set / config_get / dev_acquisition_stop` |
| `libsigrok/src/hardware/wch-ch32h417/{protocol.c,api.c}` | Windows CH375 back end (same protocol, buffered upload in the kernel) |
| `libsigrok/src/soft-trigger.c` | `soft_trigger_logic_check()`, SIMD scan, pre-trigger ring, `send_pre_trigger()` |
| `libsigrok/src/session.c` | `sr_session_start()`, `sr_session_stop()` → `g_main_context_invoke(session_stop_sync)` |
| `libsigrok/include/libsigrok/host_feed_profile.h` | the counters the host adds its share of the feed time to, one per phase: copy, filter, mipmap, notify, recv; the driver prints them on its `Stream:` line |
| `pulseview/pv/session.cpp` | `start_capture / stop_capture / sample_thread_proc / feed_in_logic / on_notify_acq_done` |
| `pulseview/pv/toolbars/mainbar.cpp` | key poll QTimer (150 ms), Run/Stop state |
| `doc/protocol.md` | where the USB facts come from: endpoints, packet formats, command set, rate tables, threshold, trigger semantics, the sequence of one capture |