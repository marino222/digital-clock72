#!/usr/bin/env python3
"""Updates all slaves over the bus. Started by `pio run -d software/slave -e bus -t upload`.

Usage: bus_update.py <firmware.bin> [port]

1. Packs the firmware with gzip -9 and computes its CRC32 (zlib).
2. Sends "u <size> <crc>" to the master over USB, waits for "ready", sends the bytes.
3. The master checks the CRC32 and broadcasts the image. This script prints the
   master's replies until "done" (about 50 s in total).

Only the master is on USB. The port is the one serial port that is not a Pico
(the debug probe is one). Set upload_port in platformio.ini if there are more.
The master is software/master (update_tx). The clock keeps running during the
upload and stops for the rounds.
Needs pyserial, which ships with PlatformIO's Python.
"""
import gzip
import sys
import time
import zlib

import serial
from serial.tools import list_ports

PICO_VID = 0x2E8A            # debug probe and nodes: never the master
TOTAL_TIMEOUT_S = 180        # the whole update takes about 50 s
SEND_PIECE = 4096            # bytes per write, for the progress line


def fail(msg):
    sys.exit(f"FAIL: {msg}")


def find_port():
    ports = [p.device for p in list_ports.comports() if p.vid is not None and p.vid != PICO_VID]
    if len(ports) != 1:
        fail(f"expected one master on USB, found {ports or 'none'}. Set upload_port in platformio.ini")
    return ports[0]


def open_port(port):
    # DTR and RTS low before opening: on most ESP32 boards they drive EN and
    # GPIO0, and toggling them would reset the master.
    ser = serial.Serial()
    ser.port, ser.baudrate, ser.timeout = port, 115200, 5
    ser.dtr = False
    ser.rts = False
    ser.open()
    time.sleep(2)                # if it reset anyway: let it boot
    ser.reset_input_buffer()     # boot messages and old replies
    return ser


def read_line(ser):
    return ser.readline().decode(errors="replace").strip()


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    raw = open(sys.argv[1], "rb").read()
    image = gzip.compress(raw, 9)
    crc = zlib.crc32(image)
    print(f"Image: {len(raw)} B, gzip {len(image)} B, CRC32 {crc:08x}")

    port = sys.argv[2] if len(sys.argv) > 2 and sys.argv[2] else find_port()
    ser = open_port(port)
    print(f"Master on {port}")

    ser.write(f"u {len(image)} {crc:08x}\n".encode())
    reply = read_line(ser)
    if reply != "ready":
        fail(f"master replied {reply!r} instead of 'ready'")

    # Progress every 25 %. PlatformIO prints every update on its own line.
    t0 = time.time()
    shown = 0
    for offset in range(0, len(image), SEND_PIECE):
        ser.write(image[offset:offset + SEND_PIECE])
        ser.flush()
        percent = 100 * min(offset + SEND_PIECE, len(image)) // len(image)
        if percent >= shown + 25 or percent == 100:
            shown = percent
            print(f"Upload {percent} % ({time.time() - t0:.0f} s)", flush=True)

    # The master's replies until "done". Silence between them is normal: one
    # round takes about 9 s.
    while time.time() - t0 < TOTAL_TIMEOUT_S:
        line = read_line(ser)
        if not line:
            continue
        print(f"[{time.time() - t0:5.1f} s] {line}")
        if line.startswith("error") or line == "busy":
            fail(line)
        if line == "done":
            print("\nDone. Check the wall: '...' with the new version, or 'failed'.")
            return
    fail(f"no 'done' within {TOTAL_TIMEOUT_S} s")


if __name__ == "__main__":
    main()
