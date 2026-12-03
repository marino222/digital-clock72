# PCB

The boards of the array. Each board has its own folder and README.

## Boards

| Board | Folder | Status |
| --- | --- | --- |
| Node PCB v1: one node per board | [`node-pcb/`](node-pcb/README.md) | Built and verified. Frozen, no new orders. The 2×2 development rig runs on it |
| Cluster PCB: three nodes per board | `cluster-pcb/` | In design (phase 5.3). Replaces v1 for new orders |
| Connector PCB: T-junction and power feed at the start of each row | `connector-pcb/` | Planned (phase 5.3) |

Every node keeps the GPIO pinout of v1. One [slave firmware](/software/slave/README.md) runs on all node boards.

## Bus connector

Every board on the bus uses the same 8-pin JST GH connector (BM08B-GHS-TBT). A node has one input (J3) and one output (J2). J3 is numbered mirrored: J3 pin k carries what J2 pin 9 − k carries.

| J2 pin (out) | J3 pin (in) | Net | Notes |
| --- | --- | --- | --- |
| 1, 4 | 8, 5 | GND | Two contacts |
| 2, 3 | 7, 6 | +5V_BUS | Two contacts |
| 5 | 4 | RS485_A | Passed straight through |
| 6 | 3 | RS485_B | Passed straight through |
| 7 | 2 | ADDR | Point to point. J2: `ADDR_OUT`, J3: `ADDR_IN` |
| 8 | 1 | ADDR_ROW / SPARE | Point to point. J3: `ADDR_ROW_OUT`, the first node of a row sends `TRUNK` back to the T-junction. J2: `SPARE`, unused input. Named `SPARE_IN` / `SPARE_OUT` on v1 |

Power and ground each get two contacts. A GH contact is rated for 1.0 A with AWG #26 wire, so one connector carries 2 A.

`ADDR` and `ADDR_ROW` carry the addressing frames, described in the [slave README](/software/slave/README.md#addressing).
