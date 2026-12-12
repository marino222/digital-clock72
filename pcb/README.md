# PCB

The boards of the array. Each board has its own folder and README. This page covers only what boards share: the board list and the connectors between boards.

<p align="center">
  <img src="/docs/images/array-wiring.svg" alt="Wiring of the cluster PCBs seen from the back: desktop with 8 rows of 1 cluster, wall with 12 rows of 2 clusters. Trunk, bus and power trunk" width="100%">
</p>

The master feeds data over the **trunk** and power over the **power trunk**. Both reach the first cluster of every row. Inside a row, the **bus** links one cluster to the next and also carries the power.

## Boards

| Board | Folder | Status |
| --- | --- | --- |
| Node PCB v1: one node per board | [`node-pcb/`](node-pcb/README.md) | Built and verified. Frozen, no new orders. The 2×2 development rig runs on it |
| Cluster PCB: three nodes per board, with the T-junction and power feed on the board | [`cluster-pcb/`](cluster-pcb/README.md) | In design (phase 5.3). Replaces v1 for new orders |
| Master PCB: power entry, master and start of the trunk, on the back of the array | `master-pcb/` | Planned (phase 5.3) |

Every node keeps the GPIO pinout of v1. One [slave firmware](/software/slave/README.md) runs on all node boards.

## Bus connector

All boards use the same 8-pin pinout. The connector type is a board choice, see the board README. v1 uses JST GH cables, the cluster uses 0.5 mm FFC cables. The two don't plug into each other.

A board has one input (J3) and one output (J2). J3 is numbered mirrored: J3 pin k carries what J2 pin 9 − k carries. A straight cable connects J2 pin k to J3 pin 9 − k, so the cable needs no crossing. An FFC must be **type A** (contacts on the same side at both ends). Type B reverses the order and puts +5V_BUS on the `ADDR` pins.

| J2 pin (out) | J3 pin (in) | Net | Notes |
| --- | --- | --- | --- |
| 1, 4 | 8, 5 | GND | Two contacts |
| 2, 3 | 7, 6 | +5V_BUS | Two contacts |
| 5 | 4 | RS485_A | Passed straight through |
| 6 | 3 | RS485_B | Passed straight through |
| 7 | 2 | ADDR | Point to point, from the last node of one board to the first node of the next |
| 8 | 1 | ADDR_BACK | Optional. Only a board that can start a row uses it |

## Trunk connector

The trunk connects the master to the first board of every row. Connector and cable are the same as on the bus of the cluster. J6 is the input and is numbered like J3. J7 is the output and is numbered like J2.

| J7 pin (out) | J6 pin (in) | Net | Notes |
| --- | --- | --- | --- |
| 1, 4 | 8, 5 | GND | Two contacts |
| 2, 3 | 7, 6 | – | Unconnected |
| 5 | 4 | RS485_A | Same pair as on the bus |
| 6 | 3 | RS485_B | Same pair as on the bus |
| 7 | 2 | ADDR | `ADDR_BACK` of row k arrives as `ADDR` of row k + 1 |
| 8 | 1 | – | Unconnected |

There is no 5 V on the trunk. It would carry the current of all rows. Power has its own trunk on wire terminals, see [power](/power/README.md).

`ADDR` and `ADDR_BACK` carry the addressing frames, described in the [slave README](/software/slave/README.md#addressing).
