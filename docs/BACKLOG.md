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

### Proposed, to decide with the batch

3. **48 kHz USB audio.** BreatheFM's USB audio runs at 44.1 kHz only (fm1-base FM1B_UAC_48K is off: it needs the
   resampler's filter). Casey's sessions, H4n and PD200W run at 48 kHz, and the mismatch gave digital noise over USB.
   A 48 kHz option would let the FM-1 sit in a 48 kHz aggregate device. Cost: the resampler's processing on the FM-1.
4. **Cut the Breath Shape control** if a control slot or space is needed (Casey, 2026-12-17: not used).

## Later

- Dry drums and bass at the dance paces; effects amounts per instrument (after Casey's listening notes).
