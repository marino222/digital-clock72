// What the hands show and how they get there. No drawing in here, so the
// same tables and rules can move to the master firmware (clock_engine).
//
// Angles in degrees, clockwise, 0 = up. Grid: 8 columns x 3 rows, x from the
// left, y from the top. Each digit is 2 columns wide.

export const COLUMNS = 8, ROWS = 3;

const REST = [225, 225];   // both hands of a dial that is not part of the digit

// Per digit: 6 dials [hand 1, hand 2], row by row
const DIGITS = [
  [[90, 180], [270, 180], [0, 180], [0, 180], [0, 90], [0, 270]],       // 0
  [REST, [180, 180], REST, [0, 180], REST, [0, 0]],                     // 1
  [[90, 90], [270, 180], [90, 180], [270, 0], [0, 90], [270, 270]],     // 2
  [[90, 90], [270, 180], [90, 90], [0, 180], [90, 90], [0, 270]],       // 3
  [[180, 180], [180, 180], [0, 90], [0, 180], REST, [0, 0]],            // 4
  [[90, 180], [270, 270], [0, 90], [270, 180], [90, 90], [0, 270]],     // 5
  [[90, 180], [270, 270], [0, 180], [270, 180], [0, 90], [0, 270]],     // 6
  [[90, 90], [270, 180], REST, [0, 180], REST, [0, 0]],                 // 7
  [[90, 180], [270, 180], [90, 180], [270, 180], [0, 90], [0, 270]],    // 8
  [[90, 180], [270, 180], [0, 90], [0, 180], [90, 90], [0, 270]],       // 9
];

// All 24 dials for a time. Index = y * COLUMNS + x
export function anglesForTime(hours, minutes) {
  const digits = [Math.floor(hours / 10), hours % 10, Math.floor(minutes / 10), minutes % 10];
  const dials = [];
  for (let y = 0; y < ROWS; y++)
    for (let x = 0; x < COLUMNS; x++)
      dials.push(DIGITS[digits[x >> 1]][y * 2 + (x & 1)]);
  return dials;
}

export const easeInOut = t => t * t * t * (t * (6 * t - 15) + 10);
const turn = degrees => ((degrees % 360) + 360) % 360;

// Turns all hands from where they are to a target. Hand 1 turns clockwise,
// hand 2 counterclockwise. A hand that is already there stays still, unless
// extra full turns are asked for.
export class Hands {
  constructor() {
    this.now = Array.from({ length: COLUMNS * ROWS }, () => [...REST]);
    this.from = this.to = this.now;
    this.start = this.duration = 0;
    this.moving = false;
  }

  moveTo(target, start, duration, turns = 0) {
    this.from = this.now.map(d => [...d]);
    this.to = target.map(([a, b], i) => [
      this.from[i][0] + turn(a - this.from[i][0]) + 360 * turns,
      this.from[i][1] - turn(this.from[i][1] - b) - 360 * turns,
    ]);
    this.start = start;
    this.duration = duration;
    this.moving = true;
  }

  // Returns true while the hands move
  step(time) {
    if (!this.moving) return false;
    const t = this.duration > 0 ? Math.min(1, Math.max(0, (time - this.start) / this.duration)) : 1;
    const k = easeInOut(t);
    this.now = this.from.map((d, i) => d.map((a, h) => a + (this.to[i][h] - a) * k));
    if (t === 1) { this.now = this.to.map(d => d.map(turn)); this.moving = false; }
    return true;
  }
}
