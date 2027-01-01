# Kaleidoclock

A digital clock made up of 24 analog clocks.

<p align="center">
  <img src="docs/images/clock-24-front.jpg" alt="Render of the 24-node clock on its feet, showing 10:42" width="100%"><br>
  <sub>The 24-node clock on its feet (render)</sub>
</p>

A clock made of 24 round displays. Each display shows a small clock face with two hands. Together, the hands form the digits of the time.

It is the digital successor to my [ClockClock24 replica](https://github.com/marino222/clockclock24-replica), based on the kinetic art piece by [Humans Since 1982](https://www.humanssince1982.com/en-int). The original moves physical hands with stepper motors. Here every hand is drawn on a screen.

The project was called `digital-clock72` before, because it started as a clock with 72 displays. The current version has 24. A [72-node version](#72-node-version) can be built later.

## Table of contents

- [Why displays?](#why-displays)
- [The clock](#the-clock)
- [How it works](#how-it-works)
- [Repository](#repository)
- [Cost](#cost)
- [Roadmap](#roadmap)
- [72-node version](#72-node-version)
- [License](#license)

## Why displays?

First of all, the replica is physically huge, because the stepper motors require a lot of space. Also, they aren't completely quiet, which can be annoying. Another annoying fact is that the motors move out of sync with time, which makes the hands not line up perfectly. All of these are issues that can be solved with displays. It also enables much more design freedom with what is shown, albeit it takes away some of the charm of a mechanical clock.

## The clock

| | |
| --- | --- |
| Grid | 8 × 3 = 24 displays |
| Size | 351 × 146 × 16 mm, without the feet and the cable |
| Mounting | On a desk with two detachable feet, or on a wall with two screws |
| Look | Black enclosure. The transparent back cover shows the black circuit boards |
| Power | 5 V wall plug, 12 W at most |
| Shows | Working on the prototype: moving clock hands, text widgets. Planned: the time, patterns, more widgets |
| Status | Hardware designed. The software runs on a 2×2 prototype |

<p align="center">
  <img src="docs/images/clock-24-wall.jpg" alt="Render of the 24-node clock on a wall, with the power cable leaving at the bottom" width="800"><br>
  <sub>The same clock on a wall (render)</sub>
</p>

<p align="center">
  <img src="docs/images/clock-24-back.jpg" alt="Render of the clock from behind, with the circuit boards visible through the back cover" width="49%">
  <img src="docs/images/clock-24-boards.jpg" alt="Close-up render of the back cover with its vent slots, the cluster PCBs behind it and the master PCB in its window" width="49%"><br>
  <sub>The back: cluster PCBs behind the transparent cover, master PCB in its window (renders)</sub>
</p>

One master decides what is shown and sends it to all displays. Each display draws its own part.

A mechanical hand can only point somewhere. A display can show anything. Some of the displays could show the weather or a calendar while the others keep showing the time. All 24 together could form one large pattern, or even a game of Snake that crawls from display to display. These are ideas for later, and most of them only need new software.

## How it works

A **node** is one display with its own microcontroller. The master broadcasts the state of the whole clock 60 times per second. Every node receives the same packet, picks out its own part and draws it.

```mermaid
flowchart TB
  M["Master, ESP32-S3<br>decides what is shown"]
  M -- "RS485 bus, state packets at 60 Hz" --> A & B & C
  A["Cluster PCB<br>3 nodes"]
  B["Cluster PCB<br>3 nodes"]
  C["… 8 cluster PCBs<br>24 nodes"]
```

Each node draws its own pixels, because the RS485 bus has nowhere near enough bandwidth to stream full images to 24 displays. At 60 FPS, that would need about 1.3 Gbit/s, and the bus carries only 1 Mbit/s. The state packets are at most 296 bytes each.

Every node hears the same packet at the same time. This keeps the displays in step.

More details: [circuit boards](pcb/README.md), [software](software/README.md) and the [design notes](docs/design-notes.md).

## Repository

| Path | Content |
| --- | --- |
| [`mechanical/`](mechanical/README.md) | Enclosure, mounting, CAD links |
| [`pcb/`](pcb/README.md) | Circuit boards in KiCad, connectors, pinouts, [power supply](pcb/power.md) |
| [`software/`](software/README.md) | Principles for both firmwares, shared protocol |
| [`software/master/`](software/master/README.md) | Master firmware |
| [`software/slave/`](software/slave/README.md) | Node firmware |
| [`tests/`](tests/README.md) | Test results and the code of the test projects |
| [`tools/`](tools/README.md) | [Mockup](tools/clock-grid-mockup.html) of the front, light PCB export for CAD |
| [`docs/`](docs/design-notes.md) | Design notes: why things are the way they are. Datasheets and images |

## Cost

Parts for one 24-node clock, in USD. **These are estimates.** Real prices follow once everything is ordered.

| Part | Count | Cost | Based on |
| --- | --- | --- | --- |
| Cluster PCB, assembled | 8 | $215 | JLCPCB quote, December 2026: $268 for 10 boards, including shipping |
| Master PCB, assembled | 1 | $8 | Rough estimate: $40 for 5 boards |
| XIAO ESP32-S3 | 1 | $8 | Shop price |
| Display, GC9A01 | 24 | $72 | Rough estimate: $3 each |
| FFC cable | 8 | $1 | Shop price of similar cables |
| Power supply, Mean Well GST25E05-P1J | 1 | $14 | Shop price |
| Power cable and AWG 18 wire | 1 set | $15 | Rough estimate |
| 3D printed parts | 1 set | $100 | Rough estimate |
| **Total** | | **≈ $430** | |

- **Boards come in minimum quantities.** The table counts only the boards in the clock. The full board order is about $310: 10 clusters and 5 masters.
- **Not included:** shipping, except for the cluster PCBs, and import duties.

## Roadmap

Risky parts are tested first and as cheaply as possible. The 2×2 prototype with 4 nodes checks the bus, the addressing and the power. Results are in [`tests/`](tests/README.md).

| Phase | Goal | Status |
| --- | --- | --- |
| 1 | Run a single display at 60 FPS and measure its power | ✅ Completed |
| 2 | Prove the RS485 link with a disposable test sender | ✅ Completed |
| 3 | Prove the state protocol and the node firmware on breadboards | ✅ Completed |
| 4 | Confirm the display hardware | ✅ Completed |
| 5.1 | Design the node PCB v1, bring up and measure it | ✅ Completed |
| 5.2a | Build the mechanics of the 2×2 prototype | ✅ Completed |
| 5.2b | Firmware on the 2×2: addressing, clock hands, widgets, updates over the bus | ✅ Completed |
| 5.3 | Cluster PCB and master PCB | ⚙ Designed, not ordered yet |
| 6 | Build the 24-node clock and run the master on the ESP32-S3 | ⚙ Enclosure designed, not built yet |
| 7 | Clock digits, time sync, web UI, patterns and more widgets | ⬜ Not started |

## 72-node version

In theory, the clock can be expanded to 12 × 6 = 72 displays. This was originally the main goal of this repository, but I scaled it down because such a large clock would be ridiculously expensive. It can still be built with the same PCBs and the same software. Parts of the mechanical design are already finished, but some additional engineering is needed.

Details: [mechanical design](mechanical/README.md) and [power for 72 nodes](pcb/power.md#72-nodes).

## License

Copyright (c) 2026-2027 Marino Zwyssig

| Part | License |
| --- | --- |
| [`pcb/`](pcb/), [`mechanical/`](mechanical/) | [CERN-OHL-S 2.0](pcb/LICENSE) |
| Everything else | [GPL-3.0](LICENSE) |

You can build, change and sell the clock. If you pass it on, changed or not, you have to provide the source files under the same license.

Not covered: the datasheets in `docs/datasheets/` belong to their manufacturers. The Noto Sans fonts in the slave firmware are under the [SIL Open Font License 1.1](software/slave/include/fonts/OFL.txt).
