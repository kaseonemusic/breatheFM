# BreatheFM for the M-VAVE FM-1

BreatheFM turns the M-VAVE FM-1 into a breathwork instrument. Generative ambient music follows a breath
pattern, or a whole session from The Breath Grid by Casey McCune (Explore With Casey): arrival, rounds, release,
hold, recovery, space and integration, every change on an 8-bar line.

**A fork of [AMB-1](https://github.com/charlesvestal/fm1-amb) by Charles Vestal**, from its version 1.3.2. The
sounds, the pages and the platform are AMB-1's. BreatheFM adds the breath: the session engine, the pad rising
and falling with the breath, Ocean and Voice breath sounds, the tide, and the breath pages.

- **Try it in your browser:** <https://kaseonemusic.github.io/breatheFM/> (built on every push)
- **Working notes:** [docs/BREATHGRID.md](docs/BREATHGRID.md)
- **AMB-1's own README:** [docs/AMB-1-README.md](docs/AMB-1-README.md)

## On the FM-1

| | |
|---|---|
| HOME | **Breath**: Session, Pattern, Round (breaths in a round), Break; with a session: Session, Mood, Binaural, State. Again: AMB-1's Garden |
| ENV | The Pad (Colour: Rhodes, Voices, Choir, Strings, Glass, Warm, Dark, Dub, Poly, Hollow, Supersaw, Sine). Again: **Breathing**: Sound (Off, Ocean, Voice, Noise), Level, Dip, Focus. A third time: **Envelopes**: Pad in, Pad out (how the pad follows the breath), Drone in, Drone out |
| ARP | The Bells (Level, Density, Tone, Sound). Sound has two lists by pace: ambient Bell, Flute, Kalimba, Handpan, Glass; dance (90+) Piano, E.Piano, Organ, Pluck, Stab. Again: **Journey**: Mood, Rounds (Same, Chords, Piece), Morph (a new piece over bars), Shape. At the dance paces (90+), again is the **Loop** page instead: Level, Length (1, 2, 4, 8 bars), Snap (Free, 1/16), Garden (Rest or Play under the loop); Journey stays on SELECT |
| FX | The Space. Again: **Binaural**: Level, Carrier (Hz), State (Delta to Gamma), Movement |
| Keys, MIDI in | Play the bells on every page (F4 up with Bell oct; a MIDI keyboard or an arp as sent). The lit keys are the scale |
| GLO | Setup (Root, Tune, MIDI out, **Snap in**: MIDI notes onto the scale; held: the fourth knob is Lights); held + a key: that note in or out of the scale (the root stays). Again: **Tide**: Tide (Round or bars), Depth, Pump (a sidechain dip on each beat), Clock in (As sent, Half) |
| Garden | Pace (45 to 72 ambient; 90 to 144 the same breath at half, with a dance groove), Evolve, Motion, Drift |
| REC | On the Loop page: records what the keys play from the next bar, for the loop's length, then plays it back; again while it plays: overdubs a pass; held 1.2 s: clears it. Elsewhere, in a round: ends it on the breath (in, a pause, a long out). Otherwise Freeze |
| LFO | The **Pad LFO**: Rate (a breath, or 1 to 64 bars), Depth, Shape (Sine, Triangle, Saw, Square, Random, Drift), Target (Filter, Level, Pan, Pitch). Again: the **Drone LFO** (the bass): Target Cutoff, Pitch, Level, Drive |
| SEQ | The **Pulse**: Level, Hits (in the groove: **Kit**: House with clap and shaker, Organic with a softer clap, shaker and congas, Plain), Swing, Hats. Again: the **Bass**: Level, Sound (ambient: Drone, Fifths, Sine; groove: Saw, Square on the off-beat, Sub held; at any pace: Warm, Reese, Pulse, Organ, Rumble drones), Octave, Glide |
| (SELECT) | **Noise**, after Binaural: Level, Type (White, Rain, Wind, Ocean), Soft (darker and smoother), Move (how much it rises and falls with the breath). Ambient only: silent in the groove |
| SELECT | Steps through the pages: Breath, Breathing, Binaural, Pad, Bells, Bass, Pulse, Space, then the settings (Journey, Tide, Garden, Setup) |

Sessions: the fourteen templates of The Breath Grid (One Round to Ceremony 120) and Endless. A pattern on its
own: 4/8, 2/4, 4/4, 2/2, 1/1, .5/.5, changing at the bottom of a breath. Tempo is the breath tempo: at 60 a beat
is a second. With a 120 BPM clock from another device, set Clock in to Half.

Installing firmware is at your own risk. M-VAVE's own firmware can be put back (AMB-1's BUILDING.md, Install).

## Building

As AMB-1 ([BUILDING.md](BUILDING.md)), with `breathefm` for `amb` in the file names. GitHub builds both on every
push to main: the browser version (`.github/workflows/pages.yml`, published on GitHub Pages) and the FM-1 package
(`.github/workflows/firmware.yml`, in the run's "packages" artifact).

The session templates live in `sessions/breath_grid_templates.json`; `python3 tools/gen_sessions.py` checks them
against the grid's rules and writes `app/dsp/sessions.h`.

## Credits and licence

BreatheFM stands on AMB-1 by Charles Vestal, and every credit of AMB-1's stands here. Built on
[fm1-base](https://github.com/charlesvestal/fm1-base) and [felucca-bsp](https://github.com/hugelton/felucca-bsp),
from [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments). The development
workflow is SAMSARA's (Tomorrow's Man). MPL-2.0, file by file; see [LICENSING.md](LICENSING.md).

M-VAVE and FM-1 are trademarks of their owners. BreatheFM is not affiliated with M-VAVE or Charles Vestal.
