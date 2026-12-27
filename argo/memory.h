/* SPDX-License-Identifier: GPL-3.0-only */
/* What the player made of each scene. `mine` has every scene as it is now, but for the one that plays, which is
 * kept.now; `store` has them as SAVE last wrote them (as they were made, before the first). scenes.h is never written:
 * a scene as it was made can always be had again.
 *
 * The scene that plays saves itself with the settings record two seconds after a change; SAVE writes all of them to
 * ARGO's bank. TOUCH, VOICES and the automatic after-touch are the player's and the keyboard's, not a scene's. */
#define STORE_MAGIC 0x31534741u                  /* "AGS1" */
typedef struct { uint32_t magic; uint16_t count, size; take_t s[SCENE_N]; char name[UP_NAME]; } store_t;   /* name: the piece's in UPLOAD */
_Static_assert(sizeof(store_t) <= HB_BANK_MAX, "the scenes fit the bank");
_Static_assert(offsetof(store_t, name) == 8u + SCENE_N * sizeof(take_t), "the name follows the scenes");
_Static_assert(sizeof kept <= 240, "the settings record");
static take_t mine[SCENE_N];
static store_t store;
static union { store_t s; uint8_t b[HB_BANK_MAX]; } flash;   /* what goes to or comes from it: the scenes, the name, then a song (song.h), if any */
enum { SCENES_END = offsetof(store_t, name) + UP_NAME };
_Static_assert(SCENES_END + SONG_MAX <= HB_BANK_MAX, "the longest song fits behind the scenes");
static uint32_t store_song;                      /* the sum of the song SAVE wrote; 0 none */
static uint32_t save_failed;
static char up_name[UP_NAME];
static take_t came;                              /* the piece as the computer sent it, until SAVE has it */
static uint32_t came_new;
static const char *scene_name(uint32_t n) { return n == UPLOAD && up_name[0] ? up_name : n == SONG && songs[song_next].size ? (const char *)songs[song_next].f + 12 : SCENES[n].name; }

static void mix_old(take_t *t, uint32_t n) { for (uint32_t i = 0; i < MIXES; i++) t->mix[i] = mix_was(t, i, SCENES[n].held); }
static take_t original(uint32_t n)
{
    if (n == SONG && songs[song_next].size) return song_take(&songs[song_next]);
    take_t t = {0};
    for (uint32_t i = 0; i < K_SCENE; i++) t.v[i] = SCENES[n].v[i];
    t.v[K_SCENE] = (uint8_t)n;
    t.v[K_LOW] = SCENES[n].low_sound;
    t.cs[MD_CS80_SOUND - 1] = SCENES[n].lead;
    t.cs[MD_CS80_TOUCH_BRILL - 1] = (uint8_t)lead_open(SCENES[n].lead);
    t.cs[MD_CS80_LEVEL - 1] = n == NIGHT_FALL ? 98 : 100;
    t.own = CS_ALWAYS;
    const char *l[LINES] = {SCENES[n].low, SCENES[n].drum, SCENES[n].snare};
    for (uint32_t k = 0; k < LINES; k++) for (uint32_t i = 0; i < STEPS; i++) t.p.line[k][i] = l[k] ? l[k][i] : '.';
    for (uint32_t i = 0; i < CHORDS; i++) t.p.ch[i] = SCENES[n].ch[i];
    mix_old(&t, n);
    return t;
}
static int same(const take_t *a, const take_t *b)
{
    const uint8_t *p = (const uint8_t *)a, *q = (const uint8_t *)b;
    for (uint32_t i = 0; i < sizeof *a; i++) if (p[i] != q[i]) return 0;
    return 1;
}
static int take_ok(const take_t *t, uint32_t n)  /* every value one its knob could have left */
{
    if (t->v[K_SCENE] != n || t->cs[MD_CS80_SOUND - 1] >= MD_CS80_SOUNDS ||
        (t->own & CS_ALWAYS) != CS_ALWAYS || t->own & (CS_PLAYER | ~CS_ALL)) return 0;
    if (!pat_ok(&t->p)) return 0;
    for (uint32_t i = 0; i < CHANNELS; i++) if (FADER[i].kind >= M_FIRST && t->mix[FADER[i].kind - M_FIRST] > FADER[i].hi) return 0;
    for (uint32_t p = 0; p < PAGES; p++) for (uint32_t i = 0; i < 4u; i++) {
        const knob_t *k = &KNOB[p][i];
        if (k->kind > K_CS || !k->hi) continue;
        int32_t v = k->kind == K_CS ? t->cs[k->id - 1] : t->v[k->kind];
        if (k->kind == K_CS && !(t->own & CS_BIT(k->id))) { if (v) return 0; continue; }
        if (v < k->lo || v > k->hi) return 0;
    }
    return 1;
}
static int song_kept(void) { return store_song == (songs[song_next].size ? songs[song_next].sum : 0); }
static int unsaved(void)
{
    uint32_t n = kept.now.v[K_SCENE];
    if (save_failed || !song_kept() || !same(&kept.now, &store.s[n])) return 1;
    for (uint32_t i = 0; i < SCENE_N; i++) if (i != n && !same(&mine[i], &store.s[i])) return 1;
    for (uint32_t i = 0; i < UP_NAME; i++) if (up_name[i] != store.name[i]) return 1;
    return 0;
}
/* A bank of fewer scenes, or whose scenes had fewer values, is good for what it has: both only grow at the end. */
static void store_load(void)
{
    const store_t *w = &flash.s;
    int got = -1;
    uint32_t scenes = 0, more = 0;
    for (uint32_t i = 0; i < UP_NAME; i++) store.name[i] = 0;
    store_song = came_new = 0;
    if (HB_HOST_HAS(H, bank_load_n)) got = H->bank_load_n(1, &flash, sizeof flash);
    if (got >= 8 && w->magic == STORE_MAGIC && w->size && w->size <= sizeof(take_t) && w->count <= SCENE_N) scenes = 8u + (uint32_t)w->count * w->size;
    if (scenes && (uint32_t)got > scenes) more = (uint32_t)got - scenes;   /* the name, or the name and a song */
    if (scenes > (uint32_t)(got < 0 ? 0 : got) || (more && (more < UP_NAME || flash.b[scenes + UP_NAME - 1u]))) scenes = more = 0;
    if (more > UP_NAME && more - UP_NAME <= SONG_MAX) {
        uint32_t spare = song_now ^ 1u, n = more - UP_NAME;
        for (uint32_t i = 0; i < n; i++) songs[spare].f[i] = flash.b[scenes + UP_NAME + i];
        if (song_good(&songs[spare], n)) { song_next = spare; store_song = songs[spare].sum; }
        else H->log("argo: the song kept is damaged");
    }
    for (uint32_t i = 0; i < SCENE_N; i++) store.s[i] = original(i);
    for (uint32_t i = 0; scenes && i < w->count; i++) {
        const uint8_t *from = flash.b + 8u + i * w->size;
        take_t t = original(i);
        for (uint32_t b = 0; b < w->size; b++) ((uint8_t *)&t)[b] = from[b];
        if (w->size < sizeof(take_t)) mix_old(&t, i);   /* (from before the mix: the balance it had) */
        if (take_ok(&t, i)) store.s[i] = t;
    }
    if (more) for (uint32_t i = 0; i < UP_NAME; i++) store.name[i] = (char)flash.b[scenes + i];
    for (uint32_t i = 0; i < UP_NAME; i++) up_name[i] = store.name[i];
    for (uint32_t i = 0; i < SCENE_N; i++) mine[i] = store.s[i];
}
static void save_all(void)
{
    const song_t *s = song_ui();
    mine[kept.now.v[K_SCENE]] = kept.now;
    save();
    flash.s.magic = STORE_MAGIC;
    flash.s.count = SCENE_N;
    flash.s.size = sizeof(take_t);
    for (uint32_t i = 0; i < SCENE_N; i++) flash.s.s[i] = mine[i];
    for (uint32_t i = 0; i < UP_NAME; i++) flash.s.name[i] = up_name[i];
    for (uint32_t i = 0; s && i < s->size; i++) flash.b[SCENES_END + i] = s->f[i];
    save_failed = !HB_HOST_HAS(H, bank_save_n) || H->bank_save_n(1, &flash, SCENES_END + (s ? s->size : 0)) < 0;
    if (!save_failed) {
        for (uint32_t i = 0; i < SCENE_N; i++) store.s[i] = mine[i];
        for (uint32_t i = 0; i < UP_NAME; i++) store.name[i] = up_name[i];
        store_song = s ? s->sum : 0;
        came_new = 0;
    }
    H->log(save_failed ? "argo: the scenes were not saved" : "argo: scenes saved");
    say_it(save_failed ? "NOT SAVED" : "ALL SCENES SAVED");
}
/* the settings record; one from before the mix is the same but for its end */
static int record_load(void)
{
    if (!H->load(&kept, sizeof kept)) return 0;
    if (H->load(&kept, offsetof(__typeof__(kept), now) + offsetof(take_t, mix)) || kept.now.v[K_SCENE] >= SCENE_N) return 1;
    mix_old(&kept.now, kept.now.v[K_SCENE]);
    return 0;
}
static void take_send(void)                      /* kept.now to everything it moves */
{
    for (uint32_t i = 0; i < K_KEPT; i++)        /* (BACK sends FAT and SOUND too, LOW sends DRONE) */
        if (i != K_FAT && i != K_SOUND && i != K_DRONE) kept_send(i);
    for (uint32_t id = 1; id <= MD_CS80_SETTINGS_BYTES; id++) if (kept.now.own & CS_BIT(id)) {
        param(TO_CS, id, kept.now.cs[id - 1]);   /* (SOUND is the first: it sets the ones that are not its own) */
        shown[id] = kept.now.cs[id - 1];
    }
    for (uint32_t i = 0; i < MIXES; i++) mix_send(i);
    fade_snap++;
    pat_send();
    touch();
    drawn = ~0u;
}
/* SEL held, SAVE: this scene as saved; as it already is that, as it was made. A song or a piece that SAVE has not had: as it came */
static void scene_back(void)
{
    uint32_t n = kept.now.v[K_SCENE];
    take_t first = n == UPLOAD && came_new ? came : original(n), saved = (n == UPLOAD && came_new) || (n == SONG && !song_kept()) ? first : store.s[n];
    if (same(&kept.now, &first) && same(&saved, &first)) { say_it("AS IT WAS MADE"); return; }
    if (!same(&kept.now, &saved)) { kept.now = saved; say_it(same(&kept.now, &first) ? "AS IT WAS MADE" : "THE SAVED ONE"); }
    else { kept.now = first; say_it("AS IT WAS MADE"); }
    take_send();
}
