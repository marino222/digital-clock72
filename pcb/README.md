# PCB

Each board has its own folder and README. This image shows how the boards will be connected. It presents two possible arrangements.

<p align="center">
  <img src="../docs/images/array-wiring.svg" alt="Wiring of the cluster PCBs seen from the back: 24 nodes with 8 rows of 1 cluster, 72 nodes with 12 rows of 2 clusters. Feed, trunk, bus and power trunk" width="100%">
</p>

The master feeds data over the **trunk** and power over the **power trunk**. Both reach the first cluster of every row. Inside a row, the **bus** links one cluster to the next and also carries the power.

A **row** is a chain of clusters that starts at the trunk. With 24 nodes, a row is one cluster and stands upright: 8 rows side by side. Seen from behind, row 1 is on the right. With 72 nodes, a row is two clusters and lies flat: 12 rows on top of each other.

How the boards are held is described in the [mechanical design](/mechanical/README.md).

## Boards

| Board | Folder | Status |
| --- | --- | --- |
| Node PCB v1: one node per board | [`node-pcb/`](node-pcb/README.md) | Built and verified. Frozen, no new orders. The 2×2 development rig runs on it |
| Cluster PCB: three nodes per board, with the T-junction and power feed on the board | [`cluster-pcb/`](cluster-pcb/README.md) | Design finished, not built yet (phase 5.3). Replaces v1 for new orders |
| Master PCB: power entry, master and start of the trunk, on the back of the array | [`master-pcb/`](master-pcb/README.md) | Design finished, not built yet (phase 5.3) |

Every node keeps the GPIO pinout of v1. One [slave firmware](/software/slave/README.md) runs on all node boards.

## Connectors

| Connection | Master | Cluster | Type | Carries |
| --- | --- | --- | --- | --- |
| Power entry | J1 in | – | Push-in wire terminal | 5 V from the PSU |
| Power trunk | J2 out | J8 in, J9 out | Push-in wire terminal | 5 V |
| Trunk | J3 out | J6 in, J7 out | 8-pin FPC, 0.5 mm | Data |
| Bus | – | J3 in, J2 out | 8-pin FPC, 0.5 mm | Data and 5 V |

Trunk and bus use the same cable: JUSHUO [JS05A-08P-040-3-4](/docs/datasheets/JS05A-08P-040-3-4-ffc-cable.pdf) (LCSC C53190733), 8 pins, 0.5 mm pitch, 40 mm, contacts on the same side at both ends. The 24-node version needs 8: one from the master to the first cluster and 7 between the clusters.

Data and power need separate trunks. The power trunk carries the current of all rows, up to 6 A. The FPC can carry 1 A at most. The bus carries the current of one row only, so it can share the FPC with the data. See [power](/pcb/power.md).

The FPC carries enough current. One contact is rated 0.5 A. The bus uses two contacts for 5 V, so 1 A. The highest bus current is 0.25 A: the second cluster of a row, 3 nodes × 84 mA worst case. With 24 nodes the bus carries no current, because every row has only one cluster.

## Power

The 24-node clock draws 12 W at most.

| Part | Choice |
| --- | --- |
| PSU | Mean Well [GST25E05-P1J](/docs/datasheets/GST25E-spec.pdf), 5 V, 4 A |
| Cable from the PSU to the master | AWG 18, at most 2 m, with a 5.5 × 2.1 mm socket |
| Wires between the boards | AWG 18 |
| Protection | One fuse per row. The PSU protects the rest |

The wiring, the voltage drop and all calculations are in [power](power.md).

## Ordering at JLC

JLCPCB makes and assembles both boards. Each board README lists its order settings under "Manufacturing". JLC has two assembly tiers (from the JLC docs, 2026-12-14):

| | Economic | Standard |
| --- | --- | --- |
| Setup and stencil | about $10 | about $34 |
| Fee per part type | $3 per Extended part. Basic parts are free | $1.50 per part type, Basic or Extended |
| Solder mask | 2 layers: all colors. 4 layers: green only | All colors |
| Surface finish | HASL. OSP blocks Economic | All |
| Assembled sides | Top only | Top and bottom |

Rules for parts:

- Every part must be Economic-capable. Then a board can change tier and color without a design change.
- Prefer Basic parts. On Economic, every Extended part type costs a fee.
- Don't swap a working part only to save a fee. A swap means checking its ratings again, for a few dollars per order.

Color and tier per setup:

| Board | 24 nodes | 72 nodes |
| --- | --- | --- |
| Cluster, 4 layers | Black, Standard. Matches the black enclosure, and the transparent back cover shows the boards | Green, Economic. The boards are hidden |
| Master, 2 layers | Black, Economic | Black, Economic |

## Bus pinout

J3 is numbered mirrored to J2, so a straight cable connects them. v1 uses the same pinout.

| J2 pin (out) | J3 pin (in) | Net | Notes |
| --- | --- | --- | --- |
| 1, 4 | 8, 5 | GND | Two contacts |
| 2, 3 | 7, 6 | +5V_BUS | Two contacts |
| 5 | 4 | RS485_A | Passed straight through |
| 6 | 3 | RS485_B | Passed straight through |
| 7 | 2 | ADDR | Point to point, from the last node of one board to the first node of the next |
| 8 | 1 | ADDR_BACK | Optional. Only a board that can start a row uses it |

## Trunk pinout

J6 is numbered like J3, J7 like J2.

| J7 pin (out) | J6 pin (in) | Net | Notes |
| --- | --- | --- | --- |
| 1, 4 | 8, 5 | GND | Two contacts |
| 2, 3 | 7, 6 | – | Unconnected |
| 5 | 4 | RS485_A | Same pair as on the bus |
| 6 | 3 | RS485_B | Same pair as on the bus |
| 7 | 2 | ADDR | `ADDR_BACK` of row k arrives as `ADDR` of row k + 1 |
| 8 | 1 | – | Unconnected |

`ADDR` and `ADDR_BACK` carry the addressing frames, described in the [slave README](/software/slave/README.md#addressing).
