# CH32H417 Logic Analyzer USB Protocol

[中文](protocol.zh_CN.md) · [Back to README](../README.md)

This document describes the USB interface of the WeAct Studio CH32H417 logic analyzer (USB 3.0, 16 channels at 200 MHz, with two analog inputs on the models that have them): endpoints and packet formats, the command set, the sample-data layout, how sample rates are encoded, and what threshold and trigger mean for this device. The intent is that a third party can implement a host from this document alone, without reading the driver in this repository.

It describes interface facts only. The code and firmware in this repository are GPL-3.0; a host written from this document copies no code and is not affected by that licence.

This document describes the current firmware, that is, software version 2 as returned by command `0xAC`. Firmware reporting software version 1 answers with shorter payloads and has neither the board key nor the indicator brightness command; those differences are noted in the relevant sections. The protocol does not change with a minor version number, so a host should go by the version it reads rather than assume a particular release.

## 1. USB topology

| Item | Value |
| --- | --- |
| Vendor ID | `0x1A86` |
| Product ID | `0x5537` (the same on the high-speed and the SuperSpeed path) |
| Configurations | 1 |
| Interface | 1, interface number 0, no alternate setting |
| Endpoints | 6, all Bulk (`bmAttributes = 0x02`), three pairs |

| Endpoint | Direction | Use | Packet size, USB 2.0 high speed | Packet size, USB 3.0 SuperSpeed |
| --- | --- | --- | --- | --- |
| `0x01` / `0x81` | OUT / IN | Commands and command replies | 512 | 1024, `bMaxBurst = 0x0F` |
| `0x02` / `0x82` | OUT / IN | Logic sample stream | 512 | 1024, `bMaxBurst = 0x0F` |
| `0x03` / `0x83` | OUT / IN | Analog sample stream | 512 | 1024, `bMaxBurst = 0x0F` |

The device operates on the high-speed and SuperSpeed links only. The second configuration set in its descriptors, with 64-byte packets, is the other-speed descriptor a high-speed device is required to provide; it does not mean full-speed operation is supported.

The OUT direction of `0x02` and `0x03` is unused by the current firmware; the endpoints are declared but nothing is ever sent to them. The device reports a vendor-specific class (`bDeviceClass = 0xFF`, interface class likewise) and has no HID or CDC interface, so a host has to reach it through libusb, WinUSB or the platform equivalent.

The device carries two sets of descriptors: `bcdUSB` is `0x0200` on the high-speed path and `0x0300` on the SuperSpeed path, with the same VID and PID on both. After enumeration the host must read `bcdUSB` (device descriptor, offset 2 to 3, little endian) to know which link it is on, because the sample-rate table and the way it is indexed depend on it (section 4). The SuperSpeed path uses a single SuperSpeed differential pair; there is no link aggregation.

The device descriptor is readable about 50 ms after power-up; a host that reads descriptors right after enumeration should allow for that delay.

## 2. Command channel

Commands and replies travel on `0x01` / `0x81` in fixed-size packets, one reply per command.

A host-to-device command packet is always 64 bytes:

| Offset | Size | Meaning |
| --- | --- | --- |
| 0 | 1 | Command code |
| 1 | 1 | Data length `len`, 0 to 62 |
| 2 | `len` | Command data |
| 2+`len` | rest | Zero padding |

The 64 bytes must be written even when the command carries no data.

A device-to-host reply is always 32 bytes on the wire; the meaningful length comes from byte 1:

| Offset | Size | Meaning |
| --- | --- | --- |
| 0 | 1 | Command code ORed with `0x10`, that is, the reply code |
| 1 | 1 | Length field = 1 (status byte) + number of payload bytes |
| 2 | 1 | Status, `0x00` means success |
| 3 | payload | Command-specific data |

The status byte is currently always `0x00`; non-zero values are reserved for later firmware as a failure flag and should be treated as a failed command. An unknown command is answered with command code `0xFA`, length field 1 and status `0x00`, without payload.

The following commands produce no reply and a host must not wait for one: start acquisition `0xA2`, stop acquisition `0xA3`, start analog acquisition `0xA8`, stop analog acquisition `0xA9`, enter upgrade mode `0xAE`.

Host responsibility: the command endpoint may still hold a reply that a previous session never read (an acquisition that ended abnormally, for instance). Drain that endpoint with a short timeout before starting a new configuration sequence, otherwise later commands read replies that belong to earlier ones.

## 3. Command set

### 3.1 Logic acquisition

| Command | Reply | Data (host to device) | Payload (device to host) |
| --- | --- | --- | --- |
| `0xA0` set acquisition parameters | `0xB0` | 3 bytes: sample width, divider index, key-stop enable | none |
| `0xA1` set threshold | `0xB1` | 2 bytes: 16-bit DAC value, high byte first | none |
| `0xA2` start acquisition | none | none | — |
| `0xA3` stop acquisition | none | none | — |
| `0xA4` read acquisition parameters | `0xB4` | none | 3 bytes: sample width, divider index, key counter |
| `0xA5` read threshold | `0xB5` | none | 2 bytes: 16-bit DAC value, high byte first |

The three bytes of `0xA0`:

| Offset | Meaning |
| --- | --- |
| 0 | Sample width: `0x08` for 8 channels (1 byte per sample), `0x10` for 16 channels (2 bytes per sample) |
| 1 | Divider index, see section 4 |
| 2 | 1 lets the board key end this capture, 0 ignores it; version 1 firmware ignores this byte |

The third payload byte of `0xA4` is the current value of the key counter. Version 1 firmware returns only 2 bytes; a host should decide from the payload length whether the counter exists.

### 3.2 Analog acquisition

| Command | Reply | Data | Payload |
| --- | --- | --- | --- |
| `0xA6` set parameters | `0xB6` | 2 bytes: width (`0x08` or `0x0A`), divider index | none |
| `0xA7` set channel | `0xB7` | 1 byte: 0 for channel 0, 1 for channel 1 | none |
| `0xA8` start | none | none | — |
| `0xA9` stop | none | none | — |
| `0xAA` read parameters | `0xBA` | none | 2 bytes: width, divider index |
| `0xAB` read channel | `0xBB` | none | 1 byte: channel number |

The two analog channels cannot be captured at the same time because of the DMA configuration; a host should enable one at a time.

Analog acquisition is a model feature, not every model has it. The command set is the same, but only a model with the analog front end has channels to capture. The protocol has no capability query, so a host has to know the model it is talking to (the software in this repository tells them apart by serial number prefix).

### 3.3 Miscellaneous

| Command | Reply | Data | Payload |
| --- | --- | --- | --- |
| `0xAC` read version | `0xBC` | none | 2 bytes: software version, bootloader version |
| `0xAE` enter upgrade mode | none | none | — |
| `0xAF` set indicator brightness | `0xBF` | 1 byte: 0 to 100 (percent), values above 100 are clamped | none |

The software version is currently 2. The board key and the brightness command exist from version 2 onwards. The second payload byte is the bootloader version; 0 means the image was not started by a bootloader (a debugger download, for example). It is not a board revision.

`0xAE` only writes an upgrade flag to memory and resets, after which the device enumerates again in upgrade mode; the protocol used to download a firmware image belongs to the bootloader and is out of scope here.

## 4. Sample rates

The device does not take a rate in hertz. The second byte of `0xA0` (offset 1) is a divider index, and the device looks it up in its own table to obtain the actual rate. The index must fall in the range valid for the current link and channel count; anything outside lands in the default branch of the firmware and samples at 4 MHz, with no error returned. A host cannot detect the mistake afterwards and has to validate the index before sending it.

### 4.1 USB 3.0 SuperSpeed

Index and rate correspond one to one, 25 entries:

| Index | Rate | Index | Rate |
| --- | --- | --- | --- |
| `0x00` | 200 MHz | `0x0D` | 78.125 MHz |
| `0x01` | 187.5 MHz | `0x0E` | 75 MHz |
| `0x02` | 175 MHz | `0x0F` | 68.75 MHz |
| `0x03` | 162.5 MHz | `0x10` | 50 MHz |
| `0x04` | 156.25 MHz | `0x11` | 40 MHz |
| `0x05` | 150 MHz | `0x12` | 30 MHz |
| `0x06` | 137.5 MHz | `0x13` | 20 MHz |
| `0x07` | 125 MHz | `0x14` | 16 MHz |
| `0x08` | 112.5 MHz | `0x15` | 12 MHz |
| `0x09` | 100 MHz | `0x16` | 8 MHz |
| `0x0A` | 93.75 MHz | `0x17` | 6 MHz |
| `0x0B` | 87.5 MHz | `0x18` | 4 MHz |
| `0x0C` | 81.25 MHz | | |

### 4.2 USB 2.0 high speed

Under USB 2.0 the meaning of the index does not change, but the firmware adds `0x11` before the lookup, and `0x02` more in 16-channel mode. The rates therefore come from the tail of the same table:

| 8 channels: index | Table position | Rate | 16 channels: index | Table position | Rate |
| --- | --- | --- | --- | --- | --- |
| `0x00` | `0x11` | 40 MHz | `0x00` | `0x13` | 20 MHz |
| `0x01` | `0x12` | 30 MHz | `0x01` | `0x14` | 16 MHz |
| `0x02` | `0x13` | 20 MHz | `0x02` | `0x15` | 12 MHz |
| `0x03` | `0x14` | 16 MHz | `0x03` | `0x16` | 8 MHz |
| `0x04` | `0x15` | 12 MHz | `0x04` | `0x17` | 6 MHz |
| `0x05` | `0x16` | 8 MHz | `0x05` | `0x18` | 4 MHz |
| `0x06` | `0x17` | 6 MHz | | | |
| `0x07` | `0x18` | 4 MHz | | | |

The two columns differ only in where the host starts: it sends the position within its own table, and the offset is added by the firmware.

### 4.3 Analog acquisition

The analog channel shares the same index encoding but starts at a different entry: the host sends the position in its own table plus 3. The rate is `400 MHz ÷ (divider value + 1) ÷ 5`.

| Table position | Divider value | Rate |
| --- | --- | --- |
| 0 | 3 | 20 MHz |
| 1 | 4 | 16 MHz |
| 2 | 5 | 13.33 MHz |
| 3 | 6 | 11.43 MHz |
| 4 | 7 | 10 MHz |

## 5. Sample data stream

After an acquisition starts, logic samples arrive continuously on `0x82` and analog samples on `0x83`. The stream has no header, no length field and no separator: the device packs sample values at the sample width and copies them to the endpoint. Block boundaries and transfer boundaries are decided by internal buffering, so a host must not treat one transfer as one unit of data.

| Mode | Bytes per sample | Bit to channel |
| --- | --- | --- |
| 8 channels | 1 | `bit0` to `bit7` are CH0 to CH7 |
| 16 channels | 2, little endian | `bit0` to `bit7` of the low byte are CH0 to CH7; `bit0` to `bit7` of the high byte are CH8 to CH15 |

The sample width is chosen by the host in `0xA0` and is independent of how many channels the device has; in 8-channel mode only the low byte is uploaded. The firmware does not reorder sample values; the bit mapping follows from the width mode of the parallel capture interface.

Analog data: one byte per sample in 8-bit mode; two bytes per sample in 10-bit mode, little endian, with only the low 10 bits significant.

A host must round the received byte count down to a whole number of samples and drop the trailing partial sample, otherwise every sample after it is shifted.

Stopping and failures:

- After `0xA3` the device stops uploading, and the firmware resets the buffer of the parallel capture interface.
- The device buffers 16 blocks of 16 KiB each, 256 KiB in total (eight blocks on each of the two UHSIF lines). At 200 MHz x 8 channels (200 MB/s) they fill in about 1.3 ms; at 200 MHz x 16 channels (400 MB/s) in about 0.66 ms. If the host stops draining and those blocks fill, the device stops the acquisition and rewinds its pointers on its own, without sending any notification; a host can only infer it from data no longer arriving.
- A timeout of about 500 ms without data is the recommended test: if nothing arrives and the capture is not due to end, the device has stopped.
- Send the stop command once per acquisition. Repeated stop commands while the device is already idle lead to abnormal behaviour.

## 6. Threshold

The threshold is the reference level of the input comparator, set by an on-chip DAC; it is not a software comparison. The two bytes of `0xA1` form a 16-bit value, high byte first, which is written to the DAC. Bit 15 selects one of two encodings:

| Bit 15 | Encoding | Meaning of the low byte | Conversion |
| --- | --- | --- | --- |
| set (`0x8000`) | direct mode | buffer-board input voltage × 10, 10 to 33 | DAC code = `4095 − value × 4095 ÷ 33`; 10 is 1.0 V and 33 is 3.3 V |
| clear | divider mode | table parameter, 0 to 1024 | the firmware maps it through its voltage table to a DAC code, corresponding to 0.8 V to 2.3 V at the pins; out-of-range values are clamped to the ends |

Direct mode is for boards with a buffer front end: the host gives the voltage at the buffer input. Divider mode gives the level at the comparator pins. Both end up in the same DAC, so only one of them may be used in a single configuration; mixing them means the value written last wins.

After power-up the firmware sets the DAC to the 2.3 V entry of divider mode. A `0xA5` read at that point returns 0, and 0 is not a level; a host must not decode it into a voltage.

`0xA5` returns the last 16-bit value written, undecoded, high byte first. A host must assemble it big-endian.

## 7. Trigger and pre-trigger

The firmware has no hardware trigger. After `0xA2` the device samples and uploads continuously, and triggering happens entirely in the host:

- The host compares the trigger condition against the stream sample by sample, and hands data to the application from the point where it matched.
- Pre-trigger depth = pre-trigger percentage × samples per frame, in samples. When the condition matches, the host counts that many samples before the match point as part of the frame, so the right side of the trigger still has a full frame behind it.
- When pre-trigger is requested the host must fill the pre-trigger window before it starts comparing; otherwise a signal that is already at the trigger level matches immediately, the pre-trigger data is empty and the trigger marker lands at the very left edge of the view.
- Samples per frame and the number of frames are host bookkeeping: the device has no concept of a frame, and frame begin and end are only the host cutting the continuous stream.

"Pre-trigger" therefore means the host keeps the samples that arrived before the trigger point; it is not data buffered by the device. A power loss or a broken link loses the pre-trigger window with everything else.

## 8. Board key and indicator

The board has one physical key, and the firmware only counts presses:

- The third payload byte of `0xA4` is that counter, incremented on every short press and wrapping at 255. It starts at 0 after power-up.
- The host keeps the value it read last; inequality means a press happened in between. A counter rather than a level, because a short press is over long before the next poll.
- If byte 2 of `0xA0` is 1, a press during a capture stops the acquisition on the device side, and the host only sees the data stop.
- The same command is used for polling. A host should not wait the acquisition timeout (500 ms) for it on the thread that draws the window, but use a much shorter timeout (about 20 ms) and skip the poll when it expires.

Indicator brightness is set by `0xAF` in percent, 0 to 100, clamped by the firmware. The default after power-up is 20%.

## 9. Sequence of one acquisition

1. Enumerate, read `bcdUSB` and the device descriptor, decide which link mode is in use.
2. Open interface 0 and drain the command endpoint.
3. `0xAC` to read the version and decide whether the key and brightness features exist.
4. Optionally `0xAF` to set indicator brightness.
5. Optionally `0xA1` to set the threshold, using divider mode or direct mode, never both.
6. `0xA3` once, to make sure the device is idle.
7. `0xA0` with sample width, divider index and key-stop enable, then wait for the reply.
8. `0xA2`, then keep reading `0x82`.
9. After the frame is complete or the user aborts, send `0xA3` and drain the command endpoint for the next acquisition.

Analog acquisition replaces steps 7 and 8 with `0xA6`, `0xA7` and `0xA8`, and reads `0x83`.

This is the device side only. The host side, with its threads, buffers and the software trigger, is in [acquisition-sequence.md](acquisition-sequence.md).

## 10. Implementation notes

- Command packets must be written as 64 bytes and replies read as whole packets; do not shorten either to the meaningful length.
- The divider index is tied to the link mode and the channel count. Using a SuperSpeed index over USB 2.0 gives a wrong actual rate and no error.
- Do not send unrelated commands during an acquisition; command handling and data upload share the same internal state.
- The device stops silently when its buffer fills, so a host needs the timeout, otherwise the interface waits for data that will never come.
- Host read speed is a hard constraint: slow draining causes the device-side overflow and the silent stop described above.

## Appendix: correspondence with the firmware source

The firmware source is not part of this repository. The statements above correspond to these files:

| File | Content |
| --- | --- |
| `usb_desc.c` | device, configuration, endpoint and string descriptors, VID/PID and packet sizes |
| `ch32h417_logic.h` | command codes, the `0x10` reply flag, software version, parameter field layout |
| `ch32h417_logic.c` | command handling, sample-rate divider table, DAC and threshold conversion, key counter, data upload |
| `ch32h417_uhsif.c` | width mode and clock divider setup of the parallel capture interface |

The corresponding implementation in this repository lives in `libsigrok/src/hardware/wch-ch32h417-libusb/` (`protocol.h`, `protocol.c`, `api.c`) and can be used for cross-checking. Copying from it instead of implementing from this document brings GPL-3.0 with it.
