// Stills: like s_cam.js (boot -> battle, camera script), but records only the
// frames in SNAPS (absolute frame numbers); the recording's frames are then
// extracted as PNGs. SNAPS='[600,900]' or SNAPS='every:300:3900:60'.
const base = require("./s_cam.js");
const spec = process.env.SNAPS || "[]";
let snaps;
if (spec.startsWith("every:")) { const [a, b, s] = spec.slice(6).split(":").map(Number); snaps = []; for (let f = a; f <= b; f += s) snaps.push(f); }
else snaps = JSON.parse(spec);
const set = new Set(snaps), last = Math.max(...snaps);
module.exports = {
  frames: last + 1,
  frame(f, c) { base.frame(f, c); c.rec = set.has(f); },
};
