#!/usr/bin/env python3
"""The player's manual as a PDF: python3 manual/build.py -> manual/NavalCombatOperations-Manual.pdf (letter).
The text is MANUAL.md. Needs pandoc and a Chrome or Chromium: CHROME=/path/to/chrome."""
import os, re, shutil, subprocess, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
OUT = os.path.join(HERE, "NavalCombatOperations-Manual.pdf")
CHROME = os.environ.get("CHROME") or next(filter(None, map(shutil.which, ("chromium", "google-chrome", "chrome"))), "/opt/pw-browsers/chromium")
url = lambda p: "file://" + os.path.join(ROOT, p)

md = open(os.path.join(ROOT, "MANUAL.md"), encoding="utf8").read()
version = re.search(r"^(Alpha [\d.]+)", md, re.M).group(1)
md = re.sub(r"\A# .*\n", "", md).replace("\n---\n", "\n")
md = re.sub(r"\]\((\w+\.md)\)", r"](https://github.com/xenocide21/Naval-Combat-Operations/blob/main/\1)", md)   # links to the repo's other documents
body = subprocess.run(["pandoc", "-f", "gfm", "-t", "html"], input=md, capture_output=True, text=True, check=True).stdout
# the contents list numbers itself; the headings carry their own numbers
css = f"""
@font-face {{ font-family: Head; src: url({url('assets/fonts/src/SairaStencilOne-Regular.ttf')}) }}
@font-face {{ font-family: Pix; src: url({url('assets/fonts/src/Silkscreen-Regular.ttf')}) }}
@page {{ size: letter; margin: 17mm 19mm 18mm; @bottom-center {{ content: "Naval Combat Operations - Player's Manual - " counter(page); font: 7pt "DejaVu Sans"; color: #555 }} }}
@page cover {{ margin: 0; @bottom-center {{ content: none }} }}
* {{ -webkit-print-color-adjust: exact }}
body {{ margin: 0; font: 9.2pt/1.45 "DejaVu Sans", sans-serif; color: #1a1f2a }}
.cover {{ page: cover; break-after: page; height: 279mm; background: #03050c; color: #fff; text-align: center }}
.cover img {{ width: 100%; display: block; padding-top: 22mm }}
.cover h1 {{ font: 30pt Head; margin: 14mm 0 3mm; color: #fff; border: 0 }}
.cover p {{ font: 12pt Pix; color: #f0b030; margin: 0 }} .cover p.r {{ font-size: 8pt; color: #9aa4b8; margin-top: 12mm }}
h2 {{ font: 17pt Head; color: #10294d; border-bottom: 1.5pt solid #e8b040; padding-bottom: 1.5mm; margin: 8mm 0 3mm; break-after: avoid }}
h3 {{ font: 11.5pt Head; color: #2a62a8; margin: 5mm 0 2mm; break-after: avoid }}
p {{ margin: 0 0 2.4mm; orphans: 2; widows: 2 }} li {{ margin-bottom: .8mm }} a {{ color: #1d4f91 }}
table {{ width: 100%; border-collapse: collapse; margin: 2mm 0 4mm; font-size: 8.6pt }} tr {{ break-inside: avoid }} thead {{ display: table-header-group }}
th {{ background: #10294d; color: #fff; text-align: left }} th, td {{ padding: 1.3mm 2mm; vertical-align: top }} td {{ border-bottom: .5pt solid #c9d2e0 }} tr:nth-child(even) td {{ background: #f3f6fa }}
#contents + ol {{ break-after: page }}
"""
html = f"""<!doctype html><meta charset="utf8"><title>Naval Combat Operations - Player's Manual</title><style>{css}</style>
<div class="cover"><img src="{url('itch/images/cover.png')}"><h1>PLAYER'S MANUAL</h1><p>{version} - BY XENOCIDE21</p><p class="r">RATED T (TEEN, 13+) FOR VIOLENCE. SELF-RATED, ESRB STYLE.</p></div>{body}"""
with tempfile.TemporaryDirectory() as t:
    page = os.path.join(t, "manual.html"); open(page, "w", encoding="utf8").write(html)
    subprocess.run([CHROME, "--headless", "--no-sandbox", "--allow-file-access-from-files", "--no-pdf-header-footer", "--print-to-pdf=" + OUT, "file://" + page], check=True, stderr=subprocess.DEVNULL)
print(OUT)
