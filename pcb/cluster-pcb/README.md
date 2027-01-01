# Cluster PCB

> **Revision 2 (phase 5.3). Design finished, not ordered yet.** Replaces the [node PCB v1](../node-pcb/README.md) for new orders. All boards and the shared connector pinouts: [PCB overview](../README.md). The enclosure around the boards: [mechanical design](/mechanical/README.md).

Three nodes on one board. Each node is one RP2040 driving one round display. The cluster also carries the connectors for its power and data.

<p align="center">
  <img src="../../docs/images/cluster-pcb-render-top.png" alt="Render of the cluster PCB, top side" width="800">
</p>

## Why three nodes on one board

The main reason for clustering was that single-node PCBs are very expensive. The clustering is mainly a cost reduction measure, although the PCBs are still on the expensive side, which is why I opted not to pursue the 72-node version. I think with a bit of clever engineering the cost could be brought down even more, but I'm fine with the current state.

The cluster is based on the [node PCB v1](../node-pcb/README.md), and the design choices explained there are still valid. Three nodes now share one RS485 transceiver instead of three, and two bus connectors instead of six. USB-C is gone, so a blank board is flashed over SWD.

<p align="center">
  <img src="../../docs/images/pcb-render-top.png" alt="3D render of the node PCB, top view" /><br>
  <sub>Node PCB v1, the predecessor with one node</sub>
</p>

## What the board contains

- Three RP2040 nodes, each with flash, crystal, LDO, display connector and SWD header
- One shared RS485 transceiver, receive only
- Bus connectors in and out (J3, J2), one on each short edge
- Trunk connectors in and out (J6, J7), the T-junction for the start of a row
- Power terminals in and out (J8, J9) and a fuse (F1) for the row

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

Every part on the board can be assembled with JLC's Economic and Standard PCBA. Keep it that way when a part changes, see [Ordering at JLC](../README.md#ordering-at-jlc).

## Schematic

The full schematic: [`schematic.pdf`](schematic.pdf).

The schematic has a root sheet and one node sheet. The root sheet holds the shared parts like connectors, power and RS485. The node sheet is used three times.

### Row power

<p align="center">
  <img src="../../docs/images/cluster-sch-power.png" alt="Schematic of the row power: push-in terminals J8 and J9 on +5V_TRUNK, F1 from +5V_TRUNK to +5V_BUS" width="480">
</p>

The power trunk enters at J8 and leaves at J9. F1 separates the nodes of this row (+5V_BUS) from the power trunk (+5V_TRUNK). If one row draws too much current, F1 trips and protects the rest of the clock.

With 72 nodes, J8 and J9 of the second cluster in a row stay empty. It gets its power from the first cluster over J3.

Currents and ratings: [power](../power.md#currents-and-ratings).

### Bus and trunk

<p align="center">
  <img src="../../docs/images/cluster-sch-bus-trunk.png" alt="Schematic of the bus connectors J2 and J3 and the trunk connectors J7 and J6" width="100%">
</p>

Both use the [shared pinout](../README.md#bus-pinout) and connect to the same copper. Which connector is used depends on the position of the cluster:

| Position of the cluster | J6, J7 | J3 |
| --- | --- | --- |
| First cluster of a row | Trunk in and out | Empty |
| Further cluster of a row | Empty | From J2 of the cluster before it |

The `ADDR` chain runs through node 0 → 1 → 2 and leaves at J2. Only node 0 connects to the trunk, so a row always starts at node 0 and its length is a multiple of 3.

### RS485

<p align="center">
  <img src="../../docs/images/cluster-sch-rs485.png" alt="Schematic of the RS485 transceiver U4, receive only, with termination R8 and JP1" width="590">
</p>

One transceiver (U4) serves all three nodes. It only receives: R9 and R10 keep the receiver on and the driver off, so no node can transmit. U4 runs from node 0's 3.3 V.

R8 (120 Ω) terminates the bus. It is only in circuit when JP1 is bridged. Which clusters get JP1 bridged is decided by a test once the boards arrive.

### Node sheet

The node sheet is the [node-pcb schematic](../node-pcb/README.md#adjusting-schematic) without USB-C, and with the transceiver and the bus connectors moved to the root sheet. The display connector is now a right-angle type with the same pin mapping, and the flash has 2 MB instead of 4 MB.

- **Flashing:** a blank RP2040 needs SWD once. After that, the [bus update](/software/slave/README.md#firmware-update) takes over.
- **D1 must stay:** it lowers the voltage for the backlight a little. Without it, the LEDs would get more current than they are rated for.
- **Test points per node:** TP1 on `5V_LOCAL` (after D1), TP2 on +3V3, TP3 on +1V1.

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
