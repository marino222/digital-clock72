# Power Supply

This page describes how the clock is powered, for 24 and 72 nodes: currents, part ratings, the voltage at the last node and the brightness. The power path on one board is described in the [cluster PCB README](/pcb/cluster-pcb/README.md#row-power).

Sources in the tables: **measured** (on v1), **datasheet**, or **assumed**. Everything else is calculated from them.

## Power per node

Measured on v1 ([tests](/tests/README.md), section L), at about 5.1 V:

| Case | Current | Power |
| --- | --- | --- |
| Backlight off, CPU idle | 33 mA | 0.17 W |
| Clock running, backlight 100 % | 77 mA | 0.39 W |
| Worst case: backlight 100 %, CPU fully loaded | 84 mA | 0.42 W |

The backlight is the biggest part (about 40 mA). The CPU adds at most 8 mA, and the colour on the screen doesn't matter. All calculations below use the worst case, 84 mA.

## Power path

<p align="center">
  <img src="../docs/images/array-wiring.svg" alt="Wiring of the cluster PCBs seen from the back, for 24 and 72 nodes. Trunk, bus and power trunk" width="100%">
</p>

1. The PSU feeds the master.
2. The master starts the **power trunk**: AWG 18 wire from row start to row start, on WAGO terminals (J8 in, J9 out).
3. On the first cluster of every row, F1 feeds +5V_BUS of that row.
4. With 72 nodes, the second cluster of a row gets +5V_BUS over the FPC bus link.

| | 24 nodes | 72 nodes |
| --- | --- | --- |
| Rows | 8 rows × 1 cluster | 12 rows × 2 clusters |
| Nodes per row | 3 | 6 |

## Currents and ratings

| | 24 nodes | 72 nodes | Source |
| --- | --- | --- | --- |
| One row | 0.25 A | 0.50 A | |
| All nodes | 2.0 A | 6.1 A | |
| Master | 0.35 A | 0.35 A | assumed (ESP32-S3 peak with Wi-Fi) |
| **Total** | **2.4 A, 12 W** | **6.4 A, 32 W** | |
| **PSU, 5 V** | **≥ 3 A** | **≥ 8 A** | 1.25 × total, rounded up |

Each part against its rating, at its highest current:

| Part | Rating | Source | 24 nodes | 72 nodes |
| --- | --- | --- | --- | --- |
| WAGO terminal J8, J9 | 9 A | datasheet | 2.0 A | 6.1 A |
| Power trunk wire | AWG 18 is the largest wire the WAGO takes | datasheet | 2.0 A | 6.1 A |
| F1, PTC fuse | 1.1 A hold, 2.2 A trip | datasheet | 0.25 A | 0.50 A |
| FPC bus link, 2 contacts | 1 A | datasheet | – | 0.25 A |

The first trunk hop carries all rows. With 72 nodes this is 6.1 A, about two thirds of the WAGO rating.

## Voltage at the last node

Every node needs at least **3.7 V** on +5V_BUS, otherwise its 3.3 V regulator can't keep up ([v1 README](/pcb/node-pcb/README.md#how-much-input-voltage-does-one-board-need)).

The calculation starts at the master output, at 5.0 V.

| Part | Resistance | Source |
| --- | --- | --- |
| Wire of one trunk hop: 45 mm, out and back, AWG 18 | 1.9 mΩ | assumed length, 20.9 mΩ/m |
| WAGO clamp, 4 per hop (out and in, + and GND) | 3 mΩ each | assumed |
| **One trunk hop** | **14 mΩ** | |
| F1 | 210 mΩ | datasheet, highest value given |
| FPC link between two clusters | 60 mΩ | measured on v1 (one JST link, same kind of link) |

Copper on the boards is left out. It is small against these values.

| | 24 nodes | 72 nodes |
| --- | --- | --- |
| Drop along the trunk, to the last row | 0.13 V | 0.55 V |
| Drop over F1 | 0.05 V | 0.11 V |
| Drop over the FPC link | – | 0.02 V |
| **Last node** | **4.82 V** | **4.33 V** |
| Margin to 3.7 V | 1.1 V | 0.6 V |
| Last node, if the WAGO clamps are 0 mΩ | 4.93 V | 4.81 V |

Both setups stay well above 3.7 V. The trunk drop with 72 nodes comes almost entirely from the assumed clamp resistance. It needs a measurement.

## Feed cable

The feed cable from the PSU to the master carries the total current. Every 0.1 V lost there makes all backlights about 2 mA dimmer, by the same amount.

| | 24 nodes | 72 nodes |
| --- | --- | --- |
| Feed resistance for 0.1 V drop (out and back) | 42 mΩ | 16 mΩ |
| Cable length, AWG 18 | 1.0 m | 0.37 m |
| Cable length, AWG 16 | 1.6 m | 0.59 m |

With 72 nodes the feed must be short or thick. Or the PSU is set so that 5.0 V arrives at the master under load.

## Brightness

The backlight current is not regulated. It follows the supply voltage: about 2 mA less for every 0.1 V less. Measured on v1 ([tests](/tests/README.md), sections H and M): 39 mA at 5.09 V, 31 mA at 4.75 V.

The power trunk makes later rows dimmer than the first:

| From the first row to the last row | 24 nodes | 72 nodes |
| --- | --- | --- |
| Voltage difference | 0.10 V | 0.46 V |
| LED current | −2 mA (−5 %) | −9 mA (−24 %) |
| If the WAGO clamps are 0 mΩ | −0.3 mA (−1 %) | −1.3 mA (−3 %) |

- **24 nodes:** the difference is about the same as normal part tolerances.
- **72 nodes:** if the clamp resistance is as assumed, the last rows are visibly dimmer. See open points.
- **Within a row,** the difference is small. Only the FPC link lies between the two clusters (0.02 V).
- **Don't set the supply above 5.0 V at the master.** At 5.25 V the LEDs would draw about 42 mA, above their 40 mA rating.

## Wiring rules

- One PSU, 5.0 V at the master.
- Power trunk in AWG 18, as short as the layout allows.
- Feed cable within the budget above.

## Open points

| Item | Note |
| --- | --- |
| Inrush current | Not measured. If it is high, the PSU size goes up |
| Measure on the real cluster | WAGO clamp resistance, F1, trunk drop. Replaces the assumed values |
| Gradient with 72 nodes | If the measurement confirms it: feed the trunk from both ends, or a fixed LED current in a later PCB revision |
