# Master PCB

> **In design (phase 5.3).** Ordered together with the [cluster PCB](../cluster-pcb/README.md). All boards and the shared connector pinouts: [PCB overview](../README.md).

The single entry point of the array. The PSU plugs in here. The board starts the power trunk and the data trunk. It carries the master, a Seeed Studio XIAO ESP32-S3.

<p align="center">
  <img src="../../docs/images/master-pcb-render-top.png" alt="Render of the master PCB, top side" width="800">
</p>

## What the board contains

- Power in (J1) and power trunk out (J2)
- Reverse-polarity protection for J1 (Q1)
- Bulk capacitors on the power trunk (C1, C4–C6)
- The master: XIAO ESP32-S3 (U1), soldered by hand
- RS485 transceiver (U2) with switchable termination (R4, JP1)
- Trunk out (J3): RS485 and the first `ADDR` link

## List of components

Resistors and capacitors are not listed. They are all JLC Basic parts.

| Part | Manufacturer number | JLCPCB | JLC type | Count |
| --- | --- | --- | --- | --- |
| Master | Seeed Studio XIAO ESP32-S3 (113991114) | – | Not assembled | 1 |
| P-MOSFET, reverse polarity | UMW AO4447A | C7588050 | Extended | 1 |
| Schottky diode | B5819W SL | C8598 | Basic | 1 |
| RS485 transceiver | THVD1450DR | C2671361 | Extended | 1 |
| Trunk ZIF, 8 pins | JUSHUO AFC01-S08FCA-00 | C262657 | Extended | 1 |
| Push-in terminal, 2 poles | HDGC4001SMD-S-2P | C5197184 | Extended | 2 |

The XIAO comes from Seeed or DigiKey. It is soldered by hand after assembly.

Every assembled part works with JLC's Economic PCBA. Keep it that way when a part changes, see [Ordering at JLC](../README.md#ordering-at-jlc).

## Schematic

The full schematic: [`schematic.pdf`](schematic.pdf).

### Power

<p align="center">
  <img src="../../docs/images/master-sch-power.png" alt="Schematic of the power path: J1, Q1 with R1, bulk capacitors C1, C4, C5, C6, J2" width="700">
</p>

| Net | Path | Current at 72 nodes |
| --- | --- | --- |
| +5V_IN | J1 → Q1 | All of it, 6.4 A |
| +5V_TRUNK | Q1 → J2, on to the first row | 6.1 A |
| +5V_TRUNK | Q1 → D1 → XIAO | 0.35 A |

Currents and ratings for the whole array: [power](../../power/README.md#currents-and-ratings).

**Reverse polarity.** Q1 is a P-MOSFET in the plus line. R1 pulls its gate to GND. With the right polarity, the body diode conducts first, then the gate sees −5 V and Q1 turns fully on. With reversed polarity, the gate is positive and Q1 stays off. Drop at 6.4 A: 6.4 A × 8.2 mΩ = 52 mV.

Only J1 is protected. J2 connects straight to +5V_TRUNK. Connect the PSU to J1, never to J2.

**No fuse.** The PSU's short-circuit protection guards the power trunk. Each row has its own fuse, F1 on its cluster.

**Bulk capacitors.** C1, C4, C5 and C6 are 47 µF ceramics next to J2. Ceramics ring when a live supply is plugged in. Connect all wires first, then plug the PSU into the wall.

### Master

<p align="center">
  <img src="../../docs/images/master-sch-xiao.png" alt="Schematic of the XIAO ESP32-S3 U1 with D1 and C2 on its 5V pin, and R3 on ADDR" width="560">
</p>

The XIAO's 5V pin is its USB VBUS. D1 feeds it from +5V_TRUNK and stops USB from feeding the trunk. C2 buffers XIAO_5V.

Keep the PSU at 5.0 V at the master, see the [power open points](../../power/README.md#open-points). Then USB and the PSU can be plugged at the same time. Above about 5.0 V, D1 could feed current into the USB host.

| XIAO pin | GPIO | Net | Use |
| --- | --- | --- | --- |
| 8, D7 | GPIO44 | RS485_RX | U2 receiver output (RO) |
| 9, D8 | GPIO7 | RS485_TX | U2 driver input (DI) |
| 10, D9 | GPIO8 | RS485_DE | U2 DE and RE, high = send |
| 11, D10 | GPIO9 | ADDR_TX | Through R3 (100 Ω) to J3 pin 7 |
| 12 | – | +3V3 | Supply of U2 |
| 1–7, D0–D6 | – | – | Unused |

### RS485 and trunk out

<p align="center">
  <img src="../../docs/images/master-sch-rs485.png" alt="Schematic of the RS485 transceiver U2 with termination R4 and JP1, and the trunk connector J3" width="700">
</p>

The master is the only sender on the trunk. U2 runs from the XIAO's 3.3 V.

- DE and RE are tied together on one pin. High sends, low receives.
- R2 pulls DE low. The driver stays off while the ESP32 boots.
- RO floats while U2 sends. If the firmware reads RX, enable the internal pull-up.

**Termination.** R4 (120 Ω) is only in circuit when JP1 is bridged. JP1 is open on delivery. The master is one end of the trunk, so bridge JP1 on every master.

**J3** uses the trunk out pinout of the cluster's J7, see [trunk pinout](../README.md#trunk-pinout). It carries no power: the power goes over J2.

## PCB layout

<table>
    <tr>
        <td align="center" width="50%"><img src="../../docs/images/master-pcb-render-top.png" alt="Render of the master PCB, top side" /></td>
        <td align="center" width="50%"><img src="../../docs/images/master-pcb-render-bottom.png" alt="Render of the master PCB, bottom side with the silkscreen art" /></td>
    </tr>
    <tr>
        <td align="center"><sub><b>Top:</b> all parts</sub></td>
        <td align="center"><sub><b>Bottom:</b> no parts, silkscreen art only</sub></td>
    </tr>
</table>

82 × 20 mm, 2 layers, 1 oz copper, 1.0 mm thick.

### Component placement

From left to right: data out, power, master.

<p align="center">
  <img src="../../docs/images/master-pcb-layout-description.png" alt="Top render of the master PCB with the blocks outlined: trunk out, RS485, termination, power in, reverse polarity, bulk caps, power out, XIAO supply, master" width="100%">
</p>

- J1 and J2 take the wires from the upper edge. The FFC leaves J3 toward the lower edge. This is intended.
- The XIAO is soldered by its castellated pads. The footprint is Seeed's XIAO-ESP32-S3-SMD without the bottom pads and without solder paste, so the stencil doesn't tin the hand-soldered pads.
- Under the XIAO, a keep-out blocks tracks, vias and copper pour. The module's bottom pads are bare.

### Routing

Both copper layers, seen from the top:

<table>
    <tr>
        <td align="center" width="50%"><img src="../../docs/images/master-pcb-copper-top.png" alt="Top copper of the master PCB" /></td>
        <td align="center" width="50%"><img src="../../docs/images/master-pcb-copper-bottom.png" alt="Bottom copper of the master PCB, seen from the top" /></td>
    </tr>
    <tr>
        <td align="center"><sub><b>Top:</b> +5V_IN and +5V_TRUNK as zones, GND around them, short signal tracks</sub></td>
        <td align="center"><sub><b>Bottom:</b> GND plane and the signal bus from the XIAO to U2</sub></td>
    </tr>
</table>

**Power path.** +5V_IN runs from J1 to Q1. +5V_TRUNK runs from Q1 over the caps and a strip along the upper edge to J2 and D1. The narrowest point of +5V_TRUNK is 4.68 mm. IPC-2221 asks for 3.89 mm at 6.4 A (1 oz, 10 °C rise).

**GND return.** The return current from J2 to J1 flows in the bottom plane. 8 to 9 vias sit at each terminal's GND pads.

**Signal bus.** RS485_RX, RS485_TX, RS485_DE, ADDR_TX and +3V3 run on the bottom, along the lower edge. Keep them there: the plane above them stays whole for the GND return.

## Design verification

| Check | Result |
| --- | --- |
| KiCad DRC against [`master-pcb.kicad_dru`](master-pcb.kicad_dru) (JLCPCB 1–2 layer, 1 oz), with schematic parity | 0 violations, 0 unconnected, 0 parity errors (2026-12-25) |

## Manufacturing

The boards are made and assembled by JLCPCB. Everything needed for an order is in [`jlcpcb/production_files/`](jlcpcb/production_files/):

| File | Upload as |
| --- | --- |
| `GERBER-master-pcb.zip` | Gerber files |
| `BOM-master-pcb.csv` | Bill of materials |
| `CPL-master-pcb.csv` | Pick and place file |

Order settings that differ from the defaults:

- **Layers:** 2
- **Thickness:** 1.0 mm
- **Solder mask:** black
- **Surface finish:** HASL
- **PCB assembly:** yes, top side, **Economic**

U1 is in the CPL but not in the BOM. JLC flags it and skips it. That is intended: the XIAO is soldered by hand.

## Open points before ordering

| Item | Note |
| --- | --- |
| FFC to the cluster | J3 has the J7 pinout. Check the cable route to J6 in CAD, so every pin lands on its partner |
| Black, 1.0 mm, Economic | Confirm in the JLC quote that this combination is offered |
| Terminal contact resistance | Before 72 nodes, see [power open points](../../power/README.md#open-points) |
