# Tests

Every risky part was tested before it went into the clock. This page shows what was tested and the results. What I learned from it is in the [design notes](../docs/design-notes.md).

The complete log with wiring, steps and all measurements is kept under the tag `test-log`: [full test log](https://github.com/marino222/digital-clock72/blob/test-log/tests/README.md).

## Results

| Phase | Question | Result |
| --- | --- | --- |
| 1.1 | Can an RP2040 drive a round display at 60 FPS? | ✅ About 87 FPS |
| 1.2 | How much power does one node on a breadboard draw? | ✅ 0.3 W |
| 2.1 | Does a packet get through over RS485? | ✅ Yes, but the packets had to become smaller |
| 3.1 | Does the protocol detect broken frames? | ✅ 17 of 17 unit tests passed |
| 3.2 | Can two nodes read their part of a broadcast for 72 nodes? | ✅ 60 FPS, no bad or missing frames |
| 5.1 | Does the node PCB v1 work? | ✅ All checks passed, see [below](#pcb-prototype-design) |
| 5.2a | Do the displays, boards and printed parts fit together? | ✅ Yes, but the cables and clips had to change |
| 5.2b | Do nodes find their address on their own? | ✅ Yes, in any boot order |
| 5.2b | Do all nodes move in sync? | ✅ No offset visible on the 2×2 |
| 5.2b | Can one node show a widget while the others show the clock? | ✅ Yes |
| 5.2b | Can all nodes be updated over the bus? | ✅ 4 nodes in 49 s |
| 5.2b | Does the real master replace the test master? | ✅ Yes, on a classic ESP32 |

**OTA.** While a node writes 4 KB to its flash, it can't receive for up to 119 ms. During an update, the master therefore pauses for 238 ms after every 4 KB.

<a id="pcb-prototype-design"></a>

## Measurements on the node PCB v1

The [power calculations](../pcb/power.md) use these values. The letters are the sections in the full test log.

**Current of one node (section L)**, powered over USB-C at about 5 V:

| Backlight | Screen | CPU | Current |
| --- | --- | --- | --- |
| Off | White | Idle | 33 mA |
| Off | White | Full load | 41 mA |
| 25 % | White | Idle | 45 mA |
| 50 % | White | Idle | 57 mA |
| 75 % | White | Idle | 68 mA |
| 100 % | White | Idle | 75 mA |
| 100 % | White | Full load | **84 mA** |
| 100 % | Black | Idle | 75 mA |
| 100 % | Clock | Clock at 60 FPS | 77 mA |

**Backlight (sections H and M).** Its current follows the supply voltage: 39 mA at 5.09 V, 31 mA at 4.75 V.

**Chain of 4 nodes (section M).** One JST cable between two boards has about 60 mΩ. The multimeter resolves only 10 mV, so anything from 30 to 90 mΩ is possible.

**RS485 (section J).** 29.9 million bytes at 1 Mbaud in 5 minutes, without a transmission error after the start. The receiver hung once before this run, which could not be reproduced.

## Test code

| Folder | What it does |
| --- | --- |
| [`phase-1.1-display-performance/`](phase-1.1-display-performance/) | Two rotating hands on one display, reports the FPS |
| [`phase-2.1-rs485-test-master/`](phase-2.1-rs485-test-master/), [`-slave/`](phase-2.1-rs485-test-slave/) | Sends and receives test packets over RS485 |
| [`phase-3.1-protocol-design/`](phase-3.1-protocol-design/) | First version of the protocol with unit tests, and a tool that shows a frame byte by byte |
| [`phase-3.2-protocol-test-master/`](phase-3.2-protocol-test-master/), [`-slave/`](phase-3.2-protocol-test-slave/) | Broadcasts the state of 72 nodes, each slave draws its own part |
| [`phase-5.1-serial-hello/`](phase-5.1-serial-hello/) | Smallest sketch for the first flash of a new board |
| [`phase-5.1-swd-debug/`](phase-5.1-swd-debug/) | Flashing and debugging over SWD |
| [`phase-5.1-backlight-pwm/`](phase-5.1-backlight-pwm/) | Clock animation with a dimmable backlight |
| [`phase-5.1-rs485-sender/`](phase-5.1-rs485-sender/), [`-receiver/`](phase-5.1-rs485-receiver/) | Counts bytes over RS485 and reports errors |
| [`phase-5.1-power-chain/`](phase-5.1-power-chain/) | Steps through the operating points of the current table above |
| [`phase-5.2b-ota/`](phase-5.2b-ota/) | Firmware update from the flash of one node, measures the write time |

The PlatformIO projects are flashed with `pio run -d tests/<folder> -e <env> -t upload`. The environments are in each `platformio.ini`. Most have `pico` for USB. Flash the three `.ino` sketches with the Arduino IDE. The code of the 5.2b steps is in the tags `phase-5.2b-addressing`, `-clock`, `-widget`, `-unicast` and `-update`.
