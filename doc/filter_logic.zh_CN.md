# 毛刺滤波：软件侧的逻辑

[English](filter_logic.md) · [返回 README](../README_zh_CN.md)

给维护代码的人看的说明：什么叫"滤波"、它定义在哪、在软件里经过哪几条路径。
（用户手册里的说法见 [usage.zh_CN.md](usage.zh_CN.md) 的「滤波」一节。）

## 1. 一条规则，三处使用

| 用途 | 实现在 | 谁看结果 |
| --- | --- | --- |
| 设备侧 `logic_filter` | 驱动 `devc->filter_width[]` / `devc->filter` | `filter_output=0`：判触发；`filter_output=1`：当输出样点 |
| 触发判定 | `soft_trigger_logic.filter`（`soft-trigger.c`） | 只用于判触发，不改输出 |
| 显示滤波 | PulseView `LogicSegment` 的 `filter_*` | 画波形、mipmap、解码 |

三处用的是同一个函数 `sr_logic_filter_transform()` 和同一个状态机
`struct sr_logic_filter_state`，定义都在 `libsigrok/include/libsigrok/logic_filter.h`（纯头文件、`static inline`）。

## 2. 规则

逐通道进行，宽度 w（采样点数，0 表示该通道不滤；`SR_LOGIC_FILTER_MAX_WIDTH` = 100）：

```
S[t] = AND over k = 1..w of ( x[t] ^ x[t+k] ) == 0
y[t] = S[t] ? x[t] : y[t-1]          （y[-1] = x[0]，流从自己的第一个电平开始）
```

* 一段宽度 ≤ w 的"异值"（run）里 S 全为 0，输出沿用上一个稳定电平 → **宽度不超过 w 个样点的毛刺被抹平**；
* 宽度 > w 的 run 从第 w+1 个样点起 S 变 1，之后原样通过；
* 各通道互相独立；一条流里每个通道可以有自己的 w。

**滞后（lag）**：x[t] 要等 x[t+w] 到了才能判定，所以输出整体落后输入 `lag = 各使能通道的最大 w`
个样点。这让 `transform()` 变成增量式的：

```
written = sr_logic_filter_transform(st, src, dst, samples, unit_size);
```

输入 `samples` 个，最多写回同数的 `dst`；**返回值是这次真正"定下来"的个数**
（首次调用为 `samples - lag`，之后为 `samples`，稳态）；没定下来的 `≤ lag` 个样点留在状态里等下一次。
调用方按 `written` 计有效长度，尾部由 `finalize` 规则收掉（见 §6）。

状态结构（16 位位图，每通道一位）：

* `need[k]`：宽度 ≥ k 的通道位图（只有这些通道关心 x[t+k]）；
* `hist[]` / `hist_n`：还没定下来的最后 ≤ lag 个原始样点，最旧在前；
* `last_y`：上一个输出（链的进位）；`pos`：已喂入的原始样点数。

实现在 `logic_filter.h` 的 `sr_filter_chain_u16` / `sr_filter_chain_u8` 里，按 CPU 分三条路，
尾部不足一个向量块的样点走标量：

* **x86-64 AVX2**（运行时 `__builtin_cpu_supports("avx2")` 探测；`__attribute__((target("avx2")))`
  单独编译的函数，GCC/Clang）：掩码用 256 位算——u16 一次 32 个样点、u8 一次 64 个（两个 `__m256i`），
  再把 4 个 128 位 ¼ 块并排做前缀扫描（见下），块的进位用"块尾输出广播"串起来。
* **x86-64 SSE2**（x86-64 基线，AVX2 不可用时的回退）：u16 8 个、u8 16 个一组算 `S` 掩码，
  也走同一套逐位前缀扫描（纯 SSE2 位运算，不需要 blend 指令），块尾 lane 广播传进位。
* **AArch64 NEON**（AArch64 必带，编译期即有，无需探测）：u16 一次 32 个样点、u8 一次 64 个
  （4 个向量并排），同样是掩码 + 前缀扫描。
* 其它 `unit_size` 走 `sr_filter_chain_generic()` 逐样点。

**大 lag（`lag ≥ 16`）且所有使能通道同宽**（GUI 把全部通道设成同一个宽度就是这种）时，掩码不再做
`lag` 轮 pair loop，而是用"边的滑动窗口 OR"：

```
e[i] = x[i+1] ^ x[i]                    （x[t] 与 x[t+k] 有差异 ⇔ e[t+1..t+k] 里至少一个为 1）
bad[t] = (e[t] | e[t+1] | ... | e[t+lag-1]) & mask
```

用倍增表（`E_j[i] = E_{j-1}[i] | E_{j-1}[i+2^{j-1}]`，窗口 = 两个顶层项之 OR）在 **16 Ki 样点的 tile**
上算（工作集几十 KB，留在 L2；整段上做会把每层都走一遍内存，带宽受限）。O(log lag) 遍代替 O(lag) 遍：
w=100 从 1.4–2.3 ns/样点 降到 0.28–0.5 ns/样点，与 w=10 同价。宽度不一致时回退 pair loop。
门槛 `SR_FILTER_SLIDING_MIN`、tile `SR_FILTER_SLIDING_TILE`；scratch 是每线程一份（`SR_FILTER_TLS`）只增不减的缓冲
（各自持有本段/本设备的锁，多个采集可并行）。x86 AVX2 用显式 256 位 intrinsics 做倍增/查询，SSE2 与 aarch64 用普通循环（编译器自动向量化）。

**链的向量化（AVX2 / NEON / SSE2 回退）是逐位前缀扫描**。`S` 是通道位掩码、不是"整样点"掩码：同一拍里
16 个通道可以各自走 `x` 或走"保持上一拍"。对每个通道位，lane j 的输出 = 它往前（含自己）最近的
`S` 位为 1 的那个 lane 的原始位；块内一个都没有时取进块时的进位 `y`。做法：
`val = x & S`、`has = S`，然后 log₂(块长) 轮（逐位）

```
val = has ? val : shift(val, 2^r)        /* shift 是沿 lane 向高位挪 2^r 拍，空出的 lane 填 0 */
has |= shift(has, 2^r)
```

最后把 `has` 仍为 0 的位折成进位：`val = (val & has) | (carry & ~has)`。
扫描本身不含进位依赖，所以一次迭代里的 4 个 ¼ 块可以并排算（ILP 在这里），
只有折进位和"把块尾那个 lane 广播给下一块"是串行的。

## 3. 触发判定（libsigrok/src/soft-trigger.c）

`soft_trigger_logic` 每次 `soft_trigger_logic_check()` 拿到的是一整块新样点：

1. 若 `filter_on`，先对整块做一次 `sr_logic_filter_transform(&stl->filter, buf → out, nsamp)`，
   随后匹配都在 `out`（滤波域）上做：`samples = out`、`nsamp = written`；
2. `shift = (nsamp原 − written) − filter_lag` 把滤波域的下标换回输入样点位置：
   命中位置 `sample_pos = k + shift` —— 触发标记落在用户看到的那条边上，而不是滞后 lag 之后；
3. 预触发窗口（`pre_trigger_append`）仍存原始字节，窗口大小按原始样点数算。

`filter_on` 由驱动在 `soft_trigger_logic_new()` 之后调 `soft_trigger_logic_set_filter(stl, widths, channels)` 决定：

* wch 驱动：`if (devc->filter_active && !devc->filter_output) soft_trigger_logic_set_filter(...)`；
* **多级触发**（`trigger->stages` 多于一级）时**不启用触发滤波**——回退重扫和流式滤波器的状态不兼容（见 usage 文档）。

`filter_output=1` 时触发直接判在驱动已滤过的流上（§5），不再给 stl 设滤波。

## 4. 设备侧的 `logic_filter`

* 配置：`logic_filter`（`uint64` 数组，逐通道宽度，0–100）和 `filter_output`（bool），`wch-ch32h417` 两个后端（ch375 / libusb）各一份 `devc->filter_width[] / filter_active / filter_output / devc->filter`。
* 配置来源：GUI 通道弹窗里的「滤波 N 个采样点」，CLI `-c logic_filter=0,10,…`；`filter_output` 只能在 CLI / 配置里给。
* `filter_active` 为真时驱动对每一块新读到的数据先做一次 `sr_logic_filter_transform(&devc->filter, …)`。

## 5. `filter_output`：把滤波结果当输出

`devc->filter_active && devc->filter_output && MODE_LOGIC_ANALYZER` 时，读线程对每一块：

```
written = sr_logic_filter_transform(&devc->filter, buffer → filter_buf, cur_sample_count);
work = filter_buf;  cur_sample_count = written;  length = written * unitsize;
```

之后触发判定、`send_data_proc` 都基于 `work`（滤波流）。所以整条流（含预触发窗口、触发后的样点）都是
滤波域，位置不用换算，但**两端各短 lag 个样点**（前面要等 x[t+w]，后面凑不满窗口）。注释见 `protocol.c` 里那句
"The filter hands out a sample only once the width after it has arrived…"。

触发时 `drain_device_into_queue()`（预触发窗口分片喂期间把设备读空的那个队列）也必须做同一趟
transform——否则被 deferred 的块会是未滤波的原始样点，`devc->filter` 的状态也会错位。

PulseView 侧：`GlobalSettings::Key_General_KeepFilteredOnly`（"只保存滤波后的数据"）→ `Session::capture_filtered_` →
`LogicSegment::set_input_filtered(true)`：段里 `filter_active_ = 0`，显示侧不再重复滤。

## 6. 显示滤波（PulseView：LogicSegment）

字段（`pulseview/pv/data/logicsegment.hpp`）：`filter_width_[16]`、`filter_active_`（位图）、`filter_state_`、
`filtered_`（`FilteredBuffer`，按需分块的副本）、`filtered_samples_`（已定下来的个数）、`input_filtered_`。

* **流入**：`append_payload()` 里 `if (filter_active_) advance_filter_locked();`
  以 `1<<20` 个样点为一片调 `sr_logic_filter_transform`（`filter_state_` 跨片带状态），
  经 `filtered_.reserve()` / `filtered_.commit()` 直接写进 `filtered_`（无中间暂存拷贝），`filtered_samples_ += written`。
* **读出**：`get_samples_filtered()`（解码器和内部使用者）对 `< filtered_samples_` 的部分从 `filtered_` 取，
  超出部分退回原始样点（刚到的最后 lag 个未定，先按原样）；`get_samples()` 给的是原始样点。
  波形绘制走 mipmap，而 `filter_active_` 时 mipmap 就是从 `filtered_` 建的（下面一条）。
* **取整**：`set_complete()` → `finalize_filter_locked()`：最后 `≤ lag` 个样点逐通道收尾——
  在其窗口内（只剩尾部的部分）还看到变化的通道沿用最后的稳定电平，看不到变化的用原值；然后
  `filtered_samples_ = sample_count_`，再 `advance_mipmap_from_filtered_locked()`。
* **mipmap**：`filter_active_` 时都从 `filtered_` 建（`rebuild_mipmap_from_filtered_locked` /
  `advance_mipmap_from_filtered_locked`），不是从原始数据。
* **宽度变更**：`set_filter_widths()` 发现 `changed` 时 → `rebuild_filter_locked()`（`filtered_` 清空重来：
  `advance` + `finalize` + mipmap 重建）；`Session::apply_channel_filters()` 给每个段调它并就每一片报进度；
  GUI 的 `filter_rebuild_started/progress/finished` 信号 → `MainBar::set_filter_rebuild()` →
  遮罩「正在应用滤波 x%」（遮罩放 `page_widget_` 上，因为重建期间视图是 `setUpdatesEnabled(false)` 的）。
  重建期间 `Session::refilter()` 先把所有 view 的刷新关掉，结束后重画。
* **和采集的关系**：`Session::on_refilter_timeout()` 若发现采集还在跑，就把重建推后（重建要拿段锁，
  拿锁会卡住读线程、在 200 MB/s 下要丢样点）。提示：显示滤波开着时，feed 每 MB 的成本旧测约 1.3–1.7 ms
  （`Stream:` 行的 `filter` 字段，现已是十进制的每 MB），这是触发时预触发窗口分片喂要赶在设备 16 块缓冲（200 MB/s 下约 1.3 ms）内送完的原因
  （见 `protocol.c` 的 trigger flush）。

## 7. 性能量级（`libsigrok/tests/logic_filter_bench.c` 同构的 4 Mi 样点 bench，取最好一次）

**单位统一用十进制 MB（1 MB = 10^6 字节）**：驱动 `Stream:` 行的 MB/s、`per MB` 各阶段耗时、GUI 内存提示
弹窗里的 `ms/MB` 都是这个口径，16 通道 200 MHz = 200e6 样点/s × 2 字节 = **400 MB/s**（正好等于
`need 400.0 MB/s`）。只有内存容量类的数字（缓冲区大小等）保留 KiB/MiB 的二进制惯例。`host_feed_profile.h` 加入后，`Stream:` 行的 `feed` 后面跟着主机侧按阶段记的分项：copy、filter（显示侧毛刺滤波）、mipmap、notify、recv、other；下面两行 feed 测值仍是旧的整段数据。

滤波本体（ns/样点；u16 = 16 通道 2 字节/样点，u8 = 8 通道 1 字节/样点）：

| 平台 / 路径 | w=1 | w=10 | w=100 |
| --- | --- | --- | --- |
| x86-64 Ryzen 7900X，SSE2（u16） | 0.28 | 0.78 | 0.50 |
| x86-64 Ryzen 7900X，AVX2（u16） | 0.20 | 0.30 | 0.48 |
| x86-64 Ryzen 7900X，SSE2（u8） | 0.18 | 0.49 | 0.26 |
| x86-64 Ryzen 7900X，AVX2（u8） | 0.12 | 0.17 | 0.21 |
| Apple M6，NEON（u16） | 0.12 | 0.32 | 0.28 |
| Apple M6，NEON（u8） | 0.08 | 0.18 | 0.16 |

（w ≥ 16 且所有使能通道同宽时走**滑动窗口掩码**（见 §2 末），所以 w=100 反而和 w=10 同价甚至更便宜；
w < 16 或宽度不一仍是 pair loop。上表是 `logic_filter_bench.c` 的 4 Mi 样点单次调用。）

换算：ms/MB = ns/样点 × 0.5（u16，每 MB 50 万个样点）或 × 1（u8，每 MB 100 万个样点）。
7900X AVX2 的 u16 为 0.10 / 0.15 / 0.24 ms/MB（w=1/10/100），u8 为 0.12 / 0.17 / 0.21；
M6 NEON u16 为 0.06 / 0.16 / 0.14，u8 为 0.08 / 0.18 / 0.16；7900X SSE2 u16 为 0.14 / 0.39 / 0.25。
按 400 MB/s 折算单线程占用：AVX2 u16 w=10 为 0.15 × 400 = 60 ms/s ≈ 6% 一个核；w=100 约 0.20 × 400 =
80 ms/s ≈ 8%。`synthetic stress_bench.c` 按 GUI 的 1 Mi 样点切片调用给出同样量级
（u16 w=10 / w=100，ms/MB）：7900X 0.079 / 0.105，4600U 0.12 / 0.24，M6 0.084 / 0.075。

| 路径 | 成本 |
| --- | --- |
| 无滤波时 feed（copy+mipmap） | 待重测（旧测 0.1–0.5 ms/MiB 口径 ≈ 0.1–0.5 ms/MB 量级） |
| 显示滤波开：feed | 待重测（旧 SSE2 口径 ~1.5–2.1 ms/MiB ≈ 1.6–2.2 ms/MB） |

## 8. 测试

* `filter_cmp`：新旧实现 50 000 组随机输入差分（混宽、`unit_size` 1/2、分片大小任意、restart、
  `dst == NULL`、单通道/多通道），逐样点比对 + 输出长度比对。
* `filt8`：8-bit / 16-bit 路径跑速 bench。
* `trigger_equiv_test`：SIMD 触发扫描对 scalar 扫描的等价性。
* `libsigrok/tests/logic_filter_test.c`（入库，2303 项检查）：定义对照、分片无关、逐通道宽度、
  `dst == NULL` 与带输出的状态等价；x86-64（AVX2、SSE2，以及设置 `U3_DISABLE_AVX2` 时）全过。
  `soft_trigger_test.c` 覆盖 `soft_trigger_logic_check()` 与预触发窗口的交付（52 项检查）。
  `logic_filter_bench.c` 是同一套头文件的跑速 bench。
* （这些是放在 `I:\la_cache` 的临时工具，已随清理删除；算法改动时按上面方式重建对比即可。）

## 9. 已知限制

* 滤波 SIMD 有 x86-64 AVX2（运行时探测）+ SSE2 回退、AArch64 NEON；没有 AVX-512、没有 SVE。
* `w` 很大（如 100）时掩码的 k 循环是 O(lag)：扫描部分已经被 SIMD 压平，这时成本主要在掩码，
  NEON/AVX2 都比标量好，但还不是 O(log w) 的滑动窗口 OR 算法。
* `SR_LOGIC_FILTER_MAX_CHANNELS` = 16 → 一次只能滤 16 个通道（`u16` / `u8` 两种样点宽度）。
* 宽度上限 100 个采样点（`SR_LOGIC_FILTER_MAX_WIDTH`），`lag` 就是最大宽度。
* 多级触发不做触发滤波（见 §3）。
* `capture_filtered_`（只保存滤波数据）时不能事后改宽度：`Session::refilter()` 直接 return。
* 触发判定用滤波后流时（`filter_output=1`），输出流两端各短 `lag` 个样点：这是滤波的固有延迟，不是丢包。
