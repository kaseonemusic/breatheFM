# BreatheFM: working notes

BreatheFM (working name while it was built: the Breath Grid fork).

A fork of AMB-1 1.3.2 by Charles Vestal (MPL-2.0) for breathwork sessions, by Casey McCune. This file tracks what
the fork adds. AMB-1's own docs stand as they are.

## Milestone 1: the pad on the breath (done)

- `app/dsp/breathgrid.c/.h`: breath patterns (4/8, 2/4, 4/4, 2/2, 1/1, .5/.5), the 14 session templates from The
  Breath Grid plus Infinite, and the breath's shape. Pure code, tested on its own (`tests/host/breathgrid_test.c`).
- `sessions/breath_grid_templates.json` is the source of the templates. `python3 tools/gen_sessions.py` turns it into
  `app/dsp/sessions.h` and checks the grid's rules (blocks end to end, whole breaths, 4/8 and 2/4 in 24-bar steps).
- The pad: when a pattern or a session is on, all four pad voices follow one breath. The level rises on the inhale
  and falls on the exhale, then the voices take their next chord notes at the bottom of the breath. Free blocks
  (arrival, space, integration) keep AMB-1's own free breathing.
- Release: deep inhale over 5 beats, held 2, out over 6, then down to the hold level. Hold: low and still. Recovery:
  inhale over 4 beats, held 10, let go.
- The pulse plays in rounds only while a session runs. Arrival, holds, space and integration have no rhythm.
- A pattern chosen by hand changes at the bottom of the current breath (from Free: on the next bar).
- Tempo is the breath tempo: 60 BPM means a beat is a second.

New parameters (after AMB-1's, so its pieces are unchanged; the player's, not the piece's):

| # | Name | Range | What |
|---|---|---|---|
| 28 | Session | 0..15 | 0 off, 1..14 the templates (T1..T14), 15 Infinite |
| 29 | Breath | Free, 4/8, 2/4, 4/4, 2/2, 1/1, .5/.5 | the pattern when no session runs |
| 30 | Swell | 0..100 | how high the inhale takes the pad |
| 31 | Dip | 0..100 | how much the pad breathes: how far the exhale lets it fall (0: the pad sits still; 100: to silence). The same whatever the Sound |
| 40 | Round (Breaths) | Always, 10..80 | no session: the breaths in a round |
| 41 | Break | 8..48 bars | no session: the break after a round (then to the next 8-bar line) |
| 32 | Shape | Breath, V, U | Breath (default): matched to Casey's own 4/4 breath, an onset at the start of the inhale, a rise to the top, then straight down through the exhale. V: straight lines. U: rounded over the top (soft, hard to follow) |
| 33 | Sound | Off, Ocean, Voice, Noise | what carries the breath (default Ocean). Off: the pad's own swell only. Noise: plain air with Voice's loudness curve. Ocean: a wave in on the inhale, its wash out on the exhale, quiet through holds. Voice: a breath after Casey's (a nasal hiss in, a "haa" out), silent through holds. The pad breathes as much as Dip says, apart from this |
| 34 | Breath lvl | 0..100 | the Ocean or Voice level (a gentle curve: 60, the default, sits about 12 dB under the music; 100 about 3 dB under) |
| 35 | Tide | Round, 8, 16, 32, 64 bars | the breath's own slow breathing. Round: one swell per round (full at its start and end, an ebb between; a round's patterns count as one). Outside a session, Round means 32 bars |
| 36 | Tide depth | 0..100 | how far it ebbs (50: to half). With Sound Off it ebbs the pad's dip instead: the breath gets shallower mid-round |
| 38 | Focus | 0..100 | (was Air) the breath sound's edge: up, its filters narrow and ring, and it sits more present (about +4 dB at 100); down, wide and soft. The pad's shimmer is now fixed at the old Air 50 |
| 37 | Tide on | Breath, All | All: the music follows the tide too, at 40% of the depth |

Endless: see Milestone 4b below.

## Milestone 1b: the Breath curve and the breath's sound (done)

- The Breath curve comes from a recording of Casey breathing 4/4 (nose in, mouth out). The breath is loudest
  just after the turn into the exhale and falls nearly straight to nothing. The inhale is quieter, with a clear
  onset. The pad keeps rising through the inhale (the intent), with that onset, and its exhale follows the
  recording (correlation 0.99 against it, 0.94 for the old U).
- Voice follows the recording's loudness at 0.97, with the inhale about a third as loud as the exhale (the
  recording: a quarter).
- A pattern asked for within a sixteenth after the bottom of a breath starts from that bottom.
- `tests/scenarios/breath_sounds.amb`: Pad, Voice and Ocean on 4/4, 4/8 and 2/2.

## Milestone 1c: in the mix, the tide, the name (done)

- Voice and Ocean sit back: about 12 and 11 dB under the music at the default level, with more of them in the
  plate. Ocean is darker (its filter opens to about 1.4 kHz, not 2.8) and mostly reverb.
- The tide (an LFO over the round): the breath sound is clear when a round starts, ebbs through the middle and
  comes back for the end and the release. Release, hold and recovery are never ebbed.
- The firmware is BreatheFM: `breathefm.fwsc`, `breathefm_host`, USB names, the splash. Identity `FM-1_444` is a
  placeholder: check it's free on The Firmware Hub before the first release.

## Milestone 1d: the pad apart, and its Air (done)

- Dip is the pad's own breathing whatever the Sound: Ocean or Voice can carry the breath with the pad still, or
  breathing gently, or fully.
- Air (default 50): a synthesized shimmer (the octave and twelfth blooming near the top of the inhale) and the
  pad opening on the inhale, closing on the exhale. Above 900 Hz the Rhodes pad has 7x the energy at the top of
  the inhale as at the end of the exhale (3x without Air), the Voices pad 12x (1x). No pitch-shift reverb: the
  FM-1's CPU is the limit.
- `tests/scenarios/pad_air.amb`: Air 0, 50, 100 on both pad colours, then Ocean with the pad at Dip 30.

## Milestone 2: the pages (done)

- It opens on the **Breath** page: Session, Breath, Sound, Level, with the breath on the screen (the session's
  name, the block big, the pattern and breaths a minute, a circle growing on the inhale and shrinking on the
  exhale, the eight bars of the phrase, the time left).
- A second press goes to the other page of a button: HOME Breath / Garden, ENV Pad / **Breathing** (Swell, Dip,
  Shape, Air), GLO Setup / **Tide** (Tide, Depth, Moves, Clock in). SELECT steps through all ten from Breath.
- Clock in, Half: a 120 BPM MIDI clock (OZMA) drives a 60 BPM breath.
- The help cards and the screen reader know the new pages.
- `tests/scenarios/breath_pages.amb`: screenshots of each.
- GitHub: `.github/workflows/pages.yml` (the browser version on GitHub Pages) and `firmware.yml` (the package).

## Milestone 3: rounds without a session, the end of a round, the look (done)

- **No session, rounds that come and go.** With a pattern on the Breath page, Breaths sets a round's length
  (Always, or 10 to 80 breaths) and Break the free breathing after it (8 to 48 bars, then on to the next 8-bar
  line). A round ends with the close: in 4 beats, a 5-beat pause, out over 7 (at 60: 4 s, 5 s, 7 s).
- **REC ends the round** at the bottom of the breath: without a session, the close and the break; in a session,
  the round's own release, hold and recovery (the session then runs on from there, shorter). Outside a round REC
  is still Freeze.
- **Breaks lean darker:** the pad's filter closes, the bells soften, the pulse rests (and the same in a session's
  space).
- **Breaths left** in the round on the screen, in sessions too.
- **The pad as the breath (Sound: Pad):** a resonant band-pass rides the breath from about 450 Hz to 2.2 kHz,
  with a breath of air through it. Level sets how much of it there is and how sharply it rings, not the pad's
  loudness.
- **Ocean and Voice quieter:** Level 70 (the new default) is where 37 was.
- **The look:** SAMSARA's night indigo and gold; the breath as the Seed of Life, one circle at the bottom of the
  exhale opening into seven at the top of the inhale (gold in, sky out, aqua held), the Flower of Life at rest when
  free.
- Pages now: Breath (Session, Breath, Breaths, Break), Breathing (Sound, Level, Dip, Air), Tide (Tide, Depth, Shape,
  Clock in). Swell and Tide on (Moves) keep their defaults (85, Breath) off the panel.

## Milestone 4: the journey, binaural, the morph (done)

- **The tempo and the breath are the player's.** A new piece no longer brings its own tempo, or resets the
  session or pattern (amb.h EN_PLAYER_PAR). The default tempo is 60. A session is restarted only when it is
  changed, not when its value is sent again.
- **Morph** (Journey page): a new piece over 8 to 64 bars (or at once). The space and tone glide; the bells, the
  bass and the pulse each fade out, take the new settings and fade back in, one after another; the pad glides and
  never fades out (it may be carrying the breath). Halfway: the new key and scale, and fresh bell loops.
- **Rounds** (Journey): Same (one sound through the journey), Chords (new chords as each round ends), Piece (the
  next piece as each round ends, by the morph, through the hold that follows).
- **Mood** (Journey; and on the Breath page with a session): darker to brighter, the pad's filter and the bells.
- **Binaural** (FX twice): Level (0 off; 50 about 24 dB under the music), Carrier (111, 136.1, 174, 222, 264, 396,
  432, 444, 528, 639, 741 Hz), State (Delta 2, Theta 4, Theta 6, Alpha 8, Alpha 10, Beta 16, Gamma 40), Movement
  (a slow swell over 8 bars and a few cents' drift of the carrier). It glides on a change, sinks to 4 Hz in a
  release, hold, recovery or close, and comes back. Dry, left the carrier, right the carrier plus the beat.
  Headphones only.
- **The Breath page with a session:** Session, Mood, Binaural, State. Without one: Session, Pattern, Round,
  Break.
- Labels: Pattern (was Breath), Round (was Breaths).

## Endless (milestone 4b)

- Endless runs the engine's own rounds, as without a session: the Breath page shows Session, Pattern, Round,
  Break. It opens with a 32-bar arrival (music only), then round 1 on the line. Choosing it with Pattern on Free
  sets 4/4. (The breath grid's own Infinite loop is kept only for its tests.)

## Milestone 4c (done)

- **The saved project's format follows the settings** (app.h PROJ_FORMAT: "BF" and their number), so a project
  saved by an earlier BreatheFM no longer loads shifted (it gave Binaural 100); it gives the defaults instead.
  Binaural's default is 0 (off).
- **The Bells page: the keys play the bells** (F4 up, with Octave), and so does a MIDI keyboard. Everywhere else
  the keys add and take out notes of the scale, as before.
- **Hats** on the Pulse page turns the other way: up is longer and fuller (the engine's Hats is the hats'
  brightness, crisper and shorter as it goes up, which sounded like less).
- The free screen: "Turn Session or Pattern to begin".

## Milestone 5: sounds, silence, Endless (done)

- **Silent until PLAY** (and after a restart).
- **The pad's colours:** Rhodes and Voices (AMB-1's), and Choir (a voice's first six harmonics), Strings (two
  saws), Glass (FM at 2:1, brightening with the breath), Warm (a soft organ). Pad page, Colour.
- **The bells' instruments:** Bell (AMB-1's), Piano, Kalimba, Marimba, Glass: two-operator FM, each its own ratio,
  brightness and length. Bells page, Sound (Octave stays on OCT- and OCT+). The generative bells and the played
  ones alike.
- **Played bells have their own level,** so the keys and a MIDI keyboard can be heard with the bells' Level at 0.
- **Endless is generative:** the next piece at the end of every round, by the Morph. Free (no session) is where
  the sounds are chosen and kept, and the journey played live; Rounds on the Journey page applies to the
  templates and Free.

## Milestone 6: Pace, Pump, Every, the knob settling (done)

- **Pace** (Garden, knob 1; HOME + SELECT): a list, not a dial: 45, 48, 50, 55, 60, 62, 64, 72 (the breath tempo,
  an ambient pulse) and 90, 96, 100, 110, 120, 124, 128, 144 (the track's tempo: the breath at half, the pulse a
  dance groove: the kick on every beat, the open hat between). So 60 and 120 breathe the same. Set before
  playing: while playing it says "Stop to change the pace". The tempo itself is no longer on the panel.
- **Pump** (Tide, knob 3): the pad and the breath sound ducked on each beat and back over 60% of it, a sidechain
  (a beat: a quarter of the track; every second at 60, twice a second at 120).
- **Every** (Journey, knob 2, with Endless): Endless morphs to the next piece every 1, 2, 3, 4, 6 or 8 rounds.
- **Session and Pattern settle:** the engine hears them a second after the knob stops, so turning through them
  starts nothing on the way; a pattern then starts on the next bar.

## The dance kick (6b)

- At the dance paces (90 to 144) the kick is its own: the chord's root two octaves down (45 to 62 Hz), dropping
  from five times that in about 5 ms, a click of noise (about 1.5 ms), a little drive, a 0.3 s body and almost no
  reverb. It falls 20 dB in about 95 ms (the ambient thump: 130 ms). The ambient paces keep AMB-1's thump.

## Trying it in the simulator

```
./build.sh --host
mkdir -p app/build/demo
app/build/host/breathefm_host tests/scenarios/breath_patterns.amb app/build/demo
app/build/host/breathefm_host tests/scenarios/session_one_round.amb app/build/demo
app/build/host/breathefm_host tests/scenarios/breath_sounds.amb app/build/demo
```

Script commands added in `app/host.c`: `par N V` (set parameter N to V) and `breathlog` (print where the session is).

## December 15 update

- **Played bells** follow the Bells page's Level (as loud as before at 100, about 12 dB down at 50).
- **Breath sound level** back up about 5.5 dB: halfway, in dB, between the first level and the quietest.
- **Sound**: Off, Ocean, Voice, Noise (default Ocean). The pad as the breath sound is gone, with its resonant
  band-pass. Off leaves the pad's own swell (Dip) as the only breath.
- **Voice and Noise follow Casey's recorded 4/4 loop** point by point (33 points each for inhale and exhale,
  stretched to the pattern): a quick onset in that thins as the lungs fill, the exhale loudest at its start and
  falling almost by steps. Each breath varies a little in level and colour, and the exhale's band falls as the air
  runs out. Envelope correlation with the loop: 0.97-0.98.
- **Focus** replaces Air on the Breathing page (same parameter slot, so saves keep).
- **SELECT order**: Breath, Breathing, Binaural, Pad, Bells, Bass, Pulse, Space, Journey, Tide, Garden, Setup.

## Groove mode, part 1 (December 17)

At the dance paces (Pace 90 and up):

- **Drift stays still**: no chord change on a timer. Chords move between rounds as Journey's Rounds says (Same: never),
  or by hand (EDIT).
- **The garden's bell loops line up with the bar**: 2 and 4 bars long (8, 16, 16, 8 steps of a beat) instead of the
  ambient primes (13, 17, 23, 29 steps), stepping on the track's beat, and a hand's lateness down to 9 ms.
- **The Loop page** (ARP again, or SELECT after Bells): Level (the bells'), Length (1, 2, 4, 8 bars; default 4),
  Snap (Free, or the track's sixteenths; default 1/16), Garden (Rest: the garden's bells rest while there's a loop;
  Play: both). REC arms it and recording starts on the next bar (a note up to a sixteenth early is the loop's first);
  after its length it plays back exactly. REC while it plays overdubs one pass; REC while recording ends it. REC held
  1.2 s clears it. Up to 256 notes, kept to an eighth of a clock pulse.
- **Saved with SAVE** (and the rest-time autosave) in the project, so an M-Flasher backup keeps it. A project from
  before (53 settings) carries over with its settings; the three loop settings start at their defaults.

- **One loop per preset**, up to 80 notes each, all eight in the save. A save from the one-loop build gives its loop to
  the preset that was playing.

## Two instrument lists (December 17)

Sound (the Bells page's fourth knob) names an instrument from the list for the pace:

| Knob | Ambient paces | Dance paces (90+) |
|---|---|---|
| 0 | Bell | Piano |
| 1 | Flute | E.Piano |
| 2 | Kalimba | Organ |
| 3 | Handpan | Pluck |
| 4 | Glass | Stab |

Each is the bells' FM pair plus, as it needs: a body partial (beating a few tenths of a hertz off), an extra partial,
a strike of noise (hammer, key click, hand), breath noise at the note's pitch (flute), a quick first decay (piano), an
attack, and a gate (organ: held for a beat, released in about 0.12 s). Piano: a 1:1 pair with a bright strike that
mellows, the unison string 0.8 Hz off, a stretched octave (2.003), a hammer's thud, 45% of the note fading in 0.7 s.
E.Piano: a ratio 14 modulator for the tine, the tone a pure partial beating against a twin 0.6 Hz off. Stab: the note,
its fifth and its octave. Levels matched within 2 dB (Bell, unchanged, sits a little lower when played).

Saves from before keep the Sound number, so an ambient Piano is now Flute and Marimba is now Handpan.

### Held notes (December 17)

Notes now last as long as their key (the panel's keys, or a MIDI keyboard's note-off):

- **Flute, Organ, Stab** hold their level while held and let go in 0.1 to 0.2 s.
- **Piano, E.Piano, Pluck** fade as they would while held, and stop (a damper) within 0.15 to 0.35 s once let go.
- **Bell, Kalimba, Handpan, Glass** ring on, whatever the key.
- The garden's own flute notes hold two beats, its organ's a beat.
- **The loop keeps how long each note was held**, in the track's sixteenths (up to 32 bars), and plays it back held
  that long. A held note draws as a bar on the Loop page. Notes are kept in 32 bits (velocity in 16 steps), so each
  preset still keeps 80. Loops from before play as struck notes.

Not yet (planned): dry drums and bass at the dance paces; per-instrument effects.

## Groove sounds and the drone (December 24)

- **The bass's Sound** (the Bass page's second knob; Fifth leaves the page, its setting kept). Ambient paces: **Drone**
  (two band-limited saws 8 cents apart, drifting, and the sub, through a low-pass that opens on the inhale; a little
  more room), **Fifths** (the same, a saw at the fifth beside: a dub chord), **Sine** (the old bass). Dance paces:
  **Saw** and **Square** (a note on each off-beat, the filter's envelope snapping shut, dry), **Sub** (the old sine,
  held). Levels matched to the old bass within 0.5 dB (ambient); the off-beat basses a little under the held Sub.
- **Analog voice** for the dance list's **Pluck** (a saw, its low-pass opening 5 octaves and closing in 0.14 s) and
  **Stab** (two saws 7 cents apart, a resonant low-pass). The Stab's chord is now its scale's third and fifth (minor or
  major as the key has it). Saws are band-limited (our own PolyBLEP).
- **Kit** (the Pulse page's second knob at the dance paces): **House** (the clap on two and four, a shaker on every
  sixteenth of the track, the off ones stronger), **Latin** (the clap and two congas in a tumbao), **Plain** (the kick
  and open hat alone). The new drums are mostly dry. MIDI out: clap 39, shaker 70, congas 62 and 64 (channel 10).
- Cost (instructions, the heaviest settings): ambient +1.6%, dance with Stab, Saw and House about the same as before.
- Saves from the held-notes build carry over (the two new settings at their defaults: Drone or Saw, House).

## Batch of December 24, afternoon

- **The loops are saved apart** (store object OBJ_LOOPS at 0xDA000, a sector pair in the data area), freeing the
  project for more settings; written only when they change. Saves from every earlier build carry over.
- **The engine's command queue: 256** (was 64). A preset change sends every setting at once, and with 71 settings the
  queue could drop the commands after it (a Stop, say).
- **Organic kit** in place of Latin: a softer clap on two and four, a softer shaker a touch late, a few congas.
- **Snap in** (Setup): MIDI notes off the scale play the nearest note in it (a tie: up); the note-off follows.
- **A clock leads the tempo**: BreatheFM measures it each beat and follows it, any tempo; from 88 BPM up (back below
  84) it is in the groove with the breath at half. Clock in: **Auto** (that, new default; an old "As sent" save is
  Auto), Half, As sent. Pace shows "Clk 122" while a clock comes in; without one, the Pace knob again.
- **The groove's colours**: darker, a purple accent, white text, whenever the groove is on (a dance pace or a clock).
- **The hold's countdown** (Breath page): its time left, big, in the left column; the last three seconds in the
  accent with INHALE NEXT, the same under the seed.
- **LFO pages** (the LFO button; the Bass moved to SEQ's second press): the pad's and the drone's. Rate: a breath
  (low at its start, high at the top of the inhale) or 1 to 64 of the breath's bars; Depth; Shape: Sine, Triangle,
  Saw, Square, Random (a new value each cycle), Drift (smoothly between random values); Target: the pad's Filter
  (+-2 octaves), Level, Pan, Pitch (+-30 cents); the drone's Cutoff (+-1.6 octaves), Pitch (+-25 cents), Level, Drive.
- **Noise** (a page on SELECT, after Binaural): White, Rain (a hiss and drops), Wind (a band swept by gusts), Ocean
  (waves of 9 to 13 s, or with Move up the breath's own). Soft: darker and smoother, the level kept. Move: how much
  it rises and falls with the breath. All generated in code, no recordings.
- Setup's Lights moved under SETUP held (the fourth knob).
- Cost (instructions, the heaviest ambient settings): +2.6%, or +9.5% with Rain and both LFOs running.

## Releases, pads, drones, envelopes (December 24, evening)

- **Flute, Organ and Stab let go slowly**: ten times their old release at the ambient paces (Flute about 2 s to
  silence), four times in the groove (Organ about 0.6 s). Let go, only the release takes them down (no decay on top),
  and a voice plays out to -60 dB before it stops.
- **Noise is ambient only**: silent in the groove (it fades, then costs nothing). Rain's drops are scheduled by a
  timer, not a chance each sample.
- **Six pad colours**: Dark (two saws, a low two-pole), Dub (a square and a sine, darker), Poly (two saws, half
  open), Hollow (odd harmonics), Supersaw (three saws, the third about -18 cents), Sine (two sines). Each opens a little
  with the breath and Bright; levels matched to Strings. They run in their own loop so the older colours cost the same.
- **Five drones**, at every pace (Bass's Sound, after the first three): Warm (darker, more sub), Reese (two saws
  about 18 cents apart, drifting), Pulse (two pulses), Organ (drawbars 16', 8', 5 1/3', 4'), Rumble (low, resonant,
  mostly sub).
- **Envelopes** (ENV a third time): Pad in and Pad out, how fast the pad rises with the breath and how slowly it lets
  go (0 to 6 s, 0 to 10 s; 0 is the old, tight follow); Drone in and Drone out (0.1 to 10 s, 0.2 to 12 s; defaults
  2.6 s and 4.2 s, as before). Saved per preset; older saves load with these defaults.
- Saves can't be trimmed for speed: they sit in flash and cost no processing or sound memory.
- Cost (instructions): the heaviest ambient and groove settings +0.4%; Supersaw +3.5% over Strings. The groove with
  Rain on (what overloaded) is now about 6% lighter, as the groove plays no noise.

## Not yet

- The drone and binaural layer, RISE phases, mood and energy: milestone 3.
