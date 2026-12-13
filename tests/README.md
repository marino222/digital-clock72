# Tests

All tests carried out are described in this directory. The tests are split into the different phases explained in the [Roadmap](../README.md#roadmap). The respective subfolders contain dedicated test code, that also may be used in the final software.

| Folder | Description |
|---|---|
| [`phase-1.1-display-performance/`](phase-1.1-display-performance/) | Single GC9A01 dev board on a Pico, target 60 FPS |
| [`phase-2.1-rs485-test-master/`](phase-2.1-rs485-test-master/) | Master code to send test-packets over RS485 |
| [`phase-2.1-rs485-test-slave/`](phase-2.1-rs485-test-slave/) | Slave code to receive and process test-packets over RS485 |
| [`phase-3.1-protocol-design/`](phase-3.1-protocol-design/) | Protocol definitions and unit test code |
| [`phase-3.2-protocol-test-master/`](phase-3.2-protocol-test-master/) | Master code broadcasting the state protocol to all 72 nodes |
| [`phase-3.2-protocol-test-slave/`](phase-3.2-protocol-test-slave/) | Slave code receiving the broadcast and rendering its own node |
| [`phase-5.1-serial-hello/`](phase-5.1-serial-hello/) | Minimal Arduino sketch for the first flash of the prototype PCB |
| [`phase-5.1-swd-debug/`](phase-5.1-swd-debug/) | PlatformIO project for flashing and debugging the prototype PCB over SWD |
| [`phase-5.1-backlight-pwm/`](phase-5.1-backlight-pwm/) | Phase 1.1 clock animation plus backlight PWM control for tests H5–H7 |
| [`phase-5.1-rs485-sender/`](phase-5.1-rs485-sender/) | Sends a byte counter over RS485 and toggles ADDR/SPARE, for tests I and J |
| [`phase-5.1-rs485-receiver/`](phase-5.1-rs485-receiver/) | Checks the byte counter for errors and shows ADDR/SPARE levels, for tests I and J |
| [`phase-5.1-power-chain/`](phase-5.1-power-chain/) | Steps through backlight, CPU and screen scenarios for the power test in L |
| `phase-5.2b-addr-test-master/` (removed) | Disposable ESP32 master for the slave slices on the 2×2. Replaced by [`software/master`](../software/master/). Kept in the tags `phase-5.2b-addressing`, `-clock`, `-widget`, `-unicast`, `-update` |
| [`phase-5.2b-ota/`](phase-5.2b-ota/) | OTA from LittleFS on one node over USB: install, gzip, write time per 4 KB |


<details>
<summary><strong>1.1 Display performance</strong></summary>

### Objective

Drive one GC9A01 round LCD dev board from a Raspberry Pi Pico on a breadboard, sustaining 60 FPS.

![GC9A01 Test](/docs/images/GC9A01_test.jpg)

### Wiring

| Signal | GPIO | Pin Nr.
|---|---|---|
| VCC | 3V3 (OUT)| 36 |
| GND | GND | 38|
| SCL/SCLK | GP18 | 24 |
| SDA/MOSI | GP19 | 25 |
| CS | GP20 | 26 |
| DC | GP17 | 22 |
| RST | GP16 | 21 |


### Findings

As it turns out, actually getting 60 FPS is more difficult than anticipated. It comes down to the size of a single frame and the transfer speed of the bus. The display has 240 × 240 pixels and is set to 16-bit (2 bytes) color by default, so a single frame needs 240 × 240 × 2 = 115.2 kB of data. To achieve 60 FPS, that frame needs to be sent 60 times per second, which works out to 115.2 kB × 60 = 6912 kB/s, or 55'296 kbit/s (about 55.3 Mbit/s). Since every bit occupies one clock tick during transmission, sustaining 60 FPS requires transfer speed of at least roughly 56 MHz.

The data is sent over the SPI bus, which is wired to the peripheral clock of the RP2040. To achieve an effective transfer speed of 56 MHz, the actual peripheral clock needs to run at least double that, because SPI signals are represented as a square wave, pulling the line high and then low each take one clock tick, so sending a single bit actually costs two clock ticks. By default, the peripheral clock is wired to the USB clock, which runs at 48 MHz, which is far too slow to reach 60 FPS.

To fix this, the clock_config() function from the RP2040 SDK can be used to wire the peripheral (SPI) clock to the CPU clock instead. By default, the RP2040's system clock runs at 125 MHz, but since this project uses the earlephilhower core (set in platformio.ini), the system clock is automatically overclocked to 133 MHz. This value can be changed in platformio.ini if needed.

In the LovyanGFX config file LGFX_Config.hpp, the requested transfer speed is set via a register write (freq_write). It's important to know that the actual achievable transfer speed can only ever be the source clock divided by an even integer (2, 4, 6, …), so the frequency requested in LGFX_Config.hpp gets rounded to the nearest matching value. For example, requesting 70 MHz against a 133 MHz source clock actually yields 133 / 2 = 66.5 MHz, since dividing by 2 gives the closest match to the requested frequency.

The `freq_write` property was set to 70 MHz so as not to overwhelm the GC9A01 display controller, even though higher frequencies would probably work fine. As shown above, this rounds down to an actual SPI speed of 66.5 MHz. To sustain 60 FPS, each frame has a time budget of at most 16.6 ms to be drawn and pushed over the bus. As shown in the first calculation, a full frame's payload is 115.2 kB (921.6 kbit), which at our transfer speed of 66.5 MHz would take roughly 13.86 ms to push over SPI. That alone consumes most of the per-frame budget, and on top of pushing the data, the frame also needs to be drawn, which costs additional CPU time. So the per-frame budget splits into drawing time and push time, and together they must not exceed 16.6 ms.

Clearly the push time needed to be cut down, since the remaining 2.74 ms would never be enough to draw an entire frame. The first lever is sprites: LovyanGFX lets a frame be fully buffered in RAM and then pushed as a whole, which is much faster than drawing directly to the display. The second, bigger lever is reducing the payload itself, i.e. the actual amount of data pushed. Since only the two clock hands move, most pixels stay unchanged frame to frame, so only the pixels that actually change need to be sent. This is done by forming a bounding box around each hand's previous and next position. Tests have shown that this shrinks the payload from 115.2 kB (full frame) to ~15 kB, bringing the average push time down to 3 ms (measured) at most and leaving around 13 ms for computation.

The clock hands are drawn with `drawWedgeLine()`, which produces a clean anti-aliased (AA) line. Because of the AA, though, it's computationally expensive: it relies on floating-point math, and the RP2040 has no hardware FPU. Calling `drawWedgeLine()` twice per frame (once per hand) pushed drawing time to well over 20 ms. To bring that down, each hand is now drawn once at startup, then rotated into place every frame with `pushRotateZoom()`. Combined with the payload reduction, this pushed the frame rate to 250 FPS, far more than the display could ever show. The catch is that AA is baked in only once, in that first frame, so it looks slightly off once rotated. `pushRotateZoomWithAA()` fixes this: it keeps some AA quality while still costing much less than calling `drawWedgeLine()` fresh every frame.

### How to test
- Build/flash the PlatformIO project in `phase-1.1-display-performance/` -> `pio run -d ./tests/phase-1.1-display-performance -t upload`
- Start serial monitor ->  `pio device monitor -d ./tests/phase-1.1-display-performance`
- The clock hands should appear and start rotating
- observe the reported FPS via serial monitor. It should be around 80 FPS.
- Occasionally a flickering can be observed. This might be due to bad signal integrity on a breadboard and will improve on a PCB.

### Results
```bash
FPS:86.4  draw avg:8.90ms max:9.37ms  push avg:2.65ms max:3.27ms  [prev report: 1.33ms, payload: 17 kB]
FPS:89.4  draw avg:9.09ms max:9.39ms  push avg:2.07ms max:2.85ms  [prev report: 1.09ms, payload: 11 kB]
FPS:87.4  draw avg:8.84ms max:9.47ms  push avg:2.57ms max:3.27ms  [prev report: 1.06ms, payload: 19 kB]
FPS:85.8  draw avg:9.37ms max:9.77ms  push avg:2.26ms max:2.87ms  [prev report: 1.04ms, payload: 19 kB]
FPS:87.7  draw avg:8.86ms max:9.38ms  push avg:2.52ms max:3.27ms  [prev report: 1.04ms, payload: 12 kB]
FPS:89.2  draw avg:9.08ms max:9.52ms  push avg:2.10ms max:2.85ms  [prev report: 1.08ms, payload: 18 kB]
FPS:86.4  draw avg:8.88ms max:9.35ms  push avg:2.67ms max:3.27ms  [prev report: 1.03ms, payload: 20 kB]
FPS:87.3  draw avg:9.23ms max:9.80ms  push avg:2.19ms max:2.92ms  [prev report: 1.05ms, payload: 8 kB]
FPS:86.9  draw avg:9.09ms max:10.01ms  push avg:2.38ms max:3.16ms  [prev report: 1.07ms, payload: 22 kB]
FPS:86.5  draw avg:8.93ms max:9.34ms  push avg:2.61ms max:3.27ms  [prev report: 1.06ms, payload: 15 kB]
FPS:89.5  draw avg:9.10ms max:9.36ms  push avg:2.05ms max:2.86ms  [prev report: 1.01ms, payload: 14 kB]
FPS:87.2  draw avg:8.83ms max:9.44ms  push avg:2.61ms max:3.27ms  [prev report: 1.06ms, payload: 20 kB]
```

</details>

<details>
<summary><strong>1.2 power measurement</strong></summary>

### Objective

Measure how much power a Raspberry Pi Pico with an attached GC9A01 display and RS485 communication draws

### Results

The following average values were recorded:
- 5.1 V
- 0.06 A
- 0.3 W

</details>


<details>
<summary><strong>2.1 RS485 link</strong></summary>

### Objective

Test the RS485 connection by having a sender and a receiver talk to each other. The goal is to send a barebone packet via RS485 to the receiver, which then uses the received data to display something. The receiver side reuses the same display test setup as in phase 1.1.

### Wiring

![RS485 Wiring - Sender](/docs/images/RS485_wiring_sender.PNG)
![RS485 Wiring - Receiver](/docs/images/RS485_wiring_receiver.PNG)

| Sender Module / Line | Connected Sender Pico Pin | Function  | $\leftrightarrow$ | Receiver Module / Line | Connected Receiver Pico Pin | Function |
| :--- | :--- | :--- | :---: | :--- | :--- | :--- |
| **RS485 Module (VCC)** | VBUS / 3V3 | Power Supply | **$---$** | **RS485 Module (VCC)** | VBUS / 3V3 | Power Supply |
| **RS485 Module (GND)** | Any GND Pin | Common Ground | **$---$** | **RS485 Module (GND)** | Any GND Pin | Common Ground |
| **RS485 Module (RO / RXD)** | GP13 (UART0 RX) | Data Receive | **$---$** | **RS485 Module (RO / RXD)** | GP13 (UART0 RX) | Data Receive |
| **RS485 Module (DI / TXD)** | GP12 (UART0 TX) | Data Transmit | **$---$** | **RS485 Module (DI / TXD)** | GP12 (UART0 TX) | Data Transmit |
| **RS485 Module (DE & RE)** | GP15 | Direction (HIGH = Tx) | **$---$** | **RS485 Module (DE & RE)** | GP15 | Direction (LOW = Rx) |
| *None (Sender Only)* | *N/A* | *N/A* | **$---$** | **Display (VCC / Power)** | VBUS / 3V3 | Display Power Supply |
| *None (Sender Only)* | *N/A* | *N/A* | **$---$** | **Display (GND)** | Any GND Pin | Display Ground |
| *None (Sender Only)* | *N/A* | *N/A* | **$---$** | **Display (SCL / MOSI / etc.)**| *As documented in Phase 1* | Display SPI / Control Lines |

Both Picos are connected and powered by separate USB-C cables, so each can be watched on its own serial monitor. However, for RS485 to work reliably they need to share a common ground. The sender and receiver are connected by the RS485 data lines A & B and share a GND line. The Data Enable (DE) and Read Enable (RE) pins on the RS485 module control whether it is transmitting or reading. Both are tied together to GP15 on the Pico, and the mode is set by driving that GPIO HIGH or LOW. During this test the sender always drives it HIGH (transmitting) and the receiver always drives it LOW (reading).

### Findings

For testing, the following packet was used. It is essentially a simple C++ struct, but with a few quirks. By default, compilers add padding bytes between struct members to allow more efficient memory access. Since the sender and receiver must agree on this packet layout, it's essential that both are compiled identically. If one side ends up with different padding, the two sides disagree on the struct size and the packet can't be parsed correctly. The `#pragma pack(push, 1)` statement prevents the compiler from adding any padding, so the struct always uses the minimum number of bytes.

```cpp
#pragma pack(push, 1) 
struct ClockDataPacket {
    // --- Header ---
    uint8_t startByte1;      
    uint8_t startByte2;      
    uint32_t packetSequence; 
    
    // --- Payload ---
    char statusMessage[16]; 
    
    // --- Footer ---
    uint8_t xorChecksum;    
};
#pragma pack(pop)
```

The protocol has a fixed header and footer that stay the same regardless of the payload. The header starts with two sync bytes, always the distinct values 0xAA (10101010) and 0x55 (01010101). Written out in binary, these form a perfectly alternating bit pattern. The receiver waits for exactly this 0xAA-then-0x55 sequence before it starts reading a packet. This prevents data misalignment, and since the two values are distinct and unlikely to occur together by chance inside the payload, it forms a reliable framing marker. The `packetSequence` field increments with every packet sent, so missing or corrupted packets can be detected by gaps in the sequence.

The footer is a single `xorChecksum` byte used to verify the data arrived intact. It's calculated by running a bitwise XOR over the entire struct, excluding the checksum byte itself, independently on both the sender and the receiver. The sender stores its calculated value in the footer before transmitting, the receiver then recalculates the checksum on its end and compares the two. On a mismatch, the packet is discarded as corrupted. XOR is a simple, fast form of error detection that's sufficient for this use case. CRC-8 or CRC-16 would be more robust alternatives if needed.

As mentioned above, the receiver only starts reading the payload once it has seen both sync bytes in sequence. To make this reliable, it uses a state machine with three states: WAITING_FOR_SYNC1, WAITING_FOR_SYNC2, and READING_PAYLOAD. A state machine handles corrupted or misaligned input more robustly than nested if/else logic would.

![State machine](/docs/images/rs485_packet_state_machine.png)

This protocol design can scale to the full array, but the packet *rate* grows quickly with it. The plan for the finished clock is to broadcast a small state instruction every frame, e.g. "point the clock hand at 30°", rather than a full image. To sustain 60 FPS across all 72 nodes, that works out to 72 × 60 = 4'320 packets per second. The packet used in this test is already 31 bytes, so at that rate we'd need 4'320 × 31 B ≈ 133.9 kB/s. The baud rate sets the theoretical ceiling on the bus: at 1 Megabaud with standard 8N1 UART framing (1 start bit + 8 data bits + 1 stop bit = 10 bits per byte), the maximum payload throughput is 1'000'000 / 10 = 100 kB/s. Higher baud rates are possible, but 1 Megabaud is a reasonable target, keeping in mind the achievable rate also depends on the actual length of the RS485 line. Either way, the required 133.9 kB/s already exceeds this ~100 kB/s ceiling. With today's packet size, the bus itself is the bottleneck before we even reach 72 nodes. The physical layout should be a daisy chain, with 120 Ω termination resistors at both ends of the bus, as is standard practice for RS485.

It's clear the packet size needs to shrink for a reliable link at this scale. This is something to keep in mind for Phase 3 (proving the state protocol on breadboards). A few approaches are worth considering:
- Make the receivers smarter, so less data needs to be sent per update. Probably best avoided: it pushes more logic onto every node's firmware, which then has to be kept in sync across all of them.
- Use different packet types for different purposes: one for setting up the clock's initial state, small packets for incremental state updates, and an entirely different packet format for other applications, like a snake game.

### How to test
- Build and flash the PlatformIO projects in `phase-2.1-rs485-test-master` and `phase-2.1-rs485-test-slave`.
- Connect the slave to the PC with a USB-C cable and open the serial monitor. It should indicate that the connection was successful.
- Connect the master to a simple power source via USB-C or a PC
- The master should start sending packets over RS485. 
- The serial monitor of the slave should display each packet that it received.
- The display should show the instructions it received over RS485


### Results

Serial monitor shouls show something like this
```bash
RS485 Slave Initializing...
Slave ready. Listening for packets...
[SUCCESS] Pkt #354 | Uptime: 7680ms | Angles: 113.6/208.0 deg | Msg: Message
[SUCCESS] Pkt #355 | Uptime: 7696ms | Angles: 113.9/209.6 deg | Msg: Message
[SUCCESS] Pkt #356 | Uptime: 7712ms | Angles: 114.2/211.2 deg | Msg: Message
[SUCCESS] Pkt #357 | Uptime: 7728ms | Angles: 114.5/212.8 deg | Msg: Message
[SUCCESS] Pkt #358 | Uptime: 7744ms | Angles: 114.8/214.4 deg | Msg: Message
[SUCCESS] Pkt #359 | Uptime: 7760ms | Angles: 115.2/216.0 deg | Msg: Message
```

</details>

<details>
<summary><strong>3.1 protocol design</strong></summary>

### Objective

Design the state protocol that can carry all the necessary data over the RS485 bus.

### Considerations

It was decided not to add support for generic drawing methods (e.g. for a snake game) for now, since this would add substantial complexity. Instead, priority lies on the Clock and Widget modes. To support both, it was decided not to use one fixed protocol, but to split communication into two phases: Init and Update. Init is a heavier protocol that carries configuration data, such as the color and length of the clock hands or the background image of a widget. It can be triggered by the master controller, which interrupts all other RS485 communication and thereby frees up enough bandwidth to push the heavier config data. The Update protocol, on the other hand, carries updated angles for clocks or updated values for widgets. These packets are smaller than the Init data, since the goal is to broadcast them at 60 Hz.

To keep packet sizes as small as possible, I defined four distinct protocol types: `CLOCK_INIT`, `WIDGET_INIT`, `CLOCK_UPDATE`, and `WIDGET_UPDATE`. The protocol header includes an enum, shared by master and slave, that identifies which protocol type is being transmitted.

The protocol header design was already discussed in phase 2. However, the sync bytes `0xAA` and `0x55` proposed there, generate more overhead than necessary. Our protocol therefore implements Consistent Overhead Byte Stuffing (COBS) instead. COBS works by finding every `0x00` byte in the data and replacing it with a count of how many bytes lie until the next `0x00`. It also prepends one extra byte at the start of the packet, indicating the distance to the first `0x00`. This guarantees the encoded payload never contains a `0x00` byte, so that byte can reliably be used as an end-of-packet marker. This also fixes a problem with the old method, where `0xAA` and `0x55` could still appear inside the payload by chance and cause data misalignment. COBS also has one byte less overhead than the two sync bytes it replaces. A nice property of COBS is that a single `0x00` byte marks both the end of the current packet and the start of the next one.

The XOR checksum, already implemented in phase 2, verifies that all data was transmitted correctly. If the checksum doesn't match, the receiver discards everything that follows until it sees the next `0x00`, which marks the end of the corrupted packet. So it knows the following byte starts a new packet. The header also includes the packetSequence field from phase 2, downgraded from `uint32_t` to `uint8_t` to save three bytes. It's simply a counter rolling from 0 to 255, which should be enough to detect missing packets.

As mentioned, all other RS485 communication is halted while the master sends a `CLOCK_INIT` or `WIDGET_INIT` packet, to prevent a bus overload. `CLOCK_UPDATE` packets are sent 60 times per second to ensure smooth animations. To make sure all slaves receive their data at the same time, each `CLOCK_UPDATE` packet carries the update data for all 72 nodes at once. This is far more efficient than sending individual packets, which would multiply the protocol overhead drastically. The data sits in a continuous array and is read by each slave at the position matching its address. Addresses will be assigned automatically later on. `WIDGET_UPDATE` packets, by contrast, will most likely be sent only periodically, and never target all nodes at once. For this reason, the protocol header includes a target-node byte that specifies which address a packet should be sent to.

### Frame Layout

Putting all of the above together, a frame looks like this before COBS is applied:

```
[command][targetNode][sequence][ ...payload... ][xorChecksum]
   0          1          2         3 .. N-1          N
   |______ header ______|                            |
                                              covers bytes 0..N-1
```

To safely transmit this over the RS485 bus, the entire structure is COBS-encoded and terminated with a single `0x00` delimiter:

```
[ COBS( header + payload + checksum ) ][ 0x00 ]
```

Every part of a frame is described by a C++ struct in `protocol.h`. Master and slave are compiled for different devices, so each struct is wrapped in `#pragma pack(push, 1)`. This stops the compiler from adding padding bytes between the members and keeps the layout identical on both ends. Each packed struct is also followed by a `static_assert()` on its size. If a struct ever ends up a different size than expected, the code simply won't compile.

`protocol.h` offers two functions as its public API: `buildFrame()` and `parseFrame()`. Master and slave only ever need these two. Everything else in the file (COBS, checksum, structs) is just the machinery behind them.

The master calls `buildFrame()` and passes the following arguments:
- `cmd`: which type of packet to build, taken from the `CommandType` enum.
- `targetNode`: which slave the packet is meant for. Usually `0xFF` (`GLOBAL_BROADCAST_ID`) to address all nodes at once. Realistically only `CMD_WIDGET_UPDATE` needs a specific address, in the range 0..71.
- `sequence`: a counter the master increments with every packet, so the slave can spot gaps and detect dropped packets.
- `payload`: a pointer to the payload. The master builds it from the structs in `protocol.h` and passes the address. May be `nullptr` if `payloadLen` is 0.
- `payloadLen`: how many bytes of the payload to send. Most commands have a fixed size, so this is usually redundant, but `CMD_WIDGET_UPDATE` has a variable payload and needs it. Anything above `MAX_PAYLOAD_SIZE` (288 bytes) is rejected.
- `out`: the buffer to write the finished frame to.
- `outCap`: how big `out` is, purely to prevent an overflow. `MAX_ENCODED_FRAME` is always big enough.

`buildFrame()` puts together the header, payload and checksum, COBS-encodes the whole thing, appends the `0x00` delimiter and writes it to `out`. It returns how many bytes it wrote (delimiter included), or 0 if it failed. The master sends exactly that many bytes down the wire.

The slave calls `parseFrame()`, which does the opposite:
- `encoded`: a pointer to the encoded frame read from the bus, *without* the trailing `0x00`. The slave strips the delimiter before calling.
- `encodedLen`: how many bytes were read from the bus.
- `scratch`: a buffer owned by the slave that the frame is decoded into. The result points into this buffer instead of copying, so it has to stay untouched for as long as the frame is used.
- `scratchCap`: how big `scratch` is, again to prevent an overflow. `MAX_DECODED_FRAME` is always big enough.
- `out`: a `Frame` struct that gets filled in on success, giving the slave the header plus a pointer and length for the payload. It stays untouched if parsing fails.

`parseFrame()` doesn't just report success or failure. It returns a `ParseResult` naming the step that rejected the frame: COBS framing, minimum length, checksum, unknown command, payload length or target node. The checks run in that order, so the first one to fail is also the most basic problem. `parseResultName()` turns the result into readable text for the serial log.

### Unit tests

To test the protocol, I let Claude generate some unit tests. `test/test_protocol.cpp` holds 17 [Unity](https://github.com/ThrowTheSwitch/Unity) tests covering `protocol.h`, split into three groups.

**Round trips** build a frame and parse it straight back, checking that every field survives. If these pass, the encoder, checksum, COBS and validation all agree with each other. Three payloads are worth calling out:
- An all-zero `CLOCK_UPDATE`. Every byte needs escaping, which is the hardest test of the encoder's zero handling.
- A `CLOCK_UPDATE` with no zero bytes at all. COBS can only cover 254 bytes per block, so this payload is long enough to force the encoder to start a second one. It also produces the biggest frame the protocol can ever emit, exactly `MAX_ENCODED_FRAME` (295 bytes). Zeros are the *cheap* case for COBS, so it is a payload without any that costs the most, not an all-zero one.
- A short `WIDGET_UPDATE`, confirming the receiver recovers the used length rather than the full struct size.

**Rejection paths** feed `parseFrame()` deliberately broken frames and check that it fails for the *right* reason, not just that it fails. There is one test per `ParseResult`: a corrupted payload byte, an unknown command, a frame too short to hold a header, an out-of-range target node, a wrong payload length, and two malformed COBS streams.

**Caller-error paths** cover the guards that stop a bad call from corrupting memory: an oversized payload, a null payload, and output/scratch buffers that are too small. All of these must return 0 or an error instead of writing past the end of a buffer.

### How to run the unit tests

There are two environments in `platformio.ini`. The native one runs on the PC and needs no hardware:

```bash
pio test -d ./tests/phase-3.1-protocol-design -e native
```

The same suite can also run on a real Pico. This is slower and needs a board attached over USB, but it is the only way to confirm how the packed structs actually behave on the RP2040:

```bash
pio test -d ./tests/phase-3.1-protocol-design -e pico
```

### Unit test results

```bash
test/test_protocol.cpp:321: test_clock_init_round_trip	[PASSED]
test/test_protocol.cpp:322: test_all_zero_payload_round_trip	[PASSED]
test/test_protocol.cpp:323: test_cobs_worst_case_round_trip	[PASSED]
test/test_protocol.cpp:324: test_widget_update_variable_length	[PASSED]
test/test_protocol.cpp:325: test_widget_update_length_bounds	[PASSED]
test/test_protocol.cpp:328: test_corrupted_payload_fails_checksum	[PASSED]
test/test_protocol.cpp:329: test_unknown_command_rejected	[PASSED]
test/test_protocol.cpp:330: test_short_frame_rejected	[PASSED]
test/test_protocol.cpp:331: test_invalid_target_rejected	[PASSED]
test/test_protocol.cpp:332: test_valid_targets_accepted	[PASSED]
test/test_protocol.cpp:333: test_payload_length_mismatch_rejected	[PASSED]
test/test_protocol.cpp:334: test_zero_code_byte_rejected	[PASSED]
test/test_protocol.cpp:335: test_truncated_cobs_block_rejected	[PASSED]
test/test_protocol.cpp:338: test_oversized_payload_refused	[PASSED]
test/test_protocol.cpp:339: test_null_payload_refused	[PASSED]
test/test_protocol.cpp:340: test_build_refuses_small_out_buffer	[PASSED]
test/test_protocol.cpp:341: test_parse_refuses_small_scratch	[PASSED]
--------------------- native:* [PASSED] Took 0.64 seconds ---------------------

=================================== SUMMARY ===================================
Environment    Test    Status    Duration
-------------  ------  --------  ------------
native         *       PASSED    00:00:00.639
================= 17 test cases: 17 succeeded in 00:00:00.639 =================
```

### Frame inspector

To see what the generated and encoded data actually looks like, Claude built a script in `src/main.cpp` that builds a frame and prints what it holds at every step along the way.

`buildFrame()` deliberately does the raw assembly and the COBS encoding in one call, so the intermediate stages can't be seen through the public API. The inspector walks the same pipeline one stage at a time, using the same `protocol.h` helpers the real master and slave use:

| Stage | Shows |
|---|---|
| 1. Payload | The struct as the master filled it, as hex and as decoded fields |
| 2. Raw frame | Header, payload and checksum, with the meaning of each byte |
| 3. COBS encoded | Which bytes are code bytes and which are data, and what the encoding cost |
| 4. On the wire | The exact bytes `Serial1.write()` would push, plus what they cost on the bus |
| 5. Received | Delimiter stripping and COBS decode, compared back against stage 2 |
| 6. Parsed | The `ParseResult`, the header, and the payload decoded field by field |

There is also an optional fault injection switch that corrupts the frame after encoding, so it can be seen which layer catches the damage.

### How to run the inspector

The inspector is host-only and needs no hardware:

```bash
pio run -d ./tests/phase-3.1-protocol-design -e native -t exec
```

### Inspector output

A run for a `CMD_CLOCK_INIT` frame addressed to node 5. Stages 1 and 5 are cut here to keep it short:

```bash
== STAGE 2/6: RAW FRAME (pre-COBS) =======================================
  off      bytes                    meaning
  0        01                       cmd  = CMD_CLOCK_INIT
  1        05                       node = node 5
  2        2A                       seq  = 42
  3-12     00 F8 FF FF 00 00    .. payload (10 B)
  13       BC                       xor  = 0xBC  (covers bytes 0..12)

  0000  01 05 2A 00 F8 FF FF 00  00 3C 5A 08 04 BC        |..*......<Z...|

  10 B payload + 3 B header + 1 B checksum = 14 B raw

== STAGE 3/6: COBS ENCODED ===============================================
  0000  04 01 05 2A 04 F8 FF FF  01 06 3C 5A 08 04 BC 00  |...*......<Z....|
        ^^          ^^           ^^ ^^                ^^

  14 B raw -> 16 B encoded (+2: 4 code bytes + 1 delimiter)
  ceiling for any frame: 295 B (MAX_ENCODED_FRAME), 279 B below
  cross-check vs buildFrame(): identical

== STAGE 4/6: ON THE WIRE ================================================
  16 B -> 0.16 ms @ 1000000 baud (8N1, 10 bits/byte)
  at 60 Hz: 1.0 kB/s -> 1.0 % of the ~100 kB/s ceiling

== STAGE 6/6: PARSED =====================================================
  result           OK
  command          CMD_CLOCK_INIT
  targetNode       0x05     node 5
  sequence         42
  payloadLen       10 bytes

  hand1Color       0xF800   r=255 g=0   b=0    red
  hand2Color       0xFFFF   r=255 g=255 b=255  white
  bgColor          0x0000   r=0   g=0   b=0    black
  hand1LengthPct   60 %
  hand2LengthPct   90 %
  hand1Thickness   8 px
  hand2Thickness   4 px

  round trip: payload matches the source byte for byte
```

</details>


<details>
<summary><strong>3.2 Physical testing</strong></summary>

### Objective

Put the protocol from 3.1 on a real RS485 bus. One master broadcasts, two slaves each pick their own slot out of the same broadcast and render it. Phase 3.1 only ever ran the protocol on the host through the frame inspector, so nothing had yet proven it works against real hardware, real timing and a real UART. 

`ClockFace.hpp` and `LGFX_Config.hpp` come from phase 1.1, `pin_definitions.h` from 2.1, and `protocol.h` is a byte-for-byte copy of the file the 3.1 unit tests cover. Only `src/main.cpp` on each side is new.

### Wiring

Three Picos on one bus, daisy chained A-to-A and B-to-B with a common ground. The master has no display. Both slaves have one wired exactly as in phase 1.1. Each Pico gets its own USB-C cable so all three can be watched on their own serial monitor. Per-board wiring is unchanged from phase 2.1 (RS485 module) and phase 1.1 (display):

| Board | RS485 module | Display | Direction pin (GP15) |
|---|---|---|---|
| Master | as in phase 2.1 | none | driven HIGH (permanent transmit) |
| Slave, node 0 | as in phase 2.1 | as in phase 1.1 | driven LOW (permanent receive) |
| Slave, node 36 | as in phase 2.1 | as in phase 1.1 | driven LOW (permanent receive) |

Only the master ever transmits, so the direction pins can stay fixed for the whole test and no turnaround timing is involved yet.

### Findings

**The slave needs both cores.** Drawing one frame takes about 11.6 ms (measured in phase 1.1), but a new `CLOCK_UPDATE` frame arrives roughly every 3 ms. So while one frame is being drawn, three or four more are already piling up on the wire. If reading and drawing happened in the same loop, the board simply wouldn't be listening to the bus for most of that 11.6 ms. The RP2040's UART buffer only holds 32 bytes by default, a tenth of one frame, so incoming bytes would get overwritten and lost. Worse, this would happen silently: the "frames/s" counter only counts what it manages to read, so it would keep reporting a clean number even while frames were being dropped.

The fix is to split the work across the RP2040's two CPU cores. Core 0 does nothing but read bytes off the bus and parse them. Core 1 does nothing but draw. That way, drawing never blocks reading. As extra insurance, the UART buffer is also enlarged to 1 KB (`Serial1.setFIFOSize()`), enough to hold about three whole frames, so even a brief stall on core 0, like a USB print taking a moment, can't cost a frame either.

**The two cores hand off data through a single slot.** Core 0 (reading) and core 1 (drawing) meet at one shared "mailbox" location, protected by a lock. Whenever core 0 has new data, it simply overwrites whatever is already sitting there, even if core 1 hasn't read it yet. This is on purpose: a queue would mean a node that falls behind has to work through a growing backlog of increasingly outdated angles. The hands would visibly lag. Overwriting instead means a slow node just skips straight to the latest position, which is what you actually want on a clock face. Every time this overwrite happens, it's counted as `superseded`. That count is how you tell "the bus lost a frame" apart from "this node just couldn't draw fast enough." Because each handoff only copies about 60 bytes and takes well under a microsecond, a simple lock is all that's needed here.

**Core 1 has to wait for core 0 before touching the display.** On this chip, core 1 actually starts running *before* core 0 reaches its own setup code. That's a problem, because core 0's setup is what speeds up the internal clock the display connection depends on. If core 1 initializes the display too early, it would end up running at a much slower default speed instead. The fix is a simple flag: core 1 just waits until core 0 signals "I'm ready" before touching the display. Similarly, all debug messages are printed from core 0 only. Both cores could technically print without literally corrupting each other's data (each print is protected by its own lock), but their output would still land on the screen interleaved and unreadable.

**The two slaves are nodes 0 and 36, not 0 and 1.** Each of the 72 nodes gets a starting angle 5 degrees apart from the next. If the two test boards were nodes 0 and 1, their hands would sit only 5 degrees apart, close enough that a wiring or addressing mistake (e.g. a board actually reading node 0's data instead of its own) could easily go unnoticed. Nodes 0 and 36 sit exactly opposite each other, so a mistake like that becomes obvious immediately: the two displays would move in perfect sync instead of independently.

**Re-sending the config regularly has to be free when nothing changed.** The master re-sends the `CLOCK_INIT` configuration every 5 seconds, so that a slave that reboots mid-test can catch up without needing the master restarted too. But re-applying that same configuration would normally mean rebuilding the hand graphics and redrawing the whole screen every 5 seconds, on every node, even when nothing actually changed. To avoid that, the slave compares each incoming configuration against the one it already has, and does nothing if they match. Pressing `i` on the master sends a genuinely different configuration, so you can watch the hands visibly change color as instant proof it worked. A new `invalidate()` function was added to `ClockFace` for the cases where a full redraw really is needed.

### How to test

Flash all three boards. The two slave environments differ only in the `MY_NODE_ID` baked in at build time:

```bash
pio run -d ./tests/phase-3.2-protocol-test-slave  -e slave0 -t upload
pio run -d ./tests/phase-3.2-protocol-test-slave  -e slave1 -t upload
pio run -d ./tests/phase-3.2-protocol-test-master -t upload
pio device monitor -d ./tests/phase-3.2-protocol-test-slave   # one terminal per slave
```

The master boots into `ALL` mode and rotates through every command type on its own, so it also works headless on a USB power brick. With a terminal attached, single keys steer it:

| Key | Effect |
|---|---|
| `a` | ALL — rotate CLOCK ↔ WIDGET with widget frames mixed in, exercises all four command types |
| `c` | CLOCK — `CLOCK_INIT` once, then `CLOCK_UPDATE` only, nothing else on the bus (the clean frame-rate run) |
| `w` | WIDGET — `WIDGET_INIT` once, then `WIDGET_UPDATE` at 2 Hz, alternating the two node addresses |
| `s` | STOP — the bus goes silent |
| `i` | send one `CLOCK_INIT` now, advancing to the next preset (hands change colour) |
| `I` | send one `WIDGET_INIT` now, next background colour |
| `u` | send one `WIDGET_UPDATE` now |
| `+` / `-` | step the `CLOCK_UPDATE` rate: 30 / 60 / 90 / 120 Hz |
| `?` | print the list |

What to check, in order:

1. **Boot** — each slave prints its node ID and waits. The master prints the payload and frame sizes.
2. **`c`** — both faces appear and turn smoothly, half a revolution out of phase. This is the addressing proof: two displays at the same angle would mean a slave is reading slot 0 instead of its own.
3. **Stats** — `rx` and `render` both around 60 f/s, `superseded` near zero, `fifo ok`, no bad frames and no sequence gaps.
4. **`i`** — the hands change colour and length instantly on both, with no ghosting from the previous face.
5. **`w`**, then `I` and `u` — both displays switch to the widget background and show their own field text, each naming the node it was addressed to. Then `c` returns to a clean clock face with no widget pixels left behind.
6. **`+` to 90 and 120 Hz** — `rx` should keep tracking the master while `render` plateaus near the ceiling measured in phase 1.1, with `superseded` climbing. That divergence is the point of the whole test: it separates a bus that cannot carry the traffic from a node that cannot draw it.
7. **`s`** — both slaves fall to 0 f/s and freeze, and `c` resumes cleanly.

The slave reports once a second:

```
[node 0] rx 60.1 f/s | render 59.8 f/s (avg 9.12ms max 9.94ms) | 0 bad | 0 gaps | 2 superseded | fifo ok
```

`rx` is what the protocol and the bus delivered, `render` is what this node actually drew. The two numbers answering differently is the useful result, not a fault.

### Results

```bash
TX 60.0 frames/s | 17.6 kB/s of ~100 kB/s | CLOCK @ 60 Hz | seq 149
[node 36] rx 60.0 f/s | render 60.0 f/s (avg 11.96ms max 12.30ms) | 0 bad | 0 gaps | 0 superseded | fifo ok
```

The steady-state clock run matches the master's 60 Hz TX rate, with render times consistent with the phase 1.1 baseline (~11.6 ms) and no bad frames, confirming the bus and node both handle the full 72-node broadcast at the design rate.

</details>


<details id="pcb-prototype-design">
<summary><strong>5.1 PCB Prototype design: Examine prototype board</strong></summary>

### Objective

Bring up the first prototype boards step by step and record the results. The design itself is documented in the [node PCB v1 README](/pcb/node-pcb/README.md).

Work through the steps in order, on one board first. If a step fails, stop and find the cause before continuing. Number the boards (1–5) with a marker so the results can be traced back to a board.

### Equipment

| Short | Tool |
| --- | --- |
| MM | Multimeter (resistance, diode test, DC volts, mA) |
| Scope | Oscilloscope |
| PC | PC with USB-C cable, PlatformIO |
| Probe | Second Pico running debugprobe |
| 5V | 5 V hobby supply with a JST GH cable |

There is no bench supply with a current limit, so the unpowered checks (step B) are the only protection against a short. Don't skip them.

### Reference

**Power nets**

| Net | Where to probe | Expected |
| --- | --- | --- |
| `VBUS_USB-C` | D2 anode | ≈ 5.0 V when powered over USB |
| `+5V_BUS` | D1 anode, or JST pins | ≈ 5.0 V when powered over JST |
| `5V_LOCAL` | D1/D2 cathode (band), LDO input | Source minus one diode drop, ≈ 4.7 V |
| `+3V3` | LDO output, J4 pin 1 | 3.3 V |
| `+1V1` | Decoupling cap next to the RP2040 | 1.1 V (RP2040 internal regulator) |

**JST connectors.** The two connectors are mirrored, so the pin numbers differ:

| Signal | J2 | J3 |
| --- | --- | --- |
| GND | 1, 4 | 5, 8 |
| +5V_BUS | 2, 3 | 6, 7 |
| RS485_P | 5 | 4 |
| RS485_N | 6 | 3 |
| ADDR / SPARE | 7, 8 | 1, 2 |

**GPIOs**

| GPIO | Function |
| --- | --- |
| 8 / 11 | SPARE_OUT / SPARE_IN |
| 9 / 10 | ADDR_IN / ADDR_OUT |
| 12 / 13 | RS485 TX / RX |
| 14 | RS485 DE (high = transmit) |
| 15 | RS485 RE, active low (low = receive) |
| 16 / 17 | Display RESET / D/C |
| 18 / 19 / 20 | Display SCK / MOSI / CS |
| 21 | Backlight PWM |

**Differences from the breadboard firmware:**
- The display pins (GPIO16–20) are the same as in phases 1.1 and 3.2. The backlight is new: GPIO21 must be driven high, otherwise the display stays dark.
- The old firmware uses GPIO15 for both DE and RE. On the board, GPIO15 is only RE, and DE is on GPIO14 with a pull-down. Receiving works unchanged. To transmit, GPIO14 must also be driven high.

### Checklist

Fill in the result column as you go. Tick a step with ✅ or ❌ and note the measured value.

<p align="center">
  <img src="../docs/images/pcb-v1.0-top.jpeg" alt="PCB v1.0 prototype, top side" width="49%">
  <img src="../docs/images/pcb-v1.0-bottom.jpeg" alt="PCB v1.0 prototype, bottom side" width="49%">
</p>
<p align="center"><em>The assembled v1.0 prototype: top (left) and bottom (right)</em></p>



**A. Visual inspection**

| # | Step | Tool | Expected | Result |
| --- | --- | --- | --- | --- |
| A1 | Check for solder bridges on the RP2040, flash chip and USB-C connector | Eye / magnifier | No bridges | ✅ |
| A2 | Check that all parts are placed, and the orientation of the diodes, transistor and ICs | Eye | Matches the [render](/docs/images/pcb-render-top.png) | ✅ |
| A3 | Check silkscreen and outline: cutouts, size | Eye, ruler | 44 x 44 mm, cutouts as in the [mechanical design](/mechanical/README.md#pcb-outline) | ❌ Looks fine, except the border of the testpoint-table on tha bottom sikscreen is clipped.|
| A4 | Scan the QR code on the back | Phone | Opens the GitHub repository | ✅ |

**B. Unpowered checks**

| # | Step | Tool | Expected | Result |
| --- | --- | --- | --- | --- |
| B1 | Resistance `5V_LOCAL` to GND | MM (Ω) | Not near 0 Ω (reading may climb as caps charge) | ✅ 6-10 MΩ depending on measurement location |
| B2 | Resistance `+3V3` to GND | MM (Ω) | Not near 0 Ω | ✅ 6-10 MΩ depending on measurement location  |
| B3 | Resistance `+1V1` to GND | MM (Ω) | Not near 0 Ω | ✅ ≈ 8kΩ |
| B4 | Resistance `+5V_BUS` to GND | MM (Ω) | Not near 0 Ω | ✅ 15-20 MΩ depending on measurement location |
| B5 | D1 and D2 in both directions | MM (diode) | ≈ 0.2–0.3 V forward, OL reverse | ✅ 0.18 v|
| B6 | Pass-through: J2 to J3 for GND, +5V_BUS, RS485_P, RS485_N | MM (Ω) | Continuity on each | ✅ |
| B7 | Pass-through resistance J2 +5V to J3 +5V (zero the leads first) | MM (Ω) | Well below 1 Ω | ✅  near zero|
| B8 | ADDR and SPARE are *not* passed through: J2 pin 7 to J3 pin 2 etc. | MM (Ω) | No continuity | ✅ |

**C. Power over USB-C**

Plug into the PC and keep a hand near the cable. If the PC reports a USB error, or anything gets warm, unplug immediately.

| # | Step | Tool | Expected | Result |
| --- | --- | --- | --- | --- |
| C1 | Measure `VBUS_USB-C` | MM (V) | ≈ 5.0 V | ✅ 5.09 V |
| C2 | Measure `5V_LOCAL` | MM (V) | ≈ 4.7 V | ✅ 4.84 V|
| C3 | Measure `+3V3` | MM (V) | 3.3 V | ✅ 3.27 V|
| C4 | Measure `+1V1` | MM (V) | 1.1 V | ✅ 1.09 V|
| C5 | Measure `+5V_BUS` at the JST pins (no backfeed through D1) | MM (V) | ≈ 0 V | ✅ |
| C6 | Ripple on `+3V3` | Scope (AC coupled) | Small, note the peak-to-peak value | ✅ ≈ 0 V |
| C7 | Touch the LDO and RP2040 after one minute | Finger | Not warm | ✅ |
| C8 | Power with a C-to-C cable from a phone charger (checks the CC resistors) | Charger, MM | `+3V3` present | ✅ 4.94 V|
| C9 | Flip the USB-C plug and repeat C3 | MM (V) | 3.3 V | ✅ |

**D. Power over JST**

Before plugging in, measure the cable end of the hobby supply and check the polarity against the JST pin table above. Reversed polarity will damage the board.

| # | Step | Tool | Expected | Result |
| --- | --- | --- | --- | --- |
| D1 | Supply voltage unloaded, at the cable end | MM (V) | ≈ 5.0 V, correct polarity | ✅ 4.95 V |
| D2 | Plug into J3, measure `+5V_BUS` | MM (V) | ≈ 5.0 V | ✅ 4.93 V |
| D3 | Measure `5V_LOCAL` | MM (V) | ≈ 4.7 V | ✅ 4.65 V |
| D4 | Measure `+3V3` | MM (V) | 3.3 V | ✅ 3.26 V |
| D5 | Measure `+1V1` | MM (V) | 1.1 V | ✅ 1.13 V|
| D6 | Measure `VBUS_USB-C` at D2 anode (no backfeed through D2) | MM (V) | ≈ 0 V | ✅ |
| D7 | Measure `+5V_BUS` at J2 (passed through) | MM (V) | Same as D2 | ✅ 4.93 V |
| D8 | Current draw: MM in series with the +5V wire | MM (mA) | Note the value | ✅ ≈ 20mA JST / ≈ 30mA USB-C |

**E. Both sources at once**

| # | Step | Tool | Expected | Result |
| --- | --- | --- | --- | --- |
| E1 | Connect JST and USB-C, measure `5V_LOCAL` | MM (V) | Higher of the two sources minus one diode drop | ✅ |
| E2 | Measure `VBUS_USB-C` and `+5V_BUS` | MM (V) | Each at its own source voltage, not pulled together | ✅ |
| E3 | Unplug one source, then the other | Eye, MM | Board keeps running on the remaining source | ✅ |
| E4 | Connect two boards with a JST cable, power board 1 over USB-C only, measure `5V_LOCAL` and `+3V3` on board 2 | MM (V) | Board 2 stays off: `+3V3` ≈ 0 V (no backfeed onto the bus) | ✅ `+3V3` 0 V, `5V_LOCAL` ≈ 0.5 V (diode leakage) |

**F. BOOTSEL and flashing over USB**

Use the Arduino sketch in [`phase-5.1-serial-hello/`](phase-5.1-serial-hello/) (board: "Raspberry Pi Pico" from the earlephilhower core). It prints a counter, the uptime and the CPU clock once a second.

| # | Step | Tool | Expected | Result |
| --- | --- | --- | --- | --- |
| F1 | Hold BOOTSEL (SW1) and plug in USB | PC | `RPI-RP2` drive appears | ✅ |
| F2 | Flash a minimal program that prints to serial once a second | PC | Upload succeeds | ✅ |
| F3 | Open the serial monitor | PC | Text appears | ✅ |
| F4 | Unplug and replug without BOOTSEL | PC | Program starts again (runs from flash) | ✅ |
| F5 | Re-upload without pressing BOOTSEL | PC | Upload succeeds | ✅ |

**G. Flashing over SWD**

Use the PlatformIO project in [`phase-5.1-swd-debug/`](phase-5.1-swd-debug/). The probe is a second Pico running the [debugprobe](https://github.com/raspberrypi/debugprobe) firmware. Upload and debug both go through CMSIS-DAP. The program prints a counter, the uptime and a Fibonacci number once a second over USB serial.

| # | Step | Tool | Expected | Result |
| --- | --- | --- | --- | --- |
| G1 | Connect the debug probe to J4 (pogo pins or header) | Probe | — | ✅ |
| G2 | Upload with `upload_protocol = cmsis-dap` | Probe, PC | Upload succeeds | ✅ |
| G3 | Start a debug session, set a breakpoint, step | Probe, PC | Breakpoint hits | ✅ |

**H. Display**

For H5–H7, use the PlatformIO project in [`phase-5.1-backlight-pwm/`](phase-5.1-backlight-pwm/) (`pico` env for USB upload, `pico_swd` for the debug probe). It runs the phase 1.1 clock animation and drives GPIO21 with hardware PWM (default 1 kHz). After reset it leaves GPIO21 undriven for 5 s while the clock face is already drawn (H6), then starts a 0 → 100 → 0 % duty sweep (H5). Serial commands: `s` sweep, `t` 10 % steps, `d <pct>` fixed duty, `f <Hz>` frequency, `p <ms>` sweep period, `g` gamma on/off, `?` help. For H7, use `d 50` and probe `LEDK`.

| # | Step | Tool | Expected | Result |
| --- | --- | --- | --- | --- |
| H1 | Insert the FPC tail (contacts facing away from the display) and close the ZIF latch | Eye | Tail fully seated | ✅ |
| H2 | Flash phase 1.1 with GPIO21 driven high | PC | Clock hands rotate | ✅ Occasional flicker still visible, likely software (no TE sync), not hardware |
| H3 | Note the FPS from the serial monitor | PC | Same as phase 1.1 (≈ 80+) | ✅ 85.8–89.0 FPS, avg 87.2. Push max 3.35 ms, draw max 9.79 ms |
| H4 | Voltage across R11 with the backlight fully on | MM (V) | ≈ 1.8 V (≈ 38 mA) | ✅ 1.83 V |
| H5 | Sweep the backlight PWM duty cycle | Eye | Brightness changes smoothly | ✅ |
| H6 | Reset the board and watch the backlight before the firmware starts | Eye | Stays dark until driven | ✅ |
| H7 | PWM signal at `LEDK` | Scope | Clean switching at the PWM frequency | ✅ |

![PCB test with display](/docs/images/display-test.jpeg)

**I. RS485 on one board**

Use the Arduino sketch in [`phase-5.1-rs485-receiver/`](phase-5.1-rs485-receiver/). It prints the received bytes per second, an error count, and the ADDR_IN / SPARE_IN levels once a second.

| # | Step | Tool | Expected | Result |
| --- | --- | --- | --- | --- |
| I1 | Flash the receiver, no cable connected, watch for 30 s | PC | `0 B/s`, `errors 0`. The bus is undriven, so the THVD1450 fail-safe must keep the receiver output idle | ✅ 30 of 30 s at `0 B/s`, `errors 0`. Done with the J cable connected and the sender held in BOOTSEL: its DE pull-down keeps the driver off, so the bus was undriven |

**J. Two nodes**

Flash [`phase-5.1-rs485-sender/`](phase-5.1-rs485-sender/) on board 1 and [`phase-5.1-rs485-receiver/`](phase-5.1-rs485-receiver/) on board 2. The sender sends a counter 0, 1, 2 … 255, 0, 1 … as fast as the baud rate allows. The receiver checks that every byte is the previous one plus 1, so a single wrong or missing byte shows up in `errors`. The baud rate is the `BAUD` define at the top of both sketches. It must be the same on both. Resetting the sender while the receiver keeps running counts one error, which is expected. Starting the receiver while the sender is already running can count a few more (seen: up to 44): the stream has no gaps between bytes, so the UART needs a moment to find the byte boundaries. What matters is that the count stays flat afterwards.

| # | Step | Tool | Expected | Result |
| --- | --- | --- | --- | --- |
| J1 | Connect board 1 J2 to board 2 J3, power from the JST supply on board 1 | MM (V) | Both boards power up | ✅ |
| J2 | Measure `+5V_BUS` on both boards | MM (V) | Note the drop over one hop | ✅ ≈ 0 V with ≈ 20 mA per board (no display). Drop under real load to be checked once a full row is wired |
| J3 | `BAUD 9600`, run for 1 min | PC | ≈ 960 B/s, `errors 0` | ✅ 960 B/s steady, 354'234 bytes (≈ 6 min), `errors 0` |
| J4 | `BAUD 1000000`, run for 5 min | PC | ≈ 100'000 B/s, `errors 0` | ✅ 99'999–100'001 B/s, 29.9 M bytes in 5 min, no new errors (1 from start-up). One receiver hang seen once before this run, not reproducible: restarting either board into live traffic 3× each worked |
| J5 | Watch ADDR_IN on board 2 | PC | Toggles 0 / 1 every second, in step with the sender | ✅ Follows ADDR_OUT, 30 of 30 s |
| J6 | Watch SPARE_IN on board 2 | PC | Same as J5 | ✅ Follows SPARE_OUT, 30 of 30 s. ADDR and SPARE toggle together, so a swap or short between them would not show |
| J7 | Swap the sketches (board 2 sends, board 1 receives) and repeat J4 | PC | `errors 0` | ✅ |
| J8 | Bridge JP1 on both boards (120 Ω at each end) and repeat J4 | PC | `errors 0` | ✅ |

Both boards come from the same layout, so RS485_P/N swapped on the PCB would go unnoticed in J: it would be swapped the same way on both ends. Running the phase 3.2 master on the breadboard Pico with its separate RS485 module (K2) checks the polarity against a different transceiver.

**K. Phase 3.2 firmware**

| # | Step | Tool | Expected | Result |
| --- | --- | --- | --- | --- |
| K1 | Flash the phase 3.2 slave onto two nodes (`slave0` and `slave1` envs). It drives GPIO21 high for the backlight | PC | Both boot and print their node ID | ✅ `RS485 Slave Initializing as node 36`, then `Waiting for CLOCK_INIT...` |
| K2 | Flash the phase 3.2 master onto a third node and chain it: master J2 → slave 0 J3, slave 0 J2 → slave 1 J3. The master drives GPIO14 (DE) and GPIO15 high | PC | Master sends, both slaves render | ✅ 60 frames/s, 17.6–17.7 kB/s, both slaves at 60 f/s |
| K3 | Run checks 1–7 from phase 3.2 "How to test" | PC, Eye | Same behavior as on the breadboard | ✅ All 7 checks passed, details below |
| K4 | Reset one slave while `c` is running | PC, Eye | It renders again within 5 s (the master re-sends `CLOCK_INIT` every 5 s) | ✅ Node 36: `rx` 60 f/s from 1.8 s after reset, first frame drawn at 5.8 s, 60/60 from 6.8 s, `0 bad` |
| K5 | `c` at 60 Hz for 10 min | PC | `bad` and `gaps` stay 0 | ✅ 605 s, 36'414 frames sent, 36'416 / 36'417 received. `bad 0`, `gaps 0`, `superseded 0`, `fifo ok`, draw time avg 11.83 ms, max 12.71 ms |

All boards in K are node PCBs, so swapped RS485_P/N on the PCB would go unnoticed here. The schematic routes RS485_P to A (U4 pin 6) and RS485_N to B (pin 7), the standard assignment. Polarity only needs checking again when something other than a node joins the bus, e.g. the final master board.

K3 details, master on a node, slaves 0 and 36 behind it:

| Check | Result |
| --- | --- |
| 1 Boot | Slaves print their node ID, the master its payload and frame sizes |
| 2 `c` | Both faces turn smoothly, half a revolution apart |
| 3 Stats at 60 Hz | `rx` 60–61, `render` 60, draw time ≈ 12 ms, `0 bad`, `0 gaps`, `fifo ok` on both |
| 4 `i` ×3 | Colours and hand lengths change on both, no ghosting. One full redraw per preset (max ≈ 24 ms) |
| 5 `w`, `I`, `u`, `c` | Widget background and "N0" / "N36" text on the right node, then a clean clock face |
| 6 90 / 120 Hz | Master 90 / 120 frames/s (26.5 / 35.3 kB/s). `rx` follows exactly, `render` plateaus at 83–87 f/s, `superseded` 3–7 / 33–37 per s, `0 bad`, `0 gaps` |
| 7 `s`, `c` | Both drop to 0 f/s and freeze, then resume at 60 within a second |

**Bug found and fixed:** the slave counted a sequence gap for every widget frame addressed to the other node. The sequence check ran after the address filter, but all frames share one counter. It now runs before the filter. Verified afterwards: `gaps 0` in `ALL` and `WIDGET` mode on both nodes.

**L. Power of one node**

Setup: USB charger → USB-C power meter → node. Use a charger, not a PC: an active USB connection adds current that a real node doesn't have.

Flash [`phase-5.1-power-chain/`](phase-5.1-power-chain/). After power-up it runs the steps below in order, 20 s each, and stays on L9. The step number is shown at the bottom of the screen. L1 and L2 have the backlight off, so they are the first 40 s. Note the current from the meter for each step.

| # | Backlight | Screen | CPU | Current (mA) |
| --- | --- | --- | --- | --- |
| L1 | off | white | idle | ✅ 33 |
| L2 | off | white | stress | ✅ 41 |
| L3 | 25 % | white | idle | ✅ 45 |
| L4 | 50 % | white | idle | ✅ 57 |
| L5 | 75 % | white | idle | ✅ 68 |
| L6 | 100 % | white | idle | ✅ 75 |
| L7 | 100 % | white | stress | ✅ 84 |
| L8 | 100 % | black | idle | ✅ 75 |
| L9 | 100 % | clock | real | ✅ 77 |

`stress` = both cores and SPI busy without pause. `real` = clock animation at 60 FPS.

**Evaluation**

| Effect | Calculation | Result |
| --- | --- | --- |
| Backlight 100 % | L6 − L1 | 42 mA, matches H4 (39 mA) |
| Backlight 25 / 50 / 75 % | L3–L5 − L1 | 12 / 24 / 35 mA, close to linear in the duty |
| CPU stress | L2 − L1 | 8 mA |
| Check | L1 + 42 + 8 | 83 mA vs L7 84 mA: the effects are independent and add up |
| Colour | L8 − L6 | 0 mA: colour doesn't matter |
| Worst case | L7 | 84 mA, 0.42 W at 5 V |
| Typical (clock) | L9 | 77 mA, 0.39 W at 5 V |

```mermaid
xychart-beta
    title "Node current vs backlight (CPU idle, L1, L3–L6)"
    x-axis "Backlight (%)" [0, 25, 50, 75, 100]
    y-axis "Current (mA)" 0 --> 90
    line [33, 45, 57, 68, 75]
```

Close to linear: I ≈ 34 mA + 0.43 mA per % backlight, within ±2 mA of every point. The last step (75 → 100 %) adds a little less than the others. With the CPU busy, add 8 mA.

The estimate of 100 mA per node in the [PCB README](/pcb/node-pcb/README.md#how-much-is-left-at-the-last-board) holds with margin. The backlight is the main load (half of the worst case), and the CPU adds little. Worst case for 72 nodes: 72 × 84 mA ≈ 6.1 A ≈ 30 W. One row of 6: ≈ 0.5 A, well within the 2 A connector budget.

**M. Power of a 4-node chain**

Setup: JST supply → node 1 J3, node 1 J2 → node 2 J3, and so on up to node 4. Same firmware as L on all 4 nodes, USB unplugged. All nodes power up together, so they run the steps in sync.

**M1. Current**, MM (10 A range) in series with the supply's +5V. Compared with 4 × the single-node value from L:

| # | Chain (mA) | 4 × L (mA) | Per node (mA) | Chain / 4 × L |
| --- | --- | --- | --- | --- |
| L1 | ✅ 110 | 132 | 27.5 | 0.83 |
| L2 | ✅ 150 | 164 | 37.5 | 0.91 |
| L3 | ✅ 140 | 180 | 35.0 | 0.78 |
| L4 | ✅ 170 | 228 | 42.5 | 0.75 |
| L5 | ✅ 190 | 272 | 47.5 | 0.70 |
| L6 | ✅ 210 | 300 | 52.5 | 0.70 |
| L7 | ✅ 250 | 336 | 62.5 | 0.74 |
| L8 | ✅ 210 | 300 | 52.5 | 0.70 |
| L9 | ✅ 230 | 308 | 57.5 | 0.75 |

The 10 A range resolves only 10 mA, so each value is ± 2.5 mA per node.

| Effect per node | Chain | Single node (L) |
| --- | --- | --- |
| CPU stress (L2 − L1, L7 − L6) | 10 / 10 mA | 8 / 9 mA |
| Backlight 25 / 50 / 75 / 100 % (L3–L6 − L1) | 8 / 15 / 20 / 25 mA | 12 / 24 / 35 / 42 mA |

Everything except the backlight scales as expected: the CPU effect matches, colour still doesn't matter (L8 = L6), and the baseline is within the meter's resolution and accuracy on the 10 A range. The backlight, however, draws only about 60 % of its single-node current at every duty.

The cause is the backlight: it has no current regulation. It runs from +5V through R11 (47 Ω), so its current is (V − 3.0 V − 0.2 V) / 47 Ω and drops by about 2 mA for every 0.1 V less supply. M3 confirms it (see below). The remaining gap to the 25 mA in the table comes from the MM's 10 A range, which reads a few mA low per node at these small currents.

**M2. Voltages**, MM removed, all nodes in L9:

| # | Step | Tool | Result |
| --- | --- | --- | --- |
| M2 | Supply voltage at its terminals (V0), then `+5V_BUS` to GND on each node (V1–V4) | MM (V) | ✅ V0: 4.84 <br> V1: 4.75 <br> V2: 4.74 <br> V3: 4.73 <br> V4: 4.73 |
| M3 | Voltage across R11 on node 1 and node 4 (as in H4). Backlight current = U / 47 Ω | MM (V) | ✅ Node 1: 1.47 V (31 mA) <br> Node 4: 1.39 V (30 mA) |

M3 confirms that the backlight current follows the supply voltage. H4 measured 1.83 V across R11 (39 mA) on USB at 5.09 V. Here the nodes get about 4.75 V, 0.35 V less, and the voltage across R11 is 0.36 V lower (1.47 V). LED and transistor take a fixed share, so every volt the supply loses comes off R11. The 0.08 V between node 1 and node 4 is mostly part tolerance (LED forward voltage, R11), since the chain itself only loses 0.02 V between them.

**Evaluation**, with I_L9 = 57.5 mA per node from M1. The cable from the supply carries 4 · I, the hops between the nodes 3, 2 and 1 · I:

| Quantity | Calculation | Result |
| --- | --- | --- |
| Feed cable resistance R_feed | (V0 − V1) / (4 · I_L9) | 0.39 Ω (includes the supply's own cable and terminals) |
| Hop resistance R_hop | (V1 − V4) / (6 · I_L9), estimate 100 mΩ | ≈ 60 mΩ. The MM resolves only 10 mV, so anything from 30 to 90 mΩ fits |
| Last node of a row of 6, worst case | 4.75 V − 6 · 84 mA · R_feed − 15 · 84 mA · R_hop, must be ≥ 3.7 V | ✅ 4.48 V (4.43 V with R_hop = 100 mΩ) |

The worst case uses 84 mA per node from L7, not the lower chain value: at full supply voltage the backlight draws its full current again.

The conclusions from L and M for the whole clock are in the [power supply README](/power/README.md).

### Results

Results and notes for each board go here.


</details>

<details id="mechanical-assembly">
<summary><strong>5.2a Mechanical assembly</strong></summary>

### Objective

Assemble four node PCBs from 5.1 with their displays into a 2×2 array, using 3D printed brackets, cover rings and a front plate. This checks that the PCB outline from the [mechanical design](/mechanical/README.md#pcb-outline) works with real parts before the firmware for 5.2b goes on top.

The CAD model of the prototype is in this [Onshape document](https://cad.onshape.com/documents/d55b10068fb33a524e8c4e4d/w/84b95b0ccae9089db622bf7f/e/f4772f66619908edfe1659af).

### Assembly

Each node is a stack of five parts (Figure 1, front to back): the cover ring, the front plate, the display, the bracket and the PCB. The passes through slots in the front plate and clips into joints on the back plate. In this prototype the PCB is simply taped to the back plate, since the planned clipping mechanism was difficult to print.

<p align="center">
  <img src="../docs/images/prototype-exploded-view.png" alt="Exploded view of the 2x2 prototype" width="600"><br>
  <sub><b>Figure 1:</b> Exploded view of one node in the 2×2 front plate</sub>
</p>


<table>
  <tr>
    <td align="center" width="50%"><img src="../docs/images/prototype-assembled-front.jpeg" alt="Assembled prototype, front" width="380"></td>
    <td align="center" width="50%"><img src="../docs/images/prototype-assembled-back.jpeg" alt="Assembled prototype, back" width="380"></td>
  </tr>
  <tr>
    <td align="center"><sub><b>Figure 2:</b> Assembled 2×2 prototype, front</sub></td>
    <td align="center"><sub><b>Figure 3:</b> Back, with the nodes chained over JST cables</sub></td>
  </tr>
</table>

### Findings

**1. The JST cables stick out too far**
The mechanics are designed to be as slim as possible, but the daisy-chain cables form a loop that sticks out far behind the PCBs (Figure 3). The vertical JST GH connectors make each cable leave the board straight back, and the cable has to be long enough to bend over to the next node. The next revision has to find a slimmer solution.

**2. The PCB clip-on is not good enough**
The pins and the clip on the bracket are too small to print properly. The snap features also stick out, so they need support material that is hard to remove.
Next revision: replace the edge cutouts with 3–4 holes in the PCB. The cover ring gets matching pins that pass through the front plate and the bracket and clip into the PCB holes, which clamps the stack into a sandwich. The cover ring diameter sets where the holes go, so some PCB components may have to move to make room. The PCB can then no longer be removed on its own. That is acceptable, and the parts become easier to print.

</details>

<details id="auto-addressing">
<summary><strong>5.2b Auto-addressing</strong></summary>

### Objective

First slice of the slave firmware on the 2×2 from 5.2a. Every node finds its address over the ADDR chain and shows it on screen. This tests:

- `TRUNK` and `ROW` forwarding over `ADDR_OUT` and `ADDR_ROW_OUT`
- the hand-soldered T-connectors
- independence from boot order
- `NONE` propagation after a layout error
- a layout change at runtime

The slave runs [`software/slave`](/software/slave/). The master is a disposable test master on a classic ESP32 dev board, not the final ESP32-S3. It uses [`software/shared/protocol.h`](/software/shared/protocol.h) directly, with no copy. Tag: `phase-5.2b-addressing`.

### Wiring

| ESP32 | To | Job |
|---|---|---|
| GPIO17 (UART2 TX) | breakout DI | RS485 out |
| GPIO16 (UART2 RX) | breakout RO | wired, not used |
| GPIO4 | breakout DE and RE | held HIGH: always transmitting |
| GPIO25 (UART1 TX) | T1, then `ADDR_IN` of node 0 | `TRUNK(0)` |
| 3V3 | breakout VCC | breakout supply |
| GND | breakout, nodes | shared ground |

The breakout is the same RS485 module as in 2.1. The nodes are chained as in the [slave README](/software/slave/README.md#addressing): T1 joins the master and row 0, and T2 branches off to row 1.

### What the test master sends

| Link | Frame | Content | Repeat |
|---|---|---|---|
| ADDR | `TRUNK(0)` | layout, default `[2, 2]` | every 100 ms |
| RS485 | `CMD_DISPLAY` | 90°, brightness 179 (70 %) | every 5 s |
| RS485 | `CMD_DIAGNOSTIC` | mode, default 1 (show address) | every 5 s |

A command sends its frame at once, then the repeat goes on. The test master prints only in reply to a command.

| Command | Effect | Reply |
|---|---|---|
| `l 2 2` | layout: nodes per row, one number per row | `layout: 2 2` |
| `d 1` / `d 0` | diagnostic mode: show address / normal | `diag: 1` |

### How to test

The test master is no longer in the tree. To run this test again, check out its tag first:

```bash
git checkout phase-5.2b-addressing
pio run -d ./software/slave -e pico_swd -t upload                  # each node, same binary
pio run -d ./tests/phase-5.2b-addr-test-master -t upload
pio device monitor -d ./tests/phase-5.2b-addr-test-master
```

What to check, in order:

| # | Step | Expected |
|---|---|---|
| 1 | Nodes on, master on, ADDR wire unplugged at the master | All four show "No address" |
| 2 | Plug in the ADDR wire | "...", then the address within 5 s. A 0/0/0, B 0/1/1, C 1/0/2, D 1/1/3 (row/pos/slot) |
| 3 | `d 0` | All four show "..." at once |
| 4 | `d 1` | All four show their address at once |
| 5 | Unplug the ADDR wire | Addresses stay |
| 6 | Plug it back in, then `l 4` | A and B stay, no flicker. C and D show "No address" |
| 7 | `l 2 2` | C and D show their address at once, no "..." |
| 8 | Unplug D from C, plug it back in | D: "...", then its address within 5 s. A, B, C unchanged |
| 9 | Reset the master (EN) | Nothing changes on screen |

Step 6 checks the error path: row 1 is not in the layout, so C drops its address and sends `NONE` to D.

### Results

Run on 2026-11-29. All steps pass.

| # | Result |
|---|---|
| 1 | ✅ "No address" on all four |
| 2 | ✅ "...", then the expected addresses |
| 3, 4 | ✅ switch at once |
| 5 | ✅ addresses stay |
| 6 | ✅ A, B unchanged, C, D "No address" |
| 7 | ✅ C, D back at once, no "..." |
| 8 | ✅ D found its address on its own |
| 9 | ✅ no visible change |

</details>

<details id="clock">
<summary><strong>5.2b Clock</strong></summary>

### Objective

Second slice of the slave firmware on the 2×2. Every node draws its two hands from `CLOCK_INIT` and `CLOCK_UPDATE` at 60 FPS. This tests:

- `clock_face`: hand images, partial push, full push after another screen
- `CLOCK_INIT` with other colours, sizes and out-of-range values
- the counters `lost` and `skipped` on the diagnostic screen
- drawing speed with large boxes

Same slave, test master and wiring as in [auto-addressing](#auto-addressing). Tag: `phase-5.2b-clock`.

### What the test master sends

| Link | Frame | Content | Repeat |
|---|---|---|---|
| ADDR | `TRUNK(0)` | layout, default `[2, 2]` | every 100 ms |
| RS485 | `CLOCK_UPDATE` | all 72 slots. Hand 1 at 90 °/s, hand 2 back at half speed, 45° between slots | every 16.7 ms (60 Hz) |
| RS485 | `CMD_DISPLAY` | 90°, brightness 179 (70 %) | every 5 s |
| RS485 | `CMD_DIAGNOSTIC` | mode, default 0 (normal) | every 5 s |
| RS485 | `CLOCK_INIT` | preset, default 0 | every 5 s, while the clock is on |

| Command | Effect | Reply |
|---|---|---|
| `l 2 2` | layout: nodes per row, one number per row | `layout: 2 2` |
| `d 1` / `d 0` | diagnostic mode: diagnostic screen / normal | `diag: 1` |
| `c 1` / `c 0` | clock on / off | `clock: 1` |
| `i` | next preset | `preset: 1` |
| `s 90` | speed of hand 1 in °/s | `speed: 90` |
| `x` | one bad `CLOCK_INIT`: length 150 %, thickness 0. The next repeat undoes it | `bad init sent` |

| Preset | Hands | Background |
|---|---|---|
| 0 | white 90 % 6 px, orange 60 % 10 px | black |
| 1 | black, red, same sizes | white |
| 2 | yellow 95 % 14 px, cyan 75 % 20 px | navy |

Opening the serial port resets the master.

### How to test

Build and flash as in [auto-addressing](#auto-addressing). What to check, in order:

| # | Step | Expected |
|---|---|---|
| 1 | Nodes on, master on | Clock on all four. Smooth, no trails, 45° between nodes |
| 2 | `i` | Preset 1. No black left, no fringe around the hands |
| 3 | `i` | Preset 2. Tips not cut off, no trails |
| 4 | Watch a few turns | Note where the tearing shows |
| 5 | `d 1`, then `d 0` | Clock back clean, no old text or hands |
| 6 | `d 0`, 60 s, `d 1` | `lost` 0, `skipped` 0 |
| 7 | `x` | Hands clamped to 100 % and 1 px, then back within 5 s. No reboot |
| 8 | `s 720`, `d 1`, `d 0`, 60 s, `d 1` | No trails. `lost` 0, `skipped` 0 |

### Results

Run on 2026-11-29. All steps pass.

| # | Result |
|---|---|
| 1 | ✅ as expected |
| 2 | ✅ after a fix. First run: a light fringe where the hands cross. The hand image was smoothed against the background colour. Now the image has hard edges and only the turning smooths |
| 3 | ✅ |
| 4 | Faster hand bends briefly once per turn, at about 270° on every node. Tearing: the panel has no TE pin. Open point in the [slave README](/software/slave/README.md) |
| 5 | ✅ clean |
| 6 | ✅ 0 / 0 |
| 7 | ✅ clamped, no reboot |
| 8 | ✅ 0 / 0 for the run. The diagnostic screen itself added `skipped` 1 on two nodes: its full redraw takes longer than one frame |

**Sync.** Checked by eye on the 2×2: all 4 nodes step together, no offset visible. At the default 90°/s, one frame of offset would be 1.5°, too small to see. Several frames would show. The sync comes from the protocol (one `CLOCK_UPDATE` for all nodes), not from the master, so the result holds for the ESP32-S3 master too.

</details>

<details id="widget">
<summary><strong>5.2b Widget</strong></summary>

### Objective

Third slice of the slave firmware on the 2×2. A widget is a list of up to 8 elements from `WIDGET_INIT`, with content from `WIDGET_UPDATE`. So far only `ELEMENT_TEXT`. This tests:

- protocol v6: elements, UTF-8 text, the version check against v5
- the generated fonts: `°`, umlauts, `€`
- the partial redraw: only the box of a changed element, no holes where elements overlap
- the shared frame buffer: clock and widget switch without leftovers

Same slave, test master and wiring as in [auto-addressing](#auto-addressing). Tag: `phase-5.2b-widget`.

### What the test master sends

As in [clock](#clock), plus:

| Link | Frame | Content | Repeat |
|---|---|---|---|
| RS485 | `WIDGET_INIT` | widget preset | every 5 s and on change, in widget mode |
| RS485 | `WIDGET_UPDATE` | the content of every element | with every `WIDGET_INIT`, and on change |

`CLOCK_UPDATE` keeps running in widget mode, as for an array that mixes clock and widgets.

| Command | Effect | Reply |
|---|---|---|
| `w` | widget mode, next preset. Content starts from the preset | `widget: 0` |
| `t 1 22°C` | element 1 gets the text. UTF-8, at most 32 bytes | `text 1: 22°C` |
| `c 1` | back to clock mode | `clock: 1` |

| Preset | Elements | Checks |
|---|---|---|
| 0 | weather: date, `21°C` huge, `Zürich`, `rain 40 %` on navy | fonts, UTF-8 |
| 1 | `88888` white and `1234` red, both huge, red on top | overlap |
| 2 | 8 labels at the centre, each with its own alignment | the 3 × 3 alignment |

### How to test

Build and flash as in [auto-addressing](#auto-addressing). Slaves and test master always on the same protocol version. What to check, in order:

| # | Step | Expected |
|---|---|---|
| 0 | v6 test master, v5 slaves. Then flash the slaves in chain order A–D | Red "Protocol v6, expected v5". Each flashed node comes back on its own |
| 1 | `w` | Weather widget. `°` and `ü` drawn, nothing cut off, no flicker from `CLOCK_UPDATE` |
| 2 | `t 1 8°C` | Narrower text, no remains of the old one. The other lines stay still |
| 3 | `w`, then `t 0 8` | Overlap. After the change the red text has no holes |
| 4 | `w` | Each label on the matching side of the centre: `TL` lower right, `BR` upper left, ... |
| 5 | `c 1` | Clock, no text left |
| 6 | `w` | Weather widget again with `21°C`, no hands left |
| 7 | `d 1` | Diagnostic screen |
| 8 | `d 0`, 60 s, `d 1` | Widget back in full. `lost` 0, `skipped` 0 |

### Results

Run on 2026-11-30. All steps pass.

| # | Result |
|---|---|
| 0 | ✅ |
| 1 | ✅ The small font looks a bit pixelated up close: 1 bit per pixel |
| 2 | ✅ |
| 3 | ✅ both the overlap and the red text after the change |
| 4 | ✅ |
| 5, 6 | ✅ no leftovers either way |
| 7 | ✅ `lost` 250 on every node: the test master was reflashed after the slaves booted, so its sequence counter jumped once |
| 8 | ✅ 0 / 0 |

**Fonts.** The built-in fonts only cover ASCII. The fonts in [`software/slave/include/fonts`](/software/slave/include/fonts/) are generated from Noto Sans Bold by [`tools/gen_font.py`](/software/slave/tools/gen_font.py): ASCII, Latin-1 and `€`, 1 bit per pixel, about 56 KB of flash for 4 sizes. Smoothed fonts (8 bit) would remove the visible pixels at about 500 KB. That only changes the slave.

</details>

<details id="unicast">
<summary><strong>5.2b Unicast</strong></summary>

### Objective

The tests so far sent every frame as broadcast. A widget lives on one node, and the diagnostic screen can be turned on for one node. Both rely on `target` = slot. This tests on the 2×2:

- a widget on one node, the clock on the others, on the same bus
- the diagnostic screen on one node
- that frames for another node never count as `lost`, since all frames share one sequence counter (the bug found in 3.2)

Same slave, test master and wiring as in [auto-addressing](#auto-addressing). Tag: `phase-5.2b-unicast`.

### What the test master sends

As in [widget](#widget). One new command:

| Command | Effect | Reply |
|---|---|---|
| `n 2` | `WIDGET_INIT`, `WIDGET_UPDATE` and `CMD_DIAGNOSTIC` go to slot 2 only, repeats included | `target: slot 2` |
| `n a` | back to broadcast | `target: all` |

`CLOCK_UPDATE`, `CLOCK_INIT` and `CMD_DISPLAY` stay broadcast.

### How to test

Start in clock mode. `d 1`, `d 0` first: a reflashed test master restarts its sequence counter, which counts as `lost` once.

| # | Step | Expected |
|---|---|---|
| 1 | `n 2`, `w` | Only C (slot 2) shows the widget, also after the 5 s repeat. A, B, D keep the clock |
| 2 | `t 1 -5°C`, `d 1` | Only C shows the diagnostic screen: `Node #2`, `lost` 0 |
| 3 | `d 0` | C shows the widget with `-5°C`. A, B, D unchanged |
| 4 | `n a`, `d 1` | All show the diagnostic screen. `lost` 0 on A, B, D: they dropped C's frames without counting a gap |

### Results

Run on 2026-12-01. All steps pass.

| # | Result |
|---|---|
| 1 | ✅ only C |
| 2 | ✅ `Node #2`, `lost` 0 |
| 3 | ✅ update kept while the diagnostic screen was up |
| 4 | ✅ `lost` 0 on all four |

</details>

<details id="ota">
<summary><strong>5.2b OTA from LittleFS</strong></summary>

### Objective

The flash side of the firmware update over the bus, on one node, without the bus. This tests:

- a file in LittleFS is installed by the arduino-pico OTA bootloader
- a gzip image works
- how long one 4 KB write to LittleFS takes. LittleFS turns the interrupts off while it writes, so the node cannot receive. The master pauses for this time after every 16 chunks of 256 B

4 KB is the block the slave collects from 16 bus chunks, so the flash sees the same writes. Committed together with the [bus update](#update). Tag: `phase-5.2b-update`.

### How it works

The node runs [`src/main.cpp`](phase-5.2b-ota/src/main.cpp). The PC runs [`tools/ota_usb.py`](phase-5.2b-ota/tools/ota_usb.py), started by PlatformIO:

1. Packs the firmware with gzip -9, computes its CRC32 (zlib).
2. Sends it 3 times in 4 KB blocks over USB. The node writes each block and reports the time. After each run the node reads the file back from flash and reports its CRC32.
3. Installs the last run and waits for the node to come back.
4. Passed if the node reports a new build stamp. Prints the slowest write and the pause: slowest × 2.

Flash layout: 2 MB, LittleFS 1 MB (`board_build.filesystem_size`). Only the test node on USB: the script finds it by USB ID and skips the debug probe.

```
pio run -d tests/phase-5.2b-ota -e pico_swd -t upload   # first flash: writes the new layout
pio run -d tests/phase-5.2b-ota -e ota -t upload        # the test
```

### Results

Run on 2026-12-01, one node of PCB v1 (W25Q32). Passed.

| Measurement | Value |
|---|---|
| Image | 77,064 B, gzip 53,606 B (69 %) |
| CRC32 | matches in all 3 runs |
| Write per 4 KB, 3 runs of 14 blocks | min 0.9 / avg 65 / max 119 ms |
| CRC32 read-back of 53 KB | 51 ms |
| Install: reboot, bootloader copy, back on USB | 2.0 s |
| **Master pause after every 4 KB** | **238 ms** |

- **avg 65 ms** is about one erase plus programming. **max 119 ms** is about two: LittleFS keeps a few bytes of its own in each block, so a 4 KB write can touch two blocks.
- **min 0.9 ms** did not reach the flash. LittleFS kept that block in RAM and wrote it with the next one.
- **The slave image** is 176 KB, gzip 104 KB (59 %): 26 blocks. Per block 43 ms on the wire plus 238 ms pause, so one round takes about 7.3 s and 3 rounds about 22 s.
- **New flash chip, new measurement.** PCB revision 2 gets another flash chip. Run this test again on it.

</details>

<details id="update">
<summary><strong>5.2b Firmware update over the bus</strong></summary>

### Objective

Fourth slice: a new slave firmware reaches all nodes over RS485, without SWD or USB on the nodes. This tests:

- the update frames of protocol v7: `UPDATE_CHUNK`, `UPDATE_INSTALL`
- the slave's `update` module: chunks in order into LittleFS, CRC32 read back, install via the OTA bootloader
- the master's pacing: 238 ms after every 16 chunks, from the [OTA test](#ota)
- the result on the wall: update screen, then the new version

Same slave, test master and wiring as in [auto-addressing](#auto-addressing). Only the master is on USB. Tag: `phase-5.2b-update`.

### What the test master sends

One new command, sent by [`software/slave/tools/bus_update.py`](/software/slave/tools/bus_update.py), not by hand:

| Command | Effect | Replies |
|---|---|---|
| `u <size> <crc>` | Receives the gzip image into 4 KB heap blocks. Starts only if its own CRC32 matches `<crc>` | `ready`, `crc ok`, `round 1/3` … `install`, `done`. On error: `error crc`, `error timeout`, `error memory` |

| Phase | RS485 | Duration |
|---|---|---|
| Upload over USB at 115200 | nothing, clock frozen | ~11 s |
| 3 rounds | 16 `UPDATE_CHUNK`, 238 ms pause, … | ~9 s each |
| Install | `UPDATE_INSTALL` every 100 ms | 2 s |
| Result | silence, the result stays on the wall | 10 s |
| Back | everything at once, as after a boot | – |

ADDR keeps running in every phase except the upload. Other commands reply `busy`. Abort: the reset button.

### How to test

The test master is no longer in the tree. To run this test again, check out its tag first. The real master does the same since [slice 4](#master-slice-4).

```
git checkout phase-5.2b-update
pio run -d tests/phase-5.2b-addr-test-master -t upload   # test master with the update sender
pio run -d software/slave -e pico_swd -t upload          # once per node: new flash layout and the update module
pio run -d software/slave -e bus -t upload               # the test: all nodes over the bus
```

| # | Step | Expected |
|---|---|---|
| 1 | SWD flash of all 4 nodes | "..." with the build time, then the clock |
| 2 | `-e bus` | Update screen with progress bar on all 4, 3 rounds, "ready" |
| 3 | After the install | "..." with the new, later build time |
| 4 | After 10 s | Clock on all 4 |
| 5 | Catch-up: one node at the end of a row, powered over USB-C as well. Unplug its bus cable ~3 s into round 1, plug it back in before round 2 | Its bar stops and stays still until round 2 brings the missing chunk, then moves on. "ready" during round 2, new version after the install |

The bus cable also carries power. USB-C keeps the node on while its bus cable is out, so it misses chunks instead of rebooting.

### Results

Run on 2026-12-01. Passed.

| # | Result |
|---|---|
| 1 | ✅ |
| 2 | ✅ "ready" on all 4 |
| 3 | ✅ new version on all 4 |
| 4 | ✅ |
| 5 | ✅ as expected |

| Measurement | Value |
|---|---|
| Image | 205,408 B, gzip 125,174 B |
| Upload over USB | 11 s, CRC32 ok |
| One round | 8.7 s |
| Whole update, `u` to `done` | 49 s |

</details>






<details id="master-slice-1">
<summary><strong>5.2b Master slice 1: settings, USB commands, ADDR</strong></summary>

### Objective

First slice of the real master ([`software/master`](/software/master/)) on the 2×2. No RS485 yet. This tests:

- the path USB command → `settings` → NVS and mailbox → core 1 → `TRUNK` on ADDR
- the settings survive a reset
- every command gets exactly one reply line, errors included

Classic ESP32 (env `esp32dev`), same wiring as the [test master](#auto-addressing). Without RS485 frames an addressed node shows "...".

### How to test

```
pio run -d software/master -e esp32dev -t upload
pio device monitor -d software/master -e esp32dev
pio test -d software/master -e native                 # unit tests of settings
```

| # | Step | Expected |
|---|---|---|
| 1 | Power on | All 4 nodes: "..." with the version |
| 2 | `info` | `layout 2 2 \| orient h first first \| rotation 1 \| brightness 70 \| repeat 5` |
| 3 | `layout 1 1` | `ok`. The second node of each row shows "No address" |
| 4 | Reset, then `info` | Still `layout 1 1` |
| 5 | `layout 2 2` | `ok`. All 4 show "..." |
| 6 | `layout 72 1` | `error too big` |
| 7 | `brightness 101`, `repeat 0`, `orient x first first`, `layout 2 a`, `hello` | `error range`, `error range`, `error syntax`, `error syntax`, `error unknown command` |

### Results

Run on 2026-12-02. Passed. Unit tests: 10 of 10.

| # | Result |
|---|---|
| 1 | ✅ |
| 2 | ✅ after erasing the flash, see below |
| 3 | ✅ |
| 4 | ✅ |
| 5 | ✅ |
| 6 | ✅ |
| 7 | ✅ |

Every reply came within 4–11 ms. The same command twice gives `ok` twice and writes NVS once.

**Old NVS data.** On the first boot `info` showed `layout 10`. This ESP32 still held an entry of an earlier project under the same NVS names, with the same size and valid values. After erasing the flash the defaults appeared. The NVS namespace is now `clock72`, so a reused board cannot mix up its entries.

</details>

<details id="master-slice-2">
<summary><strong>5.2b Master slice 2: clock, motions, repeats</strong></summary>

### Objective

Second slice of the real master on the 2×2. The hands move. This tests:

- `CLOCK_UPDATE` every 16.7 ms, built from the motion by `clock_animator` and sorted by address by `grid_map`
- `CLOCK_INIT` and `CMD_DISPLAY` from `scheduler`: on change and repeated every P
- segments: speed ramps, curves, a move after a turning wave, a running wave that only changes speed
- the orientation: the wave starts at grid position (0, 0)

Same board, wiring and slaves as [slice 1](#master-slice-1).

### How to test

```
pio run -d software/master -e esp32dev -t upload
pio test -d software/master -e native                 # unit tests: settings, grid_map, scheduler
```

The commands are sent at fixed times by a script, so the wall can be watched without typing.

| s | Command | Expected |
|---|---|---|
| 0 | `move 0 0` | A running wave brakes for 0.5 s, then all hands jump to 12 o'clock |
| 4 | `wave 90` | Each node turns to (x + y) × 45° within 1 s, then hand 1 turns clockwise, hand 2 counterclockwise at half speed |
| 12 | `wave 360 3000 ease` | Smoothly 4× faster within 3 s |
| 20 | `wave 0 2000 ease` | Smoothly to a stop |
| 25 | `wave 90` | Turns again, no new offset |
| 31 | `move 0 180 2000 bounce` | Brakes, then 12 and 6 o'clock, bouncing at the end |
| 37 | `move 90 270 1500 ease` | Smoothly to 3 and 9 o'clock |
| 42 | `brightness 30` | Darker |
| 45 | `rotation 0` | Every display turns by 90° |
| 48 | `wave 90` | Offsets again, then turns |
| 54 | `orient h last first` | The pattern flips top ↔ bottom, the hands jump once |
| 60 | `orient h first first` | Back |
| 66 | `brightness 70`, `rotation 1` | Back to the defaults |

Bad input: `wave` without a number, `wave abc`, `wave 900`, `wave 90 70000`, an unknown curve, a word too many, `move 360 0`, `move 90`, `move -1 0`.

### Results

Run on 2026-12-02. Passed. Unit tests: 22 of 22.

| Check | Result |
|---|---|
| All 13 steps | ✅ as expected, all 4 nodes in sync, no stutter |
| Bad input | ✅ `error syntax` or `error range` for each |

**Finding: hands not centred on each other.** At 3 and 9 o'clock the top edges of both hands were flush, and the overlap was wide at the bottom. Cause in the slave's `clock_face`: LovyanGFX takes the pivot and the target as pixel centres, the code passed them measured from the edge. Each hand sat 0.5 px beside its axis, so two hands pointing in opposite directions were 1 px apart. Fixed in the slave. It goes onto the nodes with the first bus update from the real master (slice 4).

</details>

<details id="master-slice-4">
<summary><strong>5.2b Master slice 4: firmware update of the slaves</strong></summary>

### Objective

The real master updates all slaves over RS485, as the test master did in [the bus update test](#update). Done before slice 3, so the hand fix from [slice 2](#master-slice-2) reaches the nodes. This tests:

- `update_tx`: the image in 4 KB heap blocks, the CRC check, 3 rounds, install, 10 s wait
- `usb_cmd`: `u <size> <crc>` with the same reply lines as the test master, so `bus_update.py` is unchanged
- the clock keeps running during the upload over USB
- after the update every node gets its state at once

Same board, wiring and slaves as [slice 1](#master-slice-1).

### How to test

```
pio run -d software/master -e esp32dev -t upload
pio run -d software/slave -e bus -t upload
```

| # | Step | Expected |
|---|---|---|
| 1 | `-e bus` | Update screen with progress bar on all 4, 3 rounds, "ready" |
| 2 | After the install | "..." with the new version |
| 3 | After 10 s | Clock on all 4 |
| 4 | `move 90 270 1000 ease` | Both hands centred on each other: the orange hand sticks out the same above and below the white one |

### Results

Run on 2026-12-02. Passed.

| # | Result |
|---|---|
| 1 | ✅ all 4 |
| 2 | ✅ new version on all 4 |
| 3 | ✅ |
| 4 | ✅ centred |

| Measurement | Value |
|---|---|
| Image | 205,448 B, gzip 125,219 B |
| Upload over USB | 11 s, CRC32 ok |
| One round | 8.7 s |
| Whole update, `u` to `done` | 49 s, the same as the test master |

**Memory on the classic ESP32.** The first try ended with `error memory`: the master could reserve only 120 KB for the 125 KB image. Measured with `u <size> 0`, which reserves the blocks and frees them after the 2 s timeout. Two changes freed 16 KB: a segment's start time is now a 32-bit ms counter (16 B per segment instead of 24 B, the motion exists 3 times), and the USB receive buffer is back to the default 256 B. Now 136 KB fit. The ESP32-S3 with PSRAM has no such limit.

</details>

<details id="master-slice-3">
<summary><strong>5.2b Master slice 3: diagnostic screens and the text widget</strong></summary>

### Objective

Third slice of the real master on the 2×2. After it, the real master does everything the test master did. This tests:

- `CMD_DIAGNOSTIC` per node, by grid position, and for all nodes
- the text widget from `widget_engine`: one centred text, the font by its length
- a node back to the clock, with its hands already in step
- `scheduler`: per node the init of its own mode, the element texts and the diagnostic mode

Same board, wiring and slaves as [slice 1](#master-slice-1).

### How to test

```
pio run -d software/master -e esp32dev -t upload
pio test -d software/master -e native
```

A script sends the commands at fixed times.

| s | Command | Expected |
|---|---|---|
| 0 | `diag all 1` | All 4 show the diagnostic screen with their address, row and pos |
| 8 | `diag all 0` | The clocks come back |
| 10 | `wave 90` | Wave |
| 12 | `text 1 0 22°C` | Top right: huge "22°C". The other 3 keep waving |
| 17 | `text 1 0 23°C` | Only the number changes, no full redraw |
| 21 | `text 0 1 Hello World` | Bottom left: small text, all of it visible |
| 26 | `text 1 0 Zürich` | Top right: large font, full redraw |
| 31 | `clock 1 0` | Top right back to the clock, its hands in step at once |
| 36 | `diag 0 1 1` | Bottom left (a widget) shows the diagnostic screen |
| 42 | `diag 0 1 0` | Back to "Hello World" |
| 46 | `clock 0 1` | Bottom left back to the clock |

Bad input: a node off the grid, `text` without text, a text of 33 bytes, `diag 1 0 2`, `diag all` without a mode, `clock 1`.

### Results

Run on 2026-12-02. Passed after the orientation was set. Unit tests: 23 of 23.

| Check | Result |
|---|---|
| All 11 steps | ✅ after `orient h last first`, see below |
| Bad input | ✅ `error syntax` or `error range` for each. 32 bytes of text are accepted |

**Orientation of the 2×2.** "22°C" appeared bottom right instead of top right, "Hello World" top left instead of bottom left. Not a bug: on this wall row 0 of the ADDR chain runs along the bottom, the default assumed the top. `orient h last first` fixed it, and is now the default for the prototype. The wave of [slice 2](#master-slice-2) had started bottom left for the same reason.

**Showcase.** A ~75 s choreography of moves, waves, a countdown widget and brightness ran with every command replying `ok`.

</details>
