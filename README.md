# ESTELA for the M-VAVE FM-1

ESTELA turns the M-VAVE FM-1 into a generative space ambient machine. Switch it on and it composes and plays songs by
itself, one after another, without end: a string machine through a phaser, a singing lead melody, a bass, arpeggios
and a low sequence, a period rhythm box, and the space around them, with noise, wind, waves, sweeps and cosmic
sounds, all through a tape echo and a plate reverb.

Each song is written from a seed with the rules of melody, harmony and form: it has verses, choruses and a bridge, a
melody that asks and answers, and a theme that comes back. No two seeds give the same song, and the same seed always
gives the same song back, so a song you like can be saved and played again. With over four billion seeds, hearing
every song of a single style would take about 35,000 years of listening, day and night.

![The Voyage](docs/img/screen-voyage.png) ![The Mix](docs/img/screen-mix.png) ![The Arpeggios](docs/img/screen-arpeggios.png)

- **Try it in the browser**: [carloslpf.github.io/estela](https://carloslpf.github.io/estela/)
- **Read the manual**: [docs/MANUAL.md](docs/MANUAL.md), or the one-page [cheat sheet](docs/CHEATSHEET.md)
- **Download the firmware file**: [the latest release](https://github.com/carloslpf/estela/releases/latest)

## In short

| | |
|---|---|
| Just listen | It plays from the moment it starts; each song leads into the next |
| EDIT | A new song now; hold a key while pressing it, a new song in that key |
| ALGORITHM | The style of the songs to come: Ethereal, Pulse, Hypnotic, Drift, Chant, at random, or suites |
| OCT− / OCT+ | Back and forward through the last 8 songs |
| Keys | Play along: your notes stay in the song's scale; eight sounds, or play the melody yourself (Mix, Melody, Sound: You) |
| SAVE | Press: the Logbook of favourites; hold: save the song playing |
| REC | Freeze: the song holds its chord; again, it goes on |
| HOME · ENV · ARP · LFO · SEQ · FX · GLO | The pages: Voyage, Mix, Arpeggios, Bass, Sequence, Atmosphere, Settings |

Hold any button for a second and a card says what it does.

## Installing

ESTELA is a `.fwsc` file for the FM-1, installed like other FM-1 firmwares built on fm1-base: with fm1-base's
installer (`python3 base/tools/fm1_install.py estela.fwsc`, over USB) or another FM-1 firmware installer.

Installing it is at your own risk. To install another firmware later, M-VAVE's own included, connect the FM-1 over USB
with ESTELA running and use your installer (M-Flasher, or a web installer); if it does not start, hold REC while
switching on for the chip's own update mode. An FM-1 that fails to
start twice in a row comes up in fm1-base's safe mode.

## Building and testing

ESTELA is an app on [fm1-base](https://github.com/charlesvestal/fm1-base) (`base/`, a git submodule); clone with
`--recursive`. The toolchain and prerequisites are in [BUILDING.md](BUILDING.md):

```
sh tests/run_tests.sh                                  # the engine, the app in a simulator
./build.sh                                             # app/build/estela.fwsc
python3 base/tools/fm1_install.py app/build/estela.fwsc   # install it over USB
```

`app/build/host/estela_host SCRIPT OUTDIR` runs the whole app on a computer from a script
(`tests/scenarios/*.amb`), with audio and screenshots coming out.

## Credits

ESTELA is by Carlos Lopez-Paez. It is a fork of [AMB-1](https://github.com/charlesvestal/fm1-amb) by Charles Vestal, whose engine, screen, tape
echo, plate reverb and simulator it keeps. Its CPU guard follows [SAMSARA](https://github.com/tomorrowsman/fm1-samsara)
by Tomorrow's Man. It is built on [fm1-base](https://github.com/charlesvestal/fm1-base) and
[felucca-bsp](https://github.com/hugelton/felucca-bsp), from [Felucca](https://github.com/hugelton/Felucca) by Leo
Kuroshita (Hügelton Instruments). The reverb is Jon Dattorro's plate; the rhythms use Godfried Toussaint's Euclidean
rhythms. MPL-2.0; see [LICENSING.md](LICENSING.md) and [NOTICE](NOTICE).

M-VAVE and FM-1 are trademarks of their owners. ESTELA is not affiliated with M-VAVE, Hügelton Instruments or the
authors of AMB-1 and SAMSARA.
