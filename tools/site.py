#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""ORRERY's page, built into build/site: site/index.html and site/style.css as they are, MANUAL.md as manual.html
with its pictures, and the three films of tools/tutorial_video.py (made first, into build/tutorial) with a still
each. The page is published from the repository's gh-pages branch: build/site is that branch's whole content.

    uv run --with markdown tools/site.py            (needs ffmpeg for the films' stills)
"""
import re, shutil, subprocess, sys
from pathlib import Path
import markdown

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build" / "site"
FILMS = {"orrery-short": 20.0, "orrery-tutorial-3d": 52.0, "orrery-tutorial-ambient-3d": 60.0}   # a film, its still's second


def slug(value, separator="-"):
    """a heading's anchor as GitHub makes it, so the manual's own links work: lower case, punctuation out, spaces to hyphens"""
    return re.sub(r"\s", separator, re.sub(r"[^\w\s-]", "", value.strip().lower()))


PAGE = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>ORRERY: the manual</title>
<meta name="description" content="The manual of ORRERY 2.0, a band in one module for fm1-dock on the FM-1 and the SMK-37.">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link href="https://fonts.googleapis.com/css2?family=Jost:wght@400;500;600&family=Michroma&display=swap" rel="stylesheet">
<link rel="icon" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 32 32'%3E%3Crect width='32' height='32' rx='6' fill='%230f1528'/%3E%3Ccircle cx='16' cy='16' r='11' fill='none' stroke='%23c79a52' stroke-width='1.5'/%3E%3Ccircle cx='16' cy='16' r='4' fill='%23ff963c'/%3E%3Ccircle cx='25' cy='10' r='2.5' fill='%23f0e2b6'/%3E%3C/svg%3E">
<link rel="stylesheet" href="style.css">
</head>
<body>
<div class="wrap">
<nav class="top"><a class="name" href="./">ORRERY</a><a href="./#hear">Hear it</a><a href="./#install">Install it</a>
<a href="https://github.com/joakimeriksson/orrery-fm1/releases/tag/v2.0.0">Download 2.0</a></nav>
<article class="manual">
{{manual}}
</article>
</div>
<footer><div class="wrap"><p><a href="./">ORRERY's page</a> and <a href="https://github.com/joakimeriksson/orrery-fm1">the source</a> (GPL-3.0-only). This page is MANUAL.md of the repository.</p></div></footer>
</body>
</html>
"""

if OUT.exists(): shutil.rmtree(OUT)
(OUT / "media").mkdir(parents=True)
for f in ("index.html", "style.css"): shutil.copy(ROOT / "site" / f, OUT / f)
(OUT / ".nojekyll").write_text("")
html = markdown.markdown((ROOT / "MANUAL.md").read_text(), extensions=["tables", "toc", "sane_lists"],
                         extension_configs={"toc": {"slugify": slug}})
(OUT / "manual.html").write_text(PAGE.replace("{{manual}}", html))
pictures = sorted(set(re.findall(r'src="(docs/manual/[^"]+)"', html)))
for p in pictures:
    (OUT / p).parent.mkdir(parents=True, exist_ok=True)
    shutil.copy(ROOT / p, OUT / p)
missing = [a for a in re.findall(r'href="#([^"]+)"', html) if f'id="{a}"' not in html]
if missing: print("links in the manual that lead nowhere:", missing)
for name, at in FILMS.items():
    src = ROOT / "build" / "tutorial" / f"{name}.mp4"
    if not src.exists(): raise SystemExit(f"{src} is not made yet: tools/tutorial_video.py makes it")
    # (the film as it is, its index moved to the front so a browser plays it while it loads)
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", str(src), "-c", "copy", "-movflags", "+faststart", str(OUT / "media" / f"{name}.mp4")], check=True)
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-ss", str(at), "-i", str(src), "-frames:v", "1", "-q:v", "4", str(OUT / "media" / f"{name}.jpg")], check=True)
size = sum(f.stat().st_size for f in OUT.rglob("*") if f.is_file())
print(f"{OUT}: {len(pictures)} pictures, {len(FILMS)} films, {size / 1e6:.1f} MB")
