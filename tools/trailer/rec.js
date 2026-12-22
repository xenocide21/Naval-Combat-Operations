"use strict";
// node rec.js <rom> <elf> <shot.js> <out-base>
// Runs the N64 core, lets the shot script drive pad/camera through RAM, records
// frames (raw RGBA -> ffmpeg, lossless) and game audio (s16 stereo -> wav).
const fs = require("fs"), path = require("path"), cp = require("child_process");
const CORE = process.env.NETCART_CORE || (process.env.NETCART || "../n64-netcart") + "/reference-emulator/dist/n64.js";
const [romPath, elfPath, shotPath, outBase] = process.argv.slice(2);
const NM = cp.execSync(`bash -c '. /etc/profile.d/n64.sh; ls $N64_INST/bin/*-nm | head -1'`).toString().trim();
const SYM = {};
for (const l of cp.execSync(`${NM} ${elfPath}`).toString().split("\n")) { const m = l.split(" "); if (m.length === 3) SYM[m[2]] = parseInt(m[0], 16); }
const B = { A: 0, B: 1, L: 2, START: 3, UP: 4, DOWN: 5, LEFT: 6, RIGHT: 7, CD: 8, CU: 9, CL: 10, CR: 11, Z: 12, R: 13 };
(async () => {
  const M = await require(CORE)({ print: () => {}, printErr: () => {} });
  for (const d of ["/system", "/saves", "/rom"]) try { M.FS.mkdir(d); } catch (e) {}
  M._or_init();
  for (const [k, v] of Object.entries({ "mupen64plus-alt-map": "True", "mupen64plus-astick-deadzone": "0", "mupen64plus-astick-sensitivity": "100", "mupen64plus-pak1": "none" }))
    M._or_set_var(M.stringToNewUTF8(k), M.stringToNewUTF8(v));
  const rom = fs.readFileSync(romPath);
  M.FS.writeFile("/rom/game.z64", rom);
  const p = M.stringToNewUTF8("/rom/game.z64");
  if (M._or_need_fullpath()) M._or_load(p, 0, 0); else { const d = M._malloc(rom.length); M.HEAPU8.set(rom, d); M._or_load(p, d, rom.length); }
  if (M._nc_enable) M._nc_enable(0);
  const dv = () => new DataView(M.HEAPU8.buffer, M._or_ram(), M._or_ram_size());
  const off = (s, i = 0) => { if (!(s in SYM)) throw new Error("no symbol " + s); return ((SYM[s] & 0x7fffff) + i * 4); };
  const f2u = (f) => { const b = new DataView(new ArrayBuffer(4)); b.setFloat32(0, f); return b.getUint32(0); };
  const u2f = (u) => { const b = new DataView(new ArrayBuffer(4)); b.setUint32(0, u); return b.getFloat32(0); };
  const ctl = {
    B, sym: SYM,
    setf: (s, v, i = 0) => dv().setUint32(off(s, i), f2u(v), true),
    seti: (s, v, i = 0) => dv().setUint32(off(s, i), v >>> 0, true),
    getf: (s, i = 0) => u2f(dv().getUint32(off(s, i), true)),
    geti: (s, i = 0) => dv().getUint32(off(s, i), true),
    getfAt: (addr) => u2f(dv().getUint32(addr & 0x7fffff, true)),
    geti8At: (addr) => { const a = addr & 0x7fffff; return M.HEAPU8[M._or_ram() + (a ^ 3)]; },
    cam: (o) => { const k = ["mode", "a", "b", "yaw", "dist", "h", "fov", "lookh", "mix", "world", "ex", "ez"];
      k.forEach((n, i) => { if (n in o) ctl.setf("trailer_cam", o[n], i); }); },
    pad: (mask = 0, ax = 0, ay = 0) => { M._or_set_joy(0, mask >>> 0); M._or_set_analog(0, 0, 0, ax | 0); M._or_set_analog(0, 0, 1, ay | 0); },
    save: () => { const n = M._or_state_size(); const b = M._malloc(n); M._or_state_save(b, n); const out = Buffer.from(M.HEAPU8.subarray(b, b + n)); M._free(b); return out; },
    load: (buf) => { const b = M._malloc(buf.length); M.HEAPU8.set(buf, b); M._or_state_load(b, buf.length); M._free(b); },
    rec: false, log: [],
  };
  const shot = require(path.resolve(shotPath));
  let W = 0, H = 0;
  let ff = null, audio = [], frame = 0, recN = 0;
  const startRec = () => {
    ff = cp.spawn("ffmpeg", ["-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", `${W}x${H}`, "-r", "60", "-i", "-",
      "-c:v", "libx264", "-preset", "fast", "-crf", "6", "-pix_fmt", "yuv444p", outBase + ".mkv"], { stdio: ["pipe", "inherit", "inherit"] });
  };
  if (shot.state && fs.existsSync(shot.state)) { for (let i = 0; i < 2; i++) M._or_run(); ctl.load(fs.readFileSync(shot.state)); }
  const meta = [];
  for (frame = 0; frame < shot.frames; frame++) {
    shot.frame(frame, ctl);
    M._or_run();
    const n = M._or_audio_frames();
    if (ctl.rec) {
      if (!ff) { W = M._or_fb_w(); H = M._or_fb_h(); startRec(); }
      if (n > 0) audio.push(Buffer.from(M.HEAPU8.subarray(M._or_audio(), M._or_audio() + n * 4)));
      const w = M._or_fb_w(), h = M._or_fb_h();
      let px = Buffer.from(M.HEAPU8.subarray(M._or_fb(), M._or_fb() + w * h * 4));
      if (w !== W || h !== H) { if (!globalThis.__w) { console.log("fb", w, h); globalThis.__w = 1; } px = Buffer.alloc(W * H * 4); }
      const ok = ff.stdin.write(px);
      if (!ok) await new Promise((r) => ff.stdin.once("drain", r));
      meta.push(shot.meta ? shot.meta(frame, ctl) : null);
      recN++;
    }
    M._or_audio_clear();
    if (shot.saveAt && frame === shot.saveAt.frame) fs.writeFileSync(shot.saveAt.file, ctl.save());
  }
  if (ff) { ff.stdin.end(); await new Promise((r) => ff.on("close", r)); }
  const pcm = Buffer.concat(audio), sr = M._or_sample_rate() || 44100;
  const hdr = Buffer.alloc(44); hdr.write("RIFF", 0); hdr.writeUInt32LE(36 + pcm.length, 4); hdr.write("WAVEfmt ", 8); hdr.writeUInt32LE(16, 16);
  hdr.writeUInt16LE(1, 20); hdr.writeUInt16LE(2, 22); hdr.writeUInt32LE(sr, 24); hdr.writeUInt32LE(sr * 4, 28); hdr.writeUInt16LE(4, 32); hdr.writeUInt16LE(16, 34);
  hdr.write("data", 36); hdr.writeUInt32LE(pcm.length, 40);
  if (recN) { fs.writeFileSync(outBase + ".wav", Buffer.concat([hdr, pcm])); fs.writeFileSync(outBase + ".json", JSON.stringify({ frames: recN, sr, meta })); }
  console.log(`${outBase}: recorded ${recN} frames, ${(pcm.length / 4 / sr).toFixed(2)} s audio at ${sr} Hz`);
})().catch((e) => { console.error(e); process.exit(1); });
