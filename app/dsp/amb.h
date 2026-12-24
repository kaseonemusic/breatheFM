/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 Casey McCune (the Breath Grid) */
/* The instrument: a generative ambient garden. Four layers draw on one pool of notes (a scale:
 * the root plus up to eleven more pitch classes) and one chord that drifts slowly through it:
 *
 *   PAD     four breathing voices: each swells in, hangs and fades on its own cycle (unequal lengths,
 *           as the loops of Music for Airports), taking its note of the chord as it starts, so the
 *           chord forms and dissolves. Two colours, by piece: a filtered Rhodes (FM, blooming brighter
 *           as it swells) or Voices (saws through two formants, as "2/1"); then a soft low-pass and an
 *           ensemble chorus. The chord moves every DRIFT (20 s .. 5 min): voices on shared
 *           notes hold, the others breathe in anew.
 *   BELLS   soft two-operator FM bells played by four tape loops of unequal length (13, 17, 23, 29
 *           quarter notes), each holding a short phrase that shifts against the others, each its own
 *           shade of bell. EVOLVE changes a note now and then; DENSITY sets how many notes a loop holds.
 *   BASS    a sine and its sub-octave on the chord's root (now and then its fifth), gliding.
 *   PULSE   a soft thump, a closed hat and an open hat, each on its own Euclidean pattern (16, 12 and 7
 *           sixteenths): polyrhythms. HITS sets how many; the patterns turn and change around it.
 *
 * Over it all, the ARC: a slow tide, minutes long, between sparse (fewer bells, a darker vowel, a quieter
 * pulse, more reverb) and full; MOTION sets how far it goes. And rests: with EVOLVE, the pulse
 * sits out a few bars, the bass a chord, a bell loop a pass.
 * Then, after Discreet Music's chain, an Echoplex (160 ms, fed back) and a tape loop (to ~5.6 s, two
 * heads, each repeat darker), and Dattorro's plate (from FoMni), fed generously: the space is most of
 * what is heard.
 * FREEZE holds the chord and lets the plate ring on forever.
 *
 * Threads: en_render() runs in the audio interrupt. Everything else posts commands, which the render
 * drains at the start of a block; the state below marked (UI) is written by the render and only read
 * elsewhere. Float only, no libm: fastmath.h. */
#pragma once
#include <stdint.h>

#define EN_SR 44100.0f
#define EN_NLOOP 4                     /* bell tape loops */
#define EN_LOOP_MAX 29
#define EN_NDRUM 3                     /* pulse: thump, closed hat, open hat */
#define EN_NPAD 4                      /* pad voices */

/* modes: pools relative to the root (bit i: root + i semitones) */
enum { MODE_IONIAN, MODE_DORIAN, MODE_PHRYGIAN, MODE_LYDIAN, MODE_MIXOLYDIAN, MODE_AEOLIAN, MODE_PENT_MAJ,
       MODE_PENT_MIN, EN_NMODES };
extern const char *const EN_MODE_NAME[EN_NMODES];
extern const uint16_t EN_MODE_POOL[EN_NMODES];
extern const char *const EN_NOTE_NAME[12];
extern uint8_t EN_LOOP_LEN[EN_NLOOP];          /* the garden loops' lengths: steps (shorter, by the bar, at the dance paces) */
extern const uint8_t EN_DRUM_N[EN_NDRUM];

/* parameters: value ranges in en_param_info() */
enum {
    P_PAD, P_BELLS, P_BASS, P_PULSE,                  /* layer levels */
    P_DENSITY, P_EVOLVE, P_DRIFT, P_HITS,             /* motion */
    P_ECHO, P_ETIME, P_REVERB, P_SIZE,                /* space */
    P_BRIGHT, P_SWELL, P_BTONE, P_MOTION,             /* tone */
    P_TUNE, P_MIDI, P_TEMPO, P_ROOT, P_MODE, P_BOCT,  /* setup, panel encoders, bell octave */
    P_PADTONE,                                        /* the pad's colour, set by the piece: Rhodes, Voices, Choir, Strings,
                                                       * Glass, Warm (BreatheFM's four after AMB-1's two) */
    P_BASSOCT, P_GLIDE, P_FIFTH,                      /* bass: its octave, its glide, how often it leans on the fifth */
    P_SWING, P_HATS,                                  /* pulse: swing, the hats' colour */
    P_SESSION, P_BPAT, P_BSWELL, P_BDIP, P_BSHAPE,    /* the Breath Grid: session, pattern, the pad's swell, its dip, its shape */
    P_BSOUND, P_BSLEVEL,                              /* the breath's sound (Pad, Ocean, Voice) and its level */
    P_BLFO, P_BLDEPTH, P_BLTGT,                       /* the breath's tide: its length (a round, or bars), depth, what it moves */
    P_AIR,                                            /* the pad's air: overtones and brightness that bloom on the inhale */
    P_CLKDIV,                                         /* MIDI clock in: as it comes, or halved (a 120 clock for a 60 breath) */
    P_BROUND, P_BBREAK,                               /* no session: breaths a round (Always, 10..80), the break between (bars) */
    P_MOOD, P_RCHANGE, P_MORPH,                       /* mood (dark..bright); between rounds: the same, new chords, a new piece; how
                                                       * long a change of piece takes (instant, or bars) */
    P_BINLVL, P_BINCAR, P_BINSTATE, P_BINMOVE,        /* binaural: level (0 off), carrier (Hz), state (the beat), movement */
    P_BINST,                                          /* the bells' instrument: Bell, Piano, Kalimba, Marimba, Glass */
    P_PACE, P_PUMP, P_EVERY,                          /* Pace (a list: the breath tempo, and 90..144 its dance double); Pump
                                                       * (the breath ducked on each beat); Endless: morph every so many rounds */
    P_LLEN, P_LSNAP, P_LWITH,                         /* the recorded loop (the dance paces): its length (1, 2, 4, 8 bars), snap
                                                       * (free or sixteenths), and whether the garden's bells play with it */
    P_BSND, P_KIT,                                    /* the bass's sound (a list by the pace) and the dance paces' drum kit:
                                                       * a piece's, though they sit past the player's */
    P_PLRATE, P_PLDEPTH, P_PLSHAPE, P_PLDEST,         /* the pad's LFO: rate (a breath, or bars), depth, shape, target */
    P_DLRATE, P_DLDEPTH, P_DLSHAPE, P_DLDEST,         /* the drone's (the bass's) */
    P_NZLVL, P_NZTYPE, P_NZSOFT, P_NZMOVE,            /* the noise: level, type (White, Rain, Wind, Ocean), soft, how
                                                       * much it moves with the breath */
    P_MSNAP,                                          /* MIDI in snapped to the scale (the player's) */
    P_PATK, P_PREL, P_DATK, P_DREL,                   /* the envelopes: the pad's (how it follows the breath) and the
                                                       * drone's (in and out): attack, release */
    P_NPARAMS
};
typedef struct {
    const char *name;
    int16_t lo, hi, def;
} en_param_t;
const en_param_t *en_param_info(int i);
void en_param_text(int i, int v, char *buf);   /* the value as the screen shows it (10 bytes) */

/* commands (main loop -> render) */
void en_init(void);
void en_set(int param, int value);
void en_pool(uint32_t pool);                   /* the scale, relative to the root (bit 0 always set) */
void en_play(int on);                          /* the garden grows / rests (the tails ring on) */
void en_next(void);                            /* the next chord: on the next bar (now while resting) */
void en_freeze(int on);
void en_seed(uint32_t s);                      /* stir some entropy into the generators */
void en_panic(void);                           /* everything quiet, now */
void en_regrow(void);                          /* a new piece: fresh loops, the home chord */
void en_bell(int note, int vel);                /* a bell, played (MIDI note, velocity 1..127): the Bells page's keys */
void en_bell_off(int note);                     /* its key let go: a held note (flute, organ) ends, a piano's damper */

/* the recorded loop (BreatheFM, the dance paces): what's played on the Loop page, kept and played back exactly, a bar
 * of 4 beats being 48 clock pulses; t in eighths of a pulse from the loop's top. The engine owns it; the project
 * keeps a copy (saved with SAVE, given back at boot) */
#define EN_LREC_MAX 80                  /* a loop a preset: eight of them fit the save beside the settings */
/* a note, in 32 bits: where (t, 12 bits: eighths of a pulse), which (7), how hard (4: 16 steps), how long it was held
 * (9: the track's sixteenths, 0: struck and left to ring) */
typedef uint32_t en_lnote_t;
#define LN_T(e) ((e) & 0xFFFu)
#define LN_NOTE(e) ((e) >> 12 & 0x7Fu)
#define LN_VEL(e) (((e) >> 19 & 0xFu) * 8u + 7u)
#define LN_LEN(e) ((e) >> 23 & 0x1FFu)
#define LN_MAKE(t, n, v, l) \
    (((uint32_t)(t) & 0xFFFu) | ((uint32_t)(n) & 0x7Fu) << 12 | ((uint32_t)(v) >> 3 & 0xFu) << 19 | ((uint32_t)(l) & 0x1FFu) << 23)
typedef struct {
    uint16_t n, rsv;
    en_lnote_t ev[EN_LREC_MAX];
} en_lrec_t;
enum { EN_LR_EMPTY, EN_LR_ARMED, EN_LR_REC, EN_LR_PLAY, EN_LR_DUB };
extern en_lrec_t en_lrec;
void en_lrec_rec(void);                         /* REC on the Loop page: arm, finish, or overdub a pass */
void en_lrec_clear(void);
void en_lrec_load(const en_lrec_t *src);        /* boot: the saved loop (call before playing) */
void en_lrec_post(const en_lrec_t *src);        /* another preset's loop, taken up at the next block (while playing) */
extern volatile uint8_t en_lr_state;            /* (UI) EN_LR_* */
extern volatile uint16_t en_lr_pos, en_lr_len;  /* (UI) where the loop is, its length: pulses */
void en_end_round(void);                       /* end the breathing round at the bottom of this breath: a session
                                                * goes to its release; otherwise in, a pause, a long out, the break */
/* MIDI clock in (as FoMni): ticks drive the 1/16 grid (6 a step) while they keep coming */
enum { EN_CLK_TICK, EN_CLK_START, EN_CLK_CONTINUE, EN_CLK_STOP };
void en_clock(int msg);

/* the render (audio ISR): n stereo frames, 24-bit in int32; gain Q12 (the MASTER pot) */
void en_render(int32_t *out_lr, uint32_t n, uint32_t gain_q12);

/* MIDI out, from the render: the app sends it (USB); status, data 1, data 2 */
void en_midi_out(uint32_t st, uint32_t d1, uint32_t d2);

/* state for the screen (UI) */
extern volatile uint8_t en_playing, en_frozen, en_ext;
extern volatile float en_ext_bpm;               /* the incoming clock's tempo (0: none, or not measured yet) */
extern volatile uint8_t en_dance;               /* the groove (the dance paces, or a clock of 88 BPM and up) */
extern volatile float en_bg_hold;               /* seconds left in a held breath (-1: not holding) */
extern volatile float en_lfo[2];                /* the pad's and the drone's LFO now: -1..1 times its depth */
extern volatile uint8_t en_chord[EN_NPAD];     /* the chord's notes (MIDI), pad voices' targets */
extern volatile uint8_t en_chord_root;         /* the chord's root, MIDI pitch class 0..11 */
extern volatile uint8_t en_chord_n;            /* its distinct tones: 3 or 4 */
extern volatile float en_drift;                /* 0..1: how far to the next chord */
extern volatile float en_pad_level, en_bass_level;
extern volatile uint8_t en_loop_pos[EN_NLOOP];
extern volatile int8_t en_loop_note[EN_NLOOP][EN_LOOP_MAX];   /* -1 rest, else the slot's offset */
extern volatile float en_loop_glow[EN_NLOOP];  /* 0..1: a bell just rang from this loop */
extern volatile uint8_t en_drum_pos[EN_NDRUM];
extern volatile uint32_t en_drum_pat[EN_NDRUM];/* bit i: a hit on step i */
extern volatile float en_drum_glow[EN_NDRUM];
extern volatile uint32_t en_bars;              /* sixteenths played since start (for tests) */
extern volatile float en_arc;                  /* the arc, -1 sparse .. +1 full (times Motion) */
extern volatile uint8_t en_pulse_rest;         /* the pulse is sitting a few bars out */
extern volatile uint8_t en_pad_note[EN_NPAD];  /* the note each voice sings now (MIDI) */
extern volatile float en_pad_amp[EN_NPAD];     /* and how loud */

/* the Breath Grid (breathgrid.h): where the session is, and the breath's level (-1: the pad breathes free) */
#define EN_NPIECE_PARAMS P_SESSION              /* the pieces' recipes stop here; the Breath Grid's are the player's */
#define EN_PLAYER_PAR(p) \
    ((p) == P_TUNE || (p) == P_MIDI || (p) == P_TEMPO || ((p) >= EN_NPIECE_PARAMS && ((p) < P_BSND || (p) == P_MSNAP)))
                                               /* the player's, kept when the piece changes: BreatheFM's breath and its tempo */
extern volatile float en_bin_beat;
#define EN_NPACE 16
int en_pace_bpm(int i);                        /* the pace as shown: 45 .. 72, then 90 .. 144 */
int en_pace_breath(int i);                     /* its breath tempo: the same up to 72, half from 90 (a dance groove) */
extern const uint8_t EN_EVERY[6];              /* Endless: morph every 1, 2, 3, 4, 6, 8 rounds */             /* the binaural beat now (Hz): it glides, and to 4 in a hold */
extern volatile uint8_t en_bg_kind, en_bg_pat, en_bg_round;
extern volatile float en_bg_bar, en_bg_left, en_bg_level, en_bg_tide;
extern volatile uint8_t en_bg_dir;              /* breathgrid.h BG_IN, BG_OUT, BG_HELD, BG_FREE */
extern volatile int16_t en_bg_breaths;         /* breaths left in the round, this one counted; -1 unknown */
extern volatile uint8_t en_bg_ending;          /* the round is asked to end (at the bottom of this breath) */

/* the pure parts, for the tests and the screen */
uint32_t en_euclid(int k, int n, int rot);     /* Bjorklund's pattern, as a bitmask (bit 0 = step 0) */
int en_scale(uint32_t pool, int *steps);       /* the pool's pitch classes (relative), ascending; count */
/* the chord on scale degree deg: its tones (MIDI pitch classes, absolute), 3 or 4 of them; count */
int en_chord_tones(uint32_t pool, int root, int deg, int *pcs);
/* voice leading: new pad notes for the tones, each voice moving as little as possible, all in lo..hi */
void en_voice_lead(const int *from, const int *pcs, int ntones, int *to, int lo, int hi);
const char *en_chord_name(const int *pcs, int n, char *buf);   /* "Em7", "Dsus4", "C" ... */

/* the pieces: recipes for every parameter (Tune and MIDI out included, but they are the player's) */
#define EN_NPIECES 8
const char *en_piece_name(int i);
void en_piece(int i, int16_t *par, uint16_t *pool);
