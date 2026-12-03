# Cluster PCB

> **Revision 2, in design (phase 5.3).** Replaces the [node PCB v1](../node-pcb/README.md) for new orders. All boards and the bus pinout: [PCB overview](../README.md).

Three nodes on one board, 132 × 44 mm. Each node is the v1 node, minus what is removed or shared. The GPIO pinout of v1 stays, so the same [slave firmware](/software/slave/README.md) runs on both boards.

## Changes from v1

Per cluster, compared with three v1 boards:

| Block | 3 × v1 | Cluster | Change |
| --- | --- | --- | --- |
| RP2040, crystal, LDO, display connector, backlight | 3 | 3 | Unchanged |
| Flash | 3 × W25Q32JVS (4 MB) | 3 × the cheapest ≥ 2 MB | Cheaper part |
| RS485 transceiver | 3 | 1 | Shared, receive only |
| Bus connectors (JST GH) | 6 | 2 | Only on the edges. Copper in between |
| Termination (120 Ω + solder jumper) | 3 | 1 | At the output edge |
| D1 (bus → 5V_LOCAL) | 3 | 1 | Shared |
| USB-C, D2, USB resistors, BOOTSEL button | 3 | 0 | Removed. Flashing over SWD |
| SWD header J4 | 3 × 5 pins | 3 × 6 pins | Plus UART TX for logs |

## Block diagram

```mermaid
flowchart LR
  J3[J3 bus in] === BUS[bus copper:<br>+5V_BUS, GND, RS485] === J2[J2 bus out]
  BUS --> D1[D1] -- 5V_LOCAL --> N0 & N1 & N2
  BUS --> U[RS485 receiver] -- RX --> N0 & N1 & N2
  BUS --- T[120 Ω + JP1]
  J3 -- ADDR --> N0[node 0] -- ADDR --> N1[node 1] -- ADDR --> N2[node 2] -- ADDR --> J2
```

## Bus between the nodes

The three nodes are linked by copper, wired exactly like the cable between two v1 boards: node n's output pins go to node n+1's input pins. The `ADDR` chain runs node 0 → 1 → 2. A row can only start at node 0, because only node 0's J3 reaches a T-junction. So every row length is a multiple of 3.

## Power

One D1 feeds `5V_LOCAL` of all three nodes. Each node keeps its own LDO. The power path per node is the [v1 power path](../node-pcb/README.md#power-supply) without USB.

D1 carries about 0.45 A instead of 0.1 A, so its forward voltage is higher than the 0.3 V used for v1. The minimum bus voltage (3.7 V on v1) has to be checked again with this value.

## RS485

One transceiver, receive only. `RO` drives the RX pin (GPIO13) of all three RP2040s. `DE` and `RE` are tied for receive on the board. GPIO12 (TX), GPIO14 (DE) and GPIO15 (RE) stay unconnected. The slave still drives them, which is harmless.

No node can transmit on this board. The slave never transmits ([slave README](/software/slave/README.md)), so nothing is lost today. A return channel would need a new board.

The termination is placed at J2. Bridge JP1 only on the last cluster of a row.

## Flashing and debugging

There is no USB. A blank RP2040 is flashed over SWD, then the [bus update](/software/slave/README.md#firmware-update) takes over. Each node has its own J4, as on v1, plus one pin:

| Pin | Net |
| --- | --- |
| 1 | +3V3 |
| 2 | SWDIO |
| 3 | SWCLK |
| 4 | RUN |
| 5 | GND |
| 6 | UART TX (GPIO0) |

Logs go out on UART TX instead of USB serial. GPIO0 is unconnected on v1.

## Backlight

Unchanged: R11 stays 47 Ω. With the PSU at 5.0 V the LEDs stay below 40 mA. If needed, the brightness setting caps the current. See [power](/power/README.md#brightness).

## Open points

| Item | Note |
| --- | --- |
| Forward voltage and power of D1 at 0.45 A | About 0.15 W in SOD-323. Recheck the minimum bus voltage |
| Flash part | The cheapest ≥ 2 MB. Basic or extended part decides |
| Slave logs on UART | Firmware change: logs to GPIO0 |
| Silkscreen | Fix the clipped test-point table of v1 |
| GND plane across the seams | Continuous between the nodes, not only through traces |
