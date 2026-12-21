// Runs a SIMCHECK ROM in the NetCart reference emulator (no controller input)
// and prints the game's "SIM" log lines. Build two ROMs, run both, and diff:
// identical output means the simulation is unchanged.
//
//   make AUTOTEST=1 SIMCHECK=1 BUILD_DIR=build_sim ROMNAME=naval_sim
//   node tools/simcheck.js <reference core n64.js> naval_sim.z64 [frames] [shot.png]
"use strict";
const fs = require("fs"), path = require("path"), zlib = require("zlib");
const [corePath, romPath, framesArg, shotPath] = process.argv.slice(2);
const FRAMES = parseInt(framesArg || "3600", 10);

function png(file, w, h, rgba) {
  const raw = Buffer.alloc(h * (1 + w * 3));
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) for (let c = 0; c < 3; c++) raw[y * (1 + w * 3) + 1 + x * 3 + c] = rgba[(y * w + x) * 4 + c];
  const crcT = []; for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; crcT[n] = c >>> 0; }
  const crc = (b) => { let c = 0xffffffff; for (const x of b) c = crcT[(c ^ x) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
  const chunk = (t, d) => { const l = Buffer.alloc(4); l.writeUInt32BE(d.length); const td = Buffer.concat([Buffer.from(t), d]); const c = Buffer.alloc(4); c.writeUInt32BE(crc(td)); return Buffer.concat([l, td, c]); };
  const ih = Buffer.alloc(13); ih.writeUInt32BE(w, 0); ih.writeUInt32BE(h, 4); ih[8] = 8; ih[9] = 2;
  fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ih), chunk("IDAT", zlib.deflateSync(raw)), chunk("IEND", Buffer.alloc(0))]));
}

(async () => {
  const out = (t) => { for (const line of String(t).split("\n")) if (line.includes("SIM ") || line.includes("NCO")) console.log(line.trim()); };
  const M = await require(path.resolve(corePath))({ print: out, printErr: out });
  for (const d of ["/system", "/saves", "/rom"]) try { M.FS.mkdir(d); } catch (e) {}
  const rom = fs.readFileSync(romPath);
  M.FS.writeFile("/rom/game.z64", rom);
  M._or_init();
  const p = M.stringToNewUTF8("/rom/game.z64");
  if (M._or_need_fullpath()) M._or_load(p, 0, 0); else { const d = M._malloc(rom.length); M.HEAPU8.set(rom, d); M._or_load(p, d, rom.length); }
  if (M._nc_enable) M._nc_enable(0);
  for (let i = 0; i < FRAMES; i++) { M._or_run(); M._or_audio_clear(); }
  if (shotPath) { const w = M._or_fb_w(), h = M._or_fb_h(); png(shotPath, w, h, M.HEAPU8.subarray(M._or_fb(), M._or_fb() + w * h * 4)); }
  const ram = M.HEAPU32.subarray(M._or_ram() >> 2, (M._or_ram() + M._or_ram_size()) >> 2);
  let at = -1;
  for (let i = 0; i + 1 < ram.length; i++) if (ram[i] === 0x53494D43 && ram[i + 1] === 0x4845434B) { at = i; break; }
  if (at < 0) { console.error("no SIMCHECK table in RAM: build with SIMCHECK=1"); process.exit(1); }
  const n = ram[at + 2];
  console.log(`SIM secondary rounds fired: ${ram[at + 3]}`);
  for (let k = 0; k < n; k++) {
    const e = at + 4 + k * 4;
    console.log(`SIM t=${k + 1} state=${ram[e]} ships=${ram[e + 1]} shells=${ram[e + 2]} hash=${ram[e + 3].toString(16).padStart(8, "0")}`);
  }
})().catch((e) => { console.error(e); process.exit(1); });
