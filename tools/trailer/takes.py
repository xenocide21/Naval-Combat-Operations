#!/usr/bin/env python3
"""run trailer takes in parallel: python3 takes.py NAME [NAME...] (or all)"""
import json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
TOOLS = os.path.dirname(os.path.abspath(__file__))
R = os.path.dirname(os.path.dirname(TOOLS))
MAIN = dict(FLEET="3", DIST="10", FIRE=json.dumps([[400,12],[1000,12],[1600,12],[2200,12],[2800,12]]))
def c(**k):
    d = dict(mode=1, a=0, b=3, yaw=0, dist=50, h=8, fov=45, lookh=4, mix=0, world=0); d.update(k); return d
T = {
 # name: (env, R0, N, cam, extra)
 "kgv_bs1":  (MAIN, 380, 170, c(a=0, b=3, yaw=-1.85, dist=48, h=6, lookh=5), {}),
 "kgv_bs2":  (MAIN, 2180, 200, c(a=0, b=3, yaw=0.55, dist=42, h=4, lookh=6, fov=50), {"ORBIT": "0.06"}),
 "kgv_bs3":  (MAIN, 985, 160, c(a=0, b=3, yaw=2.6, dist=30, h=14, lookh=3, fov=55), {}),
 "bis_fire1":(MAIN, 715, 170, c(a=3, b=0, yaw=1.8, dist=52, h=5, lookh=5), {"ORBIT": "-0.05"}),
 "bis_fire2":(MAIN, 3310, 170, c(a=3, b=0, yaw=-0.6, dist=40, h=4, lookh=6, fov=50), {}),
 "bis_tele": (MAIN, 290, 150, c(a=0, b=3, yaw=3.14, dist=25, h=9, fov=9, lookh=2, mix=1), {}),
 "bis_tele2":(MAIN, 720, 140, c(a=0, b=3, yaw=3.14, dist=25, h=9, fov=7, lookh=2, mix=1), {}),
 "dd_sink":  (MAIN, 1110, 330, c(a=2, b=3, yaw=1.3, dist=32, h=5, lookh=2, fov=50), {"TS": json.dumps([[44,0.3],[150,1.0]])}),
 "dd_sink_w":(MAIN, 1110, 330, c(a=2, b=3, yaw=-2.2, dist=60, h=12, lookh=1, fov=45), {}),
 "kgv_spl":  (MAIN, 1640, 420, c(a=0, b=3, yaw=3.14, dist=40, h=11, lookh=2, fov=50, mix=0.12), {}),
 "kgv_spl2": (MAIN, 1900, 300, c(a=0, b=3, yaw=-1.2, dist=70, h=3, lookh=4, fov=40), {}),
 "kgv_hit":  (MAIN, 3820, 300, c(a=0, b=3, yaw=-1.35, dist=45, h=7, lookh=4), {"TS": json.dumps([[46,0.35],[110,1.0]])}),
 "kgv_hit_w":(MAIN, 3820, 300, c(a=0, b=3, yaw=2.2, dist=80, h=20, lookh=2, fov=45), {}),
 "cv_launch":(MAIN, 280, 420, c(a=1, b=3, yaw=2.3, dist=55, h=14, lookh=3, fov=50), {"ORBIT": "0.05"}),
 "cv_jp":    (MAIN, 280, 420, c(a=4, b=0, yaw=-2.3, dist=55, h=14, lookh=3, fov=50), {"ORBIT": "-0.05"}),
 "s5_fire":  (MAIN, 2210, 180, c(a=5, b=0, yaw=1.6, dist=25, h=3, lookh=2, fov=50), {}),
 "fleet_hi": (MAIN, 2150, 300, c(a=0, b=3, yaw=-2.6, dist=220, h=110, lookh=0, fov=50, mix=0.3), {"ORBIT": "0.03"}),
 "tele1":    (MAIN, 290, 130, c(a=3, b=-1, yaw=3.1416, world=1, dist=850, h=9, fov=4, lookh=3), {}),
 "tele2":    (MAIN, 715, 140, c(a=3, b=-1, yaw=3.0, world=1, dist=850, h=9, fov=4.5, lookh=3), {}),
 "calm":     (MAIN, 262, 110, c(a=0, b=3, yaw=-2.5, dist=70, h=3, lookh=6, fov=40), {"TS": json.dumps([[0,0.3]]), "ORBIT": "0.04"}),
 "demo_hud": (MAIN, 300, 1500, {"mode": 0}, {"HUD": "0"}),
 "demo_hud2":(MAIN, 3700, 700, {"mode": 0}, {"HUD": "0"}),
}
def run(name):
    env, r0, n, cam, extra = T[name]
    e = dict(os.environ, **env); e.update(R0=str(r0), N=str(n), CAM=json.dumps([[0, cam]]), HUD="1"); e.update(extra)
    p = subprocess.run(["node", f"{TOOLS}/rec.js", f"{R}/naval_tr.z64", f"{R}/build_tr/naval_tr.elf", f"{TOOLS}/s_cam.js", f"takes/{name}"], env=e, capture_output=True, text=True)
    out = (p.stdout + p.stderr).strip().splitlines()
    subprocess.run(["ffmpeg", "-loglevel", "error", "-i", f"takes/{name}.mkv", "-vf", f"select='not(mod(n\\,{max(1,n//12)}))',scale=256:192,tile=6x2", "-frames:v", "1", "-y", f"sheet/t_{name}.png"])
    return out[-1] if out else name + " ?"
names = list(T) if sys.argv[1:] == ["all"] else sys.argv[1:]
with ThreadPoolExecutor(int(os.environ.get("J", "3"))) as ex:
    for r in ex.map(run, names): print(r, flush=True)
