# Master

The firmware of the master: an ESP32-S3 that decides what the whole array shows and broadcasts it to all nodes over RS485. It also runs on a classic ESP32. Its board is the [master PCB](../../pcb/master-pcb/README.md). The base principles are in the [software README](../README.md).

## Contents

- [Overview](#overview)
- [File map](#file-map)
- [Data flow](#data-flow)
- [Grid and orientation](#grid-and-orientation)
- [Firmware update of the slaves](#firmware-update-of-the-slaves)
- [USB commands](#usb-commands)
- [Build and flash](#build-and-flash)
- [Open points](#open-points)

## Overview

The master decides, the slaves draw. The work is split across the two cores:

- **Core 0 decides** and talks to the outside: USB, later Wi-Fi and the web UI. It stores the settings in NVS (the ESP32's key-value store in flash).
- **Core 1 sends**, every 16.7 ms. It computes the hand angles for this moment and puts them on the bus. It never waits for core 0.

They meet in the mailbox. Like on the slave, it holds state, not messages: the settings, the current motion, and per node the mode, the widget and the diagnostic mode. Core 1 copies it when it changed.

**Grid position and address.** Every node has two numbers. Above the mailbox a node is named by its **grid position** (x, y): x from the left, y from the top. Below the mailbox it is named by its **address** n: its slot in the protocol, the number its diagnostic screen shows. `grid_map` on core 1 is the only translator. A node is never named by a bare number.

```mermaid
flowchart LR
  subgraph core0 [Core 0: decide, nodes by grid position]
    usb_cmd
    web_ui["web_ui (later)"]
    wifi["wifi (later)"]
    time_source["time_source (later)"]
    sysclock[(system clock)]
    clock_engine
    widget_engine
    settings
  end
  subgraph core1 [Core 1: send every 16.7 ms, nodes by address]
    clock_animator
    grid_map
    scheduler
    bus_tx
    addr_tx
    update_tx
  end
  USB([USB]) --> usb_cmd
  Browser([Browser]) -.-> web_ui
  usb_cmd --> settings
  usb_cmd --> clock_engine
  usb_cmd --> widget_engine
  web_ui -.-> settings
  web_ui -.-> clock_engine
  web_ui -.-> widget_engine
  settings <--> NVS[(NVS)]
  time_source -.-> sysclock
  sysclock --> clock_engine
  sysclock --> widget_engine
  settings --> mailbox[(mailbox)]
  clock_engine -- motion --> mailbox
  widget_engine -- widget per node --> mailbox
  mailbox -- motion --> clock_animator
  mailbox -- state by grid position --> grid_map
  mailbox -- layout --> addr_tx
  clock_animator -- angles by grid position --> grid_map
  grid_map -- angles by address --> bus_tx
  grid_map -- state by address --> scheduler
  scheduler -- inits, widgets, diagnostic, display --> bus_tx
  usb_cmd -- checked image --> update_tx
  update_tx --> bus_tx
  bus_tx --> RS485([RS485])
  addr_tx --> ADDR([ADDR])
```

Dotted: later. `wifi` connects the master to the home network for `web_ui` and `time_source`. `time_source` only sets the system clock. Every module on core 0 can read it.

## File map

Each module is a `.h`/`.cpp` pair. The header is its interface.

| Module / file | Job | Core | v1 |
| --- | --- | --- | --- |
| `main.cpp` | Startup, the control task on core 0 and the loop on core 1. Only connects the modules | both | ✅ |
| `include/board.h` | Pins per board (`esp32s3`, `esp32dev`) | – | ✅ |
| `usb_cmd` | Text commands over USB → `settings`, `clock_engine`, `widget_engine`. Receives the update image | 0 | ✅ |
| `web_ui` | The same as `usb_cmd`, from a browser. Calls the same functions | 0 | later |
| `wifi` | Joins the home network. Opens its own access point for the setup if that fails | 0 | later |
| `time_source` | Sets the system clock via NTP, with the time zone | 0 | later |
| `settings` | The user's settings: layout, orientation, rotation, brightness, repeat period. Loads them from NVS at boot, stores every change at once | 0 | ✅ |
| `clock_engine` | Clock mode: decides **what** the hands do and **when**, and writes it as a motion into the mailbox, plus the clock look of every node. v1: `move` and the wave test pattern. Later: the digits at every minute | 0 | ✅ |
| `widget_engine` | Widget mode: builds the widget of one node: elements, where they sit on the display, fonts, texts | 0 | ✅ |
| `mailbox` | Hand-over between the cores. Holds state, not messages | both | ✅ |
| `clock_animator` | Clock mode: computes **where** every hand is **now**, from the motion. Holds the last position when a motion ends | 1 | ✅ |
| `grid_map` | Grid position ↔ address, from the layout and the orientation | 1 | ✅ |
| `scheduler` | Remembers what each node last got. Picks the frames for the gap: changes first, then repeats | 1 | ✅ |
| `bus_tx` | RS485: `CLOCK_UPDATE` every 16.7 ms, then the frames from `scheduler`. Sequence counter | 1 | ✅ |
| `addr_tx` | ADDR chain: `TRUNK` every 100 ms, from the layout | 1 | ✅ |
| `update_tx` | Slave update: replaces the normal frames by the update rounds | 1 | ✅ |

The protocol comes from [`shared/protocol.h`](../shared/protocol.h). `clock_engine`, `widget_engine`, `clock_animator`, `grid_map` and `scheduler` touch no hardware and are unit-tested on the PC.

**Why `clock_animator` is on core 1.** Its angles change every frame. On core 0 a Wi-Fi burst could delay them, and the hands would stutter. What changes rarely, the decision, is on core 0 (`clock_engine`).

## Data flow

Two streams leave the mailbox. Both pass `grid_map`:

| Stream | When | Path |
| --- | --- | --- |
| Angles | Every frame | `clock_animator` (by grid position) → `grid_map` → `CLOCK_UPDATE` (by address) |
| State: mode, widget, diagnostic, display | On change | mailbox (by grid position) → `grid_map` → `scheduler` (by address) → its frames |

`scheduler` never sends angles, so it does not need `clock_animator`.

**One frame on core 1**, every 16.7 ms:

1. If the mailbox changed, copy it. `grid_map` sorts the state by address for `scheduler`.
2. `clock_animator` computes the angles of every node at this moment.
3. `grid_map` puts them into `CLOCK_UPDATE`, one slot per node. Widget nodes get angles too: when they switch back to the clock, the hands are already right.
4. `bus_tx` sends `CLOCK_UPDATE` (296 B).
5. `scheduler` fills the gap with at most 1,000 B of other frames.

**Timing on the bus.** 1 Mbaud carries 1,667 B per frame. `CLOCK_UPDATE` always goes first and on time. The 1,000 B budget leaves ~25 % of the frame free. The UART send buffer holds 2 KB, so writing never blocks core 1.

| Case | Load in the gap |
| --- | --- |
| Normal: repeats for 72 nodes | ~100 B per frame |
| Whole array switches to the clock | 2 frames |
| Whole array switches to widgets (72 × ~410 B) | ~30 frames, 0.5 s until the last node has its widget |

**What `scheduler` sends:**

| Frame | To | When |
| --- | --- | --- |
| `CLOCK_INIT` or `WIDGET_INIT` + element texts | Each node, unicast. Only the init of the node's own mode | On change, then every P = 5 s |
| `CMD_DIAGNOSTIC` | Each node, unicast | On change, then every P |
| `CMD_DISPLAY` | Broadcast | On change, then every P |

- **The repeats exist because the slave never transmits.** A node that reboots during operation only gets its state back from a repeat.
- **Only the init of the node's own mode is repeated.** The same `CLOCK_INIT` also switches a widget node back to the clock, and the slave cannot tell a repeat from a switch.
- **Repeats are spread.** A cursor walks through the nodes, so one pass takes P. No burst every 5 s.
- **After a boot or a slave update** every node counts as changed: all go out at once.

**From core 0 to core 1.** `usb_cmd` (later `web_ui`) only calls `settings`, `clock_engine` and `widget_engine`. These three write into the mailbox. Core 1 reads nothing else from core 0. Two exceptions: the diagnostic screen goes from `usb_cmd` to the mailbox directly (it is neither a setting nor content), and the checked update image goes to `update_tx`.

**Motion.** The mailbox holds the current motion, not angles. The angles never cross the cores. A motion is, per node and per hand, a list of up to 4 segments:

| Field | Values |
| --- | --- |
| Kind | to an angle / at a speed |
| Value | ° or °/s |
| Start | absolute, µs since boot |
| Duration | ms, 0 = at once |
| Curve | linear, ease-in-out, bounce, … |
| Direction, extra turns | "to an angle" only: clockwise, counterclockwise or shortest way |

- **A new motion starts from the current angles.** `clock_animator` keeps them. So `clock_engine` never needs to know the angles, and a change from the UI never makes a hand jump.
- **After the last segment** a hand stays at its angle or keeps its speed.
- **Absolute start times** let `clock_engine` plan ahead ("at 12:35:00 go to the new digits"). A delay on core 0 does not delay the movement.
- **A curve is a pure function** in `clock_animator`: progress 0…1 → position, which may overshoot. A new curve needs a master update only.
- **Commands take an optional ramp time and curve.** Without them, a change is sudden.

`clock_engine` writes the next motion, `clock_animator` never asks. The motion is master-internal: changing its shape needs no protocol change.

## Grid and orientation

The grid is exactly as big as the attached array. The layout (nodes per row, the same numbers as in `TRUNK`) sets its size: `[2, 2]` is 2 × 2. Rows of different lengths leave grid positions without a node at the end of the short rows. The grid has at most 72 positions: `layout` refuses more.

The ADDR chain decides which node is row r, pos p. The orientation decides its grid position. Row and pos belong to the ADDR chain only. Grid positions use x and y. Every row starts at the trunk, so there is no snake, and three switches cover every rectangular array:

| Switch | Values |
| --- | --- |
| Rows run | horizontally / vertically |
| Row 0 is | first / last (top / bottom, or left / right) |
| Pos 0 is | first / last (left / right, or top / bottom) |

To check it: the diagnostic screen shows address, row and pos on every node. If node 0 sits in the wrong corner, change the orientation. No rewiring. Widgets keep their grid position: a widget top right stays top right.

## Firmware update of the slaves

The image comes over USB with its CRC32 (`u <size> <crc>`, sent by [`software/slave/tools/bus_update.py`](../slave/tools/bus_update.py)). Core 0 receives it into 4 KB blocks on the heap, while core 1 keeps sending the clock.

1. **Check.** The master computes the CRC32 of what arrived. A mismatch: `error crc`, nothing goes on the bus. Without this check, a byte broken on USB would be broadcast with a matching CRC, and the slaves would install it.
2. **Rounds.** `update_tx` replaces all normal frames. 3 rounds of all chunks. After every 16 chunks (4 KB, one flash write on the slave): 238 ms pause, counted from the last byte on the wire. The pause is measured in [tests/README.md, OTA](../../tests/README.md). `TRUNK` keeps running.
3. **Install.** `UPDATE_INSTALL` every 100 ms for 2 s.
4. **Result.** 10 s silence: the array shows "..." with the new version, or "failed".
5. **Back.** Every node counts as changed, the normal frames resume.

The slave side is in the [slave README](../slave/README.md#firmware-update).

## USB commands

One line per command, one reply line. Every setting is stored in NVS at once. The web UI will call the same functions, and every web UI action gets a USB command too.

| Command | Effect |
| --- | --- |
| `layout 2 2` | Nodes per row. Also the grid size |
| `orient h first first` | Rows `h`/`v`, row 0 `first`/`last`, pos 0 `first`/`last` |
| `rotation 1` | Display rotation 0–3 |
| `brightness 70` | 0–100 %. The master applies the gamma and sends the PWM duty |
| `repeat 5` | Repeat period P in seconds |
| `wave 90 [ms curve]` | Test pattern: wave, hand 1 at 90°/s. Optional ramp: `wave 180 1000 ease`. `wave 0` stops |
| `move 90 180 2000 bounce` | Motion: all hands to 90° and 180° within 2 s |
| `diag 1 0 1` / `diag all 0` | Diagnostic screen on or off, for the node at x = 1, y = 0 or for all |
| `text 1 0 22°C` | Text widget at x = 1, y = 0 |
| `clock 1 0` | That node back to the clock |
| `info` | All settings in one line |
| `u <size> <crc>` | Slave update. Used by `bus_update.py` |

## Build and flash

| Env | Board |
| --- | --- |
| `esp32s3` | ESP32-S3 devkit |
| `esp32dev` | Classic ESP32 dev board |
| `native` | Unit tests on the PC |

```
pio run -d software/master -e esp32s3 -t upload    # build and flash
pio test -d software/master -e native              # unit tests on the PC
```

The same binary works on any array: the layout is a setting, not a build option. The two dev boards use an RS485 breakout. The pins are in `board.h`.

## Open points

- **NVS writes pause both cores** for a few ms. One frame can be late when a setting changes.
- **RS485 polarity** of the master board: check it against the slaves once the board exists.
- **Env for the XIAO ESP32-S3**: the [master PCB](../../pcb/master-pcb/README.md#master) uses other pins than the `esp32s3` env, so it needs its own env. Added when the board arrives.
- **PSRAM**: not enabled yet. The XIAO has 8 MB, so its env should enable it. Without PSRAM the slave image is limited to ~150 KB (gzip), today it is 125 KB.
