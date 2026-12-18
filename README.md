# WAVE

**A wavetable groovebox firmware for the M-VAVE FM-1.** Pads, leads, basses and drums made of wavetables, each sound with its own moving picture on the screen. By Kiframe. Free and open source (GPL-3.0).

**[Play it in the browser](https://kiframe.github.io/wave-fm1/emu/)** · **[Manual](https://kiframe.github.io/wave-fm1/manual/)** (English and Spanish)

WAVE is a fork of [SLOOP](https://github.com/isod89/sloop-fm1) by isod89, which is based on [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita / Hügelton Instruments. The sequencer, the audio engine, the storage and the update loader underneath are theirs; SLOOP's own README is kept as [SLOOP-README.md](SLOOP-README.md). Thank you both.

<p><img src="docs/wave/v0-1.png" width="240" alt="A pad"> <img src="docs/wave/v1-1.png" width="240" alt="A lead"> <img src="docs/wave/L1.png" width="240" alt="A bass"></p>
<p><img src="docs/wave/m-seq1.png" width="240" alt="SEQ"> <img src="docs/wave/m-dseq.png" width="240" alt="SEQ on the drums"> <img src="docs/wave/m-scl.png" width="240" alt="ESCALA"></p>

> **Status: 0.5.2, an early beta.** Tested on one FM-1 (see [Tested](#tested)). Install at your own risk. The words on the screen are in Spanish.

## What it is

- **Four tracks**: a bass, a pad, a lead and a drum track. ALGORITHM picks the track, PRESETS its sound.
- **A wavetable engine** (eight tables, POS, WARP, a filter with its own envelope) with eighteen sounds, and **wavetable drums**: kick, snare and hat, each a piece you can tune.
- **Seven effects a track**, a page each: ECO, REVERB, CHORUS, PHASER, SATURADOR, DRUM BOOST, RING MOD. The sound's picture bends with the effect.
- **A sixteen-step sequencer on the white keys**, arpeggiator, scales and one-key chords, LFO, a LIVE page with mutes, solos and beat repeats, and sixteen places to save.

## The controls

| Control | What it does |
| --- | --- |
| ALGORITHM | The track: bass, pad, lead, drums |
| PRESETS | The sound of the track (on the drums: the kit) |
| SELECT | The tempo |
| HOME | The sound's picture, then its wave with KNOB 1..4 (POS, WARP, CUT, MOVE); out of any page |
| SEQ | The sixteen white keys are the steps: a key writes a step, the same key again clears it. KNOB 1..4: note, length, level, repeats. On the drums the first three black keys pick kick, snare or hat |
| ARP | Mode, rate, octaves, gate |
| SCL | Root, scale, chord, transpose |
| LFO | Rate, amount, shape, destination |
| EDIT | Table, drive, width, picture |
| FX | The effects, a page each: tap again for the next |
| ENV | The envelope, then the filter |
| GLO | LIVE: white keys 1..4 mute, 5..8 solo, 9..12 repeat the beat while held; KNOB 1..4 filter, resonance, echo, crush |
| SAVE | Sixteen places on the white keys; SAVE again switches between saving and opening (stop first) |
| PLAY | Start and stop. Stopping also lets go the latched arpeggios of every track |
| REC | Stopped: four beats counted in, then it records what you play. Held: clears the track; held on: clears all four. EDIT + OCT- undoes |

Holding HOME still opens SLOOP's menu (lights, MIDI, USB).

## Install

Download `wave-0.5.2.fwsc` from the [releases](../../releases) and install it with the installer of [The Firmware Hub](https://thefirmwarehub.com) or with `python3 tools/fm1_install.py wave-0.5.2.fwsc`. The package carries the update loader: you leave WAVE the same way, by installing any other firmware.

WAVE answers as `FM-1_73003`. It knows both flash chips (P25Q80 `0x856014` and UC25HQ80 `0xB36014`), as SLOOP 2.8.5 does.

**What it writes.** WAVE keeps its settings, four projects and the working project where SLOOP keeps them, and SAVE's places 5 to 16 at `0xA0000..0xB7FFF`, where SLOOP keeps the first user sample set.

## Tested

On one FM-1 (P25Q80), 18 December 2026: installed over USB from another firmware (KIFRAME, built on fm1-base), left again to that firmware, and installed back. Not tested from M-VAVE's V15, and not on a unit with the UC25HQ80 flash.

## Build

As SLOOP: see [BUILDING.md](BUILDING.md). `python3 tools/build.py` writes `build/felucca.fwsc`. The WAVE parts are `firmware/src/eng_phase.c` (the engine), `wave_drum.c`, `wave_fx.c`, `wx.h`, `ui_wave.c`, `ui_wview.c`, `ui_wpage.c`, `ui_wmore.c`, and `tools/gen_wt.py`, `gen_wave_drums.py`, `gen_wave_samples.py`.

## Sounds

WAVE's wavetables and drum pieces are made by its own tools (`tools/gen_wt.py`, `tools/gen_wave_drums.py`): no recordings. The repository also keeps SLOOP's sample sets as SLOOP has them: `assets/samples-cc0` (Versilian Studios VSCO-2 CE and VCSL, Sonic Pi: CC0 1.0, see `ATTRIBUTION.txt` there) and `assets/hiphop-pack` (the same CC0 sources, and a Wurlitzer EP200 by Greg Sullivan, CC BY 3.0, see `CREDITS.txt` there).

## Licence

GPL-3.0-only, as SLOOP and Felucca: [LICENSE](LICENSE), [LICENSING.md](LICENSING.md), [LICENSES](LICENSES). Copyright (C) 2026 Leo Kuroshita / Hügelton Instruments (Felucca), isod89 (SLOOP), Kiframe (WAVE).
