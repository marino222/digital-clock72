# Design notes

Why some things are the way they are, and what I learned on the way. The READMEs describe how the clock works today. The complete test log is linked in [tests](../tests/README.md).

- [Getting one display to 60 FPS](#getting-one-display-to-60-fps)
- [Small packets, and one for all nodes](#small-packets-and-one-for-all-nodes)
- [Finding the start of a packet](#finding-the-start-of-a-packet)
- [Setup and updates are separate](#setup-and-updates-are-separate)
- [Two cores and a mailbox](#two-cores-and-a-mailbox)
- [Repeating the setup](#repeating-the-setup)
- [Why some displays are dimmer](#why-some-displays-are-dimmer)
- [What the 2×2 prototype taught me](#what-the-22-prototype-taught-me)

## Getting one display to 60 FPS

<p align="center">
  <img src="images/GC9A01_test.jpg" alt="The first test: one round display on a breadboard, driven by a Raspberry Pi Pico" width="480"><br>
  <sub>The first test on a breadboard</sub>
</p>

Getting 60 FPS was more difficult than anticipated. One frame has 240 × 240 pixels with 2 bytes each, so 115.2 kB. Sending that 60 times per second needs an SPI clock of at least 56 MHz. Three changes made it possible:

- **A faster SPI clock.** By default, the SPI bus of the RP2040 gets a 48 MHz clock and can only use half of it. Connected to the 133 MHz CPU clock instead, it reaches 66.5 MHz. A full frame then takes about 14 ms, which leaves less than 3 ms of the 16.6 ms per frame for drawing.
- **Sending only what changed.** Only the two hands move. Sending just the boxes around their old and new positions shrinks a frame from 115 kB to about 15 kB, or 3 ms.
- **Drawing each hand only once.** Drawing two smooth lines took well over 20 ms per frame, because the RP2040 has no hardware for floating-point math. Now each hand is drawn once at the start, and the finished image is rotated into place.

The result was about 87 FPS.

## Small packets, and one for all nodes

My first test packet had 31 bytes and was meant for one node. For 72 nodes at 60 FPS that would be 134 kB/s, but the RS485 bus carries only 100 kB/s at 1 Mbaud. The bus would have been full before reaching 72 nodes.

So one packet now carries the angles of all nodes, and every node reads the position that matches its address. This saves the overhead of 72 single packets. It uses about 18 % of the bus, and all nodes get their data at the same moment.

## Finding the start of a packet

A receiver has to know where a packet starts. My first version used two fixed bytes as a start marker. But the same two bytes can also appear inside the data by chance, and then the receiver starts reading at the wrong place.

The protocol now uses COBS (Consistent Overhead Byte Stuffing). It encodes the data so that it never contains a zero byte. A zero can then only mean one thing: the packet ends here and the next one starts. After an error, the receiver simply waits for the next zero.

## Setup and updates are separate

Colors and the size of the hands rarely change, but the angles change in every frame. So there are two kinds of packets: **Init** packets carry the setup and are sent rarely, **Update** packets are small and sent often.

I decided against generic drawing commands, for example for a Snake game. They would have added a lot of complexity, and the clock and the widgets came first.

## Two cores and a mailbox

Drawing one frame takes about 12 ms. If a node did everything in one loop, it wouldn't listen to the bus during that time and would silently lose data. So one core only reads the bus, and the other one only draws.

They share a single mailbox. New data simply overwrites what is already there, even if it was never drawn. This is on purpose: with a queue, a slow node would work through a growing backlog of old angles, and its hands would lag behind. This way it skips straight to the latest position.

## Repeating the setup

The nodes never send anything. The master therefore can't know that a node has rebooted and lost its setup. So it repeats the setup of every node every 5 seconds. A node that already has the same setup ignores it, so the repeats cost no drawing time.

## Why some displays are dimmer

When I connected four nodes in a chain, their backlights drew noticeably less current than that of a single node. The cause is that nothing regulates the current of the backlight. It drops by about 2 mA for every 0.1 V less supply voltage.

This is why the voltage at the last display matters, and not only for keeping it running. See [power](../pcb/power.md#brightness).

## What the 2×2 prototype taught me

<p align="center">
  <img src="images/prototype-assembled-front.jpeg" alt="Assembled 2×2 prototype, front" width="44%">
  <img src="images/prototype-assembled-back.jpeg" alt="Assembled 2×2 prototype, back, with the nodes chained over cables" width="44%"><br>
  <sub>The 2×2 prototype from the front and the back</sub>
</p>

- **The cables stuck out too far.** The connectors were vertical, so every cable left the board straight back and needed a loop to reach the next node. The new boards use short flat cables.
- **The clips were too small to print.** In the end I simply taped the boards to the brackets. The new boards have four large holes that the clips go through.
