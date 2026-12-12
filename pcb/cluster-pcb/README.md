# Cluster PCB

> **Revision 2, in design (phase 5.3).** Replaces the [node PCB v1](../node-pcb/README.md) for new orders. All boards and the shared connector pinouts: [PCB overview](../README.md).

Three nodes on one board. Each node is one RP2040 driving one round display. A cluster also carries the T-junction to the trunk and the power feed for its row, so no extra connector boards are needed.

<p align="center">
  <img src="/docs/images/cluster-pcb-render-top.png" alt="Render of the cluster PCB, top side" width="800">
</p>

| | |
| --- | --- |
| Size | 134 × 44 mm, node pitch 45 mm |
| Layers | 4, 1.6 mm, same stackup as v1 |
| Nodes | 3, numbered 0, 1, 2 from the input edge |
| Assembly | All parts on the top side, assembled by JLCPCB |

## Reference design: node PCB v1

Each node is the v1 node, minus what is removed or shared. The GPIO pinout stays, so the same [slave firmware](/software/slave/README.md) runs on both boards. The design choices of v1 still hold and are explained in the [v1 README](../node-pcb/README.md): power path, flash, RS485 transceiver, display and backlight. This README covers only what is different.

## What the board contains

- Three RP2040 nodes, each with flash, crystal, LDO, display connector and SWD header
- One shared RS485 transceiver, receive only
- Bus connectors in and out (J3, J2), one on each short edge
- Trunk connectors in and out (J6, J7), the T-junction for the start of a row
- Power terminals in and out (J8, J9) and a fuse (F1) for the row

## Changes from v1

Per cluster, compared with three v1 boards:

| Block | 3 × v1 | Cluster | Why |
| --- | --- | --- | --- |
| RP2040, flash, crystal, D1, LDO, backlight | 3 | 3 | Unchanged |
| Display connector | Vertical ZIF | Right-angle ZIF | Lower profile. Same pin mapping |
| RS485 transceiver | 3 | 1, receive only | Nodes never transmit |
| Bus connectors | 6 × JST GH | 2 × FFC ZIF | Copper between the nodes instead of cables |
| Trunk connectors | 0 | 2 × FFC ZIF | T-junction on the board |
| Power terminals and fuse | 0 | 2 × WAGO + 1 PTC | Power feed for the row on the board |
| Termination (120 Ω + jumper) | 3 | 1 | One bus segment per board |
| USB-C, D2, USB resistors, BOOTSEL | 3 | 0 | Flashing over SWD, updates over the bus |
| SWD header J4 | 2.54 mm, 5 pins | 1.27 mm, 5 pins | Smaller |

## List of components

Resistors and capacitors are left out. Node parts appear three times.

| Part | Manufacturer number | LCSC | Per cluster | New in rev 2 |
| --- | --- | --- | --- | --- |
| MCU | RP2040 | C2040 | 3 | |
| Flash, 4 MB | W25Q32JVSSIQ | C179173 | 3 | |
| Crystal, 12 MHz | ABM8-272-T3 | C20625731 | 3 | |
| LDO, 3.3 V | AP2112K-3.3TRG1 | C51118 | 3 | |
| Schottky diode | B5819W SL | C8598 | 3 | |
| Backlight transistor | S8050 | C2146 | 3 | |
| Display ZIF, 12 pins, right angle | Hirose FH34SRJ-12S-0.5SH | C424659 | 3 | ✅ |
| RS485 transceiver | THVD1450DR | C2671361 | 1 | |
| Bus and trunk ZIF, 8 pins | JUSHUO AFC01-S08FCA-00 | C262657 | 4 | ✅ |
| Power terminal | WAGO 2060-452/998-404 | C2765055 | 2 | ✅ |
| PTC fuse, 1.1 A hold | Brightking SMD1206B110TFT | C269119 | 1 | ✅ |

## Schematic

The schematic has a root sheet and one node sheet, used three times. The root sheet holds everything shared: connectors, power trunk, fuse and RS485. Node designators follow the sheet: node 0 uses 1–99, node 1 uses 101–199, node 2 uses 201–299.

### Power

Power comes over the power trunk, not over the bus. J8 (in) and J9 (out) are WAGO push-in terminals for AWG 18. Pin 1 is +5V_TRUNK, pin 2 is GND.

| Net | Path | Current |
| --- | --- | --- |
| +5V_TRUNK | J8 → copper → J9, on to the next row | Up to 6.1 A on the wall, about 2 A on the desktop |
| +5V_BUS | F1 → the three nodes, and over J2 to the next cluster of the row | Up to about 0.5 A (one wall row) |

F1 is a PTC fuse between +5V_TRUNK and +5V_BUS. A short in one row trips only that row's fuse. C16 (10 µF) is the bulk capacitor on +5V_BUS.

On the wall, J8 and J9 of the second cluster in a row stay empty. That cluster gets +5V_BUS over J3, from F1 of the first cluster.

From +5V_BUS on, each node has the [v1 power path](../node-pcb/README.md#power-supply) without USB and D2: D1, then the LDO.

D1 no longer separates two sources, but it stays. Its drop is part of the backlight current: the 47 Ω of R11 and the measured 39 mA at 5.09 V include D1. Without D1 the LEDs would draw about 43 mA at 5.0 V, above their 40 mA rating.

### Bus and trunk

The `ADDR` chain runs J3 → node 0 → 1 → 2 → J2 in copper. Only node 0 connects to the trunk, so a row can only start at node 0. Every row length is a multiple of 3.

The T-junction of the [trunk](../README.md#trunk-connector) sits at node 0's short edge. J6 is the trunk input, J7 the output. Their RS485 and GND are connected to the bus copper.

| Position of the cluster | J6, J7 | J3 |
| --- | --- | --- |
| First cluster of a row | Trunk in and out | Empty |
| Further cluster of a row (wall only) | Empty | From J2 of the cluster before it |

On the desktop every cluster is a row of its own (one column of 3). On the wall a row is 2 clusters.

Only node 0 can start a row, so only node 0 sends on `ADDR_BACK`. Its `ADDR_BACK_OUT` goes to J7 pin 7. The `ADDR_BACK` pins of nodes 1 and 2, J3 pin 1 and J2 pin 8 stay unconnected.

### RS485

One transceiver (U4), receive only. `RO` drives the RX pin (GPIO13) of all three RP2040s. R9 and R10 pull `RE` and `DE` low, so the receiver is always on and the driver always off. U4 runs from node 0's 3.3 V.

GPIO12 (TX), GPIO14 (DE) and GPIO15 (RE) stay unconnected. The slave still drives them, which is harmless. No node can transmit on this board. The slave never transmits ([slave README](/software/slave/README.md)), so nothing is lost today.

The termination (R8, 120 Ω) sits at J2 and is only in circuit when JP1 is bridged. Which clusters get JP1 bridged is still open, see [Open points](#open-points-before-ordering).

### Display connector

The vertical ZIF of v1 is replaced by a right-angle Hirose FH34SRJ. The pins are mapped 1:1, see the [v1 pin table](../node-pcb/README.md#spi-display). Backlight: unchanged, R11 stays 47 Ω. With the PSU at 5.0 V the LEDs stay below 40 mA. See [power](/power/README.md#brightness).

### Flashing and debugging

There is no USB. A blank RP2040 is flashed over SWD, then the [bus update](/software/slave/README.md#firmware-update) takes over. Each node has its own J4 and three test points.

| J4 pin | Net |
| --- | --- |
| 1 | +3V3 |
| 2 | SWDIO |
| 3 | SWCLK |
| 4 | RUN |
| 5 | GND |

| Test point | Net |
| --- | --- |
| TP1 | +5V (`5V_LOCAL`, after D1) |
| TP2 | +3V3 |
| TP3 | +1V1 |

The cluster has no log output: USB is gone and J4 has no UART pin.

## PCB layout

<table>
    <tr>
        <td align="center" width="50%"><img src="/docs/images/cluster-pcb-render-top.png" alt="Render of the cluster PCB, top side" /></td>
        <td align="center" width="50%"><img src="/docs/images/cluster-pcb-render-bottom.png" alt="Render of the cluster PCB, bottom side" /></td>
    </tr>
    <tr>
        <td align="center"><sub><b>Top:</b> all parts. Bus left and right, power in the middle</sub></td>
        <td align="center"><sub><b>Bottom:</b> no parts</sub></td>
    </tr>
</table>

### Layer stackup

Same build as v1 (JLC04161H-7628). The inner layers changed use:

| Layer | Name | Copper | Use |
| --- | --- | --- | --- |
| 1 | `Toplayer` | 1 oz | All parts, almost all routing, +5V_TRUNK and GND zones at the terminals |
| 2 | `GND` | 0.5 oz | Solid GND plane, one piece across the whole board |
| 3 | `+3V3` | 0.5 oz | One +3V3 zone per node, +5V_BUS pour, +5V_TRUNK zone |
| 4 | `Bottomlayer` | 1 oz | RS485 pair across the board, crossovers |

### Placement

The three nodes have the same placement, repeated at 45 mm pitch. The shared parts sit along the lower edge:

| Place | Parts |
| --- | --- |
| Input edge (node 0) | J3 bus in, J6/J7 trunk, U4 transceiver |
| Middle | J8/J9 power terminals, F1 |
| Output edge (node 2) | J2 bus out, R8 + JP1 termination |

### Routing

<p align="center">
  <img src="/docs/images/cluster-pcb-copper-top.png" alt="Top copper of the cluster PCB, with the +5V_TRUNK zones in the middle" width="800">
</p>

| Rule | Reason |
| --- | --- |
| +5V_TRUNK runs as zones on F.Cu and In2, joined by 16 vias. No tracks | It carries the current of all following rows |
| F1 bridges the +5V_TRUNK zone and +5V_BUS | All current of the row passes the fuse |
| RS485 pair on B.Cu, routed as a differential pair | The power terminals block the top side |
| `RS485_RX` on F.Cu, no vias | One clean signal to three nodes |
| In1 stays one solid GND plane with no tracks | Return path for every signal, also across node boundaries |
| Each RP2040 pad (EP, pin 57) has 5 vias to GND | The EP is the RP2040's only GND |

## Design verification

| Check | Result |
| --- | --- |
| KiCad DRC against [`cluster-pcb.kicad_dru`](cluster-pcb.kicad_dru) (JLCPCB 4-layer rules), with schematic parity | 0 violations, 0 unconnected, 0 parity errors (2026-12-12) |
| JLCPCB DFM analysis | Not run yet |

## Manufacturing

Production files go into [`jlcpcb/production_files/`](jlcpcb/production_files/). They are not generated yet. Order settings as [v1](../node-pcb/README.md#manufacturing).

## Open points before ordering

| Item | Note |
| --- | --- |
| Display connector pin order | FH34 is mapped 1:1 like the old vertical connector. Check the order with a real display tail. A mirrored order puts LEDA (5 V) on MOSI |
| FFC cables | Type A, 40 mm. Check the length against the connector spacing |
| RS485 termination | Which clusters get JP1 bridged. Desktop and wall differ |
| Node pitch | The board uses 45 mm, the [mechanical design](/mechanical/README.md#pcb-outline) says 44 mm |

## Ideas for the next revision

| Item | Note |
| --- | --- |
| Smaller flash | W25Q16 (2 MB) is enough, see [v1 known issues](../node-pcb/README.md#known-issues-and-ideas-for-revision-2) |
| UART TX on J4 | A sixth pin on GPIO0 would give log output without USB |
