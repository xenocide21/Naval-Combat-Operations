#!/usr/bin/env python3
"""Generates every sound in Naval Combat Operations, from scratch.

All sounds are synthesised here (noise, oscillators and filters), so they are
original and can be regenerated or tweaked at any time:

    python3 tools/gen_audio.py            # writes assets/audio/*.wav

The build (Makefile) converts the WAVs to the N64's compressed wav64 format.
Needs numpy only.
"""
import os
import wave
import numpy as np

SR = 22050
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "audio")
rng = np.random.default_rng(1941)


# ------------------------------------------------------------------ helpers
def t_axis(dur):
    return np.arange(int(dur * SR)) / SR


def noise(dur):
    return rng.standard_normal(int(dur * SR))


def spectral(x, gain_fn):
    """Filters x by multiplying its spectrum by gain_fn(freq_hz). Circular,
    so a looped sound stays seamless."""
    X = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / SR)
    return np.fft.irfft(X * gain_fn(f), len(x))


def lowpass(x, fc, order=2):
    return spectral(x, lambda f: 1 / np.sqrt(1 + (f / fc) ** (2 * order)))


def highpass(x, fc, order=2):
    return spectral(x, lambda f: 1 / np.sqrt(1 + (fc / np.maximum(f, 1e-3)) ** (2 * order)))


def bandpass(x, lo, hi, order=2):
    return highpass(lowpass(x, hi, order), lo, order)


def env_exp(dur, attack, tau, delay=0.0):
    t = t_axis(dur)
    e = np.where(t < delay, 0.0, 1.0)
    tt = np.maximum(t - delay, 0)
    a = np.minimum(tt / max(attack, 1e-4), 1.0)
    return e * a * np.exp(-tt / tau)


def sweep_sine(dur, f0, f1, curve=1.0):
    t = t_axis(dur)
    u = (t / dur) ** curve
    f = f0 * (f1 / f0) ** u
    return np.sin(2 * np.pi * np.cumsum(f) / SR)


def fade_out(x, secs):
    n = min(len(x), int(secs * SR))
    x = x.copy()
    x[-n:] *= np.linspace(1, 0, n) ** 2
    return x


def norm(x, peak=0.89):
    m = np.max(np.abs(x))
    return x * (peak / m) if m > 0 else x


def soft(x, drive=1.5):
    return np.tanh(x * drive) / np.tanh(drive)


def mix(*parts):
    n = max(len(p) for p in parts)
    out = np.zeros(n)
    for p in parts:
        out[: len(p)] += p
    return out


def write(name, x, rate=SR):
    os.makedirs(OUT, exist_ok=True)
    x = np.clip(x, -1, 1)
    d = (x * 32767 + rng.uniform(-0.5, 0.5, len(x))).round().clip(-32768, 32767).astype("<i2")
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(d.tobytes())
    print(f"  {name}.wav  {len(x) / rate:5.2f} s")


# ------------------------------------------------------------------ guns
def gun(dur, crack, body_fc, body_tau, thump_f, thump_tau, tail_fc, tail_tau, tail_lvl):
    c = highpass(noise(dur), 1800) * env_exp(dur, 0.0005, 0.012) * crack
    body = lowpass(noise(dur), body_fc, 3) * env_exp(dur, 0.003, body_tau)
    thump = sweep_sine(dur, thump_f, thump_f * 0.4, 0.5) * env_exp(dur, 0.002, thump_tau) * 1.4
    tail = lowpass(noise(dur), tail_fc, 3) * env_exp(dur, 0.05, tail_tau, 0.05) * tail_lvl
    return fade_out(norm(soft(norm(mix(c, body, thump, tail)), 2.2)), 0.25)


def gun_far(dur=3.2):
    # a distant heavy gun: no crack, a soft boom, then rolling echoes
    boom = lowpass(noise(dur), 180, 3) * env_exp(dur, 0.04, 0.45)
    roll = lowpass(noise(dur), 120, 3) * env_exp(dur, 0.25, 1.0, 0.15)
    wobble = 0.6 + 0.4 * lowpass(noise(dur), 3, 1) / 0.05
    roll *= np.clip(wobble, 0.2, 1.4)
    thump = sweep_sine(dur, 45, 25) * env_exp(dur, 0.03, 0.35) * 0.8
    return fade_out(norm(mix(boom, roll * 0.7, thump)), 0.6)


# ------------------------------------------------------------------ shells
def whistle(dur=1.7):
    """An incoming heavy shell: a falling, rushing tone that grows louder."""
    n = int(dur * SR)
    t = t_axis(dur)
    u = t / dur
    f = 1500 * (480 / 1500) ** (u ** 1.3)
    # time-varying resonant bandpass (state variable filter) over noise
    x = noise(dur)
    y = np.zeros(n)
    lo = bp = 0.0
    q = 0.12
    for i in range(n):
        g = 2 * np.sin(np.pi * f[i] / SR)
        hi = x[i] - lo - q * bp
        bp += g * hi
        lo += g * bp
        y[i] = bp
    tone = np.sin(2 * np.pi * np.cumsum(f * 0.5) / SR) * 0.25
    amp = (0.08 + u ** 2.2) * np.minimum(1, (1 - u) / 0.03)
    return norm((y / np.max(np.abs(y)) + tone) * amp, 0.8)


def splash(dur, size):
    thud = lowpass(noise(dur), 220 / size ** 0.3, 3) * env_exp(dur, 0.002, 0.07 * size) * 1.2
    whoosh = bandpass(noise(dur), 250, 2600, 2) * env_exp(dur, 0.03 * size, 0.35 * size)
    drops = highpass(noise(dur), 1800) * (rng.random(int(dur * SR)) < 0.03)
    rain = lowpass(drops, 7000) * env_exp(dur, 0.15 * size, 0.6 * size, 0.08 * size) * 2.5
    return fade_out(norm(soft(norm(mix(thud, whoosh, rain * 0.6)), 1.4)), 0.3)


def hit(dur, size):
    blast = lowpass(noise(dur), 1100, 2) * env_exp(dur, 0.002, 0.22 * size)
    boom = sweep_sine(dur, 80, 35) * env_exp(dur, 0.002, 0.3 * size) * 1.2
    clang = np.zeros(int(dur * SR))
    t = t_axis(dur)
    for f, tau, a in ((287, 0.55, 1.0), (463, 0.45, 0.8), (741, 0.35, 0.6), (1193, 0.25, 0.45), (1867, 0.18, 0.3)):
        clang += a * np.sin(2 * np.pi * f / size ** 0.25 * t) * np.exp(-t / (tau * size))
    clang *= env_exp(dur, 0.001, 10) * 0.35
    debris = highpass(noise(dur) * (rng.random(int(dur * SR)) < 0.02), 900) * env_exp(dur, 0.1, 0.5 * size, 0.05) * 3
    return fade_out(norm(soft(norm(mix(blast, boom, clang, debris * 0.5)), 2.0)), 0.3)


def dust(dur=1.1):
    thud = lowpass(noise(dur), 260, 3) * env_exp(dur, 0.002, 0.12)
    earth = lowpass(noise(dur), 700, 2) * env_exp(dur, 0.02, 0.3)
    stones = highpass(noise(dur) * (rng.random(int(dur * SR)) < 0.015), 600) * env_exp(dur, 0.05, 0.35, 0.05) * 3
    return fade_out(norm(soft(norm(mix(thud, earth * 0.6, stones * 0.4)), 1.6)), 0.25)


def sink(dur=4.5):
    """A magazine going up, then the hull groaning as it goes under."""
    bang = hit(2.5, 1.8)
    t = t_axis(dur)
    groan = np.sin(2 * np.pi * np.cumsum(55 * (1 - 0.35 * t / dur) + 3 * np.sin(2 * np.pi * 0.7 * t)) / SR)
    groan = lowpass(groan * (1 + 0.5 * lowpass(noise(dur), 8, 1) / 0.1), 400) * env_exp(dur, 0.8, 2.0, 0.6) * 0.5
    creak = sweep_sine(dur, 160, 90) * env_exp(dur, 0.3, 0.6, 1.4) * 0.25
    bubbles = lowpass(noise(dur), 300, 2) * env_exp(dur, 1.0, 1.5, 1.5) * 0.5
    return fade_out(norm(mix(bang, groan, creak, bubbles)), 1.0)


# ------------------------------------------------------------------ loops
def engine_loop(fast, dur=2.0):
    """Machinery and the hull through the water, slow ahead or full speed.
    Played at their own pitch (pitch-shifting would leave resampling images)
    and cross-faded by speed. Seamless: circular filters, whole numbers of
    cycles in the loop."""
    t = t_axis(dur)
    base = 45 if fast else 30
    hum = sum(a * np.sin(2 * np.pi * base * k * t + p) for k, a, p in ((1, 1.0, 0), (2, 0.6, 1), (3, 0.35, 2), (5, 0.15, 0.5)))
    hum *= 1 + 0.15 * np.sin(2 * np.pi * (9 if fast else 6) * t)
    rumble = lowpass(noise(dur), 190 if fast else 130, 3) * 2.5
    wash = bandpass(noise(dur), 300, 2200 if fast else 1300, 2) * (0.85 + 0.15 * np.sin(2 * np.pi * 1.5 * t)) * (1.0 if fast else 0.45)
    return norm(mix(hum * 0.25, rumble, wash), 0.7)


def sea_loop(dur=8.0):
    """Waves along the hull and wind: seamless."""
    t = t_axis(dur)
    swell = 0.55 + 0.25 * np.sin(2 * np.pi * t / 4.0) + 0.2 * np.sin(2 * np.pi * t / 2.0 + 1.3)
    waves = lowpass(noise(dur), 700, 2) * swell
    hiss = bandpass(noise(dur), 2500, 7000, 2) * (0.3 + 0.2 * np.sin(2 * np.pi * t / 8.0)) * 0.25
    return norm(mix(waves, hiss), 0.6)


# ------------------------------------------------------------------ menu sounds
def blip(dur, f0, f1, vol=0.6):
    t = t_axis(dur)
    s = sweep_sine(dur, f0, f1) + 0.3 * sweep_sine(dur, f0 * 2, f1 * 2)
    return fade_out(norm(s * env_exp(dur, 0.002, dur / 3), vol), dur / 4)


def bell(dur=0.9):
    t = t_axis(dur)
    s = sum(a * np.sin(2 * np.pi * f * t) * np.exp(-t / tau) for f, a, tau in ((880, 1, 0.5), (1760, 0.4, 0.3), (2390, 0.25, 0.2)))
    return fade_out(norm(s * env_exp(dur, 0.002, 10), 0.6), 0.2)


# ------------------------------------------------------------------ menu theme
BPM = 104
BEAT = 60 / BPM
NOTE = {n: i for i, n in enumerate(["C", "C#", "D", "Eb", "E", "F", "F#", "G", "G#", "A", "Bb", "B"])}


def hz(name):
    """'A4' -> 440 Hz"""
    p, o = name[:-1], int(name[-1])
    return 440 * 2 ** ((NOTE[p] + 12 * (o - 4) - 9) / 12)


def brass(f, dur, vel=1.0):
    t = t_axis(dur + 0.25)
    vib = 1 + 0.004 * np.sin(2 * np.pi * 5.5 * t) * np.minimum(1, np.maximum(0, t - 0.15) / 0.2)
    ph = 2 * np.pi * np.cumsum(f * vib) / SR
    bright = 0.55 + 0.45 * np.exp(-t / 0.12)          # the bite of the attack
    s = np.zeros_like(t)
    for k in range(1, 30):
        if f * k > SR / 2 - 500:
            break
        s += np.sin(k * ph) / k ** (1.9 - bright)
    env = np.minimum(t / 0.03, 1) * np.where(t < dur, 1 - 0.25 * np.minimum(t / dur, 1), (1 - 0.25) * np.exp(-(t - dur) / 0.08))
    return s * env * vel * 0.22


def horn(f, dur, vel=1.0):
    t = t_axis(dur + 0.3)
    ph = 2 * np.pi * f * t
    s = np.sin(ph) + 0.35 * np.sin(2 * ph) + 0.15 * np.sin(3 * ph) + 0.06 * np.sin(4 * ph)
    env = np.minimum(t / 0.06, 1) * np.where(t < dur, 1.0, np.exp(-(t - dur) / 0.12))
    return s * env * vel * 0.12


def bass(f, dur, vel=1.0):
    t = t_axis(dur + 0.2)
    ph = 2 * np.pi * f * t
    s = np.sin(ph) + 0.5 * np.sin(2 * ph) + 0.25 * np.sin(3 * ph)
    env = np.minimum(t / 0.01, 1) * np.exp(-t / 0.5) * np.where(t < dur, 1.0, np.exp(-(t - dur) / 0.05))
    return s * env * vel * 0.3


def snare(vel=1.0, dur=0.25):
    t = t_axis(dur)
    s = bandpass(noise(dur), 1500, 7000) * np.exp(-t / 0.06) + 0.6 * np.sin(2 * np.pi * 185 * t) * np.exp(-t / 0.03)
    return s * vel * 0.28


def timpani(f, vel=1.0, dur=1.2):
    t = t_axis(dur)
    s = sweep_sine(dur, f * 1.05, f, 0.2) + 0.4 * sweep_sine(dur, f * 1.5 * 1.05, f * 1.5, 0.2)
    s += lowpass(noise(dur), 300) * np.exp(-t / 0.02) * 0.5
    return s * np.exp(-t / 0.45) * vel * 0.4


def crash(vel=1.0, dur=2.0):
    t = t_axis(dur)
    return highpass(noise(dur), 3500) * np.exp(-t / 0.7) * vel * 0.12


MELODY = [  # (note, beats); "-" is a rest. 16 bars of 4/4, D minor then F major.
    ("D4", 1), ("A4", 1.5), ("G4", .5), ("F4", 1),
    ("E4", 1), ("F4", .5), ("G4", .5), ("A4", 2),
    ("Bb4", 1), ("A4", 1), ("G4", 1), ("F4", 1),
    ("E4", 3), ("A3", 1),
    ("D4", 1), ("A4", 1.5), ("Bb4", .5), ("C5", 1),
    ("D5", 1), ("C5", .5), ("Bb4", .5), ("A4", 2),
    ("G4", 1), ("Bb4", 1), ("A4", 1), ("E4", 1),
    ("D4", 3), ("-", 1),
    ("F4", 1), ("C5", 1.5), ("Bb4", .5), ("A4", 1),
    ("G4", 1), ("A4", .5), ("Bb4", .5), ("C5", 2),
    ("D5", 1), ("C5", 1), ("Bb4", 1), ("A4", 1),
    ("G4", 3), ("C5", 1),
    ("A4", 1), ("D5", 1.5), ("C5", .5), ("Bb4", 1),
    ("A4", 1), ("G4", .5), ("F4", .5), ("E4", 2),
    ("F4", 1), ("G4", 1), ("A4", 1), ("C#5", 1),
    ("D5", 3), ("-", 1),
]
# one chord per half bar: root, then chord tones for the horns
CHORDS = {
    "Dm": ("D", ["D4", "F4", "A4"]), "C": ("C", ["C4", "E4", "G4"]), "Gm": ("G", ["D4", "G4", "Bb4"]),
    "A": ("A", ["C#4", "E4", "A4"]), "Bb": ("Bb", ["D4", "F4", "Bb4"]), "F": ("F", ["C4", "F4", "A4"]),
}
PROGRESSION = [  # per bar: first half, second half
    ("Dm", "Dm"), ("C", "C"), ("Gm", "Gm"), ("A", "A"), ("Dm", "Dm"), ("Bb", "Bb"), ("Gm", "A"), ("Dm", "Dm"),
    ("F", "F"), ("C", "C"), ("Bb", "Bb"), ("C", "C"), ("Dm", "Dm"), ("C", "A"), ("F", "A"), ("Dm", "Dm"),
]


def menu_theme():
    bars = len(PROGRESSION)
    total = bars * 4 * BEAT
    n = int(total * SR)
    buf = np.zeros(n + SR * 2)

    def put(x, at):
        i = int(at * SR)
        buf[i:i + len(x)] += x

    beat = 0.0
    for note, d in MELODY:
        if note != "-":
            put(brass(hz(note), d * BEAT * 0.92, 1.0), beat * BEAT)
            put(brass(hz(note) / 2, d * BEAT * 0.92, 0.35), beat * BEAT)   # doubled an octave down
        beat += d
    for b, (c1, c2) in enumerate(PROGRESSION):
        for half, cname in enumerate((c1, c2)):
            root, tones = CHORDS[cname]
            at = (b * 4 + half * 2) * BEAT
            # oom-pah: bass on the beat, horns on the off-beat
            put(bass(hz(root + "2"), BEAT * 0.8), at)
            put(bass(hz(root + "2") * 1.5, BEAT * 0.6, 0.7), at + BEAT)
            for tn in tones:
                put(horn(hz(tn), BEAT * 0.45, 0.8), at + BEAT * 0.5)
                put(horn(hz(tn), BEAT * 0.45, 0.8), at + BEAT * 1.5)
        # snare: a march figure, with a roll into each eighth bar
        pattern = [1, 0, .6, .5, 1, 0, .6, 0]
        if b % 8 == 7:
            for k in range(16):
                put(snare(0.35 + 0.5 * k / 16, 0.15), (b * 4 + 2 + k / 8) * BEAT)
            pattern = [1, 0, .6, .5, 0, 0, 0, 0]
        for k, v in enumerate(pattern):
            if v:
                put(snare(v), (b * 4 + k / 2) * BEAT)
        root = CHORDS[c1][0]
        put(timpani(hz(root + "2"), 1.0 if b % 8 == 0 else 0.6), b * 4 * BEAT)
        if b % 8 == 0:
            put(crash(1.0), b * 4 * BEAT)

    # fold the tail onto the start so the loop is seamless, then add a hall
    # (circular convolution keeps it seamless)
    loop = buf[:n].copy()
    loop[: len(buf) - n] += buf[n:]
    ir_t = t_axis(1.6)
    ir = rng.standard_normal(len(ir_t)) * np.exp(-ir_t / 0.35)
    ir = lowpass(ir, 4000)
    ir[0] = 0
    irp = np.zeros(n)
    irp[: len(ir)] = ir / np.sqrt(np.sum(ir ** 2)) * 0.35
    wet = np.fft.irfft(np.fft.rfft(loop) * np.fft.rfft(irp), n)
    return norm(soft(norm(loop + wet), 1.2), 0.85)


# ------------------------------------------------------------------ main
def main():
    print(f"writing to {os.path.normpath(OUT)}")
    write("gun_heavy", gun(2.4, 0.7, 380, 0.30, 62, 0.30, 140, 0.9, 0.45))   # 14-18 in
    write("gun_medium", gun(1.6, 0.9, 650, 0.18, 85, 0.18, 220, 0.6, 0.35))  # 6-8 in
    write("gun_light", gun(0.8, 1.2, 1100, 0.07, 120, 0.08, 400, 0.25, 0.2))  # 4-5.5 in
    write("gun_far", gun_far())
    write("whistle", whistle())
    write("splash_big", splash(2.3, 1.0))
    write("splash_small", splash(0.9, 0.4))
    write("hit_big", hit(1.9, 1.0))
    write("hit_small", hit(0.7, 0.35))
    write("dust", dust())
    write("sink", sink())
    write("engine_slow", engine_loop(False))
    write("engine_fast", engine_loop(True))
    write("sea", sea_loop())
    write("ui_move", blip(0.06, 1300, 1100, 0.45))
    write("ui_select", mix(blip(0.09, 660, 660), np.concatenate([np.zeros(int(0.07 * SR)), blip(0.14, 990, 990)])))
    write("ui_back", mix(blip(0.09, 740, 740), np.concatenate([np.zeros(int(0.07 * SR)), blip(0.14, 494, 494)])))
    write("ui_alert", bell())
    write("theme", menu_theme())


if __name__ == "__main__":
    main()
