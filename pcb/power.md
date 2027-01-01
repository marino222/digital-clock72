# Power Supply

This document describes how 5 V power is supplied to the clock. The 24-node version is worked out completely. The 72-node version is only estimated, see [72 nodes](#72-nodes).

The power path on an individual board is described in the PCB READMEs: [master](/pcb/master-pcb/README.md#power) and [cluster](/pcb/cluster-pcb/README.md#row-power).

## Contents

- [Power path](#power-path)
- [Currents and ratings](#currents-and-ratings)
- [Voltage at the last node](#voltage-at-the-last-node)
- [Brightness](#brightness)
- [72 nodes](#72-nodes)
- [Input values](#input-values)

## Power path

```mermaid
flowchart LR
  PSU["PSU<br>in the wall socket"] -->|"1 m cable"| PIG["Pigtail<br>socket outside the clock"]
  PIG -->|"AWG 18"| M["Master<br>J1 → Q1 → J2"]
  M -->|"AWG 18"| R1["Row 1<br>J8 → J9"]
  R1 -->|"AWG 18"| R2["Row 2<br>J8 → J9"]
  R2 -.-> R8["Row 8<br>J8"]
```

The path has two parts:

- **Feed:** from the PSU to the master. It carries the current of the whole clock.
- **Power trunk:** from the master to the rows, from one cluster to the next. Each row takes its share, so the current gets smaller with every hop.

On each cluster, the fuse F1 separates the row from the power trunk. Behind F1 the net is called +5V_BUS. It feeds the nodes of that row.

### Feed

| Part | Choice | Why |
| --- | --- | --- |
| PSU | Mean Well [GST25E05-P1J](/docs/datasheets/GST25E-spec.pdf): 5 V, 4 A, Euro plug, 1 m cable (AWG 16) | Its overload limit is documented. The master has no fuse, so the PSU protects the power trunk |
| Pigtail | AWG 18, 5.5 × 2.1 mm socket, at least 5 A, at most 2 m long | A thinner or longer wire loses too much voltage. J1 takes AWG 18 at most |

The pigtail is a cable with a socket on one end and bare wires on the other. The bare wires go into J1 on the master. The socket hangs outside the clock, and the PSU plugs into it. Centre is +. Check the polarity with a multimeter before connecting it to J1.

The enclosure has two holes for the pigtail: through the back cover when the clock stands on its feet, through the bottom when it hangs on the wall. See [mechanical](/mechanical/README.md#cable-exit).

### Power trunk

The drawing shows the clusters from the back, for both versions.

<p align="center">
  <img src="../docs/images/array-wiring.svg" alt="Wiring of the cluster PCBs seen from the back, for 24 and 72 nodes. Feed, trunk, bus and power trunk" width="100%">
</p>

The wires are AWG 18. They plug into [HDGC4001SMD-S-2P](/docs/datasheets/HDGC4001SMD-S-2P-terminal.pdf) push-in terminals: J2 on the master, J8 (in) and J9 (out) on the clusters.

## Currents and ratings

Everything here is calculated with the worst case of 84 mA per node, see [Input values](#input-values).

| | 24 nodes | 72 nodes |
| --- | --- | --- |
| Rows | 8 rows × 3 nodes | 12 rows × 6 nodes |
| One row | 0.25 A | 0.50 A |
| All nodes | 2.0 A | 6.1 A |
| Master | 0.35 A | 0.35 A |
| **Total** | **2.4 A, 12 W** | **6.4 A, 32 W** |
| **PSU, 1.25 × total, rounded up** | **≥ 3 A** | **≥ 8 A** |

The highest current in each part, against its rating:

| Part | Datasheet | Rating | 24 nodes | 72 nodes |
| --- | --- | --- | --- | --- |
| PSU | [GST25E](/docs/datasheets/GST25E-spec.pdf) | 4 A | 2.4 A | Too small |
| Pigtail | Product page | 5 A | 2.4 A | Too small |
| Push-in terminal | [HDGC4001SMD-S-2P](/docs/datasheets/HDGC4001SMD-S-2P-terminal.pdf) | 9 A | 2.4 A | 6.4 A |
| F1, PTC fuse | [SMD1206B110TFT](/docs/datasheets/SMD1206B110TFT-ptc-fuse.pdf) | Holds 1.1 A, trips at 2.2 A | 0.25 A | 0.50 A |
| FPC bus link, 2 contacts | [AFC01-S08FCA-00](/docs/datasheets/AFC01-S08FCA-00-fpc-connector.pdf) | 1 A | Not used | 0.25 A |

## Voltage at the last node

**The last node is expected to get 4.59 V. It needs at least 3.7 V, so there is plenty of margin.** Below 3.7 V, its 3.3 V regulator can't keep up ([v1 README](/pcb/node-pcb/README.md#how-much-input-voltage-does-one-board-need)).

In the worst case, the last node gets 3.64 V, slightly below the limit. This is pessimistic: all limits are hit at once, and the backlight would draw less current at a lower voltage.

Every wire and every contact loses some voltage, and the last row is at the end of the path. The table follows the path for 24 nodes, with a 2 m pigtail:

- **Expected:** PSU at 5.0 V, 3 mΩ per terminal contact (assumed).
- **Worst case:** PSU at 4.75 V, 20 mΩ per terminal contact (datasheet limit).

| Step | Expected | Worst case |
| --- | --- | --- |
| PSU, at the plug | 5.00 V | 4.75 V |
| Pigtail, 2 m | −0.20 V | −0.20 V |
| Terminal J1, 2 contacts | −0.01 V | −0.10 V |
| Q1 | −0.02 V | −0.02 V |
| **At the master output** | **4.77 V** | **4.43 V** |
| Power trunk, 8 hops | −0.13 V | −0.74 V |
| F1 | −0.05 V | −0.05 V |
| **Last node** | **4.59 V** | **3.64 V** |
| Margin to 3.7 V | 0.89 V | −0.06 V |

Every metre less of pigtail adds 0.10 V to both results. At 1 m, the last node stays just above the limit even in the worst case.

## Brightness

The backlight current is not regulated, so the brightness follows the voltage. The last row is expected to be about 5 % dimmer than the first, which is about the same as normal part tolerances (worst case: 30 %). The supply must not go above 5.0 V at the master, because too much voltage overloads the LEDs.

## 72 nodes

The power path for 72 nodes isn't verified yet. 

A row has two clusters. The first one takes its power from the power trunk. The second one gets +5V_BUS from the first, over the FPC bus link. That link is counted with 60 mΩ: measured on v1 with a JST cable, assumed to be the same for the FPC.

The table starts with 5.0 V at the output of the master. The losses before it, in the feed and in Q1, are not included.

| | 3 mΩ per contact (assumed) | 20 mΩ per contact (datasheet limit) |
| --- | --- | --- |
| Power trunk, 12 hops | −0.55 V | −3.2 V |
| F1 | −0.11 V | −0.11 V |
| FPC bus link | −0.02 V | −0.02 V |
| **Last node** | **4.33 V** | **Does not work** |
| First row to last row | −0.46 V, −9 mA (−24 %) | |

- Even with 3 mΩ, the last rows are visibly dimmer.
- So 72 nodes need measured terminals first, and probably a second feed at the other end of the power trunk.
- The feed carries 6.4 A. To lose only 0.1 V, it can be 0.37 m long with AWG 18, or 0.59 m with AWG 16.

## Input values

All calculations on this page use these values. They are listed here so the results can be checked.

- **Measured:** measured on the node PCB v1. Details in [tests](/tests/README.md#measurements-on-the-node-pcb-v1).
- **Datasheet:** given by the manufacturer.
- **Assumed:** estimated values.

**Measured**

| Value | | Where |
| --- | --- | --- |
| Node, backlight off, CPU idle | 33 mA | Section L |
| Node, clock running, backlight 100 % | 77 mA | Section L |
| **Node, worst case:** backlight 100 %, CPU fully loaded | **84 mA** | Section L |
| Backlight current at 5.09 V | 39 mA | Section H |
| Backlight current at 4.75 V | 31 mA | Section M |

**Datasheet**

| Value | | Datasheet |
| --- | --- | --- |
| Output voltage | 5 V ± 5 %, so 4.75 to 5.25 V at the plug | PSU, [GST25E](/docs/datasheets/GST25E-spec.pdf) |
| Contact resistance | 20 mΩ max. per contact | Terminals, [HDGC4001SMD-S-2P](/docs/datasheets/HDGC4001SMD-S-2P-terminal.pdf) |
| Resistance of F1 | 210 mΩ max. | PTC fuse, [SMD1206B110TFT](/docs/datasheets/SMD1206B110TFT-ptc-fuse.pdf) |
| Resistance of Q1 | 8.2 mΩ max. | Reverse-polarity MOSFET, [AO4447A](/docs/datasheets/AO4447A-pmosfet.pdf) |
| Backlight current, rated | 40 mA | Display, [HZ0128QVPHGWS01N](/docs/datasheets/HZ0128QVPHGWS01N-AA.pdf) |
| Resistance of the wire | 20.9 mΩ per metre | Standard value for AWG 18 copper wire, no datasheet |

**Assumed**

| Value | | Note |
| --- | --- | --- |
| Master current | 0.35 A | Peak of the ESP32-S3 with Wi-Fi |
| Contact resistance, expected | 3 mΩ per contact | Has the largest effect on the results |
| Wire between two rows | 45 mm | |
| Pigtail, from J1 to the socket | 2 m | The longest allowed |

The copper on the boards and the contact between the PSU plug and the pigtail are left out.
