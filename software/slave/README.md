# Slave

The firmware for one node: an RP2040 driving one round GC9A01 display. All nodes run the same binary, on the [cluster PCB](../../pcb/cluster-pcb/README.md) and on the [node PCB v1](../../pcb/node-pcb/README.md). The base principles are in the [software README](../README.md).

## Contents

- [Overview](#overview)
- [File map](#file-map)
- [Data flow](#data-flow)
- [Addressing](#addressing)
- [Firmware update](#firmware-update)
- [Build and flash](#build-and-flash)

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

1. `bus_rx` collects bytes until a frame is complete. Broken frames and frames for other nodes are dropped.
2. From `CLOCK_UPDATE`, it copies only the angles of its own node.
3. It writes the new state into the mailbox. A newer value replaces an older one that was not drawn yet.
4. Core 1 copies the mailbox once per loop. `renderer` decides which screen is shown: a running update first, then errors, then the diagnostic screen, then the clock or the widget.
5. `clock_face` or `widget_view` draws into the frame buffer and sends only the parts that changed to the display. A full screen takes about 25 ms, too long for 60 FPS.

If no new data arrives, the screen keeps the last state.

**A widget is a list of elements**, for example a text at a position. The slave draws them without knowing what they mean. The master composes the widgets.

**The diagnostic screen** shows the address, the firmware version and two counters. They tell where a stutter comes from: `lost` counts frames that never arrived (the bus), `skipped` counts angles that were never drawn (the node).

Details are in the headers: all screens in [`renderer.h`](src/renderer.h), the checks in [`bus_rx.h`](src/bus_rx.h).

## Addressing

All nodes run the same firmware, and none of them has an address switch. Each node finds its address by itself at boot, over a separate wire: the ADDR chain.

The master tells the first node "you are row 0, position 0" and how long every row is. The node takes this address and passes the next one on to its neighbour. The first node of a row also passes the start of the next row on. So every node learns its place from the node before it.

The messages are repeated every 100 ms, so the boot order does not matter. A node without a valid address shows "No address" and tells the nodes behind it.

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

`TRUNK` goes to the first node of a row, `ROW` to all others. The exact rules are in [`address.h`](src/address.h), the frames in [`protocol.h`](../shared/protocol.h).

**Pins**

| Pin | GPIO | Cluster PCB | PCB v1 | Job |
| --- | --- | --- | --- | --- |
| `ADDR_IN` | 9 | Node 0: J3 or J6. Nodes 1 and 2: from the node before | J3 | Receives `TRUNK` or `ROW` |
| `ADDR_OUT` | 10 | Nodes 0 and 1: to the next node. Node 2: J2 | J2 | Sends `ROW` along the row |
| `ADDR_ROW_OUT` | 11 | Node 0: J7, net `ADDR_BACK_OUT`. Nodes 1 and 2: unconnected | J3, net `SPARE_IN` | First node of a row only: sends `TRUNK` to the next row |
| `SPARE` | 8 | Unconnected | J2, net `SPARE_OUT` | Not used, always an input |

## Firmware update

The master broadcasts a new slave image over RS485, and all nodes update at the same time. So they always run the same firmware.

1. The image arrives in small chunks. Each node writes them to its flash. A missed chunk comes again in the next round.
2. When the image is complete, the node checks it and shows "ready".
3. The master sends the install command. Every node installs the image and reboots.

The node never answers, its screen is the only feedback. It shows a progress bar, "ready", "failed" or "too big".

**The format of the update frames is frozen.** A newer master can therefore update a slave of any older version.

The details are in [`update.h`](src/update.h).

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
