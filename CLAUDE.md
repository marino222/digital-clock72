# Working on this repo

## Writing style
Applies to all docs, READMEs, code comments and replies.
- Simple and technical at the same time. Easy to understand without losing precision.
- Short sentences. One idea per sentence.
- No filler, no marketing, no repeating what was already said.
- Use the exact term once it is defined, and keep using the same term.
- Prefer a table or a short list over a long paragraph.

## Workflow
- The user designs the architecture. Claude is a sparring partner: explain options,
  challenge decisions, review drafts. No firmware code for a module until the
  user says its interface is settled.
- Contracts first (protocol, mailbox, anything both cores or both sides use).
  Then the code in vertical slices, each one testable on the hardware.
- Everything written into architecture docs goes through the user first.

## Software
- Base principles: software/README.md. Follow them, don't restate them elsewhere.
- Firmware lives in software/master (ESP32-S3) and software/slave (RP2040).
  The shared protocol lives in software/shared.
- A finished phase is frozen with a git tag, not copied into tests/.
  tests/README.md names the tag and the build/flash commands.
- The master animates a virtual grid that is exactly as big as the attached array.
  The layout (nodes per row) and the orientation are runtime settings, stored in
  NVS. The same master binary works on any hardware.
- Slaves only know their own address, never the total node count.
  One software/slave supports every PCB with the same pinout. If the pinout
  changes, tag the last commit that supports the old boards.
- Scope: clock and simple widgets. Never mention GIFs.

## Architecture docs (software/master, software/slave READMEs)
- Goal: a mental model readable in about 5 minutes, not a spec.
  Readability over completeness.
- Sections: Overview (with block diagram), File map, Data flow, Build and flash.
  States and timing only when there is something to say.
- Module level only. Function-level docs go in header comments.
- Diagrams: Mermaid, at most block, state and timeline.
- No decision log. Give a reason only where it stops someone from "fixing" it wrongly.
- An architecture change updates the README in the same commit.

## Code
- One .h/.cpp pair per own module. The header is the interface.
  Exceptions: config headers (LGFX_Config.hpp, pin definitions) and shared/protocol.h.
- Every module is a namespace, protocol.h is `namespace protocol`. Where the origin
  of a name is not clear at first glance, write it out: `protocol::parseAddrFrame()`,
  `mailbox::setAddress()`.
- The user co-authors the code to understand it. One module at a time: Claude writes
  it, walks the user through it in simple terms, and waits for feedback before the
  next module. Larger modules go one function at a time.

## Tests (tests/)
- Minimal test projects: one behaviour, envs `pico` (USB) and `pico_swd` (CMSIS-DAP).
- No extra modes or configurability nobody asked for. Offer them instead of adding them.
- No serial output when the test runs without a monitor.

## Where docs go
- System power (PSU, rows, wiring, brightness): pcb/power.md. pcb/README.md only has the results.
- Power path and backlight on one board: that board's README (pcb/<board>/README.md).
- Bus connector pinout, shared by all boards: pcb/README.md.
- Test results and key measurements: tests/README.md, kept to one page. The full log up to
  phase 5.2b is under the tag `test-log`.
- Reasons and lessons learned: docs/design-notes.md, in the user's words.
- Ideas for the next PCB revision: the current board's README, "Known issues".
