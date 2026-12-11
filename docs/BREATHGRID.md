# The Breath Grid (working notes for the fork)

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
| 31 | Dip | 0..100 | how far the exhale lets it fall (100: to silence) |
| 32 | Shape | 0..100 | 0 an upside-down V (straight, a peak), 100 an upside-down U (rounded over the top) |

Infinite: a 32-bar arrival, then 64-bar 4/4 rounds, each followed by a hold set (the hold grows 16, 24, 32, 40 bars,
then stays at 40) and 16 bars of space, until stopped.

## Trying it in the simulator

```
./build.sh --host
mkdir -p app/build/demo
app/build/host/amb_host tests/scenarios/breath_patterns.amb app/build/demo
app/build/host/amb_host tests/scenarios/session_one_round.amb app/build/demo
```

Script commands added in `app/host.c`: `par N V` (set parameter N to V) and `breathlog` (print where the session is).

## Not yet

- No panel page for the new parameters: on an FM-1 they can't be reached yet (milestone 2).
- External clock at 120 BPM isn't halved yet: OZMA should send 60 for now.
- The package still carries AMB-1's name and identity (`app/fm1.toml`): give the fork its own before installing.
- The drone and binaural layer, RISE phases, mood and energy: milestone 3.
