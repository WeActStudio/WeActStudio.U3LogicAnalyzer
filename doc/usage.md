# Using U3LogicAnalyzer

[中文](usage.zh_CN.md) · [Back to README](../README.md)

This guide covers the everyday use of U3LogicAnalyzer: connecting a device, capturing, reading the waveform, adding protocol decoders and saving the result.

![Main window](images/en/main-window.png)

## Window layout

| Area | Contents |
|---|---|
| Tool bar | Open / Save (its drop-down carries the export formats) / device selector / device options / capture length / sample rate / capture mode / start / zoom to fit / measure / decoder / decoding result / help |
| Waveform view | One row per channel, channel labels on the left, time axis on top |
| Protocol decoder panel | Search box, decoder tree and the description of the selected decoder |
| Tab bar (bottom) | One tab per session: one device or one file |
| Status bar | Device name and connection id, e.g. `ch375/5-3` |

The interface follows the system language. To select one manually: Help → Settings → "User interface language"; the choice applies immediately.

## Connecting a device

The application scans for devices as soon as one is plugged in, and the device selector shows the model and port, e.g. `WeAct Studio Logic Analyzer V2 ch375/5-3`.

- **One device**: it is the only entry in the list; start capturing directly.
- **Several devices**: the list holds one row per port. Each row offers "open in a new session", so every device can capture into a session of its own at the same time.
- **Hot plug**: unplugging a capturing device leaves that page behind an offline mask, and no capture can be started there until the device is reconnected. Plugging or unplugging other devices during a capture does not affect the device being captured.

On Windows the CH375DLL driver is the default. To use WinUSB instead, uninstall the device in Device Manager with "Delete the driver software for this device" checked, then replug: firmware 0.2 (`sw=0x02` in the `0xAC` reply) binds WinUSB automatically. Older firmware and FX2-based analyzers still need a WinUSB rebind with Zadig.

On Linux, a device that `lsusb` lists but the application does not is a permission problem: run `sudo ./install_udev_rules.sh` and reconnect it.

macOS needs no driver and recognises the device as soon as it is plugged in. The package is a dmg: open it, drag the application into "Applications", then eject the disk image (⌘E). The application is not notarised, so the first launch has to be done by right-clicking the icon in Finder and choosing "Open".

## Device options

The device options button on the tool bar opens the device options panel:

![Device options](images/en/device-options.png)

| Item | Description |
|---|---|
| Threshold level | Range of the high/low decision; follows the input level |
| Input level | Voltage of the signal under test, 1.0–3.3 V. **It must match the level actually applied**: select 3.3 V for 3.3 V logic |
| Pre-trigger | Share of the capture window reserved for the time before the trigger (0–100%); see Capturing |
| Channel count | 2 / 4 / 8 / 16 channels. **With 8 channels** each sample takes one byte, so the same memory holds twice as many samples |
| Channel boxes | Channels that take part in the capture (affects display and decoding only; the data is still packed by channel count) |
| Indicator brightness | Five steps (Dim / Default / Bright / Brighter / Maximum). Remembered per device and restored when it is reconnected. V2 boards with firmware 0.2 and later only; older ones show no such row |
| Board key start/stop | Ticks the key on the board as a start/stop button: one short press starts a capture, another ends it; a two-second hold still switches slots. Remembered per device and restored when it is reconnected or the program is started again. **The change takes effect when this panel is closed**. V2 boards with firmware 0.2 and later only; older ones show no such row |

A wrong input level places the threshold incorrectly: set too high, genuine highs read as low; set too low, noise reads as high.

> Changing the channel count rebuilds the table of available sample rates. This reflects the device itself rather than an application defect: settle the channel count first, then select the rate.

## Sample rate and capture length

- **Sample rate**: 25 steps from 4 MHz to 200 MHz on a USB 3.0 link; the table follows the link and the channel count (4–20 MHz at 16 channels and 4–40 MHz at 8 channels on USB 2.0).
  ![Sample rate](images/en/sample-rate.png)
- **Capture length**: from 10 ms. On a PC the software uses an 18 GB data figure to define the length ceiling (samples = rate × time, 2 bytes per sample at 16 channels): about 45 s at 200 MHz / 16 channels, 90 s at 8 channels (the actual length is limited by free PC memory). On a phone the ceiling is a quarter of the device's memory, so the list ends earlier: about 8 s at 200 MHz / 16 channels on a 16 GB phone (about 4 s while a channel filter is on, which keeps a second copy of the samples).

> 16 channels at 200 MHz produce 400 MB/s. Both Windows and Linux have been measured to capture continuously at that rate. On a Mac with Apple Silicon (M-series chip) connected through an Apple USB3.1 Hub, the USB path delivers about 394 MB/s: the host's asynchronous read ring (32 x 256 KiB in flight) keeps up throughout, but the device produces 400 MB/s, so its 256 KiB FIFO fills after about 36 ms and the firmware stops, leaving a 200 MHz capture with only about 14 MB. 16 channels at 187.5 MHz (375 MB/s) capture continuously, and 175 MHz (350 MB/s) has more headroom. On such a Mac, use 8 channels for 200 MHz or lower the rate to 187.5 MHz.

Rules of thumb:

| Use case | Rate | Duration |
|---|---|---|
| UART / I²C / SPI and other slow buses | At least 5× the baud rate or clock; 10–50 MHz is usual | Long enough for the message |
| Fast parallel buses | 100–200 MHz | As short as possible; keep memory use in view |
| Slow level changes | 4–10 MHz | A few seconds |

## Capturing

Press Start on the tool bar, or the space bar, to begin; press again to stop. When the capture ends, the view zooms to fit the data.

- **Mode → Single**: stops once the configured number of samples has been collected.
- **Mode → Repeat**: captures continuously until stopped; each round replaces the previous one.
- **Pre-trigger**: at 50%, half of the window holds samples from before the trigger and the rest samples after it. The device has no hardware trigger unit; the setting divides the capture window, which is what reveals the state preceding an event.
- **Long captures**: all data stays in memory. The application checks free memory while data arrives and stops the capture below 512 MB with a message, keeping the data already captured. On a phone, where the system ends a process that takes too much memory, the capture also stops once the application itself holds more than its share (a quarter of the device's memory). Fewer channels, a lower rate or a shorter duration allow a longer capture.
- **Memory note**: the bottom right corner of the waveform shows what the capture takes: used now, the worst case for the current settings, and the memory that is free. Click the note to open the breakdown. While a capture runs, the breakdown also lists the rate actually delivered next to the rate the settings need, the time per MB the trigger match and the data feed take, and the longest gap between two reads. The note turns red once the estimate goes above 80% of the free memory.
- **Trigger mask**: with a trigger condition set, the view is covered from the moment the capture waits for its trigger: "Waiting for trigger" until the condition is met, then "Triggered, capturing" with the share of the configured sample count that has arrived. A capture without a trigger condition wears the "Capturing" cover from its first sample on; clicking that cover sends it away while the capture goes on, while "Waiting for trigger" stays until the trigger fires. Both covers can be switched off under Help → Settings → Trace View with "Show the capture and trigger mask".

## Reading the waveform

| Action | Procedure |
|---|---|
| Zoom the time axis | Scroll the mouse wheel over the waveform view, or pinch on a touchpad; use Zoom to Fit for the whole capture |
| Scroll the channels | Hold Shift and scroll the mouse wheel |
| Pan | Drag the waveform, or use the scroll bar |
| Measure | The Measure button opens two cursors; drag them to read the time difference and frequency |
| Channel actions | Right-click a channel label to rename it, show or hide it, or change its height |
| Sample markers | The view options can draw sample points, which shows how dense the sampling is |

## Channel filter

The channel filter suppresses glitches shorter than a set number of samples. The width is given in samples, is set per channel, takes 0 to 100, and defaults to 0, meaning no filtering.

Right-click a channel label and use the Filter row of the form. The field on the right shows the time that many samples span at the current rate, so 10 samples at 200 MHz reads as 50 ns.

The rule is that a level is confirmed only once it has held for more than the set number of samples. In practice:

- Pulses no wider than the setting disappear entirely.
- Wider pulses keep both their width and their position.
- No edge moves in time.

A width of 0 leaves the data untouched. Changing the width re-filters what has already been captured: the waveform and the decoded output update at once, with no need to capture again. While that runs the view carries the mask "Applying the filter" with the percentage done.

Restrictions and things to be aware of:

- The width cannot be changed while a capture is running; stop it first. The data is still growing, and re-filtering it would compete with the sampling for the same buffer.
- Saved sessions and exported data hold the original samples by default. The filter changes what is shown, measured and decoded, never what is stored, so changing the width loses nothing. With Keep filtered samples only, described below, what is stored is the filtered samples.
- Different widths on different channels do not shift those channels relative to each other; only the suppressed pulses go away and the remaining edges stay where they were.
- The trigger is judged on the filtered signal as well, so a glitch shorter than the setting cannot start a capture. That part is done inside the driver; a capture taken from the command line or by an agent is unaffected, as described under Options of the command line tool.
- A trigger with more than one stage does not have its condition filtered; the samples are still filtered. A multi-stage trigger rewinds and re-judges, and filtered data cannot be rewound with it, so filtering there would judge the wrong samples.
- Once a width is set, the waveform keeps a filtered copy of each data segment next to the original, so the memory it needs doubles. Long captures should be shortened accordingly, or channels nobody watches turned off, or Keep filtered samples only used instead.

How the filter is built inside the software, with its speed figures and its limits, is in `doc/filter_logic.md`.

## Keeping only the filtered samples

The "Keep filtered samples only" option, under Help → Settings → General, is off by default. When it is on, a capture runs the samples through the per-channel widths as they arrive and stores the result alone, without a raw copy beside it, so the capture needs one buffer instead of two.

Enabling it has three consequences:

- The width can no longer change the data once the capture has finished. The field stays editable, but a new value applies to the next capture, and the waveform on screen keeps the width it was taken with.
- An exported session file holds the filtered samples as well, so opening it later cannot restore the raw waveform.
- The pulses the filter suppressed are no longer present in the samples, so a decoder works on the filtered signal rather than the original one.

The option does not apply to an already saved session file; its samples are shown as they are. Keep it turned off when the raw samples must be kept, or when the width has to be adjusted after a capture.

## Protocol decoders

The decoder button (or `D`) opens the panel on the right:

1. Type a protocol name into the search box, e.g. `uart`, `i2c` or `spi`.
2. Open a category, or double-click the decoder in the search results.
3. In the configuration dialog, assign the channels and set the options (the RX channel and baud rate for UART, for instance), then confirm.
4. The decoded rows appear below the waveform; Decoding Result switches to a list view of them.

A session can stack several decoders, for example SPI flash commands and data on one bus. There are 132 decoders; the full list is in the `decoders` folder of the installation directory (e.g. `C:\Program Files\WeAct Studio\U3LogicAnalyzer\decoders`).

Decoded results can be exported: the drop-down on the Save button writes several text formats, and "Export to a New Session" copies the waveform and its decoders into a new tab, which leaves the original capture unchanged.

## Saving and exporting

- **Save / Save As**: a sigrok session file (`.sr`, a zip container) holding channel data and the sample rate. An 8-channel capture stays 8 channels wide and is not read back as 16.
- **Save Selected Range As**: only the samples in the current view.
- **Save Session Setup**: the configuration only (device options, decoders, view), without data.
- **Open**: from the menu, or on the command line.

## Launcher options

These belong to the graphical program, `U3LogicAnalyzer`. The command line tool
`u3logicanalyzer-cli` has its own set, listed under agent setup below; options that share a
letter do not mean the same thing.

| Option | Meaning |
|---|---|
| `U3LogicAnalyzer file.sr` | Open a session file |
| `-i, --input-file <file>` | The same, naming the input explicitly |
| `-I, --input-format <format>` | Format of the input file, such as `srzip` or `vcd` |
| `-s, --settings <file>` | Load a saved session setup (layout, device options, decoders) |
| `-d, --driver <driver>` | Only use that driver; the values are the ones `--scan` reports, see agent setup below |
| `-D, --dont-scan` | Do not scan for devices at startup |
| `-c, --clean` | Start without restoring the session and settings of the last run |
| `-l, --loglevel <0-5>` | Log level, 5 is the most verbose |
| `-g, --debug` | Show the debug console window (Windows only) |
| `-h, -?, --help` / `-V, --version` | Help / version |

```bash
./U3LogicAnalyzer capture.sr            # Windows: U3LogicAnalyzer.exe capture.sr
./U3LogicAnalyzer -d fx2lafw -l 5       # only enumerate fx2 boards, with verbose logging
```

Opening a file builds the session from the channels it actually holds: only those channels get a row, and the channel dialog lists those alone.

![Session file](images/en/waveform.png)

## Sessions and multiple devices

- The tab bar at the bottom holds several sessions at once: one per device, or one per `.sr` file.
- The first session cannot be closed, and opening a file always adds a tab.
- "Export to a New Session" copies the result into a tab of its own; the capture it came from stays unchanged.
- Closing the last file tab restores the device session.
- Clicking the tab of the page in front opens a bubble with its details: the full session name (the tab text is shortened), the port, the board, the serial number and the number of decoders. A click anywhere else closes it. A page created by "Export to a New Session" is renamed by double-clicking its tab.

## On Android

The Android build has the same windows and options as the desktop program. The differences are in
how the interface is operated:

- A tap is a click. Lists, forms and dialogs scroll by dragging over them; dragging over the waveform pans it, and a pinch zooms the time axis.
- Holding a finger on a control for about half a second shows its hint, the text a mouse would show as a tool tip.
- Back closes what is in front, in this order: an open drop-down list or menu, a dialog, then the main window. Closing the window with unsaved data asks for confirmation, as on a desktop.
- While a capture runs the screen stays on. If the program goes to the background (home button, another application, the power button) the running capture is stopped; the samples received up to then are kept and shown again when the program returns to the foreground.

## Firmware update

Help menu → **FW Update**.

- The update runs over the device IAP. The tab cannot be closed while it runs, so an interrupted write still has a tab from which to retry.
- Progress is shown on the page; the device reconnects and is read again when the update finishes.
- Do not unplug the device during the write. A failed update can be retried while the device is still in IAP mode.
- A board that is already sitting in update mode (it shows up as a HID device in the operating system and no analyzer is available in the application) can still be written from the same menu item: the application finds boards in that state and writes them directly, without having to get the board back to normal operation first.

## Agent setup

The installer carries two command line components. Both are part of the product and are installed
with it, in the installation directory (default
`C:\Program Files\WeAct Studio\U3LogicAnalyzer`):

| Component | Program | Purpose |
|---|---|---|
| Command line tool | `u3logicanalyzer-cli` | Scan devices, capture, export and decode protocols without the GUI |
| MCP server | `u3logicanalyzer-mcp-server` | Exposes the same operations as tools for MCP-capable AI clients |

Both use the drivers, decoders and firmware in the installation directory, so no environment
variable is normally needed.

### Prompts built into the application (recommended)

**No configuration needed.** **Help → Agent Prompts** holds five prompts, one per task. Copy one
and paste it into the AI client: the text itself names the installation directory of the platform
it runs on, along with the usual options and the points that go wrong.

![Agent prompts](images/en/agent-prompts.png)

1. Choose **Help → Agent Prompts** in the application.
2. Pick the prompt for the task and press Copy.
3. Paste it into the AI client and send it.
4. Approve the command when the client asks. Most clients ask once before running an external
   program.

| Prompt | Used for | The client needs |
|---|---|---|
| Find the command line tool | Getting connected the first time: version and device list | Run commands |
| Scan the devices | Seeing which boards are attached, with driver and connection string | Run commands |
| Capture a waveform and show it | Taking a capture and opening it for a check | Run commands, read files |
| Decode the waveform and tabulate it | Decoding a protocol and presenting it as a table | Run commands, read files |
| Connect it over MCP (optional) | Exposing the analyzer to an MCP client | Editing the client configuration |

The first four need only the ability to run a local command and do not involve MCP. The fifth
turns the analyzer into MCP tools that the client calls by name, and is optional.

The sample rate, sample count and decoder options in the prompts are examples; change them before
pasting if the task needs other values. They are ordinary options of the command line tool, so the
prompt still runs.

> **The sections that follow are manual setup.** Read them only when you assemble the commands
> yourself, look up every option, or connect over MCP.

### Installation and working directory

The installation directory differs per platform:

| Platform | Directory |
|---|---|
| Windows | `C:\Program Files\WeAct Studio\U3LogicAnalyzer\` |
| Linux (deb / tar.gz) | `/opt/U3LogicAnalyzer/` |
| macOS | `/Applications/U3LogicAnalyzer.app/Contents/MacOS/` |

Create a working directory for captured data; files written without an output path land there.
Put it in the user profile — for example `C:\Users\<user>\AppData\Local\U3LogicAnalyzer\workdir`
on Windows and `~/U3LogicAnalyzer-workdir` on Linux and macOS — and create it beforehand. Do not
use a folder inside the installation directory: `Program Files` and `/opt` are read-only for
regular users.

On macOS the application also has to be launched once from the interface (right-click the icon
in Applications and choose Open). It is signed ad hoc and not notarised, so calling it directly
from a script can be blocked by the platform's origin check.

**The MCP server is optional.** Every step can be done with a single command line tool
invocation; configuring MCP only saves the AI client from assembling those commands itself.

### Calling the command line tool directly

An agent only needs to be able to run commands. When the installation directory is not on
`PATH`, call the program by its full path; the path contains spaces, so PowerShell needs the
call operator `&`:

```powershell
& "C:\Program Files\WeAct Studio\U3LogicAnalyzer\u3logicanalyzer-cli.exe" --scan
```

```bash
u3logicanalyzer-cli --scan
u3logicanalyzer-cli -d wch-ch32h417 -c samplerate=4m --samples 2000 -o capture.sr
u3logicanalyzer-cli -i capture.sr -P uart:rx=D0:baudrate=115200 -A uart=rx-data
```

Describe the task and let the agent assemble the command:

- "List the logic analyzers that are connected."
- "Capture 2000 samples at 4 MHz and save them to `test.sr`."
- "Decode `test.sr` as UART, RX on D0, 115200 baud."

### Options of the command line tool

| Option | Meaning |
|---|---|
| `--scan` | List devices together with the driver identifier and connection string, e.g. `wch-ch32h417:conn=ch375/4-2`. A WeAct CH32H417 reports `wch-ch32h417` (CH375DLL) or `wch-ch32h417-libusb`, an fx2lafw board reports `fx2lafw` |
| `-d` | Driver identifier, as returned by `--scan`. With several boards attached, pass the full connection string to pick one |
| `-c` | Device options, colon separated, e.g. `samplerate=4m:voltage_threshold=1.2-1.2`. `voltage_threshold` is a range and has to be written `low-high`; a single value is rejected |
| `-c logic_filter` | Channel filter width in samples. One number applies to every channel; a comma separated list sets them one by one, e.g. `0,10,0`. Range 0-100, 0 turns it off. The trigger is judged on the filtered signal |
| `-c filter_output` | `1` writes filtered samples to the file, the default `0` writes the original ones. With `1` the stored samples have been rewritten and the raw waveform cannot be recovered |
| `-c buffer_threshold` | Threshold voltage at the buffer board, in volts. Any value from 0.697 to 2.300 is accepted and rounded to the nearest step. Only the V2 (b5) board offers it, and it cannot be combined with `voltage_threshold` in the same capture |
| `--samples` / `--time` | Capture length in samples / in milliseconds. `--time` takes neither a negative value nor one that overflows the integer range |
| `--frames` | Number of frames to capture. It has to be used together with `--samples` or `--time`, which say how long a frame is; on its own the first frame never ends |
| `-t` / `-w` | Trigger condition, e.g. `D0=r`, and wait for it. With `-w` nothing before the trigger is stored, except the pre-trigger window that a software trigger sends ahead of the trigger packet: it belongs to the capture and is written before the samples that follow the trigger |
| `--continuous` | Capture until interrupted, without `--samples` or `--time`. The device has to offer continuous sampling |
| `--get` / `--set` | Read the device options named after `--get` and exit / apply the options of `-c` and exit, without capturing |
| `-o` | Output file. Without `-O` the extension picks the format: `.sr` for a session file (opened directly by the application), `.vcd`, `.csv`, `.bin`, `.txt`, `.hex`, `.json`, `.la8`, `.ols`, `.wav`. An extension none of those match is written as `.sr` |
| `-O` / `-I` | Output / input format, taking precedence over the extension. Do not pass `-I` for a `.sr` session file: the application loads it directly, while `-I` reads it as a plain input format |
| `-T` | Transform module, e.g. `invert`. It applies to a capture only and is refused together with `-i` |
| `-l` | Log level 0-5; a value outside that range is an error |
| `-P` / `-A` | Protocol decoder with its options / annotations to show. Annotations go to standard output, not into the file named by `-o` |

### Configuring the MCP server

Add an entry to the client MCP configuration file, with `command` pointing at
`u3logicanalyzer-mcp-server`. The server looks for the command line tool in its own directory,
so the installation directory does not have to be on `PATH`:

```json
{
  "mcpServers": {
    "u3logicanalyzer": {
      "command": "C:\\Program Files\\WeAct Studio\\U3LogicAnalyzer\\u3logicanalyzer-mcp-server.exe",
      "args": [],
      "env": {
        "U3LOGICANALYZER_TIMEOUT_SECONDS": "600",
        "U3LOGICANALYZER_WORKING_DIR": "C:\\Users\\<user>\\AppData\\Local\\U3LogicAnalyzer\\workdir"
      }
    }
  }
}
```

The example above uses the default Windows installation directory. The defaults are:

| Platform | Installation directory |
|---|---|
| Windows | `C:\Program Files\WeAct Studio\U3LogicAnalyzer\` |
| macOS | `/Applications/U3LogicAnalyzer.app/Contents/MacOS/` |
| Linux (deb / tar.gz) | `/opt/U3LogicAnalyzer/` |
| Linux (AppImage) | `usr/bin/` inside the mount point; run `--appimage-extract` first |

The directory named by `U3LOGICANALYZER_WORKING_DIR` has to be created beforehand and be
writable by the current user. The example points at the user profile; the installation
directory is read-only for regular users under `Program Files` and `/opt`.

Configuration file locations:

| Client | Path |
|---|---|
| WorkBuddy | `%USERPROFILE%\.workbuddy\mcp.json` (`~/.workbuddy/mcp.json` on macOS and Linux) |
| Claude Desktop | `%APPDATA%\Claude\claude_desktop_config.json` |
| Cursor | `%USERPROFILE%\.cursor\mcp.json` |

Create the file when it does not exist; otherwise merge the entry into `mcpServers` instead of
overwriting the other servers. Backslashes in Windows paths are written as `\\`. On macOS and
Linux only `command` changes, to the executable of that platform.

The server does not start on its own after saving: restart the client, open the connectors page,
enter "Custom connectors" from the top right corner, find `u3logicanalyzer` and click "Trust".

Configuration fields:

| Field | Meaning |
|---|---|
| `command` | Full path of `u3logicanalyzer-mcp-server` |
| `U3LOGICANALYZER_TIMEOUT_SECONDS` | Timeout of one call in seconds, 30 by default. Captures measured in seconds need a larger value, 600 is a sensible one |
| `U3LOGICANALYZER_WORKING_DIR` | Directory captures are written to when no output file is given; inherited from the client when omitted. It has to exist and be writable by the current user; do not point it at the installation directory, which is read-only for regular users under `Program Files` and `/opt`. Environment variables are not expanded inside the JSON, so give an absolute path |
| `U3LOGICANALYZER_CLI_PATH` | Location of the command line tool, by default its own directory; set it only to point elsewhere |

The interface and the tool list are documented in `doc/mcp-server.md` in the repository.

Once the configuration is active, verify it in this order:

1. "List the logic analyzers that are connected" — the answer names the model and port, e.g. `CH32H417 WeAct Studio Logic Analyzer V2`.
2. "Capture 2000 samples at 4 MHz and save them to `test.sr`" — 2000 samples at 4 MHz span 0.5 ms, enough to prove the link.
3. "Capture 1 s at 50 MHz into `D:\cap\uart.sr`", or "Decode `uart.sr` as UART, RX on D0, 115200 baud".

The MCP server covers device scanning, driver and decoder queries, capture, decoding, file
format queries and firmware checks. `capture_and_decode` merges capture and decode into one
call; `set_device_options` sends options without capturing, to confirm the device accepts them.
The full tool list is in `doc/mcp-server.md`.

## Troubleshooting

**The device is not in the device list**

- Windows: make sure no other program holds the device; switching to WinUSB requires uninstalling the device in Device Manager with "Delete the driver software for this device" checked. Older firmware and FX2-based devices also need a WinUSB rebind with Zadig.
- Linux: `lsusb` lists the device but the application does not. This is a permission problem: run `sudo ./install_udev_rules.sh` and reconnect the device. Inside a virtual machine, a device missing from `lsusb` altogether is usually not passed through: connect it to the virtual machine again, and restart the virtual machine if it still does not appear.
- macOS: no driver is needed. First check that the cable carries data and not only power. Look for `Logic Analyzer V2` under "System Information → Hardware → USB": on the USB 3.1 bus it is fine, while on the USB 2.0 bus the cable or adapter carries USB 2 only and the sample rate ceiling drops accordingly. A board that is in update mode does not appear under that name; write normal firmware to it with Help → FW Update.

**The capture stops at once with 0 samples**

- The sample rate exceeds what the link supports, or the sample count is too large. Lower the rate or shorten the duration and try again.
- On a Mac with Apple Silicon (M-series chip), 16 channels at 200 MHz need 400 MB/s, which is above what that platform's USB path delivers (about 394 MB/s measured; 187.5 MHz works with the same settings), and the capture fails the same way. Use 8 channels, or lower the rate to 187.5 MHz.
- The device may still be held by a previous program: unplug and reconnect it.

**A capture fails and the message carries an error code**

- Under the error code the message lists the lines the driver logged on the way to the failure, for example `fx2lafw: Unable to send start command: LIBUSB_ERROR_TIMEOUT.`. They name the step that refused and, where the link reported one, the USB error behind it. The same lines stay on the logging page under Help → Settings → Logging.
- A bare `generic/unspecified error` means the driver wrote no line of its own: start the capture again, and if it repeats unplug the device and connect it again.

**A notice about instruction sets appears at start-up**

- The message names instruction sets that the software uses for its fast paths and that this computer does not report. The x86-64 build uses SSE2 and AVX2, the arm64 build uses NEON. The missing ones fall back to the slower generic code: the results are the same, but 16 channels at 200 MHz may not be sustained.
- Tick "Do not show this again" to stop the notice. Help → About shows the sets the build uses and the ones the CPU reports; Help → Version Info lists the same pair as separate rows.

**The capture ends early: "Device stopped sending data"**

- The device stopped uploading before the configured sample count was reached. The message names the configured sample rate and, as "Measured delivery", the rate at which data actually arrived (that line is missing when no data arrived at all). If that is clearly below what the settings need, the USB link cannot carry them: lower the sample rate, use fewer channels or another USB port.
- The data captured up to that point stays in the page, but it may be incomplete or wrong. Capture again after changing the setting.

**The MCP server does not show up in the client**

- Check the configuration file name and path (`mcp.json`, no leading dot) and the JSON syntax; a stray or missing comma breaks parsing.
- Restart the client after saving, then trust the entry under Connectors → Custom connectors.

**An agent call fails**

- `u3logicanalyzer-cli could not be started` means the command line tool is not next to the MCP server; put them in the same directory or point `U3LOGICANALYZER_CLI_PATH` at it.
- A timeout needs a larger `U3LOGICANALYZER_TIMEOUT_SECONDS`; the 30 second default is too short for captures measured in seconds.

**A capture fails with invalid argument**

- The sample rate is not one the device supports. List them with `u3logicanalyzer-cli --show` or `show_driver_details`.

**The interface is in Chinese**

- The language was set to Chinese manually. Go to Help → Settings → "User interface language" and select English. On macOS the application name in the menu bar and in the Dock follows the system language and is independent of that setting.

**macOS refuses to open the application because the developer cannot be verified**

- The application is not notarised, so this is expected. Right-click the icon in Finder and choose "Open", or use "Open Anyway" under "System Settings → Privacy & Security". The confirmation is needed once.

**On macOS the disk image window does not close after the application has been dragged into "Applications"**

- The system performs no further action once the copy finishes. Eject the image manually, with the eject button next to the disk image in the Finder sidebar or with ⌘E.

**A low-memory notice appears at startup**

- The application checks free memory at startup and asks for confirmation below 4 GB. Close some programs or confirm to continue.
