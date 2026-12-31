# Mechanical Design

This page describes the mechanics of the 24-node version: a slim enclosure with 8 × 3 round displays, for a desk or a wall. The [72-node version](#72-nodes) is a separate, optional design at the end of this page.

## Contents

- [Overview](#overview)
- [Structure](#structure)
- [Front](#front)
- [Boards](#boards)
- [Back cover](#back-cover)
- [Setup](#setup)
  - [On a desk](#on-a-desk)
  - [On a wall](#on-a-wall)
  - [Cable exit](#cable-exit)
- [72 nodes](#72-nodes)

## Overview

<p align="center">
  <img src="../docs/images/clock-24-desk.jpg" alt="Render of the 24-node clock on its feet" width="52%">
  <img src="../docs/images/clock-24-wall.jpg" alt="Render of the 24-node clock on a wall" width="44.6%"><br>
  <sub>The clock on its feet and on a wall (renders)</sub>
</p>

| | |
| --- | --- |
| Grid | 8 × 3 = 24 displays, 41 mm pitch |
| Display | Round, ≈36 mm outer diameter ([technical drawing](/docs/datasheets/HZ0128QVPHGWS01N-AA.pdf)) |
| Enclosure | 351 × 146 × 16 mm, without the feet and the cable |
| On its feet | 152 mm high, 72 mm deep, tilted 5° backwards |
| Setup | On two detachable feet, or on two screws in the wall |
| CAD | [OnShape, 24-node version](https://cad.onshape.com/documents/a9cba12c98234079cf16d77d/w/be43a9035c84ccba2d5e0570/e/abca2df6749867a65c3ba62e) |

<p align="center">
  <img src="../docs/images/enclosure-dimensions-front.png" alt="Front view of the enclosure without feet, with dimensions" width="100%"><br>
  <sub>Front view of the enclosure, without feet</sub>
</p>

<p align="center">
  <img src="../docs/images/enclosure-dimensions-side.png" alt="Side view of the clock on its feet, with dimensions" width="350"><br>
  <sub>Side view on the feet</sub>
</p>

## Structure

<p align="center">
  <img src="../docs/images/enclosure-exploded.png" alt="Exploded view from behind: enclosure, display with folded cable, bracket, clips and cluster PCB" width="800"><br>
  <sub>Seen from behind: enclosure (grey), display with its folded cable (yellow), bracket (orange), clips (white), cluster PCB (red, simplified model)</sub>
</p>

<p align="center">
  <img src="../docs/images/enclosure-back-exploded.png" alt="Exploded view of the back: back cover, master PCB, and the enclosure with the cluster PCBs in place" width="800"><br>
  <sub>Back cover (light green in the model, transparent in reality), master PCB, and the enclosure with the cluster PCBs in place. FFC cables link the clusters</sub>
</p>

From front to back:

| Part | Count | Job | Made of |
| --- | --- | --- | --- |
| Enclosure | 1 | Front and side walls in one part, with a pocket for every display. Vent slots in the two long walls | PA12S-HP nylon, black |
| Display | 24 | | |
| Bracket | 8 | Holds three displays in their pockets and carries one cluster PCB | FDM print |
| Clip | 32 | Holds the cluster PCB on the bracket, four per board | FDM print |
| [Cluster PCB](/pcb/cluster-pcb/README.md) | 8 | Drives three displays | |
| [Master PCB](/pcb/master-pcb/README.md) | 1 | Controls the clock. Sits in the back cover | |
| Back cover | 1 | Closes the enclosure, with vent slots | Transparent SLA resin |

The feet and the parts for the cable exit are FDM prints too, see [Setup](#setup). The material of these small parts is not critical. Resin or nylon also works.

**Why nylon for the enclosure.** SLA resin lets too much light through: the backlight of the displays would show through the front. *This still has to be verified with the printed samples.*

The enclosure is sized to fit the build volume of the printer, so it is printed in one piece.

## Front

Each display sits in a pocket of the enclosure. The brackets clip into the enclosure from behind and stop the displays from falling out. One bracket spans three displays.

<p align="center">
  <img src="../docs/images/enclosure-section.png" alt="Section through one display, from the enclosure front at the bottom to the back cover at the top" width="800"><br>
  <sub>Section through one display, front at the bottom: enclosure (green), display (black and grey), display cable (yellow), bracket (orange), cluster PCB (red), clip (white, right), back cover (light blue)</sub>
</p>

## Boards

The eight cluster PCBs stand upright, side by side. Each one covers a column of three displays.

<p align="center">
  <img src="../docs/images/enclosure-inside.png" alt="The open enclosure from behind: eight cluster PCBs, FFC cables and the master PCB" width="800"><br>
  <sub>Seen from behind, without the back cover: the eight cluster PCBs, the FFC cables of the trunk along the top, and the master PCB (light green) over the rightmost cluster</sub>
</p>

The shape of the cluster PCB follows from the mechanics:

| Feature | Value | Why |
| --- | --- | --- |
| Outline | 122 × 40 mm | Three nodes at 41 mm pitch, with a 1 mm gap to the next board |
| Holes | 4 × 5 mm | The clips sit in the holes of the bracket. The board is pushed onto them |
| Slots | 3, each 2 × 10 mm. The one at the board edge is open | One per display, for the display cable |

**Display cable.** The flat cable of the display is longer than needed. It is folded once and runs back behind the display. Then it passes through a slot in the bracket and the matching slot in the board, and plugs into the connector on the other side. The section under [Front](#front) shows this route.

## Back cover

<p align="center">
  <img src="../docs/images/clock-24-back.jpg" alt="Render of the closed clock from behind: transparent back cover with vent slots, master PCB, mounting points and power cable" width="800"><br>
  <sub>The closed back (render): vent slots, the master PCB in its window on the right, the two wall mounting points at the top and the power cable at the bottom</sub>
</p>

The second image under [Structure](#structure) shows the cover from the inside.

- **Snap connections** along the edge hold the cover on the enclosure. It needs no screws.
- **Vent slots** let the heat out, together with the slots in the long walls of the enclosure. They carry no weight.
- **The cover is transparent**, so the black boards are visible.
- **The master PCB** sits in a window of the cover and snaps into lips around it. Its printed side faces out and sits about 1 mm deeper than the surface.
- **Two cutouts** at the top leave room for the wall mounting points. These belong to the enclosure, not to the cover.

The clock must never hang on the back cover. All weight goes into the enclosure.

## Setup

The same clock works on a desk and on a wall. Switching needs no change to the enclosure.

### On a desk

Two detachable feet carry the clock. Each foot has two tabs that go into the vent slots in the bottom wall of the enclosure. The tabs only keep the clock in position. The weight rests on the feet. A support on each foot stands up behind the enclosure.

<p align="center">
  <img src="../docs/images/enclosure-foot.png" alt="One foot below the enclosure, with its two tabs and the vent slots in the bottom wall" width="560"><br>
  <sub>One foot (purple), pulled down from the enclosure. Its two tabs go into the slots in the bottom wall</sub>
</p>

### On a wall

The enclosure has two mounting points at its upper wall, visible in the image under [Boards](#boards). The clock hangs on two standard 4 mm screws in the wall, 205 mm apart. The mounting points allow some tolerance in this distance. Leave a gap of about 3.5 mm between the wall and the screw head. The screw heads sit behind a small recess, so the clock can't slip off.

<p align="center">
  <img src="../docs/images/enclosure-wall-mount.png" alt="Section through a wall mounting point with a screw" width="480"><br>
  <sub>Section through a mounting point, front on the left, wall on the right. The screw head sits behind the back wall of the mounting point</sub>
</p>

### Cable exit

The power cable can leave the clock through one of two holes:

| Setup | Cable leaves through |
| --- | --- |
| Desk | The back cover, at the bottom centre |
| Wall | The bottom of the enclosure |

A clip-in part guides and protects the cable in the hole that is used. A plug closes the other hole. Inside, three hooks at the lower wall guide the cable from the hole to the master PCB, see the image under [Boards](#boards). The cable itself is described in [power](/power/README.md#feed).

<p align="center">
  <img src="../docs/images/enclosure-cable-exit.png" alt="The clip-in part in front of the cable hole in the back cover" width="480"><br>
  <sub>The clip-in part (blue) in front of the hole in the back cover. The cable runs through the ring</sub>
</p>

## 72 nodes

The 72-node version is a separate design with 12 × 6 displays. It is optional and comes later. It uses the same displays, cluster PCBs and master PCB, but has no enclosure: everything is mounted on an acrylic plate.

<a id="pcb-outline"></a>

The design comes from the 2×2 prototype. CAD: OnShape, [2×2 prototype](https://cad.onshape.com/documents/d55b10068fb33a524e8c4e4d/w/84b95b0ccae9089db622bf7f/e/f4772f66619908edfe1659af) and [72-node draft](https://cad.onshape.com/documents/53aa7c255b66f5562a1ca156/w/211967f8d6f687de7cb12e88/e/f46f9ff76302323575a94d73).

<p align="center">
  <img src="../docs/images/prototype-exploded-view.png" alt="Exploded view of the 2×2 prototype: cover ring, front plate, display, bracket and node PCB" width="640"><br>
  <sub>One node of the 2×2 prototype. From front to back: cover ring, front plate, display, bracket, PCB. The prototype uses the node PCB v1</sub>
</p>

How it works:

- **Front plate:** lasercut acrylic with one opening per display. A lasercut plate is a flat 2D cut, so it can't form a pocket for the display.
- **Cover ring:** hides the edge of the opening. It goes through the plate from the front and clips into the bracket.
- **Bracket:** sits behind the plate and holds the display between itself and the plate. It also carries the PCB.

The prototype uses single node PCBs v1 at a pitch of 44 mm. The concept stays the same, but all parts have to be adapted to the cluster PCB and its pitch of 41 mm.

| Constraint | Why |
| --- | --- |
| Lasercut instead of printed | A plate of ≈492 × 246 mm plus margin is too large to print cheaply in one piece. Printed in parts, the seams would show |
| Flat over 492 mm | If the plate bows between the mounting points, the gaps between the displays change |
| Wall mounting | The mounting points carry the weight and keep the plate flat |
| Power for 12 rows | About 6.4 A in total. See [power](/power/README.md#72-nodes) |

| Part | Status |
| --- | --- |
| Front plate | Designed for the 2×2 at 44 mm pitch. Has to be redrawn for 12 × 6 at 41 mm |
| Cover rings | Designed for the 2×2. Have to fit the 41 mm pitch |
| Brackets, clips | Designed for the node PCB v1. Have to be adapted to the cluster PCB |
| Border around the plate | Open |
| Back cover | Open |
| Position of the master PCB | Open |
| Where the power wires enter | Open |
