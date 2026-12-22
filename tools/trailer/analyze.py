import subprocess, numpy as np, sys, json
def frames(path, w=640, h=240):
    p = subprocess.Popen(["ffmpeg", "-loglevel", "error", "-i", path, "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], stdout=subprocess.PIPE)
    n = w * h * 3
    while True:
        b = p.stdout.read(n)
        if len(b) < n: break
        yield np.frombuffer(b, np.uint8).reshape(h, w, 3)
out = {}
for path in sys.argv[1:]:
    fl, sp, fi = [], [], []
    for f in frames(path):
        r, g, b = f[..., 0].astype(int), f[..., 1].astype(int), f[..., 2].astype(int)
        fl.append(int(((r > 220) & (g > 190) & (b < 170)).sum()))
        sp.append(int(((r > 200) & (g > 205) & (b > 210)).sum()))
        fi.append(int(((r > 200) & (g < 140) & (b < 80)).sum()))
    name = path.split("/")[-1][:-4]
    out[name] = dict(flash=fl, splash=sp, fire=fi)
    pk = [i for i in range(1, len(fl) - 1) if fl[i] > 150 and fl[i] >= fl[i - 1] and fl[i] > fl[i + 1]]
    print(name, len(fl), "flash peaks", pk[:20], " max splash", max(sp), "at", int(np.argmax(sp)), " fire max", max(fi))
json.dump(out, open("analysis.json", "w"))
