# U3LogicAnalyzer 采集时序图（详细版）

[English](acquisition-sequence.md) · [返回 README](../README_zh_CN.md)

本文用 UML 风格的时序图描述 U3LogicAnalyzer（PulseView + libsigrok）**一次逻辑采集从点击 Start 到 `SR_DF_END` 的完整时序**：涉及哪些线程、每条 USB 命令与应答、数据在各级缓冲里如何流动、软触发与预触发怎样工作，以及四条结束路径。

- 可横向滚动、带目录的完整版：[diagrams/zh_CN/acquisition-sequence.html](diagrams/zh_CN/acquisition-sequence.html)（浏览器直接打开）
- 源码：`doc/diagrams/{seq.mjs,specs.zh_CN.mjs,text.zh_CN.mjs,build.mjs}`，`node doc/diagrams/build.mjs` 重新生成 SVG / HTML，`node doc/diagrams/png.mjs` 重新生成 PNG（需要 Edge 或 Chrome）
- 依据：当前工作区源码（`libsigrok/src/hardware/wch-ch32h417-libusb/*`、`libsigrok/src/soft-trigger.c`、`libsigrok/src/session.c`、`pulseview/pv/{session.cpp,toolbars/mainbar.cpp,devices/device.cpp}`）与 [protocol.zh_CN.md](protocol.zh_CN.md)。固件协议版本 v2。

> 约定：对象生命线自左向右为 `Qt GUI 主线程 → PulseView 采样线程 → 驱动控制流 → 驱动读线程 ch32h417-read → USB 传输层 → CH32H417 固件 → 会话/PulseView`。实线箭头 = 调用/命令/发数据，虚线箭头 = 返回/应答/固件上行，自环 = 同一线程内的动作。图中编号在每张图内从 1 递增。

## 0. 总览（简版，Mermaid）

```mermaid
sequenceDiagram
    autonumber
    participant GUI as Qt GUI 主线程
    participant SAMP as 采样线程 sample_thread_proc
    participant DRV as 驱动 acquisition_start/finish
    participant RD as 读线程 ch32h417-read
    participant USB as USB 传输层 (libusb ring / CH375)
    participant DEV as CH32H417 固件
    participant PV as 会话 -> PulseView
    GUI->>SAMP: 点击 Start → Session::start_capture() → std::thread(sample_thread_proc)
    SAMP->>DRV: sr_session_start() → sr_config_commit() → dev_acquisition_start()
    DRV->>USB: 读空 EP 0x81 残留应答（1 ms 短超时 ×10）；拆掉旧上传环
    DRV->>DEV: 0xA3 STOP_LOGIC（预停止，64 B，无应答）
    DRV->>DEV: 0xA0 [采样宽度, 分频索引, 按键停止] → 0xB0 应答
    DRV->>USB: set_buf_upload_ex(1, pipe 2)：上传环升起（32×256 KiB = 8 MiB 在途）
    DRV->>DEV: 0xA2 START_LOGIC（无应答）
    DEV-->>USB: EP 0x82 连续 bulk IN：裸采样流（无帧头/无长度）
    DRV->>RD: g_thread_new("ch32h417-read", data_read_thread)
    DRV->>PV: std_session_send_df_header() → SR_DF_HEADER
    DRV->>SAMP: 返回 SR_OK；挂 5 ms 定时器 acquisition_check_cb
    SAMP->>SAMP: set_capture_state(Running|AwaitingTrigger)；sr_session_run() 阻塞
    loop while (!acq_aborted)：约每 1 ms 一圈，空闲时 g_usleep(1000)
        RD->>USB: query_buf_upload_ex(pipe 2) → (transfer_count, total_len)
        alt 没有数据 / 查询失败 / 读失败，累计 ≥ 500 ms
            RD->>RD: link_dead = TRUE → 走结束路径 C
        end
        RD->>USB: read_endpoint(pipe 2, 1 MiB) → length
        RD->>RD: 对齐整采样 unitsize；可选 filter_output 变换
        alt 尚未命中触发
            RD->>RD: soft_trigger_logic_check() → offset ≥ 0：8 MiB 分片冲洗 → SR_DF_TRIGGER → FRAME_BEGIN → 数据
        else 无触发条件 / 触发已命中
            RD->>PV: SR_DF_LOGIC → Session::data_feed_in() → LogicSegment::append_payload()
        end
        opt 达到 limit_samples / limit_frames
            RD->>DEV: 0xA3（send_stop_command_once）→ acq_aborted = TRUE → 线程退出
        end
    end
    SAMP->>DRV: 5 ms 定时器：acq_aborted → sr_dev_acquisition_stop() → finish_acquisition()
    DRV->>RD: g_thread_join(read_thread)
    DRV->>PV: std_session_send_df_end() → SR_DF_END
    DRV->>USB: stop_upload_ring() 拆除上传环
    PV-->>SAMP: 会话结束 → g_main_loop_quit() → set_capture_state(Stopped)
```

---

## 图 0 · 采集之前：枚举 → 打开设备 → 配置项何时真正下发

![图 0 打开与配置](diagrams/zh_CN/00-open-config.png)

**阶段 A「扫描与打开」**

| 步骤 | 主机动作 | 设备/USB | 说明 |
|---|---|---|---|
| 1 | `scan()`：libusb 枚举 VID `0x1A86` / PID `0x5537`，按序列号前缀判机型（`b5` = WeAct Studio Logic Analyzer V2） | — | 生成 `sdi`，默认逻辑模式 |
| 2 | `sr_dev_open()` → `dev_open()` → `open_device(index)`；`init_comm_params()` 先 flush 命令端点，四个超时统一设 500 ms | — | `USB_TIMEOUT` |
| 3 | `g_usleep(50 ms)` → 读 18 字节设备描述符 → `bcdUSB = descr[2] \| descr[3]<<8` | GET_DESCRIPTOR | `bcdUSB ≥ 0x0300` → 超速；`0x0200` → 高速 |
| 4 | 按链路与通道数选采样率表：USB3 25 档（`0x00`=200 MHz … `0x18`=4 MHz）；USB2 8ch 8 档（40→4 MHz）/ 16ch 6 档（20→4 MHz） | — | USB2 固件查表前统一加偏移 `0x11` / 0x13 |
| 5 | `0xA4 GET_LOGIC_PARAMS` → 应答 `0xB4 [宽度, 分频, 按键计数]` | 有应答 | 固件 v1 只回 2 字节 → `key_available = FALSE`；读回的计数存入 `key_seq = last_key_seq` 作为按键基线 |

**阶段 B「配置项 config_set」**

| 配置项 | 何时真正到设备 | 报文 |
|---|---|---|
| samplerate、channel count → `sample_width`（≤8ch: `0x08`，>8ch: `0x10`）、trigger、capture_ratio、filter widths、filter_output、key_stop_enabled | **只写 devc 内存**，在 `acquisition_start()` 里随 `0xA0` 下发 | — |
| `voltage_threshold` / `buffer_threshold`（二选一） | 立即 | `0xA1` len=2 大端 16 位 DAC 码 → `0xB1`；回读 `0xA5` → `0xB5` |
| 指示灯亮度 | 立即（固件 ≥ v2） | `0xAF` len=1 百分比 0–100 → `0xBF` |
| 版本 | 按需（首次需要能力判断时） | `0xAC` → `0xBC [软件版本, 引导版本]`；≥2 才提供按键与亮度 |
| 按键启动（界面选项） | 仅 `Stopped` 空闲态：QTimer 150 ms → `config_get(KEY_PRESSED)` → `0xA4`（超时临时 20 ms） | 计数 ≠ `last_key_seq` → `Session::start_capture()`；连续 3 次失败停止轮询 |

阈值编码：`0x8000 \| (V×10)` 为直连模式（缓冲板输入 1.0–3.3 V，DAC 码 = `4095 − 值×4095÷33`）；最高位为 0 为分压模式查表参数 0–1024（引脚电平 0.8–2.3 V，越界钳位）。两者写同一个 DAC，同一次配置只能二选一。`0xA5` 原样返回最后一次写入的 16 位值（未解码，大端）；上电默认分压 2.3 V 但回读为 0。

---

## 图 1 · 启动采集：从点击 Start 到读线程就绪

![图 1 启动采集](diagrams/zh_CN/01-startup.png)

一次逻辑采集真正下发给设备的只有三条命令：**`0xA3` 预停止（无应答）→ `0xA0` 参数（等 `0xB0` 应答）→ `0xA2` 启动（无应答）**。剩下都是主机侧的准备与武装。

| # | 阶段 | 动作 / 报文 | 关键细节 |
|---|---|---|---|
| 1–2 | 阶段 0 点击 Start | `Session::start_capture()`：`stop_capture()` → 校验 ≥1 通道使能 → 清空旧分段/触发标记 → `apply_channel_filters()` | 开启新采样线程 `std::thread(&Session::sample_thread_proc)` |
| 3–4 | | `sample_thread_proc`：`read_config(SAMPLERATE)` → `device_->start()` | `sigrok::Session::start()` → `sr_session_start()` |
| 5 | | `sr_config_commit()` → `sr_dev_acquisition_start()` → `ch32h417_libusb_acquisition_start()` | 复位 `sent_samples / num_frames / frame_open / acq_started / link_stop_reason` |
| 6–9 | 阶段 1 清场 | `flush_cmd_endpoint()`：超时设 1 ms → `g_usleep(1 ms)` → 最多 10 次读 EP 0x81（间隔 1 ms）→ 恢复 500 ms → `g_usleep(1 ms)` | 读掉上次会话残留应答，避免后续命令错位 |
| 10–11 | | `set_buf_upload_ex(0, pipe 2)` · `(0, pipe 3)` 拆掉旧上传环 | libusb：`stream_stop()` 取消在途 URB；CH375：关闭内核缓冲上传 |
| 12–14 | | `0xA3 STOP_LOGIC` len=0，64 B：`[A3 00 … 00]` | 无应答；失败只 warn 并继续 |
| 15–18 | 阶段 2 参数 | `0xA0` len=3：`[A0 03 W DIV KEY 00 …]` → 应答 `0xB0 01 00 …`（32 B，状态 `0x00` = 成功） | 见下方表格 |
| 19 | 阶段 3 挂环 | `set_buf_upload_ex(1, PIPE_LOGIC_DATA=2, 1 MiB)` | libusb：32 个异步 bulk IN × 256 KiB = 8 MiB 在途；CH375：内核缓冲上传 |
| 20–22 | | `0xA2 START_LOGIC` len=0，64 B → 设备开始在 EP 0x82 连续上行裸采样流 | 无应答；**先挂环后启动**，读线程未起跑前由 ring 接住（8 MiB ≈ 20 ms @ 400 MB/s） |
| 23–25 | 阶段 4 武装 | 可选 `sr_logic_filter_reset()`；`soft_trigger_logic_new(pre = capture_ratio% × limit_samples)` + `set_deferred_send(TRUE)`；可选 `set_filter(stl)`；`send_data_proc = la_send_data_proc`；`stop_sent = FALSE`；`clear_buf_upload(pipe 2)`；`acq_aborted = FALSE` | 无触发条件时 `trigger_fired = TRUE`（直接送数） |
| 26–27 | | `g_thread_new("ch32h417-read", data_read_thread)`；读线程分配 1 MiB 缓冲并 `read_thread_timer_begin()` | Windows：`timeBeginPeriod(1 ms)`，让 `g_usleep(1000)` 真的是 1 ms |
| 28–31 | | `std_session_send_df_header()` → `SR_DF_HEADER`；`acq_started = TRUE`；`sr_session_source_add(fd=-1, 5 ms, acquisition_check_cb)`；返回 `SR_OK` | 采样线程随后 `set_capture_state(Running \| AwaitingTrigger)`，`device_->run()` → `sr_session_run()` 阻塞于 GLib 主循环；每 5 ms 在采样线程上跑一次看门狗 |

**`0xA0` 的三个参数字节**

| 字节 | 名称 | 取值 |
|---|---|---|
| 0 | 采样宽度 W | `0x08` = 8 通道，每采样 1 B（bit0–7 → CH0–CH7）；`0x10` = 16 通道，每采样 2 B 小端（低字节 CH0–7，高字节 CH8–15） |
| 1 | 分频索引 DIV | 当前链路 + 通道数对应采样率表的下标：USB3 25 档（`0x00`=200 MHz, 0x01=187.5, 0x02=175, 0x03=162.5, 0x04=156.25, 0x05=150, 0x06=137.5, 0x07=125, 0x08=112.5, 0x09=100, 0x0A=93.75, 0x0B=87.5, 0x0C=81.25, 0x0D=78.125, 0x0E=75, 0x0F=68.75, 0x10=50, 0x11=40, 0x12=30, 0x13=20, 0x14=16, 0x15=12, 0x16=8, 0x17=6, 0x18=4）；USB2 8ch 8 档 / 16ch 6 档；**越界索引固件静默回落到 4 MHz 且不报错**，因此主机发送前必须自己查表校验 |
| 2 | KEY | `1` = 采集中按板载按键由设备侧直接停止采集；`0` = 忽略；固件 v1 不读该字节 |

**命令/应答包格式**：命令固定 64 B 定长 `[cmd][len][data ≤62][补零]`；应答固定 32 B `[cmd|0x10][len=1+载荷][status][载荷]`，`status 0x00` 为成功。无应答命令：`0xA2 / 0xA3 / 0xA8 / 0xA9 / 0xAE`。ADC 模式把 `0xA3/0xA0/0xA2` 换成 `0xA9/0xA6+0xA7/0xA8`，数据走 EP 0x83。

---

## 图 2 · 读线程主循环：`data_read_thread()` 的一个轮询周期

![图 2 读线程主循环](diagrams/zh_CN/02-read-loop.png)

1. **统计窗口**：距上次 ≥ 1 s → `log_stream_stats()`：交付速率、query/read/trigger/feed 各阶段耗时（每 MB，十进制）、两次读之间的最大间隔；`feed` 一项再由主机侧拆成 copy / filter / mipmap / notify / recv / other（`libsigrok/include/libsigrok/host_feed_profile.h`）；结果同步进 `SR_CONF_LINK_STATS`。
2. **query**：`query_buf_upload_ex(pipe 2)` → `(transfer_count, total_len)`。libusb 只读 ring 的 `pending_buffers / pending_bytes`（完成回调已在 libusb 事件线程 staged）；CH375 走内核查询。
   - `alt [查询失败]` / `[transfer_count == 0]`：距 `last_query_time` ≥ **500 ms** → `link_dead = TRUE` 跳出；否则 `g_usleep(1000)` → `continue`。
3. 有数据：`last_query_time = now` → `read_endpoint(pipe 2, buffer, 1 MiB)` → 实际 `length`（libusb 每次取回一块 ≤ 256 KiB 的已完成 ring 缓冲；CH375 ≤ 1 MiB）。
   - `alt [read 失败]`：距 `last_read_time` ≥ 500 ms → `link_dead`；否则 sleep 1 ms 重试。`[length == 0]` → sleep 1 ms 重试。
4. `last_read_time = now`；`length` 超过 `buffer_size` 截断；`length −= length % unitsize`；`cur_sample_count = length / unitsize`（尾部不足一个采样的字节丢弃，防止后续错位）。
5. `opt [filter_active && filter_output]`：`sr_logic_filter_transform(buffer → filter_buf)` —— 整条采集进入“滤波后域”，触发、预触发、送出都在同一域；滤波输出比输入滞后 `lag`（最宽滤波宽度）个采样，流开头少 lag、结尾少 lag。
6. **加锁** `devc->mutex` → `check_trigger:`
   - `alt [trigger_fired == TRUE]`（无触发条件，或已命中）：`opt [!frame_open]` → `SR_DF_FRAME_BEGIN`；`la_send_data_proc()` → `sr_session_send(SR_DF_LOGIC, n × unitsize)`（n 受 `limit_samples` 截断）；下游 `Session::data_feed_in() → feed_in_logic() → LogicSegment::append_payload()` 在读线程内同步执行；`sent_samples += n; processed_samples += n`。
   - `[尚未命中触发]`：`soft_trigger_logic_check(stl, …)` → `offset`（见图 3）。
7. **解锁**；`frame_ended = limit_samples && sent_samples ≥ limit_samples`；`final_frame = limit_frames && num_frames ≥ limit_frames − 1`。
   - `opt [frame_ended]`：`num_frames++`；`sent_samples = 0`；`trigger_fired = FALSE`；`SR_DF_FRAME_END`；`frame_open = FALSE`；
     - `opt [!final_frame 且本块还有剩余采样]`：`soft_trigger_logic_reset(stl)` → `goto check_trigger`（同一缓冲里继续切下一帧）；
     - `opt [final_frame]`：`send_stop_command_once() → 0xA3`；`acq_aborted = TRUE`；释放 buffer；线程 return（走图 4 路径 A）。
8. 回到 `while (!acq_aborted)` 顶部。

> PulseView 侧：`feed_in_logic()` 每隔 `MemoryCheckInterval` 个逻辑包检查一次可用内存，低于阈值 → `out_of_memory_ = TRUE` → `memory_exhausted` → 界面停止采集（路径 D→B）。解码器与波形视图都挂在同一数据回调上、同样在读线程里执行，所以客户端的处理速度直接计入驱动测得的“最坏读间隔”。

---

## 图 3 · 软触发命中与预触发窗口分片冲洗

![图 3 软触发与预触发](diagrams/zh_CN/03-trigger.png)

固件没有硬件触发：`0xA2` 之后设备只管连续采样上传；触发比较、预触发保留、帧切分全在主机。

1. `soft_trigger_logic_check(stl, work + processed, len, &pre_trigger_samples)`。
2. `samples_until_armed > 0` 时先只填空预触发环形缓冲（`pre_trigger_append`），并用最后吞掉的采样更新边沿参考 `prev_sample`。构造时 `arm_when_full = FALSE` → 第 1 个采样起就允许匹配；预触发窗未满即命中同样接受，窗口按实际已有数据计。
3. 匹配扫描：AVX2 → SSE2 → 标量（运行时分派），逐采样做若干位掩码测试（相等/边沿/上升/下降）+ 多级触发状态机 → 首个命中下标 `offset`。
   - 毛刺滤波（非 `filter_output` 模式时）：先对缓冲做一遍 `sr_logic_filter_transform`，在滤波后样本上匹配，再把输出下标按 `lag` 平移回原始位置；多级触发无法回卷滤波状态 → 退化为原始信号判定（只记 warn），会话数据仍按需滤波。
4. `alt [offset == −1]`：返回 −1 → 本块不送会话，预触发窗已更新 → 解锁 → 检查采样上限 → 读下一块。
5. `alt [offset ≥ 0]` 命中：
   - 返回 `offset` 与 `pre_trigger_fill`；
   - `loop [pre_trigger_fill > 0]`：`soft_trigger_logic_send_pre_trigger(stl, 8 MiB)` → `SR_DF_LOGIC` 切片；`drain_device_into_queue()`：query 有数据就读 `read_endpoint` →（可选滤波）→ push 进 `deferred` 队列（不送会话）。
     - **为什么要分片**：整窗一次性送会话时，读线程在主机存储/滤波显示期间停止读设备（实测 0.7 s 以上）；而设备侧 16 块缓冲只有 16 × 16 KiB = **256 KiB**（200 MB/s 下约 1.3 ms、400 MB/s 下约 0.66 ms 就会写满），写满后固件静默停采并复位内部指针，后半段数据永久丢失。主机侧 libusb 环 8 MiB（约 20 ms @400 MB/s）也只能再兜 ~20 ms。分片 + 片间 drain 让设备缓冲始终有人抽。
   - `SR_DF_TRIGGER`；`last_query_time = last_read_time = now`；`SR_DF_FRAME_BEGIN`；`sent_samples += pre_trigger_samples`；
   - 本块从 `trigger_offset` 起的采样 → `SR_DF_LOGIC`（受 `limit_samples` 截断）；`sent_samples += n; processed_samples += offset + n`；
   - `loop [deferred 非空]`：弹出 → `SR_DF_LOGIC`（受 `limit_samples` 截断）；每累计送出 ≥ 8 MiB 再 `drain_device_into_queue()` 补充；
   - `trigger_fired = TRUE` → 之后的块走“已命中”分支直接送。
6. 送出顺序严格为：预触发窗（≤ 预触发深度）→ `SR_DF_TRIGGER` → 触发点之后的数据；触发点右侧仍有完整数据。`pre_trigger_samples = capture_ratio% × limit_samples`。

---

## 图 4 · 结束采集的四条路径

![图 4 结束路径](diagrams/zh_CN/04-stop-paths.png)

**路径 A「采满」——达到 `limit_samples` / `limit_frames`（自动结束）**

1. 读线程 `send_stop_command_once() → 0xA3`（本次会话唯一一次）→ 设备停止 EP 0x82 上行并清空并行接口缓冲（无应答）；`clear_buf_upload(pipe 2)` 丢弃暂存。
2. 读线程：`acq_aborted = TRUE`，释放 buffer / filter_buf，`read_thread_timer_end()`，线程 return。
3. 采样线程 5 ms 定时器 `acquisition_check_cb()` 读到 `acq_aborted` → `sr_dev_acquisition_stop(sdi)` → `ch32h417_libusb_acquisition_stop()` → `finish_acquisition()`：
   - `send_stop_command_once()`：`stop_sent` 已为 TRUE → **不重复发 0xA3**（协议要求一次会话只发一次停止）；
   - `sr_session_source_remove(定时器)` → `g_thread_join(read_thread)`；
   - `std_session_send_df_end()` → `SR_DF_END`（经数据回调到会话：`running = FALSE` → `g_main_loop_quit()`）；
   - `stop_upload_ring()`：`set_buf_upload_ex(0, pipe 2)` 拆除上传环；`soft_trigger_logic_free(stl)`。
4. 采样线程：`device_->run()` 返回 → `set_capture_state(Stopped)` → `data_held_ = TRUE, data_saved_ = FALSE` → `free_unused_memory()`；若勾选“重复采集”且非链路停止 → `on_notify_acq_done()` → `start_capture()` 再来一轮。

**路径 B「用户点 Stop」——GUI 线程发起，收尾在采样线程的 GLib 主循环里执行**

1. GUI：`Session::stop_capture()` → `device_->stop()` → `sr_session_stop()` → `g_main_context_invoke(session_stop_sync)`。
2. 采样线程（GLib 主循环）：`session_stop_sync()` → `sr_dev_acquisition_stop()` → `finish_acquisition()`；若读线程还没发过 `0xA3` 则此时发出；随后同路径 A 的 remove 定时器 → join 读线程 → `SR_DF_END` → 拆上传环 → 释放触发逻辑。
3. GUI：`sampling_thread_.join()` 等采样线程随主循环退出后返回 → 按钮复位为 Start。

**路径 C「500 ms 没读到数据」——板载按键停止 / 采样率超出链路承载 / 板子被拔**

1. 读线程：query 失败、`transfer_count == 0` 或 read 失败持续 ≥ 500 ms → `link_dead = TRUE`，跳出循环。
2. `key_seq_changed()`：超时临时 20 ms → `0xA4 GET_LOGIC_PARAMS` → `0xB4` 读按键计数 → 还原 500 ms。
   - 计数 ≠ `last_key_seq` → `link_stop_reason = LINK_STOP_NONE`（认定按键停止，不报链路问题）；
   - 计数没变 / 固件不支持 → `link_stop_reason = LINK_STOP_NO_DATA`。
3. `send_stop_command_once() → 0xA3`；`clear_buf_upload(pipe 2)`；记录 `link_rate = 已收字节/耗时`、`stat_rate`、`stat_need = samplerate × unitsize`；`acq_aborted = TRUE`，线程 return。
4. 5 ms 定时器 → `finish_acquisition()`（同路径 A 收尾）→ GUI `report_link_stop_reason()` 提示原因并清掉“重复采集”标志。
5. 若 `0xA0` 第 3 字节 `KEY = 1`：采集期间按板载按键由设备侧直接停采，主机只看到数据停止（无通知）→ 走本路径，再靠 `0xA4` 按键计数区分原因。

**路径 D「内存不足」——PulseView 主动停止**

`feed_in_logic()`（读线程内）每 `MemoryCheckInterval` 个逻辑包查一次可用内存；低于 `MemoryStopThreshold` → `out_of_memory_ = TRUE` → 发 `memory_exhausted` 信号 → 界面走路径 B 停止。

---

## 关键时间常数与缓冲

| 项目 | 值 | 说明 / 出处 |
|---|---|---|
| 命令超时 `USB_TIMEOUT` | 500 ms（四个超时统一） | `protocol.h`；读空命令端点时临时 1 ms，按键轮询时临时 20 ms |
| 命令包 / 应答包 | OUT 64 B 定长 · IN 32 B 定长 | `doc/protocol.zh_CN.md §2`；命令包必须写满 64 B，应答必须整包读取 |
| 无应答命令 | 0xA2 · 0xA3 · 0xA8 · 0xA9 · 0xAE | 发完即返回，不得等待应答 |
| 轮询睡眠 | `g_usleep(1000)` ≈ 1 ms | Windows 默认 15.6 ms 节拍需 `timeBeginPeriod(1 ms)` 修正（`read_thread_timer_begin()`） |
| 无数据判定 | 500 ms | query 连续为空 / 查询失败 / read 失败；两个时钟 `last_query_time`、`last_read_time` 各自独立判定 |
| 读线程缓冲 `buffer_size` | 1 MiB（`BUFFER_UPLOAD_SIZE`） | 单次 `read_endpoint()` 上限；`filter_output` 时另有同样大小的 `filter_buf` |
| libusb 上传环 | 32 槽 × 256 KiB（16 × 16 KiB burst）= **8 MiB 在途** | 400 MB/s 时 ≈ 20 ms 余量；每次完成回调立即重新提交 |
| CH375 内核缓冲 | transfer size 1 MiB | `ch375_set_buf_upload_ex()`；query 返回已完成块数与总字节数 |
| 设备侧缓冲 | 16 块 × 16 KiB = **256 KiB**（≈1.3 ms @200 MB/s，≈0.66 ms @400 MB/s） | 两条 UHSIF 线各 8 块（`DEF_BUFF_SIZE 16384`；`USBSS_EP2_Tx_Th0_Buf / Th1_Buf` 各 128 KiB）；`usb_endp2uhsif_total ≥ 16` → `LOGIC_ADC_RAMOVER_Process()` 停采并复位指针，不发通知 |
| 预触发冲洗片 `flush_slice` | 8 MiB | 每送出一片就 `drain_device_into_queue()` 把设备数据读进 deferred 队列 |
| 看门狗定时器 | 5 ms | `sr_session_source_add(fd=-1, 0, 5, acquisition_check_cb)`，在采样线程 GLib 主循环运行 |
| 按键轮询 | QTimer 150 ms；命令超时 20 ms；连续失败 3 次放弃 | `mainbar.hpp: KeyPollIntervalMs`、`KEY_POLL_TIMEOUT_MS`；只在 `Stopped` 空闲态进行 |
| 阈值编码 | 直连 `0x8000 \| V×10`（10–33 → 1.0–3.3 V）；分压查表 0–1024（0.8–2.3 V） | `0xA1` 两字节大端；同一次配置只能二选一；`0xA5→0xB5` 原样回读 |
| 采样率表 | USB3 25 档 200→4 MHz；USB2 8ch 8 档 40→4 MHz；16ch 6 档 20→4 MHz；ADC 5 档 20 / 16 / 13.33 / 11.43 / 10 MHz | 索引越界固件静默回落 4 MHz（USB2 固件加偏移 `0x11`/`0x13`；ADC 起点 +3） |

> 设备侧缓冲的容量与换算依据固件源码（`Software/MCU/CH32H417_Logic_Analyzer_1v1/CH32H417_Logic_Analyzer_APP/Common/`）：`ch32h417_uhsif.h` 的 `DEF_BUFF_SIZE 16384`、`DEF_BUFF_COUNT_8`，`hardware.h` 的 `DEF_UHSIF_TXBUF_CNT 8`，`ch32h417_usbss_device.h` 的 `DEF_USB_EP2_SS_SIZE 1024 × DEF_ENDP2_IN_BURST_LEVEL 16 × 8 = 128 KiB`（Th0 / Th1 各一个），以及 `ch32h417_logic.c` 的 `LOGIC_ADC_RAMOVER_Process()`：`usb_endp2uhsif_total >= 8 * 2` 即溢出。驱动注释里旧值 “0.8 s at 200 MB/s” 有误（量级差了约 1000 倍），已同步更正。

## 数据流包顺序

1. **启动后**：`SR_DF_HEADER`（`acquisition_start` 末尾）→ 触发已武装时等待命中，期间不送 LOGIC 包。
2. **无触发条件**：`SR_DF_FRAME_BEGIN` → `SR_DF_LOGIC` × N → 采满时 `SR_DF_FRAME_END` →（继续下一帧则再来一轮）→ 最终 `SR_DF_END`。
3. **有触发**：命中后 `SR_DF_LOGIC`（预触发窗，≤ 预触发深度，8 MiB 分片）→ `SR_DF_TRIGGER` → `SR_DF_FRAME_BEGIN` → `SR_DF_LOGIC`（触发点之后，含 deferred 补送）→ `SR_DF_FRAME_END` → … → `SR_DF_END`。
4. **帧边界**：`limit_samples` 是每帧采样数，`limit_frames` 是帧数；同一读块里多出来的采样在同一缓冲内 `goto check_trigger` 继续切下一帧（`soft_trigger_logic_reset()` 重置触发状态）。

## 数据通路与缓冲水位（逻辑模式，USB 3.0 满配）

```
并行采集 200 MHz × 16 ch = 400 MB/s（8 ch 时 1 B/采样 = 200 MB/s）
  → 设备 16 块 FIFO（16 × 16 KiB = 256 KiB，≈1.3 ms @200 MB/s / ≈0.66 ms @400 MB/s，写满静默停采）
  → USB 3.0 SuperSpeed Bulk IN EP 0x82（1024 B × 16 burst = 16 KiB/burst）
  → libusb 异步环 32 × 256 KiB = 8 MiB（≈20 ms @400 MB/s；CH375：内核缓冲 1 MiB/次）
  → 读线程 ch32h417-read：每 ~1 ms query → read 1 块 → 对齐整采样
  → （可选）filter_output 毛刺滤波，滞后 lag 个采样
  → 软触发 SIMD 扫描（未命中填预触发环；命中 8 MiB 分片冲洗 → SR_DF_TRIGGER）
  → SR_DF_LOGIC → Session::data_feed_in() → LogicSegment::append_payload()（读线程内同步；解码器同线程消费；全程驻留内存）
```

## 源码索引

| 文件 | 内容 |
|---|---|
| `libsigrok/src/hardware/wch-ch32h417-libusb/protocol.c` | `acquisition_start/stop`、`data_read_thread`、`finish_acquisition`、命令收发、按键计数、软触发接线 |
| `libsigrok/src/hardware/wch-ch32h417-libusb/protocol.h` | 常量：`USB_TIMEOUT 500`、`KEY_POLL_TIMEOUT_MS 20`、`BUFFER_UPLOAD_SIZE 1 MiB`、命令码 |
| `libsigrok/src/hardware/wch-ch32h417-libusb/libusb_wrapper.{c,h}` | 异步 bulk IN 环：`LIBUSB_STREAM_BURST 16 KiB`、`RING_CHUNK 256 KiB`、`RING_COUNT 32` |
| `libsigrok/src/hardware/wch-ch32h417-libusb/api.c` | `scan / dev_open / config_set / config_get / dev_acquisition_stop` |
| `libsigrok/src/hardware/wch-ch32h417/{protocol.c,api.c}` | Windows CH375 后端（同一协议，内核缓冲上传） |
| `libsigrok/src/soft-trigger.c` | `soft_trigger_logic_check()`、SIMD 扫描、预触发环、`send_pre_trigger()` |
| `libsigrok/src/session.c` | `sr_session_start()`、`sr_session_stop()` → `g_main_context_invoke(session_stop_sync)` |
| `libsigrok/include/libsigrok/host_feed_profile.h` | 主机按阶段记的 feed 耗时计数：copy、filter（显示侧滤波）、mipmap、notify、recv；驱动在 `Stream:` 行打印 |
| `pulseview/pv/session.cpp` | `start_capture / stop_capture / sample_thread_proc / feed_in_logic / on_notify_acq_done` |
| `pulseview/pv/toolbars/mainbar.cpp` | 按键轮询 QTimer（150 ms）、Run/Stop 状态 |
| `doc/protocol.zh_CN.md` | USB 协议事实来源：端点、包格式、命令集、采样率表、阈值、触发语义、一次采集的时序 |