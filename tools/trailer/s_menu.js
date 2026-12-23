// Menu stills: presses buttons on a schedule and records the frames in SNAPS.
// PRESS='[[frame,"A"],[frame,"START"],...]' (each held 6 frames); STICK='[[frame,x,y,len]]'
const press = JSON.parse(process.env.PRESS || "[]"), stick = JSON.parse(process.env.STICK || "[]");
const spec = process.env.SNAPS || "[]";
let snaps;
if (spec.startsWith("every:")) { const [a, b, s] = spec.slice(6).split(":").map(Number); snaps = []; for (let f = a; f <= b; f += s) snaps.push(f); }
else snaps = JSON.parse(spec);
const set = new Set(snaps), last = Math.max(...snaps);
module.exports = {
  frames: last + 1,
  frame(f, c) {
    let mask = 0, ax = 0, ay = 0;
    for (const [at, b] of press) if (f >= at && f < at + 6) for (const k of b.split("+")) mask |= 1 << c.B[k];
    for (const [at, x, y, n] of stick) if (f >= at && f < at + (n || 6)) { ax = x; ay = y; }
    c.pad(mask, ax, ay);
    c.rec = set.has(f);
  },
};
