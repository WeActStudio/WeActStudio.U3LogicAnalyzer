// text.zh_CN.mjs — Chinese HTML page for doc/diagrams/zh_CN/acquisition-sequence.html.
// page(info) receives the manifest entries written by build.mjs: { id, file, width, height, title }.

export function page(info) {
const leads = {
  d0: '打开设备时主机判定了什么（机型、USB 链路、按键基线），以及每个配置项的下发时机 —— 采样率、通道数、滤波、触发都只写进 devc 内存；阈值 0xA1、LED 亮度 0xAF、版本 0xAC、按键轮询 0xA4 才真正走 EP 0x01/0x81。',
  d1: '一次逻辑采集真正下发给设备的只有三条命令：0xA3（预停止，无应答）→ 0xA0（采样宽度 / 分频索引 / 按键停止使能，等 0xB0）→ 0xA2（启动，无应答）。重点在顺序：读空命令端点 → 拆旧上传环 → 0xA3 → 0xA0 → 挂上传环 → 0xA2 → 武装触发 → 起读线程 → SR_DF_HEADER → 挂 5 ms 定时器。',
  d2: '读线程每一圈做什么：每秒打一次统计 → query 看有没有数据（没有就 1 ms 后再看，累计 500 ms 判链路死）→ read 一块（libusb ≤ 256 KiB，CH375 ≤ 1 MiB）→ 对齐整采样 →（可选）滤波 → 加锁 → 送会话或查触发 → 解锁 → 判断采样上限 / 帧上限。',
  d3: '固件没有硬件触发：0xA2 之后设备只管连续采样上传，命中判定、预触发窗口、帧切分全在主机。命中的难点是预触发窗口的交付：整窗一次送会话会阻塞读数导致设备 16 块（256 KiB）缓冲写满静默停采，所以按 8 MiB 分片，并在片与片之间把设备数据读进 deferred 队列。',
  d4: '四条结束路径：A 采满自动停（读线程自己发 0xA3 并退出，5 ms 定时器把它交给 finish_acquisition）；B 用户点 Stop（GUI 线程把 session_stop_sync 投递到采样线程的 GLib 主循环）；C 500 ms 没数据（先 0xA4 查按键计数区分“按键停”与“链路带不动”）；D PulseView 内存不足。四条最终都汇入 finish_acquisition()：0xA3 只发一次 → join 读线程 → SR_DF_END → 拆上传环。',
};

const navShort = ['图 0 打开与配置', '图 1 启动采集', '图 2 读线程主循环', '图 3 软触发与预触发', '图 4 结束路径'];

const nav = info.map((i, k) => `<a href="#${i.id}">${navShort[k]}</a>`).join('\n      ') +
  '\n      <a href="#params">关键时间常数与缓冲</a>\n      <a href="#pipeline">数据通路与水位</a>\n      <a href="#stream">数据包顺序</a>';

const secs = info.map((i) => `  <section id="${i.id}">
    <h2>${navShort[info.indexOf(i)]}</h2>
    <p class="lead">${leads[i.id]}</p>
    <div class="figwrap"><img src="${i.file}" width="${i.width}" height="${i.height}" alt="${i.title}"></div>
  </section>`).join('\n');

const html = `<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>U3LogicAnalyzer 采集时序图 · 详细版</title>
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
  <h1>U3LogicAnalyzer 采集时序图 · 详细版</h1>
  <p>WeAct Studio CH32H417 逻辑分析仪上位机（PulseView + libsigrok，驱动 <code>wch-ch32h417-libusb</code> / <code>wch-ch32h417</code>）从点击 Start 到 SR_DF_END 的完整调用时序：线程、USB 命令与应答、缓冲水位、软触发与四条结束路径。内容依据当前工作区源码（HEAD f965d46 + 未提交改动）与 doc/protocol.zh_CN.md 逐行核对。</p>
  <div class="chips">
    <span class="chip">USB 3.0：25 档 200 MHz … 4 MHz</span>
    <span class="chip">USB 2.0：8ch 8 档 / 16ch 6 档</span>
    <span class="chip">命令包 64 B OUT / 32 B IN（EP 0x01/0x81）</span>
    <span class="chip">数据流 EP 0x82（逻辑）· EP 0x83（ADC）</span>
    <span class="chip">读线程 1 ms 节拍 · 500 ms 静默判定</span>
    <span class="chip">libusb ring 32 × 256 KiB = 8 MiB</span>
    <span class="chip">设备缓冲 16 × 16 KiB = 256 KiB</span>
    <span class="chip">预触发冲洗片 8 MiB</span>
    <span class="chip">5 ms 看门狗定时器</span>
  </div>
</header>
<nav>
      ${nav}
</nav>
<main>
  <section id="howto">
    <h2>怎么读这张图</h2>
    <div class="legend">
      <span><b>①–㊿ 编号</b>：按时间先后编号；编号徽章颜色 = 发出方的泳道颜色</span>
      <span><b>实线箭头 ──▶</b>：调用 / 命令 / 发数据</span>
      <span><b>虚线箭头 ┄┄▶</b>：返回 / 应答 / 固件上行</span>
      <span><b>自环</b>：同一线程内的动作（含新线程的起跑点）</span>
      <span><b>灰色带</b>：阶段分隔；右上角是主要源码位置</span>
      <span><b>LOOP / ALT / OPT 框</b>：循环 / 多分支 / 可选片段</span>
    </div>
    <div class="legend" style="margin-top:6px">
      <span><span class="sw" style="background:#fff8e1;border:1px solid #e9b949"></span><b>黄色注记</b>：协议规则 / 编码细节</span>
      <span><span class="sw" style="background:#eef6ff;border:1px solid #93c5fd"></span><b>蓝色注记</b>：传输层与实现细节</span>
      <span><span class="sw" style="background:#ecfdf3;border:1px solid #86efac"></span><b>绿色注记</b>：顺序保证</span>
      <span><span class="sw" style="background:#fff0f0;border:1px solid #fca5a5"></span><b>红色注记</b>：约束与风险（缓冲写满、静默停采）</span>
    </div>
    <div class="callout blue" style="margin-top:14px">
      <b>两种后端、同一套协议。</b> 所有时序在 <code>wch-ch32h417</code>（Windows 默认，CH375WDM.sys 内核缓冲上传）与 <code>wch-ch32h417-libusb</code>（libusb 用户态异步环）上完全一致，唯一差别在“USB 传输层”泳道里缓冲上传由谁实现：内核驱动（单次最多 1 MiB）或 32 × 256 KiB 的异步 bulk IN 环。图中以 libusb 后端为主线，并在注记里给出 CH375 的对应行为。
    </div>
  </section>

${secs}

  <section id="params">
    <h2>关键时间常数与缓冲（一表速查）</h2>
    <table>
      <thead><tr><th>项目</th><th>值</th><th>说明 / 出处</th></tr></thead>
      <tbody>
        <tr><td>命令超时 <code>USB_TIMEOUT</code></td><td>500 ms（四个超时统一）</td><td><code>protocol.h</code>；读空命令端点时临时改成 1 ms，按键轮询时临时改成 20 ms</td></tr>
        <tr><td>命令包 / 应答包</td><td>OUT 64 B 定长（<code>[cmd][len][data…补零]</code>）· IN 32 B 定长（<code>[cmd|0x10][len=1+载荷][status][载荷]</code>）</td><td><code>doc/protocol.zh_CN.md §2</code>；命令包必须写满 64 B，应答必须整包读取</td></tr>
        <tr><td>无应答命令</td><td>0xA2 启动 · 0xA3 停止 · 0xA8 启动模拟 · 0xA9 停止模拟 · 0xAE 进 IAP</td><td>发完即返回，不得等待应答</td></tr>
        <tr><td>轮询睡眠</td><td><code>g_usleep(1000)</code> ≈ 1 ms</td><td>Windows 默认 15.6 ms 节拍会让 sleep(1) 变成 7–14 ms；<code>read_thread_timer_begin()</code> 用 <code>timeBeginPeriod(1 ms)</code> 修正</td></tr>
        <tr><td>无数据判定</td><td>500 ms（query 连续为空 / 查询失败 / read 失败）</td><td>读线程 <code>no_data_timeout_ms</code>；设备侧缓冲写满或按键停采都表现为“数据不再到达”</td></tr>
        <tr><td>读线程缓冲 <code>buffer_size</code></td><td>1 MiB（<code>BUFFER_UPLOAD_SIZE</code>）</td><td>单次 <code>read_endpoint()</code> 的上限；<code>filter_output</code> 时另有同样大小的 <code>filter_buf</code></td></tr>
        <tr><td>libusb 上传环</td><td>32 槽 × 256 KiB（16 × 16 KiB burst）= <b>8 MiB 在途</b></td><td>满速超速链路 400 MB/s 时 ≈ 20 ms 余量；每次完成立即重新提交</td></tr>
        <tr><td>CH375 内核缓冲</td><td>transfer size 1 MiB</td><td><code>ch375_set_buf_upload_ex()</code>；<code>query</code> 返回已完成块数与总字节数</td></tr>
        <tr><td>设备侧缓冲</td><td>16 块 × 16 KiB = <b>256 KiB</b>（≈1.3 ms @200 MB/s，≈0.66 ms @400 MB/s）</td><td>两条 UHSIF 线各 8 块（<code>DEF_BUFF_SIZE 16384</code>），占用 <code>USBSS_EP2_Tx_Th0_Buf / Th1_Buf</code>（各 128 KiB）；<code>usb_endp2uhsif_total ≥ 16</code> → <code>LOGIC_ADC_RAMOVER_Process()</code> 停采并复位指针，不发通知</td></tr>
        <tr><td>预触发冲洗片 <code>flush_slice</code></td><td>8 MiB</td><td>每送出一片就 <code>drain_device_into_queue()</code> 把设备数据读进 deferred 队列</td></tr>
        <tr><td>看门狗定时器</td><td>5 ms（<code>sr_session_source_add(…, 5, acquisition_check_cb)</code>）</td><td>在采样线程的 GLib 主循环里检查 <code>acq_aborted</code>，为真则调用 <code>sr_dev_acquisition_stop()</code></td></tr>
        <tr><td>按键轮询</td><td>QTimer 150 ms；命令超时 20 ms；连续失败 3 次放弃</td><td><code>mainbar.hpp: KeyPollIntervalMs</code>、<code>KEY_POLL_TIMEOUT_MS</code>；只在 <code>Stopped</code> 空闲态进行</td></tr>
        <tr><td>阈值编码</td><td>直连：<code>0x8000 | V×10</code>（10–33 → 1.0–3.3 V）；分压：查表参数 0–1024（0.8–2.3 V）</td><td><code>0xA1</code> 两字节大端；同一次配置只能二选一；回读 <code>0xA5 → 0xB5</code> 原样返回</td></tr>
        <tr><td>采样率表</td><td>USB3 25 档 200→4 MHz；USB2 8ch 8 档 40→4 MHz；16ch 6 档 20→4 MHz；ADC 5 档 20/16/13.33/11.43/10 MHz</td><td>索引越界固件静默回落到 4 MHz（USB2 固件加偏移 0x11 / 0x13；ADC 起点 +3）</td></tr>
      </tbody>
    </table>
  </section>

  <section id="pipeline">
    <h2>数据通路与缓冲水位（逻辑模式，USB 3.0 满配为例）</h2>
    <div class="pipe">
      <div class="stage dev"><div class="k">前端 · 设备</div><div class="t">并行采集 + 打包</div><div class="m">200 MHz × 16 ch = 2 B/采样 → <b>400 MB/s</b>；8 ch 时 1 B/采样、200 MB/s。采样宽度由主机 0xA0 指定，固件不重排。</div></div>
      <div class="arrow">→</div>
      <div class="stage dev"><div class="k">设备缓冲</div><div class="t">16 块 × 16 KiB = 256 KiB</div><div class="m">≈1.3 ms @200 MB/s（400 MB/s 时 ≈0.66 ms）。写满 → 静默停采 + 复位指针（无通知）。靠主机 500 ms 静默判定发现。</div></div>
      <div class="arrow">→</div>
      <div class="stage ring"><div class="k">USB 3.0 SuperSpeed Bulk IN</div><div class="t">EP 0x82</div><div class="m">wMaxPacketSize 1024 × 16 burst = 16 KiB/burst。<br>USB 2.0 高速：512 B 包、512 MB/s 理论以下。</div></div>
      <div class="arrow">→</div>
      <div class="stage ring"><div class="k">libusb 异步环</div><div class="t">32 × 256 KiB = 8 MiB</div><div class="m">≈ 20 ms @ 400 MB/s。回调每次 staged 完立即重新提交。<br>CH375 后端对应：内核缓冲上传（1 MiB/次）。</div></div>
      <div class="arrow">→</div>
      <div class="stage hot"><div class="k">读线程 ch32h417-read</div><div class="t">每 ~1 ms 查询 → 读 1 块</div><div class="m">query 为 0 → sleep 1 ms 重试；累计 500 ms 无数据 → link_dead。<br>读回 ≤256 KiB（CH375 ≤1 MiB）后对齐整采样。</div></div>
      <div class="arrow">→</div>
      <div class="stage"><div class="k">可选 · 毛刺滤波</div><div class="t">filter_output</div><div class="m">会话要滤波后采样时整条链进入“滤波后域”，滞后 lag 个采样；否则只在软触发内部过滤。</div></div>
      <div class="arrow">→</div>
      <div class="stage hot"><div class="k">触发判定</div><div class="t">软触发 SIMD 扫描</div><div class="m">未命中：填预触发环；命中：8 MiB 分片冲洗 → 触发标记 → 送数据。无触发条件则直接送。</div></div>
      <div class="arrow">→</div>
      <div class="stage mem"><div class="k">libsigrok → PulseView</div><div class="t">SR_DF_LOGIC → LogicSegment</div><div class="m">在读线程内同步 append_payload()，解码器/视图同线程消费；整个捕获驻留内存。</div></div>
    </div>
    <div class="callout red"><b>为什么 8 MiB 分片是硬要求：</b> 预触发窗口最大可达 limit_samples × capture_ratio。整窗一次性交给会话时，读线程在主机存储/显示滤波数据期间停止读设备（实测 0.7 s 以上）；而设备侧 16 块缓冲只有 16 × 16 KiB = <b>256 KiB</b>（200 MB/s 下 ≈1.3 ms、400 MB/s 下 ≈0.66 ms 就写满），写满即静默停采、复位指针，后半段数据永久丢失。主机侧 libusb 环 8 MiB（≈20 ms @400 MB/s）也只能再兜 ~20 ms。分片 + 片间 drain 让设备缓冲始终有读线程在抽。</div>
    <div class="callout"><b>读线程的两个时钟：</b> <code>last_query_time</code> 只在 query 报告有数据时重置；<code>last_read_time</code> 只在 read 成功且 length &gt; 0 时重置。任何一路连续 500 ms 没有进展都判 <code>link_dead</code> —— 这样既覆盖“板子被拔”（query 返回陈旧计数、read 一直失败），也覆盖“查询成功但设备早已停采”。</div>
  </section>

  <section id="stream">
    <h2>数据流包顺序（无触发 / 有触发 / 多帧）</h2>
    <ol class="seq">
      <li><b>启动后：</b> <code>SR_DF_HEADER</code>（acquisition_start 末尾）→ 触发已武装时等待命中，期间不送任何 LOGIC 包。</li>
      <li><b>无触发条件：</b> <code>SR_DF_FRAME_BEGIN</code> → <code>SR_DF_LOGIC</code>×N → 采满时 <code>SR_DF_FRAME_END</code> → （继续下一帧则再来一轮）→ 最终 <code>SR_DF_END</code>。</li>
      <li><b>有触发：</b> 命中后 <code>SR_DF_LOGIC</code>（预触发窗，≤ 预触发深度，8 MiB 分片）→ <code>SR_DF_TRIGGER</code> → <code>SR_DF_FRAME_BEGIN</code> → <code>SR_DF_LOGIC</code>（触发点之后，含 deferred 补送）→ <code>SR_DF_FRAME_END</code> → … → <code>SR_DF_END</code>。</li>
      <li><b>帧边界：</b> <code>limit_samples</code> 是每帧采样数，<code>limit_frames</code> 是帧数；同一读块里多出来的采样在同一缓冲内 <code>goto check_trigger</code> 继续切下一帧（<code>soft_trigger_logic_reset()</code> 重置触发状态）。</li>
    </ol>
  </section>
</main>
<footer>由 doc/diagrams/build.mjs 生成（seq.mjs = 零依赖 SVG 时序图渲染器，specs.zh_CN.mjs = 内容）。文字与代码行号对应工作区 HEAD f965d46 之上的未提交改动。</footer>
</body>
</html>
`

  return html;
}
