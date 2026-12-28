/* SPDX-License-Identifier: GPL-3.0-only */
/* A scene has three parts, SEQ steps through them on the bar: QUIET (strings, dark and low, and a held bass), BUILD (its line
 * opens, no drums) and FULL, with a fill on the toms before it. `held`: the sound of a bass that holds the root and its octave
 * while the line plays beside it (0: the line is the bass). `start`: 1 to begin QUIET. `dark`: how far FULL opens
 * the strings, of 4096 (1000: about 1.7 kHz, 12 dB an octave; 0: all). `start` 2: it unfolds like a film's opening: deep tones, then
 * strings, a surge, the big hit, and all of it. `breath`: how loud the deep tones are (night_breath), 0 none.
 * `layer`: the CS-80 sound FAT brings under the string machine, where it is not the CS-80's strings.
 * `drive` (with `held`): in FULL the line is the bass, dark and dry, the held one steps back under it; a roll leads into the chords' next round.
 * 2: and the line is there from the first bar, muted, before anything else opens. 3: so too, but the line is a figure and not the bass:
 * no roll, no ticks. `bright`, `loud`: how far such a line opens in FULL and its gain there, both of 4096 (0: the usual) */
/* GLIMT's backings. A scene is every value of the pages, the lead's and the bass's sounds, and what plays by itself while
 * a chord is held: two bars of sixteenths a line. The chords are the player's: a line only says which note of them.
 *   low    . silence  - the last goes on  0 root  5 fifth  7 seventh  8 octave  9 tenth ... a to h: the chord's own notes from
 *          the lowest up, on into the octaves above. No line: the bass is a drone
 *          `up`: semitones the figures play above the drone's place
 *   drum   the kettledrum: X x root loud, soft; F f the fifth below; r a soft double stroke
 *          K the big beat: clean, its pitch falling (city_tom)
 *   snare  S s loud, soft; r a double stroke; C c the cymbal
 *   ch     the chords PLAY goes round by itself, up to eight: the notes from the lowest up, and how many beats. All our own. */
typedef struct { uint8_t key[4], beats; } chord_t;                       /* beats 0: the chords end before it */
enum { LOW, DRUM, SNARE, LINES, STEPS = 32, CHORDS = 8 };
typedef struct { char line[LINES][STEPS]; chord_t ch[CHORDS]; } pat_t;   /* what a scene plays, as the player has it */
typedef struct { const char *name; uint8_t lead, low_sound, up; const char *low, *drum, *snare; uint8_t v[K_KEPT], held, start; chord_t ch[CHORDS]; uint16_t dark; uint8_t breath, drive; const char *layer; uint16_t bright, loud; } scene_t;
enum { NIGHT_FALL = 10 };  /* (after EMPTY: scene numbers are saved) */
#define ALWAYS [K_SPLIT] = 60
static const scene_t SCENES[] = {
    {"NIGHT RAIN", 69, 71, 0, 0, 0, 0,              /* slow minor pads, rain, a lonely lead */
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 50, [K_SOUND] = 0, [K_FAT] = 45, [K_DRONE] = 140, [K_ECHO] = 28, [K_TIME] = 45, [K_HALL] = 62, [K_WIND] = 12,
      [K_RAIN] = 35, [K_THUNDER] = 45, [K_RUMBLE] = 45, [K_SLIDES] = 35, [K_DRUM] = 80, [K_MOVE] = 60, [K_TEMPO] = 60},
     .ch = {{{45,52,57,59},6}, {{41,53,57,59},6}, {{50,53,57},6}, {{40,52,55,59},6}}, .dark = 1000, .breath = 40},
    {"CHARIOTS", 74, 66, 12,                         /* a steady muted pulse, an echoing snare, a piano before slow brass */
     "0000000000000000" "0000000000005588", "X...............X.......x...F...", "....S.......S.......S.....s.S...",
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 88, [K_SOUND] = 2, [K_FAT] = 75, [K_DRONE] = 50, [K_LOW_ECHO] = 40, [K_ECHO] = 22, [K_TIME] = 44, [K_HALL] = 55,
      [K_DRUM] = 40, [K_SNARE] = 95, [K_TEMPO] = 68}, 71, 1,
     .ch = {{{48,52,55},4}, {{41,53,57},4}, {{43,55,59},4}, {{45,52,57},4}, {{41,53,57},4}, {{48,52,55},4}, {{43,50,55},4}, {{43,53,59},4}}, .dark = 2000, .drive = 2, .layer = "CS BRASS 2"},
    {"LONG MARCH", 5, 66, 12,                       /* an echoing bass figure, a snare that marches */
     "0..0..8.5..0..7." "0..0..8.5..7..5.", "X.......x.......X.......x..xF...", "s...s.rss...s.s.s...s.rss.rrs.s.",
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 85, [K_SOUND] = 12, [K_FAT] = 55, [K_DRONE] = 80, [K_LOW_ECHO] = 45, [K_ECHO] = 28, [K_TIME] = 53, [K_HALL] = 50,
      [K_WIND] = 9, [K_DRUM] = 42, [K_SNARE] = 90, [K_TEMPO] = 84}, 71, 1,
     .ch = {{{38,50,53,57},8}, {{46,50,53},8}, {{43,50,55},8}, {{45,49,52,57},8}}, .dark = 2200, .drive = 2, .bright = 1500},
    {"STAR FIELD", 69, 28, 12,                       /* a fast bubbling sequence under slow strings */
     "0c8db0ec0b8cd0fe" "0c8db0ec0h8gf0ed", "X...............................", "..............................C.",
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 100, [K_SOUND] = 13, [K_FAT] = 60, [K_DRONE] = 150, [K_LOW_ECHO] = 35, [K_ECHO] = 28, [K_TIME] = 34, [K_HALL] = 50,
      [K_SLIDES] = 45, [K_DRUM] = 38, [K_SNARE] = 40, [K_TEMPO] = 132}, 0, 1,
     .ch = {{{40,52,55,59},8}, {{48,52,55,59},8}, {{45,52,57},8}, {{47,54,57},8}, {{40,52,55,59},8}, {{43,50,55,59},8}}, .dark = 2600, .drive = 3, .bright = 3600, .loud = 6000},
    {"CONQUEST", 38, 71, 0,                         /* heavy kettledrums, choir and strings together */
     "0-------------0-" "0-------5---7---", "X..x..X.X..x..F.X..x..X.X.xxFFrr", "C...............c...........r.rr",
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 112, [K_SOUND] = 6, [K_FAT] = 90, [K_DRONE] = 72, [K_ECHO] = 20, [K_TIME] = 50, [K_HALL] = 68,
      [K_RUMBLE] = 10, [K_DRUM] = 50, [K_SNARE] = 60, [K_MOVE] = 40, [K_TEMPO] = 76}, 0, 1,
     .ch = {{{38,50,53,57},8}, {{46,53,58},8}, {{41,53,57},8}, {{45,52,57},8}}, .dark = 2800, .drive = 3, .bright = 2400, .loud = 6000},
    {"QUIET SEA", 60, 43, 12,                         /* soft broken chords on an electric piano, warm strings */
     "a.c.d.e.d.c.b.c." "a.c.d.f.e.d.c.b.", 0, 0,
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 105, [K_SOUND] = 0, [K_FAT] = 40, [K_DRONE] = 170, [K_LOW_ECHO] = 25, [K_ECHO] = 25, [K_TIME] = 42, [K_HALL] = 60,
      [K_WIND] = 12, [K_RAIN] = 14, [K_TEMPO] = 66}, 0, 1,
     .ch = {{{43,50,55,59},8}, {{40,52,55,59},8}, {{48,52,55},8}, {{50,54,57},8}}, .drive = 3, .bright = 3600, .loud = 6500},
    {"TEARS", 69, 61, 24,                        /* a farewell in the rain: warm strings, bells falling slowly, no drums */
     "h-----f---e-----d-------........", 0, 0,
     {ALWAYS, [K_COLOUR] = 40, [K_RUMBLE] = 22, [K_BACK] = 80, [K_SOUND] = 2, [K_FAT] = 60, [K_DRONE] = 150, [K_LOW_ECHO] = 40, [K_ECHO] = 32, [K_TIME] = 58,
      [K_HALL] = 72, [K_WIND] = 7, [K_RAIN] = 36, [K_THUNDER] = 18, [K_TEMPO] = 54}, 0, 1,
     .ch = {{{34,53,57,62},8}, {{31,50,58,62},8}, {{39,55,58,62},8}, {{41,53,57,60},8}}, .dark = 1500, .drive = 3, .bright = 4096, .loud = 4600},
    {"LAST FLIGHT", 69, 28, 12,                  /* the credits roll: almost nothing, then strings, then all of it */
     "0058058900587895" "0058058908579589", "X.........................f.....", "....s.......s.......s.......s...",
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 80, [K_SOUND] = 2, [K_FAT] = 60, [K_DRONE] = 60, [K_LOW_ECHO] = 12, [K_ECHO] = 28, [K_TIME] = 38,
      [K_HALL] = 58, [K_DRUM] = 40, [K_SNARE] = 62, [K_MOVE] = 15, [K_SLIDES] = 30, [K_TEMPO] = 113}, 71, 1,
     .ch = {{{40,52,55,59},8}, {{48,52,55,60},4}, {{38,50,54,57},4}, {{40,52,55,59},4}, {{45,52,57,60},4}, {{43,50,55,59},4}, {{47,54,57,59},4}}, .drive = 1},
    {"LONG NIGHT", 69, 61, 24,                   /* slow and dark: the lead alone over strings, a roll, the big hit, and away */
     "h-------........f-------........", "................x...........x...", 0,
     {ALWAYS, [K_COLOUR] = 20, [K_RUMBLE] = 20, [K_BACK] = 88, [K_SOUND] = 2, [K_FAT] = 60, [K_DRONE] = 78, [K_LOW_ECHO] = 35, [K_ECHO] = 30, [K_TIME] = 58,
      [K_HALL] = 66, [K_RAIN] = 5, [K_THUNDER] = 28, [K_DRUM] = 100, [K_MOVE] = 25, [K_TEMPO] = 78}, 71, 1,
     .ch = {{{48,51,55},8}, {{44,51,56,60},8}, {{41,53,56,60},8}, {{43,50,55,58},8}}, .dark = 1500},
    {"EMPTY", 69, 71, 0, 0, 0, 0,                   /* strings and a hall: to start from */
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 70, [K_ECHO] = 20, [K_TIME] = 45, [K_HALL] = 50, [K_TEMPO] = 80}},
    [NIGHT_FALL] = {"NIGHT FALL", 69, 71, 0, 0, 0, 0,
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 48, [K_FAT] = 45, [K_DRONE] = 120,
      [K_ECHO] = 40, [K_TIME] = 52, [K_HALL] = 78, [K_WIND] = 12,
      [K_RUMBLE] = 35, [K_MOVE] = 60, [K_TEMPO] = 60}, .dark = 1000, .breath = 40},
    {"HER SONG", 73, 64, 24,                     /* a wordless voice over glass and harp that ripple through an echo; no drums */
     "a...c...d...f.h...g...f...d.c.b.", 0, 0,
     {ALWAYS, [K_COLOUR] = 45, [K_BACK] = 58, [K_SOUND] = 0, [K_FAT] = 45, [K_DRONE] = 130, [K_LOW_ECHO] = 55, [K_ECHO] = 30, [K_TIME] = 48,
      [K_HALL] = 74, [K_WIND] = 6, [K_RAIN] = 8, [K_TEMPO] = 66},
     .ch = {{{35,54,57,62},8}, {{43,55,59,62},8}, {{38,54,57,61},8}, {{45,52,57,61},8},
            {{40,55,59,66},8}, {{35,54,57,62},8}, {{43,54,59,62},8}, {{42,52,57,61},8}}, .dark = 2000, .drive = 3, .bright = 3600, .loud = 4600},
    {"NIGHT CITY", 69, 71, 0, 0, 0, 0,              /* an opening: the deep tones alone, strings, a surge and the big hit, then the whole night */
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 55, [K_SOUND] = 0, [K_FAT] = 60, [K_DRONE] = 90, [K_ECHO] = 32, [K_TIME] = 48, [K_HALL] = 70, [K_WIND] = 10,
      [K_RAIN] = 24, [K_THUNDER] = 24, [K_RUMBLE] = 48, [K_SLIDES] = 55, [K_DRUM] = 58, [K_MOVE] = 50, [K_TEMPO] = 66}, 0, 2,
     .ch = {{{38,50,53,57},6}, {{34,50,53,57},6}, {{43,50,53,58},6}, {{45,50,52,57},6}}, .dark = 1300, .breath = 100},
    {"UPLOAD", 69, 28, 12, 0, 0, 0,              /* empty until a piece comes from the computer (upload.h) */
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 70, [K_SOUND] = 5, [K_ECHO] = 20, [K_TIME] = 45, [K_HALL] = 50, [K_TEMPO] = 80}, 71, 1, .drive = 1},
    {"SONG", 69, 28, 0, 0, 0, 0,                 /* PLAY-ALONG: a whole backing from the computer (song.h), its levels with it */
     {ALWAYS, [K_COLOUR] = 20, [K_BACK] = 70, [K_SOUND] = 5, [K_DRONE] = 60, [K_ECHO] = 30, [K_TIME] = 42, [K_HALL] = 55, [K_TEMPO] = 100}, 71, 0}};
#define SCENE_N (sizeof SCENES / sizeof SCENES[0])
enum { UPLOAD = 13, SONG = 14, UP_NAME = 12 };          /* their numbers are saved too */
