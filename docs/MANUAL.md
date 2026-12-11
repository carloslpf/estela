# ESTELA manual

ESTELA is a generative space ambient firmware for the M-VAVE FM-1. It writes songs and plays them, one after another,
for as long as it is on. You can just listen, steer what comes next, play along on the keys, mix the layers and keep
the songs you like.

## Contents

- [Listening](#listening)
- [The songs](#the-songs)
- [Controls](#controls)
- [The pages](#the-pages)
- [The Logbook: favourites](#the-logbook-favourites)
- [Playing along](#playing-along)
- [MIDI and USB](#midi-and-usb)
- [Updating and going back](#updating-and-going-back)

## Listening

Switch the FM-1 on and ESTELA starts a song. When it ends, the next one begins, prepared while the last one played.
Turn the MASTER knob for the volume; headphones or speakers on the FM-1's output.

PLAY pauses and starts again. Nothing else is needed.

## The songs

Every song comes from a **seed**, the eight-character code at the top of the screen (for example `48DAB3E2`). The seed
decides everything: the key and the mode, the tempo, the time signature, the form, the chords, the melody, the
sounds and the arrangement. The same seed always gives the same song.

There are 4,294,967,296 seeds (2 to the power of 32), and each style and variety reads them in its own way. The
songs last about four and a quarter minutes on average, so listening to every song of just one style, day and night
without a break, would take about 35,000 years. The song playing now is, almost certainly, one nobody has heard
before.

A song has a form, like a song with words: an intro, verses, choruses, a bridge and an ending. Its melody asks and
answers in phrases; the chorus brings its own; the theme can come back changed in the last verse. The layers are:

- **Pad**: a string machine through a phaser, playing the chords.
- **Melody**: a singing lead in one of several voices, with a second voice that imitates it or answers it in the
  choruses.
- **Bass**: the chords' bass notes, sometimes held as a pedal.
- **Arpeggios**: up to three (low, mid, high), each with its own pattern.
- **Sequence**: a low step sequence that drives the song along.
- **Percussion**: a period rhythm box, in the rhythmic styles.
- **Noise and cosmic sounds**: haze, wind, waves, rising and falling sweeps, and cosmic sounds (lasers, chirps,
  meteors, probes, long tones on the song's key).

All of it goes through a tape echo and a plate reverb.

### Styles

Turn **ALGORITHM** to choose the style of the songs that come next. The song playing finishes first.

| Style | What it is |
|---|---|
| RANDOM | Any style, chosen by the seed |
| ETHEREAL | Slow and floating, the strings and the melody in front (about 60 to 72 BPM) |
| PULSE | Rhythmic: percussion, sequence and arpeggios (about 90 to 110 BPM) |
| HYPNOTIC | A sequence that never stops, a slowly changing groove (about 96 to 116 BPM) |
| DRIFT | Very slow, wide chords, more space than melody (about 54 to 62 BPM) |
| CHANT | Slow and singing: the melody leads, other voices answer it, and its theme always comes back (about 66 to 80 BPM) |
| SUITES | Every song is a suite: three movements (sometimes four) that share a key, a tempo and a theme |
| SOMETIMES SUITE | Mostly single songs, now and then a suite |

### Variety

**Variety** (on the Settings page, GLO) sets how adventurous the writing is:

- **Classic**: the first generator, simpler and steadier songs. No suites.
- **Medium**: more forms, characters and surprises.
- **Adventure**: the most variety: more surprises (such as a key change), more kinds of melody, suites more often.

## Controls

| Control | What it does |
|---|---|
| PLAY | Pause / play |
| EDIT | A new song now, at random. Hold a key while pressing EDIT: a new song in that key. In the Logbook: name a favourite |
| REC | Freeze: the song stays on its chord, the space rings on. Again: it goes on |
| OCT− | The previous song (the last 8 are kept) |
| OCT+ | The next one in that history; after the last, a new song |
| SAVE | Press: open the Logbook (press again to leave it). Hold: save the song playing and your knob settings as a favourite |
| ALGORITHM | The style of the songs to come |
| PRESETS | On Mix and Arpeggios: the volume of what SELECT picked. In the Logbook: choose a favourite |
| SELECT | On Mix and Arpeggios: pick a layer. In the Logbook: move through the list. With HOME held: the tempo |
| KNOB 1–4 | The four values shown at the bottom of each page |
| HOME · ENV · ARP · LFO · SEQ · FX · GLO | The pages (below) |
| Keys | Play along over the song (see [Playing along](#playing-along)) |

Hold any button alone for a second and a card on the screen says what it does.

![A help card](img/screen-help.png)

## The pages

Every page shows, at the top, its name, the song's key and mode, the seed and the battery; under it, the style, the
tempo, the time signature, and what is special about the song (THEME: the theme comes back; ARCH or GROW: its form;
MOD: it changes key; SUITE 2/3: the movement of a suite).

### Voyage (HOME)

![The Voyage](img/screen-voyage.png)

The song as a voyage. The chord playing is in the middle; its notes are planets on the circle. Along the bottom, the
route of the song: a symbol for each part (a cross for the intro, planets for verses and choruses, a ring for the
bridge, a halo for the ending), the part playing lit and underlined, and the ship moving along it. The part's name is
on the right.

| Knob | |
|---|---|
| Bright | How bright the whole song sounds |
| Density | How busy the arpeggios, sequence, percussion and space sounds are |
| Drift | Slow random movement: tape wow, detuning, a living echo |
| Space | How much reverb |

### Mix (ENV)

![The Mix](img/screen-mix.png)

A mixer with a bar for each layer: pad, melody, bass, arpeggios, sequence, noise, cosmic, percussion, and your keys.
**SELECT** picks a layer, **PRESETS** sets its volume (the white bar, KEY, is your keys), and the four knobs become that layer's own:

| Layer | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
|---|---|---|---|---|
| Pad | Level | Attack | Bright | Ensemble |
| Melody | Sound | Bright | Echo | Vibrato |
| Bass | Level | Octave | Glide | |
| Arpeggios | Timbre | Filter | Octave | Echo |
| Sequence | Timbre | Filter | Echo | |
| Noise | Level | Filter | Echo | Reverb |
| Cosmic | Level | Filter | Echo | Pitch |
| Percussion | Level | Tone | | |
| Keys | Sound | Bright | Echo | Octave |

The melody's **Sound** is Random (the song chooses) or one voice: Theremin, Lead, Flute, Phase lead, Strings, Choir,
Modular, Metal, Flanger, PWM or Vocal; the last, **You**, is for playing the melody yourself (see
[Playing along](#playing-along)). The arpeggios' and sequence's **Timbre**: Random, Saw, Berlin, Bubble, Pulse,
Organ or Metal. Your keys' **Sound**: Saw, Organ, Soft, Pulse, Lead, Piano, Strings or Flute; their **Octave**, −2 to +2.

### Arpeggios (ARP)

![The Arpeggios](img/screen-arpeggios.png)

The arpeggios, and the chord's notes going round. On the left, the volume of each arpeggio: **SELECT** picks low, mid
or high, **PRESETS** sets its volume. A grey bar is an arpeggio that is not playing in this song. Below, the style and
timbre of the arpeggio and of the sequence in this song.

Knobs: Level, Filter, Octave, Echo.

### Bass (LFO)

![The Bass](img/screen-bass.png)

Knobs: Level, Octave, Glide.

### Sequence (SEQ)

![The Sequence](img/screen-sequence.png)

Knobs: Sequence (its level), Percussion (its level), Tone (the percussion's tone).

### Atmosphere (FX)

![The Atmosphere](img/screen-atmosphere.png)

The space around the song: an aurora for the noise layers and the cosmic sounds as they fly by, with their names.

| Knob | |
|---|---|
| Echo | How much tape echo |
| Echo time | The echo's length, in beats: 1/4., 1/2, 1/2., 1 bar, 2 bars, 4 bars |
| Reverb | How much plate reverb |
| Size | The plate's size |

### Settings (GLO)

![Settings](img/screen-settings.png)

| Knob | |
|---|---|
| Variety | Classic, Medium, Adventure (see [Variety](#variety)) |
| Tune | Fine tuning, ±50 cents |
| MIDI | MIDI out on or off |
| Lights | Yes: the keys light up with the scale and the unlit buttons glow. Keys: only the keys. No: off |

### Frozen

![Frozen](img/screen-frozen.png)

REC freezes the song on its chord: FROZEN at the top. The echo and the reverb ring on. REC again and the song goes on
from where it was.

## The Logbook: favourites

![The Logbook](img/screen-logbook.png)

**Hold SAVE** for a second: the song playing goes into the Logbook with your knob settings (all of them
but Tune and MIDI out, which are yours, not the song's). In a suite, the whole suite is saved. The Logbook keeps 16
favourites.

**Press SAVE** to open the Logbook, and again to leave it. In it:

- **PRESETS** or **SELECT** chooses a row; **SEL** goes to that song (a suite starts from its first movement). The
  first row, *new seed*, starts a new song.
- **EDIT** names the chosen favourite (up to 10 letters): SELECT moves the cursor, PRESETS changes the letter, EDIT
  or SAVE keeps the name.
- **Hold SEL** to delete the chosen favourite.

The Logbook stays when you switch off. Favourites saved with an earlier version of ESTELA sound as they did when
they were saved.

## Playing along

The FM-1's keys play over the song, in their own voice (Mix, *Keys*: its sound, brightness and echo; its volume with
PRESETS). A note outside the song's scale moves to the nearest note in it, so whatever you play fits. The keys follow
the song when its key changes.

Hold a key and press **EDIT**: a new song in that key (the lowest key held).

### You play the melody

If you would rather play the melody yourself, turn the melody's **Sound** (Mix, *Melody*, knob 1) to the end: **You**.
The song's melody and its second voice fall silent and everything else plays on; your keys move to the front, near
the centre, with the melody's echo and reverb, and the melody's bar is labelled YOU. You stays when you change piece,
travel to a favourite or switch off (it is saved like Tune and MIDI: when the music is paused for a moment, or when you
save to the Logbook). Turn the knob back to any other sound and the melody returns. MIDI out still sends the song's
melody on channel 5.

## MIDI and USB

ESTELA sends what it plays as MIDI over USB (MIDI out on, in Settings):

| Channel | Part |
|---|---|
| 1 | Pad |
| 3 | Bass |
| 5 | Melody |
| 6 | Second voice |
| 7 | Arpeggio |
| 8 | Sequence |
| 9 | Low arpeggio |
| 10 | Percussion |
| 11 | High arpeggio |
| 12 | Your keys |

MIDI coming in, over USB or the TRS jack: notes on channel 1 play over the song like the keys; a MIDI clock and
start / stop drive its tempo and transport.

Over USB the FM-1 is also an audio input for the computer: the music can be recorded as it plays.

## Updating and going back

To install another firmware, ESTELA's next version or M-VAVE's own, connect the FM-1 over USB with ESTELA running
and use your firmware installer (M-Flasher, or a web installer): it reaches the FM-1 by itself. If ESTELA does not
start, hold **REC** while switching the FM-1 on: that is the chip's own update mode, which the rescue tools reach. If
you installed m-bootloader (M-Flasher or the web installer offer it), hold **PLAY** while switching on for its
recovery menu, and install from there.
