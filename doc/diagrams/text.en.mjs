// text.en.mjs — English HTML page for doc/diagrams/en/acquisition-sequence.html.
// page(info) receives the manifest entries written by build.mjs: { id, file, width, height, title }.

const leads = {
  d0: 'What the host works out while the device is being opened (model, USB link, key baseline), and when each setting really goes out: sample rate, channel count, filter and trigger stay in devc memory; only the threshold 0xA1, the LED brightness 0xAF, the version 0xAC and the key poll 0xA4 go over EP 0x01/0x81.',
  d1: 'Only three commands really go out to the device for a logic capture: 0xA3 (pre-stop, no response) → 0xA0 (sample width / divider index / key stop enable, waits for 0xB0) → 0xA2 (start, no response). The order is the point: drain the command endpoint → drop the old upload ring → 0xA3 → 0xA0 → raise the upload ring → 0xA2 → arm the trigger → start the read thread → SR_DF_HEADER → add the 5 ms timer.',
  d2: 'What the read thread does on each turn: print the statistics once a second → query for data (if there is none, look again in 1 ms; 500 ms without progress means the link is dead) → read one block (libusb ≤ 256 KiB, CH375 ≤ 1 MiB) → align to whole samples → (optional) filter → lock → send to the session or check the trigger → unlock → check the sample and frame limits.',
  d3: 'The firmware has no hardware trigger: after 0xA2 the device just samples and uploads, and the hit decision, the pre-trigger window and the frame cuts are all on the host. The hard part of a hit is handing the pre-trigger window over: one piece would block the read for long enough to fill the 16-block (256 KiB) device buffer, which then stops sampling without a word, so the window goes out in 8 MiB slices and the device is drained into the deferred queue between slices.',
  d4: 'Four ways a capture ends: A, full (the read thread sends 0xA3 itself and exits, the 5 ms timer hands it to finish_acquisition); B, the user clicks Stop (the GUI thread posts session_stop_sync to the sampling thread\'s GLib main loop); C, 500 ms without data (0xA4 reads the key count first, to tell a key stop from a link that cannot keep up); D, PulseView runs out of memory. All four end in finish_acquisition(): 0xA3 once → join the read thread → SR_DF_END → tear the upload ring down.',
};

const navShort = ['Figure 0 · Open and configure', 'Figure 1 · Starting a capture', 'Figure 2 · Read thread main loop', 'Figure 3 · Software trigger and pre-trigger', 'Figure 4 · End paths'];

export function page(info) {
  const nav = info.map((i, k) => `<a href="#${i.id}">${navShort[k]}</a>`).join('\n      ') +
    '\n      <a href="#params">Time constants and buffers</a>\n      <a href="#pipeline">Data path and buffer levels</a>\n      <a href="#stream">Order of the packets</a>';

  const secs = info.map((i) => `  <section id="${i.id}">
    <h2>${navShort[info.indexOf(i)]}</h2>
    <p class="lead">${leads[i.id]}</p>
    <div class="figwrap"><img src="${i.file}" width="${i.width}" height="${i.height}" alt="${i.title}"></div>
  </section>`).join('\n');

  const html = `<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>U3LogicAnalyzer acquisition sequence · detailed</title>
<style>
:root{--ink:#0f172a;--sub:#64748b;--line:#e2e8f0;--bg:#eef2f7;--card:#ffffff;}
*{box-sizing:border-box}
html{scroll-behavior:smooth}
body{margin:0;background:var(--bg);color:var(--ink);font-family:"Microsoft YaHei","Segoe UI","Noto Sans SC",sans-serif;line-height:1.6}
.hero{background:linear-gradient(118deg,#0f172a 0%,#1e3a5f 55%,#0b7285 100%);color:#fff;padding:40px 48px 30px}
.hero h1{margin:0 0 8px;font-size:30px;letter-spacing:.5px}
.hero p{margin:0;color:#cbd5e1;font-size:15px;max-width:1280px}
.chips{margin-top:16px;display:flex;flex-wrap:wrap;gap:8px}
.chip{border:1px solid rgba(255,255,255,.28);background:rgba(255,255,255,.08);border-radius:999px;padding:4px 12px;font-size:12.5px;color:#e2e8f0}
nav{position:sticky;top:0;z-index:9;background:rgba(255,255,255,.95);backdrop-filter:blur(6px);border-bottom:1px solid var(--line);padding:9px 48px;display:flex;flex-wrap:wrap;gap:4px 18px;font-size:13.5px}
nav a{color:#1e3a8a;text-decoration:none}
nav a:hover{text-decoration:underline}
main{max-width:1960px;margin:0 auto;padding:24px 28px 60px}
section{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:20px 22px 22px;margin:0 0 26px;box-shadow:0 1px 2px rgba(15,23,42,.05),0 10px 30px -18px rgba(15,23,42,.25)}
h2{font-size:21px;margin:2px 0 6px}
h3{font-size:16px;margin:22px 0 8px}
.lead{margin:0 0 14px;color:#475569;font-size:14.5px}
.figwrap{overflow-x:auto;border:1px solid #e6ebf2;border-radius:10px;background:#fff}
.figwrap img{display:block;max-width:none}
.legend{display:flex;flex-wrap:wrap;gap:10px 22px;margin:8px 0 0;font-size:13.5px;color:#475569}
.legend span b{color:#0f172a}
.sw{display:inline-block;width:14px;height:14px;border-radius:3px;vertical-align:-2px;margin-right:6px}
table{border-collapse:collapse;width:100%;font-size:14px;margin-top:6px}
th,td{border-bottom:1px solid #e6ebf2;padding:9px 10px;text-align:left;vertical-align:top}
th{background:#f8fafc;color:#334155;font-weight:600;white-space:nowrap}
td code,p code,li code{font-family:"Cascadia Mono",Consolas,monospace;font-size:12.8px;background:#f1f5f9;border-radius:4px;padding:1px 5px;color:#0f172a}
.pipe{display:flex;flex-wrap:wrap;align-items:stretch;gap:8px;margin-top:10px}
.stage{flex:1 1 190px;min-width:190px;border:1.5px solid #cbd5e1;border-radius:11px;padding:10px 12px;background:#f8fafc;position:relative}
.stage .k{font-size:11.5px;font-weight:700;letter-spacing:.6px;text-transform:uppercase;color:#64748b}
.stage .t{font-size:15px;font-weight:700;margin:2px 0 4px}
.stage .m{font-size:12.8px;color:#475569;line-height:1.5}
.stage.hot{border-color:#e8590c;background:#fff7ed}
.stage.ring{border-color:#862e9c;background:#faf5ff}
.stage.dev{border-color:#475569;background:#f1f5f9}
.stage.mem{border-color:#1971c2;background:#eff6ff}
.arrow{align-self:center;color:#94a3b8;font-size:22px;font-weight:700}
.callout{border-left:4px solid #d99a1e;background:#fff8e1;padding:10px 14px;border-radius:0 8px 8px 0;font-size:14px;margin-top:12px}
.callout.red{border-color:#dc2626;background:#fff0f0}
.callout.blue{border-color:#3b82f6;background:#eef6ff}
ol.seq{margin:8px 0 0;padding-left:22px;font-size:14px}
ol.seq li{margin:4px 0}
footer{color:#64748b;font-size:13px;text-align:center;padding:0 20px 40px}
@media (max-width:800px){.hero{padding:26px 20px}.hero h1{font-size:23px}nav{padding:8px 20px}main{padding:16px 12px 40px}}
</style>
</head>
<body>
<header class="hero">
  <h1>U3LogicAnalyzer acquisition sequence · detailed</h1>
  <p>The U3LogicAnalyzer host (PulseView + libsigrok, drivers <code>wch-ch32h417-libusb</code> / <code>wch-ch32h417</code>) from the click on Start to SR_DF_END: threads, USB commands and responses, buffer levels, the software trigger and the four ways a capture ends. Checked line by line against the workspace sources (HEAD f965d46 plus the uncommitted changes) and doc/protocol.md.</p>
  <div class="chips">
    <span class="chip">USB 3.0: 25 rates, 200 MHz … 4 MHz</span>
    <span class="chip">USB 2.0: 8 rates at 8ch / 6 at 16ch</span>
    <span class="chip">Command packets 64 B OUT / 32 B IN (EP 0x01/0x81)</span>
    <span class="chip">Sample stream EP 0x82 (logic) · EP 0x83 (ADC)</span>
    <span class="chip">Read thread on a 1 ms beat · 500 ms silence check</span>
    <span class="chip">libusb ring 32 × 256 KiB = 8 MiB</span>
    <span class="chip">Device buffer 16 × 16 KiB = 256 KiB</span>
    <span class="chip">Pre-trigger flush slice 8 MiB</span>
    <span class="chip">5 ms watchdog timer</span>
  </div>
</header>
<nav>
      ${nav}
</nav>
<main>
  <section id="howto">
    <h2>How to read the diagrams</h2>
    <div class="legend">
      <span><b>①–㊿ numbers</b>: in time order; the badge colour is the lane colour of the side that sends</span>
      <span><b>Solid arrow ──▶</b>: call / command / data sent</span>
      <span><b>Dashed arrow ┄┄▶</b>: return / response / data coming up from the firmware</span>
      <span><b>Self loop</b>: work inside one thread (including where a new thread starts running)</span>
      <span><b>Grey band</b>: stage divider; the top right corner names the main source location</span>
      <span><b>LOOP / ALT / OPT boxes</b>: loop / alternatives / optional fragment</span>
    </div>
    <div class="legend" style="margin-top:6px">
      <span><span class="sw" style="background:#fff8e1;border:1px solid #e9b949"></span><b>Yellow note</b>: protocol rule / encoding detail</span>
      <span><span class="sw" style="background:#eef6ff;border:1px solid #93c5fd"></span><b>Blue note</b>: transport and implementation detail</span>
      <span><span class="sw" style="background:#ecfdf3;border:1px solid #86efac"></span><b>Green note</b>: ordering guarantee</span>
      <span><span class="sw" style="background:#fff0f0;border:1px solid #fca5a5"></span><b>Red note</b>: constraints and risks (buffer full, silent stop)</span>
    </div>
    <div class="callout blue" style="margin-top:14px">
      <b>Two back ends, one protocol.</b> Every sequence is identical on <code>wch-ch32h417</code> (the Windows default, buffered upload through CH375WDM.sys) and on <code>wch-ch32h417-libusb</code> (a libusb asynchronous ring in user space). The only difference is who does the buffered upload in the "USB transport" lane: the kernel driver (at most 1 MiB per call) or the 32 × 256 KiB asynchronous bulk IN ring. The diagrams follow the libusb back end and give the CH375 behaviour in the notes.
    </div>
  </section>

${secs}

  <section id="params">
    <h2>Time constants and buffers (one table)</h2>
    <table>
      <thead><tr><th>Item</th><th>Value</th><th>Notes / where it comes from</th></tr></thead>
      <tbody>
        <tr><td>Command timeout <code>USB_TIMEOUT</code></td><td>500 ms (all four timeouts)</td><td><code>protocol.h</code>; 1 ms while the command endpoint is drained, 20 ms during the key poll</td></tr>
        <tr><td>Command / response packet</td><td>OUT 64 B fixed (<code>[cmd][len][data…zero padded]</code>) · IN 32 B fixed (<code>[cmd|0x10][len=1+payload][status][payload]</code>)</td><td><code>doc/protocol.md §2</code>; the command packet must be filled to 64 B, a response must be read whole</td></tr>
        <tr><td>Commands without a response</td><td>0xA2 start · 0xA3 stop · 0xA8 start analog · 0xA9 stop analog · 0xAE enter IAP</td><td>return as soon as sent; never wait for a response</td></tr>
        <tr><td>Poll sleep</td><td><code>g_usleep(1000)</code> ≈ 1 ms</td><td>the default 15.6 ms Windows tick turns sleep(1) into 7–14 ms; <code>read_thread_timer_begin()</code> fixes that with <code>timeBeginPeriod(1 ms)</code></td></tr>
        <tr><td>No-data decision</td><td>500 ms (query empty / query failed / read failed)</td><td><code>no_data_timeout_ms</code> in the read thread; a full device buffer and a key stop both look the same: the data stops arriving</td></tr>
        <tr><td>Read thread buffer <code>buffer_size</code></td><td>1 MiB (<code>BUFFER_UPLOAD_SIZE</code>)</td><td>upper bound of one <code>read_endpoint()</code>; with <code>filter_output</code> there is a <code>filter_buf</code> of the same size</td></tr>
        <tr><td>libusb upload ring</td><td>32 slots × 256 KiB (16 × 16 KiB burst) = <b>8 MiB in flight</b></td><td>≈ 20 ms of headroom at the full 400 MB/s; resubmitted at once on every completion</td></tr>
        <tr><td>CH375 kernel buffer</td><td>transfer size 1 MiB</td><td><code>ch375_set_buf_upload_ex()</code>; <code>query</code> returns completed blocks and total bytes</td></tr>
        <tr><td>Device buffer</td><td>16 blocks × 16 KiB = <b>256 KiB</b> (≈1.3 ms @200 MB/s, ≈0.66 ms @400 MB/s)</td><td>two UHSIF lines of 8 blocks each (<code>DEF_BUFF_SIZE 16384</code>), occupying <code>USBSS_EP2_Tx_Th0_Buf / Th1_Buf</code> (128 KiB each); <code>usb_endp2uhsif_total ≥ 16</code> → <code>LOGIC_ADC_RAMOVER_Process()</code> stops sampling and resets the pointers, without a notification</td></tr>
        <tr><td>Pre-trigger flush slice <code>flush_slice</code></td><td>8 MiB</td><td>after each slice <code>drain_device_into_queue()</code> reads the device into the deferred queue</td></tr>
        <tr><td>Watchdog timer</td><td>5 ms (<code>sr_session_source_add(…, 5, acquisition_check_cb)</code>)</td><td>runs in the sampling thread\'s GLib main loop, checks <code>acq_aborted</code> and calls <code>sr_dev_acquisition_stop()</code> when it is set</td></tr>
        <tr><td>Key poll</td><td>QTimer 150 ms; command timeout 20 ms; gives up after 3 failures in a row</td><td><code>mainbar.hpp: KeyPollIntervalMs</code>, <code>KEY_POLL_TIMEOUT_MS</code>; only while idle in <code>Stopped</code></td></tr>
        <tr><td>Threshold encoding</td><td>direct: <code>0x8000 | V×10</code> (10–33 → 1.0–3.3 V); divider: table parameter 0–1024 (0.8–2.3 V)</td><td><code>0xA1</code>, two bytes big-endian; one configuration uses one of the two; <code>0xA5 → 0xB5</code> reads the value back unchanged</td></tr>
        <tr><td>Sample rate tables</td><td>USB3 25 rates 200→4 MHz; USB2 8ch 8 rates 40→4 MHz; 16ch 6 rates 20→4 MHz; ADC 5 rates 20/16/13.33/11.43/10 MHz</td><td>an index out of range drops silently to 4 MHz (USB2 firmware adds 0x11 / 0x13 first; ADC starts at +3)</td></tr>
      </tbody>
    </table>
  </section>

  <section id="pipeline">
    <h2>Data path and buffer levels (logic mode, USB 3.0 at full width)</h2>
    <div class="pipe">
      <div class="stage dev"><div class="k">Front end · device</div><div class="t">Parallel capture + packing</div><div class="m">200 MHz × 16 ch = 2 B per sample → <b>400 MB/s</b>; at 8 ch it is 1 B per sample, 200 MB/s. The host sets the sample width with 0xA0; the firmware does not reorder.</div></div>
      <div class="arrow">→</div>
      <div class="stage dev"><div class="k">Device buffer</div><div class="t">16 blocks × 16 KiB = 256 KiB</div><div class="m">≈1.3 ms @200 MB/s (≈0.66 ms at 400 MB/s). Full → stops sampling and resets the pointers (no notification). The host finds out through its 500 ms silence check.</div></div>
      <div class="arrow">→</div>
      <div class="stage ring"><div class="k">USB 3.0 SuperSpeed Bulk IN</div><div class="t">EP 0x82</div><div class="m">wMaxPacketSize 1024 × 16 burst = 16 KiB per burst.<br>USB 2.0 high speed: 512 B packets, below the 512 MB/s theoretical figure.</div></div>
      <div class="arrow">→</div>
      <div class="stage ring"><div class="k">libusb async ring</div><div class="t">32 × 256 KiB = 8 MiB</div><div class="m">≈ 20 ms @ 400 MB/s. The callback resubmits as soon as it has staged the data.<br>CH375 back end: buffered upload in the kernel (1 MiB per call).</div></div>
      <div class="arrow">→</div>
      <div class="stage hot"><div class="k">Read thread ch32h417-read</div><div class="t">query every ~1 ms → read 1 block</div><div class="m">query says 0 → sleep 1 ms and retry; 500 ms without data → link_dead.<br>Reads back ≤256 KiB (CH375 ≤1 MiB), then aligns to whole samples.</div></div>
      <div class="arrow">→</div>
      <div class="stage"><div class="k">Optional · glitch filter</div><div class="t">filter_output</div><div class="m">When the session wants filtered samples the whole chain runs in the filtered domain, lag samples behind; otherwise the filter only runs inside the software trigger.</div></div>
      <div class="arrow">→</div>
      <div class="stage hot"><div class="k">Trigger decision</div><div class="t">Software trigger, SIMD scan</div><div class="m">No hit: fills the pre-trigger ring. Hit: 8 MiB slices flushed → trigger marker → data sent. With no trigger condition the data goes out straight away.</div></div>
      <div class="arrow">→</div>
      <div class="stage mem"><div class="k">libsigrok → PulseView</div><div class="t">SR_DF_LOGIC → LogicSegment</div><div class="m">append_payload() runs synchronously in the read thread; decoders and views consume on the same thread; the whole capture stays in memory.</div></div>
    </div>
    <div class="callout red"><b>Why the 8 MiB slices are not optional:</b> the pre-trigger window can be as large as limit_samples × capture_ratio. Handing the whole window to the session at once stops the read thread from reading for as long as the host takes to store or filter it (0.7 s and more measured); the device buffer is 16 blocks, 16 × 16 KiB = <b>256 KiB</b> (full in ≈1.3 ms at 200 MB/s, ≈0.66 ms at 400 MB/s), fills up, stops sampling without a word and resets its pointers, and the second half of the capture is gone for good. The 8 MiB libusb ring on the host side (≈20 ms @400 MB/s) only buys about another 20 ms. Slices, with a drain in between, keep the read thread pulling from the device throughout.</div>
    <div class="callout"><b>The two clocks of the read thread:</b> <code>last_query_time</code> is reset only when query reports data; <code>last_read_time</code> only when read succeeds with length &gt; 0. Either one stalling for 500 ms means <code>link_dead</code>, which covers both a board that was unplugged (query keeps returning a stale count, read keeps failing) and a device that stopped sampling long ago while queries still succeed.</div>
  </section>

  <section id="stream">
    <h2>Order of the packets (no trigger / trigger / several frames)</h2>
    <ol class="seq">
      <li><b>After the start:</b> <code>SR_DF_HEADER</code> (end of acquisition_start) → with the trigger armed, the host waits for the hit and sends no LOGIC packets meanwhile.</li>
      <li><b>No trigger condition:</b> <code>SR_DF_FRAME_BEGIN</code> → <code>SR_DF_LOGIC</code>×N → <code>SR_DF_FRAME_END</code> when the frame is full → (another round if more frames follow) → finally <code>SR_DF_END</code>.</li>
      <li><b>With a trigger:</b> after the hit, <code>SR_DF_LOGIC</code> (pre-trigger window, ≤ pre-trigger depth, 8 MiB slices) → <code>SR_DF_TRIGGER</code> → <code>SR_DF_FRAME_BEGIN</code> → <code>SR_DF_LOGIC</code> (after the trigger point, including what the deferred queue hands over) → <code>SR_DF_FRAME_END</code> → … → <code>SR_DF_END</code>.</li>
      <li><b>Frame boundary:</b> <code>limit_samples</code> is samples per frame, <code>limit_frames</code> is the number of frames; samples left over in the same read block go through <code>goto check_trigger</code> and start the next frame inside the same buffer (<code>soft_trigger_logic_reset()</code> resets the trigger state).</li>
    </ol>
  </section>
</main>
<footer>Generated by doc/diagrams/build.mjs (seq.mjs = zero-dependency SVG sequence renderer, specs.en.mjs = the content). The text and the line numbers refer to the uncommitted work on top of workspace HEAD f965d46.</footer>
</body>
</html>
`;

  return html;
}