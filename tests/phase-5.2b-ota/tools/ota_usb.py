#!/usr/bin/env python3
"""Phase 5.2b: OTA from LittleFS, PC side. Started by `pio run -e ota -t upload`.

Usage: ota_usb.py <firmware.bin> [port]

1. Packs the firmware with gzip -9 and computes its CRC32 (zlib).
2. Sends it RUNS times to the node in 4 KB blocks. The node writes each block
   to LittleFS and reports the write time. After each run the node's CRC32 of
   the file read back from flash must match.
3. Installs the last run and waits for the node to come back.
4. Passed if the node then reports a different build stamp.
5. Prints the slowest write and the master's pause: slowest x 2.

The commands are described in src/main.cpp. Needs pyserial, which ships with
PlatformIO's Python.
"""
import gzip
import struct
import sys
import time
import zlib

import serial
from serial.tools import list_ports

RUNS = 3
BLOCK = 4096           # = 16 bus chunks of UPDATE_CHUNK_SIZE, as in src/main.cpp
# USB IDs of the node running arduino-pico (board = pico). The debug probe is a
# Pico too: same vendor, product 0x000C. Filtering by both keeps it out.
NODE_VID = 0x2E8A
NODE_PID = 0x000A
REBOOT_TIMEOUT_S = 60


def fail(msg):
    sys.exit(f"FAIL: {msg}")


def find_port():
    ports = [p.device for p in list_ports.comports()
             if p.vid == NODE_VID and p.pid == NODE_PID]
    return ports[0] if ports else None


def reply(ser, expect):
    """Reads one reply line. Returns its words after `expect`, or fails."""
    line = ser.readline().decode(errors="replace").strip()
    if not line.startswith(expect):
        fail(f"expected {expect}, got {line!r}")
    return line.split()[1:]


def version(ser):
    ser.reset_input_buffer()
    ser.write(b"V")
    return int(reply(ser, "VERSION")[0])


def stamp_text(stamp):
    return time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(stamp))


def transfer(ser, image, crc):
    """One full run. Returns the write times in µs, the node's CRC32 and its read-back time in ms."""
    ser.write(b"B" + struct.pack("<II", len(image), crc))
    reply(ser, "OK")

    times = []
    for offset in range(0, len(image), BLOCK):
        block = image[offset:offset + BLOCK]
        ser.write(b"W" + struct.pack("<H", len(block)) + block)
        times.append(int(reply(ser, "OK")[0]))

    ser.write(b"E")
    node_crc, read_ms = reply(ser, "CRC")
    return times, int(node_crc, 16), int(read_ms)


def wait_for_node():
    """Waits until the rebooted node answers. Returns (serial, seconds waited)."""
    t0 = time.time()
    time.sleep(1)                                  # the old port must disappear first
    while time.time() - t0 < REBOOT_TIMEOUT_S:
        port = find_port()
        if port:
            try:
                ser = serial.Serial(port, 115200, timeout=5)
                version(ser)                       # answers only once the new firmware runs
                return ser, time.time() - t0
            except (serial.SerialException, OSError, SystemExit):
                pass
        time.sleep(0.5)
    fail(f"node did not come back within {REBOOT_TIMEOUT_S} s")


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    raw = open(sys.argv[1], "rb").read()
    image = gzip.compress(raw, 9)
    crc = zlib.crc32(image)
    print(f"Image: {len(raw)} B, gzip {len(image)} B ({100 * len(image) // len(raw)} %), CRC32 {crc:08x}")

    port = sys.argv[2] if len(sys.argv) > 2 and sys.argv[2] else find_port()
    if not port:
        fail("no node found on USB. Is it plugged in and running this test?")
    ser = serial.Serial(port, 115200, timeout=5)
    old = version(ser)
    print(f"Node on {port}, build {stamp_text(old)}")

    slowest = 0
    for run in range(1, RUNS + 1):
        times, node_crc, read_ms = transfer(ser, image, crc)
        slowest = max(slowest, max(times))
        print(f"Run {run}: {len(times)} blocks, write min {min(times)} / "
              f"avg {sum(times) // len(times)} / max {max(times)} µs, CRC read-back {read_ms} ms")
        if node_crc != crc:
            fail(f"CRC32 mismatch: node {node_crc:08x}, PC {crc:08x}")

    ser.write(b"I")
    reply(ser, "INSTALL")
    ser.close()
    print("Installing ...")

    ser, install_s = wait_for_node()
    new = version(ser)
    ser.close()
    print(f"Node back after {install_s:.1f} s, build {stamp_text(new)}")
    if new == old:
        fail("build stamp unchanged: the new firmware was not installed")

    print()
    print("PASSED")
    print(f"Slowest 4 KB write: {slowest / 1000:.1f} ms -> master pause: {2 * slowest / 1000:.0f} ms")


if __name__ == "__main__":
    main()
