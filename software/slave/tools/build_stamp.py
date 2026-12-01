#!/usr/bin/env python3
"""Prints the build time as compiler flags. Called by platformio.ini on every build.

    -DBUILD_DATE=20261201 -DBUILD_TIME=2149

Local time, as plain numbers. BUILD_TIME has no leading zero (9:05 -> 905),
because C reads a leading 0 as an octal number. status_view shows it as
"2026-12-01 09:05".
"""
import time

t = time.localtime()
print(f"-DBUILD_DATE={t.tm_year * 10000 + t.tm_mon * 100 + t.tm_mday} "
      f"-DBUILD_TIME={t.tm_hour * 100 + t.tm_min}")
