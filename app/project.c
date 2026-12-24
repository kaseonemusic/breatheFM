/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal */
/* AMB-1 project: one flash object (OBJ_PROJ). A project of another format, or none, gives the
 * defaults. Part of the unity build, after app.h.
 *
 * The pieces (their recipes are the engine's, en_piece): each keeps its own settings as you leave it;
 * Tune and MIDI out are global, and in BreatheFM the tempo and everything of the breath (amb.h EN_PLAYER_PAR). */
project_t proj;
loops_t projl;
static uint32_t loops_saved;                     /* the hash of the loops as last written (0: unknown) */
static uint32_t loops_hash(void)
{
    uint32_t h = 2166136261u;
    const uint8_t *b = (const uint8_t *)&projl;
    uint32_t k;
    projl.magic = LOOPS_MAGIC;
    projl.format = LOOPS_FORMAT;
    for (k = 0; k < sizeof projl; k++)          /* FNV-1a */
        h = (h ^ b[k]) * 16777619u;
    return h;
}
_Static_assert(sizeof(loops_t) <= PLAT_STORE_MAX, "the loops fit one store object");
_Static_assert(sizeof(project_t) <= PLAT_STORE_MAX, "the project fits one store object");

const char *piece_name(int i) { return en_piece_name(i); }

static int global_par(int p) { return EN_PLAYER_PAR(p); }   /* BreatheFM: the breath and the tempo too */

static void recipe(int i, slot_t *s) { en_piece(i, s->par, &s->pool); }

static void take(const slot_t *s)                /* a piece's settings into play, the globals kept */
{
    int p;
    for (p = 0; p < P_NPARAMS; p++)
        if (!global_par(p))
            proj.par[p] = s->par[p];
    proj.pool = s->pool;
}

static void keep(void)                           /* the piece playing, into its slot (its loop too) */
{
    int p;
    projl.loop[proj.piece] = en_lrec;
    for (p = 0; p < P_NPARAMS; p++)
        proj.slot[proj.piece].par[p] = proj.par[p];
    proj.slot[proj.piece].pool = proj.pool;
}

void project_defaults(void)
{
    int i;
    memset(&proj, 0, sizeof proj);
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    for (i = 0; i < NPIECES; i++)
        recipe(i, &proj.slot[i]);
    for (i = 0; i < P_NPARAMS; i++)
        proj.par[i] = en_param_info(i)->def;
    take(&proj.slot[0]);
    proj.leds = 1;
}

static int pool_ok(uint32_t p)                   /* the root and at least two more notes */
{
    int n = 0, i;
    for (i = 0; i < 12; i++)
        n += (int)(p >> i & 1u);
    return (p & 1u) && !(p >> 12) && n >= 3;
}

static int pars_ok(const int16_t *par)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++) {
        const en_param_t *p = en_param_info(i);
        if (par[i] < p->lo || par[i] > p->hi)
            return 0;
    }
    return 1;
}

static int project_valid(void)                  /* an older format: the recipes again */
{
    int i;
    if (proj.magic != PROJ_MAGIC || !pool_ok(proj.pool) || !pars_ok(proj.par))
        return 0;
    if (proj.format != PROJ_FORMAT || proj.piece >= NPIECES)
        return 0;
    for (i = 0; i < NPIECES; i++)
        if (!pool_ok(proj.slot[i].pool) || !pars_ok(proj.slot[i].par))
            return 0;
    return 1;
}

/* format 3 (0.9 before the layer pages): 23 settings a piece. Carried over: each piece's own, the
 * new ones from its recipe */
#define V3_NPARAMS (P_PADTONE + 1)
typedef struct {
    int16_t par[V3_NPARAMS];
    uint16_t pool;
} slot_v3_t;
typedef struct {
    uint32_t magic, format;
    int16_t par[V3_NPARAMS];
    uint16_t pool;
    uint8_t leds, piece, rsv0[2];
    slot_v3_t slot[NPIECES];
    uint8_t rsv[16];
} project_v3_t;

static void from_v3(const project_v3_t *o)
{
    slot_t r;
    int i, p;
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    proj.pool = o->pool;
    proj.leds = o->leds;
    proj.piece = o->piece < NPIECES ? o->piece : 0;
    for (i = 0; i < NPIECES; i++) {
        recipe(i, &r);
        for (p = 0; p < P_NPARAMS; p++)
            proj.slot[i].par[p] = p < V3_NPARAMS ? o->slot[i].par[p] : r.par[p];
        proj.slot[i].pool = o->slot[i].pool;
    }
    recipe(proj.piece, &r);
    for (p = 0; p < P_NPARAMS; p++)
        proj.par[p] = p < V3_NPARAMS ? o->par[p] : r.par[p];
}

/* BreatheFM before the recorded loop (53 settings): carried over, the loop's three at their defaults (they are the
 * player's, not a piece's) */
#define V53_NPARAMS 53
typedef struct {
    int16_t par[V53_NPARAMS];
    uint16_t pool;
} slot_v53_t;
typedef struct {
    uint32_t magic, format;
    int16_t par[V53_NPARAMS];
    uint16_t pool;
    uint8_t leds, piece, rsv0[2];
    slot_v53_t slot[NPIECES];
    uint8_t rsv[16];
} project_v53_t;

static void from_v53(const project_v53_t *o)
{
    int i, p;
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    proj.pool = o->pool;
    proj.leds = o->leds;
    proj.piece = o->piece < NPIECES ? o->piece : 0;
    for (p = 0; p < P_NPARAMS; p++)
        proj.par[p] = p < V53_NPARAMS ? o->par[p] : en_param_info(p)->def;
    for (i = 0; i < NPIECES; i++) {
        for (p = 0; p < P_NPARAMS; p++)
            proj.slot[i].par[p] = p < V53_NPARAMS ? o->slot[i].par[p] : en_param_info(p)->def;
        proj.slot[i].pool = o->slot[i].pool;
    }
    memset(projl.loop, 0, sizeof projl.loop);
}

/* BreatheFM with one loop for all the presets ("BF", 56 settings, 256 notes): the settings as they were; the loop
 * goes to the preset that was playing (its first 80 notes) */
#define V56_NPARAMS 56
typedef struct {
    int16_t par[V56_NPARAMS];
    uint16_t pool;
} slot_v56_t;
typedef struct {
    uint32_t magic, format;
    int16_t par[V56_NPARAMS];
    uint16_t pool;
    uint8_t leds, piece, rsv0[2];
    slot_v56_t slot[NPIECES];
    uint8_t rsv[16];
    uint16_t n, rsv1;
    struct { uint16_t t; uint8_t note, vel; } ev[256];
} project_v56_t;

/* a note as the loop builds before lengths kept it (16 bits where, a byte each note and velocity): struck */
static en_lnote_t old_note(uint16_t t, uint8_t note, uint8_t vel)
{
    return LN_MAKE(t, note, vel, 0u);
}

/* BreatheFM with a loop a preset but no lengths ("BG", 56 settings): the same, each note struck */
typedef struct {
    uint16_t n, rsv;
    struct { uint16_t t; uint8_t note, vel; } ev[EN_LREC_MAX];
} lrec_bg_t;
typedef struct {
    uint32_t magic, format;
    int16_t par[V56_NPARAMS];
    uint16_t pool;
    uint8_t leds, piece, rsv0[2];
    slot_v56_t slot[NPIECES];
    uint8_t rsv[16];
    lrec_bg_t loop[NPIECES];
} project_bg_t;

/* BreatheFM with held notes, before the bass's sound and the kit ("BH", 56 settings): all of it, the two new at their
 * defaults (the piece's recipe would give the same) */
typedef struct {
    uint32_t magic, format;
    int16_t par[V56_NPARAMS];
    uint16_t pool;
    uint8_t leds, piece, rsv0[2];
    slot_v56_t slot[NPIECES];
    uint8_t rsv[16];
    en_lrec_t loop[NPIECES];
} project_bh56_t;

static void from_bh56(const project_bh56_t *o)
{
    int i, p;
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    proj.pool = o->pool;
    proj.leds = o->leds;
    proj.piece = o->piece < NPIECES ? o->piece : 0;
    for (p = 0; p < P_NPARAMS; p++)
        proj.par[p] = p < V56_NPARAMS ? o->par[p] : en_param_info(p)->def;
    for (i = 0; i < NPIECES; i++) {
        for (p = 0; p < P_NPARAMS; p++)
            proj.slot[i].par[p] = p < V56_NPARAMS ? o->slot[i].par[p] : en_param_info(p)->def;
        proj.slot[i].pool = o->slot[i].pool;
        projl.loop[i] = o->loop[i];
    }
}

/* BreatheFM with the bass's sound and the kit, its loops still in the project ("BH", 58 settings): all of it, the
 * new settings at their defaults, the loops moved out */
#define V58_NPARAMS 58
typedef struct {
    int16_t par[V58_NPARAMS];
    uint16_t pool;
} slot_v58_t;
typedef struct {
    uint32_t magic, format;
    int16_t par[V58_NPARAMS];
    uint16_t pool;
    uint8_t leds, piece, rsv0[2];
    slot_v58_t slot[NPIECES];
    uint8_t rsv[16];
    en_lrec_t loop[NPIECES];
} project_bh58_t;

static void from_bh58(const project_bh58_t *o)
{
    int i, p;
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    proj.pool = o->pool;
    proj.leds = o->leds;
    proj.piece = o->piece < NPIECES ? o->piece : 0;
    for (p = 0; p < P_NPARAMS; p++)
        proj.par[p] = p < V58_NPARAMS ? o->par[p] : en_param_info(p)->def;
    for (i = 0; i < NPIECES; i++) {
        for (p = 0; p < P_NPARAMS; p++)
            proj.slot[i].par[p] = p < V58_NPARAMS ? o->slot[i].par[p] : en_param_info(p)->def;
        proj.slot[i].pool = o->slot[i].pool;
        projl.loop[i] = o->loop[i];
    }
}

/* BreatheFM with the noise and Snap in, the loops apart ("BI", 71 settings): all of it, the envelopes at their
 * defaults (as it sounded) */
#define V71_NPARAMS 71
typedef struct {
    int16_t par[V71_NPARAMS];
    uint16_t pool;
} slot_v71_t;
typedef struct {
    uint32_t magic, format;
    int16_t par[V71_NPARAMS];
    uint16_t pool;
    uint8_t leds, piece, rsv0[2];
    slot_v71_t slot[NPIECES];
    uint8_t rsv[16];
} project_bi71_t;

static void from_bi71(const project_bi71_t *o)
{
    int i, p;
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    proj.pool = o->pool;
    proj.leds = o->leds;
    proj.piece = o->piece < NPIECES ? o->piece : 0;
    for (p = 0; p < P_NPARAMS; p++)
        proj.par[p] = p < V71_NPARAMS ? o->par[p] : en_param_info(p)->def;
    for (i = 0; i < NPIECES; i++) {
        for (p = 0; p < P_NPARAMS; p++)
            proj.slot[i].par[p] = p < V71_NPARAMS ? o->slot[i].par[p] : en_param_info(p)->def;
        proj.slot[i].pool = o->slot[i].pool;
    }
}

static void from_bg(const project_bg_t *o)
{
    int i, k, p;
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    proj.pool = o->pool;
    proj.leds = o->leds;
    proj.piece = o->piece < NPIECES ? o->piece : 0;
    for (p = 0; p < P_NPARAMS; p++)
        proj.par[p] = p < V56_NPARAMS ? o->par[p] : en_param_info(p)->def;
    for (i = 0; i < NPIECES; i++) {
        for (p = 0; p < P_NPARAMS; p++)
            proj.slot[i].par[p] = p < V56_NPARAMS ? o->slot[i].par[p] : en_param_info(p)->def;
        proj.slot[i].pool = o->slot[i].pool;
        projl.loop[i].n = o->loop[i].n <= EN_LREC_MAX ? o->loop[i].n : 0;
        for (k = 0; k < projl.loop[i].n; k++)
            projl.loop[i].ev[k] = old_note(o->loop[i].ev[k].t, o->loop[i].ev[k].note, o->loop[i].ev[k].vel);
    }
}

static void from_v56(const project_v56_t *o)
{
    int i, p;
    proj.magic = PROJ_MAGIC;
    proj.format = PROJ_FORMAT;
    proj.pool = o->pool;
    proj.leds = o->leds;
    proj.piece = o->piece < NPIECES ? o->piece : 0;
    for (p = 0; p < P_NPARAMS; p++)
        proj.par[p] = p < V56_NPARAMS ? o->par[p] : en_param_info(p)->def;
    for (i = 0; i < NPIECES; i++) {
        for (p = 0; p < P_NPARAMS; p++)
            proj.slot[i].par[p] = p < V56_NPARAMS ? o->slot[i].par[p] : en_param_info(p)->def;
        proj.slot[i].pool = o->slot[i].pool;
    }
    memset(projl.loop, 0, sizeof projl.loop);
    for (i = 0; i < o->n && i < 256 && i < EN_LREC_MAX; i++)
        projl.loop[proj.piece].ev[i] = old_note(o->ev[i].t, o->ev[i].note, o->ev[i].vel);
    projl.loop[proj.piece].n = (uint16_t)i;
}

int project_load(void)
{
    static union {
        project_t now;
        project_v3_t v3;
        project_v53_t v53;
        project_v56_t v56;
        project_bg_t bg;
        project_bh56_t bh56;
        project_bh58_t bh58;
        project_bi71_t bi71;
    } buf;
    int n;
    memset(&buf, 0, sizeof buf);
    n = plat_store_load(OBJ_PROJ, &buf, sizeof buf);
    if (n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format == 3u)
        from_v3(&buf.v3);
    else if (n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format == (0x42460000u | V53_NPARAMS))
        from_v53(&buf.v53);
    else if (n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format == (0x42460000u | V56_NPARAMS))
        from_v56(&buf.v56);
    else if (n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format == (0x42470000u | V56_NPARAMS))
        from_bg(&buf.bg);
    else if (n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format == (0x42480000u | V56_NPARAMS))
        from_bh56(&buf.bh56);
    else if (n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format == (0x42480000u | V58_NPARAMS))
        from_bh58(&buf.bh58);
    else {
        const int bi71 = n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format == (0x42490000u | V71_NPARAMS);
        if (bi71)
            from_bi71(&buf.bi71);
        else
            proj = buf.now;
        if (proj.magic == PROJ_MAGIC && proj.format == PROJ_FORMAT) {   /* the loops, saved apart */
            static loops_t l;
            memset(&l, 0, sizeof l);
            if (plat_store_load(OBJ_LOOPS, &l, sizeof l) >= 8 && l.magic == LOOPS_MAGIC && l.format == LOOPS_FORMAT)
                memcpy(projl.loop, l.loop, sizeof projl.loop);
            else
                memset(projl.loop, 0, sizeof projl.loop);
            loops_saved = loops_hash();          /* as written (or none, and nothing to write) */
        }
    }
    {
        int i;
        for (i = 0; i < NPIECES; i++)
            if (projl.loop[i].n > EN_LREC_MAX)
                projl.loop[i].n = 0;
    }
    if (!(n >= 8 && buf.now.magic == PROJ_MAGIC && buf.now.format != PROJ_FORMAT))
        loops_saved = loops_hash();              /* nothing carried over: the loops as they are need no write */
    if (n >= 8 && project_valid())
        return 0;
    project_defaults();
    return -1;
}

int project_save(void)
{
    int r = 0;
    uint32_t h;
    keep();                                      /* the loop as it is now (a pass being recorded: so far) */
    h = loops_hash();
    if (h != loops_saved) {                      /* the loops written only when they changed */
        r = plat_store_save(OBJ_LOOPS, &projl, sizeof projl);
        if (r >= 0)
            loops_saved = h;
    }
    return plat_store_save(OBJ_PROJ, &proj, sizeof proj) | (r < 0 ? r : 0);
}

void project_piece(int i)
{
    keep();
    proj.piece = (uint8_t)((i % NPIECES + NPIECES) % NPIECES);
    take(&proj.slot[proj.piece]);
    en_lrec_post(&projl.loop[proj.piece]);       /* its own loop (the recipe, SAVE held, keeps it) */
}

void project_piece_reset(void)
{
    slot_t s;
    recipe(proj.piece, &s);
    take(&s);
}

void project_apply(void)
{
    int i;
    for (i = 0; i < P_NPARAMS; i++)
        en_set(i, proj.par[i]);
    en_pool(proj.pool);
}
