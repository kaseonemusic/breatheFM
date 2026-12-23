# BreatheFM backlog

Changes agreed but held, to batch with the next round of feedback.

## Next update

### MIDI and sync (agreed 2026-12-22)

1. **Clock thru to USB.** When BreatheFM follows a clock on the MIDI jack (TRS) or USB, it forwards the clock and
   Start/Stop/Continue to USB, so a USB host (the Brick Pro: GrainBrick, OZMA) stays in sync. Today it only sends clock
   while it is the master.
2. **Clock at the track tempo at the dance paces.** At Pace 90 and up, send and expect 24 ppqn at the track tempo
   (Ableton at 120 = Pace 120) in both directions. The Tide page's Clock in (As sent / Half) is then no longer needed
   for the dance paces and can go, or stay for odd cases.

### Play anywhere (agreed 2026-12-23)

5. **MIDI notes play the bells on every page** (keyboards, an arp from Ableton), not only on Bells and Loop.
6. **The panel keys play the bells on every page.** Scale editing moves to **SETUP held + a key** (a note in or out
   of the scale). The keys stay lit for the notes in the scale.
7. **Snap to scale for MIDI in** (a setting): a note outside the key moves to the nearest one in it.

### Camelot keys (agreed 2026-12-23)

8. **Key as a Camelot code, 1A to 12B** (A minor, B major), shown as e.g. "8A Am". Replaces Root + Mode as the main
   control; old saves map to the nearest code.
9. **Flavor knob (kept):** Natural (default), Pentatonic, and a colour mode (Dorian on A keys, Lydian on B keys).
10. **Key move knob (Journey page), centred = Same.** One notch left: down a step on the wheel (-1). One right: up a
    step (+1). Two right: energy boost. Two left: energy drop. Three right: mood change (A to B or B to A, same
    number). Applied at the end of a round (the morph moves the key halfway through), or at once with EDIT.
    Energy boost/drop: up/down a semitone (+7 / -7 on the wheel) unless Casey picks the whole-tone move (+2 / -2).
    Three left: to decide (mood change too, or the end stop).
11. **Next key knob (Journey page):** pick the target code by hand (e.g. 9A); taken at the round's end or with EDIT.

### Proposed, to decide with the batch

3. **48 kHz USB audio.** BreatheFM's USB audio runs at 44.1 kHz only (fm1-base FM1B_UAC_48K is off: it needs the
   resampler's filter). Casey's sessions, H4n and PD200W run at 48 kHz, and the mismatch gave digital noise over USB.
   A 48 kHz option would let the FM-1 sit in a 48 kHz aggregate device. Cost: the resampler's processing on the FM-1.
4. **Cut the Breath Shape control** if a control slot or space is needed (Casey, 2026-12-17: not used).

## Later

- Dry drums and bass at the dance paces; effects amounts per instrument (after Casey's listening notes).

- Program Change 0-23 from Ableton sets the Camelot key (automated key moves in an arrangement).
- Sound depth from other AMB-1-based firmwares Casey likes (check their licences first: GPL code can't come into MPL).
- Note: Casey runs Ableton's MIDI Clock Sync Delay at -40 ms with the FM-1; recheck after the clock changes above.
