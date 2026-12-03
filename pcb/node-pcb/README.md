# Node PCB


Each pixel node is one self contained board carrying one microcontroller and one round LCD, wired to its neighbors over a shared bus. The full array is this same board built N times, with a target of 72 nodes. This README describes one of the nodes.

## What the board contains

- An RP2040 microcontroller and an external flash chip
- A connector for the GC9A01 round LCD
- An RS485 transceiver and two bus connectors so boards can be daisy chained
- Power regulation, with separate rails for the logic and the display backlight
- USB-C and/or SWD pads for flashing firmware


## Design reference

The board layout follows Raspberry Pi's RP2040 [hardware design guidelines](/docs/datasheets/hardware-design-with-rp2040.pdf), which include a minimal RP2040 example design. Its KiCad files are open source, so they are used as the starting reference.

![RP2040 minimal design example](/docs/images/rp2040_minimal_design_example.png)

The image above shows this minimal design. Core components like the crystal oscillator, flash chip, and voltage regulator should stay the same. From there:

- Remove unnecessary I/O pins
- Add a 12-pin ZIF connector for the display
- Add the components needed for RS485 communication
- Add connectors for the power supply (power is not longer supplied via USB)
- Replace the Bootsel jumper pins (J2) with a button

Only SMD components are used, so the boards can be assembled by machine.


## Block diagram 

![Block diagram of PCB components](/docs/images/pcb_block_diagram.png)

## List of components

> All components need to be available in the JLCPCB parts library so they can be used for automatic assembly. Should they not be available, a suitable alternative has to be found.

Common parts like resistors and capacitors are not shown in this list. They may be viewed on the BOM of the final PCB design.

| Part | Manufacturer number | JLCPCB part number |  used in reference design |
| --- | --- | --- | --- | 
| MCU | RP2040 | C2040 | ✅ |
| Flash, 4 MB | W25Q32JVS | C97521 | ✅ |
| Crystal, 12 MHz | ABM8-272-T3 | C20625731 | ✅ |
| USB-C connector | TYPE-C-31-M-12 | C165948 | ❌ |
| BOOTSEL button | TS-1187A-B-A-B | C318884 | ❌ |
| RS485 transceiver | THVD1450DR | C2671361  | ❌ |
| ZIF, vertical | AFC11-S12ICA-00 | C262499 | ❌ |
| Schottky diode | B5819W SL | C8598 | ❌ |
| JST connector, 8-pin | BM08B-GHS-TBT(LF)(SN) | C133062 | ❌ |
| LDO voltage regulator | AP2112K-3.3TRG1 | C51118 | ❌ |


> Note that the listed flash chip isn't the same as in the reference design. There a 16 Mb chip is used, which is very likely overkill for this project. To save costs this is scaled down to a 4 Mb chip. For this purpose the [hardware design guidelines](/docs/datasheets/hardware-design-with-rp2040.pdf) explicitly states that most 25-series flash devices may be used. So by using a smaller capacity storage from the same manufacturer shouldn't cause any trouble.

---
---
# Designing the PCB

As a starting point, the KiCad files of the minimal example mentioned above we're copied. 

## Adjusting schematic

The first step is to adjust the [schematic](/docs/datasheets/rp2040-design-example-schematic.pdf) to our needs.

### Power supply

<table>
    <tr>
        <td><b>Before</b></td>
        <td><b>After</b></td>
    <tr>
        <td><img src="/docs/images/minimal-example-power.png" alt="Minimal design example power block" /></td>
        <td><img src="/docs/images/schematic-power.png" alt="schematic power block" /></td>
    </tr>
</table>

The image on the left shows the power block of the minimal example, the image on the right shows our version. What changed:

- The Micro USB connector is replaced by a USB-C connector (J1). Its shield pins are tied directly to ground. The two D+ pins (A6/B6) are tied together, and so are the two D- pins (A7/B7), so the port works in either plug orientation. Both pairs then run to the MCU through 33 Ω series resistors.
- CC1 and CC2 are each pulled down with a 5.1 kΩ resistor. This is what tells the host that our board is a sink, so it enables +5 V on VBUS.
- To supply a steady 3.3V, the AP2112K-3.3TRG1 voltage regulater was chosen. This differs from the reference design, mainly because it has a lower dropout voltage (see below)

**Two power sources, two diodes**

During normal operation the board is not powered over USB, that port is only for development and testing. Power comes in over a JST connector, which also carries the RS485 signal lines. Each node has two of these connectors, so a board can be passed through to the next one in a daisy chain.

That means both sources can be present at the same time, so two Schottky diodes keep them apart:

- **D1** sits between the bus (JST) +5 V net and the board's internal +5 V node (`5V_LOCAL`). It lets the bus feed the board, but stops the USB port from feeding the other boards on the bus.
- **D2** sits between the USB-C VBUS pin and that same internal node. It lets the USB port feed the board, but blocks current from flowing back into the USB connector.

If both sources are active, the board is simply supplied from the one with the higher potential. The price for this protection is a voltage drop across the diode, which is what the rest of this section is about.

#### How much input voltage does one board need?

Figure 1 shows a simplified version of our power supply circuit. The standard case is that the board is supplied over the bus, so the path is JST → D1 → LDO.

<table>
    <tr>
        <td><img src="/docs/images/psu-simplified-circuit.png" alt="Simplified power path of one node: VBUS and USB-C each feed the LDO through their own Schottky diode" height="230" /></td>
        <td><img src="/docs/images/schottky-diode-voltage-drop.png" alt="Forward current over forward voltage of the B5819W Schottky diode" height="230" /></td>
    </tr>
    <tr>
        <td><b>Figure 1:</b> Simplified power path of one node. Both inputs reach the LDO through their own Schottky diode, so whichever drives the input, one diode drop is always in the way.</td>
        <td><b>Figure 2:</b> Forward characteristics of the B5819W. At I_F = 100 mA (red dot) the forward voltage is roughly 0.3 V.</td>
    </tr>
</table>


Measured on the prototype ([tests](/tests/README.md), section L), one board draws at most 84 mA. The calculation below uses **100 mA per board** as a round upper bound.

Two parts in that path define the minimum input voltage, both taken at 100 mA:

| Part | Value at 100 mA | Source |
| --- | --- | --- |
| Schottky diode (B5819W) | V_F ≈ 0.3 V | [datasheet](/docs/datasheets/schottky-diode-B5817W-589W.pdf), see Figure 2 |
| AP2112K LDO | V_in - V_out ≈ 45 mV | [datasheet](/docs/datasheets/AP2112-LDO.pdf), see Performance Characteristics |

The 45 mV is the LDO's *dropout voltage*: the **minimum** difference the regulator needs between its input and its output. If V_in - V_out falls below it, the LDO drops out of regulation and the 3.3 V rail starts to sag. With V_out = 3.3 V that gives:

```
V_in(LDO) >= V_out + V_dropout = 3.3 V + 0.045 V = 3.345 V
V_bus     >= V_in(LDO) + V_F   = 3.345 V + 0.3 V = 3.645 V
```

So the +5 V on the bus connector must never drop below **≈3.7 V**, anywhere in the installation.

#### How much is left at the last board?

How the boards are chained, how much voltage is left at the last board of a row, and how to size the PSU is described in the [power supply README](/power/README.md). In short: with the measured values, the last board of a row still gets more than 4.5 V, well above the 3.7 V minimum.


### Flash storage

<table>
    <tr>
        <td><b>Before</b></td>
        <td><b>After</b></td>
    </tr>
    <tr>
        <td><img src="/docs/images/minimal-example-flash.png" alt="Minimal design example flash block" /></td>
        <td><img src="/docs/images/schematic-flash.png" alt="schematic flash block" /></td>
    </tr>
</table>

The only changes here are replacing the BOOTSEL jumper J2 with a button (SW1) for easier entry into bootselect mode, and swapping in a different flash chip that shares the exact same footprint as the one in the reference design.

### RS485 communication

![Schematic RS485](/docs/images/schematic-rs485.png)

**Why this transceiver.** The THVD1450DR is a 1/8 unit-load part, so up to 256 nodes can share one bus segment. Since the array targets 72 nodes, that leaves plenty of headroom. It is also a common, widely available part and is stocked by JLCPCB.

**What the circuit does.** U4 runs off +3V3 and connects the RP2040's UART to the differential pair:

- `GPIO12_TX` → `DI` and `RO` → `GPIO13_RX` carry the data.
- `GPIO14_DE` and `GPIO15_RE` control the direction. Both are pulled to GND through 10 kΩ (R6, R9), so on power-up the driver is disabled and the receiver is enabled.
- C18 (100 nF) sits directly at pin 8, with C19 (1 µF) immediately upstream on the same 3V3 feed.

This follows the layout guidelines in the chip's [datasheet](/docs/datasheets/thvd1450.pdf), which ask for a 100–220 nF cap as close as possible to VCC, at least two vias per decoupling connection, and 1–10 kΩ resistors on the enable lines to limit noise currents during transients. 

**Termination.** R12 (120 Ω) is populated on every board but sits in series with solder jumper JP1, so it is only in circuit once that jumper is bridged. That matters because of how the array is wired. Looking back at the [wiring diagram](/docs/images/wiring-diagram.png), this is not one continuous bus. The 72 nodes are split into 12 rows of 6, each fed from its own injection point, so electrically there are 12 separate branches. Each branch is a short run, and terminating all 24 ends is likely overkill. How many jumpers actually need bridging still has to be measured on real hardware.


### Daisy chain connector

![Schematic daisy chain connector](/docs/images/schematic-connector.png)

Boards are linked with 8-pin JST GH connectors (BM08B-GHS-TBT), one in (J3) and one out (J2). 

The eight lines are allocated as follows:

| Pins | Net | Notes |
| --- | --- | --- |
| 1, 4 | GND | Split across two pins |
| 2, 3 | +5V (VBUS) | Split across two pins |
| 5, 6 | RS485_A / RS485_B | Passed straight through |
| 7 | ADDR | Point to point, for auto-addressing |
| 8 | SPARE | Point to point, reserved |

Power and ground each get two pins on purpose. The GH series is rated for 1.0 A per contact with AWG #26 wire, so doubling up gives a comfortable 2 A budget.

The last two lines are wired differently from the rest. Power, ground and the RS485 pair passed straight through the board, `ADDR` and `SPARE` are not. `ADDR_IN`/`SPARE_IN` on J3 and `ADDR_OUT`/`SPARE_OUT` on J2 are four separate nets going to four separate GPIOs. `ADDR` is used for the auto adressing feature. `SPARE` is the same arrangement with nothing assigned to it yet, wired up proactively so a future feature can use it without a board change. `ADDR` and `SPARE` are directly wired to the MCU's GPIO pins, which could in theory be damaged by too large current delivery. Therefore, four 1 kΩ resistors are wired in series.

C20 (10 µF) provides local bulk decoupling between +5V and GND at the connector.
### SWD Debug

![Schematic SWD debug](/docs/images/schematic-debug.png)

An SWD header (J4) was added alongside USB-C to make flashing and debugging easier. The footprint is from a 2.54 mm header pin. Spring loaded pogo pins with the same pitch can be inserted into the through holes.

On the other end, the plan is to drive it from a second Raspberry Pi Pico running the official debugprobe firmware, which handles both flashing and interactive debugging over the same three wires.

### SPI display

![Schematic SPI](/docs/images/schematic-spi.png)

The display's flex cable plugs into J5, a 12-pin ZIF connector, so the panel can be swapped without soldering. The pinout follows the panel [datasheet](/docs/datasheets/HZ0128QVPHGWS01N-AA).

| Pin | Net | Purpose |
| --- | --- | --- |
| 1 | GND | |
| 2 | LEDK | Backlight cathode, switched by Q1 |
| 3 | LEDA | Backlight anode, +5V through R11 |
| 4 | +3V3 | VDD, analog supply |
| 5, 6 | GND | |
| 7 | D/C | Data / command select |
| 8 | CS | Chip select, active low |
| 9 | SPI0_SCK | Serial clock |
| 10 | SPI0_TX | Serial data in |
| 11 | RESET | Active low |
| 12 | GND | |
| 13, 14 | GND | Mounting tabs |

Most pins are straightforward: SPI signals, `RESET`, power and ground. VDD runs from +3V3 (2.8 V typical, 4.6 V max). Only the backlight uses +5V.

**Backlight.** The panel has two white LEDs in parallel (VF ≈ 3.0 V, IF = 40 mA) and no driver of its own.

- **Anode (`LEDA`)** is fed from +5V, since 3.3 V leaves too little headroom above the 3.0 V forward voltage.
- **Cathode (`LEDK`)** is switched to ground by Q1, an S8050 NPN transistor.
- **`BL_PWM`** drives Q1's base through R13 (2.2 kΩ). PWM duty cycle sets the brightness.
- **R14** (10 kΩ) pulls the base low, so the backlight stays off until the firmware turns it on.

R11 (47 Ω) in series with the anode sets the current:

```
I = (5 V − 3.0 V − 0.2 V) / 47 Ω ≈ 38 mA
```

The 0.2 V is Q1's saturation voltage. The result sits just under the 40 mA rating.

**Measured** ([tests](/tests/README.md), sections H and M): 39 mA at 5.09 V. Since nothing regulates the current, it follows the supply: about 2 mA less for every 0.1 V less, 31 mA at 4.75 V on the bus. At 5.25 V it would be about 42 mA, above the rating. Two options for the next revision:
- R11 = 56 Ω keeps the LEDs below 40 mA up to 5.25 V.
- A constant-current LED driver would also make the brightness independent of the supply voltage.

What this means for the whole clock is described in the [power supply README](/power/README.md#brightness).

## PCB Layout

The board follows the outline, which was defined in the [mechanical design](/mechanical/README.md#pcb-outline). The display panel is mounted to the back of the board, and the boards are fully assembled by JLCPCB.

<table>
    <tr>
        <td align="center" width="50%"><img src="/docs/images/pcb-render-top.png" alt="3D render of the node PCB, top view" /></td>
        <td align="center" width="50%"><img src="/docs/images/pcb-render-bottom.png" alt="3D render of the node PCB, bottom view" /></td>
    </tr>
    <tr>
        <td align="center"><sub>Top</sub></td>
        <td align="center"><sub>Bottom</sub></td>
    </tr>
</table>


### Layer stackup

A 4-layer board was chosen over a 2-layer one. The RP2040 needs a lot of short, clean decoupling and ground connections, and squeezing that plus the QSPI flash bus, USB and the display SPI onto two layers would mean compromises everywhere. The stackup is JLCPCB's standard  1.6 mm 4-layer build [JLC04161H-7628 Stackup](https://jlcpcb.com/impedance).

| Layer | Name | Copper weight | Use |
| --- | --- | --- | --- |
| 1 | `Toplayer` | 1 oz | Signal, all components, almost all routing |
| 2 | `GND` | 0.5 oz | Solid **GND** plane |
| 3 | `+3V3` | 0.5 oz | Power plane: **+3V3** pour, with zones for `+5V_BUS` and `VBUS_USB-C` |
| 4 | `Bottomlayer` | 1 oz | Additional signal lines|


### Component Placement

Placement follows the blocks from the [schematic](/pcb/schematic.pdf). The image below tries to classify each area of the pcb.

<p align="center">
  <img src="/docs/images/pcb-layout-description.png" alt="Top view of the layout with the functional blocks outlined" width="520">
</p>


### Routing

Multiple net classes are used to define track widths and clearances. A custom ruleset for DRC was used (see below).

These two main design principles were followed:

**Critical nets stay on one layer.** The QSPI flash bus, the crystal lines and the display SPI signals are routed entirely on `F.Cu` with no vias at all, so the ground plane underneath them is never interrupted.

**The bottom layer stays almost empty.** The bottom is used only for short crossovers that could not be solved on top. Everything else is left to the two inner planes, and about half of all vias on the board are ground stitching vias tying the top copper down to the GND plane.

<table>
    <tr>
        <td align="center" width="50%"><img src="/docs/images/pcb-routing-top.png" alt="Top side of the node PCB" /></td>
        <td align="center" width="50%"><img src="/docs/images/pcb-routing-bottom.png" alt="Routing on the bottom copper layer" /></td>
    </tr>
    <tr>
        <td align="center"><sub><b>Top side:</b> all components and nearly all routing</sub></td>
        <td align="center"><sub><b>Bottom layer:</b> only a few short crossovers, the rest is left to the planes</sub></td>
    </tr>
</table>


## Design Verification

**Schematic review with AI.** The schematic was run through [traceformer.io](https://traceformer.io), an AI based design review tool, to look for electrical mistakes.

**DRC inside KiCad.** KiCad's own defaults say nothing about what the fab can actually build, so the board is checked against [`node-pcb.kicad_dru`](node-pcb/node-pcb.kicad_dru). That file is a ruleset generated from JLCPCB's published [capabilities](https://jlcpcb.com/capabilities/pcb-capabilities), taken from [kicad-druid](https://github.com/Cimos/kicad-druid) in the `4L-1oz` variant matching this order (4 layer, 1 oz outer / 0.5 oz inner).

**JLCPCB DFM analysis** The exported gerbers were additionally run through JLCPCB's DFM analysis tool. It reviews the actual production files against their process and catches what a rules file cannot, such as silkscreen over pads or solder mask slivers.


## Manufacturing

The boards are made and assembled by JLCPCB. Everything needed for an order is in [`node-pcb/jlcpcb/production_files/`](node-pcb/jlcpcb/production_files/):

| File | Upload as |
| --- | --- |
| `GERBER-node-pcb.zip` | Gerber files |
| `BOM-node-pcb.csv` | Bill of materials |
| `CPL-node-pcb.csv` | Pick and place file |

Order settings that differ from the defaults:

- **Layers:** 4
- **Stackup:** JLC04161H-7628 (see [Layer stackup](#layer-stackup))
- **PCB assembly:** yes, top side


## Known issues and ideas for revision 2

Everything still to do on the PCB, collected until the next order. Test numbers refer to the [bring-up tests](/tests/README.md#pcb-prototype-design).

**Changes**

| Item | Source |
| --- | --- |
| R11 → 56 Ω, so the backlight stays below 40 mA up to 5.25 V. Or a constant-current LED driver, which also makes the brightness independent of the supply voltage | H4, M3, [power](/power/README.md#brightness) |
| Silkscreen border of the test-point table on the bottom is clipped | A3 |
| Flash → W25Q16 (16 Mbit = 2 MB), as in the reference design. The W25Q32JVS in the part list is 32 Mbit = 4 MB, twice the reference, not less. The note under the part list mixes up bits and bytes. The slave binary is 175 KB today, about 300 KB with more fonts and elements, and needs roughly double that for a firmware update over the bus. 2 MB covers all of it. 1 MB only works without smoothed fonts | [slave](/software/slave/README.md) binary size |

**Limitations**

| Item | Source |
| --- | --- |
| The display's flex cable has no TE pin, so frame updates can't be synced to the panel's refresh. Only a different panel would fix this | H2 |

**Open uncertainties**

| Item | Source |
| --- | --- |
| Inrush current at power-up hasn't been measured yet | — |
| How many of the 12 branches actually need their 120 Ω termination jumper bridged | — |
| Baud rate vs. max bus length for the largest planned install | — |

See the root [README.md](../README.md) for full system context.
