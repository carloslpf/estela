# ESTELA licensing

ESTELA is free software under the **Mozilla Public License 2.0** (`MPL-2.0`, full text in `LICENSE`), file by file.
If you change one of its files and share the result, share that file's source under the MPL. Every source file says
whose it is and its licence in its header (`SPDX-License-Identifier: MPL-2.0`).

ESTELA is a fork of [AMB-1](https://github.com/charlesvestal/fm1-amb) by Charles Vestal (MPL-2.0, from commit
`9157f76`, version 1.3.3). AMB-1's files that ESTELA changed keep Charles Vestal's copyright header and add ESTELA's.
It is built on [fm1-base](https://github.com/charlesvestal/fm1-base) and
[felucca-bsp](https://github.com/hugelton/felucca-bsp) (`base/`), both MPL-2.0, unchanged.

## Where the code comes from

| What | Origin | Licence |
| --- | --- | --- |
| The song generator (`app/estela/`: melody, harmony, form, arrangement, suites), the string machine, the space layers and cosmic sounds, the melody voices, the arpeggios and sequence, the percussion, the keyboard voice (`app/dsp/estela_*.c`), the glue (`app/estela_glue.c`), and ESTELA's changes to the files below | ESTELA, the ESTELA authors | MPL-2.0 |
| `app/` (`app.c`, `app.h`, `ui.c`, `project.c`, `host.c`, `dsp/amb.c` with its Dattorro plate from FoMni-1, its tape echo, FM bells, bass and Euclidean rhythms), `web/app/`, `tests/`, `tools/` | [AMB-1](https://github.com/charlesvestal/fm1-amb), Charles Vestal | MPL-2.0 |
| The CPU guard (`en_load`, `en_overload` in `app/dsp/estela_cuerdas.c`): stepwise shedding when the load is high | [SAMSARA](https://github.com/tomorrowsman/fm1-samsara), Tomorrow's Man (a fork of AMB-1) | MPL-2.0 |
| The platform: `base/` (boot, USB and USB audio, MIDI, storage, the update path, screen, panel, screen reader, host simulator, build and install tools) | [fm1-base](https://github.com/charlesvestal/fm1-base) and [felucca-bsp](https://github.com/hugelton/felucca-bsp), from [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments); see `base/LICENSING.md` for every part | MPL-2.0 |

## Algorithms and ideas

Written anew from published descriptions, credited here:

- The plate reverb: Jon Dattorro, "Effect Design, Part 1: Reverberator and Other Filters", JAES 45(9), 1997 (AMB-1's
  code, from FoMni-1).
- Euclidean rhythms: Godfried Toussaint's reading of Bjorklund's algorithm (AMB-1's code; ESTELA's percussion and
  arpeggio gates use the same idea).
- The pink noise filter of the space layers: Paul Kellet's "economy" filter, as published on musicdsp.org.
- The melody rules (small steps, a turn after a leap, a pull back to the middle): the melodic expectancy research
  of Eugene Narmour (the implication-realization model, 1990), E. Glenn Schellenberg (1997) and Paul von Hippel and
  David Huron (2000).
- General music theory (harmonic function, song form, question and answer phrases, sequence, imitation,
  suspensions, pedal points) and general techniques of electronic music (step sequencers, arpeggiators, tape echo,
  string machines with a phaser, noise sweeps). No melody, chord progression, pattern, sequence or sample of any
  recording is stored in ESTELA: every song is made by rules from a seed.
- A clean-room note: ideas only, no code, were taken from other FM-1 firmwares under the GPL.

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| Fonts: Barlow Semi Condensed (The Barlow Project Authors), Terminus (Dimitar Toshkov Zhekov) | SIL OFL 1.1 | `base/assets/fonts/` (their licence texts are there) |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` are read from your SDK checkout at build time and placed in the firmware package; no SDK files are in this tree | Apache-2.0 (as `base/LICENSING.md` states) | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |

A released `.fwsc` therefore carries MPL-2.0 code, the two OFL fonts and three Apache-2.0 files of JieLi's SDK. A
release ships with `LICENSE`, `NOTICE`, `base/LICENSES/Apache-2.0.txt` and the two font licences.

## Trademarks

"M-VAVE" and "FM-1" are trademarks of their respective owners, used here only to say what hardware ESTELA runs on.
"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments. ESTELA is independent firmware; it is not
affiliated with, endorsed by or supported by M-VAVE, Hügelton Instruments, the authors of AMB-1 or SAMSARA, or anyone
else named here.

## Radio

ESTELA never enables the Bluetooth / Wi-Fi radio of the hardware.
