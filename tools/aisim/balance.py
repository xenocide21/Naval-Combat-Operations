#!/usr/bin/env python3
"""Campaign balance table: every battle (or those named) run N times with the
computer on both sides, in parallel, at a difficulty and player side.

    python3 tools/aisim/balance.py [-n 40] [-D 1] [-P 0] [-U hex] [-J 0.5] [-j 4] [battle numbers...]

Prints, per battle: the historical winner's share, the mean and spread of the
length in minutes of play, the time-outs, and the mean credits the player's
ship (her side's first) would be paid for a replay at that difficulty. The targets (CAMPAIGN.md): the
side that won in history wins 60-75% (never over 85%), battles last 6-12 min.
"""
import argparse, os, re, subprocess, statistics
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
SIM = os.path.join(HERE, "aisim")


def run(b, seed, n, diff, side):
    out = subprocess.run([SIM] + EXTRA + ["-c", str(b), "-n", str(n), "-s", str(seed), "-D", str(diff), "-P", str(side), "-J", str(JIT), "-T"],
                         capture_output=True, text=True).stdout
    res = []
    for m in re.finditer(r"seed (\d+): (\w+) after ([\d.]+) min( \(time\))?.*?\n    pay (\d+)", out, re.S):
        res.append((m.group(2), float(m.group(3)), bool(m.group(4)), int(m.group(5))))
    hist = re.search(r"history: (\w+)", out)
    name = out.split(" (")[0].strip()
    return name, res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-n", type=int, default=40)
    ap.add_argument("-D", type=int, default=1)
    ap.add_argument("-P", type=int, default=0)
    ap.add_argument("-j", type=int, default=os.cpu_count() or 4)
    ap.add_argument("-s", type=int, default=1)
    ap.add_argument("-U", default="0", help="the player's own ship's upgrades, hex (src/game.h upg_t)")
    ap.add_argument("-J", type=float, default=0.5, help="start nudge, km (0: the battle exactly as set)")
    ap.add_argument("battles", nargs="*", type=int)
    a = ap.parse_args()
    global JIT
    JIT = a.J
    if a.U != "0": EXTRA.extend(["-U", a.U])
    nb = int(subprocess.run([SIM, "-L"], capture_output=True, text=True).stdout.count("\n"))
    hist = [l.split("|") for l in subprocess.run([SIM, "-L"], capture_output=True, text=True).stdout.splitlines()]
    battles = a.battles or list(range(nb))
    chunk = 5
    jobs = [(b, s) for b in battles for s in range(a.s, a.s + a.n, chunk)]
    with ThreadPoolExecutor(a.j) as ex:
        outs = list(ex.map(lambda j: (j[0], run(j[0], j[1], min(chunk, a.s + a.n - j[1]), a.D, a.P)), jobs))
    for b in battles:
        name, rs = None, []
        for bb, (nm, r) in outs:
            if bb == b: name = nm; rs += r
        al = sum(r[0] == "ALLIES" for r in rs); ax = sum(r[0] == "AXIS" for r in rs)
        lens = sorted(r[1] for r in rs)
        h = HIST.get(name, "?")
        hw = al if h == "Allies" else ax
        flag = "" if 0.6 <= hw / len(rs) <= 0.75 else ("  ok" if hw / len(rs) <= 0.85 and hw / len(rs) >= 0.55 else "  <-- odds")
        if not 6 <= statistics.mean(lens) <= 12: flag += "  <-- length"
        print(f"{b:2d} {name:24s} Al {al:3d} Ax {ax:3d}  hist {h:6s} {100*hw/len(rs):4.0f}%   "
              f"len mean {statistics.mean(lens):4.1f} p10 {lens[len(lens)//10]:4.1f} p90 {lens[len(lens)*9//10]:4.1f}  "
              f"t/o {sum(r[2] for r in rs):3d}  pay {statistics.mean(r[3] for r in rs):5.0f}{flag}")
        PAY.append(statistics.mean(r[3] for r in rs))
    if len(battles) > 1:
        print(f"   mean pay a battle (the player's side's first ship, a replay: no first-win bonus): {statistics.mean(PAY):.0f}")


HIST = {}
PAY = []
JIT = 0.5
EXTRA = os.environ.get("AISIM_ARGS", "").split()
if __name__ == "__main__":
    out = subprocess.run([SIM, "-C", "-n", "1"], capture_output=True, text=True).stdout
    for l in out.splitlines():
        m = re.match(r"(.+?)\s+Allies.*history: (\w+)", l)
        if m: HIST[m.group(1).strip()] = m.group(2)
    main()
