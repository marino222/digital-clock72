# Power Supply

This document describes how 5 V power is supplied to the clock. The 24-node version is worked out completely. The 72-node version is only estimated, see [72 nodes](#72-nodes).

The power path on an individual board is described in the PCB READMEs: [master](/pcb/master-pcb/README.md#power) and [cluster](/pcb/cluster-pcb/README.md#row-power).

## Contents

- [Power path](#power-path)
- [Input values](#input-values)
- [Currents and ratings](#currents-and-ratings)
- [Voltage at the last node](#voltage-at-the-last-node)
- [Brightness](#brightness)
- [72 nodes](#72-nodes)
- [Open points](#open-points)


## Power path

```mermaid
flowchart LR
  PSU["PSU<br>in the wall socket"] -->|"1 m cable"| EXT["Extension<br>only if needed"]
  EXT --> JACK["Jack<br>in the enclosure"]
  JACK -->|"AWG 18"| M["Master<br>J1 → Q1 → J2"]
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
| Extension | 5.5 × 2.1 mm, AWG 18, at most 2 m, at least 5 A. Only if 1 m is too short | A thinner wire loses too much voltage |
| Jack | [goobay 11638](/docs/datasheets/goobay-11638-dc-jack.pdf): 5.5 × 2.1 mm, 5 A | Fits the plug of the PSU. Centre is +, the metal body is GND |
| Jack to J1 | AWG 18 wire, soldered to the jack | The largest wire that J1 takes |

### Power trunk

The drawing shows the clusters from the back, for both versions.

<p align="center">
  <img src="../docs/images/array-wiring.svg" alt="Wiring of the cluster PCBs seen from the back, for 24 and 72 nodes. Trunk, bus and power trunk" width="100%">
</p>

The wires are AWG 18. They plug into [HDGC4001SMD-S-2P](/docs/datasheets/HDGC4001SMD-S-2P-terminal.pdf) push-in terminals: J2 on the master, J8 (in) and J9 (out) on the clusters.

## Input values

All calculations on this page use these values.

- **Measured:** measured on the node PCB v1. Details in [tests](/tests/README.md).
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
| Wire from the jack to J1 | 0.2 m | |

The copper on the boards and the contacts of the plug and the jack are left out.

## Currents and ratings

Everything here is calculated with the worst case of 84 mA per node.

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
| Jack | [goobay 11638](/docs/datasheets/goobay-11638-dc-jack.pdf) | 5 A | 2.4 A | Too small |
| Push-in terminal | [HDGC4001SMD-S-2P](/docs/datasheets/HDGC4001SMD-S-2P-terminal.pdf) | 9 A | 2.4 A | 6.4 A |
| F1, PTC fuse | [SMD1206B110TFT](/docs/datasheets/SMD1206B110TFT-ptc-fuse.pdf) | Holds 1.1 A, trips at 2.2 A | 0.25 A | 0.50 A |
| FPC bus link, 2 contacts | [AFC01-S08FCA-00](/docs/datasheets/AFC01-S08FCA-00-fpc-connector.pdf) | 1 A | Not used | 0.25 A |

## Voltage at the last node

Every wire and every contact loses some voltage. The last row is at the end of the path, so it gets the least. A node needs at least **3.7 V** on +5V_BUS. Below that, its 3.3 V regulator can't keep up ([v1 README](/pcb/node-pcb/README.md#how-much-input-voltage-does-one-board-need)).

The table follows the path for 24 nodes, with a 2 m extension:

- **Expected:** PSU at 5.0 V, 3 mΩ per terminal contact (assumed).
- **Worst case:** PSU at 4.75 V, 20 mΩ per terminal contact (datasheet limit).

| Step | Expected | Worst case |
| --- | --- | --- |
| PSU, at the plug | 5.00 V | 4.75 V |
| Extension, 2 m | −0.20 V | −0.20 V |
| Wire from the jack to J1 | −0.02 V | −0.02 V |
| Terminal J1, 2 contacts | −0.01 V | −0.10 V |
| Q1 | −0.02 V | −0.02 V |
| **At the master output** | **4.75 V** | **4.41 V** |
| Power trunk, 8 hops | −0.13 V | −0.74 V |
| F1 | −0.05 V | −0.05 V |
| **Last node** | **4.57 V** | **3.62 V** |
| Margin to 3.7 V | 0.87 V | −0.08 V |

**How to read this:**

- With the expected values, every node has plenty of margin.
- In the worst case, the last node ends up slightly below the limit. This is pessimistic: all limits are hit at once, and each node is counted with 84 mA. In reality the backlight draws less at a lower voltage, so the drop is smaller too.
- Without the extension, both results are 0.20 V higher.


## Brightness

The backlight current is not regulated. It follows the voltage on +5V_BUS: about 2 mA less for every 0.1 V less. This has three effects:

**1. The feed dims all displays equally.** A 2 m extension costs 0.20 V, about 4 mA. You see no difference between the displays.

**2. The power trunk dims the later rows.** This one can be visible, because the rows then differ from each other:

| First row to last row, 24 nodes | Expected | Worst case |
| --- | --- | --- |
| Voltage difference | 0.10 V | 0.58 V |
| Backlight current | −2 mA (−5 %) | −12 mA (−30 %) |

The expected difference is about the same as normal part tolerances.

**3. Too much voltage overloads the LEDs.** They are rated for 40 mA. At 5.25 V they would draw about 42 mA. The PSU can deliver up to 5.25 V.

## 72 nodes

The power path for 72 nodes isn't verified yet. 

A row has two clusters. The first one takes its power from the power trunk. The second one gets +5V_BUS from the first, over the FPC bus link. That link is counted with 60 mΩ: measured on v1 with a JST cable, assumed to be the same for the FPC.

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



## Open points

| Item | What to do |
| --- | --- |
| Contact resistance of the HDGC terminals | Measure it on the first cluster, before the 24-node version is wired. The most important open value |
| PSU voltage | Measure at the master under load. Must not be above 5.0 V |
| Length of the feed | Measure the route from the wall socket to the clock. Decides if the extension is needed |
| Inrush current | Not measured. Check that the PSU starts with all clusters connected |
| Brightness difference at 72 nodes | If the measurement confirms it: feed the power trunk from both ends, or a regulated LED current in a later PCB revision |
