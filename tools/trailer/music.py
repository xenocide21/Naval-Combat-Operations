#!/usr/bin/env python3
"""Original trailer score for Naval Combat Operations (120 BPM, D minor, 88 s).
Built from the game's own synth instruments (tools/gen_audio.py) and the opening
motif of its menu theme, so the trailer sounds like the game."""
import sys, os, wave
import numpy as np
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import gen_audio as G
SR = 44100
G.SR = SR
rng = np.random.default_rng(7)
BPM = 120; BEAT = 60 / BPM; BAR = 4 * BEAT
TOTAL = 88.0
buf = np.zeros((int((TOTAL + 4) * SR), 2))

def put(x, at, pan=0.0, vol=1.0):
    i = int(at * SR)
    if i >= len(buf): return
    x = x[: len(buf) - i] * vol
    l, r = np.cos((pan + 1) * np.pi / 4), np.sin((pan + 1) * np.pi / 4)
    buf[i:i + len(x), 0] += x * l * 1.4142 / 2 * 2
    buf[i:i + len(x), 1] += x * r * 1.4142 / 2 * 2

hz = G.hz
t_axis = G.t_axis

def saw(f, dur, detune=0.0):
    t = t_axis(dur)
    out = np.zeros_like(t)
    for d in (-detune, 0, detune):
        ph = (f * (1 + d) * t) % 1.0
        out += 2 * ph - 1
    return out / 3

def strings_ost(f, dur, vel=1.0):
    """low string ostinato note: short, bowed attack"""
    t = t_axis(dur + 0.05)
    s = G.lowpass(saw(f, dur + 0.05, 0.004), 900)
    env = np.minimum(t / 0.008, 1) * np.exp(-t / (dur * 0.9))
    return s * env * vel * 0.35

def pad(freqs, dur, vel=1.0, fc=1400):
    t = t_axis(dur)
    s = sum(saw(f, dur, 0.006) for f in freqs) / len(freqs)
    s = G.lowpass(s, fc)
    env = np.minimum(t / 1.2, 1) * np.minimum((dur - t) / 1.0, 1).clip(0, 1)
    return s * env * vel * 0.4

def taiko(vel=1.0, f=70, dur=1.4):
    t = t_axis(dur)
    s = G.sweep_sine(dur, f * 2.2, f, 0.08) * np.exp(-t / 0.35)
    s += G.lowpass(G.noise(dur), 900) * np.exp(-t / 0.03) * 0.8
    return G.soft(s * vel * 0.9, 1.3)

def tom(vel=1.0, f=110):
    return taiko(vel * 0.6, f, 0.6)

def boom(vel=1.0, dur=4.0):
    """trailer hit: sub drop + noise burst + long tail"""
    t = t_axis(dur)
    s = G.sweep_sine(dur, 90, 28, 0.3) * np.exp(-t / 1.1) * 1.0
    s += G.lowpass(G.noise(dur), 2500) * np.exp(-t / 0.12) * 0.9
    s += G.lowpass(G.noise(dur), 400) * np.exp(-t / 0.9) * 0.5
    return G.soft(s * vel, 1.5) * 0.9

def riser(dur, vel=1.0):
    t = t_axis(dur)
    n = G.noise(dur)
    out = np.zeros_like(t)
    seg = int(0.05 * SR)
    for i in range(0, len(t), seg):          # sweep a band upward
        k = i / len(t)
        lo = 200 + 5000 * k ** 2
        out[i:i + seg] = G.bandpass(n[i:i + seg + 200], lo, lo * 1.8)[: len(out[i:i + seg])] if i + seg < len(t) else 0
    tone = G.sweep_sine(dur, 110, 880, 2.0) * 0.25
    return (out * 0.8 + tone) * (t / dur) ** 2 * vel * 0.6

def reverse_swell(dur, vel=1.0):
    t = t_axis(dur)
    return G.highpass(G.noise(dur), 1500) * (t / dur) ** 3 * vel * 0.35

def ping(f=1650, vel=1.0):
    t = t_axis(1.5)
    return np.sin(2 * np.pi * f * t) * np.exp(-t / 0.35) * vel * 0.12

def drone(dur):
    t = t_axis(dur)
    s = saw(hz("D1"), dur, 0.003) + 0.6 * saw(hz("A1"), dur, 0.003)
    s = G.lowpass(s, 220) * (0.7 + 0.3 * np.sin(2 * np.pi * 0.11 * t))
    env = np.minimum(t / 3.0, 1)
    return s * env * 0.5

# ------------------------------------------------------------------ the score
# HOOK: 0-8 s
put(drone(9.5), 0.0, vol=0.9)
for k, at in enumerate([0.6, 2.6, 4.6, 6.6]):
    put(ping(1650, 0.9 - 0.1 * k), at, pan=0.3)
put(taiko(0.35, 45, 2.0), 3.0); put(taiko(0.45, 45, 2.0), 5.0)
put(reverse_swell(2.0, 1.0), 6.0)
put(riser(1.9, 0.8), 6.1)
put(boom(1.2), 8.0)

# MONTAGE: bars 4-12 (8-24 s): D minor ostinato, taiko pattern, brass stabs
PROG = ["D", "D", "Bb", "C", "D", "D", "Bb", "A"]
ROOT2 = {"D": "D2", "Bb": "Bb1", "C": "C2", "A": "A1", "F": "F2", "G": "G1"}
CH = {"D": ["D3", "F3", "A3"], "Bb": ["D3", "F3", "Bb3"], "C": ["C3", "E3", "G3"], "A": ["C#3", "E3", "A3"],
      "F": ["C3", "F3", "A3"], "G": ["D3", "G3", "Bb3"]}

def ostinato_bar(b, chord, vel=1.0, pat=(1, .55, .7, .55, .9, .55, .7, .55, 1, .55, .7, .55, .9, .55, .7, .55)):
    at0 = b * BAR
    r = hz(ROOT2[chord]) * 2
    for k, v in enumerate(pat):
        f = r if k % 4 != 2 else r * 1.5
        put(strings_ost(f, BEAT / 4 * 0.9, v * vel), at0 + k * BEAT / 4, pan=-0.2)
        put(strings_ost(f / 2, BEAT / 4 * 0.9, v * vel * 0.7), at0 + k * BEAT / 4, pan=0.2)

def drums_bar(b, vel=1.0, fill=False):
    at0 = b * BAR
    put(taiko(vel, 60), at0); put(taiko(vel * 0.6, 60), at0 + 1.5 * BEAT)
    put(taiko(vel * 0.85, 60), at0 + 2 * BEAT); put(tom(vel * 0.6, 130), at0 + 3 * BEAT); put(tom(vel * 0.5, 110), at0 + 3.5 * BEAT)
    for k in range(4):
        put(G.snare(0.35 * vel) , at0 + (k + 0.5) * BEAT, pan=0.15)
    if fill:
        for k in range(8):
            put(tom(vel * (0.4 + 0.08 * k), 160 - 8 * k), at0 + 2 * BEAT + k * BEAT / 4)

def brass_chord(chord, at, dur, vel=1.0):
    for n in CH[chord]:
        put(G.brass(hz(n), dur, vel), at, pan=0.0)
        put(G.brass(hz(n) * 2, dur, vel * 0.5), at, pan=0.1)
    put(G.brass(hz(ROOT2[chord]), dur, vel * 0.8), at)

for i, b in enumerate(range(4, 12)):
    ch = PROG[i]
    ostinato_bar(b, ch, 0.9 + 0.1 * (i / 7))
    drums_bar(b, 0.8 + 0.2 * (i / 7), fill=(i == 7))
    put(pad([hz(n) for n in CH[ch]], BAR + 0.3, 0.6), b * BAR)
    brass_chord(ch, b * BAR, BEAT * 0.6, 0.9)
    if i % 2 == 1: brass_chord(ch, b * BAR + 2.5 * BEAT, BEAT * 0.4, 0.7)
put(G.crash(1.0, 3.0), 8.0); put(G.crash(0.8, 3.0), 16.0)
put(riser(1.0, 0.6), 23.0)

# DEMO: bars 12-22 (24-44 s): pulled back, pulse and pad, light percussion
DEMO_PROG = ["D", "Bb", "F", "C", "D", "Bb", "G", "A", "D", "A"]
for i, b in enumerate(range(12, 22)):
    ch = DEMO_PROG[i]
    put(pad([hz(n) for n in CH[ch]], BAR + 0.4, 0.55, 1100), b * BAR)
    r = hz(ROOT2[ch]) * 2
    for k in range(8):
        put(strings_ost(r, BEAT / 2 * 0.6, 0.45 if k % 2 else 0.6), b * BAR + k * BEAT / 2)
    put(taiko(0.35, 55), b * BAR)
    if i % 2 == 1: put(taiko(0.25, 55), b * BAR + 2 * BEAT)
    put(ping(1650, 0.35), b * BAR + 3 * BEAT, pan=0.4)
put(riser(2.0, 0.7), 42.0)

# MULTIPLAYER: bars 22-31 (44-62 s): the build; ostinato returns, the theme's motif in brass
MP_PROG = ["D", "C", "Bb", "A", "D", "C", "Bb", "A", "A"]
MOTIF = [("D4", 1), ("A4", 1.5), ("G4", .5), ("F4", 1), ("E4", 1), ("F4", .5), ("G4", .5), ("A4", 2)]   # menu theme bars 1-2
for i, b in enumerate(range(22, 31)):
    ch = MP_PROG[i]
    ostinato_bar(b, ch, 0.8 + 0.25 * i / 8)
    drums_bar(b, 0.7 + 0.3 * i / 8, fill=(i == 8))
    put(pad([hz(n) for n in CH[ch]], BAR + 0.3, 0.6), b * BAR)
def play_motif(at, vel=1.0, octave=1.0):
    beat = 0.0
    for note, d in MOTIF:
        put(G.brass(hz(note) * octave, d * BEAT * 0.92, vel), at + beat * BEAT, pan=-0.1)
        put(G.brass(hz(note) * octave / 2, d * BEAT * 0.92, vel * 0.45), at + beat * BEAT, pan=0.1)
        beat += d
play_motif(24 * BAR, 0.9); play_motif(28 * BAR, 1.0)
put(G.crash(1.0, 3.0), 22 * BAR); put(G.crash(1.0, 3.0), 26 * BAR)
put(riser(2.0, 0.9), 30 * BAR)

# FINALE: bars 31-39 (62-78 s): everything, double-time drums, motif an octave up
FIN = ["D", "Bb", "C", "A", "D", "Bb", "G", "A"]
for i, b in enumerate(range(31, 39)):
    ch = FIN[i]
    ostinato_bar(b, ch, 1.1)
    drums_bar(b, 1.05, fill=(i in (3, 7)))
    for k in range(8): put(tom(0.35, 150), b * BAR + (k + 0.5) * BEAT / 2, pan=-0.3)
    put(pad([hz(n) for n in CH[ch]], BAR + 0.3, 0.75, 2000), b * BAR)
    brass_chord(ch, b * BAR, BEAT * 1.6, 0.9)
    put(G.timpani(hz(ROOT2[ch]), 1.0), b * BAR)
play_motif(31 * BAR, 1.1, 2.0); play_motif(35 * BAR, 1.15, 2.0)
for b in (31, 33, 35, 37): put(G.crash(1.1, 3.0), b * BAR)
put(boom(1.2), 31 * BAR)
put(reverse_swell(1.5, 1.2), 39 * BAR - 1.5)
# the last bar of the finale stops dead for a beat before the title
# TITLE: bars 39-44 (78-88 s): timpani roll, the motif slow and broad, final boom
T0 = 39 * BAR + 0.5
put(boom(1.5, 6.0), T0)
for k in range(24):
    put(G.timpani(hz("D2"), 0.25 + 0.5 * k / 24, 0.5), T0 + 0.2 + k * 0.12)
beat = 0.0
for note, d in MOTIF[:4]:
    put(G.brass(hz(note), d * BEAT * 1.4, 1.0), T0 + 1.0 + beat * BEAT * 1.5)
    put(G.brass(hz(note) / 2, d * BEAT * 1.4, 0.5), T0 + 1.0 + beat * BEAT * 1.5)
    beat += d
put(pad([hz("D3"), hz("F3"), hz("A3"), hz("D4")], 7.5, 0.9, 1800), T0)
brass_chord("D", T0 + 5.4, 2.6, 1.1)
put(boom(1.4, 4.0), T0 + 5.4)
put(G.crash(1.2, 4.0), T0 + 5.4)

# mute the beat of silence before the title, then master: hall, glue, limit
cut0, cut1 = int((39 * BAR - 0.02) * SR), int(T0 * SR)
buf[cut0:cut1] *= np.linspace(1, 0, cut1 - cut0)[:, None] ** 8 if False else 0.0
n = len(buf)
ir_t = t_axis(2.2)
ir = rng.standard_normal(len(ir_t)) * np.exp(-ir_t / 0.5)
ir = G.lowpass(ir, 5000); ir[0] = 0
ir = ir / np.sqrt(np.sum(ir ** 2)) * 0.28
wet = np.stack([np.fft.irfft(np.fft.rfft(buf[:, c], 2 * n) * np.fft.rfft(ir, 2 * n), 2 * n)[:n] for c in (0, 1)], 1)
wet[cut0:cut1] *= 0.15
out = buf + wet
out = np.tanh(out / np.max(np.abs(out)) * 1.6) / np.tanh(1.6) * 0.92
out = out[: int(TOTAL * SR)]
out[-int(1.5 * SR):] *= np.linspace(1, 0, int(1.5 * SR))[:, None]
pcm = (out * 32767).astype(np.int16)
with wave.open(os.path.join(os.getcwd(), "audio", "score.wav"), "wb") as w:
    w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes(pcm.tobytes())
print("score.wav", len(out) / SR, "s")
