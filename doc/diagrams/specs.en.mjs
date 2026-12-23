// specs.en.mjs — content of the acquisition diagrams, English (same shape as specs.zh_CN.mjs:
// every diagram has the same steps in the same order; only the wording differs).
export const library = {
  gui:  {name:'Qt GUI main thread', sub:'MainBar · Session (Qt event loop)', color:'#6c5ce7'},
  samp: {name:'PulseView sampling thread', sub:'sample_thread_proc → sr_session_start() → sr_session_run()', color:'#0b7285'},
  drv:  {name:'Driver control flow (sampling thread)', sub:'ch32h417_libusb_acquisition_start / finish_acquisition', color:'#2f9e44'},
  rd:   {name:'Driver read thread ch32h417-read', sub:'data_read_thread() · 1 MiB read buffer', color:'#e8590c'},
  usb:  {name:'USB transport', sub:'libusb async ring 32×256 KiB / CH375 kernel buffer', color:'#862e9c'},
  dev:  {name:'CH32H417 firmware', sub:'EP 0x01/0x81 commands · EP 0x82 sample stream', color:'#475569'},
  stl:  {name:'Software trigger logic stl', sub:'soft_trigger_logic · ring pre-trigger buffer', color:'#d6336c'},
  sink: {name:'Session → PulseView', sub:'sr_session_send() → data_feed_in()', color:'#1971c2'},
};

const SRC = 'Sources: libsigrok/src/hardware/wch-ch32h417-libusb/{protocol.c,api.c,libusb_wrapper.c} · libsigrok/src/{session.c,soft-trigger.c} · pulseview/pv/session.cpp · mainbar.cpp · doc/protocol.md';

export const diagrams = [];

/* =====================================================================
 * Figure 0 — enumerate, open, configure
 * ===================================================================== */
diagrams.push({
  id: 'd0', file: '00-open-config', width: 1560,
  title: 'Figure 0 · Before a capture: enumeration → opening the device → when a setting really goes out',
  subtitle: 'U3LogicAnalyzer · logic mode · firmware protocol v2 · transport wch-ch32h417-libusb (the Windows default back end wch-ch32h417 runs the same flow; only the transport lane changes to CH375WDM)',
  badge: 'Detailed · 0/5',
  lanes: ['gui', 'drv', 'usb', 'dev'],
  footer: SRC,
  steps: [
    {p:'Stage A "Scan and open" — board model, link speed, key baseline', sub:'api.c: scan() / dev_open()'},
    {self:'drv', text:'scan(): libusb enumerates VID 0x1A86 / PID 0x5537; the model comes from the serial prefix (b5 = WeAct Studio Logic Analyzer V2); builds sdi, logic mode by default'},
    {m:'gui>drv', text:'user picks the device and opens it → sr_dev_open(sdi) → dev_open()'},
    {m:'drv>usb', text:'ch32h417_libusb_open_device(index); init_comm_params(): flushes the command endpoint first, then sets all four timeouts to 500 ms (USB_TIMEOUT)'},
    {self:'drv', text:'g_usleep(50 ms) lets power-up enumeration settle → reads the 18-byte device descriptor → bcdUSB = descr[2] | descr[3]<<8'},
    {m:'usb>dev', text:'GET_DESCRIPTOR (device descriptor)'},
    {m:'dev>usb', text:'bcdUSB = 0x0300 (SuperSpeed) or 0x0200 (high speed)', dashed:true},
    {n:['drv','usb'], k:'b', text:[
      'bcdUSB ≥ 0x0300 → is_usb2 = FALSE → USB 3.0 SuperSpeed table, 25 rates (index 0x00 = 200 MHz … 0x18 = 4 MHz);',
      'bcdUSB = 0x0200 → is_usb2 = TRUE → 8ch table with 8 rates (from 40 MHz) / 16ch table with 6 rates (from 20 MHz); cur_samplerate starts at the first entry.',
      'A rate index only means something together with the link mode and the channel count. A SuperSpeed index on USB 2.0 raises no error in the firmware; it just samples at the wrong rate.'
    ]},
    {m:'drv>usb', text:'0xA4 GET_LOGIC_PARAMS → 0xB4 [sample width, divider index, key count] (firmware v1 returns 2 bytes → key_available = FALSE)'},
    {self:'drv', text:'the key count read back becomes key_seq = last_key_seq, the baseline; only a difference from it counts as a new press'},

    {p:'Stage B "Settings, config_set" — which ones stay in memory, which ones go out on USB at once', sub:'api.c: config_set()'},
    {n:['drv'], k:'y', text:[
      'Written to devc only (no command): samplerate → cur_samplerate; channel count → sample_width (≤8ch: 0x08, >8ch: 0x10); trigger, capture_ratio;',
      'filter widths (glitch filter width per channel, 0 = no filter), filter_output; key_stop_enabled. All of it goes out together in acquisition_start() (Figure 1).'
    ]},
    {m:'drv>usb', text:'threshold (voltage_threshold / buffer_threshold, one or the other) → 0xA1 SET_LOGIC_LEVEL · len=2 · [high byte, low byte], big-endian 16-bit'},
    {m:'usb>dev', text:'bulk OUT EP 0x01 · 64 B'},
    {m:'dev>usb', text:'0xB1 response (status 0x00)', dashed:true},
    {n:['dev'], k:'y', text:[
      'The top bit picks the encoding: 0x8000 | (V×10) is direct mode (buffer board input 1.0–3.3 V, DAC = 4095 − value×4095÷33);',
      'top bit clear is divider mode, a table parameter 0–1024 (pin level 0.8–2.3 V, clamped at the ends). Both write the same DAC, and one configuration can only use one of them.',
      'Read back with 0xA5 → 0xB5 returns the raw 16-bit value written last (big-endian), undecoded. After power-up the setting is divider 2.3 V, but it reads back 0.'
    ]},
    {m:'drv>usb', text:'indicator brightness (firmware ≥ v2) → 0xAF SET_LED_BRIGHT · len=1 · percent 0–100 → 0xBF response'},
    {m:'drv>usb', text:'version, read on demand → 0xAC GET_VERSION → 0xBC [software version, bootloader version] (key count and brightness need ≥ 2)'},
    {frame:{kind:'opt', guard:'[device idle in Stopped & "start capture on key press" enabled in the UI]', steps:[
      {self:'gui', text:'QTimer every 150 ms → config_get(KEY_PRESSED) → 0xA4 GET_LOGIC_PARAMS (timeout 20 ms for the call, 500 ms again after)'},
      {m:'gui>dev', text:'0xA4 command: count ≠ last_key_seq → key pressed → Session::start_capture() (into Figure 1)'},
      {n:['gui'], k:'r', text:['3 failed polls in a row → stop polling and give up. Polling only runs while idle, never during a capture, so the key that ends a capture is not taken for the start of the next one.']}
    ]}}
  ]
});

/* =====================================================================
 * Figure 1 — starting a capture
 * ===================================================================== */
diagrams.push({
  id: 'd1', file: '01-startup', width: 1760,
  title: 'Figure 1 · Starting a capture: from the click on Start to a ready read thread (all of acquisition_start)',
  subtitle: 'U3LogicAnalyzer / libsigrok driver wch-ch32h417-libusb · logic mode (ADC mode swaps 0xA3/0xA0/0xA2 for 0xA9/0xA6+0xA7/0xA8 and sends data on EP 0x83)',
  badge: 'Detailed · 1/5',
  lanes: ['gui', 'samp', 'drv', 'rd', 'usb', 'dev', 'sink'],
  footer: SRC,
  steps: [
    {p:'Stage 0 "The user clicks Start" — the sampling thread takes over', sub:'pulseview/pv/session.cpp · libsigrok/src/session.c'},
    {m:'gui>samp', text:'click Start → Session::start_capture()'},
    {self:'samp', text:'stop_capture() stops the previous run (if any); checks that ≥ 1 channel is enabled; clears the old segments and trigger flags; apply_channel_filters()'},
    {self:'samp', text:'sampling_thread_ = std::thread(&Session::sample_thread_proc)   ←   from here on the sampling thread is in control'},
    {self:'samp', text:'sample_thread_proc: read_config(SAMPLERATE); clears the signal data; device_->start() → sigrok::Session::start()'},
    {m:'samp>drv', text:'sr_session_start(): sr_config_commit() commits the settings → sr_dev_acquisition_start(sdi) → ch32h417_libusb_acquisition_start()'},
    {self:'drv', text:'reset: sent_samples=0 · num_frames=0 · frame_open=FALSE · acq_started=FALSE · link_stop_reason=NONE · link_rate=0'},

    {p:'Stage 1 "Clear the way" — drain the command endpoint, drop the old upload ring, make sure the device is idle'},
    {m:'drv>usb', text:'flush_cmd_endpoint(): set_timeout_ex(1 ms ×4) → g_usleep(1 ms)'},
    {frame:{kind:'loop', guard:'up to 10 times, 1 ms apart — drain the responses the previous session left in EP 0x81', steps:[
      {m:'drv>usb', text:'read_endpoint(EP 0x81, 32 B) (1 ms short timeout)'},
      {m:'usb>dev', text:'bulk IN EP 0x81'},
      {m:'dev>usb', text:'leftover response → dropped with a warning; timeout / 0 bytes → flush done', dashed:true}
    ]}},
    {m:'drv>usb', text:'restore USB_TIMEOUT = 500 ms ×4 → g_usleep(1 ms)'},
    {m:'drv>usb', text:'set_buf_upload_ex(0, pipe 2) · set_buf_upload_ex(0, pipe 3)   — turns the previous upload ring off'},
    {n:['usb'], k:'b', text:['libusb: stream_stop() cancels every bulk IN in flight in the ring and reclaims the slots; CH375: buffered upload in the kernel is closed.',
                             'The ring goes before the commands so that transfers still in flight on an idle device do not keep timing out and pushing the later commands back.']},
    {m:'drv>usb', text:'0xA3 STOP_LOGIC · len=0 · 64 B (pre-stop; no response, returns as soon as it is sent)'},
    {m:'usb>dev', text:'bulk OUT EP 0x01 · 64 B   [ A3 00 00 … 00 ]'},
    {n:['dev'], k:'y', text:['0xA3 draws no response from an idle device; if the previous run ended badly and the device is still uploading, this step brings it back to idle. A failed send is only a warning.']},

    {p:'Stage 2 "Send the capture settings" — 0xA0: sample width / divider index / key stop enable', sub:'protocol.c: set_logic_params()'},
    {m:'drv>usb', text:'send_command(0xA0, len=3, [W, DIV, KEY])   →   64-byte fixed packet: cmd, len, data…, zero padded'},
    {m:'usb>dev', text:'bulk OUT EP 0x01 · 64 B   [ A0 03 W DIV KEY 00 … ]'},
    {n:['usb','dev'], k:'y', text:[
      'W = sample width: 0x08 = 8 channels (1 B per sample, bits 0–7 only); 0x10 = 16 channels (2 B per sample, little-endian: low byte CH0–7, high byte CH8–15).',
      'DIV = divider index: USB 3.0 has 25 rates (0x00 = 200 MHz … 0x18 = 4 MHz); USB 2.0 has 8 at 8ch / 6 at 16ch (the firmware adds 0x11 / 0x13 before looking the table up).',
      'An index out of range falls back to 4 MHz without an error, so the host has to find the index in the rate table itself and report SR_ERR_ARG when it is not there.',
      'KEY = 1: a press of the board key during the capture stops it on the device side; 0: the key is ignored (firmware v1 does not read this byte).'
    ]},
    {m:'dev>usb', text:'bulk IN EP 0x81 · 32 B → 0xB0 01 00 00 … (response code = 0xA0 | 0x10, status 0x00 = success)', dashed:true},
    {m:'usb>drv', text:'receive_response(0xB0): checks the response code and that all 32 B arrived; status other than 0 is a failure', dashed:true},
    {n:['dev'], k:'b', text:['The firmware sets the parallel capture clock divider from DIV with UHSIF_Clock_Set(); the host only carries on once the response is in (on failure acquisition_start returns an error).']},

    {p:'Stage 3 "Upload ring first, then start sampling" — receive before send, so the first data is not lost'},
    {m:'drv>usb', text:'set_buf_upload_ex(1, PIPE_LOGIC_DATA = 2, 1 MiB)   — the ring goes up'},
    {n:['usb'], k:'b', text:[
      'libusb back end: stream_start() submits 32 asynchronous bulk INs on EP 0x82, 256 KiB per slot (16 × 16 KiB SuperSpeed burst) → 8 MiB in flight;',
      'about 20 ms of headroom at the full 400 MB/s; every completion callback stages the data and resubmits at once. CH375 back end: handed to buffered upload in CH375WDM.sys.'
    ]},
    {m:'drv>usb', text:'send_command(0xA2 START_LOGIC, len=0)   — no response, returns as soon as it is sent'},
    {m:'usb>dev', text:'bulk OUT EP 0x01 · 64 B   [ A2 00 00 … 00 ]'},
    {m:'dev>usb', text:'EP 0x82 starts streaming bulk IN: raw samples (no header, no length, no separator; block boundaries follow the internal buffer)', dashed:true},
    {n:['usb','dev'], k:'g', text:['The read thread does not exist yet, but the device is already pushing at full speed — the ring receives in the background and holds up to 8 MiB (about 20 ms) while it waits for the read thread.']},

    {p:'Stage 4 "Arm the software trigger → start the read thread → return to the sampling thread"'},
    {self:'drv', text:'with filter_output on, sr_logic_filter_reset(): a new capture learns from its own first sample (filter state is not carried over between captures)'},
    {self:'drv', text:'soft_trigger_logic_new(pre = capture_ratio% × limit_samples); set_deferred_send(TRUE); if filter_active && !filter_output → set_filter(stl)'},
    {self:'drv', text:'send_data_proc = la_send_data_proc; stop_sent = FALSE; clear_buf_upload(pipe 2) drops what was buffered before the start; acq_aborted = FALSE'},
    {m:'drv>rd', text:'g_thread_new("ch32h417-read", data_read_thread)   →   the read thread enters its main loop (Figure 2)'},
    {self:'rd', text:'unitsize = 1 | 2; buffer = g_try_malloc(1 MiB); read_thread_timer_begin() (Windows: timeBeginPeriod(1 ms), so that g_usleep(1000) really is 1 ms)'},
    {m:'drv>sink', text:'std_session_send_df_header(sdi)   →   SR_DF_HEADER (the stream starts)'},
    {m:'drv>samp', text:'acq_started = TRUE; sr_session_source_add(fd=-1, 5 ms, acquisition_check_cb)   →   acq_aborted is checked every 5 ms'},
    {m:'drv>samp', text:'returns SR_OK', dashed:true},
    {self:'samp', text:'set_capture_state(Running | AwaitingTrigger); device_->run() → sr_session_run() blocks in the GLib main loop'},
    {n:['samp'], k:'b', text:['From here on the sampling thread does two things only: run the GLib main loop, and run acquisition_check_cb() every 5 ms, which calls sr_dev_acquisition_stop() once acq_aborted is set. All data movement is in the read thread.']}
  ]
});

/* =====================================================================
 * Figure 2 — read thread main loop
 * ===================================================================== */
diagrams.push({
  id: 'd2', file: '02-read-loop', width: 1560,
  title: 'Figure 2 · Read thread main loop: one polling cycle of data_read_thread()',
  subtitle: 'U3LogicAnalyzer / libsigrok driver wch-ch32h417-libusb · the steady-state path with no trigger condition or with the trigger already hit (the not-yet-hit branch is Figure 3)',
  badge: 'Detailed · 2/5',
  lanes: ['rd', 'usb', 'dev', 'sink'],
  footer: SRC,
  steps: [
    {self:'rd', text:'on entry: pipe_num = 2; reads filter_output; allocates the 1 MiB buffer; read_thread_timer_begin()'},
    {frame:{kind:'loop', guard:'while (!acquisition_aborted(devc))   — about one turn per ms with data, g_usleep(1000) when idle', steps:[
      {self:'rd', text:'① statistics window: ≥ 1 s since the last one → log_stream_stats(): delivery rate, time per stage (query/read/trigger/feed, per MB, decimal), feed split by the host into copy / filter / mipmap / notify / recv / other, longest gap between two reads'},
      {m:'rd>usb', text:'② query_buf_upload_ex(pipe 2) → (transfer_count, total_len)'},
      {n:['usb'], k:'b', text:['libusb: reads the ring counters pending_buffers / pending_bytes only — the completion callback has already staged the data in the slot on the libusb event thread; nothing is pumped here;',
                                'CH375: CH375QueryBufUpload asks the kernel driver for completed blocks and their total byte count.']},
      {alt:[
        {guard:'[query failed]', steps:[
          {self:'rd', text:'(now − last_query_time) ≥ 500 ms → link_dead = TRUE; break; else g_usleep(1000) → continue'}
        ]},
        {guard:'[transfer_count == 0: nothing new]', steps:[
          {self:'rd', text:'(now − last_query_time) ≥ 500 ms → link_dead = TRUE; break; else g_usleep(1000) → continue'}
        ]}
      ]},
      {self:'rd', text:'last_query_time = now (new data restarts the silence clock)'},
      {m:'rd>usb', text:'③ read_endpoint(pipe 2, buffer, length = 1 MiB) → actual length'},
      {n:['usb'], k:'b', text:['libusb: one completed ring buffer per call (≤ 256 KiB); CH375: up to 1 MiB per call.']},
      {alt:[
        {guard:'[read failed]', steps:[
          {self:'rd', text:'(now − last_read_time) ≥ 500 ms → link_dead = TRUE; break; else g_usleep(1000) → continue'}
        ]},
        {guard:'[length == 0]', steps:[
          {self:'rd', text:'g_usleep(1000) → continue'}
        ]}
      ]},
      {self:'rd', text:'last_read_time = now; clamp length to buffer_size; length −= length % unitsize; cur_sample_count = length / unitsize'},
      {note:['rd'], k:'y', text:['Bytes left over at the tail that do not make a whole sample are dropped: keeping them would shift every sample after them (unitsize = 1 B at 8ch, 2 B at 16ch).']},
      {frame:{kind:'opt', guard:'[filter_active && filter_output: the session asked for filtered samples]', steps:[
        {self:'rd', text:'sr_logic_filter_transform(buffer → filter_buf, cur_sample_count): the whole capture now runs in the filtered domain; trigger and pre-trigger are in the same domain'},
        {note:['rd'], k:'y', text:['The filter output trails the input by lag samples (lag = widest filter width): the stream starts lag samples in and ends lag samples short — one fixed loss at each end, not a per-packet one.']}
      ]}},
      {self:'rd', text:'④ g_mutex_lock(&devc->mutex) → check_trigger:'},
      {alt:[
        {guard:'[trigger_fired == TRUE: no trigger condition, or the trigger was hit]', steps:[
          {frame:{kind:'opt', guard:'[!frame_open]', steps:[
            {m:'rd>sink', text:'std_session_send_df_frame_begin() → SR_DF_FRAME_BEGIN'}
          ]}},
          {m:'rd>sink', text:'la_send_data_proc() → sr_session_send(SR_DF_LOGIC, n × unitsize)   — n clamped to limit_samples'},
          {self:'sink', text:'Session::data_feed_in() → feed_in_logic() → LogicSegment::append_payload()   (synchronous in the read thread, counted in the feed time)'},
          {self:'rd', text:'sent_samples += n; processed_samples += n'}
        ]},
        {guard:'[trigger not hit yet]', steps:[
          {self:'rd', text:'soft_trigger_logic_check(stl, work + processed, len, &pre_trigger_samples) → offset   (Figure 3)'}
        ]}
      ]},
      {self:'rd', text:'⑤ g_mutex_unlock; frame_ended = limit_samples && sent_samples ≥ limit_samples; final_frame = limit_frames && num_frames ≥ limit_frames − 1'},
      {frame:{kind:'opt', guard:'[frame_ended: this frame is full]', steps:[
        {self:'rd', text:'num_frames++; sent_samples = 0; trigger_fired = FALSE; std_session_send_df_frame_end() → SR_DF_FRAME_END; frame_open = FALSE'},
        {frame:{kind:'opt', guard:'[!final_frame and the buffer still holds samples]', steps:[
          {self:'rd', text:'soft_trigger_logic_reset(stl) → goto check_trigger: keep looking for the next frame\'s trigger in the same block; with no trigger condition the next frame simply starts'}
        ]}},
        {frame:{kind:'opt', guard:'[final_frame: the frame count is reached too → automatic end (Figure 4, path A)]', steps:[
          {m:'rd>usb', text:'send_stop_command_once() → 0xA3 STOP_LOGIC'},
          {self:'rd', text:'acq_aborted = TRUE; frees buffer / filter_buf; read_thread_timer_end(); the thread returns'}
        ]}}
      ]}}
    ]}},
    {note:['rd','sink'], k:'r', text:['PulseView side: feed_in_logic checks the free memory every MemoryCheckInterval packets; below the threshold → out_of_memory_ = TRUE → memory_exhausted → the UI stops the capture (Figure 4, path B).',
                                        'The decoders (libsigrokdecode) and the waveform view hang off data_received() and run in the read thread as well, so how fast the client keeps up shows up directly in the worst read gap the driver measures.']}
  ]
});
/* =====================================================================
 * Figure 3 — software trigger and the sliced pre-trigger flush
 * ===================================================================== */
diagrams.push({
  id: 'd3', file: '03-trigger', width: 1680,
  title: 'Figure 3 · Software trigger: the hit, and the pre-trigger window flushed in slices',
  subtitle: 'U3LogicAnalyzer / libsigrok · soft_trigger_logic_check() and the else branch of data_read_thread() · the read thread holds devc->mutex · the firmware has no hardware trigger: the hit is decided on the host',
  badge: 'Detailed · 3/5',
  lanes: ['rd', 'stl', 'usb', 'dev', 'sink'],
  footer: SRC,
  steps: [
    {m:'rd>stl', text:'soft_trigger_logic_check(stl, work + processed_samples × unitsize, len − …, &pre_trigger_samples)'},
    {self:'stl', text:'samples_until_armed > 0? then only fill the pre-trigger ring (pre_trigger_append), and update the edge reference prev_sample with the last sample taken in'},
    {note:['stl'], k:'b', text:['arm_when_full = FALSE at construction → matching is allowed from the first sample on; a hit before the pre-trigger window is full counts as well, and the window is taken from the data actually received.']},
    {self:'stl', text:'match scan: AVX2 → SSE2 → scalar (dispatched at run time); each sample goes through a few bitmask tests (equal / edge / rising / falling) plus the multi-stage trigger state machine → offset of the first hit'},
    {note:['stl'], k:'y', text:['Glitch filter (outside filter_output mode): the buffer first goes through sr_logic_filter_transform inside the trigger logic, matching runs on the filtered samples, and the output index is shifted back by lag into the raw stream.',
                               'A multi-stage trigger cannot rewind the filter state → the trigger falls back to judging the raw signal (one warning in the log); the session data is still filtered as configured.']},
    {alt:[
      {guard:'[offset == −1: no hit in this block]', steps:[
        {m:'stl>rd', text:'returns −1', dashed:true},
        {self:'rd', text:'this block is not sent to the session; the pre-trigger window has taken it in → unlock → check the sample limit → read the next block'}
      ]},
      {guard:'[offset ≥ 0: hit]', steps:[
        {m:'stl>rd', text:'returns offset; the pre-trigger window holds pre_trigger_fill bytes waiting to go out', dashed:true},
        {frame:{kind:'loop', guard:'while (soft_trigger_logic_pre_trigger_pending(stl) > 0)   — the pre-trigger window is flushed in 8 MiB slices', steps:[
          {m:'rd>sink', text:'soft_trigger_logic_send_pre_trigger(stl, 8 MiB) → SR_DF_LOGIC slices (≤ 8 MiB each, cut on whole samples)'},
          {m:'rd>usb', text:'drain_device_into_queue(): whenever query shows data → read_endpoint → (optional filter) → push into the deferred queue (not sent to the session)'},
          {note:['usb','dev'], k:'r', w: 720, text:[
            'The device keeps streaming at full speed during the flush: handing the whole window over in one go blocked for 0.7 s and more in practice, while the device buffer is 16 blocks of 16 KiB = 256 KiB (≈1.3 ms at 200 MB/s, ≈0.66 ms at 400 MB/s) — full at once; the firmware stops sampling without a word and resets its pointers → the second half is lost.',
            'Firmware: two UHSIF lines, 8 blocks × 16 KiB each (DEF_BUFF_SIZE = 16384; USBSS_EP2_Tx_Th0_Buf / Th1_Buf are 128 KiB each); usb_endp2uhsif_total ≥ 16 enters LOGIC_ADC_RAMOVER_Process(): UHSIF off, pointers reset, no notification.',
            'So after every 8 MiB slice the read thread goes back and reads the device into the deferred queue: the device is never blocked and no data is lost.']}
        ]}},
        {m:'rd>sink', text:'std_session_send_df_trigger() → SR_DF_TRIGGER (the trigger marker goes out after the pre-trigger window)'},
        {self:'rd', text:'last_query_time = last_read_time = now (nothing was read during the flush; the silence clock starts again here)'},
        {m:'rd>sink', text:'SR_DF_FRAME_BEGIN; frame_open = TRUE; sent_samples += pre_trigger_samples'},
        {m:'rd>sink', text:'this block from trigger_offset on → SR_DF_LOGIC (clamped to limit_samples); sent_samples += n; processed_samples += offset + n'},
        {frame:{kind:'loop', guard:'deferred queue not empty — hand out in order what was read during the flush', steps:[
          {m:'rd>sink', text:'pop one block → SR_DF_LOGIC (clamped to limit_samples; once full, the rest of the queue is dropped)'},
          {frame:{kind:'opt', guard:'[≥ 8 MiB sent since the last drain]', steps:[
            {m:'rd>usb', text:'drain_device_into_queue() refills the deferred queue'}
          ]}}
        ]}},
        {self:'rd', text:'trigger_fired = TRUE — later blocks take the "already hit" branch and go straight to la_send_data_proc()'},
        {note:['rd','sink'], k:'g', text:['The order on the stream is fixed: pre-trigger window (≤ pre-trigger depth) → SR_DF_TRIGGER → data after the trigger point; the data to the right of the trigger point is complete.',
                                          'pre_trigger_samples = capture_ratio% × limit_samples. The pre-trigger is data the host kept from before the hit, not something the device buffered.']}
      ]}
    ]}
  ]
});

/* =====================================================================
 * Figure 4 — the four ways a capture ends
 * ===================================================================== */
diagrams.push({
  id: 'd4', file: '04-stop-paths', width: 1760,
  title: 'Figure 4 · The four ways a capture ends: full / the user clicks Stop / 500 ms of silence / out of memory',
  subtitle: 'U3LogicAnalyzer / libsigrok driver wch-ch32h417-libusb · every path ends in finish_acquisition(): 0xA3 sent once → join the read thread → SR_DF_END → tear the upload ring down',
  badge: 'Detailed · 4/5',
  lanes: ['gui', 'samp', 'drv', 'rd', 'usb', 'dev'],
  footer: SRC,
  steps: [
    {p:'Path A "Full" — limit_samples / limit_frames reached; the read thread closes up by itself (automatic end)', sub:'protocol.c: data_read_thread() tail → finish_acquisition()'},
    {m:'rd>usb', text:'send_stop_command_once() → 0xA3 STOP_LOGIC (the only stop of this session)'},
    {m:'usb>dev', text:'bulk OUT EP 0x01 · 64 B   [ A3 00 00 … 00 ] (no response)'},
    {m:'dev>usb', text:'stops the EP 0x82 stream; the firmware empties the parallel capture buffer as well', dashed:true},
    {m:'rd>usb', text:'clear_buf_upload(pipe 2): drops what the ring / driver still holds unread'},
    {self:'rd', text:'acq_aborted = TRUE; g_free(buffer), g_free(filter_buf); read_thread_timer_end() (restores timer resolution); the thread returns'},
    {m:'samp>drv', text:'5 ms timer acquisition_check_cb(): sees acq_aborted == TRUE → sr_dev_acquisition_stop(sdi) → dev_acquisition_stop() → ch32h417_libusb_acquisition_stop()'},
    {self:'drv', text:'finish_acquisition() ① send_stop_command_once(): stop_sent is already TRUE → 0xA3 is not sent again (the protocol allows one stop per session)'},
    {self:'drv', text:'② sr_session_source_remove(timer)   ③ g_thread_join(read_thread) waits for the read thread to really exit'},
    {m:'drv>samp', text:'④ std_session_send_df_end() → SR_DF_END (reaches the session through the data callback: running = FALSE → g_main_loop_quit)'},
    {m:'drv>usb', text:'⑤ stop_upload_ring(): set_buf_upload_ex(0, pipe 2) tears the upload ring down; soft_trigger_logic_free(stl)'},
    {self:'samp', text:'device_->run() returns → set_capture_state(Stopped) → data_held_ = TRUE, data_saved_ = FALSE → free_unused_memory()'},
    {frame:{kind:'opt', guard:'["repeat capture" is ticked and the capture did not end because the link stopped]', steps:[
      {self:'samp', text:'on_notify_acq_done() → sampling_thread_.join() → start_capture() runs another round (back to Figure 1)'}
    ]}},

    {p:'Path B "The user clicks Stop" — started by the GUI thread, finished in the sampling thread\'s GLib main loop', sub:'session.cpp: stop_capture() · libsigrok/src/session.c: sr_session_stop()'},
    {m:'gui>samp', text:'Session::stop_capture() → device_->stop() → sr_session_stop() → g_main_context_invoke(session_stop_sync)'},
    {self:'samp', text:'session_stop_sync(): sr_dev_acquisition_stop(sdi) → finish_acquisition()'},
    {frame:{kind:'opt', guard:'[the read thread has not sent 0xA3 yet]', steps:[
      {m:'drv>usb', text:'send_stop_command_once() → 0xA3 STOP_LOGIC'},
      {m:'usb>dev', text:'bulk OUT EP 0x01 · 64 B'}
    ]}},
    {self:'drv', text:'then steps ②–⑤ of path A: remove the timer → join the read thread → SR_DF_END → tear the upload ring down → free the trigger logic'},
    {m:'gui>samp', text:'sampling_thread_.join() waits for the sampling thread to leave the main loop → the button goes back to Start (capture_state = Stopped)'},

    {p:'Path C "No data for 500 ms" — board key stop / rate beyond what the link carries / board unplugged', sub:'the link_dead branch of the read thread'},
    {self:'rd', text:'query fails, transfer_count == 0 or read fails for ≥ 500 ms → link_dead = TRUE, leaves the main loop'},
    {m:'rd>usb', text:'key_seq_changed(): timeout 20 ms for this call → 0xA4 GET_LOGIC_PARAMS → 0xB4 [width, divider, key count] → back to 500 ms'},
    {alt:[
      {guard:'[key count ≠ last_key_seq]', steps:[
        {self:'rd', text:'link_stop_reason = LINK_STOP_NONE — taken as a stop from the board key (no link complaint, and the user is not sent off to lower the sample rate)'}
      ]},
      {guard:'[count unchanged / firmware without a key count]', steps:[
        {self:'rd', text:'link_stop_reason = LINK_STOP_NO_DATA — the link cannot carry this sample rate, or the device is gone'}
      ]}
    ]},
    {m:'rd>usb', text:'send_stop_command_once() → 0xA3; clear_buf_upload(pipe 2)'},
    {self:'rd', text:'link_rate = bytes received / elapsed; stat_rate = link_rate; stat_need = samplerate × unitsize; logs it at info level; acq_aborted = TRUE; return'},
    {self:'samp', text:'5 ms timer → finish_acquisition() (same ending as path A)'},
    {self:'gui', text:'report_link_stop_reason(): the UI explains why the link stopped and clears the "repeat capture" flag'},
    {note:['usb','dev'], k:'y', w: 620, text:['If byte 3 of 0xA0 has KEY = 1: a press of the board key during the capture stops sampling on the device side, and the host only sees the data stop (no notification at all) → this path; the key count from 0xA4 tells the two causes apart.',
                                      'The device buffer is 16 blocks × 16 KiB = 256 KiB (full in ≈1.3 ms at 200 MB/s, ≈0.66 ms at 400 MB/s): when the host stops reading and it fills up, the firmware likewise stops sampling without a word and resets its pointers. That is the other reason the 500 ms no-data check has to stay.']},

    {p:'Path D "Out of memory" — PulseView stops the capture itself', sub:'pulseview/pv/session.cpp: feed_in_logic()'},
    {self:'rd', text:'PulseView Session::feed_in_logic() (runs in the read thread): checks the free memory every MemoryCheckInterval logic packets; below MemoryStopThreshold → out_of_memory_ = TRUE → memory_exhausted signal → the UI stops through path B'},
    {note:['rd'], k:'b', w: 620, text:['Session and decoders both consume the data synchronously inside sr_session_send(); anything slow there stretches the gap between two read_endpoint calls. The worst read gap the driver reports every second exists to expose stalls like these.']}
  ]
});