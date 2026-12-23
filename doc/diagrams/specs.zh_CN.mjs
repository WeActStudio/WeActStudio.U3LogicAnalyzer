// specs.zh_CN.mjs — 时序图内容，中文（依据当前工作区源码：libsigrok wch-ch32h417 / wch-ch32h417-libusb、soft-trigger.c、pulseview/pv/session.cpp、mainbar.cpp、doc/protocol.zh_CN.md）；与 specs.en.mjs 的步骤一一对应
export const library = {
  gui:  {name:'Qt GUI 主线程', sub:'MainBar · Session（Qt 事件循环）', color:'#6c5ce7'},
  samp: {name:'PulseView 采样线程', sub:'sample_thread_proc → sr_session_start() → sr_session_run()', color:'#0b7285'},
  drv:  {name:'驱动控制流（采样线程内）', sub:'ch32h417_libusb_acquisition_start / finish_acquisition', color:'#2f9e44'},
  rd:   {name:'驱动读线程 ch32h417-read', sub:'data_read_thread() · 1 MiB 读缓冲', color:'#e8590c'},
  usb:  {name:'USB 传输层', sub:'libusb 异步环 32×256 KiB ／ CH375 内核缓冲', color:'#862e9c'},
  dev:  {name:'CH32H417 固件', sub:'EP 0x01/0x81 命令 · EP 0x82 数据流', color:'#475569'},
  stl:  {name:'软触发逻辑 stl', sub:'soft_trigger_logic · 环形预触发缓冲', color:'#d6336c'},
  sink: {name:'会话 → PulseView', sub:'sr_session_send() → data_feed_in()', color:'#1971c2'},
};

const SRC = '依据：libsigrok/src/hardware/wch-ch32h417-libusb/{protocol.c,api.c,libusb_wrapper.c} · libsigrok/src/{session.c,soft-trigger.c} · pulseview/pv/session.cpp · mainbar.cpp · doc/protocol.zh_CN.md';

export const diagrams = [];

/* =====================================================================
 * 图 0 — 枚举 · 打开 · 配置
 * ===================================================================== */
diagrams.push({
  id: 'd0', file: '00-open-config', width: 1560,
  title: '图 0 · 采集之前：枚举 → 打开设备 → 配置项何时真正下发',
  subtitle: 'U3LogicAnalyzer · 逻辑分析模式 · 固件协议 v2 · 传输层 wch-ch32h417-libusb（Windows 默认后端 wch-ch32h417 流程相同，仅传输层换成 CH375WDM）',
  badge: '详细版 · 0/5',
  lanes: ['gui', 'drv', 'usb', 'dev'],
  footer: SRC,
  steps: [
    {p:'阶段 A 「扫描与打开」——机型识别、链路判定、按键基线', sub:'api.c: scan() / dev_open()'},
    {self:'drv', text:'scan(): libusb 枚举 VID 0x1A86 / PID 0x5537；按序列号前缀判机型（b5 = WeAct Studio Logic Analyzer V2）；生成 sdi，默认逻辑模式'},
    {m:'gui>drv', text:'用户选中设备并打开 → sr_dev_open(sdi) → dev_open()'},
    {m:'drv>usb', text:'ch32h417_libusb_open_device(index)；init_comm_params(): 先 flush 命令端点，再把四个超时统一设 500 ms（USB_TIMEOUT）'},
    {self:'drv', text:'g_usleep(50 ms) 等上电枚举稳定 → 读 18 字节设备描述符 → bcdUSB = descr[2] | descr[3]<<8'},
    {m:'usb>dev', text:'GET_DESCRIPTOR（设备描述符）'},
    {m:'dev>usb', text:'bcdUSB = 0x0300（超速）或 0x0200（高速）', dashed:true},
    {n:['drv','usb'], k:'b', text:[
      'bcdUSB ≥ 0x0300 → is_usb2 = FALSE → 采样率表 = USB 3.0 超速 25 档（索引 0x00 = 200 MHz … 0x18 = 4 MHz）；',
      'bcdUSB = 0x0200 → is_usb2 = TRUE → 8ch 表 8 档（40 MHz 起）/ 16ch 表 6 档（20 MHz 起）；cur_samplerate 默认取表首项。',
      '注意：采样率索引与链路模式、通道数绑定；USB 2.0 下用了超速表的索引，固件不会报错，只会得到错误的实际采样率。'
    ]},
    {m:'drv>usb', text:'0xA4 GET_LOGIC_PARAMS → 0xB4 [采样宽度, 分频索引, 按键计数]（固件 v1 仅回 2 字节 → key_available = FALSE）'},
    {self:'drv', text:'把读回的按键计数存入 key_seq = last_key_seq 作为基线（之后差值才算一次新按键）'},

    {p:'阶段 B 「配置项 config_set」——哪些只改内存，哪些立刻走 USB 命令', sub:'api.c: config_set()'},
    {n:['drv'], k:'y', text:[
      '只写入 devc（不发命令）：samplerate → cur_samplerate；channel count → sample_width（≤8ch: 0x08，>8ch: 0x10）；trigger、capture_ratio；',
      'filter widths（每通道毛刺滤波宽度，0 = 不过滤）、filter_output；key_stop_enabled。真正下发集中在 acquisition_start()（见图 1）。'
    ]},
    {m:'drv>usb', text:'阈值（voltage_threshold / buffer_threshold 二选一）→ 0xA1 SET_LOGIC_LEVEL · len=2 · [高字节, 低字节] 大端 16 位'},
    {m:'usb>dev', text:'bulk OUT EP 0x01 · 64 B'},
    {m:'dev>usb', text:'0xB1 应答（状态 0x00）', dashed:true},
    {n:['dev'], k:'y', text:[
      '编码由最高位区分：0x8000 | (V×10) 为直连模式（缓冲板输入 1.0–3.3 V，DAC = 4095 − 值×4095÷33）；',
      '最高位清 0 为分压模式查表参数 0–1024（引脚电平 0.8–2.3 V，越界钳位）。两者写同一个 DAC，同一次配置只能二选一。',
      '回读用 0xA5 → 0xB5，返回最近一次写入的原始 16 位值（大端拼装），未解码；上电默认分压 2.3 V 但回读为 0。'
    ]},
    {m:'drv>usb', text:'指示灯亮度（固件 ≥ v2）→ 0xAF SET_LED_BRIGHT · len=1 · 百分比 0–100 → 0xBF 应答'},
    {m:'drv>usb', text:'版本按需读取 → 0xAC GET_VERSION → 0xBC [软件版本, 引导版本]（版本号 ≥ 2 才提供按键计数与亮度）'},
    {frame:{kind:'opt', guard:'[设备处于 Stopped 空闲态 & 界面打开了“按键启动采集”]', steps:[
      {self:'gui', text:'QTimer 每 150 ms → config_get(KEY_PRESSED) → 0xA4 GET_LOGIC_PARAMS（超时临时 20 ms，读完还原 500 ms）'},
      {m:'gui>dev', text:'0xA4 命令：计数 ≠ last_key_seq → 判定按键按下 → Session::start_capture()（进入图 1）'},
      {n:['gui'], k:'r', text:['连续 3 次轮询失败 → 停止轮询并放弃；轮询只在空闲时进行，采集期间不读，避免把“结束采集的按键”误当成“开始下一轮”。']}
    ]}}
  ]
});

/* =====================================================================
 * 图 1 — 启动采集
 * ===================================================================== */
diagrams.push({
  id: 'd1', file: '01-startup', width: 1760,
  title: '图 1 · 启动采集：从点击「Start」到读线程就绪（acquisition_start 全流程）',
  subtitle: 'U3LogicAnalyzer / libsigrok 驱动 wch-ch32h417-libusb · 逻辑分析模式（ADC 模式把 0xA3/0xA0/0xA2 换成 0xA9/0xA6+0xA7/0xA8，数据走 EP 0x83）',
  badge: '详细版 · 1/5',
  lanes: ['gui', 'samp', 'drv', 'rd', 'usb', 'dev', 'sink'],
  footer: SRC,
  steps: [
    {p:'阶段 0 「用户点击 Start」——采样线程接管', sub:'pulseview/pv/session.cpp · libsigrok/src/session.c'},
    {m:'gui>samp', text:'点击 Start → Session::start_capture()'},
    {self:'samp', text:'stop_capture() 先停上一轮（若在跑）；校验 ≥ 1 个通道使能；清空旧分段与触发标记；apply_channel_filters()'},
    {self:'samp', text:'sampling_thread_ = std::thread(&Session::sample_thread_proc)　←　此后控制权在采样线程'},
    {self:'samp', text:'sample_thread_proc: read_config(SAMPLERATE)；清空信号数据；device_->start() → sigrok::Session::start()'},
    {m:'samp>drv', text:'sr_session_start()：sr_config_commit() 提交配置 → sr_dev_acquisition_start(sdi) → ch32h417_libusb_acquisition_start()'},
    {self:'drv', text:'复位：sent_samples=0 · num_frames=0 · frame_open=FALSE · acq_started=FALSE · link_stop_reason=NONE · link_rate=0'},

    {p:'阶段 1 「清场」——读空命令端点，先拆上传环，再确保设备空闲'},
    {m:'drv>usb', text:'flush_cmd_endpoint(): set_timeout_ex(1 ms ×4) → g_usleep(1 ms)'},
    {frame:{kind:'loop', guard:'最多 10 次，每次间隔 1 ms —— 把 EP 0x81 里上次会话残留的应答读空', steps:[
      {m:'drv>usb', text:'read_endpoint(EP 0x81, 32 B)（1 ms 短超时）'},
      {m:'usb>dev', text:'bulk IN EP 0x81'},
      {m:'dev>usb', text:'残留应答 → 丢弃并 warn；超时 / 0 字节 → 结束冲洗', dashed:true}
    ]}},
    {m:'drv>usb', text:'恢复 USB_TIMEOUT = 500 ms ×4 → g_usleep(1 ms)'},
    {m:'drv>usb', text:'set_buf_upload_ex(0, pipe 2) · set_buf_upload_ex(0, pipe 3)  —— 关掉上一次的上传环'},
    {n:['usb'], k:'b', text:['libusb：stream_stop() 取消 ring 里所有在途 bulk IN 并回收槽位；CH375：关闭内核缓冲上传。',
                             '先拆环再发命令，避免空闲设备上在途传输不停超时重发、把后面的命令堵在后面。']},
    {m:'drv>usb', text:'0xA3 STOP_LOGIC · len=0 · 64 B（预停止；此命令无应答，发完即返回）'},
    {m:'usb>dev', text:'bulk OUT EP 0x01 · 64 B　[ A3 00 00 … 00 ]'},
    {n:['dev'], k:'y', text:['设备空闲时 0xA3 无应答；若上一轮异常结束设备仍在上传，这一步把它拉回空闲。发送失败只记 warn 并继续。']},

    {p:'阶段 2 「下发采集参数」——0xA0：采样宽度 / 分频索引 / 按键停止使能', sub:'protocol.c: set_logic_params()'},
    {m:'drv>usb', text:'send_command(0xA0, len=3, [W, DIV, KEY])　→　64 字节定长包：cmd, len, data…, 补零'},
    {m:'usb>dev', text:'bulk OUT EP 0x01 · 64 B　[ A0 03 W DIV KEY 00 … ]'},
    {n:['usb','dev'], k:'y', text:[
      'W = 采样宽度：0x08 = 8 通道（1 B/采样，仅 bit0–7）；0x10 = 16 通道（2 B/采样，小端，低字节 CH0–7、高字节 CH8–15）。',
      'DIV = 分频索引：USB 3.0 共 25 档（0x00 = 200 MHz … 0x18 = 4 MHz）；USB 2.0 8ch 8 档 / 16ch 6 档（固件查表前统一加偏移 0x11 / 0x13）。',
      '越界索引固件静默回落到 4 MHz 且不报错 → 主机只能发送前自行在采样率表里查下标，查不到直接报 SR_ERR_ARG。',
      'KEY = 1：采集期间按下板载按键由设备侧直接停采；0：忽略按键（固件 v1 不读该字节）。'
    ]},
    {m:'dev>usb', text:'bulk IN EP 0x81 · 32 B → 0xB0 01 00 00 …（应答码 = 0xA0 | 0x10，状态 0x00 = 成功）', dashed:true},
    {m:'usb>drv', text:'receive_response(0xB0)：校验应答码与整包 32 B，状态非 0 视为失败', dashed:true},
    {n:['dev'], k:'b', text:['固件按 DIV 用 UHSIF_Clock_Set() 配置并行采集接口分频；应答收到后主机才继续（失败则 acquisition_start 返回错误）。']},

    {p:'阶段 3 「先挂上传环，再启动采样」——收在发之前，避免丢头部数据'},
    {m:'drv>usb', text:'set_buf_upload_ex(1, PIPE_LOGIC_DATA = 2, 1 MiB)  —— ring 升起'},
    {n:['usb'], k:'b', text:[
      'libusb 后端：stream_start() 在 EP 0x82 提交 32 个异步 bulk IN，每槽 256 KiB（16 × 16 KiB SuperSpeed burst）→ 8 MiB 在途；',
      '满速 400 MB/s 时 ≈ 20 ms 余量，每次完成回调立即 staged 并重新提交。CH375 后端：交给 CH375WDM.sys 的内核缓冲上传。'
    ]},
    {m:'drv>usb', text:'send_command(0xA2 START_LOGIC, len=0)　—— 无应答，发完即返回'},
    {m:'usb>dev', text:'bulk OUT EP 0x01 · 64 B　[ A2 00 00 … 00 ]'},
    {m:'dev>usb', text:'EP 0x82 开始连续 bulk IN：裸采样流（无帧头 / 无长度 / 无分隔符，块边界由内部缓冲决定）', dashed:true},
    {n:['usb','dev'], k:'g', text:['此刻读线程还没创建，但设备已经全速灌数据 —— ring 在后台接收并暂存，最多扛 8 MiB（约 20 ms）等待读线程起跑。']},

    {p:'阶段 4 「武装软触发 → 启动读线程 → 返回采样线程」'},
    {self:'drv', text:'filter_output 开启时 sr_logic_filter_reset()：新采集从自己的第 1 个采样重新学起（滤波状态不跨采集继承）'},
    {self:'drv', text:'soft_trigger_logic_new(pre = capture_ratio% × limit_samples)；set_deferred_send(TRUE)；若 filter_active && !filter_output → set_filter(stl)'},
    {self:'drv', text:'send_data_proc = la_send_data_proc；stop_sent = FALSE；clear_buf_upload(pipe 2) 丢弃启动前暂存；acq_aborted = FALSE'},
    {m:'drv>rd', text:'g_thread_new("ch32h417-read", data_read_thread)　→　读线程开始跑主循环（图 2）'},
    {self:'rd', text:'unitsize = 1 | 2；buffer = g_try_malloc(1 MiB)；read_thread_timer_begin()（Windows: timeBeginPeriod(1 ms)，让 g_usleep(1000) 真的是 1 ms）'},
    {m:'drv>sink', text:'std_session_send_df_header(sdi)　→　SR_DF_HEADER（数据流开始）'},
    {m:'drv>samp', text:'acq_started = TRUE；sr_session_source_add(fd=-1, 5 ms, acquisition_check_cb)　→　每 5 ms 检查 acq_aborted'},
    {m:'drv>samp', text:'返回 SR_OK', dashed:true},
    {self:'samp', text:'set_capture_state(Running | AwaitingTrigger)；device_->run() → sr_session_run() 阻塞在 GLib 主循环'},
    {n:['samp'], k:'b', text:['采样线程之后只做两件事：跑 GLib 主循环；每 5 ms 执行 acquisition_check_cb()，一旦 acq_aborted 就调用 sr_dev_acquisition_stop() 收尾。数据搬运全在读线程。']}
  ]
});
/* =====================================================================
 * 图 2 — 读线程主循环
 * ===================================================================== */
diagrams.push({
  id: 'd2', file: '02-read-loop', width: 1560,
  title: '图 2 · 读线程主循环：data_read_thread() 的一个轮询周期',
  subtitle: 'U3LogicAnalyzer / libsigrok 驱动 wch-ch32h417-libusb · 无触发或触发已命中时的稳态路径（未命中分支详见图 3）',
  badge: '详细版 · 2/5',
  lanes: ['rd', 'usb', 'dev', 'sink'],
  footer: SRC,
  steps: [
    {self:'rd', text:'进入线程时：pipe_num = 2；读取 filter_output；分配 1 MiB buffer；read_thread_timer_begin()'},
    {frame:{kind:'loop', guard:'while (!acquisition_aborted(devc))　—— 有新数据时约每 1 ms 转一圈，空闲时 g_usleep(1000)', steps:[
      {self:'rd', text:'① 统计窗口：距上次 ≥ 1 s → log_stream_stats()：交付速率、query/read/trigger/feed 各阶段耗时（每 MB，十进制）、feed 再由主机侧拆成 copy/filter/mipmap/notify/recv/other、两次读之间的最大间隔'},
      {m:'rd>usb', text:'② query_buf_upload_ex(pipe 2) → (transfer_count, total_len)'},
      {n:['usb'], k:'b', text:['libusb：只读 ring 的 pending_buffers / pending_bytes —— 完成回调已在 libusb 事件线程把数据 staged 进槽位，这里不 pump；',
                                'CH375：CH375QueryBufUpload 向内核驱动查询已完成缓冲的块数与总字节数。']},
      {alt:[
        {guard:'[查询失败]', steps:[
          {self:'rd', text:'(now − last_query_time) ≥ 500 ms → link_dead = TRUE; break；否则 g_usleep(1000) → continue'}
        ]},
        {guard:'[transfer_count == 0：没有新数据]', steps:[
          {self:'rd', text:'(now − last_query_time) ≥ 500 ms → link_dead = TRUE; break；否则 g_usleep(1000) → continue'}
        ]}
      ]},
      {self:'rd', text:'last_query_time = now（有新数据即重置“静默计时”）'},
      {m:'rd>usb', text:'③ read_endpoint(pipe 2, buffer, length = 1 MiB) → 实际 length'},
      {n:['usb'], k:'b', text:['libusb：一次取回一块已完成的 ring 缓冲（≤ 256 KiB）；CH375：单次最多 1 MiB。']},
      {alt:[
        {guard:'[read 失败]', steps:[
          {self:'rd', text:'(now − last_read_time) ≥ 500 ms → link_dead = TRUE; break；否则 g_usleep(1000) → continue'}
        ]},
        {guard:'[length == 0]', steps:[
          {self:'rd', text:'g_usleep(1000) → continue'}
        ]}
      ]},
      {self:'rd', text:'last_read_time = now；length > buffer_size 则截断；length −= length % unitsize；cur_sample_count = length / unitsize'},
      {note:['rd'], k:'y', text:['尾部不足一个采样的字节直接丢弃：否则其后所有采样都会错位（unitsize = 1 B @8ch，2 B @16ch）。']},
      {frame:{kind:'opt', guard:'[filter_active && filter_output：会话要的是滤波后的采样]', steps:[
        {self:'rd', text:'sr_logic_filter_transform(buffer → filter_buf, cur_sample_count)：整个采集从此运行在“滤波后域”，触发与预触发也在同一域'},
        {note:['rd'], k:'y', text:['滤波输出比输入滞后 lag 个采样（lag = 最宽滤波宽度）：流开头少 lag 个、结尾少 lag 个，是固定一处而不是每包丢。']}
      ]}},
      {self:'rd', text:'④ g_mutex_lock(&devc->mutex) → check_trigger:'},
      {alt:[
        {guard:'[trigger_fired == TRUE：本次采集没有触发条件，或触发已经命中]', steps:[
          {frame:{kind:'opt', guard:'[!frame_open]', steps:[
            {m:'rd>sink', text:'std_session_send_df_frame_begin() → SR_DF_FRAME_BEGIN'}
          ]}},
          {m:'rd>sink', text:'la_send_data_proc() → sr_session_send(SR_DF_LOGIC, n × unitsize)　—— n 受 limit_samples 截断'},
          {self:'sink', text:'Session::data_feed_in() → feed_in_logic() → LogicSegment::append_payload()　（读线程内同步执行，计入 feed 耗时）'},
          {self:'rd', text:'sent_samples += n；processed_samples += n'}
        ]},
        {guard:'[尚未命中触发]', steps:[
          {self:'rd', text:'soft_trigger_logic_check(stl, work + processed, len, &pre_trigger_samples) → offset　（详见图 3）'}
        ]}
      ]},
      {self:'rd', text:'⑤ g_mutex_unlock；frame_ended = limit_samples && sent_samples ≥ limit_samples；final_frame = limit_frames && num_frames ≥ limit_frames − 1'},
      {frame:{kind:'opt', guard:'[frame_ended：这一帧采满]', steps:[
        {self:'rd', text:'num_frames++；sent_samples = 0；trigger_fired = FALSE；std_session_send_df_frame_end() → SR_DF_FRAME_END；frame_open = FALSE'},
        {frame:{kind:'opt', guard:'[!final_frame 且本缓冲还有剩余采样]', steps:[
          {self:'rd', text:'soft_trigger_logic_reset(stl) → goto check_trigger：同一块数据里继续找下一帧的触发；无触发条件时直接新开一帧'}
        ]}},
        {frame:{kind:'opt', guard:'[final_frame：帧数也达标 → 自动结束（详见图 4 路径 A）]', steps:[
          {m:'rd>usb', text:'send_stop_command_once() → 0xA3 STOP_LOGIC'},
          {self:'rd', text:'acq_aborted = TRUE；释放 buffer / filter_buf；read_thread_timer_end()；线程 return'}
        ]}}
      ]}}
    ]}},
    {note:['rd','sink'], k:'r', text:['PulseView 侧：feed_in_logic 每隔 MemoryCheckInterval 个包查一次可用内存；低于阈值 → out_of_memory_ = TRUE → memory_exhausted → 界面停止采集（图 4 路径 B）。',
                                        '解码器（libsigrokdecode）与波形视图都挂在 data_received() 之后，同样在读线程里执行 —— 所以客户端的处理速度直接计入驱动测得的最坏读间隔。']}
  ]
});

/* =====================================================================
 * 图 3 — 软触发 + 预触发分片冲洗
 * ===================================================================== */
diagrams.push({
  id: 'd3', file: '03-trigger', width: 1680,
  title: '图 3 · 软触发命中与预触发窗口分片冲洗（固件没有硬件触发，判定全在主机）',
  subtitle: 'U3LogicAnalyzer / libsigrok · soft_trigger_logic_check() + data_read_thread() 的 else 分支 · 读线程持有 devc->mutex',
  badge: '详细版 · 3/5',
  lanes: ['rd', 'stl', 'usb', 'dev', 'sink'],
  footer: SRC,
  steps: [
    {m:'rd>stl', text:'soft_trigger_logic_check(stl, work + processed_samples × unitsize, len − …, &pre_trigger_samples)'},
    {self:'stl', text:'samples_until_armed > 0？先只填空预触发环形缓冲（pre_trigger_append），并用最后吞掉的采样更新边沿参考 prev_sample'},
    {note:['stl'], k:'b', text:['构造时 arm_when_full = FALSE → 从第 1 个采样起就允许匹配；预触发窗没满就命中同样接受，窗口按实际已收到的数据计。']},
    {self:'stl', text:'匹配扫描：AVX2 → SSE2 → 标量（运行时分派）；每个采样做若干位掩码测试（相等 / 边沿 / 上升 / 下降）+ 多级触发状态机 → 首个命中的下标 offset'},
    {note:['stl'], k:'y', text:['毛刺滤波（非 filter_output 模式时）：先在软触发内部对缓冲做一遍 sr_logic_filter_transform，再在滤波后样本上匹配，并按 lag 把输出下标平移回原始位置。',
                               '多级触发无法回卷滤波状态 → 该场景触发退化为按原始信号判定（只记一条 warn），会话数据仍按需滤波。']},
    {alt:[
      {guard:'[offset == −1：本块内没有命中]', steps:[
        {m:'stl>rd', text:'返回 −1', dashed:true},
        {self:'rd', text:'本块不送会话；预触发窗已随本块更新 → 解锁 → 检查采样上限 → 读下一块'}
      ]},
      {guard:'[offset ≥ 0：命中]', steps:[
        {m:'stl>rd', text:'返回 offset；预触发窗里已有 pre_trigger_fill 字节待送', dashed:true},
        {frame:{kind:'loop', guard:'while (soft_trigger_logic_pre_trigger_pending(stl) > 0)　—— 预触发窗口按 8 MiB 切片冲洗', steps:[
          {m:'rd>sink', text:'soft_trigger_logic_send_pre_trigger(stl, 8 MiB) → SR_DF_LOGIC 切片（每片 ≤ 8 MiB，按整采样切齐）'},
          {m:'rd>usb', text:'drain_device_into_queue()：只要 query 显示有数据 → read_endpoint →（可选滤波）→ push 进 deferred 队列（不送会话）'},
          {note:['usb','dev'], k:'r', w: 720, text:[
            '冲洗期间设备仍在全速上行：整窗一次性送会话时实测阻塞可达 0.7 s 以上，而设备侧 16 块缓冲只有 16 × 16 KiB = 256 KiB（200 MB/s 下 ≈1.3 ms、400 MB/s 下 ≈0.66 ms）——瞬间写满，固件静默停采并复位指针 → 后半段丢失。',
            '固件：两条 UHSIF 线各 8 块 × 16 KiB（DEF_BUFF_SIZE = 16384；USBSS_EP2_Tx_Th0_Buf / Th1_Buf 各 128 KiB）；usb_endp2uhsif_total ≥ 16 即进入 LOGIC_ADC_RAMOVER_Process()：关 UHSIF、复位指针，不发通知。',
            '因此每送出一片 8 MiB 就回头把设备侧数据读进 deferred 队列：既不阻塞设备，也不丢数据。']}
        ]}},
        {m:'rd>sink', text:'std_session_send_df_trigger() → SR_DF_TRIGGER（触发标记在预触发窗之后发出）'},
        {self:'rd', text:'last_query_time = last_read_time = now（冲洗期间没读设备，静默计时从此刻重新起算）'},
        {m:'rd>sink', text:'SR_DF_FRAME_BEGIN；frame_open = TRUE；sent_samples += pre_trigger_samples'},
        {m:'rd>sink', text:'本块从 trigger_offset 起的采样 → SR_DF_LOGIC（按 limit_samples 截断）；sent_samples += n；processed_samples += offset + n'},
        {frame:{kind:'loop', guard:'deferred 队列非空 —— 把冲洗期间读到的数据按序补送出去', steps:[
          {m:'rd>sink', text:'弹出一块 → SR_DF_LOGIC（受 limit_samples 截断；已满则丢弃余下队列）'},
          {frame:{kind:'opt', guard:'[累计送出 ≥ 8 MiB]', steps:[
            {m:'rd>usb', text:'drain_device_into_queue() 再补充 deferred 队列'}
          ]}}
        ]}},
        {self:'rd', text:'trigger_fired = TRUE —— 之后的缓冲走“已命中”分支，直接 la_send_data_proc() 送会话'},
        {note:['rd','sink'], k:'g', text:['送出的顺序严格为：预触发窗（≤ 预触发深度）→ SR_DF_TRIGGER → 触发点之后的数据；触发点右侧仍有完整数据。',
                                          'pre_trigger_samples = capture_ratio% × limit_samples；预触发是主机保留命中点之前的数据，不是设备缓存。']}
      ]}
    ]}
  ]
});
/* =====================================================================
 * 图 4 — 结束采集的四条路径
 * ===================================================================== */
diagrams.push({
  id: 'd4', file: '04-stop-paths', width: 1760,
  title: '图 4 · 结束采集的四条路径：采满自动停 / 用户点 Stop / 500 ms 静默 / 内存不足',
  subtitle: 'U3LogicAnalyzer / libsigrok 驱动 wch-ch32h417-libusb · 所有路径最终汇入 finish_acquisition()：0xA3 只发一次 → join 读线程 → SR_DF_END → 拆上传环',
  badge: '详细版 · 4/5',
  lanes: ['gui', 'samp', 'drv', 'rd', 'usb', 'dev'],
  footer: SRC,
  steps: [
    {p:'路径 A 「采满」——达到 limit_samples / limit_frames，读线程自己收尾（自动结束）', sub:'protocol.c: data_read_thread() 尾部 → finish_acquisition()'},
    {m:'rd>usb', text:'send_stop_command_once() → 0xA3 STOP_LOGIC（本次会话唯一一次停止）'},
    {m:'usb>dev', text:'bulk OUT EP 0x01 · 64 B　[ A3 00 00 … 00 ]（无应答）'},
    {m:'dev>usb', text:'停止 EP 0x82 上行；固件同时清空并行采集接口缓冲', dashed:true},
    {m:'rd>usb', text:'clear_buf_upload(pipe 2)：丢弃 ring / 驱动里已暂存但未读的数据'},
    {self:'rd', text:'acq_aborted = TRUE；g_free(buffer)、g_free(filter_buf)；read_thread_timer_end()（还原定时器精度）；线程 return'},
    {m:'samp>drv', text:'5 ms 定时器 acquisition_check_cb()：读到 acq_aborted == TRUE → sr_dev_acquisition_stop(sdi) → dev_acquisition_stop() → ch32h417_libusb_acquisition_stop()'},
    {self:'drv', text:'finish_acquisition() ① send_stop_command_once()：stop_sent 已为 TRUE → 不重复发 0xA3（协议要求一次会话只发一次）'},
    {self:'drv', text:'② sr_session_source_remove(定时器)　③ g_thread_join(read_thread) 等读线程真正退出'},
    {m:'drv>samp', text:'④ std_session_send_df_end() → SR_DF_END（经数据回调送达会话：running = FALSE → g_main_loop_quit）'},
    {m:'drv>usb', text:'⑤ stop_upload_ring(): set_buf_upload_ex(0, pipe 2) 拆除上传环；soft_trigger_logic_free(stl)'},
    {self:'samp', text:'device_->run() 返回 → set_capture_state(Stopped) → data_held_ = TRUE, data_saved_ = FALSE → free_unused_memory()'},
    {frame:{kind:'opt', guard:'[“重复采集”已勾选，且不是因链路停止而结束]', steps:[
      {self:'samp', text:'on_notify_acq_done() → sampling_thread_.join() → start_capture() 再跑一轮（回到图 1）'}
    ]}},

    {p:'路径 B 「用户点 Stop」——GUI 线程发起，finish_acquisition() 在采样线程的 GLib 主循环里执行', sub:'session.cpp: stop_capture() · libsigrok/src/session.c: sr_session_stop()'},
    {m:'gui>samp', text:'Session::stop_capture() → device_->stop() → sr_session_stop() → g_main_context_invoke(session_stop_sync)'},
    {self:'samp', text:'session_stop_sync(): sr_dev_acquisition_stop(sdi) → finish_acquisition()'},
    {frame:{kind:'opt', guard:'[读线程还没发过 0xA3]', steps:[
      {m:'drv>usb', text:'send_stop_command_once() → 0xA3 STOP_LOGIC'},
      {m:'usb>dev', text:'bulk OUT EP 0x01 · 64 B'}
    ]}},
    {self:'drv', text:'同路径 A 的 ②–⑤：remove 定时器 → join 读线程 → SR_DF_END → 拆上传环 → 释放触发逻辑'},
    {m:'gui>samp', text:'sampling_thread_.join()：等采样线程随主循环退出后返回 → 按钮复位为 Start（capture_state = Stopped）'},

    {p:'路径 C 「500 ms 没读到数据」——板载按键停止 / 采样率超出链路承载 / 板子被拔', sub:'读线程 link_dead 分支'},
    {self:'rd', text:'query 失败、transfer_count == 0 或 read 失败，持续 ≥ 500 ms → link_dead = TRUE，跳出主循环'},
    {m:'rd>usb', text:'key_seq_changed()：超时临时改 20 ms → 0xA4 GET_LOGIC_PARAMS → 0xB4 [宽度, 分频, 按键计数] → 还原 500 ms'},
    {alt:[
      {guard:'[按键计数 ≠ last_key_seq]', steps:[
        {self:'rd', text:'link_stop_reason = LINK_STOP_NONE —— 认定是板载按键停止（不报链路问题，不误导用户去降采样率）'}
      ]},
      {guard:'[计数没变 / 固件不支持按键计数]', steps:[
        {self:'rd', text:'link_stop_reason = LINK_STOP_NO_DATA —— 链路带不动该采样率，或设备已掉线'}
      ]}
    ]},
    {m:'rd>usb', text:'send_stop_command_once() → 0xA3；clear_buf_upload(pipe 2)'},
    {self:'rd', text:'link_rate = 已收字节 / 耗时；stat_rate = link_rate；stat_need = samplerate × unitsize；写 info 日志；acq_aborted = TRUE；return'},
    {self:'samp', text:'5 ms 定时器 → finish_acquisition()（同路径 A 收尾）'},
    {self:'gui', text:'report_link_stop_reason()：界面提示链路停止原因，并清掉“重复采集”标志'},
    {note:['usb','dev'], k:'y', w: 620, text:['若 0xA0 的第 3 字节 KEY = 1：采集期间按下板载按键由设备侧直接停止采集，主机只会看到数据停止（无任何通知）→ 走本路径，再靠 0xA4 的按键计数区分原因。',
                                      '设备侧缓冲共 16 块 × 16 KiB = 256 KiB（200 MB/s 下 ≈1.3 ms、400 MB/s 下 ≈0.66 ms 就会写满）：主机停止取数导致写满时，固件同样静默停采并复位内部指针 —— 这也是必须保留 500 ms 无数据判定的原因。']},

    {p:'路径 D 「内存不足」——PulseView 主动停止', sub:'pulseview/pv/session.cpp: feed_in_logic()'},
    {self:'rd', text:'PulseView Session::feed_in_logic()（在读线程内执行）：每 MemoryCheckInterval 个逻辑包检查一次可用内存；低于 MemoryStopThreshold → out_of_memory_ = TRUE → 发 memory_exhausted 信号 → 界面走路径 B 停止'},
    {note:['rd'], k:'b', w: 620, text:['会话与解码器都在 sr_session_send() 内同步消费数据；任何一处变慢都会拉长两次 read_endpoint 的间隔 —— 驱动每秒统计的最大读间隔就是用来暴露这类停顿的。']}
  ]
});