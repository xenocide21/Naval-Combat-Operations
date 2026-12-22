// Four N64 consoles with NetCarts, in one room, in one process.
//
//   node test-netcart.js <reference core n64.js> <rom> [outdir]
//
// Each console is its own copy of the reference core, with the NetCart bus
// model inside the core (netcart_dev.c) and its own network-side model
// (emu/netcart-esp32.js). The four NetCarts talk only over a simulated
// Wi-Fi room (emu/air.js) with a few ms of delay, jitter and 1% loss.
//
// The consoles are driven through their controllers, like four players:
// console 1 hosts from the menus, consoles 2-4 search, join and press READY,
// everyone picks a ship (A opens Ship Select, A again chooses and confirms), and the host starts the battle.
// Time is emulated time: 60 frames = 1 second.
"use strict";
const fs = require("fs"), path = require("path"), zlib = require("zlib");
const { NetCartESP32, S } = require(require("path").resolve(process.env.NETCART || "../n64-netcart", "emu/netcart-esp32"));
const { Air } = require(require("path").resolve(process.env.NETCART || "../n64-netcart", "emu/air"));

const [corePath, romPath, outArg, elfPath] = process.argv.slice(2);
const cp = require("child_process");
const NM = cp.execSync(`bash -c '. /etc/profile.d/n64.sh; ls $N64_INST/bin/*-nm | head -1'`).toString().trim();
const SYM = {};
for (const l of cp.execSync(`${NM} ${elfPath}`).toString().split("\n")) { const m = l.split(" "); if (m.length === 3) SYM[m[2]] = parseInt(m[0], 16); }
const BATTLE_N = +(process.env.BATTLE_N || 2400);
let battleAt = -1;
const OUT = outArg || "shots-netcart";
fs.mkdirSync(OUT, { recursive: true });
const FRAME_MS = 1000 / 60;
let clock = 0;
globalThis.fnow = 0;

const air = new Air({ delay: () => 3, jitter: () => 4, loss: () => 0.01, rssi: () => -48 });

// controller bits (RetroPad -> N64): A = B bit, B = Y bit
const BTN = { R: 1 << 11, A: 1 << 0, B: 1 << 1, START: 1 << 3, UP: 1 << 4, DOWN: 1 << 5, LEFT: 1 << 6, RIGHT: 1 << 7 };

function png(file, w, h, rgba) {
  const raw = Buffer.alloc(h * (1 + w * 3));
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) for (let c = 0; c < 3; c++) raw[y * (1 + w * 3) + 1 + x * 3 + c] = rgba[(y * w + x) * 4 + c];
  const crcT = []; for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; crcT[n] = c >>> 0; }
  const crc = (b) => { let c = 0xffffffff; for (const x of b) c = crcT[(c ^ x) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; };
  const chunk = (t, d) => { const l = Buffer.alloc(4); l.writeUInt32BE(d.length); const td = Buffer.concat([Buffer.from(t), d]); const c = Buffer.alloc(4); c.writeUInt32BE(crc(td)); return Buffer.concat([l, td, c]); };
  const ih = Buffer.alloc(13); ih.writeUInt32BE(w, 0); ih.writeUInt32BE(h, 4); ih[8] = 8; ih[9] = 2;
  fs.writeFileSync(file, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ih), chunk("IDAT", zlib.deflateSync(raw)), chunk("IEND", Buffer.alloc(0))]));
}


// type a captain's name on the name grid (13 x 3), then START saves it
const GRID = ["ABCDEFGHIJKLM", "NOPQRSTUVWXYZ", "0123456789 .-"];
function typeName(name) {
  const out = []; let cx = 0, cy = 0;
  for (const ch of name) {
    const ty = GRID.findIndex((r) => r.includes(ch)), tx = GRID[ty].indexOf(ch);
    while (cy !== ty) { const dn = (ty - cy + 3) % 3; if (dn <= 1) { out.push(["press", BTN.DOWN]); cy = (cy + 1) % 3; } else { out.push(["press", BTN.UP]); cy = (cy + 2) % 3; } }
    const r = (tx - cx + 13) % 13;
    if (r <= 6) for (let i = 0; i < r; i++) out.push(["press", BTN.RIGHT]); else for (let i = 0; i < 13 - r; i++) out.push(["press", BTN.LEFT]);
    cx = tx; out.push(["press", BTN.A]);
  }
  out.push(["press", BTN.START]);
  return out;
}
const NAMES = ["ABEL", "BECK", "CADE", "DALE"];

function log(ci, msg) { console.log(`[${(clock / 1000).toFixed(2).padStart(6)}s] console ${ci + 1}: ${msg}`); }

async function bootConsole(ci) {
  delete require.cache[require.resolve(path.resolve(corePath))];
  const M = await require(path.resolve(corePath))({ print: () => {}, printErr: () => {} });
  for (const d of ["/system", "/saves", "/rom"]) try { M.FS.mkdir(d); } catch (e) {}
  const rom = fs.readFileSync(romPath);
  M.FS.writeFile("/rom/game.z64", rom);
  M._or_init();
  const p = M.stringToNewUTF8("/rom/game.z64");
  let ok;
  if (M._or_need_fullpath()) ok = M._or_load(p, 0, 0);
  else { const d = M._malloc(rom.length); M.HEAPU8.set(rom, d); ok = M._or_load(p, d, rom.length); }
  if (!ok) throw new Error("core refused the ROM");
  const mac = Uint8Array.from([0x24, 0x6f, 0x28, 0x10 + ci, 0xa0 + ci * 7, 0x3c + ci * 13]);
  const esp = new NetCartESP32({ Module: M, medium: air, mac, log: (m) => log(ci, "netcart: " + m) });
  esp.attach();
  return { ci, M, esp, script: [], hold: 0, mask: 0 };
}

function shot(c, tag) { return;
  const M = c.M, w = M._or_fb_w(), h = M._or_fb_h();
  if (!w || !h) return;
  png(path.join(OUT, `${tag}-c${c.ci + 1}.png`), w, h, M.HEAPU8.subarray(M._or_fb(), M._or_fb() + w * h * 4));
}

// Script steps: ["wait", frames] | ["press", BTN] | ["until", fn, label] | ["shot", tag] | ["say", text]
function step(c, frame) {
  if (c.hold > 0) { if (--c.hold === 0) { c.M._or_set_joy(0, 0); c.wait = 22; } return; }
  if (c.wait > 0) { c.wait--; return; }
  const s = c.script[0];
  if (!s) return;
  switch (s[0]) {
  case "wait": c.wait = s[1]; c.script.shift(); break;
  case "press": c.M._or_set_joy(0, s[1]); c.hold = 8; c.script.shift(); break;
  case "until":
    if (s[1](c)) { c.script.shift(); if (s[2]) log(c.ci, s[2]); }
    else if (frame - (s.since ??= frame) > 1800) throw new Error(`console ${c.ci + 1} stuck waiting: ${s[2]}`);
    break;
  case "shot": c.shots.push(s[1]); c.script.shift(); break;
  case "say": log(c.ci, s[1]); c.script.shift(); break;
  }
}

(async () => {
  const consoles = [];
  for (let i = 0; i < 4; i++) consoles.push(await bootConsole(i));
  for (const c of consoles) c.shots = [];
  const everyone = () => consoles.every((c) => c.esp.state === S.GAME);
  const all4Ready = () => { const r = consoles[0].esp.roster; return r.filter((x) => x && x.present).length === 4 && r.every((x) => x && x.ready); };

  // console 1: NETCART > HOST A GAME, wait for 3 ready players, START, pick, confirm, START
  consoles[0].script = [
    ["wait", 200], ["press", BTN.B], ["wait", 40], ["press", BTN.DOWN], ["press", BTN.DOWN], ["press", BTN.DOWN], ["press", BTN.A],
    ["press", BTN.A], ["press", BTN.A], ...typeName(NAMES[0]), ["wait", 30], ["press", BTN.A],
    ["until", (c) => c.esp.state === S.HOSTING, "is hosting"],
    ["until", all4Ready, "sees 4 players, all ready"], ["wait", 20], ["shot", "4-lobby-ready"],
    ["press", BTN.START],
    ["until", everyone, "lobby started: battle setup"], ["wait", 60],
    ["press", BTN.A], ["wait", 60], ["press", BTN.A],
    ["wait", 150], ["press", BTN.START], ["say", "starts the battle"], ["until", () => { battleAt = fnow; return true; }],
    ["wait", BATTLE_N], ["say", "end of capture"],
  ];
  // consoles 2-4: NETCART > JOIN A GAME, join the first lobby, READY, pick, confirm
  for (const c of consoles.slice(1)) {
    c.script = [
      ["wait", 200 + c.ci * 30], ["press", BTN.B], ["wait", 40], ["press", BTN.DOWN], ["press", BTN.DOWN], ["press", BTN.DOWN], ["press", BTN.A],
      ["press", BTN.A], ["press", BTN.A], ...typeName(NAMES[c.ci]), ["wait", 30], ["press", BTN.DOWN], ["press", BTN.A],
      ["until", (c) => c.esp.lobbies.length > 0 && !c.esp.cmd, "found a game"], ["wait", 10],
      ...(c.ci === 1 ? [["shot", "3-join-list"]] : []),
      ["press", BTN.A],
      ["until", (c) => c.esp.state === S.LOBBY, "joined"], ["wait", 30], ["shot", "x-lobby-guest"], ["press", BTN.A],
      ["until", everyone, "lobby started: battle setup"], ["wait", 40 + c.ci * 10],
      ["press", BTN.A], ["wait", 40], ...(c.ci === 1 ? [["press", BTN.RIGHT], ["wait", 30]] : []), ["press", BTN.A],     // A opens ship select, A again chooses
    ];
  }

  const t0 = Date.now();
  let f = 0;
  const REC0 = +(process.env.REC0 || 180);
  for (const c of consoles) {
    c.ff = cp.spawn("ffmpeg", ["-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgba", "-s", "640x240", "-r", "60", "-i", "-",
      "-c:v", "libx264", "-preset", "fast", "-crf", "8", "-pix_fmt", "yuv444p", path.join(OUT, `c${c.ci + 1}.mkv`)], { stdio: ["pipe", "inherit", "inherit"] });
    c.audio = [];
  }
  const blank = Buffer.alloc(640 * 240 * 4);
  const marks = [];
  while (consoles.some((c) => c.script.length)) {
    for (const c of consoles) {
      step(c, f);
      if (f === 1000) {     /* trailer build: the fleets start DIST_KM apart */
        const dv = new DataView(c.M.HEAPU8.buffer, c.M._or_ram(), c.M._or_ram_size());
        const b = new DataView(new ArrayBuffer(4)); b.setFloat32(0, +(process.env.DIST_KM || 12));
        dv.setUint32(SYM.trailer_dist_km & 0x7fffff, b.getUint32(0), true);
      }
      if (battleAt >= 0 && f === battleAt + 30) {     /* the demo player drives every console's ship */
        const dv = new DataView(c.M.HEAPU8.buffer, c.M._or_ram(), c.M._or_ram_size());
        dv.setUint32(SYM.trailer_demo & 0x7fffff, 1, true);
      }
      c.M._or_run();
      if (f >= REC0) {
        const w = c.M._or_fb_w(), h = c.M._or_fb_h();
        const px = (w === 640 && h === 240) ? Buffer.from(c.M.HEAPU8.subarray(c.M._or_fb(), c.M._or_fb() + w * h * 4)) : blank;
        if (!c.ff.stdin.write(px)) await new Promise((r) => c.ff.stdin.once("drain", r));
        const n = c.M._or_audio_frames();
        if (n > 0) c.audio.push(Buffer.from(c.M.HEAPU8.subarray(c.M._or_audio(), c.M._or_audio() + n * 4)));
      }
      c.M._or_audio_clear();
      c.esp.tick(clock);
      for (const tag of c.shots.splice(0)) {
        if (/^[123x]-/.test(tag)) shot(c, tag);
        else for (const d of consoles) shot(d, tag);
      }
    }
    globalThis.fnow = f + 1;
    clock += FRAME_MS;
    air.deliver(clock);
    f++;
    if (f % 300 === 0) console.log(`frame ${f} (${((Date.now() - t0) / 1000).toFixed(0)}s wall)  states ${consoles.map((c) => c.esp.state).join(",")}  air ${air.stats.sent} sent, ${air.stats.lost} lost`);
  }
  for (const c of consoles) {
    c.ff.stdin.end(); await new Promise((r) => c.ff.on("close", r));
    const pcm = Buffer.concat(c.audio), sr = 44100;
    const hdr = Buffer.alloc(44); hdr.write("RIFF", 0); hdr.writeUInt32LE(36 + pcm.length, 4); hdr.write("WAVEfmt ", 8); hdr.writeUInt32LE(16, 16);
    hdr.writeUInt16LE(1, 20); hdr.writeUInt16LE(2, 22); hdr.writeUInt32LE(sr, 24); hdr.writeUInt32LE(sr * 4, 28); hdr.writeUInt16LE(4, 32); hdr.writeUInt16LE(16, 34);
    hdr.write("data", 36); hdr.writeUInt32LE(pcm.length, 40);
    fs.writeFileSync(path.join(OUT, `c${c.ci + 1}.wav`), Buffer.concat([hdr, pcm]));
  }
  fs.writeFileSync(path.join(OUT, "marks.json"), JSON.stringify({ REC0, battleAt, frames: f }));
  const peers = consoles.map((c) => c.M._nc_get(11) >>> 12 & 15);
  console.log(`done at frame ${f}: session peers ${peers.map((p) => p.toString(2).padStart(4, "0")).join(" ")}; air carried ${air.stats.sent} datagrams, ${(air.stats.bytes / 1024).toFixed(0)} KB, ${air.stats.lost} lost`);
})().catch((e) => { console.error(e); process.exit(1); });
