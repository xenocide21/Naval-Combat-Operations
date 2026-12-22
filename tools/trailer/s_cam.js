// boot -> battle (KGV vs Bismarck at DIST km), then record from frame R0 for N frames with camera script CAM
const DIST = +(process.env.DIST || 16), R0 = +(process.env.R0 || 300), N = +(process.env.N || 600);
const CAMS = JSON.parse(process.env.CAM || "[]"), HUD = +(process.env.HUD || 0);
const TS = JSON.parse(process.env.TS || "[]");   // [[frame, scale]]
const FIRE = JSON.parse(process.env.FIRE || "[]"); // [[frame, presses]]
const LOGR = [];
const ORBIT = +(process.env.ORBIT || 0), DOLLY = +(process.env.DOLLY || 0);
let BASE = null;
function logrow(f, c) {
  const n = c.getf("trailer_info", 0) | 0, row = [f, n, c.getf("trailer_info", 1) | 0];
  for (let i = 0; i < Math.min(n, 6); i++) for (let k = 0; k < 8; k++) row.push(+c.getf("trailer_info", 2 + i * 8 + k).toFixed(3));
  LOGR.push(JSON.stringify(row));
}
module.exports = {
  frames: R0 + N,
  frame(f, c) {
    if (f < 60) { c.rec = false; return; }               /* the boot loader is still copying the game into RAM */
    if (f < 260) { c.setf("trailer_dist_km", DIST); c.seti("trailer_fleet", +(process.env.FLEET || 1)); }
    for (const [at, n] of FIRE) if (at === f) c.seti("trailer_fire", n);   // absolute frames
    if (process.env.LOG && f >= 260) logrow(f, c);
    if (process.env.LOG && f === R0 + N - 1) require("fs").writeFileSync(process.env.LOG, LOGR.join("\n"));
    c.seti("trailer_hud", f >= R0 ? HUD : 0);
    for (const [at, o] of CAMS) if (at + R0 === f) { c.cam(o); BASE = o; }
    if (ORBIT && BASE && f >= R0) c.cam({ yaw: BASE.yaw + ORBIT * (f - R0) / 60 });
    if (DOLLY && BASE && f >= R0) c.cam({ dist: BASE.dist + DOLLY * (f - R0) / 60 });
    for (const [at, s] of TS) if (at + R0 === f) c.setf("trailer_tscale", s);
    c.rec = f >= R0 && !process.env.NOREC;
  },
  meta(f, c) { const p = c.geti("trailer_pad", 0); c.seti("trailer_pad", 0, 0); return [p, c.geti("trailer_pad", 1), c.geti("trailer_pad", 2), c.geti("trailer_pad", 3)]; },
};
