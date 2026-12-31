# Digital Kinetic Art Clock

<p align="center">
  <img src="docs/images/clock-24-front.jpg" alt="Render of the 24-node clock on its feet, showing 10:42" width="100%"><br>
  <sub>The 24-node clock on its feet (render)</sub>
</p>

A clock made of 24 round displays. Each display shows a small clock face with two hands. Together, the hands form the digits of the time.

It is the digital successor to my [ClockClock24 replica](https://github.com/marino222/clockclock24-replica), based on the kinetic art piece by [Humans Since 1982](https://www.humanssince1982.com/en-int). The original moves physical hands with stepper motors. Here every hand is drawn on a screen, so each spot can also show other content, like a widget.

The repository is called `digital-clock72` because the project started as a clock with 72 displays. The current version has 24. A [72-node version](#72-node-version) can be built later.

## Table of contents

- [The clock](#the-clock)
- [How it works](#how-it-works)
- [Repository](#repository)
- [Cost](#cost)
- [Roadmap](#roadmap)
- [72-node version](#72-node-version)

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

A game like Snake is a possible later idea.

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

The nodes draw their own pixels because the bus can't carry them:

- **One frame is 112.5 KiB:** 240 × 240 pixels at 16-bit color.
- **Streaming the pixels would need ≈ 1.3 Gbit/s** for 24 displays at 60 FPS. The bus carries 1 Mbit/s.
- **One state packet is at most 296 bytes.** At 60 Hz it uses about 18 % of the bus. The packet always has room for 72 nodes, so its size doesn't depend on the clock.

Every node hears the same packet at the same time. This keeps the displays in step.

The packet format is defined in [`protocol.h`](software/shared/protocol.h).

| Aspect | Choice | Why |
| --- | --- | --- |
| Architecture | The master calculates, the nodes draw | Drawing pixels in real time and global logic need different hardware |
| Master | ESP32-S3 in C++ | Exact timing, boots instantly, shares the protocol code with the nodes |
| Node | RP2040 and a round GC9A01 display | One identical circuit for every display |
| Boards | [Cluster PCB](pcb/cluster-pcb/README.md) with three nodes, [master PCB](pcb/master-pcb/README.md) | One cluster drives a column of three displays. Fewer connectors and cables than one board per node |
| Bus | RS485 at 1 Mbaud, one line through all boards | Carries small state packets instead of pixels |
| Mechanics | 3D printed enclosure, displays in pockets | No screws per node |

## Repository

| Path | Content | Status |
| --- | --- | --- |
| [`mechanical/`](mechanical/README.md) | Enclosure, mounting, CAD links | Designed, not built yet |
| [`pcb/`](pcb/README.md) | Circuit boards in KiCad, connectors, pinouts | Cluster and master PCB designed, not built yet. Node PCB v1 runs in the 2×2 prototype |
| [`power/`](power/README.md) | Power supply, wiring, voltage drop, brightness | Calculated from measured values |
| [`software/`](software/README.md) | Principles for both firmwares, shared protocol | In use |
| [`software/master/`](software/master/README.md) | Master firmware | v1 runs on a classic ESP32, controlled over USB. Clock digits, time sync, Wi-Fi and web UI are not started |
| [`software/slave/`](software/slave/README.md) | Node firmware | Runs on the 2×2: addressing, clock hands, text widget, firmware update over the bus |
| [`tests/`](tests/README.md) | Test procedures and results of every phase | Ongoing |
| [`tools/`](tools/README.md) | [Mockup](tools/clock-grid-mockup.html) of the front, light PCB export for CAD | In use |
| `docs/` | Datasheets and images | – |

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

A separate, larger clock with 12 × 6 = 72 displays for the wall. It is optional and comes later. It reuses the cluster PCB, the master PCB and the software. The front plate, the mounting and the power wiring are new.

The data runs over a single RS485 line, as with 24 nodes. This still has to be tested at that size.

Details: [mechanical design](mechanical/README.md) and [power for 72 nodes](power/README.md#72-nodes).
