#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build the ORRERY site and its illustrated manual into build/site.

    uv run --with markdown tools/site.py
"""
import re
import shutil
import sys
from pathlib import Path

import markdown

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build" / "site"


def slug(value, separator="-"):
    """a heading's anchor as GitHub makes it, so the manual's own links work: lower case, punctuation out, spaces to hyphens"""
    return re.sub(r"\s", separator, re.sub(r"[^\w\s-]", "", value.strip().lower()))


PAGE = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>ORRERY: the manual</title>
<meta name="description" content="The manual of ORRERY 2.1, 1970s synths and sequencing for fm1-dock on the FM-1 and the SMK-37.">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link href="https://fonts.googleapis.com/css2?family=Jost:wght@400;500;600&family=Michroma&display=swap" rel="stylesheet">
<link rel="icon" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 32 32'%3E%3Crect width='32' height='32' rx='6' fill='%230f1528'/%3E%3Ccircle cx='16' cy='16' r='11' fill='none' stroke='%23c79a52' stroke-width='1.5'/%3E%3Ccircle cx='16' cy='16' r='4' fill='%23ff963c'/%3E%3Ccircle cx='25' cy='10' r='2.5' fill='%23f0e2b6'/%3E%3C/svg%3E">
<link rel="stylesheet" href="style.css">
</head>
<body>
<div class="wrap">
<nav class="top"><a class="name" href="./">ORRERY</a><a href="./#films">Video tutorials</a><a href="./#install">Install it</a>
<a href="https://github.com/joakimeriksson/orrery-fm1/releases/tag/v2.1.0">Download 2.1</a></nav>
<article class="manual">
{{manual}}
</article>
</div>
<footer><div class="wrap"><p><a href="./">ORRERY's page</a> and <a href="https://github.com/joakimeriksson/orrery-fm1">the source</a> (GPL-3.0-only). This page is MANUAL.md of the repository.</p></div></footer>
</body>
</html>
"""

if OUT.exists(): shutil.rmtree(OUT)
OUT.mkdir(parents=True)
for f in ("index.html", "style.css", "play.js", "oxygene-iv.orrery"): shutil.copy(ROOT / "site" / f, OUT / f)
sys.path.insert(0, str(ROOT / "tools"))
import tryit_scene                               # (the Part IV try-out's script: play.js, fm1-emu's page)
(OUT / "tryit").mkdir()
(OUT / "tryit" / "oxygene-iv.txt").write_text(tryit_scene.script((ROOT / "site" / "oxygene-iv.orrery").read_bytes()))
(OUT / ".nojekyll").write_text("")
html = markdown.markdown((ROOT / "MANUAL.md").read_text(), extensions=["tables", "toc", "sane_lists"],
                         extension_configs={"toc": {"slugify": slug}})
(OUT / "manual.html").write_text(PAGE.replace("{{manual}}", html))
pictures = sorted(set(re.findall(r'src="(docs/manual/[^"]+)"', html + (ROOT / "site" / "index.html").read_text())))   # (the page's poster too)
for p in pictures:
    (OUT / p).parent.mkdir(parents=True, exist_ok=True)
    shutil.copy(ROOT / p, OUT / p)
missing = [a for a in re.findall(r'href="#([^"]+)"', html) if f'id="{a}"' not in html]
if missing: print("links in the manual that lead nowhere:", missing)
print(f"{OUT}: {len(pictures)} pictures")
