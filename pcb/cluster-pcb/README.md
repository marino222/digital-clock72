# Cluster PCB

> **Revision 2, in design (phase 5.3).** Replaces the [node PCB v1](../node-pcb/README.md) for new orders. All boards and the bus pinout: [PCB overview](../README.md).

Three nodes on one board, 132 × 44 mm. Each node is the v1 node, minus what is removed or shared. The GPIO pinout of v1 stays, so the same [slave firmware](/software/slave/README.md) runs on both boards.

## Changes from v1

Per cluster, compared with three v1 boards:

| Block | 3 × v1 | Cluster | Change |
| --- | --- | --- | --- |
| RP2040, crystal, D1, LDO, display connector, backlight | 3 | 3 | Unchanged |
| Flash | 3 × W25Q32JVS (4 MB) | 3 × the cheapest ≥ 2 MB | Cheaper part |
| RS485 transceiver | 3 | 1 | Shared, receive only |
| Bus connectors (JST GH) | 6 | 2 | Only on the edges. Copper in between |
| Termination (120 Ω + solder jumper) | 3 | 1 | At the output edge |
| USB-C, D2, USB resistors, BOOTSEL button | 3 | 0 | Removed. Flashing over SWD |
| SWD header J4 | 3 × 5 pins | 3 × 6 pins | Plus UART TX for logs |

## Block diagram

```mermaid
flowchart LR
  J3[J3 bus in] === BUS[bus copper:<br>+5V_BUS, GND, RS485] === J2[J2 bus out]
  BUS -- +5V_BUS --> N0 & N1 & N2
  BUS --> U[RS485 receiver] -- RS485_RX --> N0 & N1 & N2
  BUS --- T[120 Ω + JP1]
  J3 -- ADDR --> N0[node 0] -- ADDR --> N1[node 1] -- ADDR --> N2[node 2] -- ADDR --> J2
  N0 -- ADDR_BACK --> J3
```

## Bus between the nodes

The `ADDR` chain runs J3 → node 0 → 1 → 2 → J2 in copper. A row can only start at node 0, because only node 0's J3 reaches a T-junction. So every row length is a multiple of 3.

Only node 0 can start a row, so only node 0 ever sends on `ADDR_BACK`. Its `ADDR_BACK_OUT` goes to J3 pin 1. All other `ADDR_BACK` pins of the nodes and J2 pin 8 stay unconnected. On v1 these were the `SPARE` pins.

## Power

Each node keeps its own D1 and LDO. The power path per node is the [v1 power path](../node-pcb/README.md#power-supply) without USB and D2. `5V_LOCAL` is local to each node.

Without USB, D1 no longer separates two sources. It stays because its drop is part of the backlight current: the 47 Ω of R11 and the measured 39 mA at 5.09 V include D1. Without D1 the LEDs would draw about 43 mA at 5.0 V, above their 40 mA rating.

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
| Flash part | The cheapest ≥ 2 MB. Basic or extended part decides |
| Slave logs on UART | Firmware change: logs to GPIO0 |
| Silkscreen | Fix the clipped test-point table of v1 |
| GND plane across the seams | Continuous between the nodes, not only through traces |
