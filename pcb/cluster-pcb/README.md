# Cluster PCB

> **Revision 2 (phase 5.3). Design finished, not ordered yet.** Replaces the [node PCB v1](../node-pcb/README.md) for new orders. All boards and the shared connector pinouts: [PCB overview](../README.md). The enclosure around the boards: [mechanical design](/mechanical/README.md).

Three nodes on one board. Each node is one RP2040 driving one round display. The cluster also carries the connectors for its power and data.

<p align="center">
  <img src="../../docs/images/cluster-pcb-render-top.png" alt="Render of the cluster PCB, top side" width="800">
</p>

## Reference design: node PCB v1

The cluster is based on the [node PCB v1](../node-pcb/README.md). It puts three v1 nodes on one board to lower the production cost. The three nodes can share some parts: one RS485 transceiver instead of three, and two bus connectors instead of six.

However, the design choices made in [node-pcb](../node-pcb/README.md) are still valid.

<p align="center">
  <img src="../../docs/images/pcb-render-top.png" alt="3D render of the node PCB, top view" /><br>
  <sub>Node PCB v1</sub>
</p>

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
| RP2040, crystal, D1, LDO, backlight | 3 | 3 | Unchanged |
| Flash | 3 × 4 MB | 3 × 2 MB | Same package. The slave firmware uses a 2 MB layout |
| Display connector | Vertical ZIF | Right-angle ZIF | Lower profile. Same pin mapping |
| RS485 transceiver | 3 | 1, receive only | Nodes never transmit. One receiver output feeds the RX pin of all three nodes |
| Bus connectors | 6 × JST GH | 2 × FPC ZIF | Copper between the nodes instead of cables. Fewer connectors, lower cost |
| Trunk connectors | 0 | 2 × FPC ZIF | The trunk plugs into the board. No separate connector needed |
| Power terminals and fuse | 0 | 2 × push-in terminal + 1 PTC | Power feed for the row on the board |
| Termination (120 Ω + jumper) | 3 | 1 | Only the end of the bus needs one. JP1 picks the cluster |
| USB-C, D2, USB resistors, BOOTSEL | 3 | 0 | Saves cost. Flashing goes over SWD |

## List of components

Resistors and capacitors are not listed. They are all JLC Basic parts.

| Part | Manufacturer number | JLCPCB | JLC type | Per cluster | New in rev 2 |
| --- | --- | --- | --- | --- | --- |
| MCU | RP2040 | C2040 | Extended | 3 | |
| Flash, 2 MB | W25Q16JVSSIQ | C131025 | Extended | 3 | |
| Crystal, 12 MHz | ABM8-272-T3 | C20625731 | Extended | 3 | |
| LDO, 3.3 V | AP2112K-3.3TRG1 | C51118 | Extended | 3 | |
| Schottky diode | B5819W SL | C8598 | Basic | 3 | |
| Backlight transistor | S8050 | C2146 | Basic | 3 | |
| Display ZIF, 12 pins, right angle | Hirose FH34SRJ-12S-0.5SH | C424659 | Extended | 3 | ✅ |
| RS485 transceiver | THVD1450DR | C2671361 | Extended | 1 | |
| Bus and trunk ZIF, 8 pins | JUSHUO AFC01-S08FCA-00 | C262657 | Extended | 4 | ✅ |
| Push-in terminal, 2 poles | HDGC4001SMD-S-2P | C5197184 | Extended | 2 | ✅ |
| PTC fuse, 1.1 A hold | Brightking SMD1206B110TFT | C269119 | Extended | 1 | ✅ |

**Crystal:** JLC had no stock of C20625731 on 2026-12-30. Check the stock before you order. If it is out, order the ABM8-272-T3 through JLC Global Sourcing. It then gets its own JLC number. Select that number for Y1, Y101 and Y201 in the PCB order.

Every part on the board can be assembled with JLC's Economic and Standard PCBA. Keep it that way when a part changes, see [Ordering at JLC](../README.md#ordering-at-jlc).

## Schematic

The schematic has a root sheet and one node sheet. The root sheet holds the shared parts like connectors, power and RS485. The node sheet is used three times.

### Row power

<p align="center">
  <img src="../../docs/images/cluster-sch-power.png" alt="Schematic of the row power: push-in terminals J8 and J9 on +5V_TRUNK, F1 from +5V_TRUNK to +5V_BUS" width="480">
</p>

The power trunk enters at J8 and leaves at J9. Both are HDGC4001SMD-S-2P push-in terminals for AWG 18 to 24, rated for 9 A. They have the same footprint as the WAGO 2060-452. Don't swap in the WAGO: JLC assembles it only with Standard PCBA. With 72 nodes, the first cluster after the PSU carries the current of the whole array, up to 6 A. See [power](../../power/README.md).

| Net | Path | Current |
| --- | --- | --- |
| +5V_TRUNK | J8 → J9, on to the next row | Up to 6 A with 72 nodes |
| +5V_BUS | F1 → the three nodes, and over J2 to the next cluster of the row | Up to about 500 mA |

F1, a PTC fuse, separates +5V_BUS from +5V_TRUNK. +5V_BUS feeds only one row: two clusters with 72 nodes, one cluster with 24 nodes. F1 has a hold current of 1.1 A. It protects the rest of the array, if one row draws too much current and the FPC connectors of this row, rated for 1 A.

In normal operation a row draws at most 500 mA, see [power](../../power/README.md). F1 never trips then.

With 72 nodes, J8 and J9 of the second cluster in a row stay empty. That cluster gets +5V_BUS over J3, from F1 of the first cluster.

### Bus and trunk

<p align="center">
  <img src="../../docs/images/cluster-sch-bus-trunk.png" alt="Schematic of the bus connectors J2 and J3 and the trunk connectors J7 and J6" width="100%">
</p>

Both use the [shared pinout](../README.md#bus-pinout). The trunk connects to the bus copper: same RS485 pair, same GND, same `ADDR_IN`.

`ADDR_IN` of node 0 comes from J3 pin 2 or J6 pin 2. Which one is plugged depends on the position of the cluster:

| Position of the cluster | J6, J7 | J3 |
| --- | --- | --- |
| First cluster of a row | Trunk in and out | Empty |
| Further cluster of a row | Empty | From J2 of the cluster before it |

The `ADDR` chain then runs node 0 → 1 → 2 → J2 pin 7 in copper. Only node 0 connects to the trunk, so a row can only start at node 0. Every row length is a multiple of 3.

Only node 0 sends on `ADDR_BACK`. Its `ADDR_BACK_OUT` goes to J7 pin 7. The `ADDR_BACK` pins of nodes 1 and 2, J3 pin 1 and J2 pin 8 stay unconnected.

### RS485

<p align="center">
  <img src="../../docs/images/cluster-sch-rs485.png" alt="Schematic of the RS485 transceiver U4, receive only, with termination R8 and JP1" width="590">
</p>

U4 only receives. R9 and R10 pull `RE` and `DE` low, so the receiver is always on and the driver always off. `RO` drives `RS485_RX`, the RX pin (GPIO13) of all three nodes. U4 runs from node 0's 3.3 V (`+3V3_RS485`).

GPIO12 (TX), GPIO14 (DE) and GPIO15 (RE) stay unconnected. No node can transmit on this board. 

R8 (120 Ω) terminates the bus. It is only in circuit when JP1 is bridged. Which clusters get JP1 bridged is still open, see [Open points](#open-points).

### Node sheet

The node sheet is the [node-pcb schematic](../node-pcb/README.md#adjusting-schematic) with these changes:

| v1 block | On the cluster |
| --- | --- |
| [Power supply](../node-pcb/README.md#power-supply) | USB-C and D2 removed. D1 and the LDO stay |
| [RS485 communication](../node-pcb/README.md#rs485-communication) | Moved to the root sheet. One transceiver for three nodes |
| [Daisy chain connector](../node-pcb/README.md#daisy-chain-connector) | Moved to the root sheet as the bus connector |
| [SPI display](../node-pcb/README.md#spi-display) | Right-angle Hirose FH34SRJ instead of the vertical ZIF. Pins mapped 1:1. R11 stays 47 Ω |
| [SWD Debug](../node-pcb/README.md#swd-debug) | Unchanged. It is now the only way to flash a blank RP2040. Then the [bus update](/software/slave/README.md#firmware-update) takes over |
| Flash | 2 MB instead of 4 MB. Same package and pinout |
| Crystal, decoupling | Unchanged |

D1 no longer separates two sources, but it stays. Its drop is part of the backlight current: the 47 Ω of R11 and the measured 39 mA at 5.09 V include D1. Without D1 the LEDs would draw about 43 mA at 5.0 V, above their 40 mA rating.

Test points per node: TP1 on `5V_LOCAL` (after D1), TP2 on +3V3, TP3 on +1V1.

## PCB layout

<table>
    <tr>
        <td align="center" width="50%"><img src="../../docs/images/cluster-pcb-render-top.png" alt="Render of the cluster PCB, top side" /></td>
        <td align="center" width="50%"><img src="../../docs/images/cluster-pcb-render-bottom.png" alt="Render of the cluster PCB, bottom side" /></td>
    </tr>
    <tr>
        <td align="center"><sub><b>Top:</b> all parts. Bus left and right, power in the middle</sub></td>
        <td align="center"><sub><b>Bottom:</b> no parts</sub></td>
    </tr>
</table>

122 × 40 mm, 4 layers, 1.6 mm thick.

### Layer stackup

Same stackup as v1 (JLC04161H-7628). The images under [Routing](#routing) show what each layer carries.

| Layer | Name | Copper | Use |
| --- | --- | --- | --- |
| 1 | `Toplayer` | 1 oz | Parts, signals |
| 2 | `GND` | 0.5 oz | GND plane |
| 3 | `+3V3` | 0.5 oz | Power planes |
| 4 | `Bottomlayer` | 1 oz | Signals |

### Component Placement

The three nodes have the same placement, repeated at 41 mm pitch. The shared parts sit along the lower edge.

<p align="center">
  <img src="../../docs/images/cluster-pcb-layout-description.png" alt="Top render of the cluster PCB with the blocks of node 0 and the shared parts outlined" width="100%">
</p>

### Routing

All four copper layers, seen from the top:

<table>
    <tr>
        <td align="center" width="50%"><img src="../../docs/images/cluster-pcb-copper-top.png" alt="Layer 1, top copper of the cluster PCB" /></td>
        <td align="center" width="50%"><img src="../../docs/images/cluster-pcb-copper-in1.png" alt="Layer 2, inner GND plane of the cluster PCB" /></td>
    </tr>
    <tr>
        <td align="center"><sub><b>1 Top:</b> almost all routing. +5V_TRUNK zones at the terminals</sub></td>
        <td align="center"><sub><b>2 GND:</b> one solid plane across the whole board</sub></td>
    </tr>
    <tr>
        <td align="center"><img src="../../docs/images/cluster-pcb-copper-in2.png" alt="Layer 3, inner power layer of the cluster PCB" /></td>
        <td align="center"><img src="../../docs/images/cluster-pcb-copper-bottom.png" alt="Layer 4, bottom copper of the cluster PCB" /></td>
    </tr>
    <tr>
        <td align="center"><sub><b>3 +3V3:</b> one +3V3 zone per node, +5V_BUS around them</sub></td>
        <td align="center"><sub><b>4 Bottom:</b> RS485 pair across the board and short crossovers</sub></td>
    </tr>
</table>


## Design verification

| Check | Result |
| --- | --- |
| KiCad DRC against [`cluster-pcb.kicad_dru`](cluster-pcb.kicad_dru) (JLCPCB 4-layer rules), with schematic parity | 0 violations, 0 unconnected, 0 parity errors (2026-12-30) |
| JLCPCB DFM analysis | Passed (2026-12-30) |

## Manufacturing

The boards are made and assembled by JLCPCB. Everything needed for an order is in [`jlcpcb/production_files/`](jlcpcb/production_files/):

| File | Upload as |
| --- | --- |
| `GERBER-cluster-pcb.zip` | Gerber files |
| `BOM-cluster-pcb.csv` | Bill of materials |
| `CPL-cluster-pcb.csv` | Pick and place file |

Order settings that differ from the defaults:

- **Layers:** 4
- **Stackup:** JLC04161H-7628 (see [Layer stackup](#layer-stackup))
- **Solder mask:** black for 24 nodes, for looks. It matches the black enclosure, and the transparent back cover shows the boards
- **Surface finish:** HASL
- **PCB assembly:** yes, top side, **Standard**. Economic makes 4-layer boards only in green

Green with Economic PCBA needs no design change and saves about $50 on 10 clusters. Which setup gets which: [Ordering at JLC](../README.md#ordering-at-jlc).

## Open points

| Item | Note |
| --- | --- |
| RS485 termination | Which clusters get JP1 bridged. Decided by a test once the boards arrive |

