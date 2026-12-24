/* SPDX-License-Identifier: GPL-3.0-only */
/* A scene has three parts, SEQ steps through them on the bar: QUIET (strings, dark and low, and a held bass), BUILD (its line
 * opens, no drums) and FULL, with a fill on the toms before it. `held`: the sound of a bass that holds the root and its octave
 * while the line plays beside it (0: the line is the bass). `start`: 1 to begin QUIET. */
/* ARGO's backings. A scene is every value of the pages, the lead's and the bass's sounds, and what plays by itself while
 * a chord is held: two bars of sixteenths a line. The chords are the player's: a line only says which note of them.
 *   low    . silence  - the last goes on  0 root  5 fifth  7 seventh  8 octave  9 tenth ... a to h: the chord's own notes from
 *          the lowest up, on into the octaves above. No line: the bass is a drone
 *          `up`: semitones the figures play above the drone's place
 *   drum   the kettledrum: X x root loud, soft; F f the fifth below; r a soft double stroke
 *          K the big beat: clean, its pitch falling (city_tom)
 *   snare  S s loud, soft; r a double stroke; C c the cymbal */
typedef struct { const char *name; uint8_t lead, low_sound, up; const char *low, *drum, *snare; uint8_t v[K_KEPT], held, start; } scene_t;
enum { NIGHT_FALL = 10 };  /* (after EMPTY: scene numbers are saved) */
#define ALWAYS [K_SPLIT] = 60
static const scene_t SCENES[] = {
    {"NIGHT RAIN", 69, 71, 0, 0, 0, 0,              /* slow minor pads, rain, a lonely lead */
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 75, [K_SOUND] = 0, [K_FAT] = 45, [K_DRONE] = 60, [K_ECHO] = 28, [K_TIME] = 45, [K_HALL] = 62, [K_WIND] = 12,
      [K_RAIN] = 35, [K_THUNDER] = 30, [K_RUMBLE] = 30, [K_SLIDES] = 35, [K_DRUM] = 80, [K_MOVE] = 60, [K_TEMPO] = 60}},
    {"VICTORY", 0, 66, 12,                           /* a steady muted pulse, an echoing snare, brass */
     "0000000000000000" "0000000000005588", "X...............X.......x...F...", "....s.......s.......s.......s.C.",
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 85, [K_SOUND] = 2, [K_FAT] = 55, [K_DRONE] = 130, [K_LOW_ECHO] = 20, [K_ECHO] = 22, [K_TIME] = 44, [K_HALL] = 55,
      [K_DRUM] = 70, [K_SNARE] = 40, [K_TEMPO] = 68}},
    {"LONG MARCH", 69, 66, 12,                       /* an echoing bass figure, a snare that marches */
     "0..0..8.5..0..7." "0..0..8.5..7..5.", "X.......x.......X.......x..xF...", "s...s.rss...s.s.s...s.rss.rrs.s.",
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 80, [K_SOUND] = 12, [K_FAT] = 50, [K_DRONE] = 130, [K_LOW_ECHO] = 45, [K_ECHO] = 28, [K_TIME] = 53, [K_HALL] = 50,
      [K_WIND] = 9, [K_DRUM] = 65, [K_SNARE] = 42, [K_TEMPO] = 84}},
    {"STAR FIELD", 69, 28, 12,                       /* a fast bubbling sequence under slow strings */
     "0c8db0ec0b8cd0fe" "0c8db0ec0h8gf0ed", "X...............................", "..............................C.",
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 85, [K_SOUND] = 8, [K_FAT] = 50, [K_DRONE] = 150, [K_LOW_ECHO] = 35, [K_ECHO] = 28, [K_TIME] = 34, [K_HALL] = 50,
      [K_SLIDES] = 45, [K_DRUM] = 60, [K_SNARE] = 40, [K_TEMPO] = 132}},
    {"CONQUEST", 38, 71, 0,                         /* heavy kettledrums, choir and strings together */
     "0-------------0-" "0-------5---7---", "X..x..X.X..x..F.X..x..X.X.xxFFrr", "C...............c...........r.rr",
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 85, [K_SOUND] = 6, [K_FAT] = 80, [K_DRONE] = 60, [K_ECHO] = 20, [K_TIME] = 50, [K_HALL] = 68,
      [K_RUMBLE] = 18, [K_DRUM] = 85, [K_SNARE] = 35, [K_MOVE] = 40, [K_TEMPO] = 76}},
    {"QUIET SEA", 60, 43, 12,                         /* soft broken chords on an electric piano, warm strings */
     "a.c.d.e.d.c.b.c." "a.c.d.f.e.d.c.b.", 0, 0,
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 105, [K_SOUND] = 0, [K_FAT] = 40, [K_DRONE] = 170, [K_LOW_ECHO] = 25, [K_ECHO] = 25, [K_TIME] = 42, [K_HALL] = 60,
      [K_WIND] = 12, [K_RAIN] = 14, [K_TEMPO] = 66}},
    {"TEARS", 69, 61, 24,                        /* a farewell in the rain: warm strings, bells falling slowly, no drums */
     "h-----f---e-----d-------........", 0, 0,
     {ALWAYS, [K_COLOUR] = 40, [K_BACK] = 95, [K_SOUND] = 2, [K_FAT] = 60, [K_DRONE] = 150, [K_LOW_ECHO] = 40, [K_ECHO] = 32, [K_TIME] = 58,
      [K_HALL] = 72, [K_WIND] = 7, [K_RAIN] = 36, [K_THUNDER] = 10, [K_TEMPO] = 54}},
    {"LAST FLIGHT", 69, 28, 0,                   /* the credits roll: almost nothing, then strings, then all of it */
     "bcdgbcdgbcdgbcdg" "bcdgbcdgbcdgbcdg", "K...........K...K...........K...", "........S...............S.......",
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 100, [K_SOUND] = 2, [K_FAT] = 60, [K_DRONE] = 110, [K_LOW_ECHO] = 12, [K_ECHO] = 28, [K_TIME] = 38,
      [K_HALL] = 58, [K_DRUM] = 100, [K_SNARE] = 75, [K_MOVE] = 15, [K_TEMPO] = 118}, 71, 1},
    {"LONG NIGHT", 69, 61, 24,                   /* slow and dark: the lead alone over strings, a roll, the big hit, and away */
     "h-------........f-------........", "................x...........x...", 0,
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 66, [K_SOUND] = 2, [K_FAT] = 60, [K_DRONE] = 110, [K_LOW_ECHO] = 35, [K_ECHO] = 30, [K_TIME] = 58,
      [K_HALL] = 66, [K_RAIN] = 5, [K_THUNDER] = 12, [K_DRUM] = 100, [K_MOVE] = 25, [K_TEMPO] = 78}, 71, 1},
    {"EMPTY", 69, 71, 0, 0, 0, 0,                   /* strings and a hall: to start from */
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 70, [K_ECHO] = 20, [K_TIME] = 45, [K_HALL] = 50, [K_TEMPO] = 80}},
    [NIGHT_FALL] = {"NIGHT FALL", 69, 71, 0, 0, 0, 0,
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 55, [K_FAT] = 45, [K_DRONE] = 60,
      [K_ECHO] = 40, [K_TIME] = 52, [K_HALL] = 78, [K_WIND] = 12,
      [K_RUMBLE] = 30, [K_MOVE] = 60, [K_TEMPO] = 60}}};
#define SCENE_N (sizeof SCENES / sizeof SCENES[0])
