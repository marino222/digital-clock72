# Slave

The firmware for one node: an RP2040 driving one round GC9A01 display. All nodes run the same binary, on the [cluster PCB](../../pcb/cluster-pcb/README.md) and on the [node PCB v1](../../pcb/node-pcb/README.md). The base principles are in the [software README](../README.md).

## Contents

- [Overview](#overview)
- [File map](#file-map)
- [Data flow](#data-flow)
- [Addressing](#addressing)
- [Firmware update](#firmware-update)
- [Build and flash](#build-and-flash)
- [Open points](#open-points)

## Overview

The slave is dumb. It learns its address from the ADDR chain, picks its own slot out of the master's broadcast and draws it. It never transmits on RS485. A new firmware also arrives over the bus.

The work is split across the two cores. Core 0 talks to the outside: RS485, the ADDR chain and the firmware update. Core 1 owns the display. They meet in the mailbox. It holds the current state, not messages. Core 0 applies every message to it. Core 1 copies it once per loop.

```mermaid
flowchart LR
  subgraph core0 [Core 0]
    address
    bus_rx
    update
    diagnostics
  end
  subgraph core1 [Core 1]
    renderer
    status_view
    clock_face
    widget_view
    backlight
  end
  ADDR_IN([ADDR_IN]) --> address
  address --> ADDR_OUT([ADDR_OUT])
  address --> ADDR_ROW_OUT([ADDR_ROW_OUT])
  RS485([RS485]) --> bus_rx
  address -- slot --> bus_rx
  address -- address --> mailbox[(mailbox)]
  bus_rx -- state --> mailbox
  bus_rx -- update frames --> update
  update <--> LittleFS[(LittleFS)]
  update -- progress --> mailbox
  mailbox --> renderer
  renderer --> status_view
  renderer --> clock_face
  renderer --> widget_view
  renderer --> backlight
  bus_rx -. counters .-> diagnostics
  diagnostics -. counters .-> renderer
```

Dotted: counters without a lock, each written by one core only.

## File map

Each module is a `.h`/`.cpp` pair. The header is its interface.

| Module / file | Job | Core |
| --- | --- | --- |
| `main.cpp` | Startup and the two loops. Only connects the modules | both |
| `board.h` | Pins and constants | – |
| `LGFX_Config.hpp` | Display config for LovyanGFX | – |
| `include/fonts/` | Fonts for widget text: Noto Sans Bold, 4 sizes. ASCII, Latin-1, `€`. Generated, do not edit | – |
| `tools/gen_font.py` | Generates the fonts from a TTF: `python3 gen_font.py <ttf> <px> <name> <out.h>` | – |
| `tools/build_stamp.py` | Build time as `BUILD_DATE`/`BUILD_TIME`, the firmware version. Run by `platformio.ini` | – |
| `address` | ADDR chain: receive, check, forward, repeat | 0 |
| `bus_rx` | RS485 bytes → frame. Update frames to `update`, then version check, picks its own slot | 0 |
| `update` | Firmware update: chunks → file in LittleFS, CRC32, install via the OTA bootloader | 0 |
| `mailbox` | Hand-over between the cores, holds the current state | both |
| `renderer` | Decides what is on screen and calls the matching view. Owns the display and the frame buffer, and lends both to the views | 1 |
| `status_view` | Draws the text screens: update, version error, no address, diagnostics, waiting | 1 |
| `clock_face` | Draws the clock hands | 1 |
| `widget_view` | Draws a widget: the elements from `WIDGET_INIT`, their content from `WIDGET_UPDATE`. So far only `ELEMENT_TEXT` | 1 |
| `backlight` | PWM on GPIO21, brightness from `CMD_DISPLAY` | 1 |
| `diagnostics` | Counters `lost` and `skipped` for the diagnostic screen. Written on core 0, read on core 1 | 0 |

The protocol comes from [`shared/protocol.h`](../shared/protocol.h).

## Data flow

From a byte on the bus to a pixel on the screen:

1. `bus_rx` collects bytes until `0x00` and decodes the frame. Bad frames are dropped. An update frame goes to `update`, whatever the version and the address. See [Firmware update](#firmware-update).
2. A frame with an unknown protocol version is not used. The screen shows the version error.
3. `bus_rx` drops every frame while the node has no address, and frames for other nodes. From `CLOCK_UPDATE` it copies only this node's slot. A gap in the sequence counter counts as `lost`.
4. `bus_rx` applies the frame to the state in the mailbox. A newer value replaces an older one that was not drawn yet. Nothing is lost, because every value is complete. Angles replaced before core 1 drew them count as `skipped`. A new `WIDGET_INIT` clears the content of every element. The same init repeated keeps it.
5. Core 1 copies the mailbox once per loop and hands it to the renderer.
6. The renderer draws what has the highest priority:

| Priority | Condition | Screen |
| --- | --- | --- |
| 0 | Firmware update running | "Update" with progress bar, "ready", "failed" or "too big" |
| 1 | Unknown protocol version | "Protocol vX, expected vY" |
| 2 | No valid address | "No address" |
| 3 | `CMD_DIAGNOSTIC` = 1 | `Node #slot`, then row, pos, `lost`, `skipped` and the firmware version |
| 4 | Last init was `CLOCK_INIT` and angles have arrived, or last init was `WIDGET_INIT` | Clock or widget |
| 5 | Address known, nothing to draw yet | "..." and the firmware version |

If no new data arrives, the screen keeps the last state.

**Diagnostic screen.** The master can turn it on for one node (target = slot) or for all (broadcast). It answers one question: when the hands stutter, is it the bus or the node?

| Counter | Counts | Points to |
| --- | --- | --- |
| `lost` | Gaps in the sequence counter | The bus: cable, connector, termination |
| `skipped` | Angles never drawn | The node: drawing too slow |

Both count from the moment `CMD_DIAGNOSTIC` changes from 1 to 0. So the diagnostic screen shows what happened while the clock or widget was on. A counter is redrawn at most once per second, and only if it changed. A switch of screen can count 1 skip: the full redraw takes longer than one frame. So after a reboot, `skipped` already shows a few. Switching `CMD_DIAGNOSTIC` to 1 and back to 0 starts a clean count.

**Clock.** Each `CLOCK_INIT` draws both hands once into a small image, pointing up. Every frame, `clock_face` turns the images to their angles in the frame buffer and pushes only two boxes: old and new position of each hand. That keeps 60 FPS. A new `CLOCK_INIT` or a switch from another screen pushes the full screen once (~25 ms), so it can count 1 skip. The frame buffer (115 KB) is allocated once at boot and shared with the widget, because a new allocation per mode switch could fail on split-up RAM.

**Widget.** The slave does not know what a widget means. It draws a list of up to 8 elements on `bgColor`. The init sets each element's type, place and look. An update sets its content. The master's widget engine composes the widgets.

| Case | What the slave does |
| --- | --- |
| Unknown element type | Skips the element and draws the rest |
| Unknown font or alignment | `FONT_SMALL`, `ALIGN_MIDDLE_CENTER` |
| `elementId` ≥ `elementCount` | Ignores the update |
| Content not received yet, or length 0 | Draws nothing for this element |
| Character the font lacks | A gap. The fonts cover ASCII, Latin-1 (`°`, umlauts, …) and `€` |
| Text past the screen edge | Cut off. The layout is the master's job |

Only the box of a changed element is redrawn, so the rest of the screen does not blink. The box is drawn in the frame buffer, with every element that touches it, and then pushed. The clock and the widget share the one frame buffer, because only one of them is on screen.

## Addressing

The address is the node's position in the ADDR chain. The master maps it to a place on the grid. On the cluster PCB, the trunk plugs directly into the first cluster of every row (J6 in, J7 out).

Three frames travel on the ADDR wire, as a `SerialPIO` UART at 9600 baud. All are COBS-encoded with an XOR checksum.

| Frame | Content | Received by |
| --- | --- | --- |
| `TRUNK` | row, row count, row lengths | The first node of a row |
| `ROW` | row, pos, slot, row length | All other nodes |
| `NONE` | no content | Sent by a node without a valid address |

Every node follows the same rule:

- **Receives `TRUNK(k, lengths)`:** it is row k, pos 0. Its slot is the sum of the lengths of rows 0 to k-1. It sends `ROW(k, 1, slot+1, len)` on `ADDR_OUT` and `TRUNK(k+1, lengths)` on `ADDR_ROW_OUT`.
- **Receives `ROW(r, p, s, len)`:** it takes row, pos and slot. It sends `ROW(r, p+1, s+1, len)` on `ADDR_OUT`. `ADDR_ROW_OUT` stays an input.
- **Has no valid address:** it sends `NONE` on `ADDR_OUT`. The nodes behind it then have none either.

Outgoing frames are repeated every 100 ms, so boot order does not matter. The master sends `TRUNK(0, lengths)` from its layout setting.

Example: the 2×2 as two rows of two.

```mermaid
flowchart LR
  M[Master] -- "TRUNK(0)" --> T1((T1))
  T1 --> A["row 0 · pos 0<br>slot 0"]
  A -- "ROW(0,1,1)" --> B["row 0 · pos 1<br>slot 1"]
  A -- "TRUNK(1)" --> T1
  T1 --> T2((T2))
  T2 --> C["row 1 · pos 0<br>slot 2"]
  C -- "ROW(1,1,3)" --> D["row 1 · pos 1<br>slot 3"]
```

A node shows "No address" and sends `NONE` when:

- it receives `NONE`
- the protocol version differs
- row ≥ row count, pos ≥ row length, or slot ≥ 72
- the row lengths add up to more than 72

A frame with a bad checksum is noise. It is dropped, and the address stays.

The address is not stored in flash. It is found again at every boot. A newer valid frame replaces it. On silence it is kept.

**Pins**

| Pin | GPIO | Cluster PCB | PCB v1 | Job |
| --- | --- | --- | --- | --- |
| `ADDR_IN` | 9 | Node 0: J3 or J6. Nodes 1 and 2: from the node before | J3 | Receives `TRUNK` or `ROW` |
| `ADDR_OUT` | 10 | Nodes 0 and 1: to the next node. Node 2: J2 | J2 | Sends `ROW` along the row |
| `ADDR_ROW_OUT` | 11 | Node 0: J7, net `ADDR_BACK_OUT`. Nodes 1 and 2: unconnected | J3, net `SPARE_IN` | First node of a row only: sends `TRUNK` to the next row |
| `SPARE` | 8 | Unconnected | J2, net `SPARE_OUT` | Not used, always an input |

## Firmware update

The master broadcasts a new slave image over RS485. Every node takes it, so all nodes stay on the same binary. The node never answers: its screen is the only feedback.

The update frames (`UPDATE_CHUNK`, `UPDATE_INSTALL`) have a frozen format and their own marker in byte 0. `bus_rx` checks for them before the version, so a slave of any version can be updated by a master of any later version. See [`protocol.h`](../shared/protocol.h), "FIRMWARE UPDATE".

| Event | What `update` does | Screen |
| --- | --- | --- |
| Chunk of a new image (other CRC32) | Deletes the old file, starts at chunk 0 | Progress bar |
| Chunk = the expected one | Appends it. Every 16 chunks (4 KB) go to flash in one write | Bar moves once per 4 KB |
| Any other chunk | Ignored. It comes again in the master's next round | – |
| Last chunk written | Reads the file back, CRC32. Match: ready. No match: starts again at chunk 0 | "ready" |
| Image larger than LittleFS | Ignores the chunks | "too big" |
| `UPDATE_INSTALL`, ready | OTA bootloader copies the file over the firmware (gzip is unpacked), reboot | "..." with the new version |
| `UPDATE_INSTALL`, incomplete | Drops the file | "failed" |
| Normal frame | The update is over: drops an unfinished file | Normal screens |

**No reception while writing.** LittleFS turns the interrupts off and stops core 1 for every flash write: up to 119 ms per 4 KB on PCB v1. The master pauses after every 16 chunks for this. Without the 4 KB buffer every chunk would need its own pause.

**A freshly updated node ignores `UPDATE_INSTALL`.** The master still sends it for a few seconds while the nodes reboot. Reporting "failed" there would be wrong.

**Flash layout** (2 MB): OTA bootloader, ~1 MB firmware, 1 MB LittleFS for the image. The image is the gzip of `firmware.bin`, today ~126 KB.

**Version:** the build time, e.g. `2026-12-01 21:49`, from `tools/build_stamp.py`. Shown on "..." and the diagnostic screen. After an update, the master waits ~10 s before normal frames, so the result stays on the array: "..." with the new version, or "failed".

## Build and flash

| Env | Upload |
| --- | --- |
| `pico` | USB (BOOTSEL), PCB v1 only |
| `pico_swd` | CMSIS-DAP on J4. On the cluster PCB one header per node: J4, J104, J204 |
| `bus` | Over the bus, all nodes at once: [`tools/bus_update.py`](tools/bus_update.py) sends the image to the master over USB |

```
pio run -d software/slave -e pico_swd -t upload     # build and flash
pio run -d software/slave -e bus -t upload          # all nodes over the bus
pio test -d software/slave -e native                # unit tests on the PC
```

All nodes get the same binary. The address comes from the ADDR chain, not from the build. The slave has no USB output.

SWD is needed once per node: for the first firmware with the `update` module, and again whenever the flash layout in `platformio.ini` changes. After that, updates go over the bus.

## Open points

- Fonts: 1 bit per pixel, the pixels are visible up close. Define a few nicer standard fonts later. Smoothed fonts (8 bit) would only change the slave, at about 500 KB of flash.
- Tearing: the panel has no TE pin. A hand bends briefly once per turn, always at about 270° on every node (rotation 1, 60 Hz). The panel's scan line sits at almost the same place at every write. Test in one test project: software rotation (panel at rotation 0, angle offset), and a panel refresh rate far from 60 Hz.
