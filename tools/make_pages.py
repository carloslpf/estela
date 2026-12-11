#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 Charles Vestal
# Modificado para ESTELA (c) 2026 Carlos Lopez-Paez
"""Make the ESTELA site for GitHub Pages (https://carloslpf.github.io/estela/) (ESTELA: from AMB-1's):

  index.html                  what ESTELA is, and the ways in: try, install, cheat sheet, manual, download, source
  img/                        screenshots (docs/img)
  emu/                        ESTELA in the browser (app/build/emu, from ./build.sh --web)
  words/                      the screen reader's words files (app/web/words, from app/words.tsv)
  install/index.html          fm1-base's web installer (base/web/installer.html, with fm1ports.js, fm1pkg.js, fm1ota.js and
                              the package's metadata inlined; Chrome or Edge, Web MIDI)
  manual/index.html, img/     the manual (fm1-base's tools/manual_html.py, from docs/MANUAL.md)
  cheat/index.html            the cheat sheet (the same, from docs/CHEATSHEET.md)
  firmware/estela-VERSION.fwsc  the package the installer writes; also the download

  tools/make_pages.py app/build/estela-1.1.0.fwsc 1.1.0 OUT_DIR

The package must be a release build (./build.sh --release X.Y): its identity, FM-1_351XXYYZZ, is what
the installer checks the download against and what the FM-1 reports after the install."""
import hashlib
import html
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
BASE = SRC / "base"
sys.path.insert(0, str(BASE / "tools"))
from make_site import MBOOT_VERSION, product_of, read_conf, strip_module  # noqa: E402  (fm1-base's: the package format)

REPO = "https://github.com/carloslpf/estela"

LANDING = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>ESTELA · Generative space ambient for the FM-1</title>
<meta name="description" content="ESTELA turns the M-VAVE FM-1 into a generative space ambient machine: it writes and plays songs by itself, with verses, choruses and a returning theme.">
<meta name="theme-color" content="#0b1020">
<style>
/* ESTELA: the night sky of its screens */
:root { --sky: #0b1020; --card: #141b33; --ink: #e8ecf8; --muted: #a9b3d1; --accent: #5bc8e8; --rule: #2a3560; color-scheme: dark; }
body { background: var(--sky); color: var(--ink); margin: 0; padding-inline: 16px; padding-block: 48px 64px;
       font: 400 17px/1.6 "Helvetica Neue", Helvetica, Arial, sans-serif; }
main { max-width: 42rem; margin: 0 auto; }
h1 { font-size: 3rem; font-weight: 300; line-height: 1; letter-spacing: .12em; margin: 0 0 .3rem; }
.sub { text-transform: uppercase; letter-spacing: .08em; font-size: .9rem; color: var(--accent); margin: 0 0 1.2rem;
       padding-bottom: .8rem; border-bottom: 1px solid var(--rule); }
h2 { font-size: 1.1rem; font-weight: 400; text-transform: uppercase; letter-spacing: .06em; margin: 2.4rem 0 .6rem;
     padding-top: .6rem; border-top: 1px solid var(--rule); }
.lede { font-size: 1.15rem; margin: 0 0 1.6rem; max-width: 36rem; }
.shots { display: grid; grid-template-columns: repeat(auto-fit, minmax(150px, 1fr)); gap: 12px; margin: 0 0 1.8rem; }
.shots img { width: 100%; height: auto; image-rendering: pixelated; border: 1px solid var(--rule); }
.ways { display: grid; gap: 10px; margin: 0 0 1rem; }
.ways a { display: block; text-decoration: none; color: var(--ink); background: var(--card); border: 1px solid var(--rule); padding: 12px 16px; }
.ways a:first-child { border-color: var(--accent); }
.ways a:hover, .ways a:focus-visible { background: #1d2750; }
a:focus-visible { outline: 2px solid var(--accent); outline-offset: 2px; }
.ways strong { font-weight: 400; font-size: 1.15rem; text-transform: uppercase; letter-spacing: .05em; display: block; }
.ways span { color: var(--muted); font-size: .95rem; }
.ways em.v { font-style: normal; text-transform: none; letter-spacing: 0; }
ul.layers { padding-left: 1.2rem; margin: 0 0 1rem; }
ul.layers li { margin: 0 0 .4rem; }
ul.layers li::marker { color: var(--accent); }
p.small { color: var(--muted); font-size: .9rem; }
a { color: var(--ink); text-decoration-color: var(--accent); text-decoration-thickness: 2px; text-underline-offset: 3px; }
code { font-size: .9em; }
</style>
</head>
<body>
<main>
<h1>ESTELA</h1>
<p class="sub">Generative space ambient for the M-VAVE FM-1</p>
<p class="lede">Switch it on and ESTELA writes and plays songs by itself, one after another: verses, choruses and a
theme that comes back, over a string machine, a singing lead, arpeggios, a sequence and cosmic sounds. Every song
comes from a seed, and any song can be saved and played again.</p>
<div class="shots">
  <img src="img/screen-voyage.png" width="240" height="240" alt="ESTELA's Voyage page: the chord in the middle, its notes as planets on a circle, the route of the song along the bottom">
  <img src="img/screen-mix.png" width="240" height="240" alt="ESTELA's Mix page: a bar for each layer, from the pad to your keys">
  <img src="img/screen-atmosphere.png" width="240" height="240" alt="ESTELA's Atmosphere page: an aurora over the horizon">
</div>
<nav class="ways" aria-label="Get ESTELA">
  <a href="emu/"><strong>Try it in the browser</strong><span>Listen right here, and play it with a mouse, a touch screen or the keyboard. It runs the same code as the FM-1, so you don't need one.</span></a>
  <a href="install/"><strong>Install <em class="v">v__VERSION__</em></strong><span>Connect your FM-1 by USB and install from Chrome or Edge. There's nothing to install on your computer.</span></a>
  <a href="cheat/"><strong>Cheat sheet</strong><span>Every button, page and knob on one page.</span></a>
  <a href="manual/"><strong>Manual</strong><span>Get started in a minute, then read about everything else.</span></a>
  <a href="firmware/__PKG__"><strong>Download <em class="v">__PKG__</em></strong><span>For M-Flasher or the command-line installer: <code>python3 base/tools/fm1_install.py __PKG__</code></span></a>
  <a href="__REPO__"><strong>Source</strong><span>On GitHub under MPL-2.0. Based on AMB-1 by Charles Vestal, built on fm1-base and felucca-bsp, which grew out of Felucca by Hügelton Instruments.</span></a>
</nav>

<h2>The songs</h2>
<ul class="layers">
  <li>Five styles: <b>Ethereal</b>, <b>Pulse</b>, <b>Hypnotic</b>, <b>Drift</b> and <b>Chant</b>, and <b>suites</b> of three or four movements that share a key and a theme.</li>
  <li>A <b>string machine</b> through a phaser plays the chords; a <b>singing lead</b>, with a second voice that answers it, plays the melody.</li>
  <li><b>Arpeggios</b>, a <b>sequence</b>, a <b>bass</b> and a period <b>rhythm box</b>, with haze, wind, waves and <b>cosmic sounds</b> around them, all through a tape echo and a plate reverb.</li>
  <li><b>Play along</b> on the keys in eight sounds, always in the song's scale, or turn the melody off and play it yourself.</li>
</ul>
<p>There are 4,294,967,296 seeds. The song playing now is, almost certainly, one nobody has heard before.</p>
<p class="small">To go back to the official firmware, use "Back to the stock firmware" in the installer, or
M-VAVE's own updater, M-UPGRADE, from <a href="https://www.m-vave.com/download">m-vave.com/download</a>.
M-VAVE and FM-1 are trademarks of their owners. ESTELA is not affiliated with M-VAVE.</p>
</main>
</body>
</html>
"""


def main(pkg, version, out):
    pkg, out = Path(pkg), Path(out)
    raw = pkg.read_bytes()
    product = product_of(raw)
    if not re.fullmatch(r"FM-1_351\d{6}", product):
        raise SystemExit(f"{pkg}: identity {product!r}: make a release build (./build.sh --release X.Y)")
    if b"FELUCCA-LOADER-1" not in raw:
        raise SystemExit(f"{pkg}: no update loader in it")
    name = f"estela-{re.sub(r'[^A-Za-z0-9.-]', '-', version)}.fwsc"
    if out.exists():
        shutil.rmtree(out)
    for d in ("install", "manual", "firmware"):
        (out / d).mkdir(parents=True)
    shutil.copy(pkg, out / "firmware" / name)
    # the installer: fm1-base's page, filled in from app/fm1.toml
    conf = read_conf(SRC / "app" / "fm1.toml")
    page = (BASE / "web" / "installer.html").read_text(encoding="utf-8")
    lib = "\n".join(strip_module((BASE / "web" / f).read_text(encoding="utf-8"))   # (fm1ota.js asks fm1ports.js's)
                    for f in ("fm1ports.js", "fm1pkg.js", "fm1ota.js"))
    # m-bootloader (MIT), which the installer offers to install after ESTELA, with its licence (as fm1-base's make_site)
    boot = BASE / "web" / "m-bootloader" / f"fm1-uboot-{MBOOT_VERSION}.fwsc"
    boot_name = f"m-bootloader-{MBOOT_VERSION}.fwsc"
    shutil.copy(boot, out / "firmware" / boot_name)
    shutil.copy(BASE / "web" / "m-bootloader" / "LICENSE", out / "firmware" / "m-bootloader-LICENSE.txt")
    meta = json.dumps({"version": version, "product": product, "pkg": "../firmware/" + name,
                       "backup": bool(conf.get("backup")),
                       "boot": {"pkg": "../firmware/" + boot_name, "version": MBOOT_VERSION,
                                "sha256": hashlib.sha256(boot.read_bytes()).hexdigest()}})
    for mark in ("/*LIB*/", "/*META*/", "/*APP*/"):
        if page.count(mark) != 1:
            raise SystemExit(f"base/web/installer.html must contain {mark} once")
    for key, val in (("NAME", "ESTELA"), ("REPO", REPO), ("REPO_SHORT", re.sub(r"^https?://", "", REPO)),
                     ("LICENSE", conf.get("licence", "MPL-2.0")), ("CREDITS", " " + conf.get("credits", ""))):
        page = page.replace("{{" + key + "}}", val)
    # the firmware's own steps around an install (fm1.toml install_app; base/web/installer.html APP): ESTELA has none
    app_js = (SRC / "app" / conf["install_app"]).read_text(encoding="utf-8") if conf.get("install_app") else "null"
    (out / "install" / "index.html").write_text(page.replace("/*LIB*/", lib).replace("/*META*/", meta)
                                                .replace("/*APP*/", app_js), encoding="utf-8")
    # the manual (a complete page; its images beside it)
    subprocess.run([sys.executable, str(BASE / "tools" / "manual_html.py"), str(SRC / "docs" / "MANUAL.md"),
                    str(out / "manual" / "index.html"), "--name", "ESTELA", "--repo", REPO,
                    "--tagline", conf.get("tagline", "")], check=True, capture_output=True)
    shutil.copytree(SRC / "docs" / "img", out / "manual" / "img")
    (out / "cheat").mkdir()
    subprocess.run([sys.executable, str(BASE / "tools" / "manual_html.py"), str(SRC / "docs" / "CHEATSHEET.md"),
                    str(out / "cheat" / "index.html"), "--name", "ESTELA", "--repo", REPO,
                    "--tagline", conf.get("tagline", "")], check=True, capture_output=True)
    # the landing page and its screenshots
    shutil.copytree(SRC / "docs" / "img", out / "img")
    (out / "index.html").write_text(LANDING.replace("__VERSION__", html.escape(version)).replace("__PKG__", name)
                                    .replace("__REPO__", REPO), encoding="utf-8")
    emu = SRC / "app" / "build" / "emu"
    if not (emu / "app.wasm").exists():
        raise SystemExit("no app/build/emu/app.wasm: run ./build.sh --web (needs Emscripten)")
    shutil.copytree(emu, out / "emu")
    # the screen reader's words files (fm1-reader): every one ever made, for the devices that point at them
    shutil.copytree(SRC / "app" / "web" / "words", out / "words")
    shutil.copytree(BASE / "web" / "fonts", out / "fonts")   # the emulator's fonts (../fonts/fonts.css, fm1-base 61ab59e)
    (out / ".nojekyll").write_text("")
    print(f"site: {out}: index.html, install/ ({product}), manual/, cheat/, emu/, words/, firmware/{name} ({len(raw)} B)")


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    main(*sys.argv[1:4])
