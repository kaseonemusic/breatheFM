/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Copyright (C) 2026 Casey McCune (the Breath Grid) */
/* AMB-1 in fm1-base's host simulator (host/plat_host.c, which includes app.c and so this): AMB-1's checks for
 * "expect", its command, a reboot and the screen reader's dump.
 *
 * AMB-1's checks: playing frozen view piece pool dirty sixteenths ext pad_level bass_level chordroot chordN loopnotes
 * lrstate lrnotes
 * parN battery (fm1-base's own: store_writes clocks_out midi_out peak_db_max peak_db_min). Its commands: storev3 N
 * (the project as AMB-1 0.9 before the layer pages wrote it, format 3, the playing piece's Pad at N); battery N (the
 * battery read as N, plat.h's plat_battery: -1..4; "battery off" the simulator's own, full). */

int app_expect(const char *what, int *got)
{
    int g;
    if (!strcmp(what, "playing"))
        g = en_playing;
    else if (!strcmp(what, "frozen"))
        g = en_frozen;
    else if (!strcmp(what, "view"))
        g = ui.view;
    else if (!strcmp(what, "piece"))
        g = proj.piece;
    else if (!strcmp(what, "pool"))               /* the scale, relative to the root (hex ok) */
        g = proj.pool;
    else if (!strcmp(what, "battery"))
        g = batt();
    else if (!strcmp(what, "dirty"))
        g = ui.dirty;
    else if (!strcmp(what, "sixteenths"))
        g = (int)en_bars;
    else if (!strcmp(what, "ext"))
        g = en_ext;
    else if (!strcmp(what, "pad_level"))
        g = (int)(en_pad_level * 100.0f);
    else if (!strcmp(what, "bass_level"))
        g = (int)(en_bass_level * 100.0f);
    else if (!strcmp(what, "chordroot"))
        g = en_chord_root;
    else if (!strncmp(what, "chord", 5))          /* chordN: pad voice N's note */
        g = en_chord[atoi(what + 5) & 3];
    else if (!strcmp(what, "loopnotes")) {        /* the notes in all the loops */
        int l, i;
        g = 0;
        for (l = 0; l < EN_NLOOP; l++)
            for (i = 0; i < EN_LOOP_MAX; i++)
                g += en_loop_note[l][i] >= 0;
    } else if (!strcmp(what, "lrstate"))          /* the recorded loop: EN_LR_* */
        g = en_lr_state;
    else if (!strcmp(what, "lrnotes"))            /* its notes */
        g = en_lrec.n;
    else if (!strcmp(what, "lrlen0"))             /* its first note's held length: sixteenths (0: struck) */
        g = en_lrec.n ? (int)LN_LEN(en_lrec.ev[0]) : -1;
    else if (!strncmp(what, "par", 3))          /* parN: parameter N (amb.h P_*) */
        g = proj.par[atoi(what + 3)];
    else
        return 0;
    *got = g;
    return 1;
}

int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d)
{
    (void)b, (void)c, (void)d;
    if (!strcmp(cmd, "par")) {                   /* par N V: parameter N (amb.h P_*) to V, as a knob would */
        int p = atoi(a);
        if (p >= 0 && p < P_NPARAMS) {
            proj.par[p] = (int16_t)atoi(b);
            en_set(p, proj.par[p]);
            if (p == P_MODE) {                   /* a mode brings its scale, as the panel's does */
                proj.pool = EN_MODE_POOL[proj.par[p] % EN_NMODES];
                en_pool(proj.pool);
            }
        }
        return 1;
    }
    if (!strcmp(cmd, "breathlog")) {             /* breathlog: where the Breath Grid is, one line */
        printf("bar %.2f kind %s pat %s round %d level %.3f left %.1f\n", (double)en_bg_bar,
               en_bg_kind < 11 ? (const char *[]){"Arrival", "Drop-in", "Round", "Release", "Hold", "Recovery", "Space",
                                                 "Integration", "End", "Close", "Break"}[en_bg_kind] : "?",
               (const char *[]){"Free", "4/8", "2/4", "4/4", "2/2", "1/1", ".5/.5"}[en_bg_pat % 7], en_bg_round,
               (double)en_bg_level, (double)en_bg_left);
        printf("tide %.3f breaths %d ending %d bin %.1f\n", (double)en_bg_tide, en_bg_breaths, en_bg_ending, (double)en_bin_beat);
        return 1;
    }
    if (!strcmp(cmd, "battery")) {               /* battery N: plat_battery as N (-1..4), "battery off" its own */
        batt_host = (int8_t)(strcmp(a, "off") ? atoi(a) : -2);
        return 1;
    }
    if (!strcmp(cmd, "storebh56")) {            /* storebh56 N: as the held-notes build wrote it (56 settings), Pace N */
        static project_bh56_t o;
        int i, k;
        memset(&o, 0, sizeof o);
        o.magic = PROJ_MAGIC;
        o.format = 0x42480000u | V56_NPARAMS;
        for (k = 0; k < V56_NPARAMS; k++)
            o.par[k] = proj.par[k];
        o.par[P_PACE] = (int16_t)atoi(a);
        o.pool = proj.pool;
        o.leds = proj.leds;
        o.piece = proj.piece;
        for (i = 0; i < NPIECES; i++) {
            for (k = 0; k < V56_NPARAMS; k++)
                o.slot[i].par[k] = proj.slot[i].par[k];
            o.slot[i].pool = proj.slot[i].pool;
            o.loop[i] = proj.loop[i];
        }
        o.loop[o.piece].n = 1;
        o.loop[o.piece].ev[0] = LN_MAKE(24u, 65u, 100u, 4u);
        plat_store_save(OBJ_PROJ, &o, sizeof o);
        return 1;
    }
    if (!strcmp(cmd, "storev53")) {             /* storev53 N: the project as BreatheFM before the loop wrote it, Pace N */
        static project_v53_t o;
        int i, k;
        memset(&o, 0, sizeof o);
        o.magic = PROJ_MAGIC;
        o.format = 0x42460000u | V53_NPARAMS;
        for (k = 0; k < V53_NPARAMS; k++)
            o.par[k] = proj.par[k];
        o.par[P_PACE] = (int16_t)atoi(a);
        o.pool = proj.pool;
        o.leds = proj.leds;
        o.piece = proj.piece;
        for (i = 0; i < NPIECES; i++) {
            for (k = 0; k < V53_NPARAMS; k++)
                o.slot[i].par[k] = proj.slot[i].par[k];
            o.slot[i].pool = proj.slot[i].pool;
        }
        plat_store_save(OBJ_PROJ, &o, sizeof o);
        return 1;
    }
    if (!strcmp(cmd, "storev3")) {
        static project_v3_t o;
        int i, k;
        memset(&o, 0, sizeof o);
        o.magic = PROJ_MAGIC;
        o.format = 3u;
        for (k = 0; k < V3_NPARAMS; k++)
            o.par[k] = proj.par[k];
        o.par[P_PAD] = (int16_t)atoi(a);
        o.pool = proj.pool;
        o.leds = proj.leds;
        o.piece = proj.piece;
        for (i = 0; i < NPIECES; i++) {
            for (k = 0; k < V3_NPARAMS; k++)
                o.slot[i].par[k] = proj.slot[i].par[k];
            o.slot[i].pool = proj.slot[i].pool;
        }
        o.slot[proj.piece].par[P_PAD] = o.par[P_PAD];
        plat_store_save(OBJ_PROJ, &o, sizeof o);
        return 1;
    }
    return 0;
}

void app_host_reboot(void) { memset(&proj, 0, sizeof proj); }

void app_speak_dump(void) { speak_dump(); }
