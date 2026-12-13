# Mechanical Design

The mechanical design covers the enclosure, the front plate and the 3D printed parts that hold the node PCBs in place. It also sets the constraints for the PCB outline.

There are two products. They share everything behind the front plate and differ in the front, the mounting and the power wiring.

All 3D models are made in OnShape. The current document holds the 2×2 prototype: [public link](https://cad.onshape.com/documents/53aa7c255b66f5562a1ca156/w/211967f8d6f687de7cb12e88/e/a9185ed7945d5b9016d4c432?renderMode=0&uiState=6acfdefbca73a9d6ca868085).

## Contents

- [Concept](#concept)
  - [Two products](#two-products)
  - [Shared parts](#shared-parts)
  - [Constraints of the wall version](#constraints-of-the-wall-version)
- [PCB outline](#pcb-outline)
  - [Summary](#summary)
  - [Outer dimensions](#outer-dimensions)
  - [Display mounting](#display-mounting)
  - [FPC tail routing](#fpc-tail-routing)
  - [Bracket mounting](#bracket-mounting)
  - [Resulting outline](#resulting-outline)
- [Front plate and enclosure](#front-plate-and-enclosure)
  - [Desktop version](#desktop-version)
  - [Wall version](#wall-version)

## Concept

The clock is a grid of round displays with a pitch of 44 mm, aligned vertically (Figure 1). A software change could tilt this alignment instead.

<p align="center">
  <img src="../docs/images/mechanical-concept.jpg" alt="Concept sketch" height="380"><br>
  <sub><b>Figure 1:</b> Concept sketch of the wall version (12 x 6)</sub>
</p>

### Two products

| | Desktop version | Wall version |
| --- | --- | --- |
| Grid | 8 x 3 = 24 nodes | 12 x 6 = 72 nodes |
| Display area | 352 x 132 mm | 528 x 264 mm |
| Front plate | 3D printed, one pocket per display | Lasercut acrylic, one cover ring per display |
| Display surface | Almost flush with the front | Behind the plate, edge hidden by the ring |
| Mounting | Stands on a desk | Hangs on a wall |
| Status | First goal | Later, optional |

### Shared parts

Everything behind the front plate is the same in both products. A change to these parts must suit both front plates.

| Part | Value |
| --- | --- |
| Display | Round, ≈36 mm outer diameter, 44 mm pitch |
| Node board | [Cluster PCB](/pcb/cluster-pcb/README.md), 3 nodes, 132 x 44 mm |
| Board holding | Pins and clip on the board edges ([Bracket mounting](#bracket-mounting)) |
| Master | On the back of the array, behind the start of row 0 |

### Constraints of the wall version

The wall version has constraints the desktop version doesn't have:

| Constraint | Why |
| --- | --- |
| Front plate of ≈528 x 264 mm plus margin | Too large to print cheaply in one piece. Printed in parts, the seams would show. Lasercut acrylic is cheap and flat at this size. |
| 72 cover rings | A lasercut plate is a flat 2D cut. It can't form a pocket around the display, so a ring hides the display edge. |
| Flatness over 528 mm | The plate must not bow between the mounting points, or the gaps between displays change. |
| Wall mounting | Hanging points that carry the weight and keep the plate flat. The desktop version stands on its own. |
| Power wiring for 12 rows | About 6 A in total, against about 1.75 A for the desktop version. More feeds to route behind the plate. See [power](/power/README.md). |

## PCB outline

> This section explains why the node PCB outline looks the way it does. It is the reference for the [PCB design](/pcb/README.md).

### Summary

| Requirement | Value | Reason |
| --- | --- | --- |
| Board size | Max. 44 x 44 mm | Display grid pitch |
| FPC connector | Vertical ZIF, contacts facing the PCB center | Excess tail forms a loop in Z, not in X/Y |
| Side cutouts | One on the left, one on the right | FPC tail can wrap around either edge |
| Bottom cutouts | Two round cutouts | Bracket pins slide in here |
| Top slot | One slot | Bracket clip grips the board here |

### Outer dimensions

The display's [technical drawing](/docs/datasheets/HZ0128QVPHGWS01N-AA.pdf) gives an outer diameter of ≈36 mm. A pitch of 44 mm between displays looks good, so each PCB must fit within **44 x 44 mm** (Figure 2).

<p align="center">
  <img src="../docs/images/pcb-outer-dimensions.png" alt="PCB outer dimensions" height="380"><br>
  <sub><b>Figure 2:</b> PCB outer dimensions (44 x 44 mm)</sub>
</p>

### Display mounting

The display panel sits behind the PCB. Its FPC tail wraps around the PCB edge to reach the connector (Figure 3). The tail needs a small cutout in the edge so it doesn't hit the neighboring PCBs.

The FPC contacts face away from the display (Figure 4, from the [technical drawing](/docs/datasheets/HZ0128QVPHGWS01N-AA.pdf)). The connector must be oriented to match.

<table>
  <tr>
    <td align="center" width="45%"><img src="../docs/images/pcb-stack-concept.jpg" alt="PCB stack concept" width="360"></td>
    <td align="center" width="55%"><img src="../docs/images/fpc-contact-side.png" alt="FPC contact side" width="420"></td>
  </tr>
  <tr>
    <td align="center"><sub><b>Figure 3:</b> Node assembly: display, PCB and FPC tail</sub></td>
    <td align="center"><sub><b>Figure 4:</b> The FPC contacts face away from the display</sub></td>
  </tr>
</table>

### FPC tail routing

Different suppliers of the same display use different tail lengths, so the routing must work for a range of lengths.

The neighboring PCBs leave no room in X and Y, so the tail must not stick out to the side. A **vertical ZIF connector** solves this: any excess tail forms a loop in the Z direction. That leaves three routing options (Figure 5).

<p align="center">
  <img src="../docs/images/fpc-tail-routing-options.png" alt="FPC tail routing options" width="380"><br>
  <sub><b>Figure 5:</b> Three FPC tail routing options (side view)</sub>
</p>

| Option | Contacts face | Best for |
| ------ | ------------- | -------- |
| 1 | PCB center | Longer tails |
| 2 | PCB center | Longer tails |
| 3 | PCB edge | Short tails |

**Decision: options 1 and 2, contacts facing the PCB center.** The connector can only face one way, so a choice had to be made. Very short tails will not reach.

Options 1 and 2 wrap the tail around opposite edges, so the PCB needs a cutout on both sides.

### Bracket mounting

The PCB is mounted on a 3D printed bracket, with the display on the back of the bracket. The PCB clips on without screws (Figure 6):

- **Bottom:** two round cutouts. Two inward-facing pins on the bracket slide into them.
- **Top:** a slot. A clip on the bracket grips the board here.

<p align="center">
  <img src="../docs/images/node-bracket-concept.png" alt="PCB bracket concept" width="340"><br>
  <sub><b>Figure 6:</b> Bracket concept: pins at the bottom, clip at the top</sub>
</p>

### Resulting outline

<p align="center">
  <img src="../docs/images/pcb-outline.png" alt="PCB outline" width="340"><br>
  <sub><b>Figure 7:</b> PCB outline with cutouts for the FPC tail and the bracket</sub>
</p>

## Front plate and enclosure

### Desktop version

*In design.*

- The front plate is 3D printed (JLC3DP). Each display sits in a pocket, almost flush with the front. There is no cover ring.
- The holders for the cluster PCBs can be part of the front plate.
- Material is open. Samples test colour, surface, pocket fit and flatness:
  - Imagine Black resin
  - White resin, painted matte black

### Wall version

*Later.*

- The front plate is lasercut acrylic with a cover ring per display. The design is mostly done, from the 2×2 prototype (phase 5.2a).
- The enclosure and the wall mounting are not started.
