/* Kalamees: winter survival on the ice. The whole game, portable C.
 *
 * Rules (from the v3 design): woods on the left (chop trees for logs), the underground
 * bunker in the middle (stove: logs for heat, cook fish), the frozen lake on the right
 * (drill holes, set perch lines and pike tip-ups, land fish when the flag goes up).
 * Food drains in real time and faster when the stove is cold; at zero food you lose a
 * heart every 12 h; no hearts = start over.
 *
 * Time: one game minute = 60 seconds of the device clock (plat_unix_time). All timers
 * keep running while the game is off; on start the core fast-forwards minute by minute.
 * Animation uses plat_millis(). Integer maths only; all state is static (no malloc). */
#include "platform.h"
#include "gfx.h"
#include "assets.h"
#include "tune.h"
/* The Game & Watch has little RAM for code: from SMALL_CODE on it is compiled to be small, from FAST_CODE on to be fast
 * (gw/kalamees_core.c). Elsewhere they are empty. */
#ifndef SMALL_CODE
#define SMALL_CODE
#define FAST_CODE
#endif

/* ------------------------------------------------------------------ tuning */
#define SAVE_MAGIC 0x4B4C4D31u /* "KLM1" */
/* Save format rule: never move or resize a field; add new ones at the END of Save and
 * bump SAVE_VERSION, then give them defaults in migrate(). Saves from SAVE_OLDEST on load. */
#define SAVE_VERSION 58
#define SAVE_OLDEST 5
#define SEC_PER_MIN 60
#define DAY 1440
#define FOOD_ONE 14400            /* food units per food point */
#define FOOD_MAX (100 * FOOD_ONE)
#define ENERGY_ONE FOOD_ONE         /* energy units per point (Silver: an energy meter, v17) */
#define ENERGY_MAX (100 * ENERGY_ONE)
#define MAX_HOLES 10
#define MAX_PACK 27               /* v34: 12 places, upgraded at the workbench to 15 and 18 (Silver); v52: on to 21, 24 and 27 (Silver, Dec 26) */
#define V51_PACK 18               /* the places Save.pack had before that */
#define OLD_PACK 12
#define MAX_SLED 30                /* sled holds 10 + 5 per upgrade, 4 of them (Silver, Dec 24: a last one for silver; 25 before) */
#define OLD_SLED 25                /* the places Save.sled had before that */
#define NTREES 17                 /* trees in Save.trees (v1..v8); the western ones are in Save.trees_w */
#define NTREES_W 14               /* v9: bog and old forest trees, Save.trees_w */
#define NTREES_W_SAVED 15         /* Save.trees_w keeps its 15 slots; slot 0 was the birch where the willow stands now (Silver, Dec 25) */
#define NTREES_W2 6               /* v10: mixed woods trees, Save.trees_w2 */
#define NTREES_M 2                /* v24: maples at the dark forest's edge, Save.trees_m (v27: two) */
#define NTREES_M_SAVED 3          /* Save.trees_m keeps its 3 slots; slot 0 is the maple taken off the ice in v27 */
#define NTREES_ALL (NTREES + NTREES_W + NTREES_W2 + NTREES_M)
/* World, west to east: the bog (0..1120; from 640 on it is the one there was before v56) | mixed woods (1120..1440) | the river (1440..1760) |
 * old forest (1760..2400) | deep woods (2400..3040) | the picture: woods, bunker, shore lake
 * (3040..4396) | far ice (4396..5036) | the dark forest (5036..5996) | the darkest. Bog, mixed woods and old forest (Silver, Dec 17) are the deep
 * woods' soil with their own sky-and-treeline band on top (art/scripts/west.py, raba.py) and
 * things buried under them (UNDER, art/scripts/under.py). The other new areas repeat and
 * mirror parts of the picture. OFS is where the picture starts. */
#define BOG_OLD 640               /* v56: the open raba (Silver, Dec 30: "bog should be expanded further"), so much went in west of the bog there was; art/hd/raba.py has the same number twice */
#define BOG_W (BOG_OLD + 480)     /* v12: the bog has no snow (Silver: for growing potatoes) */
#define MIX_X BOG_W
#define COMPOST_X (BOG_OLD + 246)             /* the middle of the compost pile with the worms (Silver, Dec 23) */
#define WILLOW_X (BOG_OLD + 40)               /* the old willow in the bog, its bark is fibre for cord (Dec 25; a birch stood here before) */
#define NPLOTS 4                  /* v13: potato plots on the bog's field (Silver) */
#define NIRON 6                   /* v57: lumps of bog iron just under the moss (Silver, Dec 30: "a few more close to surface iron balls"), art/hd/raba.py IRON */
static const int16_t IRON_X[NIRON] = {78, 196, 322, 446, 574, 1030};
static const int16_t PLOT_X[NPLOTS] = {BOG_OLD + 158, BOG_OLD + 174, BOG_OLD + 190, BOG_OLD + 206};
#define RIVER_X (MIX_X + 320)               /* v12: frozen river for trout between the mixed woods and the old forest */
#define RIVER_W 320
#define PACK_COLS 3               /* pack grid columns (cells fit the 38 px pike) */
#define CAT_X (MIX_X + 212)       /* v20: the wild cat sits between two trees in the mixed woods */
#define CAT_HOME_X (OFS + 380)    /* and sleeps in front of the stove once it lives in the bunker */
#define RIVER_ICE0 (RIVER_X + 58) /* the river's ice: drill and fish between these */
#define RIVER_ICE1 (RIVER_X + 262)
#define OLD_X (RIVER_X + RIVER_W)
#define WEST (OLD_X + 640)        /* the western areas (v9 added 960 px, v10 320, v12 the river 320) */
#define OFS (WEST + 640)
#define FAR_X (OFS + 1356)        /* far ice: the biggest fish, more bream and zander */
#define PIPE_UP 6                  /* the browser's stovepipe is so many rows taller (Silver, Dec 30; art/hd/home.py chimney) */
#define HATCH_X (OFS + 456)
#define STOVE_X (OFS + 410)
#define DRY_CX (OFS + 376)         /* the middle of the two fish lines over the stove */
#define MAX_DRY 12                 /* fish on them, 6 each (Silver, Dec 24) */
#define MAX_SMOKE 12               /* fish on the smoke sauna's lines (Silver, Dec 25: like the drying) */
#define BENCH_X (OFS + 386)       /* the little bench in front of the fireplace (Silver) */
#define CLOTHES_X (OFS + 462)     /* the changing room, the stove room's right end: OFS+462..505 (Silver, Dec 27; the bed was here until then) */
#define BED_SPOT (OFS + 420)      /* you, asleep in the sleeping room on the lower floor; the bed is OFS+405..443 */
/* The bunker (art/bunker.py): the core you start with is OFS+344..511 (stove, ladder, clothes).
 * Rooms are dug to the left, ROOM_W each, in ROOM order; game.c stamps their pictures into
 * the unpacked world (bunker_build) and the dig face left of the last one. */
#define CORE_X (OFS + 344)
#define ROOM_W 72
#define WOODS_X (OFS + 72)          /* the woods end and home begins here: the puskar room's left wall when all rooms are dug (Silver, Dec 28) */
#define ROOM_Y 30                 /* picture row of the room pictures' top */
#define MAX_CELLAR 250             /* v34: the fish cellar holds 60, upgraded at the workbench up to 150 (Silver, Dec 23: a last tier for silver; 120 until v42), v53: on to 250 for roe (Silver, Dec 27) */
#define V52_CELLAR 150             /* v43-v52: places in Save.cellar, 8 bytes each */
#define V42_CELLAR 120             /* v34-v42: places in Save.cellar */
#define OLD_CELLAR 60              /* v28-v33: Save.cellar60 */
/* The radio room (Silver, Dec 18): dug from the core's right wall, right of the changing room, 56 px
 * (art/bunker.py radio). Its aerial mast stands on the surface above it. */
#define RADIO_X (OFS + 512)
#define RADIO_W 56
#define RADIO_PAGES 7                  /* R.radio_rec */
#define STOOL_X (RADIO_X + 44)
#define STOOL_UP 7                /* its seat is this many rows above the bench's */    /* the radio room's stool (art/scripts/bunker.py draw_radio) */
/* The lower floor (Silver, Dec 20): DOWN at the core's ladder goes on down to a second floor.
 * Its first room is the sleeping room (art/bunker.py bed -> room_bed.png,
 * rows 140..217, x 400..471), there from the start (Silver, Dec 27; until then it was the ladder room, dug for logs, with the clothes in it). */
#define LOW_X (OFS + 400)
#define LOW_W 72                  /* its right wall just past the ladder (Silver: no record fish picture there any more) */
#define LOW_Y 140                 /* picture row of room_bed.png's top (the hatch in the core floor) */
#define LOW_CEIL 158              /* its ceiling beam's top row */
#define LOW_FLOOR 210             /* picture row you stand on down there; the bunker's is 152 */
#define LOW_TOP (LOW_FLOOR - 40)  /* the angler's top row there */
/* The lower floor's side rooms (Silver, Dec 21; art/bunker.py aqua): the aquarium right of the ladder
 * room, the bone altar left of it. Their columns also show under the river and the woods (SEGS), so
 * they are not stamped into world_pix but drawn over the ground every frame (draw_lower_rooms). */
#define AQUA_X (OFS + 472)       /* its right wall under the radio room's (Silver) */
#define AQUA_W 96
#define TANK_X0 (OFS + 486)       /* the water in the tank: picture x 486..553, rows 169..198 (sand from 195) */
#define TANK_X1 (OFS + 554)
#define TANK_Y0 169
#define ALTAR_X (OFS + 320)
#define ALTAR_W 80
#define ALTAR_CX (OFS + 352)
#define SAUNA_X (OFS + 240)       /* the smoke sauna (Silver, Dec 28: "next to bone altar"; on Dec 27 it was on the first floor), left of the altar once that is dug */
#define SAUNA_W 80
#define SAUNA_SEAT (SAUNA_X + 62) /* its upper bench; the seat is as high as the radio stool's */
#define WORMS_X (OFS + 160)       /* the worm room (Silver, Dec 23), left of the sauna once that is dug */
#define WORMS_W 80
#define SMITH_X (OFS + 56)         /* the smithy (Silver, Dec 30: a smelting and smithing room), left of the worm room once that is dug; art/hd/smithy.py */
#define SMITH_W 104
#define ANVIL_X (SMITH_X + 77)    /* where you stand to forge; the furnace is left of FORGE_X, the hearth and the anvil right of it */
#define FORGE_X (SMITH_X + 62)
#define WBED_X (OFS + 168)        /* the earth behind the worm bed's glass: 50 x 16, art/bunker.py BED */
#define WBED_Y 191
#define BOWL_Y 186                /* the bowl on the altar: its rim's row */
#define WATER_X (OFS + 350)       /* v29: the bucket stands on the bunker floor here (Silver), at the stove's left corner */
#define WATER_FULL 4              /* a bucket holds 4 quarters: 4 soups (Silver: 1 soup = 1/4 bucket); a puskar takes this much */
/* The ice fishing tent at the deep end of the lake (Silver, Dec 23), on the far ice past the neighbour: a small stove in it burns logs off the sled, and while
 * it is lit you use no energy in there. The places are art/scripts/tent.py's. */
#define TENT_X (FAR_X + 480)
#define TENT_HALF 44              /* its walls on the ice are this far from the middle */
#define TSTOVE_X (TENT_X - 19)     /* 9 px off the wall (Silver, Dec 24) */
#define F_NET 200                 /* in Hole.fish: the und here holds an end of the net, not a line */
#define F_LONG 201                /* ...an end of the longline; every F_ from F_NET up is such an end */
/* its one hole is in the middle, at TENT_X, and you sit on the bench to fish and to rest, facing the hole and the stove (Silver, Dec 24) */
#define TSEAT_X (TENT_X + 12)     /* the jig pose's line drops 12 px in front */
#define TBENCH_X (TENT_X + 14)
/* Past the lake (Silver, Dec 18): THE DARK FOREST, darker than any other, where the wolf lives,
 * with a cave whose mouth leads down into a cavern. */
#define DARK_X (FAR_X + 640)
#define CAVE_L (DARK_X + 208)     /* the cavern under it (art/scripts/cave.py): 736 px wide, Silver: "much bigger", clear of the lake */
#define CAVE_X (CAVE_L + 620)     /* the cave's mouth and the rope down (Silver: at the dark forest's end) */
#define CAVE_FLOOR 194            /* picture row you stand on down there (Silver: deeper, taller); the bunker's is 152 */
#define CLIMB_CAVE_MS 1700        /* the long rope */
#define CAVE_R (CAVE_L + 736)
#define ORE_X (CAVE_L + 282)      /* the silver veins in the cave wall (Silver, Dec 23), just past where the bear pads about */
#define DARKER_X (DARK_X + 960)   /* the darkest forest (Silver, Dec 26): you see a little, and a little more by your headlamp */
#define WORLD_W (DARKER_X + 1600)
#define BLACK_ICE0 (DARKER_X + 640) /* the black river in it (Dec 26; Silver, the same day: bigger, was 770 to 990): its ice, drill and fish between these */
#define BLACK_ICE1 (DARKER_X + 1010)
#define MAX_CATCHUP (30 * DAY)
/* ---- pace: the numbers that decide how the game feels on the device ----
 * They live in tune.h (perch/pike/jig waits, food values, drain, chop times...) as TUN.name.
 * Silver (Dec 17): "check-in pace" for set lines (perch 20 min, pike 40 min), jigging for a
 * quick perch (~1 min), a cooked perch = 1 hour of food, burnt fish = 15 min. */
static TUNE_CONST Tune TUN = {
#define TUNE_DEF(n, d, g, h) d,
    TUNE_LIST(TUNE_DEF)
#undef TUNE_DEF
};
#define STOVE_MAX TUN.stove_max_min
/* Food units eaten a minute: warm 1000 (100 points last 24 h), cold 1500 (16 h). Item food
 * is given in minutes of warm drain: perch 60 = 1 h, pike 1152 = 80 points, burnt 15. */
#define DRAIN_WARM (FOOD_MAX / (TUN.drain_warm_min > 0 ? TUN.drain_warm_min : 1))
#define DRAIN_COLD (FOOD_MAX / (TUN.drain_cold_min > 0 ? TUN.drain_cold_min : 1))
#define FOOD_PERCH (TUN.perch_food_min * DRAIN_WARM)
#define FOOD_PIKE (TUN.pike_food_min * DRAIN_WARM)
#define FOOD_BURNT (TUN.burnt_food_min * DRAIN_WARM)
#define FOOD_TROUT (TUN.trout_food_min * DRAIN_WARM)
#define FOOD_POTATO (TUN.potato_food_min * DRAIN_WARM)

enum { IT_NONE, IT_PR, IT_PC, IT_KR, IT_KC, IT_B, IT_PS, IT_KS,    /* raw/cooked perch, raw/cooked pike, burnt, smoked perch/pike */
       IT_TR, IT_TC, IT_TS,                                         /* v12: raw, cooked, smoked trout */
       IT_RR, IT_RC, IT_RS, IT_LR, IT_LC, IT_LS,                    /* v16: roach, burbot (luts) */
       IT_UR, IT_UC, IT_US, IT_ER, IT_EC, IT_ES, IT_ZR, IT_ZC, IT_ZS,   /* v25: ruff (kiisk), bream (latikas), zander (koha) */
       IT_GR, IT_GC, IT_GS,                                         /* v25: grayling (harjus, the river) */
       IT_AR, IT_AC, IT_AS,                                         /* v38: salmon (lohe, the river's rare big fish) */
       IT_WR, IT_WC, IT_WS,                               /* v41: whitefish (siig, the lake's kirp, mostly when you don't tap A) */
       IT_D1,                                                       /* v46: dried on the lines over the stove, in the order of the F_ kinds up to the whitefish */
       IT_IR = IT_D1 + 11, IT_IC, IT_IS, IT_ID, IT_QR, IT_QC, IT_QS, IT_QD,   /* v50: ide (säinas) and asp (tõugjas): raw, cooked, smoked, dried */
       IT_NR, IT_NC, IT_NS, IT_ND, IT_SR, IT_SC, IT_SS, IT_SD,      /* v51: eel (angerjas) and wels (säga), the black river: the same */
       NITEMS };
enum { TR_SPRUCE, TR_BIRCH, TR_PINE, TR_MAPLE, NTR };   /* v24: maple (Silver) */
enum { F_NONE, F_PERCH, F_PIKE, F_TROUT, F_ROACH, F_BURBOT, F_RUFF, F_BREAM, F_ZANDER, F_GRAYLING, F_SALMON, F_WHITEFISH, F_IDE, F_ASP, F_EEL, F_WELS, NFISH };
#define NFISH_V30 10                      /* kinds in Save.ever_cm / ever_g; the later ones' are at the save's end: ever_cm(), ever_g() */
/* Fish kind of an item (burnt fish counts as perch), its state (0 raw, 1 cooked, 2 smoked,
 * 3 burnt, 4 dried) and the items of a kind. */
static const uint8_t ITEM_FISH[NITEMS] = {F_PERCH, F_PERCH, F_PERCH, F_PIKE, F_PIKE, F_PERCH, F_PERCH, F_PIKE,
                                          F_TROUT, F_TROUT, F_TROUT, F_ROACH, F_ROACH, F_ROACH, F_BURBOT, F_BURBOT, F_BURBOT,
                                          F_RUFF, F_RUFF, F_RUFF, F_BREAM, F_BREAM, F_BREAM, F_ZANDER, F_ZANDER, F_ZANDER,
                                          F_GRAYLING, F_GRAYLING, F_GRAYLING, F_SALMON, F_SALMON, F_SALMON,
                                          F_WHITEFISH, F_WHITEFISH, F_WHITEFISH,
                                          F_PERCH, F_PIKE, F_TROUT, F_ROACH, F_BURBOT, F_RUFF, F_BREAM, F_ZANDER, F_GRAYLING, F_SALMON, F_WHITEFISH,
                                          F_IDE, F_IDE, F_IDE, F_IDE, F_ASP, F_ASP, F_ASP, F_ASP, F_EEL, F_EEL, F_EEL, F_EEL, F_WELS, F_WELS, F_WELS, F_WELS};
_Static_assert(IT_IR == IT_D1 + F_WHITEFISH && NITEMS == IT_IR + 4 * (NFISH - F_IDE), "items for each kind of fish");
static const uint8_t ITEM_STATE[NITEMS] = {3, 0, 1, 0, 1, 3, 2, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2,
                                           4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 0, 1, 2, 4, 0, 1, 2, 4, 0, 1, 2, 4, 0, 1, 2, 4};
static int item_fish(int k) { return k > 0 && k < NITEMS ? ITEM_FISH[k] : F_PERCH; }
static const uint8_t RAW_OF[NFISH] = {IT_PR, IT_PR, IT_KR, IT_TR, IT_RR, IT_LR, IT_UR, IT_ER, IT_ZR, IT_GR, IT_AR, IT_WR, IT_IR, IT_QR, IT_NR, IT_SR},
                     COOKED_OF[NFISH] = {IT_PC, IT_PC, IT_KC, IT_TC, IT_RC, IT_LC, IT_UC, IT_EC, IT_ZC, IT_GC, IT_AC, IT_WC, IT_IC, IT_QC, IT_NC, IT_SC},
                     SMOKED_OF[NFISH] = {IT_PS, IT_PS, IT_KS, IT_TS, IT_RS, IT_LS, IT_US, IT_ES, IT_ZS, IT_GS, IT_AS, IT_WS, IT_IS, IT_QS, IT_NS, IT_SS};
static const char *const FISH_NAME[NFISH] = {"PERCH", "PERCH", "PIKE", "TROUT", "ROACH", "BURBOT", "RUFF", "BREAM", "ZANDER", "GRAYLING", "SALMON", "WHITEFISH", "IDE", "ASP", "EEL", "WELS"};
static int is_raw(int k) { return k > 0 && k < NITEMS && k != IT_B && ITEM_STATE[k] == 0; }
static int is_cooked(int k) { return k > 0 && k < NITEMS && ITEM_STATE[k] == 1; }
static int is_smoked(int k) { return k > 0 && k < NITEMS && ITEM_STATE[k] == 2; }
static int is_dried(int k) { return k > 0 && k < NITEMS && ITEM_STATE[k] == 4; }
static int dried_of(int f) { return f == F_IDE ? IT_ID : f == F_ASP ? IT_QD : f == F_EEL ? IT_ND : f == F_WELS ? IT_SD : IT_D1 + (f > 0 && f < NFISH ? f : F_PERCH) - 1; }
/* The kirp's small legendary fish (Silver, Dec 21: "väikseid legendary kirbukalu", in a special colour):
 * one of each jigged kind. They go home alive in a jar and swim in the aquarium. */
enum { NLEG = 6, NLEG_LAKE = 4 };         /* the first four bite on the lake, the rest in the river */
static const uint8_t LEG_FISH[NLEG] = {F_PERCH, F_ROACH, F_RUFF, F_BREAM, F_TROUT, F_GRAYLING};   /* art/bunker.py LEGENDS order */
static const char *const LEG_NAME[NLEG] = {"GOLDEN PERCH", "EMERALD ROACH", "FIRE RUFF", "MOON BREAM", "AURORA TROUT", "ICE GRAYLING"};
/* The kirp's depths (Dec 26): near the ice, half way down and at the bottom, each with its own fish. A shallow hole by
 * the shore and the rivers have no middle. */
enum { DEP_TOP, DEP_MID, DEP_BOT, NDEP };
static int big_fish(int f) { return f == F_PIKE || f == F_BURBOT || f == F_ZANDER || f == F_ASP || f == F_WELS; }   /* the bait (und) catches */
static int on_river(int x) { return x >= RIVER_X && x < RIVER_X + RIVER_W; }
static int on_black(int x) { return x >= BLACK_ICE0 && x <= BLACK_ICE1; }   /* the black river */
static int on_far(int x) { return x >= FAR_X && x < DARK_X + 100; }   /* the lake's far ice */
static int on_lake(int x) { return !on_river(x) && !on_black(x); }
enum { Z_WOODS, Z_HOME, Z_BUNKER, Z_ICE, Z_CAVE, Z_LOW };   /* Z_LOW: the lower floor (S.under 2) */

/* Silver (Dec 17): every tree gives 3 logs. Whole-tree chop time at the required level:
 * spruce 10-20 s, pine 10-20 s, birch ~30 s; faster by 4% per level above (to 40%).
 * Heat per log (Silver, Dec 18: a bit more): spruce 15 min, pine 22, birch 30.
 * Maple (Silver, Dec 18): needs Woodcutting 20, for skis and the level 2 bow; ~35 s a tree,
 * 40 min of heat a log (my numbers). */
typedef struct { uint8_t req, xp; uint16_t heat; uint16_t lo_ms, hi_ms; const char *name; } TreeInfo;
static TUNE_CONST TreeInfo TREE[NTR] = {
    {1, 10, 15, 10000, 20000, "SPRUCE"}, {15, 40, 30, 25000, 35000, "BIRCH"}, {10, 25, 22, 10000, 20000, "PINE"},
    {20, 60, 40, 30000, 40000, "MAPLE"},
};
/* Stumps grow back by kind (Silver, Dec 24; about twice as fast Dec 26): spruces soonest, so the first hour has no long wait. */
static int regrow_min(int kind) {
    switch (kind) {
    case TR_SPRUCE: return TUN.regrow_spruce;
    case TR_PINE: return TUN.regrow_pine;
    case TR_BIRCH: return TUN.regrow_birch;
    default: return TUN.regrow_maple;
    }
}
static const struct { int16_t x; uint8_t kind; } TREE_POS[NTREES_ALL] = {
    /* deep woods: pines and birches. WEST + 251 stays open, a treasure lies there */
    {WEST + 17, TR_BIRCH}, {WEST + 59, TR_PINE}, {WEST + 101, TR_BIRCH}, {WEST + 143, TR_SPRUCE}, {WEST + 185, TR_PINE},
    {WEST + 225, TR_BIRCH}, {WEST + 277, TR_PINE}, {WEST + 319, TR_SPRUCE}, {WEST + 361, TR_BIRCH}, {WEST + 403, TR_PINE},
    /* home woods: left of the bunker (Silver, Dec 28: "the trees shouldnt grow straigth on the bunker"), the first spruce right
     * after the puskar room, the last room dug (Silver, the same day) */
    {WOODS_X - 251, TR_PINE}, {WOODS_X - 210, TR_SPRUCE}, {WOODS_X - 169, TR_SPRUCE}, {WOODS_X - 128, TR_SPRUCE}, {WOODS_X - 88, TR_PINE},
    {WOODS_X - 53, TR_SPRUCE}, {WOODS_X - 18, TR_SPRUCE},
    /* v9: the bog, only birch (Silver). v27: the two birches by the potato
     * patch (140, 224) are gone; their two slots hold pines in the mixed woods, between the spruces. */
    {BOG_OLD + 96, TR_BIRCH}, {MIX_X + 108, TR_PINE}, {MIX_X + 266, TR_PINE}, {BOG_OLD + 442, TR_BIRCH},
    /* v9: old forest, mostly big spruce */
    {OLD_X + 32, TR_SPRUCE}, {OLD_X + 90, TR_PINE}, {OLD_X + 148, TR_SPRUCE}, {OLD_X + 206, TR_SPRUCE}, {OLD_X + 270, TR_PINE},
    {OLD_X + 330, TR_SPRUCE}, {OLD_X + 392, TR_SPRUCE}, {OLD_X + 454, TR_PINE}, {OLD_X + 516, TR_SPRUCE}, {OLD_X + 580, TR_SPRUCE},
    /* v10: mixed woods, spruce and birch */
    {MIX_X + 30, TR_SPRUCE}, {MIX_X + 82, TR_BIRCH}, {MIX_X + 135, TR_SPRUCE}, {MIX_X + 185, TR_BIRCH},
    {MIX_X + 240, TR_SPRUCE}, {MIX_X + 292, TR_BIRCH},
    /* v24: a few maples where the dark forest begins, by the wolf's woods (my spot) */
    /* v27: the one at DARK_X + 86 stood on the ice and is gone (Silver) */
    {DARK_X + 130, TR_MAPLE}, {DARK_X + 172, TR_MAPLE},
};
static const struct { int16_t x, y, d; uint8_t pike; } SWIM[] = {   /* pike: 1 pike, 2 trout */
    {RIVER_X + 110, 84, 90, 2},   /* one trout and one grayling in the river (Silver, Dec 22) */
    {OFS + 716, 92, 110, 0}, {OFS + 836, 126, 170, 0}, {OFS + 956, 108, 230, 1}, {OFS + 1136, 136, 130, 0},
    {OFS + 1186, 86, 100, 0}, {FAR_X + 80, 120, 200, 1}, {FAR_X + 230, 96, 150, 0}, {FAR_X + 380, 140, 180, 1},
    {FAR_X + 500, 104, 90, 0},
};
#define NSWIM ((int)(sizeof SWIM / sizeof SWIM[0]))

/* Extras from the dev dashboard's Graphics tab (art/ideas/chosen.json). Each sprite is empty
 * (frames 0) unless an idea for it is picked, and then is drawn at its anchor. Scenery only:
 * no rules use them, except that you cannot drill a hole under the neighbour. */
#define GROUND_Y 51                /* picture row the angler's boots stand on */
#define NEIGH_X (FAR_X + 294)              /* neighbour on the far ice; his line goes down at +20 */
#define NEIGH_HOLE (NEIGH_X + 20)
/* v14 (Silver): the neighbour keeps a lure shop. Paid in the points his fishing tasks give (Silver, Dec 26; it was
 * potatoes and bones). Each lure is bought once a winter and makes one kind of bite come faster. */
enum { LU_SPOON, LU_JIG, LU_MINNOW, LU_SPINNER, NLURES };
typedef struct { const char *name, *effect; uint8_t points, pct; } ShopLure;
static TUNE_CONST ShopLure SHOP[NLURES] = {
    {"RED SPOON", "BURBOT, ZANDER, ASP, WELS 20% SOONER", 10, 20}, {"BLOODWORM JIG", "LAKE JIG: BITES COME 25% SOONER", 15, 25},
    {"SILVER MINNOW", "RIVER: TROUT, GRAYLING 20% SOONER", 25, 20}, {"GOLD SPINNER", "UND: PIKE BITES 20% SOONER", 35, 20},
};
/* The river neighbour (Silver, Dec 22: no house, just an NPC): stands on the river's east bank and
 * sells gear for puskar. Each thing is bought once a winter; they are the upper four bits of
 * Save.lures. What he sells and the prices are mine. */
#define RNPC_X (RIVER_X + 290)
#define BOAT_X (RNPC_X + 38)                /* his boat, snowed in on the bank (Silver, Dec 25): only scenery so far */
enum { RG_FLY, RG_BAIT, RG_WAX, RG_SOCKS, NRGOODS };
typedef struct { const char *name, *effect; uint8_t puskar, pct; } RiverGood;
static TUNE_CONST RiverGood RSHOP[NRGOODS] = {
    {"SALMON FLY", "SALMON BITES TWICE AS OFTEN", 2, 200}, {"SALMON BAIT", "A SALMON EVERY 3RD HOUR, NOT 4TH", 3, 133},
    {"SKI WAX", "SKIS GLIDE 25% FASTER", 3, 125}, {"WOOL SOCKS", "OUTSIDE YOU TIRE 25% SLOWER", 4, 75},
};
static const struct { int16_t x, y, d; uint8_t seed; } EXTRA_SWIM[] = {   /* burbot, then roach; roach of a school share the seed, they turn together */
    {OFS + 980, 182, 150, 60}, {FAR_X + 384, 176, 120, 50},
    {OFS + 760, 84, 140, 26}, {OFS + 778, 91, 140, 26}, {FAR_X + 154, 86, 110, 22},   /* near the ice, where the kirp gets them (Dec 26) */
};
#define NBURBOT 2
/* v26+: the fish added later swim too (Silver: "I didn't see them in the lake"), drawn after the
 * ones above so their seeds and the old fish stay as they were. Ruff and bream keep to the
 * bottom, two bream together under the far ice, zander (a hunter) cruise deep and alone, grayling share the
 * river with the trout, whitefish over the lake's deep and ide (Dec 26) alone. Small schools only (Silver, Dec 26: too crowded; a pair of roach and one of bream are left). school != 0: those fish share one seed and turn together. */
static const struct { int16_t x, y, d; uint8_t fish, school; } NEW_SWIM[] = {
    {RIVER_X + 130, 126, 60, F_GRAYLING, 0},
    {OFS + 770, 170, 80, F_RUFF, 0}, {OFS + 1040, 164, 70, F_RUFF, 0}, {OFS + 1112, 172, 60, F_RUFF, 0},
    {OFS + 905, 158, 100, F_BREAM, 0},
    {OFS + 1010, 152, 130, F_ZANDER, 0},
    {FAR_X + 210, 152, 90, F_BREAM, 1}, {FAR_X + 226, 162, 90, F_BREAM, 1},
    {FAR_X + 310, 150, 120, F_ZANDER, 0}, {FAR_X + 440, 166, 60, F_RUFF, 0},
    {OFS + 800, 144, 120, F_WHITEFISH, 0}, {FAR_X + 120, 142, 110, F_WHITEFISH, 0},
    {OFS + 960, 88, 110, F_IDE, 0}, {FAR_X + 380, 90, 90, F_IDE, 0},
};

/* Crafting (Silver, Dec 17) at the bunker workbench: rod and sled in 3 tiers (tier 2 needs pine,
 * tier 3 birch), paid in logs from the log box and bones. Dec 18 (Silver): the stove and lure
 * upgrades are gone; a bow (wood, made once) and arrows (wood + bones, 5 a time) instead. */
enum { UP_ROD, UP_SLED, UP_BOW, UP_ARROWS, UP_SKIS, UP_BUCKET, UP_CELLAR, UP_SHED, UP_PACK, UP_STILL, UP_TIPS, UP_TENT, UP_SPOON, UP_CORD, UP_LONG, UP_NET, UP_AXE, UP_MEAL,
       UP_HEADS, UP_AUGER, UP_SPADE, UP_PLATE, UP_SLED2, NUP };   /* from UP_HEADS on forged of iron in the smithy (Silver, Dec 30); UP_SLED2 is the sled's 3rd and 4th tier */
#define NBENCH (UP_HEADS - 2)             /* what the workbench makes: all before them but the silver arrowheads and the axes */
#define NUP_SAVED 4                       /* Save.tier holds the first four; skis are Save.skis (v24) */
typedef struct { uint8_t lv, spruce, pine, birch, bones, xp, maple; } Recipe;
static const char *const UP_NAME[NUP] = {"ROD", "SLED", "BOW", "BONE ARROWS", "SKIS", "BUCKET", "FISH CELLAR", "WOODSHED", "PACK", "PUSKAR STILL", "SILVER ARROWHEADS", "TENT", "SPOON LURE", "CORD", "LONGLINE", "FISH NET", "AXE", "BONE MEAL",
                                         "IRON ARROWHEADS", "ICE AUGER", "IRON SPADE", "STOVE PLATE", "IRON SLED"};
/* The workbench menu (Silver, Dec 20): the gear, the bucket first, then the stores. One scrolling list (Dec 22). */
#define CRAFT_ROWS 6                      /* rows that fit the box */
static const uint8_t CRAFT_ORDER[NBENCH] = {UP_BUCKET, UP_SPOON, UP_ROD, UP_SLED, UP_MEAL, UP_CORD, UP_LONG, UP_NET, UP_BOW, UP_ARROWS, UP_SKIS, UP_TENT, UP_PACK, UP_CELLAR, UP_SHED, UP_STILL};
static const uint8_t FORGE_ORDER[] = {UP_AXE, UP_HEADS, UP_TIPS, UP_AUGER, UP_SLED2, UP_SPADE, UP_PLATE};   /* the anvil's (Silver: silver and iron arrowheads and all the axes are made there): the axes, then by their Smithing levels */
#define NFORGE ((int)sizeof FORGE_ORDER)
static TUNE_CONST Recipe RECIPE[NUP][3] = {
    /* rod: bites 10, then 6, then 3% sooner, kirp and und (rod_und_pct) */
    {{1, 4, 0, 0, 2, 25, 0}, {3, 0, 4, 0, 6, 60, 0}, {6, 0, 0, 4, 12, 120, 0}},
    /* sled: +5 logs per tier; the 3rd and 4th are forged, UP_SLED2 */
    {{1, 6, 0, 0, 0, 25, 0}, {3, 0, 6, 0, 0, 60, 0}, {0}},
    /* bow: made once, then (Silver, Dec 18) a level 2 bow of maple: quicker draw, flies further */
    {{1, 4, 0, 0, 0, 30, 0}, {5, 0, 0, 0, 6, 80, 3}, {0}},
    /* arrows: ARROWS_MADE a time, as often as you like (only [0] is used) */
    {{1, 1, 0, 0, 2, 8, 0}, {0}, {0}},
    /* skis (Silver, Dec 18): maple, made once; faster on snow and ice (only [0] is used) */
    {{4, 0, 0, 0, 4, 60, 4}, {0}, {0}},
    /* bucket (Silver, Dec 20): wooden, of spruce; UP at an ice hole fills it. Tier 2 (Silver): a big one, twice the water.
     * Tier 3 (Silver, Dec 26: maple and bones; how many, and three times the water, are Claude's) */
    {{1, 1, 0, 0, 0, 10, 0}, {3, 0, 4, 0, 4, 40, 0}, {8, 0, 0, 0, 30, 150, 4}},
    /* fish cellar (Silver, Dec 20): + cellar_step places per tier, 3 tiers; the last (Silver, Dec 23) also takes silver, silver_cost() */
    {{3, 0, 6, 0, 10, 60, 0}, {6, 0, 0, 6, 20, 120, 0}, {8, 0, 0, 8, 0, 180, 0}},
    /* woodshed (Silver, Dec 20): + shed_step logs per tier, 3 tiers; the last (Silver, Dec 23) also takes silver, silver_cost() */
    {{2, 8, 0, 0, 0, 50, 0}, {5, 0, 8, 0, 0, 100, 0}, {8, 0, 0, 8, 0, 180, 0}},
    /* pack (Silver, Dec 20): + pack_step places per tier, birch bark; tiers 3 to 5 are PACK_MORE */
    {{3, 0, 0, 3, 4, 50, 0}, {6, 0, 0, 6, 8, 100, 0}, {0}},
    /* puskar still (Silver, Dec 20): one more bottle a run per tier, 2 tiers */
    {{5, 0, 0, 6, 0, 80, 0}, {8, 0, 0, 4, 0, 150, 2}, {0}},
    /* silver arrowheads (Silver, Dec 23) for plain arrows, as often as you like; the silver they take is silver_cost(). Forged since Dec 30 (Silver), so a Smithing level and XP */
    {{3, 0, 0, 0, 0, 30, 0}, {0}, {0}},
    /* the ice fishing tent (Silver, Dec 23): birch, made once; it then stands on the far ice (only [0] is used) */
    {{1, 0, 0, 4, 0, 60, 0}, {0}, {0}},
    /* spoon lures (Silver, Dec 27; spoons since Dec 24): one log of any wood each, as many as you like; the log and the XP are spoon_finish()'s */
    {{1, 0, 0, 0, 0, 0, 0}, {0}, {0}},
    /* cord (Dec 25): cord_fibres fibres, as often as you like; each bow takes bow_cord of them, cord_cost() */
    {{1, 0, 0, 0, 0, 8, 0}, {0}, {0}},
    /* the longline (Silver, Dec 27: between the und and the net), made once: hooks of bone, and cord and a Fishing level as the net */
    {{1, 0, 0, 0, 10, 60, 0}, {0}, {0}},
    /* the net (Dec 25), made once: also cord, cord_cost(), and a Fishing level, fish_need() */
    {{1, 0, 4, 0, 0, 100, 0}, {0}, {0}},
    /* the axes have a table of their own, AXE */
    {{0}, {0}, {0}},
    /* bone meal (Silver, Dec 26: a stronger fertilizer for the spuds and the worms), a bag at a time, as often as you like */
    {{1, 0, 0, 0, 20, 10, 0}, {0}, {0}},
    /* the smithy's (Dec 30; what they do, the levels and the XP are Claude's), of iron only: iron_cost(). Levels and XP of Smithing (Silver). Arrowheads as often as you like, the rest once.
     * The auger drills faster, the spade digs up more bog iron, the plate makes the stove burn slower */
    {{1, 0, 0, 0, 0, 20, 0}, {0}, {0}}, {{5, 0, 0, 0, 0, 80, 0}, {0}, {0}}, {{8, 0, 0, 0, 0, 120, 0}, {0}, {0}},
    {{16, 0, 0, 0, 0, 255, 0}, {0}, {0}},
    /* the sled's 3rd and 4th tier (Silver, Dec 30: "move the 2 of the 4 sled upgrades to smithing"; both were made at the workbench): birch and iron, iron_cost(); no silver any more (Silver, the same day).
     * Which two, the levels, the XP and the iron are Claude's */
    {{6, 0, 0, 6, 0, 120, 0}, {14, 0, 0, 8, 0, 200, 0}, {0}},
};
/* Spoon lures to collect (Silver, Dec 27: "instead of actual spoons make it wooden lures"; Dec 24 they were spoons for soup, with a heart, a fish, a star). The paint is luck, spoon_*_pct, better with a better wood.
 * One ladder of 8 (Silver, Dec 27: "the fancy lures should be top tier with silver and normal tiers should be according to wood tiers"; 20 kinds until then): the bare ones by their wood,
 * over them the fancy ones, whose wood doesn't matter. They hang in the workshop, and the best one makes the bites come a little sooner, lure_bonus. */
enum { SPN_PLAIN, SPN_RED, SPN_PERCH, SPN_GOLD, SPN_SILVER, NSPOON };      /* the paints as they are saved; silver: only while you carry some (Silver, Dec 27) */
enum { LT_RED = NTR, LT_PERCH, LT_GOLD, LT_SILVER, NLT };                  /* the ladder: 0-3 bare, as WOOD_ORDER */
static const char *const LURE_NAME[NLT] = {"SPRUCE LURE", "PINE LURE", "BIRCH LURE", "MAPLE LURE", "RED LURE", "PERCH LURE", "GOLD LURE", "SILVER LURE"};
static const char *const PAINT_NAME[NLT - NTR] = {"RED", "PERCH", "GOLD", "SILVER"};
static const uint8_t WOOD_ORDER[NTR] = {TR_SPRUCE, TR_PINE, TR_BIRCH, TR_MAPLE};   /* plainest first, as the lists show them */

/* Save.tier[UP_SLED] counts all the sled's tiers, 0 to NSLED: the first SLED_BENCH from the workbench, the rest from the anvil */
#define NSLED 4
#define SLED_BENCH 2

/* the fish cellar's 4th to 7th tier (Silver, Dec 27: 3 roe for 25 more fish, up to 250) take only roe_per_cellar salmon roe, roe_cost(). The level and the XP are Claude's */
#define NCELLAR 7
static TUNE_CONST Recipe CELLAR_ROE = {8, 0, 0, 0, 0, 100, 0};

/* the pack's 3rd to 5th tier (Silver, Dec 26: more of them; what they take is Claude's): the 3rd and 4th also take pack_cord cords for the straps,
 * cord_cost(), the last silver_per_pack silver, silver_cost() */
#define NPACK 5
static TUNE_CONST Recipe PACK_MORE[NPACK - 2] = {{8, 0, 0, 8, 30, 150, 0}, {10, 0, 0, 0, 60, 200, 4}, {12, 0, 0, 0, 90, 250, 6}};

/* The axes (Silver, Dec 26: a ladder of them, true to RuneScape): one after the other, each from its Woodcutting level (axe_lv) on.
 * Logs of the wood in its name, and more and more bones, so the way to a better axe goes over the ice. The last takes silver instead of logs.
 * Forged since Dec 30 (Silver), so the level and the XP here are Smithing's, and all but the last also take iron, iron_cost() (Claude's). */
#define NAXE 5
static TUNE_CONST Recipe AXE[NAXE] = {{1, 6, 0, 0, 8, 40, 0}, {2, 0, 8, 0, 30, 90, 0}, {4, 0, 0, 8, 90, 150, 0}, {10, 0, 0, 0, 180, 220, 6}, {18, 0, 0, 0, 250, 255, 0}};
static const char *const AXE_NAME[NAXE] = {"SPRUCE AXE", "PINE AXE", "BIRCH AXE", "MAPLE AXE", "SILVER AXE"};
static const uint8_t AXE_COL[NAXE][3] = {{C_W, C_G1, C_G2}, {C_Y, C_O, C_M}, {C_W, C_Q1, C_Q2}, {C_Y, C_R, C_M}, {C_W, C_W, C_I}};   /* the blade: light, steel, shade */

/* Bunker rooms, dug in this order at the bunker's left end: logs for the beams, then
 * dig_min game minutes until the room is ready (the game can be off meanwhile). Silver (Dec 17):
 * rooms are ready at once, so dig_min 0 = ready when the dig animation ends. */
enum { RM_SHOP, RM_SHED, RM_CELLAR, RM_STILL, NROOMS };   /* Silver (Dec 21): the woodshed before the fish cellar again */
typedef struct { const char *name; uint8_t spruce, pine, birch; uint16_t dig_min; } RoomInfo;
/* The woodshed takes spruce only (Silver, Dec 24; was 4 + 6 pine), so there is a room to dig before Woodcutting 10. */
static TUNE_CONST RoomInfo ROOM[NROOMS] = {
    {"WORKSHOP", 6, 0, 0, 0}, {"WOODSHED", 10, 0, 0, 0}, {"FISH CELLAR", 8, 2, 0, 0}, {"PUSKAR ROOM", 0, 4, 8, 0},
};
static const Sprite *const ROOM_SPR[NROOMS] = {&SPR_room_workshop, &SPR_room_shed, &SPR_room_cellar, &SPR_room_still};
/* Room widths: the puskar room is narrower (until Dec 28 the smoke sauna was right of it, and there was no more picture left). */
static const uint8_t ROOM_WS[NROOMS] = {ROOM_W, ROOM_W, ROOM_W, 56};
#define ROOMS_TOTAL (ROOM_W * 3 + 56)
_Static_assert(ROOMS_TOTAL <= CORE_X - OFS, "the rooms must fit in the picture west of the core");
_Static_assert(CORE_X - ROOMS_TOTAL == WOODS_X, "the woods end at the last room's wall");

/* How the world picture is laid out: strips of the 1356-wide source, some mirrored so
 * every seam matches. */
typedef struct { int16_t x, w, src; uint8_t mirror, band; } Seg;
enum { BAND_NONE, BAND_OLD, BAND_OLD_FLIP, BAND_BOG, BAND_MIX, BAND_RIVER };   /* band drawn over the strip's rows 0..55 */
static const Seg SEGS[] = {
    {0, 160, 160, 0, BAND_BOG}, {160, 320, 0, 0, 0}, {480, 320, 0, 0, 0}, {800, 320, 0, 0, 0},   /* the bog's band is as wide as all four */
    {MIX_X, 320, 0, 1, BAND_MIX},
    {RIVER_X, 160, 560, 0, BAND_RIVER}, {RIVER_X + 160, 160, 560, 1, 0},   /* the lake shore, then mirrored */
    {OLD_X, 320, 0, 0, BAND_OLD}, {OLD_X + 320, 320, 0, 1, BAND_OLD_FLIP},
    {WEST, 320, 0, 0, 0}, {WEST + 320, 320, 0, 1, 0}, {OFS, 1356, 0, 0, 0},
    {FAR_X, 160, 1196, 1, 0}, {FAR_X + 160, 160, 1196, 0, 0}, {FAR_X + 320, 160, 1196, 1, 0}, {FAR_X + 480, 160, 1196, 0, 0},
    {DARK_X, 160, 560, 1, 0}, {DARK_X + 160, 320, 0, 0, BAND_OLD}, {DARK_X + 480, 320, 0, 1, BAND_OLD_FLIP}, {DARK_X + 800, 160, 0, 0, BAND_OLD},   /* the dark forest */
    {DARKER_X, 160, 160, 0, 0}, {DARKER_X + 160, 320, 0, 1, BAND_OLD_FLIP}, {DARKER_X + 480, 320, 0, 0, BAND_OLD}, {DARKER_X + 800, 320, 0, 1, BAND_OLD_FLIP},
    {DARKER_X + 1120, 320, 0, 0, BAND_OLD}, {DARKER_X + 1440, 160, 160, 1, BAND_OLD_FLIP},   /* the darkest; its first strip has the band before it */
};

/* ------------------------------------------------------------------ saved state */
typedef struct { uint8_t k, cm; uint8_t g[2]; int32_t made; } Item;   /* cm/g: size when caught, 0 = unknown */
typedef struct { uint8_t k, cm; uint8_t g[2]; uint16_t made; } Stored;   /* an Item in the cellar, 6 bytes: made is its age in minutes when it was stored (v53) */
typedef struct { int8_t left; uint8_t kind; uint8_t nest, nest_l; int32_t back; } Tree;   /* nest: a bird's nest lies by it, for this many more minutes (Silver, Dec 24); nest_l: on its left side (Dec 25). Both were pad bytes, zero in every older save */
/* ready_s: device time (s) when the fish bites. Line waits are in real seconds. */
typedef struct { int16_t x; uint8_t fish, flag; int32_t made, empty; uint8_t catches, bait, kfish, kleg; int64_t ready_s; } Hole;   /* bait: F_ kind on the und's hook, 0 = unknown (lines set before Dec 22);
 * kfish, kleg: the legendary fish waiting here for the kirp, its F_ kind and LEG_FISH index + 1, 0 = none (Silver, Dec 23; were pad bytes, 0). Until Dec 26 any fish: one without a kleg counts for nothing now */
typedef struct { int32_t planted; uint8_t on, fed, pad[2]; } Plot;   /* planted: game minute the plant started growing; on: unused since potatoes grow wild */

/* Arrows lying in one place (v42): at = world x and flags, n of them, sil with silver tips. */
#define NLYING 24
#define LIE_X 0x3fff
#define LIE_UG 0x4000                 /* on the cave's floor */
#define LIE_LEFT 0x8000               /* flew left */
typedef struct { uint16_t at; uint8_t n, sil; } Bundle;
enum { ST_BEAR, ST_WOLF, ST_FOX };    /* Save.stuck */
typedef struct {
    uint32_t magic;
    uint16_t version, size;
    int64_t clock;            /* device time of the last simulated minute */
    int32_t t, born, record;  /* game minutes */
    int32_t food, stove;
    int32_t fish_xp, cook_xp, wc_xp;
    int16_t starve_acc, regen_acc;
    int16_t px;
    int8_t face, hp;
    uint8_t under, dead, npack, nsled, nholes, asleep;
    uint16_t caught_perch, caught_pike;
    uint16_t box[3];
    uint16_t bones;
    uint8_t tier[NUP_SAVED];
    int32_t craft_xp;
    union {                                 /* the last 5 places of the sled (Silver, Dec 24) lie over pack12, which only saves before v34 use: nothing moved */
        uint8_t sled[MAX_SLED];
        struct { uint8_t sled25[OLD_SLED]; Item pack12[OLD_PACK]; };   /* v34: pack12 is only read to move it to pack */
    };
    Tree trees[NTREES];
    Hole holes[MAX_HOLES];
    uint32_t rng;
    /* v6 */
    uint16_t best_perch_cm, best_pike_cm;   /* this winter */
    uint32_t best_perch_g, best_pike_g;
    uint16_t tips;                          /* first-run hints already shown (kept across winters) */
    uint16_t rec_perch_cm, rec_pike_cm;     /* biggest ever before v30; only migrate() reads them now (ever_cm/ever_g) */
    uint32_t rec_perch_g, rec_pike_g;
    /* v7 */
    uint8_t look[4];                        /* character menu, kept across winters: [0..2] colour per part + 1
                                             * (0 = the art's own), [3] LOOK_WOMAN = the female angler */
    /* v8 */
    uint8_t rooms, ncellar, fibres, cord;   /* fibres carried and cord at home (Dec 25; were pad bytes, zero in every older save) */        /* bunker rooms dug (ROOM order), items in the fish cellar */
    int32_t dig_until;                      /* game minute the room being dug is ready, 0 = not digging */
    Item cellar12[12];                      /* v28: the old 12 slots, only read to move them to cellar60. made = the item's age when stored: food keeps in the cellar */
    /* v9: the bog and the old forest (world x moved east by WEST) */
    Tree trees_w[NTREES_W_SAVED];
    /* v10: the mixed woods (world x moved east by another 320) */
    Tree trees_w2[NTREES_W2];
    /* v11: fish ground into bone meal, fertilizer for the potato room to come (Silver) */
    uint16_t bonemeal, points;              /* bonemeal: bags of it carried (Silver, Dec 26; from v19 to then it was always 0: bone meal and bones were one, S.bones); points: the neighbour's, for his tasks (Silver, Dec 26; was a pad, zero in every older save) */
    /* v12: the river and its trout (world x from RIVER_X on moved east by RIVER_W) */
    uint16_t caught_trout, best_trout_cm, rec_trout_cm, willow_wait;   /* willow_wait (Dec 25; was a pad, zero in every older save): minutes till the willow has bark again */
    uint32_t best_trout_g, rec_trout_g;
    /* v13: potatoes in the bog: plots, seed/raw potatoes and baked ones (Silver) */
    Plot plots[NPLOTS];
    uint16_t potatoes, baked;
    /* v14: lures bought from the neighbour this winter (bit per SHOP entry). His fishing task (Silver, Dec 26; these were pad bytes,
     * zero in every older save): the kind he wants (F_, 0 = none yet), how many are still to bring, and for a big one the least cm (0 = any) */
    uint8_t lures, task, task_left, task_cm;
    /* v15: language, kept across winters (0 English, 1 Estonian). The task's count at the start, tasks done since the last that paid
     * more, the strong line's tier (Dec 26; were pad bytes too) */
    uint8_t lang, task_n, task_run, line;
    /* v16: roach and burbot (Silver: the lake gives mostly perch or roach, bait for bigger fish) */
    uint16_t caught_roach, caught_burbot, best_roach_cm, best_burbot_cm;
    uint32_t best_roach_g, best_burbot_g;
    /* v17: energy (Silver): drains outside, comes back by the warm stove, in bed and by eating */
    int32_t energy;
    /* v18: game mode (Silver): 0 normal, 1 was easy (until Dec 30), 2 harsh; kept across winters */
    uint8_t mode, thanks; uint16_t respect; /* thanks: the next so many fish you land get thanks_tries more tries at their size (let_go); respect (Silver, Dec 26; both were pad bytes, zero in every older save): undersized fish let go, kept across winters and sent to the hiscores (send_respect); every respect_every-th is rewarded (let_go) */
    /* v20: the forest cat (Silver): fed cat_offers times it moves in, then eats a fish a day */
    uint8_t cat_fed, cat_home, cat_missed, pad20;
    int32_t cat_offer, cat_ate;             /* game minute of the last offer / the last daily meal */
    /* v21: the puskar room (Silver): its still makes a bottle from potatoes and a log */
    int32_t still_until;                    /* game minute the bottle is ready, 0 = the still is cold */
    uint8_t puskar, still_n; uint16_t pad_trap;   /* zeroed on load: staging saves from Dec 25 may have a fish trap's minutes here */      /* bottles carried; bottles the running still makes (was a pad byte: 0 in older saves = as many as the still can) */
    /* v22: the bow (Silver): tier[UP_BOW] 1 = made; arrows carried; game shot in the woods
     * (game minute each died, 0 = alive; they come back after hare/wolf_respawn_min) */
    uint8_t arrows, wolf_hits, bed_fur, fox_hits;   /* bed_fur (Silver, Dec 21): 1 = a wolf's fur on the bed; was v22's pad byte, zero in older saves */
    int32_t hare_dead[3], wolf_dead, fox_dead;
    /* v23: the cave bear (Silver): arrows in it, game minute it died (0 = alive); the bear suit
     * it gives (0 none, 1 got it, 2 wearing it) */
    uint8_t bear_hits, bear_suit, wolf_head, bear_bait;   /* bear_bait (Dec 25; was a pad byte, zero in older saves): raw fish laid before its den */
      /* wolf_head (Silver, Dec 21; was a pad byte, zero in older saves; from the first wolf, on Dec 25 and 26 from the werewolf): 0 none, 1 got it, 2 wearing it */
    int32_t bear_dead;
    /* v24: maple (Silver): its logs in the box (box[] holds the first three kinds), the skis
     * made from it (0 none, 1 made) and the maples at the dark forest's edge */
    uint16_t box_maple;
    uint8_t skis, pad24;
    Tree trees_m[NTREES_M_SAVED];
    /* v25: ruff, bream and zander (Silver): caught this winter and the biggest (cm, g) */
    uint16_t caught_ruff, caught_bream, caught_zander, best_ruff_cm, best_bream_cm, best_zander_cm;
    uint32_t best_ruff_g, best_bream_g, best_zander_g;
    uint16_t caught_grayling, best_grayling_cm; uint32_t best_grayling_g;   /* grayling (harjus), the river */
    /* v26: the radio room (Silver): 0 not dug, 1 dug, 2 being dug; the winter's weather seed */
    uint8_t radio, pad26; uint16_t long_min;   /* long_min (Dec 27; was pad bytes, zero in every older save): the longline: 0 = not made, else 1 + the minutes it has fished since it was last empty */
    uint32_t wx_seed;
    int32_t t_ofs;                          /* S.t + t_ofs = the real local time in minutes (Silver: the game clock is the device's) */
    /* v28: the fish cellar, 60 places (Silver), only read to move it since v34. v52: the pack lives in its place, as it had no room to grow where it was */
    union { Item cellar60[OLD_CELLAR]; Item pack[MAX_PACK]; };
    /* v29: water (Silver): one tin bucket on the sled, one at home, in quarters (WATER_FULL);
     * fish soup takes a quarter, a puskar a whole bucket */
    uint8_t sled_water, water, bucket, pad29;   /* bucket: 1 = made at the workbench (Silver), 2 the big one, 3 the maple one */
    /* v30: the biggest of every kind ever (kept across winters; the radio's record page, Silver),
     * and the harsh winter (Silver): the longest winter played on hard all the way, and whether
     * this one still is (switching away from hard in the menu ends that) */
    uint16_t ever_cm[NFISH_V30];
    uint32_t ever_g[NFISH_V30];
    int32_t hard_record;
    /* core (Dec 30; was a pad byte, zero in every older save): a hardcore winter, one life (Silver): 0 no, 1 yes (2 to 4 only in saves of Dec 30: the beast that
     * ended it). Ask hardcore(): an old page that gives it a second chance or a softer winter ends it through second and hard_all */
    uint8_t hard_all, core; uint16_t hooks;   /* hooks (Dec 27; was pad bytes, zero in every older save): the bait on the longline, 2 bits a hook, the next to bite first: 0 none, else its place in BAITS + 1 */
    int32_t order_day;                      /* calendar day + 1 of the last free swap of the neighbour's task (until Dec 26: his order was sold), 0 = never */
    /* v32: the player's name for the online records (Silver): 5 letters A-Z 0-9, space-padded, kept across winters */
    char name[5];
    uint8_t tmap, hatchet, notes;           /* notes: messages from bottles read, kept across winters (post() has them in order); the treasure map carried (TMAP index + 1), 0 = none; Kalev's hatchet (0 none, 1 got it, 2 in use), for this winter only (Silver, Dec 24). In v32's pad bytes (zero in every older save) */
    int32_t bear_min;                       /* v33: minutes from the winter's start to its first bear (Silver: bear speedrun), 0 = not yet */
    /* v34: store upgrades at the workbench (Silver): fish cellar and woodshed tiers, and the
     * cellar moved to a bigger array (cellar60 is only read to move it) */
    uint8_t cellar_tier, shed_tier, pack_tier, smoke_tier, still_tier;   /* smoke_tier: unused since v47, the smoking has no upgrades (Silver, Dec 25) */
    uint8_t tampered;                       /* tampered: the save was edited outside the game: off the online tables until a new winter */
    /* the lower floor (Silver, Dec 20), in what were v34's two pad bytes (zero in every older save):
     * low is always 1 (until Dec 27: 0 not dug, 2 digging, 1 the lower floor's first room is there); wall_fish: was a record fish picture's kind, unused.
     * While you are down there S.under is 2. */
    uint8_t low, wall_fish;
    Stored cellar[MAX_CELLAR];              /* v53: 250 places of 6 bytes, before that 150 (v43) or 120 of 8, and pack18, the pack of v34 to v51, after them; everything after it moved (load_save) */
    /* v53: the longline's hooks (Dec 27), the next to bite first as in hooks: how long the bait fish on each is (cm; 0: none needed, the first
     * river), and the fish that took it (F_; 0: none yet) */
    uint8_t hook_cm[8], on_hook[8];
    /* v37: the aquarium and the bone altar (Silver): each 0 not dug, 1 dug, 2 being dug; legendary fish
     * carried in jars and swimming in the tank; the game minute the altar's fish luck ends, 0 = none */
    uint8_t aqua, altar, jar[NLEG], tank[NLEG];
    uint8_t sauna, bed_fat;/* bed_fat (Dec 26): how many of the worm bed's worms, grown or not, are fat ones */                 /* sauna: minutes the smoke sauna stays hot (Dec 27). Until then it was the room itself, 0/1/2 like aqua (sauna_below), in v37's two pad bytes (zero in every older save) */
    int32_t luck_until;
    /* v38: the river's salmon (Silver): caught this winter, the biggest this winter and ever, the roe
     * carried, and the weather period + 1 the last one was caught in (it was the only one there) */
    uint16_t caught_salmon, best_salmon_cm, ever_salmon_cm, roe;
    uint32_t best_salmon_g, ever_salmon_g;
    int32_t salmon_p;
    /* v39: silver (Silver, Dec 23): game minute the veins in the cave were mined out (0 = they were not) and the
     * pieces taken from them; ore carried, smelted silver at home, how many of S.arrows have silver tips, sil_kirp: the silver kirp's tier until Dec 27, always 0 now, kirp_back() */
    int32_t ore_out;
    uint8_t ore_used, ore, silver, sil_arrows, sil_kirp;
    uint8_t wbed8, wgrow8, wgrow_min;       /* the worm room's bed (Silver, Dec 23): wgrow_min: minutes the next worm has grown (until Dec 26 minutes since the last feeding); in v39's pad bytes (zero in every older save). wbed8, wgrow8: only read to move them (v49) */
    /* v40: worms from the compost pile (Silver, Dec 23): game minute it was last fed (0 = never). worms8 (carried) and
     * worm_used (dug from the pile's 5) are only read to move them (v49). The bog also grew by 160 px at 216: world
     * x east of that moved east */
    int32_t worm_out;
    uint8_t worms8, worm_used;
    uint8_t wroom, wfed8;                   /* the worm room, 0/1/2 like aqua. In v40's pad bytes. wfed8: only read to move it (v49) */
    /* v41: whitefish (siig; Silver, Dec 23): caught this winter, the biggest this winter and ever */
    uint16_t caught_whitefish, best_whitefish_cm, ever_whitefish_cm;
    uint8_t second, tent;                   /* this winter's second chance was used; the ice fishing tent is made (Silver, Dec 23). In v41's pad bytes (zero in every older save) */
    uint32_t best_whitefish_g, ever_whitefish_g;
    /* v42: arrows to pick up (Silver, Dec 23): bundles on the ground, and how many (and how many of them silver) are
     * stuck in the bear, the wolf and the fox (ST_*) */
    Bundle lying[NLYING];
    uint8_t nlying, stuck[3], stuck_sil[3];
    uint8_t tent_heat;                      /* heat left in the tent's stove, like stove (Silver, Dec 23), in v42's pad byte (zero in every older save) */
    /* v44: worms make the legendary fish grow (Silver, Dec 24): S.tank[k] is 1 + the worms eaten, S.jar[k] 2 a full-grown one
     * on its way out; the game minute each last ate (0 = never), and the kinds let go this winter (bit k) */
    int32_t fed_at[NLEG];
    uint8_t freed, thermos, mittens, fangs; /* fangs (Silver, Dec 25; was a pad byte, zero in every older save): one from each werewolf, no use for them yet; mittens: Kalev's, 1 = found, the same way; thermos (Silver, Dec 24; was a pad byte, zero in every older save): Kalev's, for this winter: 0 none, 1 full, else 1 + the minutes till it is full again */
    /* v45: the spoon lures carved this winter (spoons until Dec 27, which became lures of the same wood and rarity), by wood (TR_) and paint (SPN_) */
    uint16_t spoon[NTR][SPN_SILVER];        /* the silver ones are in spoon_sil: lure_n() */
    /* v46: the fish on the lines over the stove (Silver, Dec 24). made: a raw one's minutes left till it is dry */
    Item dry[MAX_DRY];
    uint8_t ndry, were, were_hits, were_rest;   /* were (Dec 25; these were pad bytes, zero in every older save): the werewolf behind the bear's den: 0 in its burrow, 1 lured out, 2 dead (you have its pelt), 3 back again; were_rest: time since it died, in WERE_REST_MIN steps */
    #define WERE_REST_MIN 4                 /* a byte of these is 17 hours */
    /* v47: the fish on the smoke sauna's lines (Silver, Dec 25), made as in dry; how many more the last log pays for */
    Item smoke[MAX_SMOKE];
    uint8_t nsmoke, smoke_paid; uint16_t net_min;   /* net_min (Dec 25; was pad bytes, zero in every older save): 0 = not made, else 1 + the minutes the net has fished since it was last empty */
    int32_t shut_at;                        /* the last game minute you were out: how long the hatch has been shut, for the snow on it (Silver, Dec 25) */
    int32_t were_min;                       /* v48: minutes from the winter's start to its werewolf (the werewolf speedrun, Dec 25), 0 = not yet */
    /* v49: many more worms (Silver, Dec 26; they were bytes): carried, in the compost pile, and in the worm bed: grown,
     * and still to come. wfed: not used since Dec 26 (it was how many were still to come at the last feeding) */
    uint16_t worms, heap, wbed, wgrow, wfed, fat;   /* fat (Dec 26; was a pad, zero in every older save): how many of the carried worms are fat ones */
    /* v50: ide and asp (Dec 26; f - F_IDE; both were the black river's until v51): caught this winter, the biggest this winter and ever */
    uint16_t caught_black[2], best_black_cm[2], ever_black_cm[2];
    uint32_t best_black_g[2], ever_black_g[2];
    /* v51: eel (angerjas), in the black river instead of the ide, and wels (säga) there (Silver, Dec 26; f - F_EEL): the same */
    uint16_t caught_deep[2], best_deep_cm[2], ever_deep_cm[2], misses; uint8_t axe, heap_fat;   /* heap_fat (Dec 26; was a pad byte too): the fat ones in the compost pile; they are what says it had bone meal */ /* axe (Silver, Dec 26; was a pad byte, zero in every older save): the best one made this winter, 1..NAXE; misses (Dec 26; was a pad, zero in every older save): fish that got off the kirp, for kirp_key */
    uint32_t best_deep_g[2], ever_deep_g[2];
    /* v54: the silver spoon lures carved this winter, by wood (Silver, Dec 27) */
    uint16_t spoon_sil[NTR];
    /* v55: the smoke sauna on the lower floor (Silver, Dec 28), 0/1/2 like aqua. Before, it was the fourth of rooms */
    uint8_t sroom, pad55; uint16_t core_best;   /* core_best (Dec 30; was pad bytes, zero in every older save): the longest hardcore winter in hours, kept across winters */
    /* v56: no new field: all world x moved east by BOG_OLD, for the open raba (Silver, Dec 30) */
    /* v57: bog iron (Silver, Dec 30): lumps dug up, and the minutes till each of IRON_X is there again (0 = it is) */
    uint16_t iron, iron_wait[NIRON]; uint8_t pad57[2];
    /* v58: the smithy (Silver, Dec 30), 0/1/2 like aqua; what waits in its furnace, the piece in the fire now (1 iron, 2 silver, 0 none) and its minutes so far, what lies
     * ready before it; the ore in the basket and the iron at home; iron arrowheads left, and the things forged once (runners is unused: iron runners for the sled, gone the same day, Silver); the Smithing skill (Silver) */
    uint8_t smithy, sm_iron, sm_sil, sm_now, got_iron, got_sil; uint16_t sm_min, ore_bin, bars; uint8_t iron_heads, auger, spade, runners, plate, pad58[2]; int32_t smith_xp;
} Save;
/* gw/main_kalamees.c keeps the save in a buffer of SAVE_MAX (4088) bytes: a 4 KB flash slot less its header of 8 */
_Static_assert(MAX_PACK <= OLD_CELLAR, "the pack no longer fits the old cellar's place");
_Static_assert(sizeof(Save) <= 4088, "the save no longer fits the Game & Watch save buffer");

enum { CORE_WOLF = 2, CORE_BEAR, CORE_WERE };   /* the beast that got you (beast_got_you) */
#define NLOST 17

static Save S;
/* The headlamp (Silver, Dec 26): the winter's first werewolf leaves a glowing crystal, and that is its light. No field of its own: S.were tells. */
static int has_lamp(void) { return S.were >= 2; }
#define DARK_STOP (DARKER_X - 50)          /* too dark to go on from here without it */
static int walk_end(void) { return has_lamp() ? WORLD_W - 12 : DARK_STOP; }   /* as far east as you can walk */
/* The biggest of a kind ever (kept across winters). */
static int imax(int a, int b);
static uint16_t *ever_cm(int f) { return f == F_SALMON ? &S.ever_salmon_cm : f == F_WHITEFISH ? &S.ever_whitefish_cm : f >= F_EEL ? &S.ever_deep_cm[f - F_EEL] : f >= F_IDE ? &S.ever_black_cm[f - F_IDE] : &S.ever_cm[f]; }
static uint32_t *ever_g(int f) { return f == F_SALMON ? &S.ever_salmon_g : f == F_WHITEFISH ? &S.ever_whitefish_g : f >= F_EEL ? &S.ever_deep_g[f - F_EEL] : f >= F_IDE ? &S.ever_black_g[f - F_IDE] : &S.ever_g[f]; }
static int river_good(int u) { return S.lures >> (NLURES + u) & 1; }
/* Tree i of TREE_POS: the first NTREES live where they always did, the western ones after. */
static Tree *tree(int i)
{
    return i < NTREES ? &S.trees[i] : i < NTREES + NTREES_W ? &S.trees_w[i - NTREES + 1] :   /* +1: slot 0 is unused */
           i < NTREES + NTREES_W + NTREES_W2 ? &S.trees_w2[i - NTREES - NTREES_W] : &S.trees_m[i - NTREES - NTREES_W - NTREES_W2 + 1];   /* +1: slot 0 is unused */
}
/* Logs of a kind in the log box (maple is kept in box_maple, v24), all of them, and the kind the
 * smoker and still burn next, and the one you put in the stove yourself: the plain woods first, maple last. */
static uint16_t *box_of(int k) { return k == TR_MAPLE ? &S.box_maple : &S.box[k]; }
static int box_total(void) { return S.box[0] + S.box[1] + S.box[2] + S.box_maple; }
static uint16_t *lure_n(int wood, int d) { return d == SPN_SILVER ? &S.spoon_sil[wood] : &S.spoon[wood][d]; }      /* how many of a wood (TR_) and paint (SPN_) */
__attribute__((noinline)) static int spoon_total(void) { int n = 0; for (int i = 0; i < NTR * NSPOON; i++) n += *lure_n(i / NSPOON, i % NSPOON); return n; }
/* How many you have of a step of the ladder (LT_); a fancy one counts from any wood, as they are in older saves */
__attribute__((noinline)) static int lure_have(int t)
{
    if (t < NTR) return S.spoon[WOOD_ORDER[t]][SPN_PLAIN];
    int n = 0;
    for (int w = 0; w < NTR; w++) n += *lure_n(w, t - NTR + 1);
    return n;
}
__attribute__((noinline)) static int spoon_kinds(void) { int n = 0; for (int t = 0; t < NLT; t++) n += lure_have(t) > 0; return n; }
static int can_soup(void) { return S.water > 0; }   /* water at home (Silver; from Dec 24 to 27 a spoon too) */
/* How many % sooner the bites come with a spoon lure (Silver, Dec 27: "small bonus"). The best one you have works on the und's lines and the jig, on top of all else. */
static int lure_pct(int t) { return t < NTR ? (t + 1) * TUN.lure_wood_pct : t == LT_RED ? TUN.lure_red_pct : t == LT_PERCH ? TUN.lure_perch_pct : t == LT_GOLD ? TUN.lure_gold_pct : TUN.lure_silver_pct; }
__attribute__((noinline)) static int lure_best(void)      /* its step on the ladder, of two as good the higher; -1: none carved */
{
    int best = -1;
    for (int t = 0; t < NLT; t++) if (lure_have(t) && (best < 0 || lure_pct(t) >= lure_pct(best))) best = t;
    return best;
}
static int lure_bonus(void) { int i = lure_best(), p = i < 0 ? 0 : lure_pct(i); return p < 90 ? p : 90; }
static int burn_kind(void)
{
    static const uint8_t ORDER[NTR] = {TR_SPRUCE, TR_PINE, TR_BIRCH, TR_MAPLE};
    for (int i = 0; i < NTR; i++) if (*box_of(ORDER[i])) return ORDER[i];
    return TR_SPRUCE;
}

/* The kind the stove at home takes by itself (home_upkeep): the best wood first (Silver, Dec 23). */
static int log_heat(int kind);
static int auto_kind(void)
{
    int k = burn_kind();
    for (int i = 0; i < NTR; i++) if (*box_of(i) && log_heat(i) > log_heat(k)) k = i;
    return k;
}

/* The world picture, unpacked once into RAM (one byte per pixel). The starved screen is
 * unpacked straight into the frame when it is drawn. */
static uint8_t world_pix[PIC_WORLD_W * PIC_WORLD_H];
_Static_assert(PIC_STARVED_W == SCREEN_W && PIC_STARVED_H == SCREEN_H, "starved is unpacked into g_fb");

/* ------------------------------------------------------------------ runtime state */
/* An animal in the woods: x in 1/256 px, facing, 1 = hopping/trotting, until = next change (ms) */
typedef struct { int32_t xf; int8_t dir; uint8_t moving, seen, pad; int16_t target; uint32_t until; } Beast;
enum { ACT_NONE, ACT_DRILL, ACT_SETLINE, ACT_LAND, ACT_COOK, ACT_ADDLOG, ACT_EAT, ACT_CLIMB_DOWN, ACT_CLIMB_UP, ACT_FIBRE, ACT_LIFT, ACT_CRAFT,
       ACT_DIG, ACT_SMOKE, ACT_FARM, ACT_BAKE, ACT_STILL, ACT_SHOOT, ACT_WATER, ACT_OFFER, ACT_RELEASE, ACT_SAUNA, ACT_MINE, ACT_TREASURE, ACT_FEED, ACT_HANG, ACT_SPREAD, ACT_BAIT, ACT_IRON, ACT_SMELT, ACT_FORGE };

#define NBIRDS 12                  /* tiny birds in the trees, scenery (Silver, Dec 24) */
static struct {
    uint32_t now, last_ms;
    int64_t now_s;
    uint32_t prev_btn;
    int32_t pxf;              /* player x in 1/256 px */
    uint8_t walking;
    int8_t auto_dir, tap_dir;           /* double tap left/right: walk on by itself (Silver) */
    uint32_t a_down;                    /* when A was last pressed: held, it works faster (hold_ms) */
    uint32_t forge_at;                  /* when the anvil was last left: the hearth burns on a little, forge_lit */
    uint32_t boost_ms, work_last;       /* last A tap while chopping, jigging or mining (keep tapping: work faster, Silver) */
    uint32_t tap_ms;
    uint8_t tap_n, run;                 /* quick taps the same way in a row; the third set you running */
    uint32_t walk_start;
    /* action */
    uint8_t act, phase, act_flag;
    uint32_t act_start, phase_start;
    uint32_t lid_t; int lid_snow, lid_deep; /* climbing out: when your head gets to the hatch's lid, the layers of snow on it then, and hatch_deep() */
    uint32_t smoke_puff;          /* when a fish was last hung in the smoke sauna: a fresh billow of smoke */
    const Sprite *act_anim;
    uint32_t phase_ms;
    int act_hole;
    /* chopping */
    int chop;
    uint8_t chop_to;              /* walking on to this tree (TREE_POS index + 1) to chop it, or TO_WILLOW, or TO_IRON + which, 0 = not */
    uint8_t cook_n, cook_burnt, cook_stop;   /* cooking the whole pack: done so far, burnt of them, stop after this one */
    uint8_t log_go, log_kind;     /* logs into the stove by hand: go on with the next one (0 = stop after this one), of this wood */
    int log_n, log_sum;           /* ...how many so far, and the heat they gave */
    uint32_t chop_go;             /* ...and sets off at this R.now: the last tree comes down first */
    uint32_t chop_start;
    int swings, need;
    uint8_t area, at_boat, at_end, guttered;   /* at_end: as far east as you can walk (walk_end), its line was said */
    uint32_t boat_ms;                     /* its line was said then, 0 = never: an area's name waits till it is read */
         /* at_boat: by the snowed-in boat, its line was said */
    int falling;
    uint8_t fall_left;            /* it falls away from you: to the left */
    uint32_t fall_start;
    /* landing */
    uint8_t esc;                  /* a river fish that gets away while it is pulled up: its kind, else 0 */
    uint8_t jig_quit;                    /* B during a kirp landing: no new jig after it */
    uint8_t flop_kind, land_jig, jig_fish, jig_tapped;   /* land_jig: this landing came from jigging (kirp); jig_tapped: A was tapped during this jig */
    uint8_t jig_dep, jig_bite, jig_bottle, strike;   /* the kirp's depth, DEP_*; 1 = a fish bites, 2 = UP hooked it and you reel it in; ...or a bottle; the last kirp landing was pulled in time */
    uint32_t jig_key, tap_key[3], miss_ms;   /* which draw this is (kirp_key), the last one tapped at each depth; R.now of the last miss */
    uint32_t keep_min;                    /* the catch is held up and you may let it go: how long the pose lasts at least (ms), 0 = nothing to choose */
    uint8_t a_pull, a_held;               /* A was pressed for a pull and is still held: no fast work; A is held this frame */
    uint8_t up_early, leg_rest;           /* UP (or A: the button's bit) was pressed just before the bite and is still held; a legendary fish got off: another one bites first */
    uint8_t reel_up, reel_on;             /* UP is held this frame; ...and was in the last one: the line comes in */
    uint8_t sized, fight;                 /* the fish on the kirp has its size already; ...and how hard it pulls, in tenths */
    int8_t run_dir, look;                 /* the hooked fish runs that way (0: it rests); the side it faces */
    int pull, fight_ms, swim;             /* the pull meter, 0..FULL_PULL; ms left of this run or rest; how far beside the hole the fish is, px * 1000 */
    int reel; uint32_t reel_last, reel_snd;   /* how far the fish has come up, in ms of holding UP; R.now of the last step and of the reel's last click */
    uint8_t reel_odd;                     /* every other click */
    int16_t f_turn, f_ang, f_beat; int f_v; uint32_t f_tail;   /* how the hooked fish lies (fish_pose): 256 faces right, -256 left; nose up, degrees * 64; how hard its tail beats, %; its speed sideways, px a second * 16; the beat, 1024 a turn */
    int16_t f_bob, f_sag; uint32_t splash_t;   /* the mouth under (over: -) its row, px * 64: the rod's pumping; how slack the line hangs, 0-256; R.now when the landed fish broke the water, 0: not yet */
    uint8_t bait_open, bait_k;            /* choosing the und's bait at a hole; its F_ kind, 0 = none chosen yet */
    uint8_t jig_worm, jig_leg, leg, catch_leg, leg_show;   /* legendary fish, LEG_FISH index + 1: nibbling, being landed, on the catch card; leg_show: the one the tank's sign names */
    uint8_t lap; uint32_t lap_t;          /* the cat: LAP_*, R.now when that began */
    struct { uint8_t on, from, pon, pfrom; uint32_t t, until; } bird[NBIRDS];   /* in the trees: TREE_POS index and perch it sits on (or flies to since t) and came from; sits until; until 0 = not placed yet */
    struct { uint8_t up; int16_t x; uint32_t t, until; } raven;   /* up: on the radio's mast or on its way there; x: where on the snow it left or lands; in the air since t; stays till until */
    uint8_t nest_map;                     /* the nest (TREE_POS index + 1) that has a map for sure, 0 = none: the staging cheat */
    uint8_t nest_pop; uint32_t nest_pop_t;   /* the popup with what the nest had, NP_*, and R.now when it opened */
    uint8_t chest_has; int16_t chest_x; uint32_t chest_t;   /* the chest just dug up: what was in it (CH_), world x, R.now when (0 = none) */
    uint8_t frog; uint32_t frog_t;        /* the bog's frog: FROG_*, R.now when that began */
    uint32_t steam_at;                    /* R.now of the last water on the smoke sauna's stones */
    uint32_t offer_at, splash_at;         /* R.now of the last offering (the fire leaps) and of the last fish let into the tank */
    uint8_t bottle, bottle_next, note;    /* a bottle on the kirp, not the fish; the staging cheat: the next bite is one, 1 with a message, 2 with a map; the post() on the popup */
    int flop_x;
    int fish_cm, fish_g;
    /* ui */
    char msg[96];                 /* the bottom bar; a long one scrolls */
    uint32_t foot_seen, foot_t0;  /* which text the bar shows, and since when */
    char pop[16];
    uint32_t pop_until, tip_at, jig_start, jig_end;
    int16_t jig_x;                /* hole being jigged (x), 0 = not jigging */
    char banner[48];
    uint32_t banner_until;
    char catch_sub[16];           /* "52CM 2.2KG" on the catch card */
    int8_t catch_size;            /* ...and -1 undersized, 1 oversized (size_class) */
    uint32_t free_t; int16_t free_x; uint8_t free_f, free_cm;   /* the fish let go: since when it swims (R.now), from which hole, its kind and length (draw_set_free) */
    uint32_t catch_until;
    uint8_t catch_f, catch_rec;   /* the card's fish, and 1 a new record of yours, 2 the biggest anyone has caught */
    uint32_t craft_rep;           /* when a held UP/DOWN next moves the workbench list */
    uint8_t rack_sel;                     /* the lure picked on the rack (LT_) */
    uint8_t spoon_wood, spoon_stop;       /* WOOD_ORDER index picked at the bench; no more after this one */
    uint16_t spoon_n, spoon_new;          /* carved in this go, and how many of them were a new kind */
    uint8_t spoon_card, spoon_first; uint32_t spoon_until;   /* the card with the last one: its step on the ladder (LT_), a new kind, shown until */
    uint8_t show_pack, craft_open /* 1 the bench, 2 the lure rack, 3 the anvil */, craft_sel, forge_sel, pack_sel, pad_r0, pack_card, shop_open, shop_sel;
    uint8_t pack_tab, stuff_k;    /* the pack's tab (0 pack, 1 skills, 2 winter), and what is picked among the stuff (ST_) */
    /* the arrow in the air (not saved): arr_state 1 = flying from arr_x0 since arr_t0; arr_px: where you were last frame, to pick up what you pass */
    uint8_t arr_state; int8_t arr_dir; int16_t arr_x0, arr_px; uint32_t arr_t0; uint16_t arr_fly, arr_d;   /* arr_fly: ms in the air; arr_d: px of its way looked at for game */
    /* game in the woods: x in 1/256 px, facing, 1 = hopping/trotting, until = next change (ms) */
    Beast hare[3], wolf, fox, bear, were;
    uint8_t fox_does, fox_hare; uint32_t fox_t, fox_next;   /* what it is at (FOX_*), a hare in its teeth, since when and until when (ms) */
    uint8_t beasts_ok, wolf_mad, sitting, catching;   /* sitting: on the bench by the fire; catching: catch_up runs */
    int64_t rest_at;                 /* rest_update() has counted the energy up to here (s), 0 = not resting */
    uint32_t stood_ms;               /* last time you walked or did something, outdoors too (the thing in the darkest forest) */
    uint32_t bat_ms[5];              /* each roost of bats in the darkest forest: when it was woken, 0 = asleep (NROOST) */
    uint32_t heart_ms;               /* your heart was last heard, out there */
    uint32_t still_ms, sit_start;    /* last time a button was down or you were busy; sat down at */     /* wolf_mad: hit by an arrow, it comes for you */
    uint32_t wolf_bite;              /* when its next bite lands (ms) */
    uint8_t bear_mad, arr_ug, arr_sil, pad_b;   /* bear_mad: it comes for you; arr_ug: the arrow was shot in the cave; arr_sil: it has a silver tip */
    uint8_t were_mad, were_body;     /* the werewolf comes for you; it lies dead where it fell (not saved) */
    uint32_t were_wake, were_swipe, were_hit_at, were_howl;   /* as the bear's below */
    uint8_t crystal;                 /* the popup about the crystal comes after the fang's */
    uint32_t fang_at;                /* the popup about its fang opens then (0 = none to come) */
    uint32_t were_turn, were_stop;   /* roaming, it turned back or stood still at, 0 = not yet */
    uint32_t were_hurt_at, were_die_at, were_look;   /* silver hit it; it fell; you look its way until (ms, 0 = no) */
    uint32_t bear_wake;              /* it has smelled the fish and comes out of its den then (ms), 0 = no */
    uint32_t bear_swipe, bear_hit_at, bear_roar;  /* when its next swipe lands; when the last one did; roaring until (ms) */
    uint8_t away;
    int32_t away_min;
    int32_t a_food0, a_food1, a_hp0, a_hp1, a_flags, a_lost, a_spoiled, a_stove0, a_stove1, a_ate, a_logs, a_mice, a_smelted;
    uint8_t menu_open, menu_sel, menu_sure;   /* GAME menu (menu_items()); sure = NEW WINTER asked once */
    uint8_t char_open, char_sel;              /* character menu: char_sel indexes char_rows() */
    uint8_t info;                       /* the room info box (B in the bunker): 0 shut, else ROOM_TEXT row + 1 */
    uint8_t intro;                      /* the intro pages (Silver): 0 shut, else the page + 1 */
    uint8_t code_pop;                 /* the BACKUP CODE box: from the GAME menu or the clothes corner (Silver, Dec 22) */
    uint8_t name_open, name_pos, code_mode; char name_ed[6];   /* code_mode: typing a backup's restore code */   /* the name picker (Silver): NAME in the character menu */
    uint8_t dirty;
    uint32_t last_save;
    uint32_t dig_ask;             /* R.now when a dig face asked "A again", 0 = not asked */
    uint8_t dig_face;             /* which one asked (dig_sure) */
    uint8_t save_newer;           /* the save is from a newer build: this one starts a new winter and the platform keeps the old save */
    int built_rooms;              /* rooms stamped into world_pix, -1 = none yet */
    int built_radio;              /* S.radio when world_pix was built */
    uint8_t climb_low;            /* this climb is between the bunker and the lower floor */
    uint8_t radio_open; uint16_t news_k; uint32_t news_seed;   /* the radio's panel; news_k: how many times A turned to the next news; news_seed: their order, new each time you sit down */
    uint8_t radio_sel;            /* the picked row on the radio's record pages (Silver); UP/DOWN */
    uint32_t radio_rep;           /* when a held UP/DOWN next moves it */
    uint8_t radio_rec;            /* the radio's page (Silver): 0 news, 1 record fish, 2 this week's biggest fish, 3 longest harsh winters, 4 longest hardcore, 5 speedrun, 6 respect; <> turns */
    uint8_t winter_dead_sent;     /* this ended winter went to the online table */
    uint8_t soft_min;             /* minutes in a row not played harsh (or not hardcore, core_held), with the menu open (sim_minute) */
    uint8_t core_pop, core_who; uint32_t core_pop_t;   /* the last screen of a hardcore winter (draw_core_dead): open, what took it (CORE_*, 0 hunger), since when */
    uint16_t lost[NLOST];         /* ...and what you lost, as LOST_NAME */
    uint8_t core_held;            /* a hardcore winter whose menu is on another one: stepping round to it still goes back */
    int32_t winter_sent;          /* S.t when this winter was last sent (every 15 game minutes) */
    int32_t winter_dies;              /* the death forecast sent with it (winter_dies()) */
    uint32_t radio_on_ms;         /* R.now the radio was switched on (the dial warms up) */
    int wx_seen;                  /* the weather period last seen (its change says so in the bar) */
    uint8_t cloudy;               /* this frame's weather hides the stars (snow, blizzard, low pressure, fog) */
    /* sound queue */
    uint16_t sfx[16][2];
    uint8_t sfx_n, sfx_i;
    uint32_t sfx_next;
    uint8_t mus_tune, mus_i, mus_on;  /* the radio's music (Silver): part (a TUNES[]), its next note, playing */
    uint32_t mus_next;                /* R.now its next note starts */
    uint8_t bas_i;                    /* the bass voice's next note */
    uint32_t bas_next, mus_start;     /* its next note; when you sat down (the fade in) */
    uint8_t w_init, w_open, w_dead, w_sleep;   /* sfx_watch: what it saw last frame */
    int8_t w_hp;
    uint32_t w_sel;
    uint32_t dead_ms;                 /* when the death screen was first shown (0: not yet) */
} R;

/* ------------------------------------------------------------------ small helpers */
static void *mset(void *d, int v, uint32_t n) { uint8_t *p = d; while (n--) *p++ = (uint8_t)v; return d; }
static void mcpy(void *d, const void *s, uint32_t n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; }

static uint32_t rnd(void)
{
    uint32_t x = S.rng ? S.rng : 0x9E3779B9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    S.rng = x;
    return x;
}
static uint32_t hash32(uint32_t h) { h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16; return h; }
static int rndn(int n) { return (int)(rnd() % (uint32_t)n); }
static int iabs(int v) { return v < 0 ? -v : v; }
static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }
static int iclamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int isqrt(int v) { int r = 0; while ((r + 1) * (r + 1) <= v) r++; return r; }

/* string builder */
typedef struct { char *p; int n, cap; } SB;
static SB sb(char *buf, int cap) { SB b = {buf, 0, cap}; buf[0] = 0; return b; }
/* ---- language (Silver: Estonian, switched in the GAME menu). Texts are written in English
 * everywhere; tr() swaps a whole text or text piece for its Estonian one (lang/et.py ->
 * lang_et.inc). gfx_text calls it too, so literals drawn directly are translated. */
#include "lang_et.inc"
static uint16_t lang_hash[2048];                 /* open addressing: index + 1 into LANG_ET, 0 = empty */
static uint32_t str_hash(const char *s) { uint32_t h = 2166136261u; while (*s) h = (h ^ (uint8_t)*s++) * 16777619u; return h; }
static int str_eq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void lang_init(void)
{
    for (int i = 0; i < LANG_ET_N; i++) {
        uint32_t h = str_hash(LANG_ET[i][0]) & 2047;
        while (lang_hash[h]) h = (h + 1) & 2047;
        lang_hash[h] = (uint16_t)(i + 1);
    }
}
static const char *tr(const char *s)
{
    if (!S.lang || !s[0]) return s;
    for (uint32_t h = str_hash(s) & 2047; lang_hash[h]; h = (h + 1) & 2047)
        if (str_eq(LANG_ET[lang_hash[h] - 1][0], s)) return LANG_ET[lang_hash[h] - 1][1];
    return s;
}
_Static_assert(LANG_ET_N < 1800, "lang_hash must stay well under full");

static void ss(SB *b, const char *s)
{
    s = tr(s);
    while (*s && b->n < b->cap - 1) {
        if ((uint8_t)*s >= 0xC0 && b->n >= b->cap - 2) break;   /* never cut a letter in half */
        b->p[b->n++] = *s++;
    }
    b->p[b->n] = 0;
}
static void ss_raw(SB *b, const char *s)   /* no translation: player names */
{
    while (*s && b->n < b->cap - 1) b->p[b->n++] = *s++;
    b->p[b->n] = 0;
}
static void si(SB *b, int v)
{
    char t[12]; int n = 0;
    if (v < 0) { ss(b, "-"); v = -v; }
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n && b->n < b->cap - 1) b->p[b->n++] = t[--n];
    b->p[b->n] = 0;
}
static void si2(SB *b, int v) { if (v < 10) ss(b, "0"); si(b, v); }
static void dur(SB *b, int m)
{
    if (m < 0) m = 0;
    int d = m / DAY, h = (m % DAY) / 60, mi = m % 60;
    if (d > 0) { si(b, d); ss(b, "D "); si(b, h); ss(b, "H"); }
    else { si(b, h); ss(b, "H "); si(b, mi); ss(b, "M"); }
}
static void weight(SB *b, int g)
{
    if (g < 1000) { si(b, g); ss(b, "G"); return; }
    int tenths = (g + 50) / 100;
    si(b, tenths / 10); ss(b, "."); si(b, tenths % 10); ss(b, "KG");
}
/* The same to 10 g, so close records tell apart (10 kg and up: 100 g, the column is narrow). */
static void weight_fine(SB *b, int g)
{
    if (g < 1000 || g >= 9995) { weight(b, g); return; }
    si(b, g / 1000); ss(b, "."); si2(b, g % 1000 / 10); ss(b, "KG");
}
static void say(const char *s) { SB b = sb(R.msg, sizeof R.msg); ss(&b, s); }

/* sound: queue of (freq, ms) */
static void sfx(const uint16_t *notes, int n)
{
    R.sfx_n = 0; R.sfx_i = 0;
    for (int i = 0; i < n && i < 16; i++) { R.sfx[i][0] = notes[2 * i]; R.sfx[i][1] = notes[2 * i + 1]; R.sfx_n++; }
    R.sfx_next = R.now;
}
static const uint16_t SFX_CHOP[] = {140, 35};
static const uint16_t SFX_LOG[] = {520, 40, 780, 50};
static const uint16_t SFX_BARK[] = {420, 14, 0, 22, 380, 14, 0, 22, 440, 14, 0, 22, 360, 14, 0, 22, 330, 14, 0, 22, 250, 30};   /* a strip of bark tears off */
static const uint16_t SFX_HATCH[] = {190, 30, 110, 60};                              /* the lid falls shut */
static const uint16_t SFX_FELL[] = {300, 60, 220, 60, 160, 90, 0, 40, 90, 120};
static const uint16_t SFX_FLAG[] = {880, 80, 0, 60, 880, 80, 0, 60, 1175, 140};
static const uint16_t SFX_CATCH[] = {523, 70, 659, 70, 784, 70, 1047, 160};
static const uint16_t SFX_LEVEL[] = {659, 90, 784, 90, 988, 90, 1319, 260};
static const uint16_t SFX_DRILL[] = {200, 30, 0, 30, 220, 30, 0, 30, 200, 30, 0, 30, 240, 30};
static const uint16_t SFX_BAD[] = {200, 120, 150, 200};
static const uint16_t SFX_EAT[] = {400, 40, 0, 50, 420, 40, 0, 50, 380, 60};
static const uint16_t SFX_BOW[] = {0, 330, 900, 25, 600, 60};   /* quiet while drawing, then the twang */
static const uint16_t SFX_GROWL[] = {90, 120, 70, 160, 60, 220};
static const uint16_t SFX_HOWL[] = {70, 180, 60, 200, 0, 120, 196, 70, 233, 70, 277, 80, 330, 100, 392, 260, 415, 120, 392, 160, 370, 110, 330, 110, 277, 120, 220, 160};   /* the werewolf */
/* Silver (Dec 20): "look over the other game sounds, add/fix": the actions that were silent,
 * the panels, hearts, sleep, death and the weather. Mine, all short so they never get in the way. */
static const uint16_t SFX_TICK[] = {1500, 12};                                       /* a panel's row moves */
static const uint16_t SFX_OPEN[] = {600, 25, 900, 35};
static const uint16_t SFX_CLOSE[] = {900, 25, 600, 35};
static const uint16_t SFX_PLOP[] = {800, 25, 400, 35, 0, 30, 160, 70};               /* the line goes in */
static const uint16_t SFX_REEL[] = {1000, 14, 0, 40, 1100, 14, 0, 40, 1200, 14, 0, 40, 1300, 14, 0, 40, 1400, 14};
static const uint16_t SFX_SIZZLE[] = {2600, 18, 2000, 18, 2800, 18, 2200, 18, 2500, 18, 1900, 18, 2700, 18, 2100, 30};
static const uint16_t SFX_FIRE[] = {120, 50, 0, 50, 1700, 8, 0, 70, 2200, 8, 0, 90, 1500, 8};   /* a thunk, then it crackles */
static const uint16_t SFX_RUNGS[] = {300, 20, 0, 160, 340, 20, 0, 160, 300, 20, 0, 160, 360, 20};
static const uint16_t SFX_GLUG[] = {350, 50, 0, 40, 300, 60, 0, 40, 260, 80};
static const uint16_t SFX_DONE[] = {1047, 50, 1319, 90};                              /* cooked, smoked, baked, filled */
static const uint16_t SFX_SLEEP[] = {660, 140, 523, 140, 440, 140, 330, 300};
static const uint16_t SFX_WAKE[] = {440, 80, 554, 80, 659, 140};
static const uint16_t SFX_HURT[] = {300, 40, 180, 90};
static const uint16_t SFX_HEAL[] = {660, 50, 880, 80};
static const uint16_t SFX_DEATH[] = {392, 220, 370, 220, 349, 220, 330, 600};
static const uint16_t SFX_COLDER[] = {700, 70, 600, 70, 480, 120};
static const uint16_t SFX_EASES[] = {480, 70, 600, 70, 700, 120};
static const uint16_t SFX_GIFT[] = {784, 60, 988, 60, 1175, 120};
#define SFX(a) sfx(a, (int)(sizeof a / sizeof a[0] / 2))
static void sfx_update(void)
{
    if (R.sfx_i >= R.sfx_n || (int32_t)(R.now - R.sfx_next) < 0) return;
    plat_tone(R.sfx[R.sfx_i][0], R.sfx[R.sfx_i][1]);
    R.sfx_next = R.now + R.sfx[R.sfx_i][1];
    R.sfx_i++;
}

/* The radio's music (Silver, Dec 20): while you sit at the radio it plays little tunes of its own
 * on the one square voice; sound effects go first and the tune waits. Silver: Old School RuneScape
 * music for inspiration, so they are in its manner (old modes, lute arpeggios, a jig, long flute
 * notes with grace notes) but the melodies are all mine.
 * A note is one byte: pitch in semitones above G3 (MR rest, MT tie: holds the note before) << 3 |
 * length - 1, in the tune's unit (a sixteenth). */
#define MN(p, l) (uint8_t)((p) << 3 | ((l) - 1))
#define MR 31
#define MT 30
static const uint8_t MUS_HARMONY[] = {  /* "Jääjärve harmoonia", D dorian: lute arpeggios, then the flute */
    MN(7,1),MN(14,1),MN(19,1),MN(14,1),MN(22,1),MN(14,1),MN(19,1),MN(14,1), MN(7,1),MN(14,1),MN(19,1),MN(14,1),MN(22,1),MN(14,1),MN(19,1),MN(14,1),
    MN(5,1),MN(12,1),MN(17,1),MN(12,1),MN(21,1),MN(12,1),MN(17,1),MN(12,1), MN(5,1),MN(12,1),MN(17,1),MN(12,1),MN(21,1),MN(12,1),MN(17,1),MN(12,1),
    MN(14,4),MN(19,4),MN(21,2),MN(22,2),MN(21,4), MN(19,6),MN(17,2),MN(14,8),
    MN(12,4),MN(17,4),MN(19,2),MN(21,2),MN(19,4), MN(17,6),MN(14,2),MN(12,8),
    MN(14,4),MN(19,4),MN(21,2),MN(22,2),MN(24,4), MN(26,6),MN(24,1),MN(22,1),MN(21,8),
    MN(22,4),MN(21,2),MN(19,2),MN(17,4),MN(16,2),MN(17,2), MN(19,8),MN(MT,8),
    MN(7,1),MN(14,1),MN(19,1),MN(14,1),MN(22,1),MN(14,1),MN(19,1),MN(14,1), MN(7,8) };
static const uint8_t MUS_JIG[] = {      /* "Kalurijig", A aeolian, 6/8 */
    MN(21,2),MN(14,2),MN(14,2),MN(17,2),MN(14,2),MN(21,2), MN(19,2),MN(12,2),MN(12,2),MN(16,2),MN(12,2),MN(19,2),
    MN(21,2),MN(14,2),MN(14,2),MN(17,2),MN(21,2),MN(26,2), MN(24,2),MN(21,2),MN(19,2),MN(21,6),
    MN(26,2),MN(24,2),MN(21,2),MN(19,2),MN(21,2),MN(24,2), MN(21,2),MN(19,2),MN(16,2),MN(12,4),MN(16,2),
    MN(17,2),MN(16,2),MN(14,2),MN(16,1),MN(17,1),MN(19,2),MN(16,2), MN(14,6),MN(14,4),MN(MR,2),
    MN(17,2),MN(21,2),MN(26,2),MN(26,2),MN(24,2),MN(21,2), MN(19,2),MN(24,2),MN(24,2),MN(24,2),MN(21,2),MN(19,2),
    MN(17,2),MN(21,2),MN(26,2),MN(28,2),MN(26,2),MN(24,2), MN(21,4),MN(19,2),MN(21,6),
    MN(17,2),MN(21,2),MN(26,2),MN(26,2),MN(24,2),MN(21,2), MN(19,2),MN(16,2),MN(12,2),MN(16,2),MN(19,2),MN(24,2),
    MN(21,2),MN(17,2),MN(14,2),MN(12,2),MN(16,2),MN(19,2), MN(14,6),MN(16,2),MN(17,2),MN(19,2) };
static const uint8_t MUS_NIGHT[] = {    /* "Talveöö", A aeolian (Silver: all three must fit together), slow 3/4, long notes with grace notes */
    MN(14,4),MN(17,4),MN(21,4), MN(19,1),MN(21,1),MN(19,6),MN(17,2),MN(16,2), MN(14,4),MN(12,4),MN(14,4), MN(9,8),MN(MT,4),
    MN(14,4),MN(17,4),MN(21,4), MN(22,1),MN(24,1),MN(22,6),MN(21,2),MN(19,2), MN(21,4),MN(19,2),MN(17,2),MN(16,4), MN(17,8),MN(MT,4),
    MN(26,4),MN(24,4),MN(21,4), MN(22,1),MN(24,1),MN(22,6),MN(21,2),MN(19,2), MN(17,4),MN(19,2),MN(21,2),MN(16,4), MN(14,8),MN(MT,4),MN(16,4),MN(17,4) };
/* The bass under each tune (Silver: "fuller, smoother"): a second voice, an octave lower (pitch 0 = G2),
 * root and fifth on the beats; same length as its tune. */
static const uint8_t BAS_JIG[] = {
    MN(2,6),MN(9,6), MN(0,6),MN(7,6), MN(2,6),MN(9,6), MN(9,6),MN(2,6), MN(2,6),MN(9,6), MN(0,6),MN(7,6), MN(10,6),MN(0,6), MN(2,6),MN(MT,6),
    MN(2,6),MN(9,6), MN(0,6),MN(7,6), MN(2,6),MN(9,6), MN(9,6),MN(2,6), MN(2,6),MN(9,6), MN(0,6),MN(7,6), MN(10,6),MN(0,6), MN(2,6),MN(9,6) };
static const uint8_t BAS_HARMONY[] = {
    MN(7,8),MN(14,8), MN(5,8),MN(12,8), MN(7,8),MN(14,8), MN(10,8),MN(2,8), MN(5,8),MN(12,8), MN(5,8),MN(0,8),
    MN(7,8),MN(14,8), MN(2,8),MN(5,8), MN(10,8),MN(0,8), MN(7,8),MN(MT,8), MN(7,8),MN(9,8) };
static const uint8_t BAS_NIGHT[] = {    /* a slow waltz: root, fifth, octave */
    MN(14,4),MN(21,4),MN(26,4), MN(7,4),MN(14,4),MN(19,4), MN(14,4),MN(21,4),MN(26,4), MN(9,4),MN(16,4),MN(21,4),
    MN(14,4),MN(21,4),MN(26,4), MN(10,4),MN(17,4),MN(22,4), MN(5,4),MN(12,4),MN(16,4), MN(5,4),MN(12,4),MN(17,4),
    MN(14,4),MN(21,4),MN(26,4), MN(10,4),MN(17,4),MN(22,4), MN(5,4),MN(12,4),MN(9,4), MN(14,8),MN(MT,4),MN(9,8) };
static const struct { const uint8_t *n, *bass; uint8_t len, blen, unit; } TUNES[] = {
    {MUS_JIG, BAS_JIG, sizeof MUS_JIG, sizeof BAS_JIG, 105},     /* one beat for all (Silver: fit together): a dotted quarter here = a quarter there, ~630 ms */
    {MUS_HARMONY, BAS_HARMONY, sizeof MUS_HARMONY, sizeof BAS_HARMONY, 158},
    {MUS_NIGHT, BAS_NIGHT, sizeof MUS_NIGHT, sizeof BAS_NIGHT, 158} };   /* all white keys: D dorian, A aeolian */
#define NTUNES (int)(sizeof TUNES / sizeof TUNES[0])
static const uint16_t SFX_TUNING[] = {1400, 20, 0, 25, 700, 20, 1800, 15, 0, 30, 950, 25, 0, 60};   /* the dial finds a station */
/* Sounds from what changed this frame (Silver: add/fix the game's sounds): a panel opens or
 * closes, its row moves, a heart is lost or comes back, you fall asleep or wake, the winter ends.
 * A sound the game already started this frame goes first, except sleep, waking and death. */
static void sfx_watch(void)
{
    uint8_t open = (uint8_t)(!!R.intro << 6 | !!R.menu_open | !!R.char_open << 1 | !!R.craft_open << 2 | !!R.shop_open << 3 | !!R.show_pack << 4 | !!R.radio_open << 5);
    uint32_t sel = R.intro << 28 | R.menu_sel | (uint32_t)R.craft_sel << 4 | (uint32_t)R.shop_sel << 8 | (uint32_t)R.char_sel << 12 | (uint32_t)R.pack_sel << 16 | (uint32_t)R.pack_card << 24;
    sel += (R.stuff_k + 32u * R.pack_tab) * 0x9e3779b1u;
    int fresh = R.sfx_n && !R.sfx_i;                       /* sfx() was called this frame */
    if (R.w_init) {
        if (S.dead && !R.w_dead) SFX(SFX_DEATH);
        else if (R.w_dead && !S.dead) SFX(SFX_WAKE);         /* a new winter */
        else if (S.asleep != R.w_sleep && !S.dead) { if (S.asleep) SFX(SFX_SLEEP); else SFX(SFX_WAKE); }
        else if (fresh || S.dead) ;
        else if (S.hp != R.w_hp && R.menu_open) ;             /* a winter mode change, not a wound */
        else if (S.hp < R.w_hp) SFX(SFX_HURT);
        else if (S.hp > R.w_hp) SFX(SFX_HEAL);
        else if (open != R.w_open) { if (open & ~R.w_open) SFX(SFX_OPEN); else SFX(SFX_CLOSE); }
        else if (open && sel != R.w_sel) SFX(SFX_TICK);
    }
    R.w_init = 1; R.w_open = open; R.w_sel = sel; R.w_hp = S.hp; R.w_dead = S.dead; R.w_sleep = S.asleep;
}
/* One voice of the music: its next note at *i, when at *next; notes tied with MT are one long note. */
static void music_voice(int ch, const uint8_t *n, int len, int unit, uint8_t *i, uint32_t *next, int vol)
{
    static const uint16_t SEMI[12] = {196, 208, 220, 233, 247, 262, 277, 294, 311, 330, 349, 370};   /* G3..F#4 */
    if (*i >= len || (int32_t)(R.now - *next) < 0) return;
    uint8_t b = n[(*i)++];
    int p = b >> 3, u = (b & 7) + 1;
    while (*i < len && n[*i] >> 3 == MT) u += (n[(*i)++] & 7) + 1;
    int ms = u * unit;
    if (p != MR) plat_voice(ch, (uint16_t)(ch ? SEMI[p % 12] << (p / 12) >> 1 : SEMI[p % 12] << (p / 12)),
                            (uint16_t)(ms - imin(ms / 8, ch ? 15 : 35)), (uint8_t)vol);   /* nearly legato */
    *next = (uint32_t)(R.now - *next) < 100u ? *next + (uint32_t)ms : R.now + (uint32_t)ms;   /* keeps the beat */
}
/* Lead and bass on their own voices (plat_voice), so the button sounds no longer stop the tune.
 * Silver: one piece with no pauses: the three tunes run straight into each other, in random order, never the
 * same one twice in a row (Silver, Dec 26; until then always from the harmony on); it fades in over 1.5 s when
 * you sit down and fades out when you get up. */
static void music_update(void)
{
    if (!R.radio_open) {
        if (R.mus_on) { plat_voice(0, 0, 0, 0); plat_voice(1, 0, 0, 0); }
        R.mus_on = 0; return;
    }
    if (!R.mus_on) {                    /* sat down: tune in, then any of the tunes from its start */
        R.mus_on = 1; R.mus_i = 0; R.bas_i = 0; R.mus_tune = (uint8_t)rndn(NTUNES);
        sfx(SFX_TUNING, 7);
        R.mus_next = R.bas_next = R.mus_start = R.now + 600;
        return;
    }
    int t = R.mus_tune;
    if (R.mus_i >= TUNES[t].len && R.bas_i >= TUNES[t].blen) {      /* straight on with the next part, on the beat */
        R.mus_tune = (uint8_t)(t = (t + 1 + rndn(NTUNES - 1)) % NTUNES); R.mus_i = 0; R.bas_i = 0;
        R.bas_next = R.mus_next;
    }
    int fade = imin(256, imax(0, (int)(R.now - R.mus_start)) * 256 / 1500 + 40);
    music_voice(0, TUNES[t].n, TUNES[t].len, TUNES[t].unit, &R.mus_i, &R.mus_next, 200 * fade >> 8);
    music_voice(1, TUNES[t].bass, TUNES[t].blen, TUNES[t].unit, &R.bas_i, &R.bas_next, 255 * fade >> 8);
}

/* ------------------------------------------------------------------ skills */
#define LVL_XP imax(1, TUN.lvl_xp)
static int lv(int xp) { return imin(TUN.max_lvl, isqrt(xp / LVL_XP) + 1); }
static int lv_pct(int xp)
{
    int l = lv(xp);
    if (l >= TUN.max_lvl) return 100;
    int a = LVL_XP * (l - 1) * (l - 1), b = LVL_XP * l * l;
    return 100 * (xp - a) / (b - a);
}
static int lines_at(int l) { return TUN.lines_start + (l >= TUN.line2_lv) + (l >= TUN.line3_lv) + (l >= TUN.line4_lv); }   /* Silver, Dec 23: 5 und at level 30, not 6 */
static int max_lines(void) { return lines_at(lv(S.fish_xp)); }
/* Holes you may have open at once: your lines plus holes_extra (one for jigging); they freeze over after hole_life_min */
static int max_holes(void) { return imax(1, imin(MAX_HOLES, max_lines() + TUN.holes_extra)); }
/* A fished-out hole stays open while it rests: drilling new ones must not clear the rest */
static int hole_resting(const Hole *h) { return h->empty && S.t < h->empty; }
/* Room for a new hole at x. Resting holes and the net's and the longline's two keep their place and do not count towards max_holes, and a hole that
 * makes a pair for one of them may be one more, so all your lines can stay in (Silver, Dec 26). But all
 * holes together stop at MAX_HOLES. -2: room; else the oldest hole with no line, not resting, which
 * freezes over to make room (Silver); -1: no new hole. Rested holes count again, so there can be more
 * than one to freeze: ask again after each. Lines alone at the limit are -1 at once: none freezes for nothing. */
static int net_drill(int x);
static int drill_room(int x)
{
    int open = 0, lined = 0, old = -1, max = max_holes() + !!net_drill(x);
    for (int i = 0; i < S.nholes; i++) {
        const Hole *h = &S.holes[i];
        if (hole_resting(h) || h->fish >= F_NET) continue;
        open++;
        if (h->fish) lined++;
        else if (old < 0 || h->made < S.holes[old].made) old = i;
    }
    if (lined >= max) return -1;
    return open < max && S.nholes < MAX_HOLES ? -2 : old;
}
/* Game minutes until the first resting hole is fished again, 0 if none rests */
static int rest_left(void)
{
    int m = 0;
    for (int i = 0; i < S.nholes; i++) if (hole_resting(&S.holes[i]) && (!m || S.holes[i].empty - S.t < m)) m = S.holes[i].empty - S.t;
    return m;
}
/* The und's wait, % of the base: the level (up to wait_knee_lv a lot, then a little), and what rod
 * tier t takes off on top (each tier less; Silver, Dec 23: the end game's und was too fast) */
static int wait_pct(void)
{
    int l = lv(S.fish_xp) - 1, k = imax(0, TUN.wait_knee_lv - 1);
    return imax(TUN.wait_floor_pct, 100 - TUN.wait_lvl_pct * imin(l, k) - TUN.wait_late_pct * imax(0, l - k));
}
static int rod_und_pct(int t) { return t == 1 ? TUN.rod_und1_pct : t == 2 ? TUN.rod_und2_pct : t == 3 ? TUN.rod_und3_pct : 0; }
static int rod_wait_pct(void) { int p = 100; for (int t = 1; t <= S.tier[UP_ROD]; t++) p -= rod_und_pct(t); return imax(0, p); }   /* the und's and the kirp's wait with your rod, % */
/* bite waits vary +-wait_jitter_pct (default 10: 90..110%) */
static int jitter_pct(void) { return 100 - TUN.wait_jitter_pct + rndn(2 * TUN.wait_jitter_pct + 1); }
/* down to burn_floor_pct fast, then slowly to nothing at burn_zero_lv */
static int burn_floor(void) { return iclamp((TUN.burn_zero_lv - lv(S.cook_xp) + 2) / 3, 0, TUN.burn_floor_pct); }
static int burn_pct(void) { return imax(burn_floor(), (TUN.burn_start_pct10 - (lv(S.cook_xp) - 1) * TUN.burn_lvl_pct10 + 5) / 10); }
static int chop_speed(int kind) { return imax(TUN.chop_floor_pct, 100 - TUN.chop_lvl_pct * (lv(S.wc_xp) - TREE[kind].req)); }   /* % of base time */
static int swing_pct(void) { return 100 + (S.hatchet ? TUN.hatchet_pct : 0) + TUN.axe_fast_pct * S.axe; }   /* how fast the axe swings: Kalev's hatchet, whichever look is on (Silver, Dec 24), and the axe forged in the smithy */
static int chop_secs(int kind) { return (TREE[kind].lo_ms + TREE[kind].hi_ms) / 2 * chop_speed(kind) / 1000 / swing_pct(); }
/* Swings (TUN.swing_ms each, Silver: faster than the old 1.2 s) until the next log. */
#define BASE_SWING_MS imax(200, TUN.swing_ms)
#define SWING_MS (BASE_SWING_MS * 100 / swing_pct())
/* The chop strip hits the tree at 800 of its 1200 ms; drawn this far ahead, the axe hits as
 * each swing counts (and the chop sound plays), also when tapping A makes it swing faster. */
#define CHOP_LEAD ((uint32_t)SWING_MS * 800 / 1200)
static int log_swings(int kind)
{
    const TreeInfo *t = &TREE[kind];
    int ms = (t->lo_ms + rndn(imax(1, t->hi_ms - t->lo_ms + 1))) / imax(1, TUN.tree_logs) * chop_speed(kind) / 100;
    return imax(1, (ms + BASE_SWING_MS / 2) / BASE_SWING_MS);
}
static int tree_logs(int kind) { (void)kind; return iclamp(TUN.tree_logs, 1, 100); }
static int sled_cap(void) { return iclamp(TUN.sled_base + TUN.sled_tier * S.tier[UP_SLED], 1, MAX_SLED); }
static int log_heat(int kind) { return TREE[kind].heat; }

static void banner(const char *skill, int level)
{
    SB b = sb(R.banner, sizeof R.banner);
    ss(&b, skill); ss(&b, " LEVEL "); si(&b, level); ss(&b, "!");
    R.banner_until = R.now + 4000;
    sfx(SFX_LEVEL, 4);
}
static void pop_xp(int xp)
{
    SB b = sb(R.pop, sizeof R.pop);
    ss(&b, "+"); si(&b, xp); ss(&b, " XP");
    R.pop_until = R.now + (uint32_t)imax(200, TUN.pop_ms);
}

/* ------------------------------------------------------------------ new game / save */
static void clock_sync(int64_t now_s);
static int hp_max(void);
static int hardcore(void);
static void new_winter(int64_t clock)
{
    if (S.tampered) {                  /* an edited save's records don't come along (Dec 29) */
        S.record = S.hard_record = 0; S.core_best = 0; S.respect = 0;
        for (int f = F_NONE + 1; f < NFISH; f++) { *ever_cm(f) = 0; *ever_g(f) = 0; }
    }
    int32_t rec = S.record;
    uint16_t tips = S.tips;
    uint32_t seed = S.rng ^ (uint32_t)clock ^ R.now;
    uint8_t look[4], lang = S.lang, notes = S.notes; uint16_t respect = S.respect, core_best = S.core_best;
    char name[5]; mcpy(name, S.name, sizeof name);
    uint16_t ecm[NFISH_V30], esc = S.ever_salmon_cm, ewc = S.ever_whitefish_cm, edc[2] = {S.ever_deep_cm[0], S.ever_deep_cm[1]}, ebc[2] = {S.ever_black_cm[0], S.ever_black_cm[1]}; uint32_t eg[NFISH_V30], esg = S.ever_salmon_g, ewg = S.ever_whitefish_g, edg[2] = {S.ever_deep_g[0], S.ever_deep_g[1]}, ebg[2] = {S.ever_black_g[0], S.ever_black_g[1]}; int32_t hard_rec = S.hard_record;
    mcpy(look, S.look, sizeof look); mcpy(ecm, S.ever_cm, sizeof ecm); mcpy(eg, S.ever_g, sizeof eg);
    mset(&S, 0, sizeof S);             /* Silver: a new winter is a new game (the wolf only takes what you carry) */
    mcpy(S.look, look, sizeof look); mcpy(S.name, name, sizeof name);   /* tampered is not kept: a new winter is a clean one (Silver, Dec 21; clearing storage did the same anyway) */
    S.lang = lang; S.notes = notes; S.respect = respect;
    mcpy(S.ever_cm, ecm, sizeof ecm); mcpy(S.ever_g, eg, sizeof eg); S.ever_salmon_cm = esc; S.ever_salmon_g = esg; S.ever_whitefish_cm = ewc; S.ever_whitefish_g = ewg; mcpy(S.ever_black_cm, ebc, sizeof ebc); mcpy(S.ever_black_g, ebg, sizeof ebg); mcpy(S.ever_deep_cm, edc, sizeof edc); mcpy(S.ever_deep_g, edg, sizeof edg); S.hard_record = hard_rec;
    S.mode = 2; S.hard_all = S.core = 1; S.core_best = core_best;   /* every new winter starts hardcore (Silver, Dec 30), whatever the last one was; the menu has the others */
    S.tips = tips;
    S.magic = SAVE_MAGIC; S.version = SAVE_VERSION; S.size = sizeof S;
    S.rng = seed ? seed : 1;
    S.wx_seed = seed * 2654435761u | 1;   /* this winter's weather (the radio forecasts it) */
    S.clock = clock;
    S.t = 480; S.born = 480; S.shut_at = 480; S.record = rec;
    S.t_ofs = 0; clock_sync(clock);       /* the clock on screen shows the real time (Silver) */
    R.winter_dead_sent = 0; R.winter_sent = -100000;   /* the new winter goes online at once */
    S.food = iclamp(TUN.start_food, 1, 100) * FOOD_ONE; S.energy = ENERGY_MAX; S.hp = (int8_t)hp_max(); S.stove = iclamp(TUN.start_stove_min, 0, STOVE_MAX);
    S.px = OFS + 430; S.face = -1; S.low = 1;
    S.npack = 2;
    S.pack[0].k = IT_PC; S.pack[0].made = 480;
    S.pack[1].k = IT_PC; S.pack[1].made = 480;
    S.box[TR_SPRUCE] = (uint16_t)imax(0, TUN.start_logs);
    S.water = WATER_FULL;                 /* the bucket at home starts full (my call) */
    S.heap = (uint16_t)TUN.worm_dig;      /* and so does the compost pile */
    for (int i = 0; i < NPLOTS; i++) S.plots[i].planted = S.t - TUN.potato_grow_min / 2 - i * 40;   /* wild, half grown */
#ifdef KALAMEES_TEST
    S.box[TR_SPRUCE] = S.box[TR_PINE] = S.box[TR_BIRCH] = S.box_maple = 20; S.bones = 40; S.water = 1;   /* headless tests only: one soup left */
    S.silver = 3;
    S.pack[2].k = IT_PR; S.pack[2].made = 480; S.pack[3].k = IT_KR; S.pack[3].made = 480;
    S.pack[4].k = IT_RR; S.pack[4].made = 480; S.pack[4].cm = 22; S.npack = 5;   /* + a raw roach (bait) */
    S.pack[3].cm = 64; S.pack[3].g[0] = 0xB8; S.pack[3].g[1] = 0x0B;   /* a 64 cm, 3 kg pike */
    S.fish_xp = 200;                                       /* fishing 5: river trout */
    S.potatoes = 20; S.worms = 2;
    if (!S.ever_g[F_PIKE]) { S.ever_cm[F_PIKE] = 64; S.ever_g[F_PIKE] = 3000; S.ever_cm[F_BREAM] = 41; S.ever_g[F_BREAM] = 1100; }   /* records for the wall picture */
#endif
    for (int i = 0; i < NTREES_ALL; i++) { tree(i)->kind = TREE_POS[i].kind; tree(i)->left = (int8_t)tree_logs(tree(i)->kind); }
    R.act = ACT_NONE; R.chop = -1; R.chop_to = 0; R.falling = -1; R.flop_kind = 0; R.land_jig = 0; R.esc = 0; R.bottle = 0; R.jig_x = 0; R.jig_bottle = 0; R.jig_dep = DEP_TOP; R.bait_open = 0; R.bait_k = 0; R.arr_state = 0; R.act_hole = -1; R.sitting = 0; R.walking = 0; R.auto_dir = 0; R.run = 0;
    R.show_pack = 0; R.away = 0; R.craft_open = 0; R.shop_open = 0; R.radio_open = 0; R.menu_open = 0; R.char_open = 0; R.nest_pop = 0; R.fang_at = 0; R.crystal = 0; R.banner_until = 0; R.pop_until = 0; R.catch_until = 0;
    R.pxf = S.px << 8;
    say("HARDCORE WINTER: ONE LIFE");
    R.dirty = 1;
}

/* Load and upgrade an older save. Fields added after it was written start at zero
 * and get their defaults here, one step per version. */
#define V6_START __builtin_offsetof(Save, best_perch_cm)
#define V7_START __builtin_offsetof(Save, look)
#define V8_START __builtin_offsetof(Save, rooms)
#define V9_START __builtin_offsetof(Save, trees_w)
#define V10_START __builtin_offsetof(Save, trees_w2)
#define V11_START __builtin_offsetof(Save, bonemeal)
#define V12_START __builtin_offsetof(Save, caught_trout)
#define V13_START __builtin_offsetof(Save, plots)
#define V14_START __builtin_offsetof(Save, lures)
#define V15_START __builtin_offsetof(Save, lang)
#define V16_START __builtin_offsetof(Save, caught_roach)
#define V17_START __builtin_offsetof(Save, energy)
#define V18_START __builtin_offsetof(Save, mode)
#define V20_START __builtin_offsetof(Save, cat_fed)
#define V21_START __builtin_offsetof(Save, still_until)
#define V22_START __builtin_offsetof(Save, arrows)
#define V23_START __builtin_offsetof(Save, bear_hits)
#define V24_START __builtin_offsetof(Save, box_maple)
#define V25_START __builtin_offsetof(Save, caught_ruff)
#define V26_START __builtin_offsetof(Save, radio)
#define V28_START __builtin_offsetof(Save, cellar60)
#define V29_START __builtin_offsetof(Save, sled_water)
#define V5_SIZE 592                     /* sizeof Save in version 5 (ended with rng + padding) */
_Static_assert(V6_START == 588, "v5 fields must not move");
_Static_assert(V7_START == 616, "v6 fields must not move");
_Static_assert(V8_START == 620, "v7 fields must not move");
_Static_assert(NPARTS <= 3, "Save.look holds 3 parts and the body");

static Stored stored(const Item *it, int age) { return (Stored){it->k, it->cm, {it->g[0], it->g[1]}, (uint16_t)iclamp(age, 0, 65535)}; }
/* The smoke sauna moved to the lower floor, between the altar and the worm room (Silver, Dec 28). Nobody loses a room: who had the smokehouse or a
 * sauna has it there, and the altar on the way to it; who had the worm room past it has the sauna too. S.sauna was the room itself until Dec 27: now it is a minute of heat. */
static void sauna_below(void)
{
    enum { OLD_SMOKE = 3 };                 /* its place in rooms */
    int had = S.rooms > OLD_SMOKE || S.sauna;
    if (S.rooms > OLD_SMOKE) S.rooms--;
    else if (S.rooms == OLD_SMOKE && S.dig_until) { S.dig_until = 0; had = 1; }   /* it was being dug, and is paid for */
    S.sroom = had || S.wroom == 1;
    if (S.sroom) S.altar = 1;
}
static void migrate(int from, const Item *old_pack)      /* old_pack: where v34 to v51 had the pack */
{
    if (from < 6) S.tips = 0xffff;          /* players from before the hints know the game */
    if (from < 8) S.rooms = 1;              /* they had a workbench: keep it as the workshop */
    if (from < 10) {                        /* western areas were added: everything moved east */
        int shift = from < 9 ? 1280 : 320, from_x = from < 9 ? 0 : 320;   /* v9: the bog stayed put */
        if (S.px >= from_x) S.px = (int16_t)(S.px + shift);
        for (int i = 0; i < S.nholes; i++) if (S.holes[i].x >= from_x) S.holes[i].x = (int16_t)(S.holes[i].x + shift);
        int first = from < 9 ? NTREES : NTREES + NTREES_W;
        for (int i = first; i < NTREES_ALL; i++) { tree(i)->kind = TREE_POS[i].kind; tree(i)->left = (int8_t)tree_logs(tree(i)->kind); }
        for (int i = NTREES; i < NTREES + 4; i++) tree(i)->kind = TR_BIRCH;   /* v9 bog pines are birches now */
    }
    if (from < 12) {                        /* the river went in at RIVER_X: east of it moved east */
        if (S.px >= 640) S.px = (int16_t)(S.px + RIVER_W);   /* where RIVER_X was then */
        for (int i = 0; i < S.nholes; i++) if (S.holes[i].x >= 640) S.holes[i].x = (int16_t)(S.holes[i].x + RIVER_W);
    }
    if (from < 17) S.energy = ENERGY_MAX;
    if (from < 19) { S.bones = (uint16_t)imin(9999, S.bones + S.bonemeal); S.bonemeal = 0; }   /* v19: one resource (Silver) */
    if (from < 13) for (int i = 0; i < NPLOTS; i++) S.plots[i].planted = S.t - TUN.potato_grow_min / 2 - i * 40;
    /* v21: the fish cellar comes before the woodshed now (Silver). Two rooms used to be the
     * workshop and the woodshed: give them the cellar too so the woodshed stays. */
    if (from < 21 && S.rooms == 2) S.rooms = 3;
    if (from < 22) S.tier[UP_BOW] = S.tier[UP_ARROWS] = 0;   /* these were the stove and lure tiers */
    if (from < 24)                          /* the maples went in */
        for (int i = NTREES_ALL - NTREES_M; i < NTREES_ALL; i++) { tree(i)->kind = TREE_POS[i].kind; tree(i)->left = (int8_t)tree_logs(tree(i)->kind); }
    if (from < 26) S.wx_seed = S.rng | 1;
    if (from < 28) mcpy(S.cellar60, S.cellar12, sizeof S.cellar12);   /* the fish moved to the 60-place cellar */
    if (from < 34) for (int i = 0; i < OLD_CELLAR; i++) S.cellar[i] = stored(&S.cellar60[i], S.cellar60[i].made);     /* and on to the upgradable one */
    if (from < 52) {                        /* the pack grew: into the place of the old cellar, which is empty now */
        mset(S.cellar60, 0, sizeof S.cellar60);
        if (from < 34) mcpy(S.pack, S.pack12, sizeof S.pack12); else mcpy(S.pack, old_pack, V51_PACK * sizeof(Item));
    }
    if (from < 34 && S.bucket) S.bucket = 1;
    if (from < 29) S.water = WATER_FULL;   /* the bucket at home, full */
    if (from < 31 && S.mode == 0) S.mode = 2;   /* v31, Silver: harsh is the default winter now; the old default (normal) moves to it once */
    if (from < 30) {                        /* records of every kind: the all-time ones there were, this winter's for the rest */
        static const uint8_t K[6] = {F_ROACH, F_BURBOT, F_RUFF, F_BREAM, F_ZANDER, F_GRAYLING};
        const uint16_t cm[6] = {S.best_roach_cm, S.best_burbot_cm, S.best_ruff_cm, S.best_bream_cm, S.best_zander_cm, S.best_grayling_cm};
        const uint32_t g[6] = {S.best_roach_g, S.best_burbot_g, S.best_ruff_g, S.best_bream_g, S.best_zander_g, S.best_grayling_g};
        for (int i = 0; i < 6; i++) { S.ever_cm[K[i]] = cm[i]; S.ever_g[K[i]] = g[i]; }
        S.ever_cm[F_PERCH] = S.rec_perch_cm; S.ever_g[F_PERCH] = S.rec_perch_g;
        S.ever_cm[F_PIKE] = S.rec_pike_cm; S.ever_g[F_PIKE] = S.rec_pike_g;
        S.ever_cm[F_TROUT] = S.rec_trout_cm; S.ever_g[F_TROUT] = S.rec_trout_g;
    }
    /* v35 (Silver, Dec 21): the woodshed comes before the fish cellar again. Two rooms were the
     * workshop and the cellar: give them the woodshed too so the cellar and its fish stay. */
    if (from < 35 && S.rooms == 2) S.rooms = 3;
    /* v36 (Silver, Dec 21): winters wrongly marked edited when unsigned saves stopped counting get one clean start */
    if (from < 36) S.tampered = 0;
    if (from < 27)                          /* the potato patch's two birches became pines in the mixed woods */
        for (int i = NTREES + 1; i <= NTREES + 2; i++) { tree(i)->kind = TREE_POS[i].kind; tree(i)->left = (int8_t)tree_logs(tree(i)->kind); }
    if (from < 40) {                        /* the bog grew: east of it moved east */
        if (S.px >= 216) S.px = (int16_t)(S.px + 160);
        for (int i = 0; i < S.nholes; i++) if (S.holes[i].x >= 216) S.holes[i].x = (int16_t)(S.holes[i].x + 160);
    }
    if (from < 56) {                        /* the open raba went in west of everything. Here, as what comes next asks where the black river is */
        S.px = (int16_t)(S.px + BOG_OLD);
        for (int i = 0; i < S.nholes; i++) S.holes[i].x = (int16_t)(S.holes[i].x + BOG_OLD);
        for (int i = 0; i < S.nlying; i++) S.lying[i].at = (uint16_t)((S.lying[i].at & ~LIE_X) | imin(LIE_X, (S.lying[i].at & LIE_X) + BOG_OLD));
    }
    if (from < 47) S.shut_at = S.t;
    if (from < 49) {                        /* the worms' bytes got wider; the pile held 5 */
        S.worms = S.worms8; S.wbed = S.wbed8; S.wgrow = S.wgrow8; S.wfed = S.wfed8;
        S.heap = (uint16_t)imax(0, 5 - S.worm_used);
        S.worms8 = S.wbed8 = S.wgrow8 = S.wfed8 = S.worm_used = 0;
    }
    if (from < 51)                          /* the ide moved to the lake: the one waiting at a hole in the black river is an eel now */
        for (int i = 0; i < S.nholes; i++) if (on_black(S.holes[i].x)) {
            if (S.holes[i].kfish == F_IDE) S.holes[i].kfish = F_EEL;
            if (S.holes[i].fish == F_IDE) S.holes[i].fish = F_EEL;
        }
    if (from < 55) sauna_below();
    S.version = SAVE_VERSION; S.size = sizeof S;
}

static void tent_ice(void);
static int net_every(void);
static int net_cap(void);
static int hooks_baited(void);
static void long_bites(void);
static void fish_cm_range(int f, int *lo, int *hi);
static const uint8_t BAITS[3] = {F_ROACH, F_RUFF, F_PERCH};      /* the small fish an und takes */
/* The silver kirp is gone (Silver, Dec 27: the silver lure is there instead): each star gives back the 3 silver it took. */
static void kirp_back(void) { S.silver = (uint8_t)imin(255, S.silver + 3 * imin(S.sil_kirp, 3)); S.sil_kirp = 0; }
/* A damaged save (Dec 29) may count more than its lists hold, or name a thing that is none. On the Game & Watch reading
 * past a list would be a crash at every start. save_counts() before migrate(), which goes through the lists, save_kinds() after it. */
static void save_counts(void)
{
    S.npack = (uint8_t)imin(S.npack, MAX_PACK); S.nsled = (uint8_t)imin(S.nsled, MAX_SLED); S.nholes = (uint8_t)imin(S.nholes, MAX_HOLES);
    S.ncellar = (uint8_t)imin(S.ncellar, MAX_CELLAR); S.nlying = (uint8_t)imin(S.nlying, NLYING);
    S.ndry = (uint8_t)imin(S.ndry, MAX_DRY); S.nsmoke = (uint8_t)imin(S.nsmoke, MAX_SMOKE);
}
static int tier_max(int u);
static void save_kinds(void)
{
    for (int i = 0; i < NTREES_ALL; i++) if (tree(i)->kind >= NTR) tree(i)->kind = TREE_POS[i].kind;
    for (int i = 0; i < S.nsled; i++) if (S.sled[i] >= NTR) S.sled[i] = TR_SPRUCE;
    for (int i = 0; i < S.nholes; i++) {
        Hole *h = &S.holes[i];
        if (h->fish > F_LONG) h->fish = F_NONE;
        if (h->bait >= F_NET) h->bait = F_NONE;
        if (h->kfish >= F_NET || h->kleg > NLEG) h->kfish = h->kleg = 0;
    }
    S.t = imax(0, S.t); S.px = (int16_t)iclamp(S.px, 0, WORLD_W - 1); S.rooms = (uint8_t)imin(S.rooms, NROOMS);
    for (int i = 0; i < NUP_SAVED; i++) S.tier[i] = (uint8_t)imin(S.tier[i], i == UP_SLED ? NSLED : tier_max(i));
    if (S.sm_now > 2 || (S.sm_now == 1 && !S.sm_iron) || (S.sm_now == 2 && !S.sm_sil)) S.sm_now = 0;
}
static int load_save(void)
{
    static Save tmp;
    mset(&tmp, 0, sizeof tmp);
    uint32_t n = plat_load(&tmp, sizeof tmp);
    if (n < 8 || tmp.magic != SAVE_MAGIC) return 0;
    if (tmp.version > SAVE_VERSION) { R.save_newer = 1; return 0; }   /* the platform doesn't save over it */
    if (tmp.version < SAVE_OLDEST || tmp.size != n || n > sizeof tmp) return 0;
    if (tmp.version == 5 && n != V5_SIZE) return 0;
    int from = tmp.version;
    mcpy(&S, &tmp, sizeof S);
    const uint32_t cel = __builtin_offsetof(Save, cellar), aq = __builtin_offsetof(Save, aqua), had = from < 43 ? V42_CELLAR : V52_CELLAR;
    const Item *old = (const Item *)(const void *)((const uint8_t *)&tmp + cel);
    if (from < 53) {                        /* the cellar got longer (v43, v53) and its fish smaller, what comes after it moved */
        mset((uint8_t *)&S + cel, 0, sizeof S - cel);
        for (uint32_t i = 0; i < had; i++) S.cellar[i] = stored(&old[i], old[i].made);
        mcpy(&S.aqua, &old[had + V51_PACK], sizeof S - aq);
    }
    if (from < 6) mset((uint8_t *)&S + V6_START, 0, sizeof S - V6_START);
    if (from < 7) mset((uint8_t *)&S + V7_START, 0, sizeof S - V7_START);
    if (from < 8) mset((uint8_t *)&S + V8_START, 0, sizeof S - V8_START);
    if (from < 9) mset((uint8_t *)&S + V9_START, 0, sizeof S - V9_START);
    if (from < 10) mset((uint8_t *)&S + V10_START, 0, sizeof S - V10_START);
    if (from < 11) mset((uint8_t *)&S + V11_START, 0, sizeof S - V11_START);
    if (from < 12) mset((uint8_t *)&S + V12_START, 0, sizeof S - V12_START);
    if (from < 13) mset((uint8_t *)&S + V13_START, 0, sizeof S - V13_START);
    if (from < 14) mset((uint8_t *)&S + V14_START, 0, sizeof S - V14_START);
    if (from < 15) mset((uint8_t *)&S + V15_START, 0, sizeof S - V15_START);
    if (from < 16) mset((uint8_t *)&S + V16_START, 0, sizeof S - V16_START);
    if (from < 17) mset((uint8_t *)&S + V17_START, 0, sizeof S - V17_START);
    if (from < 18) mset((uint8_t *)&S + V18_START, 0, sizeof S - V18_START);
    if (from < 20) mset((uint8_t *)&S + V20_START, 0, sizeof S - V20_START);
    if (from < 21) mset((uint8_t *)&S + V21_START, 0, sizeof S - V21_START);
    if (from < 22) mset((uint8_t *)&S + V22_START, 0, sizeof S - V22_START);
    if (from < 23) mset((uint8_t *)&S + V23_START, 0, sizeof S - V23_START);
    if (from < 24) mset((uint8_t *)&S + V24_START, 0, sizeof S - V24_START);
    if (from < 25) mset((uint8_t *)&S + V25_START, 0, sizeof S - V25_START);
    if (from < 26) mset((uint8_t *)&S + V26_START, 0, sizeof S - V26_START);
    if (from < 28) mset((uint8_t *)&S + V28_START, 0, sizeof S - V28_START);
    if (from < 29) mset((uint8_t *)&S + V29_START, 0, sizeof S - V29_START);
    save_counts();
    migrate(from, old + had);
    save_kinds();
    if (S.mode != 2) S.mode = 0;            /* the easy winter (1) is gone (Silver, Dec 30): it goes on as a normal one */
    if (!S.hard_all || S.second || S.core > CORE_WERE) S.core = 0;
    S.pad_trap = 0;
    kirp_back();
    S.net_min = (uint16_t)imin(S.net_min, 1 + net_every() * net_cap());   /* a full net from when it took longer has no more than it holds */
    if (from < 53) for (int k = 0, lo, hi; k < hooks_baited(); k++) { fish_cm_range(BAITS[(S.hooks >> 2 * k & 3) - 1], &lo, &hi); S.hook_cm[k] = (uint8_t)lo; }   /* how long the bait was is not known */
    long_bites();
    S.fat = (uint16_t)imin(S.fat, S.worms); S.heap_fat = (uint8_t)imin(S.heap_fat, S.heap); S.bed_fat = (uint8_t)imin(S.bed_fat, S.wbed + S.wgrow);
    tent_ice();
    if (!S.under && S.px > walk_end()) S.px = (int16_t)walk_end();   /* left in the darkest forest when everybody still had a lamp */
    return 1;
}

static void save_now(void)
{
    S.px = (int16_t)(R.pxf >> 8);
    plat_save(&S, sizeof S);
    R.dirty = 0;
    R.last_save = R.now;
}

static void winter_away(void);
static void arrow_drop(void);
void game_suspend(void) { arrow_drop(); save_now(); winter_away(); }
int game_lang(void) { return S.lang; }
void game_set_lang(int et) { S.lang = et != 0; R.msg[0] = 0; R.dirty = 1; }

SMALL_CODE
/* ------------------------------------------------------------------ simulation */
typedef struct { int flags, lost, spoiled, went_out, cat, ate, logs, mice, smelted; } SimOut;

/* The hardcore winter (Silver, Dec 30): harsh with one life, and food, energy and logs at core_pct. The wolf, the
 * bear and the werewolf end it, and the same winter goes on as a normal one (core_ends). Every winter starts so; after another one it can be picked again in the first CORE_PICK_MIN minutes. */
#define CORE_PICK_MIN 60
static int hardcore(void) { return S.core && S.mode == 2 && S.hard_all && !S.second; }
/* This winter is over: starved, a hardcore one lost (core_ends), or ended in the menu. */
static void winter_over(void)
{
    int life = S.t - S.born;
    S.dead = 1;
    S.record = imax(S.record, life);
    if (S.hard_all) S.hard_record = imax(S.hard_record, life);
    if (hardcore()) S.core_best = (uint16_t)iclamp(life / 60, S.core_best, 65535);
}
/* Hearts you can have: the harsh winter (Silver, Dec 20) gives only 3 */
static int hp_max(void) { return S.mode == 2 ? iclamp(TUN.hard_hearts, 1, 5) : 5; }
static int wood_pct(int t);   /* the weather (Silver, Dec 20): stove burn % at clock time t, energy drain outside % now */
static int out_pct(void);
/* Silver: one number, the COLD of the winter (normal_pct / hard_pct / core_pct), wears on everything:
 * food, energy and the stove's logs */
static int mode_pct(void);
static int gt(void);
/* Silver (Dec 22): the winter gets harder every day, the 3rd and 4th week are the hardest, then it
 * eases towards spring. cold_pm: 0 up to cold_from, 1000 at the peak, spring_cold_pct of that from
 * spring_day on. Food and stove logs go up to
 * day_cold_pct % faster than on day 1 and the temperature sinks along (wx_temp). Energy keeps to
 * the mode and the weather. From the clock: nothing saved. */
__attribute__((noinline)) static int cold_pm(int day)
{
    int a = imax(2, TUN.peak_day), b = imax(a, TUN.peak_end_day), c = imax(b + 1, TUN.spring_day);
    int from = iclamp(TUN.cold_from, 1, a - 1), left = iclamp(TUN.spring_cold_pct, 0, 100) * 10;
    if (day < a) return (1000 * imax(0, day - from) + a - from - 1) / (a - from);   /* the first days are hard enough without it; rounded up, so the steps come out even */
    return day <= b ? 1000 : left + (1000 - left) * imax(0, c - day) / (c - b);
}
__attribute__((noinline)) static int day_pct(int day) { return 100 + TUN.day_cold_pct * cold_pm(day) / 1000; }
static int day_now(void) { return gt() / DAY + 1; }
__attribute__((noinline)) static int stove_pct_at(int t) { return imax(10, wood_pct(t) * mode_pct() / 100 * TUN.wood_burn_pct / 100 * day_pct(t / DAY + 1) / 100); }   /* t like gt(), later is fine: the weather is known ahead */
static int stove_pct(void) { return stove_pct_at(gt()); }
/* The home stove with the smithy's plate (Dec 30): its logs burn plate_pct % longer. */
static int home_pct(int pct) { return S.plate ? imax(1, pct * 100 / (100 + imax(0, TUN.plate_pct))) : pct; }
static int burn_time(int heat) { return heat * 100 / stove_pct(); }   /* real minutes this much heat lasts in the weather of now */
static int log_time(int heat) { return heat * 100 / (S.under ? home_pct(stove_pct()) : stove_pct()); }   /* the same for a log going into the stove at home or the tent's */
/* The winter you chose (S.mode: 0 normal, 2 harsh; 1 was the easy winter until Dec 30, load_save makes it normal): food, energy and logs go at this %. */
static int mode_pct(void) { return hardcore() ? TUN.core_pct : S.mode == 2 ? TUN.hard_pct : TUN.normal_pct; }

/* Food units eaten per game minute: more when the stove is cold, less asleep in bed. */
static int food_rate(void)
{
    int r = S.stove > 0 ? DRAIN_WARM : DRAIN_COLD;
    if (!S.under) r = r * TUN.outside_pct / 100;    /* Silver: out in the cold you get hungry 2x faster */
    r = r * mode_pct() / 100 * TUN.hunger_pct / 100 * day_pct(day_now()) / 100;
    return S.asleep ? r * (S.bed_fur ? TUN.fur_sleep_pct : TUN.sleep_pct) / 100 : r;   /* the wolf fur keeps you warmer */
}

/* Resting: in bed, or on the bench by the lit stove (while the game is off at home you count as
 * sitting there). Energy and hearts come back only then. */
static int resting(void)
{
    return S.asleep || (R.act == ACT_SAUNA && S.sauna) || (S.under && (R.sitting || (R.catching && S.px < DARK_X)) && S.stove > 0);
}
/* In the ice fishing tent (Silver, Dec 23), and with its stove lit. */
static int in_tent(int x) { return S.tent && !S.under && iabs(x - TENT_X) <= TENT_HALF; }
static int tent_warm(void) { return S.tent_heat > 0 && in_tent(S.px); }
/* Energy lost per game minute (negative) while you don't rest: fastest outside, none in the warm tent. */
static int energy_rate(void)
{
    if (tent_warm()) return 0;
    if (!S.under) return -(ENERGY_MAX / imax(1, TUN.energy_out_min) * mode_pct() / 100 * out_pct() / 100 * (river_good(RG_SOCKS) ? RSHOP[RG_SOCKS].pct : 100) / 100 * (S.mittens ? 100 - TUN.mittens_pct : 100) / 100);
    return -(ENERGY_MAX / imax(1, TUN.energy_in_min) * mode_pct() / 100);
}
/* Silver: energy only comes back sitting on the bench by the lit stove (while the game is off at home you count
 * as sitting there), in bed or in the smoke sauna. How fast is a multiple of one plain pace (Silver, Dec 27: the
 * stove 2x, the bed 5x, the sauna 10x), which is quick up to rest_fast_to and slow above it (Silver, Dec 24). */
static void rest_energy(int secs)
{
    int cut = iclamp(TUN.rest_fast_to, 0, 100) * ENERGY_ONE;
    int x = imax(1, R.act == ACT_SAUNA ? TUN.rest_x_sauna : !S.asleep ? TUN.rest_x_stove : S.bed_fur ? TUN.rest_x_fur : TUN.rest_x_bed);
    if (S.energy < cut) {
        int a = imax(1, cut * x / (imax(1, TUN.rest_fast_min) * 60)), n = imin(secs, (cut - S.energy + a - 1) / a);
        S.energy = imin(cut, S.energy + n * a);
        secs -= n;
    }
    S.energy = imin(ENERGY_MAX, S.energy + secs * (ENERGY_MAX * x / (imax(1, TUN.rest_slow_min) * 60)));
}
/* While you play, rest counts by the second, so the bar climbs smoothly and sitting down just before
 * the minute turns gives nothing extra. sim_minute() does it for the time away. */
#define SAUNA_MS 4800                 /* he sits there at least this long */
static void rest_update(void)
{
    if (R.act == ACT_SAUNA && !S.sauna) R.phase_ms = 0;      /* it has cooled */
    if (S.dead || !resting()) { R.rest_at = 0; return; }
    if (R.rest_at && R.now_s > R.rest_at) rest_energy((int)imin(2 * SEC_PER_MIN, (int32_t)(R.now_s - R.rest_at)));
    R.rest_at = R.now_s;
    if (R.act == ACT_SAUNA && S.energy >= ENERGY_MAX && R.now - R.act_start >= SAUNA_MS) R.phase_ms = 0;   /* rested: he gets up */
}
/* Tired: below energy_tired points you walk slower, down to half speed at 0. */
static int tired_pct(void)
{
    int e = S.energy / ENERGY_ONE, t = imax(1, TUN.energy_tired);
    return e >= t ? 100 : 50 + e * 50 / t;
}

#ifdef KALAMEES_DEV
static void dev_sample(void);
#endif
static void remove_item(int i);
static int cat_pick(const Item *arr, int n);
static int stored_food(int k, int cm);
static int home_food(int k, int cm) { return stored_food(k, cm) / 100 * TUN.home_eat_pct; }   /* eaten by himself it fills less than by hand (Silver, Dec 26) */
static void got_bones(int k, int bn);
/* Staying home (Silver: idle must use up the stores, as FOOD STOCK / WOOD STOCK promise): when the
 * stove is about to go out a log from the box goes in, and when the food bar is empty you eat the
 * next fish from the pack, then the cellar: cooked first (it goes bad), then smoked, baked
 * potatoes, raw ones last (cooked on the spot, worth the same). A fish eaten so fills only home_eat_pct (home_food). Also while the game is off. The fish
 * on the lines over the stove and in the smoke sauna count too, after the cellar's of the same sort. */
static int eat_class(int k) { return is_cooked(k) || k == IT_B ? 0 : is_smoked(k) || is_dried(k) ? 1 : is_raw(k) ? 3 : 9; }
/* The cellar's fish as Items, for what looks through them beside the pack's; made is still the age. */
static Item cellar_item(int i) { const Stored *c = &S.cellar[i]; return (Item){c->k, c->cm, {c->g[0], c->g[1]}, c->made}; }
static const Item *cellar_items(void) { static Item c[MAX_CELLAR]; for (int i = 0; i < S.ncellar; i++) c[i] = cellar_item(i); return c; }
static void cellar_remove(int i) { for (int j = i; j < S.ncellar - 1; j++) S.cellar[j] = S.cellar[j + 1]; S.ncellar--; }
static void cellar_add(const Item *it, int age) { S.cellar[S.ncellar++] = stored(it, age); }
static int home_eat_pick(const Item *arr, int n)
{
    int best = -1, bc = 9;
    for (int i = 0; i < n; i++) {
        int c = eat_class(arr[i].k);
        if (c < bc) bc = c, best = i;
    }
    return best;
}
/* What staying home eats next: 0 nothing, 1 a baked potato, 2 pack[*at], 3 cellar[*at], 4 dry[*at], 5 smoke[*at]. */
static int eat_choose(const Item *p, int np, const Item *c, int nc, const Item *d, int nd, const Item *m, int nm, int baked, int *at)
{
    const Item *a[4] = {p, c, d, m};
    const int n[4] = {np, nc, nd, nm};
    int best = 9, from = 0;
    for (int s = 0; s < 4; s++) {
        int i = home_eat_pick(a[s], n[s]), k = i >= 0 ? eat_class(a[s][i].k) : 9;
        if (k < best) { best = k; from = 2 + s; *at = i; }
    }
    return baked && best >= 2 ? 1 : from;                    /* baked potatoes before raw fish */
}
static void hung_remove(Item *a, uint8_t *n, int i) { for (int j = i; j < *n - 1; j++) a[j] = a[j + 1]; (*n)--; }   /* a: S.dry or S.smoke */
static void home_upkeep(SimOut *o)
{
    if (!S.under || S.px >= DARK_X) return;      /* at home, not down in the cave */
    if (S.stove <= stove_pct() / 100 + 1 && box_total() > 0) {   /* before the next minute burns it out: no heat lost */
        int k = auto_kind();
        (*box_of(k))--;
        S.stove = imin(STOVE_MAX, S.stove + log_heat(k));
        o->logs++;
    }
    if (S.food > 0) return;
    int at = 0, e = eat_choose(S.pack, S.npack, cellar_items(), S.ncellar, S.dry, S.ndry, S.smoke, S.nsmoke, S.baked, &at), k = 0, cm = 0;
    if (e == 1) {
        S.baked--; S.food = imin(FOOD_MAX, S.food + FOOD_POTATO); o->ate++;
        return;
    }
    if (e == 2) { k = S.pack[at].k; cm = S.pack[at].cm; remove_item(at); }
    else if (e == 3) { k = S.cellar[at].k; cm = S.cellar[at].cm; cellar_remove(at); }
    else if (e == 4) { k = S.dry[at].k; cm = S.dry[at].cm; hung_remove(S.dry, &S.ndry, at); }
    else if (e == 5) { k = S.smoke[at].k; cm = S.smoke[at].cm; hung_remove(S.smoke, &S.nsmoke, at); }
    if (!k) return;
    S.food = imin(FOOD_MAX, S.food + home_food(k, cm));
    S.energy = imin(ENERGY_MAX, S.energy + TUN.energy_eat * ENERGY_ONE);
    got_bones(k, 1);   /* Silver (Dec 23): eating by itself gives 1 bone, whatever the fish, and it says so */
    o->ate++;
}
/* Heat a fire uses up this minute: cold weather burns faster (Silver), w % of a minute (stove_pct), no fraction kept. */
static int burn_min(int w)
{
    int m = (int)(S.t % 100);
    return w / 100 + ((m + 1) * (w % 100) / 100 - m * (w % 100) / 100);
}
/* The fish on the lines over the stove (Silver, Dec 24: "drying at the stove, lines that go over it, for an hour,
 * max 12"): UP at the stove hangs the raw ones and takes the dry ones down (dry_up). */
static int hung_minute(Item *a, int n, int smoke)   /* a minute over the fire; 1: the last of them is done now */
{
    int raw = 0, done = 0;
    for (int i = 0; i < n; i++) {
        Item *it = &a[i];
        if (!is_raw(it->k)) continue;
        if (--it->made > 0) { raw++; continue; }
        it->k = (uint8_t)(smoke ? SMOKED_OF[item_fish(it->k)] : dried_of(item_fish(it->k))); it->made = S.t;
        done++;
    }
    return done && !raw;
}
/* The net (Dec 25) fishes by itself, also while the game is closed: one fish every net_every() minutes until it
 * holds net_cap(). What kind it was is drawn when you lift it. */
static int net_every(void) { return iclamp(TUN.net_every_min, 1, 1440); }
static int net_cap(void) { return iclamp(TUN.net_hold, 1, 40); }
/* The longline (Silver, Dec 27: a line with more hooks than an und between two holes, better than an und, the net better still) fishes the
 * same way, one fish every long_every() minutes, but each takes the bait off its hook: it stops when all baited hooks have one. In all else it is
 * an und (Silver, the same day): it goes wherever one does, and the fish is drawn as it bites (long_bite), S.on_hook. */
static int long_every(void) { return iclamp(TUN.long_every_min, 1, 1440); }
static int long_hooks(void) { return iclamp(TUN.long_hooks, 1, 8); }
__attribute__((noinline)) static int hooks_baited(void) { int n = 0; while (n < 8 && S.hooks >> 2 * n & 3) n++; return n; }   /* those with a fish on count too */
static int long_fish(void) { return S.long_min ? imin(hooks_baited(), (S.long_min - 1) / long_every()) : 0; }
/* The net or the longline (g: F_NET, F_LONG) hangs between two holes at most net_span apart, an und in each (Dec 25). The holes
 * with an end in them: how many, the west one in a, the east one in b. */
__attribute__((noinline)) static int gear_ends(int g, int *a, int *b)
{
    *a = *b = -1;
    for (int i = 0; i < S.nholes; i++) if (S.holes[i].fish == g) { if (*a < 0) *a = i; else *b = i; }
    if (*b >= 0 && S.holes[*b].x < S.holes[*a].x) { int t = *a; *a = *b; *b = t; }
    return (*a >= 0) + (*b >= 0);
}
static int gear_out(int g) { int a, b; return gear_ends(g, &a, &b) == 2; }
__attribute__((noinline)) static void gear_free(int g)                    /* both ends come out; it is with you again, empty */
{
    for (int i = 0; i < S.nholes; i++) if (S.holes[i].fish == g) S.holes[i].fish = F_NONE;
    if (g == F_NET) S.net_min = S.net_min > 0;
    else { S.long_min = S.long_min > 0; S.hooks = 0; mset(S.hook_cm, 0, sizeof S.hook_cm); mset(S.on_hook, 0, sizeof S.on_hook); }
}
static int long_x(void) { int a, b; return gear_ends(F_LONG, &a, &b) ? S.holes[a].x : 0; }   /* where it is, by its first end */
static int long_bite(int k);
/* Every hook that should have a fish has one: also those from before v53, and when tune.h's times change. */
static void long_bites(void) { for (int k = 0; k < long_fish(); k++) if (!S.on_hook[k]) S.on_hook[k] = (uint8_t)long_bite(k); }
static int net_fish(void) { return S.net_min ? imin(net_cap(), (S.net_min - 1) / net_every()) : 0; }
__attribute__((noinline)) static int gear_fish(int g) { return g == F_NET ? net_fish() : long_fish(); }
#define WORMS_MAX 999                       /* carried, as potatoes (Silver, Dec 26); the pile and the bed hold any number */
static void worms_add(int n, int fat)      /* n more to carry, so many of them fat ones */
{
    S.worms = (uint16_t)imin(WORMS_MAX, S.worms + n); S.fat = (uint16_t)imin(S.worms, S.fat + fat);
}
static int bed_fat(void) { return imin(S.bed_fat, S.wbed); }   /* the grown fat ones in the bed: they grow first */
static void worm_used(void)                /* the kirp's worm is gone */
{
    if (!S.worms) return;
    S.worms--;
    if (R.jig_worm == 2 && S.fat) S.fat--;
    S.fat = (uint16_t)imin(S.fat, S.worms);
}
/* The smithy's furnace (Dec 30): a piece at a time, the silver first, also with the game off. Its logs are paid when it is loaded (smelt_a). */
static int smelt_need(int now) { return imax(1, now == 2 ? TUN.smelt_sil_min : TUN.smelt_min); }
static int smelt_on(void) { return S.sm_iron || S.sm_sil; }
static int smelt_wait(void) { return smelt_on() ? imax(1, S.sm_iron * smelt_need(1) + S.sm_sil * smelt_need(2) - S.sm_min) : 0; }   /* minutes till all of it is done */
static void smelt_minute(SimOut *o)
{
    if (!smelt_on()) return;
    if (!S.sm_now) { S.sm_now = S.sm_sil ? 2 : 1; S.sm_min = 0; }
    if (++S.sm_min < smelt_need(S.sm_now)) return;
    if (S.sm_now == 2) { S.sm_sil--; S.got_sil = (uint8_t)imin(255, S.got_sil + 1); } else { S.sm_iron--; S.got_iron = (uint8_t)imin(255, S.got_iron + 1); }
    S.sm_now = 0; S.sm_min = 0; o->smelted++;
    if (!smelt_on()) say("THE SMELTING IS DONE");
}
static void sim_minute(SimOut *o)
{
    S.t++;
    if (S.mode == 2 && !R.core_held) R.soft_min = 0;
    else if ((S.hard_all || R.core_held) && ++R.soft_min > 1) { R.core_held = 0; if (S.mode != 2) S.hard_all = 0; }   /* an easier winter with the menu left open; the minute may turn just as you step past */
    if (S.were == 2 && S.were_rest < 255 && S.t % WERE_REST_MIN == 0) S.were_rest++;
    if (!S.under) S.shut_at = S.t;
    if (gt() % DAY == 0 && TUN.day_cold_pct > 0) {             /* midnight: a colder day (Silver) */
        int d = day_now();
        if (d == TUN.peak_day) say("THE HARDEST WEEKS OF THE WINTER BEGIN");
        else if (d == TUN.peak_end_day + 1) say("THE WORST COLD IS OVER");
        else if (d < TUN.peak_day && day_pct(d) > 100) { SB b = sb(R.msg, sizeof R.msg); ss(&b, "DAY "); si(&b, d); ss(&b, ": COLD +"); si(&b, day_pct(d) - 100); ss(&b, "%"); }
    }
    home_upkeep(o);
    if (S.stove > 0) {
        S.stove = imax(0, S.stove - burn_min(home_pct(stove_pct())));
        if (S.stove == 0) o->went_out = 1;
        if (hung_minute(S.dry, S.ndry, 0)) say("THE FISH OVER THE STOVE IS DRY");   /* only over a fire */
    }
    if (hung_minute(S.smoke, S.nsmoke, 1)) say("THE SMOKED FISH IS READY");   /* its log is paid: no fire to keep */
    int fed = S.food > 0;
    S.food -= food_rate();
    if (S.food <= 0) home_upkeep(o);
    if (fed && S.food <= 0) say("NO FOOD: A HEART IS EMPTYING");
    int e0 = S.energy;
    if (!resting()) S.energy = iclamp(S.energy + energy_rate(), 0, ENERGY_MAX);
    else if (R.catching || !R.rest_at) rest_energy(SEC_PER_MIN);   /* else rest_update() counts it */
    if (e0 >= TUN.energy_tired * ENERGY_ONE && S.energy < TUN.energy_tired * ENERGY_ONE) say("TIRED: SIT BY THE STOVE OR SLEEP");
    if (S.sauna) S.sauna--;          /* it cools whether you are in it or not */
    if (S.tent_heat) {               /* burns on whether you are in the tent or not */
        S.tent_heat = (uint8_t)imax(0, S.tent_heat - burn_min(stove_pct()));
        if (!S.tent_heat && in_tent(S.px)) { say("THE TENT STOVE WENT OUT"); SFX(SFX_BAD); }
    }
    if (S.net_min && S.net_min <= net_every() * net_cap() && gear_out(F_NET)) S.net_min++;
    if (S.long_min && S.long_min <= long_every() * hooks_baited() && gear_out(F_LONG)) {
        int n = long_fish();
        S.long_min++; long_bites();
        if (!n && long_fish()) o->flags++;       /* its flag goes up with the first one, as an und's */
    }
    if (S.willow_wait) S.willow_wait--;
    for (int i = 0; i < NIRON; i++) if (S.iron_wait[i]) S.iron_wait[i]--;
    smelt_minute(o);
    if (S.thermos > 1 && --S.thermos == 1) say("THE THERMOS IS FULL AGAIN");
    if (S.cat_home && S.t - S.cat_ate >= TUN.cat_meal_min) {   /* the cat eats a fish a day: cellar first */
        S.cat_ate = S.t;
        int i = cat_pick(cellar_items(), S.ncellar), k = 0;
        if (i >= 0) { k = S.cellar[i].k; cellar_remove(i); }
        else if ((i = cat_pick(S.pack, S.npack)) >= 0) { k = S.pack[i].k; remove_item(i); }
        if (k) { S.cat_missed = 0; SB b = sb(R.msg, sizeof R.msg); ss(&b, "THE CAT ATE A "); ss(&b, FISH_NAME[item_fish(k)]); }
        else if (++S.cat_missed >= TUN.cat_leave_days) { S.cat_home = 0; S.cat_fed = 0; S.cat_missed = 0; say("NO FISH: THE CAT WENT BACK TO THE WOODS"); }
        else say("THE CAT IS HUNGRY");
        o->cat++;
    }
    /* Silver (Dec 20): no cat at home, the cellar has mice: a fish goes every couple of hours
     * (the small ones first, like the cat). Counted on the clock, so the save needs nothing new. */
    if (!S.cat_home && TUN.mice_min > 0 && S.rooms > RM_CELLAR && S.ncellar && S.t % TUN.mice_min == 0) {
        int i = cat_pick(cellar_items(), S.ncellar);
        if (i < 0) i = S.ncellar - 1;
        int k = S.cellar[i].k;
        cellar_remove(i);
        SB b = sb(R.msg, sizeof R.msg); ss(&b, "CELLAR MICE ATE A "); ss(&b, FISH_NAME[item_fish(k)]);
        o->mice++;
    }
    if (S.wgrow && ++S.wgrow_min >= TUN.wroom_min) {   /* the worm bed: one after another, wroom_min each (Silver, Dec 26) */
        S.wgrow_min = 0; S.wgrow--;
        S.wbed = (uint16_t)imin(65535, S.wbed + 1);
    }
    if (S.food <= 0) {
        S.food = 0; S.regen_acc = 0;
        if (++S.starve_acc >= TUN.starve_heart_min) { S.hp--; S.starve_acc = 0; }
    } else {
        /* the heart that was emptying fills again as slowly, not at once: a perch every 12 h kept all the hearts (Dec 25) */
        S.starve_acc = (int16_t)imax(0, S.starve_acc - TUN.starve_back);
        /* Silver (Dec 19): a heart comes back every 2 h resting (bed or by the stove), not starving */
        if (S.hp >= hp_max()) S.regen_acc = 0;
        else if (!S.starve_acc && resting() && ++S.regen_acc >= TUN.heart_regen_min) { S.hp++; S.regen_acc = 0; }
    }
    int n = 0;
    for (int i = 0; i < S.nholes; i++) {
        Hole *h = &S.holes[i];
        if (h->fish) {
            if (!h->flag && S.clock >= h->ready_s) { h->flag = 1; o->flags++; }
            if (h->flag && S.clock >= h->ready_s + TUN.escape_s) { h->fish = F_NONE; h->flag = 0; o->lost++; }
        }
        if (h->fish || hole_resting(h) || S.t < h->made + TUN.hole_life_min) { if (R.act_hole == i) R.act_hole = n; S.holes[n++] = *h; }   /* holes freeze over after a day, one with a line in it once that is out, a resting one once its rest ends */
        else if (R.act_hole == i) R.act_hole = -1;
    }
    S.nholes = (uint8_t)n;
    for (int i = 0; i < NTREES_ALL; i++) {
        if (tree(i)->nest) tree(i)->nest--;
        if (tree(i)->left <= 0 && S.t >= tree(i)->back) tree(i)->left = (int8_t)tree_logs(tree(i)->kind);
    }
    n = 0;
    for (int i = 0; i < S.npack; i++) {
        Item *it = &S.pack[i];
        if (is_cooked(it->k) && S.t >= it->made + TUN.spoil_min) { o->spoiled++; continue; }
        S.pack[n++] = *it;
    }
    S.npack = (uint8_t)n;
    if (S.hp <= 0) {
        winter_over();
    }
#ifdef KALAMEES_DEV
    dev_sample();
#endif
}

/* Silver (Dec 18): the clock on screen is the device's real local time. S.t keeps counting
 * game minutes from 480 as before (one per real minute); gt() adds t_ofs, which follows the
 * real clock (a new winter, an old save, a daylight-saving change) without moving any timer. */
static int gt(void) { return S.t + S.t_ofs; }
static void clock_sync(int64_t now_s)
{
    int64_t loc = now_s + plat_utc_offset();
    int want = (int)(((loc / 60) % DAY + DAY) % DAY), have = ((gt() % DAY) + DAY) % DAY;
    int d = want - have;
    if (d > DAY / 2) d -= DAY;
    if (d <= -DAY / 2) d += DAY;
    if (gt() + d < 0) d += DAY;
    S.t_ofs += d;
}
static void catch_up(int64_t now_s)
{
    if (S.dead) { S.clock = now_s; return; }
    int64_t gap = now_s - S.clock;
    if (gap < -SEC_PER_MIN) {         /* the clock was set back: the lines wait as long as they would have */
        for (int i = 0; i < S.nholes; i++) if (S.holes[i].fish && S.holes[i].fish < F_NET) S.holes[i].ready_s += gap;
        S.clock = now_s; R.dirty = 1;
    }
    if (gap < SEC_PER_MIN) return;
    int32_t mins = (int32_t)(gap / SEC_PER_MIN);
    if (mins > MAX_CATCHUP) mins = MAX_CATCHUP;
    int f0 = S.food, h0 = S.hp, st0 = S.stove;
    SimOut o = {0, 0, 0, 0, 0, 0, 0, 0, 0};
    int32_t i;
    R.catching = mins > 1;            /* the game was off: at home you rested by the stove */
    for (i = 0; i < mins && !S.dead; i++) { S.clock += SEC_PER_MIN; sim_minute(&o); }
    if (R.catching && R.rest_at) R.rest_at = now_s;   /* those minutes are counted */
    R.catching = 0;
    if (S.dead) S.clock = now_s;
    R.dirty = 1;
    if (mins >= 120 && !S.dead) {
        R.away = 1; R.away_min = mins;
        R.a_food0 = f0; R.a_food1 = S.food; R.a_hp0 = h0; R.a_hp1 = S.hp;
        R.a_flags = o.flags; R.a_lost = o.lost; R.a_spoiled = o.spoiled; R.a_ate = o.ate; R.a_logs = o.logs; R.a_mice = o.mice; R.a_smelted = o.smelted; R.a_stove0 = st0; R.a_stove1 = S.stove;
        R.show_pack = 0; R.info = 0; R.nest_pop = 0; R.chop = -1; R.chop_to = 0; R.act = ACT_NONE; R.flop_kind = 0; R.bottle = 0; R.jig_x = 0;
        R.msg[0] = 0;
        return;
    }
    if (o.flags) { say("FLAG UP!"); sfx(SFX_FLAG, 5); }
    if (o.lost) say("A FISH GOT AWAY");
    if (o.spoiled) say("FOOD WENT BAD");
    if (o.went_out) { say("THE STOVE WENT OUT"); sfx(SFX_BAD, 2); }
    if (S.dead) { R.chop = -1; R.chop_to = 0; R.act = ACT_NONE; R.msg[0] = 0; sfx(SFX_BAD, 2); }
}

/* The intro (Silver: a short intro or tutorial): a few pages of text from the GAME menu (HOW TO PLAY).
 * A first start opens the menu instead (Silver, Dec 24). Each page has a small moving picture made of
 * the game's own sprites (intro_scene; Silver, Dec 24: make it more fun). A line fits 34 letters. */
static const char *const INTRO[][6] = {
    {"KALAMEES", "YOU HAVE A HOLE IN THE GROUND", "AND A HOLE IN THE ICE.", "WHAT MORE DOES ONE NEED?", "STAY WARM. STAY FED.", "STAY AWAY FROM THE BEAR."},
    {"KEEP WARM", "THE WOODS ARE WEST {<}.", "{A} AT A TREE: CHOP. TAP TAP TAP", "AND THE CHIPS REALLY FLY.", "{↓} AT THE HATCH TAKES YOU HOME.", "{↓} FEEDS THE STOVE. GREEDY THING."},
    {"KEEP FED", "THE LAKE IS EAST {>}. {A} DRILLS.", "{↓} JIGS UP SOMETHING SMALL.", "{↑} SETS A LINE. SMALL FISH ON,", "BIG FISH OFF. THAT'S THE IDEA.", "RED FLAG UP? RUN!"},
    {"DINNER", "{A} AT THE STOVE COOKS THE LOT.", "YOU WILL BURN SOME. WE ALL DO.", "{TIME} OPENS THE PACK, {A} EATS.", "KEEP THE BONES: THEY BUY GEAR.", "YES, SOMEBODY IS WATCHING."},
    {"THE LOCALS", "CAT: 3 FISH AND IT MOVES IN.", "NEIGHBOUR: GIVES FISHING TASKS.", "WOLF: 3 ARROWS. HOLD {B}, LET GO.", "BEAR: MAPLE BOW, IRON TIPS.", "NO MAPLE BOW? BRING FAST LEGS."},
    {"BUTTONS", "{< >} WALK. 2 TAPS: GO, 3: RUN", "{A} DO IT. HOLD OR TAP: FASTER", "{↑ ↓} LINES, JIG, LADDERS", "{B} STOP, BOW, WHAT ROOM IS THIS?", "{TIME} PACK   {GAME} MENU"},
    {"TIME RUNS", "THE WINTER HAS NO PAUSE BUTTON.", "GAME OFF? FISH STILL BITE,", "LOGS BURN, YOUR STOMACH GROWLS.", "LEAVE YOUR ANGLER AT HOME", "AND LOOK IN NOW AND THEN."},
};
#define NINTRO ((int)(sizeof INTRO / sizeof INTRO[0]))
/* Room info (Silver, Dec 22): B in the bunker says in a few words what the room you stand in is for;
 * at a dig face, the room to come. The first rows are in ROOM order. */
enum { RT_RADIO = NROOMS, RT_CLOTHES, RT_AQUA, RT_ALTAR, RT_SAUNA, RT_WORMS, RT_SMITH, RT_STOVE, RT_BED, RT_HOME, NRT };
static const char *const ROOM_TEXT[NRT][4] = {
    {"WORKSHOP", "MAKE AND UPGRADE YOUR GEAR:", "ROD, SLED, BOW, BUCKET, SKIS.", "IT TAKES LOGS AND BONES."},
    {"WOODSHED", "HOLDS 60 LOGS INSTEAD OF 30.", "THE STOVE'S LOGS COME FROM HERE.", "THE WORKSHOP CAN MAKE IT BIGGER."},
    {"FISH CELLAR", "60 COOKED FISH FIT, NONE SPOIL.", "WITH NO CAT AT HOME, MICE EAT", "A FISH EVERY 8 HOURS."},
    {"PUSKAR ROOM", "3 POTATOES A BOTTLE. ONE RUN:", "LOG, BUCKET OF WATER, AN HOUR.", "HEALS 2 HEARTS, FILLS ENERGY."},
    {"RADIO ROOM", "WEATHER, NEWS AND RECORDS.", "HEAR WHICH FISH BITES WELL", "AND WHEN SALMON AND WELS COME."},
    {"CHANGING ROOM", "CHANGE YOUR CLOTHES AND NAME.", "WHAT HUNTING GIVES YOU TO WEAR", "GOES ON AND OFF HERE."},
    {"AQUARIUM", "JIG FOR SIX LEGENDARY FISH.", "FEED THEM WORMS. LET THEM GO", "WHEN THEY OUTGROW THE TANK."},
    {"BONE ALTAR", "5 BONES: 30 MIN OF FISH LUCK.", "BIG AND LEGENDARY FISH", "COME MORE OFTEN."},
    {"SMOKE SAUNA", "SMOKED FISH NEVER GOES BAD.", "3 BIRCH LOGS AND WATER HEAT IT:", "ENERGY 5X AS FAST AS THE STOVE."},
    {"WORM ROOM", "5 BONES GROW 5 WORMS, 1 AN HOUR.", "A FISH GROWS A FEW MORE.", "BONE MEAL GROWS 10 FAT ONES."},
    {"SMITHY", "1 BOG IRON + 2 LOGS: 1 IRON AN", "HOUR, ALSO WHEN YOU'RE AWAY.", "SILVER ORE TAKES 1 LOG EACH."},
    {"STOVE", "COOK FISH, OR DRY SMALL ONES.", "WITH NO FIRE YOU GET HUNGRY", "FASTER. THE BENCH GIVES ENERGY."},
    {"SLEEPING ROOM", "SLEEP GIVES ENERGY, SAVES FOOD.", "WHEN FED, RESTING HEALS", "A HEART EVERY 2 HOURS."},
    {"BUNKER", "YOUR HOME: A STOVE AND A BED.", "DIG MORE ROOMS WITH LOGS.", "B TELLS WHAT A ROOM IS FOR."},
};
/* First-run hints: each one is shown once, at most one every 6 s, when the player
 * first gets somewhere it helps. Kept short to fit beside the button hint. */
enum { TIP_HATCH = 1, TIP_BUNKER = 2, TIP_STOVE = 4, TIP_BED = 8, TIP_BENCH = 16, TIP_TREE = 32, TIP_ICE = 64,
       TIP_LINE = 128, TIP_FLAG = 256, TIP_TIME = 512, TIP_EAT = 1024, TIP_JIG = 2048, TIP_DIG = 4096,
       TIP_CHOP2 = 8192, TIP_JIG2 = 16384, TIP_INTRO = 32768 };   /* TIP_INTRO: the first start's menu (once the intro) has been shut */
enum { SP_NONE, SP_DIG, SP_STOVE, SP_LADDER, SP_CLOTHES, SP_SHOP, SP_SHED, SP_CELLAR, SP_STILL,   /* ROOM order */
       SP_RDIG, SP_RADIO };                                     /* the radio room's dig face, the radio */
static int spot(int x);
static void log_counts(SB *b);
static int zone(void);
static int px(void);
static int at_bed(int x);
static int hole_at(int x);
static int busy(void);
static int find_item(uint8_t k);
static int first_cooked(void);
static int tip(int bit, const char *t)
{
    if (S.tips & bit) return 0;
    S.tips |= (uint16_t)bit; say(t); R.dirty = 1;
    return 1;
}
static void tips_update(void)
{
    if (S.dead || R.away || R.show_pack || R.craft_open || R.shop_open || R.radio_open || R.info || R.nest_pop || S.asleep || busy() || R.walking) return;
    static uint32_t seen;                 /* any new message also holds tips back 6 s */
    uint32_t h = 5381;
    for (const char *c = R.msg; *c; c++) h = h * 33 + (uint8_t)*c;
    if (h != seen) { seen = h; R.tip_at = R.now; }
    if (R.now - R.tip_at < 6000) return;
    int z = zone(), x = px();
    if (z == Z_HOME && tip(TIP_HATCH, "HATCH: PRESS DOWN")) return;
    if (z == Z_BUNKER) {
        int sp = spot(x);
        if (tip(TIP_BUNKER, "STOVE < LADDER. BED BELOW")) return;
        if (sp == SP_STOVE && tip(TIP_STOVE, "KEEP THE STOVE BURNING")) return;
        if (sp == SP_SHOP && tip(TIP_BENCH, "UPGRADE YOUR GEAR HERE")) return;
        if (sp == SP_DIG && tip(TIP_DIG, "DIG MORE ROOMS WITH LOGS")) return;
    }
    if (z == Z_LOW && at_bed(x) && tip(TIP_BED, "SLEEP: FOOD LASTS LONGER")) return;
    if (R.chop >= 0 && tip(TIP_CHOP2, "HOLD OR TAP A: CHOP FASTER")) return;
    if (R.jig_x) { tip(TIP_JIG2, "HOLD OR TAP A: JIG FASTER"); return; }   /* the rest wait till you stop */
    if (z == Z_WOODS && tip(TIP_TREE, "A AT A TREE: CHOP LOGS")) return;
    if (z == Z_ICE) {
        if (tip(TIP_ICE, "A: DRILL A HOLE")) return;
        int hi = hole_at(x);
        if (hi >= 0 && !S.holes[hi].fish && tip(TIP_JIG, "↓:JIG A QUICK PERCH")) return;
        if (hi >= 0 && !S.holes[hi].fish && tip(TIP_LINE, "↑: LINE, A SMALL FISH AS BAIT")) return;
        if (hi >= 0 && S.holes[hi].fish && S.holes[hi].fish < F_NET && !S.holes[hi].flag && tip(TIP_FLAG, "WAIT FOR THE RED FLAG")) return;
    }
    if ((S.tips & TIP_ICE) && z != Z_ICE && tip(TIP_TIME, "TIME: PACK AND SKILLS")) return;
    if (first_cooked() >= 0 && S.food < 70 * FOOD_ONE) tip(TIP_EAT, "TIME: PACK, PICK A FISH, A: EAT");
}

/* Lines bite on the second, between the minute steps. */
static void lines_check(int64_t now_s)
{
    if (S.dead || R.away) return;
    for (int i = 0; i < S.nholes; i++) {
        Hole *h = &S.holes[i];
        if (h->fish && !h->flag && now_s >= h->ready_s) {
            h->flag = 1; R.dirty = 1;
            say("FLAG UP!"); sfx(SFX_FLAG, 5);
        }
    }
}

/* ------------------------------------------------------------------ world queries */
static int px(void) { return R.pxf >> 8; }
static void set_px(int x) { R.pxf = x << 8; S.px = (int16_t)x; }
static int zone(void)
{
    int x = px();
    if (S.under) return x >= DARK_X ? Z_CAVE : S.under == 2 ? Z_LOW : Z_BUNKER;
    if (x >= DARK_X + 70) return on_black(x) ? Z_ICE : Z_WOODS;
    if (x >= RIVER_ICE0 && x <= RIVER_ICE1) return Z_ICE;
    if (x < WOODS_X) return Z_WOODS;
    if (x >= OFS + 616) return Z_ICE;
    return Z_HOME;
}
/* The tree A works on from here (Silver, Dec 25: just pick the closest): the nearest standing one within
 * chop_reach_px, or the stump you are at. With a treasure map A digs on open ground, so then only a tree you are at. */
static int tree_at(int x)
{
    int best = -1, stump = -1, d = (S.tmap ? 14 : TUN.chop_reach_px) + 1;
    for (int i = 0; i < NTREES_ALL; i++) {
        int di = iabs(TREE_POS[i].x - x);
        if (tree(i)->left > 0) { if (di < d) { d = di; best = i; } }
        else if (di <= 14) stump = i;
    }
    return best >= 0 ? best : stump;
}
/* Where you stand to chop tree i: 13 px from it, on the side you are on (Silver, Dec 25: from both sides). */
static int chop_side(int i) { int d = px() - TREE_POS[i].x; return d < 0 || (d == 0 && S.face > 0) ? -1 : 1; }
static int chop_spot(int i) { return TREE_POS[i].x + 13 * chop_side(i); }
static int nest_at(int x) { if (zone() == Z_WOODS) for (int i = 0; i < NTREES_ALL; i++) if (tree(i)->nest && iabs(TREE_POS[i].x - x) <= 20) return i; return -1; }
/* Holes are hole_gap apart, 24+ in older saves. The tent's reaches less far to the left: there you are at its stove. */
static int hole_at(int x) { for (int i = 0; i < S.nholes; i++) if (iabs(S.holes[i].x - x) <= 12 && !(S.tent && S.holes[i].x == TENT_X && x < TENT_X - 4)) return i; return -1; }
static int busy(void) { return R.act != ACT_NONE; }
static int half_drilled(int i) { return R.act == ACT_DRILL && i == S.nholes - 1; }   /* it is in the ice, and drawn, once he is through (Silver, Dec 30) */
static int plot_at(int x) { for (int i = 0; i < NPLOTS; i++) if (iabs(PLOT_X[i] - x) <= 7) return i; return -1; }
static int at_compost(int x) { return iabs(x - COMPOST_X) <= 26; }
/* The pile (Silver, Dec 25: it needs bones or fish like the worm room): dug out it stays empty until you feed it, and
 * worm_back_min later it has worm_dig worms. Until they are there it takes more fish, worm_dig worms for each (Dec 26).
 * worm_out is the minute it was last fed; the first pile of a winter is full. */
static int compost_empty(void) { return !S.heap; }
static int worm_wait(void) { return S.worm_out && !compost_empty() ? imax(0, S.worm_out + TUN.worm_back_min - S.t) : 0; }   /* minutes till it is ready */
static int worms_left(void) { return worm_wait() ? 0 : S.heap; }
/* Potatoes grow wild in the bog (Silver): 1 sprout, 2 leafy, 3 flowering, 4 ripe; dug up, they start again. */
static int plot_grow(const Plot *p) { return imax(1, p->fed ? TUN.potato_fed_min : TUN.potato_grow_min); }   /* Plot.fed: 1 compost, 2 with bone meal in it */
static int plot_yield(int fed) { return fed > 1 ? TUN.potato_meal_yield : fed ? TUN.potato_fed_yield : TUN.potato_yield; }
static int plot_stage(int i)
{
    const Plot *p = &S.plots[i];
    int grow = plot_grow(p), el = S.t - p->planted;
    return el >= grow ? 4 : 1 + imax(0, el) * 3 / grow;
}
static int lines_out(void) { int n = 0; for (int i = 0; i < S.nholes; i++) if (S.holes[i].fish && S.holes[i].fish < F_NET) n++; int a, b; return n + !!gear_ends(F_NET, &a, &b) + !!gear_ends(F_LONG, &a, &b); }   /* the net and the longline take one each, from their first end on (Silver, Dec 27; the net took none for a day, 2 before) */
static int find_item(uint8_t k) { for (int i = 0; i < S.npack; i++) if (S.pack[i].k == k) return i; return -1; }
/* A cooked fish to eat (they go bad): big ones first. */
static int first_cooked(void)
{
    static const uint8_t ORDER[] = {IT_AC, IT_KC, IT_ZC, IT_LC, IT_EC, IT_TC, IT_GC, IT_WC, IT_PC, IT_RC, IT_UC};
    for (int o = 0; o < (int)sizeof ORDER; o++) { int i = find_item(ORDER[o]); if (i >= 0) return i; }
    return -1;
}
static void remove_item(int i) { for (int j = i; j < S.npack - 1; j++) S.pack[j] = S.pack[j + 1]; S.npack--; }
/* Silver (Dec 22): puskar is counted like the bones and potatoes and takes no place in the pack */
static int pack_size(void) { return iclamp(OLD_PACK + TUN.pack_step * S.pack_tier, 1, MAX_PACK); }   
static int jars(void);
static int pack_cap(void) { return imax(0, pack_size() - jars() - (S.tmap > 0)); }   /* room for fish: a legend's jar takes a place (Silver, Dec 22: an item in the pack), the treasure map too (Silver, Dec 24) */
static void add_item(uint8_t k) { if (S.npack < pack_cap()) { Item *it = &S.pack[S.npack++]; it->k = k; it->cm = 0; it->g[0] = it->g[1] = 0; it->made = S.t; } }
/* The cat likes small fish: raw roach and perch first, pike last. Index into arr or -1. */
static int cat_pick(const Item *arr, int n)
{
    static const uint8_t ORDER[] = {IT_UR, IT_RR, IT_PR, IT_B, IT_UC, IT_RC, IT_PC, IT_US, IT_RS, IT_PS, IT_WR, IT_GR, IT_TR, IT_ER, IT_IR, IT_NR, IT_LR, IT_WC, IT_GC, IT_TC, IT_EC, IT_IC, IT_NC, IT_LC, IT_WS, IT_GS, IT_TS, IT_ES, IT_IS, IT_NS, IT_LS,
                                    IT_D1 + F_RUFF - 1, IT_D1 + F_ROACH - 1, IT_D1 + F_PERCH - 1, IT_D1 + F_WHITEFISH - 1, IT_D1 + F_GRAYLING - 1, IT_D1 + F_TROUT - 1, IT_D1 + F_BREAM - 1, IT_ID, IT_ND, IT_D1 + F_BURBOT - 1,
                                    IT_ZR, IT_KR, IT_ZC, IT_KC, IT_ZS, IT_KS, IT_D1 + F_ZANDER - 1, IT_D1 + F_PIKE - 1, IT_QR, IT_QC, IT_QS, IT_QD, IT_AR, IT_AC, IT_AS, IT_D1 + F_SALMON - 1, IT_SR, IT_SC, IT_SS, IT_SD};
    for (int o = 0; o < (int)sizeof ORDER; o++)
        for (int i = 0; i < n; i++) if (arr[i].k == ORDER[o]) return i;
    return -1;
}
static int box_cap(void) { return imax(1, S.rooms > RM_SHED ? TUN.shed_cap + TUN.shed_step * S.shed_tier : TUN.box_cap); }
static int water_cap(void) { return imax(1, S.bucket) * WATER_FULL; }   /* the big bucket (Silver) holds two, the maple one three */
#define CELLAR_LOGS 3                     /* the cellar's tiers that take logs; NCELLAR has the ones after them for roe */
static int cellar_cap(void) { return iclamp(TUN.cellar_cap + TUN.cellar_step * imin(S.cellar_tier, CELLAR_LOGS) + TUN.cellar_roe_step * imax(0, S.cellar_tier - CELLAR_LOGS), 1, MAX_CELLAR); }
/* Sled logs go into the log box when you climb down the hatch (Silver, Dec 23: only then, not on walking past it),
 * as many as fit; the rest stay on the sled. */
/* The sled bucket's water is poured into the bucket at home (Silver), as much as fits. */
static int unload_sled(void)
{
    int n = 0, w = S.sled_water;                     /* Silver: the bucket comes off the sled; what doesn't fit is spilt */
    while (S.nsled && box_total() < box_cap()) (*box_of(S.sled[--S.nsled]))++, n++;
    S.water = (uint8_t)imin(water_cap(), S.water + w); S.sled_water = 0;
    if (!n && !w) { if (S.nsled) say("THE LOG BOX IS FULL"); return 0; }
    SB b = sb(R.msg, sizeof R.msg);
    if (n) { ss(&b, "UNLOADED "); si(&b, n); ss(&b, S.nsled ? " LOGS. BOX FULL" : " LOGS"); }
    if (n && w) ss(&b, ". ");
    if (w) ss(&b, "WATER POURED IN");
    sfx(SFX_LOG, 2);
    R.dirty = 1;
    return n + w;
}

/* ------------------------------------------------------------------ bunker rooms */
static void start_act(int act, const Sprite *anim, uint32_t ms);
/* The tent's stove: a log off the sled, the best wood first (Silver, Dec 23). Small, so it
 * holds tent_heat_max at most: a log too big for the room left gives way to the best one that fits. */
static int tent_heat_max(void) { return iclamp(TUN.tent_heat_max, 1, 255); }
static int tent_log_heat(int kind) { return imax(1, (log_heat(kind) * TUN.tent_log_pct + 50) / 100); }   /* a bit less than at home (Silver) */
/* No holes are drilled round the tent (Silver, Dec 23): near enough and they would keep you from having one in it. */
static int tent_round(int x) { return S.tent && !in_tent(x) && iabs(x - TENT_X) < imax(TENT_HALF + 14, TUN.hole_gap); }
static int tent_hole(void) { for (int i = 0; i < S.nholes; i++) if (S.holes[i].x == TENT_X) return 1; return 0; }
/* The tent has one hole, always in its middle (Silver, Dec 24). Holes there from before the tent, or from when it was
 * drilled further right: the one nearest the middle moves there, one with a line first; the others freeze over. */
static void tent_ice(void)
{
    int keep = -1, n = 0;
    if (!S.tent) return;
    for (int i = 0; i < S.nholes; i++) if (S.holes[i].fish >= F_NET && iabs(S.holes[i].x - TENT_X) < imax(TENT_HALF + 14, TUN.hole_gap)) gear_free(S.holes[i].fish);   /* no net or longline under the tent */
    for (int i = 0; i < S.nholes; i++) {
        const Hole *h = &S.holes[i], *k = &S.holes[imax(0, keep)];
        if (iabs(h->x - TENT_X) > TENT_HALF) continue;
        if (keep < 0 || !h->fish < !k->fish || (!h->fish == !k->fish && iabs(h->x - TENT_X) < iabs(k->x - TENT_X))) keep = i;
    }
    if (keep < 0) return;
    S.holes[keep].x = TENT_X;
    for (int i = 0; i < S.nholes; i++) if (i == keep || iabs(S.holes[i].x - TENT_X) > TENT_HALF) S.holes[n++] = S.holes[i];
    S.nholes = (uint8_t)n; R.act_hole = -1;
}
/* Logs put in by hand, at home (stove_next) and in the tent: the message, and is there another one of the same wood to go on with?
 * One press never starts on another kind: the better wood is for the workbench (Silver, Dec 26). */
static void log_msg(int h)
{
    R.log_n++; R.log_sum += h;
    SB b = sb(R.msg, sizeof R.msg);
    if (R.log_n == 1) { ss(&b, "ADDED A LOG +"); si(&b, log_time(h)); ss(&b, "M"); }
    else { ss(&b, "LOGS ADDED: "); si(&b, R.log_n); ss(&b, " +"); dur(&b, log_time(R.log_sum)); }
}
static int sled_log(int kind) { for (int i = 0; i < S.nsled; i++) if (S.sled[i] == kind) return i; return -1; }
static int log_left(void) { return S.under ? *box_of(R.log_kind) > 0 : sled_log(R.log_kind) >= 0; }
static int stove_low(void) { return S.under ? S.stove * 100 < STOVE_MAX * TUN.hand_fill_pct : S.tent_heat * 100 < tent_heat_max() * TUN.hand_fill_pct; }
static int stove_more(void)
{
    return R.act == ACT_ADDLOG && R.log_go && log_left() && stove_low() && (S.under || S.tent_heat + tent_log_heat(R.log_kind) <= tent_heat_max());
}
static void log_end(void)                /* it stopped as that wood ran out, and there is other wood: say so */
{
    if (!R.log_go || log_left() || !stove_low() || (S.under ? box_total() : S.nsled) <= 0) return;
    SB b = sb(R.msg, sizeof R.msg); ss(&b, TREE[R.log_kind].name); ss(&b, " IS USED UP. ↓:ADD MORE");
}
static void tent_next(void)
{
    int at = sled_log(R.log_kind), h = tent_log_heat(R.log_kind), cold = !S.tent_heat;
    S.tent_heat = (uint8_t)imin(tent_heat_max(), S.tent_heat + h);
    S.nsled--;
    for (int i = at; i < S.nsled; i++) S.sled[i] = S.sled[i + 1];
    log_msg(h);
    if (cold) say("THE TENT WARMS UP. NO ENERGY USED HERE");
    start_act(ACT_ADDLOG, &SPR_a_addlog, 660);
}
static void tent_log(void)               /* DOWN in the tent (Silver, Dec 26; it was UP) */
{
    int at = -1, h = 0;
    if (!S.nsled) { say("NO LOGS ON THE SLED"); return; }
    for (int i = 0; i < S.nsled; i++) {
        int k = tent_log_heat(S.sled[i]);
        if (k > h && (!S.tent_heat || S.tent_heat + k <= tent_heat_max())) { h = k; at = i; }
    }
    if (at < 0) { say("THE STOVE IS FULL"); return; }
    set_px(TENT_X - 5); S.face = -1;   /* left of the hole's reach, so DOWN again adds another */
    R.log_go = 1; R.log_n = R.log_sum = 0; R.log_kind = S.sled[at];
    tent_next();
}
static void dig_anim(void);
static int rooms_w(int n) { int w = 0; for (int k = 0; k < n && k < NROOMS; k++) w += ROOM_WS[k]; return w; }
static int room_x(int k) { return CORE_X - rooms_w(k + 1); }          /* world x of room k's left post */
static int bunker_left(void) { return CORE_X - rooms_w(S.rooms); }
static int spot(int x)
{
    if (iabs(x - HATCH_X) <= 8) return SP_LADDER;
    if (x >= RADIO_X - 5) return S.radio == 1 ? (x >= RADIO_X + 8 ? SP_RADIO : SP_NONE) : SP_RDIG;
    if (x >= CLOTHES_X) return SP_CLOTHES;
    if (S.rooms < NROOMS && x < bunker_left() + 14) return SP_DIG;
    if (x >= CORE_X) return x <= STOVE_X ? SP_STOVE : SP_NONE;
    for (int k = 0; k < S.rooms && k < NROOMS; k++) if (x >= room_x(k)) return SP_SHOP + k;
    return SP_NONE;
}
/* The lower floor's side rooms: 0 the aquarium (dug to the right), 1 the altar (to the left), 2 the smoke
 * sauna (left of the altar), 3 the worm room (left of the sauna), 4 the smithy (left of the worm room). */
enum { LR_AQUA, LR_ALTAR, LR_SAUNA, LR_WORMS, LR_SMITH, NLR };
static const struct { int16_t x, w; const Sprite *spr; } LROOM[NLR] = {
    {AQUA_X, AQUA_W, &SPR_room_aqua}, {ALTAR_X, ALTAR_W, &SPR_room_altar}, {SAUNA_X, SAUNA_W, &SPR_room_smoke},
    {WORMS_X, WORMS_W, &SPR_room_worms}, {SMITH_X, SMITH_W, &SPR_room_smithy},
};
static uint8_t *lroom(int k) { return k == LR_AQUA ? &S.aqua : k == LR_ALTAR ? &S.altar : k == LR_SAUNA ? &S.sroom : k == LR_WORMS ? &S.wroom : &S.smithy; }
__attribute__((noinline)) static RoomInfo lroom_info(int k)
{
    RoomInfo a = {"AQUARIUM", (uint8_t)TUN.aqua_spruce, (uint8_t)TUN.aqua_pine, 0, 0};
    RoomInfo b = {"BONE ALTAR", (uint8_t)TUN.altar_spruce, (uint8_t)TUN.altar_pine, 0, 0};
    RoomInfo c = {"WORM ROOM", (uint8_t)TUN.wroom_spruce, 0, (uint8_t)TUN.wroom_birch, 0};
    RoomInfo d = {"SMOKE SAUNA", 0, (uint8_t)TUN.sauna_pine, (uint8_t)TUN.sauna_birch, 0};
    RoomInfo e = {"SMITHY", 0, (uint8_t)TUN.smith_pine, (uint8_t)TUN.smith_birch, 0};
    return k == LR_AQUA ? a : k == LR_ALTAR ? b : k == LR_SAUNA ? d : k == LR_WORMS ? c : e;
}
static int lroom_digging(void) { return R.act != ACT_DIG ? -1 : S.aqua == 2 ? LR_AQUA : S.altar == 2 ? LR_ALTAR : S.sroom == 2 ? LR_SAUNA : S.wroom == 2 ? LR_WORMS : S.smithy == 2 ? LR_SMITH : -1; }
static int lroom_face(int k)                    /* world x of the moving dig face */
{
    int T = imax(1, (int)R.phase_ms), t = imin((int)(R.now - R.act_start), T);
    return k == LR_AQUA ? AQUA_X + AQUA_W * t / T : LROOM[k].x + LROOM[k].w - LROOM[k].w * t / T;
}
static int at_worms(void) { return S.altar == 1 && S.sroom == 1 && S.wroom == 1; }   /* can you get to the worm room? */
static int at_smith(int x) { return at_worms() && S.smithy == 1 && x <= WORMS_X; }
static int low_left(void) { return (at_worms() && S.smithy == 1 ? SMITH_X : at_worms() ? WORMS_X : S.altar == 1 && S.sroom == 1 ? SAUNA_X : S.altar == 1 ? ALTAR_X : LOW_X) + 8; }          /* how far you can walk down there */
static int low_right(void) { return S.aqua == 1 ? AQUA_X + AQUA_W - 8 : LOW_X + LOW_W - 6; }
static int lroom_dig_at(int x)                  /* the side room whose dig face you stand at, -1 none */
{
    return S.aqua != 1 && x >= HATCH_X + 5 ? LR_AQUA : S.altar != 1 ? (x <= LOW_X + 14 ? LR_ALTAR : -1) :
           S.sroom != 1 ? (x <= ALTAR_X + 14 ? LR_SAUNA : -1) : S.wroom != 1 ? (x <= SAUNA_X + 14 ? LR_WORMS : -1) : S.smithy != 1 && x <= WORMS_X + 14 ? LR_SMITH : -1;
}
static int at_tank(int x) { return S.aqua == 1 && x >= AQUA_X + 2; }
static int at_altar(int x) { return S.altar == 1 && x <= ALTAR_CX + 36 && x > ALTAR_X; }
static int at_sauna(int x) { return S.altar == 1 && S.sroom == 1 && x <= ALTAR_X && x > SAUNA_X; }
static int at_wbed(int x) { return at_worms() && x <= SAUNA_X && x > WORMS_X; }
__attribute__((noinline)) static int jars(void) { int n = 0; for (int i = 0; i < NLEG; i++) n += S.jar[i] > 0; return n; }   /* legendary fish carried */
static int leg_have(int k) { return S.tank[k] || S.jar[k] || S.freed >> k & 1; }   /* one of each kind at most (Silver), also once it is let go */
/* Worms make them grow (Silver, Dec 24): one worm each every leg_feed_min, full-grown after leg_worms. Then the tank is too
 * small: DOWN takes one out in a jar, A at a hole in its own water lets it go, and that kind runs bigger (land). */
static int leg_worms(void) { return iclamp(TUN.leg_worms, 1, 99); }
static int leg_full(int k) { return S.tank[k] > leg_worms(); }
static int leg_wait(int k) { return S.fed_at[k] ? imax(0, S.fed_at[k] + TUN.leg_feed_min - S.t) : 0; }
static int leg_hungry(int k) { return S.tank[k] && !leg_full(k) && !leg_wait(k); }
static int leg_size(int k) { return leg_full(k) ? 2 : (S.tank[k] - 1) * 2 >= leg_worms(); }   /* 0 as caught, 1 halfway, 2 full-grown */
__attribute__((noinline)) static int tank_count(int what)   /* fish in the tank: 0 all, 1 the hungry, 2 the full-grown */
{
    int n = 0;
    for (int k = 0; k < NLEG; k++) n += what == 1 ? leg_hungry(k) : what == 2 ? leg_full(k) : S.tank[k] > 0;
    return n;
}
__attribute__((noinline)) static int jars_new(void) { int n = 0; for (int k = 0; k < NLEG; k++) n += S.jar[k] == 1; return n; }   /* just caught, not yet in the tank */
static int leg_out(int x)                       /* the full-grown legend carried whose own water is at x, or -1; the black river is none's */
{
    int river = on_river(x);
    if (on_black(x)) return -1;
    for (int k = river ? NLEG_LAKE : 0; k < (river ? NLEG : NLEG_LAKE); k++) if (S.jar[k] == 2) return k;
    return -1;
}
static int leg_freed(int f) { for (int k = 0; k < NLEG; k++) if (LEG_FISH[k] == f) return S.freed >> k & 1; return 0; }
static int luck_on(void) { return S.t < S.luck_until; }
/* The world picture with the rooms dug so far and the dig face. Run when S.rooms changes. */
/* The western woods reuse the picture's woods columns 0..319 (SEGS), and dug rooms are
 * stamped into those same columns: keep the untouched pixels there so the rooms show only
 * under the bunker (Silver: "random visible underground room under the forest"). */
#define KEEP_X0 (CORE_X - OFS - ROOMS_TOTAL - 12 < 0 ? 0 : CORE_X - OFS - ROOMS_TOTAL - 12)
#define KEEP_X1 320
#define KEEP_W (KEEP_X1 - KEEP_X0)
#define KEEP_H 130                                   /* room pictures' height */
/* A platform can give woods_keep RAM of its own by defining KALAMEES_KEEP_ALLOC(bytes): the
 * Game & Watch build puts it in ITCM, outside the overlay (gw/kalamees_core.c). */
#ifdef KALAMEES_KEEP_ALLOC
static uint8_t *woods_keep;
#else
static uint8_t woods_keep[KEEP_W * KEEP_H];
#endif
/* So are the two buffers of fish.inc: one fish's picture (the biggest wels is in it), and that fish bent */
enum { PW = 128, PH = 40, BW = 112 };
#ifdef KALAMEES_KEEP_ALLOC
static uint8_t *px_, *bent_;
#else
static uint8_t px_[PW * PH], bent_[BW * BW];
#endif
/* The river and the dark forest's edge reuse the lake shore, columns 560 on, and the radio room's right end is
 * stamped over the first few of those: they are kept the same way (Silver: a dark strip under the river bank). */
#define SHORE_X0 560
#define SHORE_KW (RADIO_X - OFS + RADIO_W - SHORE_X0)
static uint8_t shore_keep[KEEP_H][SHORE_KW];
static void bunker_build(void)
{
#ifdef KALAMEES_KEEP_ALLOC
    if (!woods_keep) { woods_keep = KALAMEES_KEEP_ALLOC(KEEP_W * KEEP_H); px_ = KALAMEES_KEEP_ALLOC(PW * PH); bent_ = KALAMEES_KEEP_ALLOC(BW * BW); }
#endif
    gfx_unpack(&SPR_world, world_pix);
    for (int y = 0; y < KEEP_H; y++) mcpy(woods_keep + y * KEEP_W, world_pix + (ROOM_Y + y) * PIC_WORLD_W + KEEP_X0, KEEP_W);
    for (int y = 0; y < KEEP_H; y++) mcpy(shore_keep[y], world_pix + (ROOM_Y + y) * PIC_WORLD_W + SHORE_X0, SHORE_KW);
    for (int k = 0; k < S.rooms && k < NROOMS; k++)
        gfx_sprite_into(world_pix, PIC_WORLD_W, PIC_WORLD_H, ROOM_SPR[k], 0, room_x(k) - OFS, ROOM_Y, 0);
    if (S.rooms < NROOMS)
        gfx_sprite_into(world_pix, PIC_WORLD_W, PIC_WORLD_H, &SPR_room_face, 0, bunker_left() - OFS - 12, ROOM_Y, 0);
    if (S.radio == 1) gfx_sprite_into(world_pix, PIC_WORLD_W, PIC_WORLD_H, &SPR_room_radio, 0, RADIO_X - OFS, ROOM_Y, 0);
    else gfx_sprite_into(world_pix, PIC_WORLD_W, PIC_WORLD_H, &SPR_room_face, 0, RADIO_X - OFS - 4, ROOM_Y, 1);   /* its own dig face */
    gfx_sprite_into(world_pix, PIC_WORLD_W, PIC_WORLD_H, &SPR_room_bed, 0, LOW_X - OFS, LOW_Y, 0);
    R.built_rooms = S.rooms; R.built_radio = S.radio;
}
/* Silver: "make an animation for building the room". While ACT_DIG runs, the dig face
 * moves through the soil (left for the rooms, right for the radio room) and the room is
 * stamped into the picture behind it, a column at a time; the angler digs along with it.
 * bunker_build redraws everything cleanly once the room is ready. */
static int dig_face_x(void)                     /* world x of the moving face's left column */
{
    int T = imax(1, (int)R.phase_ms), t = imin((int)(R.now - R.act_start), T);
    if (S.radio == 2) return RADIO_X - 4 + (RADIO_W - 12) * t / T;
    return bunker_left() - 12 - ROOM_WS[S.rooms] * t / T;
}
static void dig_anim(void)
{
    int lk = lroom_digging();
    if (lk >= 0) {                             /* a side room: draw_lower_rooms shows it opening */
        int d = lk == LR_AQUA ? 1 : -1;
        set_px(lroom_face(lk) - 10 * d); S.face = (int8_t)d;
        return;
    }
    if (R.act != ACT_DIG || (S.radio != 2 && (!S.dig_until || S.rooms >= NROOMS))) return;
    int e = dig_face_x();
    if (S.radio == 2) { gfx_clip_x0 = RADIO_X - OFS; gfx_clip_x1 = e - OFS; }
    else { gfx_clip_x0 = e + 16 - OFS; gfx_clip_x1 = bunker_left() - OFS; }
    gfx_sprite_into(world_pix, PIC_WORLD_W, PIC_WORLD_H, S.radio == 2 ? &SPR_room_radio : ROOM_SPR[S.rooms], 0,
                    S.radio == 2 ? RADIO_X - OFS : room_x(S.rooms) - OFS, ROOM_Y, 0);
    gfx_clip_x0 = 0; gfx_clip_x1 = 0x7fff;
    gfx_sprite_into(world_pix, PIC_WORLD_W, PIC_WORLD_H, &SPR_room_face, 0, e - OFS, ROOM_Y, S.radio == 2);
    if (S.radio == 2) { set_px(e - 2); S.face = 1; } else { set_px(e + 22); S.face = -1; }
}
static void hm(SB *b, int min) { si(b, min / 60); ss(b, "H "); si(b, min % 60); ss(b, "M"); }
static void rooms_update(void)
{
    /* dig_min 0: ready when the dig animation ends (not at the next game minute, which can come
     * a second after you start and cut the animation short) */
    if (S.dig_until && S.rooms < NROOMS && (ROOM[S.rooms].dig_min ? S.t >= S.dig_until : R.act != ACT_DIG)) {
        SB b = sb(R.msg, sizeof R.msg); ss(&b, "THE "); ss(&b, ROOM[S.rooms].name); ss(&b, " IS READY");
        S.rooms++; S.dig_until = 0;
        sfx(SFX_CATCH, 4);
        R.dirty = 1;
    }
    if (S.radio == 2 && R.act != ACT_DIG) {
        S.radio = 1; say("THE RADIO ROOM IS READY");
        sfx(SFX_CATCH, 4);
        R.dirty = 1;
    }
    for (int k = 0; k < NLR; k++)
        if (*lroom(k) == 2 && R.act != ACT_DIG) {
            *lroom(k) = 1; say(k == LR_AQUA ? "THE AQUARIUM IS READY" : k == LR_ALTAR ? "THE BONE ALTAR IS READY" : k == LR_SAUNA ? "THE SMOKE SAUNA IS READY" : k == LR_WORMS ? "THE WORM ROOM IS READY" : "THE SMITHY IS READY");
            sfx(SFX_CATCH, 4);
            R.dirty = 1;
        }
    if (S.luck_until && !luck_on()) {
        S.luck_until = 0;
        if (!busy()) say("THE FISH LUCK FADES");
        R.dirty = 1;
    }
    if (R.built_rooms != S.rooms || R.built_radio != S.radio) bunker_build();
    dig_anim();
}
/* A room takes the logs left on the sled first (they stay there when the box is full), then the box's (Silver, Dec 24). */
static int room_logs(int k)
{
    int n = *box_of(k);
    for (int i = 0; i < S.nsled; i++) n += S.sled[i] == k;
    return n;
}
static int room_logs_ok(const RoomInfo *r)
{
    return room_logs(TR_SPRUCE) >= r->spruce && room_logs(TR_PINE) >= r->pine && room_logs(TR_BIRCH) >= r->birch;
}
static void room_pay(const RoomInfo *r)
{
    int need[NTR] = {[TR_SPRUCE] = r->spruce, [TR_PINE] = r->pine, [TR_BIRCH] = r->birch}, n = 0;
    for (int i = 0; i < S.nsled; i++) {
        if (need[S.sled[i]] > 0) need[S.sled[i]]--;
        else S.sled[n++] = S.sled[i];
    }
    S.nsled = (uint8_t)n;
    for (int k = 0; k < NTR; k++) *box_of(k) = (uint16_t)(*box_of(k) - need[k]);
}
static void room_cost(SB *b, const RoomInfo *r)
{
    /* Silver: "8 SPRUCE 2 PINE", not "8S 2P" (Estonian: 8 KUUSK 2 MÄND) */
    const int need[3] = {r->spruce, r->pine, r->birch}, kind[3] = {TR_SPRUCE, TR_PINE, TR_BIRCH};
    for (int i = 0; i < 3; i++) if (need[i]) { si(b, need[i]); ss(b, " "); ss(b, TREE[kind[i]].name); ss(b, " "); }
}
/* Asked twice at the same dig face within dig_confirm_ms: dig. The first time (or at another face:
 * each shows its own cost first) it only notes which one asked. */
enum { DF_ROOM, DF_RADIO = 11, DF_LROOM };   /* + the room's number for DF_ROOM and DF_LROOM */
static int dig_sure(int face)
{
    int sure = R.dig_ask && R.dig_face == face && R.now - R.dig_ask <= (uint32_t)TUN.dig_confirm_ms;
    R.dig_ask = sure ? 0 : R.now | 1; R.dig_face = (uint8_t)face;
    return sure;
}
static void dig(void)
{
    SB b = sb(R.msg, sizeof R.msg);
    if (S.dig_until) { ss(&b, "DIGGING: "); hm(&b, S.dig_until - S.t); ss(&b, " LEFT"); return; }
    const RoomInfo *r = &ROOM[S.rooms];
    if (!room_logs_ok(r)) { ss(&b, r->name); ss(&b, ": NEED "); room_cost(&b, r); sfx(SFX_BAD, 2); R.dig_ask = 0; return; }
    if (!dig_sure(DF_ROOM + S.rooms)) {
        ss(&b, r->name); ss(&b, " "); room_cost(&b, r); ss(&b, "A:DIG");
        return;
    }
    room_pay(r);
    S.dig_until = S.t + imax(1, r->dig_min);   /* dig_min 0: rooms_update finishes it after the animation */
    set_px(bunker_left() + 10); S.face = -1;
    ss(&b, "DIGGING THE "); ss(&b, r->name); ss(&b, "...");
    sfx(SFX_CHOP, 1);
    start_act(ACT_DIG, &SPR_a_chop, (uint32_t)imax(600, TUN.dig_anim_ms));
}
__attribute__((noinline)) static void lroom_dig(int k)
{
    SB b = sb(R.msg, sizeof R.msg);
    RoomInfo r = lroom_info(k);
    if (!room_logs_ok(&r)) { ss(&b, r.name); ss(&b, ": NEED "); room_cost(&b, &r); sfx(SFX_BAD, 2); R.dig_ask = 0; return; }
    if (!dig_sure(DF_LROOM + k)) {
        ss(&b, r.name); ss(&b, " "); room_cost(&b, &r);
        return;
    }
    room_pay(&r);
    *lroom(k) = 2;
    ss(&b, "DIGGING THE "); ss(&b, r.name); ss(&b, "...");
    sfx(SFX_CHOP, 1);
    start_act(ACT_DIG, &SPR_a_chop, (uint32_t)imax(600, TUN.dig_anim_ms));
}
/* The bone altar (Silver): bones for luck_min of fish luck; more add up to luck_max_min. The luck
 * only makes a big fish likelier (land), it never makes one bigger than it could be without. */
__attribute__((noinline)) static void altar_a(void)
{
    SB b = sb(R.msg, sizeof R.msg);
    int left = luck_on() ? S.luck_until - S.t : 0;
    if (left + TUN.luck_min > imax(TUN.luck_min, TUN.luck_max_min)) { ss(&b, "THE SPIRITS ARE FULL. LUCK "); si(&b, left); ss(&b, " MIN"); return; }
    if (S.bones < TUN.altar_bones) { ss(&b, "AN OFFERING TAKES "); si(&b, TUN.altar_bones); ss(&b, " BONES"); sfx(SFX_BAD, 2); return; }
    S.bones = (uint16_t)(S.bones - TUN.altar_bones);
    S.luck_until = S.t + left + TUN.luck_min;
    set_px(ALTAR_CX + 25); S.face = -1;
    ss(&b, "OFFERING BONES...");
    R.offer_at = R.now | 1;
    start_act(ACT_OFFER, &SPR_a_addlog, 900);
}
/* The silver veins in the wall of the bear's cave (Silver, Dec 23): A breaks off a piece of ore; mined
 * out, they have more after ore_regrow_min. */
static int ore_left(void)
{
    if (S.ore_out) return S.t - S.ore_out < TUN.ore_regrow_min ? 0 : TUN.ore_pieces;
    return imax(0, TUN.ore_pieces - S.ore_used);
}
static int bear_asleep(void);
static void bait_finish(void);
static int at_ore(int x) { return x >= ORE_X - 26 && x <= ORE_X + 26; }
static void mine_a(void)
{
    if (!ore_left()) { SB b = sb(R.msg, sizeof R.msg); ss(&b, "MORE SILVER IN "); dur(&b, S.ore_out + TUN.ore_regrow_min - S.t); return; }
    if (S.ore >= 99) { say("YOU CAN'T CARRY MORE ORE"); return; }
    if (bear_asleep()) { say("THE BEAR SLEEPS TOO NEAR. LURE IT OUT FIRST"); sfx(SFX_BAD, 2); return; }   /* or the silver would be free */
    set_px(ORE_X - 12); S.face = 1;
    say("MINING SILVER...");
    R.swings = 0;
    start_act(ACT_MINE, &SPR_a_chop, (uint32_t)imax(300, TUN.mine_ms));
}
static void mine_finish(void)
{
    if (!ore_left()) return;
    if (S.ore_out) { S.ore_out = 0; S.ore_used = 0; }
    S.ore++; S.ore_used++;
    if (S.ore_used >= TUN.ore_pieces) S.ore_out = S.t ? S.t : 1;
    SB b = sb(R.msg, sizeof R.msg); ss(&b, "SILVER ORE: "); si(&b, S.ore);
    if (S.ore == 1) ss(&b, ". SMELT IT IN THE SMITHY");
    sfx(SFX_CATCH, 3);
}
/* The smoke sauna's heat (Silver, Dec 27: one room with the smokehouse, where logs smoke the fish and bring energy
 * back faster than the stove or the bed): birch logs and a ladle of water keep it hot for sauna_min. He sits on the
 * upper bench till he is rested or a button gets him up, and may sit down again while it is hot. (Until Dec 30 it smelted the silver ore too.) */
__attribute__((noinline)) static void sauna_a(void)
{
    SB b = sb(R.msg, sizeof R.msg);
    if (S.energy >= ENERGY_MAX) { ss(&b, "YOU ARE NOT WEARY"); return; }
    if (!S.sauna) {
        if (S.box[TR_BIRCH] < TUN.sauna_logs) { ss(&b, "THE SAUNA NEEDS "); si(&b, TUN.sauna_logs); ss(&b, " "); ss(&b, TREE[TR_BIRCH].name); sfx(SFX_BAD, 2); return; }
        if (S.water < TUN.sauna_water) { ss(&b, "NO WATER FOR THE STONES"); sfx(SFX_BAD, 2); return; }
        S.box[TR_BIRCH] = (uint16_t)(S.box[TR_BIRCH] - TUN.sauna_logs);
        S.water = (uint8_t)(S.water - TUN.sauna_water);
        S.sauna = (uint8_t)iclamp(TUN.sauna_min, 1, 255);
    }
    set_px(SAUNA_SEAT); S.face = -1;
    R.steam_at = R.now | 1;
    ss(&b, "WATER ON THE STONES...");
    start_act(ACT_SAUNA, &SPR_a_sauna, 3600000);     /* in a towel (Silver, Dec 27); rest_update() ends it */
}
/* The smithy (Silver, Dec 30: "make a special smelting and smithing room"; how it works is Claude's). At the furnace A first takes what is ready, then puts the bog iron
 * carried in the basket (no beast gets it there) and loads the furnace: the silver ore, smelt_sil_logs logs a piece, and up to smelt_max irons of smelt_ore ore and smelt_logs
 * logs each. It burns the plainest logs. */
static int burn_kind(void);
static void smith_xp(int xp);
static int smelt_room(void) { return imax(0, TUN.smelt_max - S.sm_iron); }
static int smelt_can(void)                     /* is there anything to load? */
{
    return (S.ore && S.sm_sil < 99 && box_total() >= TUN.smelt_sil_logs) || (smelt_room() && S.ore_bin + S.iron >= imax(1, TUN.smelt_ore) && box_total() >= TUN.smelt_logs);
}
static void smelt_burn(int logs) { while (logs-- > 0 && box_total() > 0) (*box_of(burn_kind()))--; }
__attribute__((noinline)) static void smelt_a(void)
{
    SB b = sb(R.msg, sizeof R.msg);
    if (S.got_iron || S.got_sil) {
        ss(&b, "TOOK ");
        if (S.got_iron) { si(&b, S.got_iron); ss(&b, " IRON"); }
        if (S.got_sil) { if (S.got_iron) ss(&b, " + "); si(&b, S.got_sil); ss(&b, " SILVER"); }
        S.bars = (uint16_t)imin(999, S.bars + S.got_iron); S.silver = (uint8_t)imin(99, S.silver + S.got_sil);
        int xp = S.got_iron * TUN.smelt_xp + S.got_sil * TUN.smelt_sil_xp;
        S.got_iron = S.got_sil = 0;
        S.face = -1; sfx(SFX_CATCH, 3); R.dirty = 1;
        smith_xp(xp);
        return;
    }
    int put = S.iron, ns = 0, ni = 0;
    S.ore_bin = (uint16_t)imin(999, S.ore_bin + S.iron); S.iron = 0;
    while (S.ore && S.sm_sil < 99 && box_total() >= TUN.smelt_sil_logs) { S.ore--; S.sm_sil++; ns++; smelt_burn(TUN.smelt_sil_logs); }
    while (smelt_room() && S.ore_bin >= imax(1, TUN.smelt_ore) && box_total() >= TUN.smelt_logs) { S.ore_bin = (uint16_t)(S.ore_bin - imax(1, TUN.smelt_ore)); S.sm_iron++; ni++; smelt_burn(TUN.smelt_logs); }
    if (ns + ni) {
        ss(&b, "SMELTING ");
        if (ns) { si(&b, ns); ss(&b, " SILVER"); }
        if (ni) { if (ns) ss(&b, " + "); si(&b, ni); ss(&b, " IRON"); }
        ss(&b, ": "); dur(&b, smelt_wait());
    } else if (S.ore || (smelt_room() && S.ore_bin >= imax(1, TUN.smelt_ore))) { ss(&b, "THE FURNACE NEEDS "); si(&b, S.ore ? TUN.smelt_sil_logs : TUN.smelt_logs); ss(&b, " LOGS"); if (!put) { sfx(SFX_BAD, 2); return; } }
    else if (put) { ss(&b, "BOG IRON IN THE BASKET: "); si(&b, S.ore_bin); }
    else if (smelt_on()) { ss(&b, "THE SMELTING TAKES "); dur(&b, smelt_wait()); return; }
    else { ss(&b, "ONE IRON TAKES "); si(&b, TUN.smelt_ore); ss(&b, " BOG IRON. YOU HAVE "); si(&b, S.ore_bin); sfx(SFX_BAD, 2); return; }
    set_px(SMITH_X + 48); S.face = -1;
    sfx(SFX_LOG, 2);
    R.dirty = 1;
    start_act(ACT_SMELT, &SPR_a_addlog, 900);
}
static int at_anvil(int x) { return at_smith(x) && x >= FORGE_X; }
static int forge_lit(void) { return R.craft_open == 3 || R.act == ACT_FORGE || (R.forge_at && R.now - R.forge_at < 20000u); }   /* the hearth burns while you forge, and a while after */
/* The worm room (Silver, Dec 23: "a worm growing room that needs bones to feed the worms"): a feeding of
 * wroom_bones bones grows wroom_worms worms, one after another, wroom_min minutes each (Silver, Dec 26; until then all
 * within an hour of the last feeding), also while the game is off (sim_minute). A takes the grown ones, and with none to take it feeds the bed, tap after tap: it holds any number
 * (Silver, Dec 26; it was 25). Without bones nothing grows, but nothing dies either. */
static int wbed_wait(void) { return S.wgrow ? imax(0, S.wgrow * TUN.wroom_min - S.wgrow_min) : 0; }   /* minutes till all the fed ones have grown */
static void wbed_feed(int n, int fat, int what)      /* n more worms to grow, fat ones or not, after those already growing; what he throws in: 0 bones, 1 bone meal, else the fish */
{
    if (fat) S.bed_fat = (uint8_t)imin(255, S.bed_fat + n);
    if (!S.wgrow) S.wgrow_min = 0;
    S.wgrow = (uint16_t)imin(65535, S.wgrow + n);
    set_px(WBED_X + 59); S.face = -1;
    SB b = sb(R.msg, sizeof R.msg);
    si(&b, S.wgrow); ss(&b, fat && S.bed_fat >= S.wbed + S.wgrow ? " FAT WORMS IN " : " WORMS IN "); dur(&b, wbed_wait());
    sfx(SFX_LOG, 2);
    R.dirty = 1;
    start_act(ACT_FARM, &SPR_a_addlog, (uint32_t)imax(200, TUN.wfeed_ms));
}
/* A fish feeds the bed too (Silver, Dec 24), a little better than bones: raw, cooked or burnt, picked in the pack.
 * wbed_fish: at the bed, so A in the pack gives the fish to the worms and eats nothing. */
static int fish_bones(int k);
static int fish_food_min(int f);
static int first_raw(void);
static void pack_pick(int i);
static int fish_worms(int k) { return TUN.wroom_fish + fish_bones(k); }
static int wbed_fish(void) { return zone() == Z_LOW && at_wbed(px()); }
static int heap_fish(void) { return zone() == Z_WOODS && at_compost(px()) && !worms_left(); }   /* the same at the compost pile, empty or fed (Silver, Dec 25) */
/* A fish is a fish (Dec 25, from the players), however it was made: the worms, the compost pile, the bear and the
 * werewolf take any. The one to give away first: burnt, then raw, cooked, smoked or dried, the smallest of
 * them, and a salmon last of all, as the werewolf wants one; -1 = none. */
static int spare_fish(void)
{
    int best = -1, g = 0;
    for (int i = 0; i < S.npack; i++) {
        const Item *it = &S.pack[i];
        int w = it->g[0] | it->g[1] << 8;
        if (!w) w = fish_food_min(item_fish(it->k));   /* as in raw_big */
        w += (it->k == IT_B ? 0 : item_fish(it->k) == F_SALMON ? 4 : is_raw(it->k) ? 1 : is_cooked(it->k) ? 2 : 3) << 20;
        if (best < 0 || w < g) { g = w; best = i; }
    }
    return best;
}
static int salmon_at(void)                 /* a salmon in the pack, a raw one first; -1 = none */
{
    int i = find_item(IT_AR);
    if (i < 0) i = find_item(IT_AC);
    if (i < 0) i = find_item(IT_AS);
    return i < 0 ? find_item((uint8_t)dried_of(F_SALMON)) : i;
}
static void wbed_up(void)
{
    if (spare_fish() < 0) { say("NO FISH FOR THE WORMS"); sfx(SFX_BAD, 2); return; }
    R.show_pack = 1; R.walking = 0; R.auto_dir = 0; R.run = 0;
    pack_pick(spare_fish());
}
static void compost_feed(int n, int fat);
static void wbed_give(int i)
{
    int k = S.pack[i].k;
    remove_item(i);
    if (heap_fish()) compost_feed(TUN.worm_dig, 0); else wbed_feed(fish_worms(k), 0, k);
    if (spare_fish() < 0) { R.show_pack = 0; R.pack_card = 0; }   /* no more fish: back to the bed */
    else R.pack_sel = (uint8_t)(i < S.npack ? i : spare_fish());
}
__attribute__((noinline)) static void wbed_a(void)
{
    SB b = sb(R.msg, sizeof R.msg);
    int n = imin(S.wbed, WORMS_MAX - S.worms);
    if (S.wbed && n <= 0) { ss(&b, "YOU HAVE PLENTY OF WORMS"); return; }
    int meal = !n && S.bonemeal && S.bed_fat + TUN.meal_worms <= 255;
    if (!n && !meal && S.bones < TUN.wroom_bones) { ss(&b, "THE WORMS EAT "); si(&b, TUN.wroom_bones); ss(&b, " BONES"); sfx(SFX_BAD, 2); return; }
    set_px(WBED_X + 59); S.face = -1;
    R.dirty = 1;
    if (n) {
        int fat = imin(n, bed_fat());
        S.wbed = (uint16_t)(S.wbed - n); S.bed_fat = (uint8_t)(S.bed_fat - fat); worms_add(n, fat);
        ss(&b, "WORMS FOR THE KIRP: "); si(&b, S.worms);
        if (S.fat) { ss(&b, ", FAT: "); si(&b, S.fat); }
        sfx(SFX_CATCH, 2);
        start_act(ACT_FARM, &SPR_a_dig, (uint32_t)imax(200, TUN.worm_ms));
        return;
    }
    if (meal) { S.bonemeal--; wbed_feed(TUN.meal_worms, 1, 1); return; }
    S.bones = (uint16_t)(S.bones - TUN.wroom_bones);
    wbed_feed(TUN.wroom_worms, 0, 0);
}
/* The aquarium (Silver): A lets the jars' fish into the tank, else feeds the hungry ones a worm each, else its sign
 * goes through the six. A full-grown fish carried goes back in only when there is nothing else to do. */
enum { TA_IN, TA_FEED, TA_BACK, TA_LOOK };
static int tank_does(void) { return jars_new() ? TA_IN : S.worms && tank_count(1) ? TA_FEED : jars() ? TA_BACK : TA_LOOK; }
__attribute__((noinline)) static void tank_a(void)
{
    int does = tank_does();
    if (does != TA_LOOK) { set_px(TANK_X0 - 6); S.face = 1; }
    if (does == TA_FEED) {
        say("WORMS FOR THE FISH...");
        start_act(ACT_FEED, &SPR_a_addlog, 1100);
        return;
    }
    if (does != TA_LOOK) {
        for (int i = 0; i < NLEG; i++) {
            if (S.jar[i]) { S.tank[i] = (uint8_t)(S.jar[i] == 2 ? leg_worms() + 1 : 1); S.fed_at[i] = 0; }
            S.jar[i] = 0;
        }
        R.splash_at = R.now | 1; R.act_flag = 0; R.dirty = 1;
        say("IN YOU GO...");
        start_act(ACT_RELEASE, &SPR_a_addlog, 900);
        SFX(SFX_PLOP);
        return;
    }
    R.leg_show = (uint8_t)(R.leg_show % NLEG + 1);
    int k = R.leg_show - 1;
    SB b = sb(R.msg, sizeof R.msg);
    si(&b, k + 1); ss(&b, "/"); si(&b, NLEG); ss(&b, " ");
    if (S.tank[k]) {
        ss(&b, LEG_NAME[k]);
        if (leg_full(k)) ss(&b, " WANTS OUT");
        else { ss(&b, ", ATE "); si(&b, S.tank[k] - 1); ss(&b, "/"); si(&b, leg_worms()); }
    }
    else if (S.freed >> k & 1) { ss(&b, LEG_NAME[k]); ss(&b, " IS FREE"); }
    else ss(&b, k < NLEG_LAKE ? "??? KIRP, LAKE" : "??? KIRP, RIVER");
    sfx(SFX_LOG, 1);
}
/* A worm for every hungry fish, the most grown first if there are too few. */
__attribute__((noinline)) static void feed_finish(void)
{
    int n = 0, grew = -1;
    while (S.worms) {
        int k = -1;
        for (int i = 0; i < NLEG; i++) if (leg_hungry(i) && (k < 0 || S.tank[i] > S.tank[k])) k = i;
        if (k < 0) break;
        int size = leg_size(k);
        S.worms--; S.fat = (uint16_t)imin(S.fat, S.worms);   /* the plain ones first */
        S.tank[k]++; S.fed_at[k] = imax(1, S.t); n++;
        if (leg_size(k) != size && (grew < 0 || leg_full(k))) grew = k;
    }
    SB b = sb(R.msg, sizeof R.msg);
    if (grew >= 0) { ss(&b, LEG_NAME[grew]); ss(&b, leg_full(grew) ? " WANTS OUT" : " GREW!"); SFX(SFX_LEVEL); }
    else { ss(&b, "FISH FED: "); si(&b, n); SFX(SFX_DONE); }
    R.dirty = 1;
}
/* DOWN at the tank: a full-grown fish into a jar, the one its sign names first. */
__attribute__((noinline)) static void tank_take(void)
{
    int k = R.leg_show ? R.leg_show - 1 : 0;
    for (int i = 0; i < NLEG && !leg_full(k); i++) k = (k + 1) % NLEG;
    if (!leg_full(k)) { say(tank_count(0) ? "THE FISH ARE STILL SMALL" : "THE TANK IS EMPTY"); return; }
    if (S.npack >= pack_cap()) { say("PACK FULL"); return; }
    S.tank[k] = 0; S.jar[k] = 2;
    set_px(TANK_X0 - 6); S.face = 1;
    R.leg_show = (uint8_t)(k + 1); R.splash_at = R.now | 1; R.act_flag = 1; R.dirty = 1;
    say("INTO THE JAR...");
    start_act(ACT_RELEASE, &SPR_a_addlog, 900);
    SFX(SFX_PLOP);
}
/* A at a hole in its own water: off it goes. */
static void leg_free(int k, int hx)
{
    S.jar[k] = 0; S.freed = (uint8_t)(S.freed | 1 << k);
    S.face = hx >= px() ? 1 : -1;
    set_px(hx - 12 * S.face);
    R.leg_show = (uint8_t)(k + 1); R.act_flag = 2; R.dirty = 1;
    say("OFF YOU GO...");
    start_act(ACT_RELEASE, &SPR_a_addlog, 1500);
}
static int at_bed(int x) { return x < HATCH_X - 8 && x >= LOW_X && lroom_dig_at(x) < 0; }   /* on the lower floor, left of the ladder */
/* The radio room: dug like the others (A shows the cost, A again digs), but at the core's right wall. */
static void radio_dig(void)
{
    SB b = sb(R.msg, sizeof R.msg);
    if (S.radio == 2) { ss(&b, "DIGGING"); return; }
    RoomInfo r = {"RADIO ROOM", (uint8_t)TUN.radio_spruce, (uint8_t)TUN.radio_pine, 0, 0};
    if (!room_logs_ok(&r)) { ss(&b, r.name); ss(&b, ": NEED "); room_cost(&b, &r); sfx(SFX_BAD, 2); R.dig_ask = 0; return; }
    if (!dig_sure(DF_RADIO)) {
        ss(&b, r.name); ss(&b, " "); room_cost(&b, &r); ss(&b, "A:DIG");
        return;
    }
    room_pay(&r);
    S.radio = 2;
    set_px(RADIO_X - 6); S.face = 1;
    ss(&b, "DIGGING THE "); ss(&b, r.name); ss(&b, "...");
    sfx(SFX_CHOP, 1);
    start_act(ACT_DIG, &SPR_a_chop, (uint32_t)imax(600, TUN.dig_anim_ms));
}
/* The puskar room (Silver: vodka from potatoes, its own stove and chimney). A with potatoes
 * and a log lights the still; it runs still_min game minutes (also while the game is off),
 * then A takes the bottle. Only A on its card in the pack (after the fish) drinks one (Silver, Dec 23:
 * DOWN no longer does). */
static int still_on(void) { return S.still_until && S.t < S.still_until; }
static void still_a(void)
{
    SB b = sb(R.msg, sizeof R.msg);
    if (still_on()) { ss(&b, "PUSKAR READY IN "); hm(&b, S.still_until - S.t); return; }
    if (S.still_until) {
        S.still_until = 0;
        int n = S.still_n ? S.still_n : 1 + S.still_tier;
        S.still_n = 0;
        S.puskar = (uint8_t)imin(99, S.puskar + n);
        if (n > 1) { ss(&b, "GOT "); si(&b, n); ss(&b, " BOTTLES OF PUSKAR!"); }
        else ss(&b, "GOT A BOTTLE OF PUSKAR!");
        sfx(SFX_CATCH, 4);
        R.dirty = 1;
        return;
    }
    if (S.potatoes < TUN.still_spuds || box_total() <= 0 || S.water < WATER_FULL) {   /* Silver: and a full bucket of water */
        ss(&b, "NEED "); si(&b, TUN.still_spuds); ss(&b, " SPUDS, LOG, WATER"); sfx(SFX_BAD, 2); return;
    }
    /* Silver: a bottle always takes still_spuds potatoes; the upgraded still makes more at once, as far as they last */
    int n = 1;
    while (n < 1 + S.still_tier && S.potatoes >= (n + 1) * TUN.still_spuds) n++;
    S.still_n = (uint8_t)n;
    S.potatoes = (uint16_t)(S.potatoes - n * TUN.still_spuds);
    S.water = (uint8_t)(S.water - WATER_FULL);    /* a big bucket keeps the rest */
    int k = burn_kind();
    (*box_of(k))--;
    S.still_until = S.t + imax(1, TUN.still_min);
    set_px(room_x(RM_STILL) + 30); S.face = -1;
    if (n > 1) { ss(&b, "DISTILLING "); si(&b, n); ss(&b, " BOTTLES"); }
    else ss(&b, "DISTILLING PUSKAR...");
    sfx(SFX_LOG, 2);
    start_act(ACT_STILL, &SPR_a_still, 1600);      /* Silver: its own animation */
    R.dirty = 1;
}
static int drink(void)
{
    if (!S.puskar) return 0;
    /* Silver: with a heart missing, or (Dec 23) tired: it fills the energy, so not wasted on a nearly full bar */
    if (S.hp >= hp_max() && S.energy >= TUN.puskar_below * ENERGY_ONE) { say("NOT HURT OR TIRED. KEEP THE PUSKAR"); return 1; }
    S.puskar--;
    int h0 = S.hp, e0 = S.energy / ENERGY_ONE;
    S.energy = imin(ENERGY_MAX, S.energy + TUN.puskar_energy * ENERGY_ONE);
    S.hp = (int8_t)imin(hp_max(), S.hp + TUN.puskar_hearts);           /* 2 at once (resting also brings hearts back, slowly) */
    SB b = sb(R.msg, sizeof R.msg);
    ss(&b, "DRANK PUSKAR. +");
    if (S.hp > h0) { si(&b, S.hp - h0); ss(&b, S.hp - h0 == 1 ? " HEART" : " HEARTS"); ss(&b, " +"); }
    si(&b, S.energy / ENERGY_ONE - e0); ss(&b, " ENERGY");
    sfx(SFX_EAT, 5);
    start_act(ACT_EAT, &SPR_a_eat, 960);
    R.dirty = 1;
    return 1;
}
/* Kalev's thermos (Silver, Dec 24: a free energy refill every hour): hot tea fills the energy, then the
 * thermos is empty for thermos_min, also while the game is off. A on its card in the pack drinks. */
static void drink_tea(void)
{
    if (S.thermos > 1) { SB b = sb(R.msg, sizeof R.msg); ss(&b, "THE THERMOS IS FULL IN "); dur(&b, S.thermos - 1); return; }
    if (S.energy >= TUN.puskar_below * ENERGY_ONE) { say("NOT TIRED. KEEP THE TEA"); return; }
    S.energy = ENERGY_MAX;
    S.thermos = (uint8_t)(1 + iclamp(TUN.thermos_min, 0, 254));
    say("HOT TEA! FULL ENERGY");
    sfx(SFX_EAT, 5);
    start_act(ACT_EAT, &SPR_a_eat, 960);
    R.dirty = 1;
}
/* Fish cellar: A stores every fish in the pack that is cooked or smoked; the raw ones stay in
 * the pack for the stove, burnt ones too (Silver, Dec 22). UP opens it and A takes out the fish you
 * pick. Food does not go bad in the cellar. */
static int first_raw(void);
static void cellar_store(void)
{
    int n = 0;
    for (int i = S.npack - 1; i >= 0 && S.ncellar < cellar_cap(); i--) {
        Item it = S.pack[i];
        if (is_raw(it.k) || it.k == IT_B) continue;
        cellar_add(&it, S.t - it.made);
        remove_item(i); n++;
    }
    SB b = sb(R.msg, sizeof R.msg);
    if (!n) { ss(&b, !S.npack ? "NOTHING TO STORE" : S.ncellar >= cellar_cap() ? "THE CELLAR IS FULL" : first_raw() >= 0 ? "COOK IT FIRST" : "NOTHING TO STORE"); return; }
    ss(&b, "STORED "); si(&b, n); ss(&b, " FISH. "); si(&b, S.ncellar); ss(&b, "/"); si(&b, cellar_cap());
    sfx(SFX_LOG, 2);
    R.dirty = 1;
}
/* UP at the cellar opens it like the pack (Dec 25: pick which fish to take out), R.show_pack 2: a place for each kind and
 * how many there are, in this order. The first one is what UP used to take at once: the raw and burnt fish left from
 * before the cellar refused them (Silver, Dec 22), then cooked, smoked and dried, the big ones first. */
static const uint8_t PILE_ORDER[] = {IT_SR, IT_AR, IT_QR, IT_KR, IT_ZR, IT_LR, IT_NR, IT_IR, IT_ER, IT_TR, IT_GR, IT_WR, IT_PR, IT_RR, IT_UR, IT_B,
    IT_SC, IT_AC, IT_QC, IT_KC, IT_ZC, IT_LC, IT_NC, IT_IC, IT_EC, IT_TC, IT_GC, IT_WC, IT_PC, IT_RC, IT_UC, IT_SS, IT_AS, IT_QS, IT_KS, IT_ZS, IT_LS, IT_NS, IT_IS, IT_ES, IT_TS, IT_GS, IT_WS, IT_PS, IT_RS, IT_US,
    IT_SD, IT_D1 + F_SALMON - 1, IT_QD, IT_D1 + F_PIKE - 1, IT_D1 + F_ZANDER - 1, IT_D1 + F_BURBOT - 1, IT_ND, IT_ID, IT_D1 + F_BREAM - 1, IT_D1 + F_TROUT - 1, IT_D1 + F_GRAYLING - 1, IT_D1 + F_WHITEFISH - 1, IT_D1 + F_PERCH - 1, IT_D1 + F_ROACH - 1, IT_D1 + F_RUFF - 1};
#define CELLAR_ROWS 8                  /* rows of places on the screen, it scrolls when there are more */
static int cellar_piles(uint8_t *kind, uint8_t *n)     /* the kinds down there and how many of each; both NITEMS long */
{
    uint8_t c[NITEMS];
    int m = 0;
    mset(c, 0, sizeof c);
    for (int i = 0; i < S.ncellar; i++) if (S.cellar[i].k < NITEMS) c[S.cellar[i].k]++;
    for (int o = 0; o < (int)sizeof PILE_ORDER; o++) if (c[PILE_ORDER[o]]) { kind[m] = PILE_ORDER[o]; n[m++] = c[PILE_ORDER[o]]; }
    return m;
}
static int cellar_at(int k) { for (int i = 0; i < S.ncellar; i++) if (S.cellar[i].k == k) return i; return -1; }   /* the next one of a kind: the longest there */
static const char *item_name(int k);
static void cellar_pick(int p)
{
    uint8_t k[NITEMS], n[NITEMS];
    int m = cellar_piles(k, n);
    if (!m) { R.show_pack = 0; R.pack_card = 0; say("THE CELLAR IS EMPTY"); return; }
    R.show_pack = 2; R.pack_card = 1; R.pack_sel = (uint8_t)iclamp(p, 0, m - 1);
    say(item_name(k[R.pack_sel]));
}
static void cellar_open(void) { R.walking = 0; R.auto_dir = 0; R.run = 0; cellar_pick(0); }
static void cellar_take(int k)
{
    int i = cellar_at(k);
    if (i < 0) return;
    if (S.npack >= pack_cap()) { say("PACK FULL"); sfx(SFX_BAD, 2); return; }
    Item it = cellar_item(i);
    cellar_remove(i);
    it.made = S.t - it.made;
    S.pack[S.npack++] = it;
    cellar_pick(R.pack_sel);           /* the last of its kind: the next one moves into its place */
    SB b = sb(R.msg, sizeof R.msg); ss(&b, "TOOK A FISH. "); si(&b, S.ncellar); ss(&b, " LEFT");
    sfx(SFX_LOG, 2);
    R.dirty = 1;
}
static void cellar_input(uint32_t pr)
{
    uint8_t k[NITEMS], n[NITEMS];
    int m = cellar_piles(k, n), i = imin(R.pack_sel, m - 1);     /* the mice may have been here meanwhile */
    if ((pr & BTN_B) || !m) { R.show_pack = 0; R.pack_card = 0; R.msg[0] = 0; return; }
    if (pr & BTN_LEFT) cellar_pick(i - 1);
    if (pr & BTN_RIGHT) cellar_pick(i + 1);
    if (pr & BTN_UP) cellar_pick(i - PACK_COLS >= 0 ? i - PACK_COLS : i);
    if (pr & BTN_DOWN) cellar_pick(i / PACK_COLS < (m - 1) / PACK_COLS ? i + PACK_COLS : i);
    if ((pr & BTN_A) && !busy()) cellar_take(k[i]);
}

/* ------------------------------------------------------------------ actions */
/* Silver (Dec 17): animations felt slow. Every action's phases (and their animation, see
 * anim_at) run at act_pct() % of the speed written here: TUN.act_speed_pct, landing a fish a little slower. */
static void darkest_update(void);
static void night_init(void);
static void night_luts(void);
static int act_pct(void)
{
    int pct = imax(10, TUN.act_speed_pct);
    return R.act == ACT_LAND ? imax(10, pct * 100 / imax(10, TUN.land_time_pct)) : pct;
}
static void start_phase(const Sprite *anim, uint32_t ms)
{
    R.act_anim = anim; R.phase_ms = ms * 100 / (uint32_t)act_pct(); R.phase_start = R.now;
}
static void start_act(int act, const Sprite *anim, uint32_t ms)
{
    switch (act) {                   /* the actions with no sound of their own where they start */
    case ACT_SETLINE: SFX(SFX_PLOP); break;
    case ACT_LAND: SFX(SFX_REEL); break;
    case ACT_COOK: case ACT_SAUNA: SFX(SFX_SIZZLE); break;
    case ACT_ADDLOG: SFX(SFX_FIRE); break;
    case ACT_CLIMB_UP: case ACT_CLIMB_DOWN: SFX(SFX_RUNGS); break;
    case ACT_WATER: SFX(SFX_GLUG); break;
    default: break;
    }
    R.act = (uint8_t)act; R.phase = 0; R.act_start = R.now; R.climb_low = 0;
    start_phase(anim, ms);
    R.dirty = 1;
}

/* A raw fish in the pack: small ones first. */
static int first_raw(void)
{
    static const uint8_t ORDER[] = {IT_UR, IT_PR, IT_RR, IT_WR, IT_GR, IT_TR, IT_ER, IT_IR, IT_NR, IT_LR, IT_ZR, IT_KR, IT_QR, IT_AR, IT_SR};
    for (int o = 0; o < (int)sizeof ORDER; o++) { int i = find_item(ORDER[o]); if (i >= 0) return i; }
    return -1;
}
static int cook_xp_of(int f)
{
    switch (f) {
    case F_PIKE: return TUN.cook_pike_xp; case F_TROUT: return TUN.cook_trout_xp; case F_ROACH: return TUN.cook_roach_xp;
    case F_BURBOT: return TUN.cook_burbot_xp; case F_RUFF: return TUN.cook_ruff_xp; case F_BREAM: return TUN.cook_bream_xp;
    case F_ZANDER: return TUN.cook_zander_xp; case F_GRAYLING: return TUN.cook_grayling_xp; case F_SALMON: return TUN.cook_salmon_xp; case F_WHITEFISH: return TUN.cook_whitefish_xp; case F_IDE: return TUN.cook_ide_xp; case F_ASP: return TUN.cook_asp_xp; case F_EEL: return TUN.cook_eel_xp; case F_WELS: return TUN.cook_wels_xp; default: return TUN.cook_perch_xp;
    }
}
static int fish_xp_of(int f)
{
    switch (f) {
    case F_PIKE: return TUN.pike_xp; case F_TROUT: return TUN.trout_xp; case F_ROACH: return TUN.roach_xp;
    case F_BURBOT: return TUN.burbot_xp; case F_RUFF: return TUN.ruff_xp; case F_BREAM: return TUN.bream_xp;
    case F_ZANDER: return TUN.zander_xp; case F_GRAYLING: return TUN.grayling_xp; case F_SALMON: return TUN.salmon_xp; case F_WHITEFISH: return TUN.whitefish_xp; case F_IDE: return TUN.ide_xp; case F_ASP: return TUN.asp_xp; case F_EEL: return TUN.eel_xp; case F_WELS: return TUN.wels_xp; default: return TUN.perch_xp;
    }
}
/* Size range of a kind (cm, before the far-ice bonus) and its cooked food in minutes of warm drain. */
static void fish_cm_range(int f, int *lo, int *hi)
{
    switch (f) {
    case F_PIKE: *lo = TUN.pike_cm_lo; *hi = TUN.pike_cm_hi; break;
    case F_TROUT: *lo = TUN.trout_cm_lo; *hi = TUN.trout_cm_hi; break;
    case F_ROACH: *lo = TUN.roach_cm_lo; *hi = TUN.roach_cm_hi; break;
    case F_BURBOT: *lo = TUN.burbot_cm_lo; *hi = TUN.burbot_cm_hi; break;
    case F_RUFF: *lo = TUN.ruff_cm_lo; *hi = TUN.ruff_cm_hi; break;
    case F_BREAM: *lo = TUN.bream_cm_lo; *hi = TUN.bream_cm_hi; break;
    case F_ZANDER: *lo = TUN.zander_cm_lo; *hi = TUN.zander_cm_hi; break;
    case F_GRAYLING: *lo = TUN.grayling_cm_lo; *hi = TUN.grayling_cm_hi; break;
    case F_SALMON: *lo = TUN.salmon_cm_lo; *hi = TUN.salmon_cm_hi; break;
    case F_WHITEFISH: *lo = TUN.whitefish_cm_lo; *hi = TUN.whitefish_cm_hi; break;
    case F_IDE: *lo = TUN.ide_cm_lo; *hi = TUN.ide_cm_hi; break;
    case F_ASP: *lo = TUN.asp_cm_lo; *hi = TUN.asp_cm_hi; break;
    case F_EEL: *lo = TUN.eel_cm_lo; *hi = TUN.eel_cm_hi; break;
    case F_WELS: *lo = TUN.wels_cm_lo; *hi = TUN.wels_cm_hi; break;
    default: *lo = TUN.perch_cm_lo; *hi = TUN.perch_cm_hi; break;
    }
}
/* -1: undersized, in the lowest under_pct % of its kind's usual sizes; 1: oversized, longer than those (Silver, Dec 26) */
static int hold_ms(void) { return imax(1, R.catch_size || R.catch_rec ? TUN.keep_ms : TUN.keep_mid_ms); }   /* how long the catch and its card stay: a usual one goes sooner (Silver, Dec 26) */
static int size_class(int f, int cm)
{
    int lo, hi;
    fish_cm_range(f, &lo, &hi);
    return cm > hi ? 1 : cm * 100 < lo * 100 + (hi - lo) * TUN.under_pct ? -1 : 0;
}
static int fish_food_min(int f)
{
    switch (f) {
    case F_PIKE: return TUN.pike_food_min; case F_TROUT: return TUN.trout_food_min; case F_ROACH: return TUN.roach_food_min;
    case F_BURBOT: return TUN.burbot_food_min; case F_RUFF: return TUN.ruff_food_min; case F_BREAM: return TUN.bream_food_min;
    case F_ZANDER: return TUN.zander_food_min; case F_GRAYLING: return TUN.grayling_food_min; case F_SALMON: return TUN.salmon_food_min; case F_WHITEFISH: return TUN.whitefish_food_min; case F_IDE: return TUN.ide_food_min; case F_ASP: return TUN.asp_food_min; case F_EEL: return TUN.eel_food_min; case F_WELS: return TUN.wels_food_min; default: return TUN.perch_food_min;
    }
}
/* Every kind is held up the same way (SPR_a_hold, Silver): ct_hold() hangs it from the angler's raised hand. Roach and burbot pile like perch and pike in the cellar. */
static int fish_ok(int f) { return f > 0 && f < NFISH ? f : F_PERCH; }
/* Online records (Silver): the name as a C string without the trailing spaces. */
/* Nobody is asked for a name (Silver, Dec 22): a new player gets a random one, like KALEV or SUVEL.
 * NAME in the clothes corner changes it. Two syllables and an end, picked so none makes a rude word. */
static void name_random(void)
{
    uint32_t h = S.wx_seed >> 16;         /* the seed's well mixed half */
    mcpy(S.name, &"KALUMETORATESALIHEJONETAMASURIVE"[(h & 15) * 2], 2);
    mcpy(S.name + 2, &"LERIMANOVAVITILOREMINELAVERUMOSE"[(h >> 4 & 15) * 2], 2);
    S.name[4] = "NSRLKTMV"[h >> 8 & 7];
    R.dirty = 1;
}
static void name_str(char *out)
{
    int n = 5;
    while (n && (S.name[n - 1] == ' ' || !S.name[n - 1])) n--;
    mcpy(out, S.name, (uint32_t)n); out[n] = 0;
}
/* Nothing goes online from an edited save, nor from the made-up winter an old cached page plays when it can't read
 * the newer save: the lists would take that one for the player's new winter and the real one for ended. */
static int off_air(void) { return S.tampered || R.save_newer; }
static void send_record(int f)
{
    char nm[6];
    name_str(nm);
    if (off_air()) return;
    if (nm[0] && *ever_g(f)) plat_send_record(f, nm, *ever_cm(f), *ever_g(f));
}
/* This week's biggest fish (Silver, Dec 26): every fish landed; the page keeps the week's heaviest and sends that. */
static void send_catch(int f)
{
    char nm[6];
    name_str(nm);
    if (!off_air() && nm[0] && R.fish_g > 0) plat_send_catch(f, nm, R.fish_cm, (uint32_t)R.fish_g);
}
static void name_open(void)
{
    R.name_open = 1; R.name_pos = 0; R.walking = 0; R.code_mode = 0;
    mcpy(R.name_ed, S.name, sizeof S.name);
}
/* A winter's id in the online tables. wx_seed is always odd: after the second chance the winter is a new, even
 * one there, so the harsh result up to the death stays and the server never has to revive an ended winter. */
static uint32_t winter_id(void) { return S.second ? S.wx_seed ^ 1u : S.wx_seed; }
static void send_bear(void)
{
    char nm[6];
    name_str(nm);
    if (off_air()) return;
    if (nm[0] && S.bear_min) plat_send_bear(winter_id(), nm, S.mode % 3, S.bear_min);
}
static void send_were(void)
{
    char nm[6];
    name_str(nm);
    if (off_air()) return;
    if (nm[0] && S.were_min) plat_send_were(winter_id(), nm, S.mode % 3, S.were_min);
}
static void send_respect(void)
{
    char nm[6];
    name_str(nm);
    if (off_air()) return;
    if (nm[0] && S.respect) plat_send_respect(nm, S.respect);
}
static void online_sync(void) { for (int f = F_PERCH; f < NFISH; f++) send_record(f); send_bear(); send_were(); send_respect(); R.winter_sent = -100000; }
/* When this winter ends if you don't come back (Silver, Dec 22: the hiscores should know a player who died
 * with the game closed): the same minutes catch_up() would run, on a copy. No chance in sim_minute(), so
 * it is what you will find when you open the game. Winter minutes at the death, 0 = not within MAX_CATCHUP. */
static int32_t winter_dies(void)
{
    int32_t at = 0;
#ifndef KALAMEES_DEV                             /* the dashboard samples every sim_minute */
    Save s0;
    uint8_t r0[sizeof R];
    SimOut o = {0, 0, 0, 0, 0, 0, 0, 0, 0};
    mcpy(&s0, &S, sizeof S); mcpy(r0, &R, sizeof R);
    S.px = (int16_t)(R.pxf >> 8);
    R.catching = 1;
    for (int32_t i = 0; i < MAX_CATCHUP && !S.dead; i++) { S.clock += SEC_PER_MIN; sim_minute(&o); }
    if (S.dead) at = S.t - S.born;
    mcpy(&S, &s0, sizeof S); mcpy(&R, r0, sizeof R);
#endif
    return at;
}
/* This winter to the longest-winter tables (Silver): every 15 game minutes while it lasts, once when it ends. */
static void send_winter(void)
{
    char nm[6];
    name_str(nm);
    if (off_air()) return;
    if (!nm[0] || !plat_online()) return;
    R.winter_dies = S.dead ? 0 : winter_dies();
    plat_send_winter(winter_id(), nm, S.hard_all ? 2 : S.mode % 3, hardcore() ? 2 : S.hard_all, S.t - S.born, !S.dead, R.winter_dies);
    R.winter_sent = S.t;
}
/* The game is put away: the lists get the newest forecast. Phones say so twice, one is enough. */
static void winter_away(void)
{
    if (S.dead || !plat_online() || (R.winter_sent == S.t && R.winter_dies == winter_dies())) return;
    send_winter();
}
static void winter_online(void)
{
    if (S.dead) { if (!R.winter_dead_sent) { send_winter(); R.winter_dead_sent = 1; } }
    else if (S.t - R.winter_sent >= 15) send_winter();
}   /* records from before the name, and a new name */

static int wx_now(void);
static int task_fits(const Item *it);
static void task_say(SB *b);
static int roe_in(int cm) { return 1 + (cm >= 80) + (cm >= 100); }   /* Silver: a salmon has roe to eat, more in a bigger one */
/* A fish landed by hand or off a line, R.fish_cm and R.fish_g: the counts, the records (R.catch_rec) and the online lists. */
static void count_catch(int f)
{
    int pike = f == F_PIKE, trout = f == F_TROUT;
    if (f == F_PIKE) S.caught_pike++; else if (trout) S.caught_trout++; else if (f == F_ROACH) S.caught_roach++;
    else if (f == F_BURBOT) S.caught_burbot++; else if (f == F_PERCH) S.caught_perch++;
    else if (f == F_RUFF) S.caught_ruff++; else if (f == F_BREAM) S.caught_bream++; else if (f == F_ZANDER) S.caught_zander++; else if (f == F_GRAYLING) S.caught_grayling++;
    else if (f == F_SALMON) S.caught_salmon++; else if (f == F_WHITEFISH) S.caught_whitefish++; else if (f >= F_EEL) S.caught_deep[f - F_EEL]++; else if (f >= F_IDE) S.caught_black[f - F_IDE]++;
    uint16_t *bc = f == F_ROACH ? &S.best_roach_cm : f == F_BURBOT ? &S.best_burbot_cm : f == F_RUFF ? &S.best_ruff_cm :
                   f == F_BREAM ? &S.best_bream_cm : f == F_ZANDER ? &S.best_zander_cm : f == F_GRAYLING ? &S.best_grayling_cm : f == F_SALMON ? &S.best_salmon_cm : f == F_WHITEFISH ? &S.best_whitefish_cm : f >= F_EEL ? &S.best_deep_cm[f - F_EEL] : f >= F_IDE ? &S.best_black_cm[f - F_IDE] : 0;
    uint32_t *bg = f == F_ROACH ? &S.best_roach_g : f == F_BURBOT ? &S.best_burbot_g : f == F_RUFF ? &S.best_ruff_g :
                   f == F_BREAM ? &S.best_bream_g : f == F_ZANDER ? &S.best_zander_g : f == F_GRAYLING ? &S.best_grayling_g : f == F_SALMON ? &S.best_salmon_g : f == F_WHITEFISH ? &S.best_whitefish_g : f >= F_EEL ? &S.best_deep_g[f - F_EEL] : f >= F_IDE ? &S.best_black_g[f - F_IDE] : 0;
    {   /* a new record: heavier than the biggest ever of its kind (v30); the first of a kind is not */
        int fk = fish_ok(f);
        R.catch_rec = *ever_g(fk) > 0 && R.fish_g > (int)*ever_g(fk);
        /* top of everyone's list (Silver): needs the server's list, and a save that may be on it */
        char nm[6] = {0}; int wcm = 0; uint32_t wg = 0;
        if (R.fish_g > (int)*ever_g(fk) && !S.tampered && plat_world_record(fk, nm, &wcm, &wg) && R.fish_g > (int)wg) R.catch_rec = 2;
        if (R.fish_g > (int)*ever_g(fk)) { *ever_g(fk) = (uint32_t)R.fish_g; *ever_cm(fk) = (uint16_t)R.fish_cm; send_record(fk); }
        send_catch(fk);
    }
    if (bc) { pike = 2; if (R.fish_g > (int)*bg) { *bg = (uint32_t)R.fish_g; *bc = (uint16_t)R.fish_cm; } }   /* below: neither perch nor pike */
    if (trout) {
        if (R.fish_g > (int)S.best_trout_g) { S.best_trout_g = (uint32_t)R.fish_g; S.best_trout_cm = (uint16_t)R.fish_cm; }
        pike = 2;                       /* below: neither perch nor pike */
    }
    if (pike == 1 && R.fish_g > (int)S.best_pike_g) { S.best_pike_g = (uint32_t)R.fish_g; S.best_pike_cm = (uint16_t)R.fish_cm; }
    if (pike == 0 && R.fish_g > (int)S.best_perch_g) { S.best_perch_g = (uint32_t)R.fish_g; S.best_perch_cm = (uint16_t)R.fish_cm; }
}
static void land_finish(void)
{
    int f = R.flop_kind & 0x7f;
    int l0 = lv(S.fish_xp);
    if (R.leg) {                         /* a legendary one: into a jar, not the pack; no records, it is tiny */
        int k = R.leg - 1;
        S.jar[k] = 1;
        S.fish_xp += TUN.leg_xp;
        say(S.aqua == 1 ? "TAKE IT TO THE AQUARIUM!" : "IN A JAR. IT NEEDS AN AQUARIUM");
        pop_xp(TUN.leg_xp);
        R.catch_leg = R.leg; R.catch_f = (uint8_t)f; R.catch_rec = 0; R.catch_size = 0; R.catch_until = R.now + 5000;
        { SB c = sb(R.catch_sub, sizeof R.catch_sub); si(&c, R.fish_cm); ss(&c, "CM "); weight(&c, R.fish_g); }
        SFX(SFX_LEVEL);
        if (lv(S.fish_xp) > l0) banner("FISHING", lv(S.fish_xp));
        return;
    }
    R.catch_leg = 0; S.thanks -= S.thanks > 0;
    int n0 = S.npack;
    add_item(RAW_OF[f]);
    if (S.npack > n0) {
        Item *it = &S.pack[S.npack - 1];
        int g = imin(65535, R.fish_g);
        it->cm = (uint8_t)imin(255, R.fish_cm); it->g[0] = (uint8_t)g; it->g[1] = (uint8_t)(g >> 8);
    }
    int xp = fish_xp_of(f);
    if (R.land_jig) xp = R.strike ? imax(xp, TUN.afk_xp) : TUN.afk_xp;   /* hands-free: the same for every fish (Silver, Dec 26); a pull never gives less */
    S.fish_xp += xp;
    count_catch(f);
    SB b = sb(R.msg, sizeof R.msg);
    ss(&b, FISH_NAME[f]); ss(&b, " "); si(&b, R.fish_cm); ss(&b, "CM ");
    weight(&b, R.fish_g);
    if (f == F_SALMON) {                 /* the others swim on */
        int roe = roe_in(R.fish_cm);
        S.roe = (uint16_t)imin(999, S.roe + roe); S.salmon_p = wx_now() + 1;
        ss(&b, " +"); si(&b, roe); ss(&b, " ROE");
    }
    if (R.catch_rec) ss(&b, R.catch_rec == 2 ? " TOP OF THE HISCORES!" : " NEW RECORD!");
    if (S.npack > n0 && task_fits(&S.pack[S.npack - 1])) task_say(&b);
    pop_xp(xp);
    R.catch_f = (uint8_t)f; R.catch_size = (int8_t)size_class(f, R.fish_cm); R.catch_until = R.now + (uint32_t)imax(R.catch_rec == 2 ? 6000 : 0, hold_ms());   /* the catch card names it, big */
    { SB c = sb(R.catch_sub, sizeof R.catch_sub); si(&c, R.fish_cm); ss(&c, "CM "); weight(&c, R.fish_g); }
    if (R.catch_rec == 2) SFX(SFX_LEVEL); else sfx(SFX_CATCH, 4);
    if (lv(S.fish_xp) > l0) banner("FISHING", lv(S.fish_xp));
}

static void bottle_finish(void);
static void craft_finish(int u);
static int spoon_finish(void);

/* A at the stove cooks every raw fish in the pack, the heaviest first (Silver, Dec 24), so the water for
 * soup goes to the big ones. B or an arrow stops after the one in the pan: by then it is seen whether it burns. */
static int raw_count(void) { int n = 0; for (int i = 0; i < S.npack; i++) n += is_raw(S.pack[i].k); return n; }
static const uint8_t GK[NFISH] = {135, 135, 63, 95, 140, 60, 120, 156, 93, 105, 100, 90, 140, 100, 20, 70};   /* g = cm^3 * GK / 10000, +-5% */
/* Small fish dry, big ones are smoked (Silver, Dec 26; the weight between them, dry_max_g, is Claude's). One of unknown weight goes by the middle of its kind. */
static int dries(const Item *it)
{
    int f = fish_ok(item_fish(it->k)), g = it->g[0] | it->g[1] << 8, lo, hi;
    if (!g) { fish_cm_range(f, &lo, &hi); int mm = (lo + hi) * 5; g = (int)((int64_t)mm * mm * mm * GK[f] / 10000000); }
    return g <= TUN.dry_max_g;
}
enum { RAW_ANY, RAW_DRY, RAW_SMOKE };
static int raw_for(int what)              /* the heaviest raw fish in the pack, any or one that dries or smokes; -1: none */
{
    int best = -1, g = -1;
    for (int i = 0; i < S.npack; i++) {
        const Item *it = &S.pack[i];
        if (what && is_raw(it->k) && dries(it) != (what == RAW_DRY)) continue;
        int w = it->g[0] | it->g[1] << 8;
        if (!is_raw(it->k)) continue;
        if (!w) w = fish_food_min(item_fish(it->k));   /* size not known (an old save): the kind's food, so they still go in order */
        if (w > g) { g = w; best = i; }
    }
    return best;
}
static int raw_big(void) { return raw_for(RAW_ANY); }
static int cook_fire(void) { return S.under ? S.stove > 0 : tent_warm(); }
/* At home, or on the tent's stove (Silver, Dec 26). There it is only frying: the water for soup is at home. */
static void cook_next(int burnt_last)
{
    int f = item_fish(S.pack[raw_big()].k), left = raw_count() - 1;
    /* Silver: with water in the bucket it is fish soup (a quarter bucket), and soup never burns */
    int soup = S.under && can_soup(), burnt = !soup && rndn(100) < burn_pct();
    if (soup) S.water--;
    R.act_flag = (uint8_t)burnt;
    SB b = sb(R.msg, sizeof R.msg);
    if (burnt_last) { ss(&b, "BURNT IT!"); ss(&b, " "); }
    ss(&b, soup ? "FISH SOUP: " : "FRYING "); ss(&b, FISH_NAME[f]);
    if (left) { ss(&b, ", "); si(&b, left); ss(&b, " LEFT"); } else ss(&b, "...");
    start_act(ACT_COOK, soup ? &SPR_a_soup : burnt ? &SPR_a_cook_burn : &SPR_a_cook, (uint32_t)imax(200, TUN.cook_ms));
    if (burnt_last) sfx(SFX_BAD, 2);
}

/* The lines over the stove and in the smoke sauna: each press hangs one fish (Silver), the heaviest raw one, so the small ones for bait stay to the last. */
static int hung_done(const Item *a, int n) { int c = 0; for (int i = 0; i < n; i++) c += !is_raw(a[i].k); return c; }
static int hung_wait(const Item *a, int n) { int m = 0; for (int i = 0; i < n; i++) if (is_raw(a[i].k)) m = imax(m, a[i].made); return m; }   /* minutes till all are done */
static int dry_can_take(void) { return hung_done(S.dry, S.ndry) && S.npack < pack_cap(); }
static int dry_can_hang(void) { return S.ndry < MAX_DRY && raw_for(RAW_DRY) >= 0; }
static int smoke_can_take(void) { return hung_done(S.smoke, S.nsmoke) && S.npack < pack_cap(); }
static int smoke_can_hang(void) { return S.nsmoke < MAX_SMOKE && raw_for(RAW_SMOKE) >= 0; }
static void take_down(Item *a, uint8_t *cnt, int xp_pct, const char *what)
{
    int n = 0, xp = 0, l0 = lv(S.cook_xp);
    for (int i = 0; i < *cnt && S.npack < pack_cap();) {
        if (is_raw(a[i].k)) { i++; continue; }
        xp += imax(1, cook_xp_of(item_fish(a[i].k)) * xp_pct / 100);
        S.pack[S.npack] = a[i]; S.pack[S.npack++].made = S.t;
        hung_remove(a, cnt, i); n++;
    }
    S.cook_xp += xp; pop_xp(xp);
    SB b = sb(R.msg, sizeof R.msg); ss(&b, "TOOK DOWN "); si(&b, n); ss(&b, what);
    SFX(SFX_DONE);
    if (lv(S.cook_xp) > l0) banner("COOKING", lv(S.cook_xp));
    R.dirty = 1;
}
/* A log into the stove at home by hand: it gives a bit more heat than one the stove takes by itself, and the next one of
 * that wood follows till the stove is hand_fill_pct full (Silver, Dec 26). Above that each press adds one. */
static int hand_heat(int kind) { return log_heat(kind) * TUN.hand_log_pct / 100; }
static void stove_next(void)
{
    int h = hand_heat(R.log_kind);
    (*box_of(R.log_kind))--;
    S.stove = imin(STOVE_MAX, S.stove + h);
    log_msg(h);
    start_act(ACT_ADDLOG, &SPR_a_addlog, 660);
}
static void cook_start(int x)
{
    set_px(x); S.face = -1;
    R.cook_n = R.cook_burnt = R.cook_stop = 0;
    cook_next(0);
}
/* A in the tent, away from its hole: cook on its stove (Silver, Dec 26). Without a hole A drills one,
 * except by the lit stove with raw fish in the pack. */
static int tent_cook_at(int x) { return in_tent(x) && hole_at(x) < 0 && (tent_hole() || (x < TENT_X - 4 && S.tent_heat && raw_big() >= 0)); }
static void tent_cook(void)
{
    if (raw_big() < 0) { say("NO RAW FISH"); return; }
    if (!S.tent_heat) { say("COLD STOVE. ↓:ADD LOG"); return; }
    cook_start(TENT_X - 5);                        /* the pan over the stove; tent_log's place too */
}
static void hang_start(int act, int x)
{
    set_px(x); S.face = -1;
    SB b = sb(R.msg, sizeof R.msg); ss(&b, "HANGING "); ss(&b, FISH_NAME[item_fish(S.pack[raw_for(act == ACT_SMOKE ? RAW_SMOKE : RAW_DRY)].k)]); ss(&b, "...");
    start_act(act, &SPR_a_smoke_hang, (uint32_t)imax(200, TUN.hang_ms));
}
static void dry_up(void)
{
    if (dry_can_take()) { take_down(S.dry, &S.ndry, TUN.dry_xp_pct, " DRIED FISH"); return; }
    if (dry_can_hang()) { hang_start(ACT_HANG, DRY_CX + 20); return; }
    if (hung_done(S.dry, S.ndry)) { say("PACK FULL"); return; }
    if (S.ndry < MAX_DRY && raw_big() >= 0) { say("TOO BIG TO DRY. SMOKE IT"); return; }
    if (!S.ndry) { say("NO RAW FISH TO DRY"); return; }
    if (S.stove <= 0) { say("COLD STOVE: THE FISH WON'T DRY"); return; }
    SB b = sb(R.msg, sizeof R.msg); ss(&b, S.ndry >= MAX_DRY ? "THE LINES ARE FULL. DRY IN " : "DRY IN "); dur(&b, hung_wait(S.dry, S.ndry));
}
/* Smoking, in the smoke sauna (Silver, Dec 25: "should function similar to fish drying"): the same, but a log from the box pays for
 * the next smoke_per_log fish hung, and then they smoke by themselves. */
static void smoke_a(void)
{
    if (smoke_can_take()) { take_down(S.smoke, &S.nsmoke, 100, " SMOKED FISH"); return; }
    if (smoke_can_hang()) {
        if (!S.smoke_paid && box_total() <= 0) { say("SMOKING NEEDS A LOG"); return; }
        hang_start(ACT_SMOKE, SAUNA_X + 46);
        return;
    }
    if (hung_done(S.smoke, S.nsmoke)) { say("PACK FULL"); return; }
    if (S.nsmoke < MAX_SMOKE && raw_big() >= 0) { say("TOO SMALL TO SMOKE. DRY IT"); return; }
    if (!S.nsmoke) { say("NO RAW FISH"); return; }
    SB b = sb(R.msg, sizeof R.msg); ss(&b, S.nsmoke >= MAX_SMOKE ? "THE LINES ARE FULL. SMOKED IN " : "SMOKED IN "); dur(&b, hung_wait(S.smoke, S.nsmoke));
}

static void jig_start(int hi);
#define EARTH_H 0
#define EARTH_Y 60
#define LIFT (TUN.view_lift + EARTH_H)
static int view_cut_h(void);
static int vy(int y);
__attribute__((noinline)) static int vy_row(int y);
static int bark_step(void);
static void land_pose(void);
static void spread_dig(int k);
static void willow_finish(void);
static int iron_step(void);
static void iron_finish(void);
static void gear_lift_finish(void);
static void treasure_finish(void);
/* Digging out the pile (Silver, Dec 25: one animation for the worms and the potatoes): a spadeful for each plant, the
 * nearest first: 0..49, ten a spadeful, which leaves the spade at 7 (spread_dig) and lands at 17. */
static int spread_at(void) { return iclamp((int)((R.now - R.phase_start) * 50 / (uint32_t)imax(1, (int)R.phase_ms)), 0, 49); }
static int plot_fed(int i)                 /* not while its compost is still in the air */
{
    int k = NPLOTS - 1 - i;
    return R.act == ACT_SPREAD && R.swings > k && spread_at() < k * 10 + 17 ? 0 : S.plots[i].fed;
}
static uint32_t forge_ms(void) { return (R.now - R.act_start) * (uint32_t)imax(10, TUN.act_speed_pct) / 100; }   /* into the hammer's strip of 840 ms */
static void act_update(void)
{
    if (R.act == ACT_MINE) {         /* every blow of the 1.2 s swing rings */
        int n = (int)(((R.now - R.act_start) * (uint32_t)imax(10, TUN.act_speed_pct) / 100 + 1200 - 850) / 1200);
        if (n > R.swings) { R.swings = n; sfx(SFX_CHOP, 1); }
    }
    if (R.act == ACT_LAND && (R.phase == 0 || (R.phase == 1 && !R.esc)) && R.act_hole >= 0 && R.act_hole < S.nholes) land_pose();
    if (R.act == ACT_FIBRE && (bark_step() + 7) / 8 > R.swings) { R.swings++; SFX(SFX_BARK); }   /* each strip as it comes off */
    if (R.act == ACT_SPREAD && R.swings < NPLOTS && spread_at() >= R.swings * 10 + 7) spread_dig(R.swings++);   /* each spadeful */
    if (R.act == ACT_IRON && R.swings < 3 && iron_step() >= R.swings * 10 + 5) { R.swings++; sfx(SFX_LOG, 1); }   /* each spadeful */
    if (R.act == ACT_FORGE) { int n = (int)((forge_ms() + 840 - 560) / 840); if (n > R.swings) { R.swings = n; sfx(SFX_CHOP, 1); } }   /* the blow lands on frame 4 of 6 */
    if (!R.act || R.now - R.phase_start < R.phase_ms) return;
    int again = -1;                  /* a kirp catch: the hole to keep jigging at */
    switch (R.act) {
    case ACT_LAND:
        if (R.phase == 0 && R.esc) { /* Silver: a river fish can get away; it darts off under the ice (drawn with the river's fish) */
            R.phase = 1;
            if (R.act_hole >= 0 && R.act_hole < S.nholes) { S.holes[R.act_hole].fish = F_NONE; S.holes[R.act_hole].flag = 0; }
            SB b = sb(R.msg, sizeof R.msg); ss(&b, FISH_NAME[R.esc]); ss(&b, " GOT AWAY!");
            sfx(SFX_BAD, 2);
            start_phase(0, 1200);
            return;
        }
        if (R.phase == 0) {          /* line comes up: hole empties, fish flops on the ice */
            R.phase = 1;
            if (R.act_hole >= 0 && R.act_hole < S.nholes) {
                Hole *h = &S.holes[R.act_hole];
                h->fish = F_NONE; h->flag = 0;
                if (!R.bottle && ++h->catches >= TUN.hole_catches) { h->empty = S.t + TUN.hole_rest_min; h->catches = 0; }
            }
            start_phase(0, (uint32_t)imax(400, R.bottle ? 880 : TUN.flop_ms));
            return;
        }
        if (R.phase == 1 && !R.esc) {
            R.phase = 2;
            if (R.bottle) bottle_finish(); else land_finish();
            start_phase(&SPR_a_hold, 1280);   /* the fish itself: draw_hang */
            R.keep_min = R.bottle || R.leg ? 0 : R.phase_ms;
            if (R.keep_min) R.phase_ms = (uint32_t)imax((int)R.keep_min, hold_ms());
            R.flop_kind = R.flop_kind | 0x80;   /* keep kind for the pose, hide the flop */
            return;
        }
        if (R.phase == 3) { R.phase = 4; SFX(SFX_PLOP); if (R.act_hole >= 0 && R.act_hole < S.nholes) { R.free_t = R.now + 300; R.free_x = S.holes[R.act_hole].x; R.free_f = (uint8_t)fish_ok(R.flop_kind & 0x7f); R.free_cm = (uint8_t)imin(255, R.fish_cm); } start_phase(&SPR_a_addlog, 700); return; }
        if (R.land_jig && !R.jig_quit) again = R.act_hole;
        R.flop_kind = 0; R.land_jig = 0; R.leg = 0; R.esc = 0; R.bottle = 0;
        break;
    case ACT_DRILL: say("DRILLED"); break;
    case ACT_COOK: {
        int i = raw_big();
        if (i < 0) { say("NO RAW FISH"); break; }
        int f = item_fish(S.pack[i].k), burnt = R.act_flag, l0 = lv(S.cook_xp);
        S.pack[i].k = burnt ? IT_B : COOKED_OF[f];
        S.pack[i].made = S.t;
        int xp = burnt ? TUN.cook_burnt_xp : cook_xp_of(f);
        S.cook_xp += xp;
        if (!burnt) pop_xp(xp);
        R.cook_n++; R.cook_burnt = (uint8_t)(R.cook_burnt + burnt);
        if (!R.cook_stop && cook_fire() && raw_big() >= 0) {   /* on to the next one */
            cook_next(burnt);
            if (lv(S.cook_xp) > l0) banner("COOKING", lv(S.cook_xp));
            return;
        }
        SB b = sb(R.msg, sizeof R.msg);
        if (R.cook_n > 1) {
            ss(&b, "COOKED "); si(&b, R.cook_n - R.cook_burnt); ss(&b, " FISH");
            if (R.cook_burnt) { ss(&b, ", BURNT "); si(&b, R.cook_burnt); }
        }
        else if (burnt) ss(&b, "BURNT IT!");
        else { ss(&b, "COOKED "); ss(&b, FISH_NAME[f]); }
        if (burnt) sfx(SFX_BAD, 2); else SFX(SFX_DONE);
        if (lv(S.cook_xp) > l0) banner("COOKING", lv(S.cook_xp));
        break;
    }
    case ACT_ADDLOG: if (stove_more()) { if (S.under) stove_next(); else tent_next(); return; } log_end(); break;
    case ACT_CLIMB_DOWN: if (R.climb_low) say("THE SLEEPING ROOM"); else if (S.px >= DARK_X) say(bear_asleep() ? "THE CAVE. SOMETHING SNORES" : "THE CAVE. SOMETHING DRIPS"); else if (!unload_sled()) { say("HOME"); SFX(SFX_HATCH); } break;
    case ACT_CLIMB_UP: say(R.climb_low ? "BUNKER" : "OUT IN THE COLD"); break;
    case ACT_CRAFT:
        if (R.act_flag != UP_SPOON) { craft_finish(R.act_flag); break; }
        if (spoon_finish()) { start_act(ACT_CRAFT, &SPR_a_chop, (uint32_t)imax(200, TUN.spoon_ms)); return; }
        break;
    case ACT_DIG: if (S.radio == 2 || S.rooms >= NROOMS || !ROOM[S.rooms].dig_min) break; { SB b = sb(R.msg, sizeof R.msg); ss(&b, ROOM[S.rooms].name); ss(&b, " READY IN "); hm(&b, S.dig_until - S.t); break; }
    case ACT_FIBRE: willow_finish(); break;
    case ACT_IRON: iron_finish(); break;
    case ACT_SMELT: break;
    case ACT_FORGE: R.forge_at = R.now | 1; craft_finish(R.act_flag); break;
    case ACT_LIFT: gear_lift_finish(); break;
    case ACT_FARM: break;
    case ACT_OFFER: {
        SB b = sb(R.msg, sizeof R.msg); ss(&b, "FISH LUCK FOR "); si(&b, imax(0, S.luck_until - S.t)); ss(&b, " MIN");
        SFX(SFX_GIFT);
        break;
    }
    case ACT_SAUNA:
        R.rest_at = 0;
        say(S.energy >= ENERGY_MAX ? "YOU FEEL FULL OF VIGOUR" : S.sauna ? "THE SAUNA IS STILL HOT" : "THE SAUNA HAS COOLED");
        SFX(SFX_DONE);
        break;
    case ACT_MINE: mine_finish(); break;
    case ACT_TREASURE:                /* three spadefuls */
        if (R.phase < 2) { R.phase++; sfx(SFX_LOG, 1); start_phase(&SPR_a_dig, 900); return; }
        treasure_finish();
        break;
    case ACT_SPREAD:                  /* a frame that took too long skips no spadeful */
        while (R.swings < NPLOTS) spread_dig(R.swings++);
        say("POTATOES FED");
        break;
    case ACT_FEED: feed_finish(); break;
    case ACT_BAIT: bait_finish(); break;
    case ACT_RELEASE: {
        int n = 0, k = imax(0, R.leg_show - 1);
        for (int i = 0; i < NLEG; i++) n += S.tank[i] || S.freed >> i & 1;
        SB b = sb(R.msg, sizeof R.msg);
        if (R.act_flag == 1) { ss(&b, k < NLEG_LAKE ? "LET IT GO AT A HOLE IN THE LAKE" : "LET IT GO AT A HOLE IN THE RIVER"); break; }
        if (R.act_flag == 2) { ss(&b, "BIGGER "); ss(&b, FISH_NAME[LEG_FISH[k]]); ss(&b, " ALL WINTER!"); SFX(SFX_LEVEL); break; }
        if (tank_count(0) == NLEG) ss(&b, "ALL THE LEGENDS ARE HERE!"); else { ss(&b, "LEGENDS "); si(&b, n); ss(&b, "/"); si(&b, NLEG); }
        SFX(SFX_DONE);
        break;
    }
    case ACT_WATER: {
        S.sled_water = (uint8_t)water_cap();
        say("WATER ON THE SLED");
        SFX(SFX_DONE);
        break;
    }
    case ACT_BAKE: {
        if (!S.potatoes) { say("NO POTATOES"); break; }
        int l0 = lv(S.cook_xp);
        S.potatoes--; S.baked = (uint16_t)imin(999, S.baked + 1);
        S.cook_xp += TUN.cook_potato_xp;
        say("BAKED A POTATO");
        pop_xp(TUN.cook_potato_xp);
        SFX(SFX_DONE);
        if (lv(S.cook_xp) > l0) banner("COOKING", lv(S.cook_xp));
        break;
    }
    case ACT_HANG: {
        int i = raw_for(RAW_DRY);
        if (i < 0 || S.ndry >= MAX_DRY) break;
        S.dry[S.ndry] = S.pack[i]; S.dry[S.ndry++].made = imax(1, TUN.dry_min);
        remove_item(i);
        sfx(SFX_LOG, 1);
        if (S.stove <= 0) say("COLD STOVE: THE FISH WON'T DRY");
        else { SB b = sb(R.msg, sizeof R.msg); ss(&b, FISH_NAME[item_fish(S.dry[S.ndry - 1].k)]); ss(&b, " HUNG TO DRY"); }
        break;
    }
    case ACT_SMOKE: {
        int i = raw_for(RAW_SMOKE);
        if (i < 0 || S.nsmoke >= MAX_SMOKE) break;
        if (!S.smoke_paid) {
            if (box_total() <= 0) { say("SMOKING NEEDS A LOG"); break; }   /* the stove took the last one meanwhile */
            (*box_of(burn_kind()))--;
            S.smoke_paid = (uint8_t)imax(1, TUN.smoke_per_log);
        }
        S.smoke_paid--;
        S.smoke[S.nsmoke] = S.pack[i]; S.smoke[S.nsmoke++].made = imax(1, TUN.smoke_min);
        remove_item(i);
        R.smoke_puff = R.now ? R.now : 1;
        SFX(SFX_SIZZLE);
        SB b = sb(R.msg, sizeof R.msg); ss(&b, FISH_NAME[item_fish(S.smoke[S.nsmoke - 1].k)]); ss(&b, " HUNG TO SMOKE");
        break;
    }
    default: break;
    }
    R.act = ACT_NONE;
    R.dirty = 1;
    /* Silver: after a kirp catch keep jigging by itself until the pack is full. Only while the
     * game is open: jigging is not saved, so closing the game stops it. */
    if (again >= 0 && again < S.nholes && !S.holes[again].fish) {
        if (S.npack >= pack_cap()) say("PACK FULL. JIGGING DONE");
        else jig_start(again);
    }
}

/* River fish need some Fishing first (RuneScape style). */
static int trout_ok(void)
{
    if (lv(S.fish_xp) >= TUN.trout_lv) return 1;
    SB b = sb(R.msg, sizeof R.msg); ss(&b, "RIVER FISH NEED FISHING "); si(&b, TUN.trout_lv);
    return 0;
}

static int black_ok(void)                  /* and the black river's more */
{
    if (lv(S.fish_xp) >= TUN.black_lv) return 1;
    SB b = sb(R.msg, sizeof R.msg); ss(&b, "THE BLACK RIVER NEEDS FISHING "); si(&b, TUN.black_lv);
    return 0;
}

/* ------------------------------------------------------------------ weather and the radio
 * Silver (Dec 18): a radio room whose forecast tells which fish bites well now, and funny news.
 * The weather changes every TUN.wx_period_min game minutes, drawn from this winter's seed (no
 * save needed), never the same twice in a row. Each kind of weather has its own good fish:
 * that fish is TUN.hot_pct of the catches where it lives and bites after TUN.hot_wait_pct of
 * the wait. It works with or without the radio; the radio is how you find out. Mine: the pairs. */
typedef struct { const char *name; uint8_t fish; int8_t lo, hi; uint8_t harsh; } Weather;
/* harsh (Silver, Dec 20): 0 mild, 1 normal, 2 cold, 3 harsh; sets how fast the stove burns and
 * how fast you tire outside (tune.h Weather group). Which weather is mine. */
static const Weather WEATHER[] = {
    {"CLEAR AND FROSTY", F_PERCH, -24, -14, 3}, {"NORTH WIND", F_ROACH, -15, -8, 2}, {"BLIZZARD", F_RUFF, -12, -6, 3},
    {"THAW", F_BREAM, -1, 3, 0}, {"LOW PRESSURE", F_PIKE, -8, -2, 1}, {"FULL MOON", F_BURBOT, -20, -10, 2},
    {"SNOWFALL", F_ZANDER, -7, -2, 1}, {"BRIGHT SUN", F_TROUT, -10, -4, 1}, {"FOG", F_GRAYLING, -4, 0, 0},
};
enum { WX_FROST, WX_NWIND, WX_BLIZZARD, WX_THAW, WX_LOWP, WX_MOON, WX_SNOW, WX_SUN, WX_FOG };
#define NWEATHER ((int)(sizeof WEATHER / sizeof WEATHER[0]))
static const uint8_t HARSH_C[4] = {C_G1, C_W, C_O, C_R};
static const char *const HARSH_NAME[4] = {"MILD", "NORMAL", "COLD", "HARSH"};

static uint32_t wx_hash(uint32_t h) { h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16; return h; }
static int wx_period(int t) { return t / imax(30, TUN.wx_period_min); }
/* Silver (Dec 20): mild at the start of a winter, harsher later, in waves. A wave of wx_wave
 * changes goes calm, colder, a peak, easing off. Days before wx_cold_day top out at 1, before
 * wx_harsh_day at 2; then a wave peaks at 3 every other time, and from wx_full_day every time,
 * with no mild weather left in between. All from the clock and the winter's seed: no save. */
__attribute__((noinline)) static int wx_harsh(int p)
{
    static const uint8_t SHAPE[12] = {0, 0, 1, 1, 2, 2, 3, 3, 2, 1, 1, 0};
    int per = imax(30, TUN.wx_period_min), len = imax(2, TUN.wx_wave);
    int wp = imax(0, p - wx_period(S.born + S.t_ofs)), day = p * per / DAY + 1;   /* the calendar's day */
    if (S.mode == 2) day += TUN.hard_wx_days;   /* harsh: the cold comes sooner */
    int h = SHAPE[wp % len * 12 / len];
    int cap = day < TUN.wx_cold_day ? 1 : day < TUN.wx_harsh_day ? 2 :
              day >= TUN.wx_full_day || (wx_hash(S.wx_seed ^ (uint32_t)(wp / len) * 2654435761u) & 1) ? 3 : 2;
    h = imin(h, cap);
    if (day >= TUN.wx_full_day) h = imax(h, 1);
    return h;
}
/* A weather of that harshness; one after another of the same harshness are never the same. */
__attribute__((noinline)) static int wx_kind(int p)
{
    int h = wx_harsh(p), n = 0, pick[NWEATHER];
    for (int i = 0; i < NWEATHER; i++) if (WEATHER[i].harsh == h) pick[n++] = i;
    return pick[(wx_hash(S.wx_seed + (uint32_t)h * 0x9E3779B9u) + (uint32_t)p) % (uint32_t)n];
}
static int wx_h(int p) { return WEATHER[wx_kind(p)].harsh; }
__attribute__((noinline)) static int wx_temp(int p)
{
    const Weather *w = &WEATHER[wx_kind(p)];
    /* Silver (Dec 22): down to -50 at the peak. The harsher the weather the further it sinks; a thaw stays a thaw. */
    int day = p * imax(30, TUN.wx_period_min) / DAY + 1;
    int drop = TUN.day_cold_drop * cold_pm(day) * w->harsh / 3000;
    return w->lo - drop + (int)(wx_hash(S.wx_seed ^ (uint32_t)p * 7919u) % (uint32_t)(w->hi - w->lo + 1));
}
static int wx_now(void) { return wx_period(S.t + S.t_ofs); }
/* Say when the weather turns (Silver: you see it on the radio; the bar tells you too). */
static void wx_update(void)
{
    int p = wx_now(), first = !R.wx_seen;
    if (R.wx_seen == p) return;
    R.wx_seen = p;
    if (first || S.dead) return;
    int h = wx_h(p), h0 = wx_h(p - 1);
    if (h == 3 && h0 < 3) say(wx_kind(p) == WX_BLIZZARD ? "BLIZZARD! THE STOVE EATS LOGS" : "HARD FROST! THE STOVE EATS LOGS");
    else if (h < 3 && wx_h(p + 1) == 3) say("HARSH WEATHER IN 1 H: GET LOGS IN");
    else if (h > h0) say("IT IS GETTING COLDER");
    else if (h < h0) say("THE WEATHER EASES");
    if (h != h0) { if (h > h0) SFX(SFX_COLDER); else SFX(SFX_EASES); }
}
static int harsh_pct(int h, int a0, int a1, int a2, int a3) { return imax(10, h == 0 ? a0 : h == 1 ? a1 : h == 2 ? a2 : a3); }
__attribute__((noinline)) static int wood_pct(int t) { return harsh_pct(wx_h(wx_period(t)), TUN.wx_wood0, TUN.wx_wood1, TUN.wx_wood2, TUN.wx_wood3); }
__attribute__((noinline)) static int out_pct(void) { return harsh_pct(wx_h(wx_now()), TUN.wx_out0, TUN.wx_out1, TUN.wx_out2, TUN.wx_out3); }
static int hot_fish(void) { return WEATHER[wx_kind(wx_now())].fish; }
/* The forecast's fish, when it lives in this pool (pool: its fish, ending with F_NONE). */
static int hot_pick(const uint8_t *pool)
{
    int h = hot_fish();
    for (; *pool; pool++) if (*pool == h) return rndn(100) < TUN.hot_pct ? h : 0;
    return 0;
}
static int hot_wait(int fish, int wait)   /* plan Silver okayed: in harsh weather its fish bites even better */
{
    return fish == hot_fish() ? wait * (wx_h(wx_now()) == 3 ? TUN.storm_hot_pct : TUN.hot_wait_pct) / 100 : wait;
}

/* News (Silver: interesting and funny). The plain ones, then a few about your own winter. */
static const char *const NEWS[] = {
    "PIKE ELECTED MAYOR OF THE LAKE. PROMISES FEWER HOOKS.",
    "NEIGHBOUR SELLS THE SAME LURE FOR THE 40TH YEAR. 'IT WORKS, EH.'",
    "BURBOT SEEN DANCING UNDER THE ICE AT MIDNIGHT.",
    "MAN TALKS TO HIS STOVE FOR 3 HOURS. THE STOVE DOES NOT REPLY.",
    "RUFF VOTED UGLIEST FISH AGAIN. RUFF: 'I DON'T CARE.'",
    "HARE OUTRUNS AN ARROW, ASKS FOR A REMATCH.",
    "WOLF COMPLAINS ABOUT NOISE FROM THE BUNKER.",
    "BEAR WAKES UP IN WINTER, GOES BACK TO BED. 'NOT WORTH IT.'",
    "GRAYLING WINS RIVER FASHION SHOW WITH ITS BIG FIN.",
    "PUSKAR SHORTAGE IN THE VILLAGE. POTATO PRICES SOAR.",
    "MAN DRILLS 40 HOLES, CATCHES ONE ROACH. 'A GOOD DAY.'",
    "SPRING POSTPONED AGAIN. NEW DATE NOT KNOWN.",
    "ZANDER TEETH: DENTISTS WORRIED.",
    "FROG IN THE BOG SLEEPS THROUGH THE WHOLE WINTER. AGAIN.",
    "TROUT REFUSES TO SWIM IN THE LAKE. 'TOO MUDDY.'",
    "OLD SOCK FOUND IN A SMOKE SAUNA. SMELLS OF SMOKED PERCH.",
    "RIVER NEIGHBOUR TAKES NO COIN, ONLY PUSKAR. HIS BOOKS ARE IN FINE ORDER, HE SAYS.",
    "ANGLER SWEARS THE SALMON THAT GOT AWAY WAS THIS LONG. LISTENERS CANNOT SEE HIS HANDS.",
    "OLDEST ANGLER BY THE LAKE SHARES HIS SECRET: 'SIT. WAIT. THEN SIT SOME MORE.'",
    "A BOAT LIES SNOWED IN BY THE RIVER. 'WE WAIT FOR THE ICE TO GO,' SAYS THE RIVER NEIGHBOUR.",
};
#define NNEWS ((int)(sizeof NEWS / sizeof NEWS[0]))
/* Silver: tips that fit our game, and little-known facts, between the news. */
static const char *const TIPS[] = {
    "COLD WEATHER BURNS LOGS FASTER. FILL THE LOG BOX BEFORE A BLIZZARD.",
    "SMOKED FISH NEVER GOES BAD AND FILLS A QUARTER MORE.",
    "COOKED FISH DON'T GO BAD IN THE CELLAR. STORE THEM BEFORE YOU GO HUNTING.",
    "FED AND RESTING IN BED OR BY THE STOVE, A HEART COMES BACK EVERY 2 HOURS.",
    "NO FOOD? A HEART EMPTIES IN 12 HOURS. WITH FOOD IT FILLS AGAIN, JUST AS SLOWLY.",
    "THE FISH LIKE THE SHORE WELL, BUT THE BIGGEST KEEP TO THE DEEP UNDER THE FAR ICE. SO DO THE BREAM.",
    "TIRED? SIT ON THE BENCH BY A LIT STOVE, OR SLEEP.",
    "OUT IN THE COLD YOU GET HUNGRY TWICE AS FAST.",
    "FEED THE COMPOST PILE 5 BONES OR SOME FISH. DIG OUT 5 WORMS FOR EACH FISH, AND THE POTATOES GIVE 4 EACH, NOT 2, AND SOONER.",
    "A BOW NEEDS A CORD. FIBRES FOR IT: BARK OF THE WILLOW IN THE BOG, OR LUCK WITH A BIRD'S NEST.",
    "A LONGLINE, AND BETTER STILL A NET, CATCHES FISH WHILE YOU ARE AWAY. MAKE THEM OF CORD AT THE WORKBENCH.",
    "A LONGLINE OR A NET HANGS BETWEEN TWO HOLES CLOSE TOGETHER. PRESS UP AT EACH. THE NET ONLY GOES IN THE LAKE.",
    "DIG WORMS FROM THE COMPOST PILE IN THE BOG. THE KIRP CATCHES TWICE AS FAST WITH ONE.",
    "WORMS EAT BONES. DIG A WORM ROOM BESIDE THE SAUNA AND GROW YOUR OWN.",
    "MAKE BONE MEAL AT THE WORKBENCH. IN THE COMPOST PILE IT GIVES 8 POTATOES A PLANT, NOT 4.",
    "WORMS FED WITH BONE MEAL GROW FAT. A FAT WORM ON THE KIRP BRINGS BIGGER FISH.",
    "TROUT AND GRAYLING TAKE A FISHING LEVEL OF 10.",
    "A HOLE GIVES 10 FISH, THEN NEEDS AN HOUR OF REST.",
    "THE WOLF TAKES 3 ARROWS. GO UNDERGROUND AND IT GIVES UP.",
    "THE FIRST WOLF OF THE WINTER GIVES A PIECE OF SILVER. IT TIPS 10 ARROWS.",
    "THE CAVE BEAR'S HIDE STOPS BONE ARROWS. BRING A MAPLE BOW AND IRON ARROWHEADS.",
    "THE CAVE BEAR SLEEPS DEEP IN ITS DEN. LAY 3 FISH BEFORE IT, THEN BACK OFF.",
    "THERE IS SILVER IN THE WALL OF THE BEAR'S CAVE. SMELT IT IN THE SMITHY. ONE SILVER ARROW FELLS A WOLF, THREE THE CAVE BEAR.",
    "A BURROW GOES ON BEHIND THE BEAR'S DEN. WHAT LIVES THERE LOVES SALMON AND FEARS ONLY SILVER.",
    "THE WEREWOLF LEAVES A FANG. KEEP IT: THE RIVER NEIGHBOUR SAYS NOTHING HOLDS A BIG FISH LIKE ONE.",
    "THE DARKEST FOREST IS TOO DARK WITHOUT A LIGHT. THE WEREWOLF GUARDS A CRYSTAL THAT GLOWS.",
    "GIVE THE WILD CAT 3 FISH AND IT MOVES IN WITH YOU.",
    "NO CAT AT HOME? MICE TAKE A FISH FROM THE CELLAR EVERY 8 HOURS.",
    "LEFT AT HOME YOU EAT BY YOURSELF, BUT A FISH THEN FILLS A QUARTER LESS. EAT FROM THE PACK AND THEY LAST LONGER.",
    "SKIS ARE HALF AGAIN AS FAST ON SNOW AND ICE.",
    "OFFER 5 BONES AT THE BONE ALTAR AND BIG FISH COME A BIT MORE OFTEN FOR HALF AN HOUR.",
    "NOW AND THEN A SMALL FISH OF A STRANGE COLOUR TAKES THE KIRP. AN AQUARIUM KEEPS IT ALIVE.",
    "WORMS MAKE A LEGENDARY FISH GROW. LET A FULL-GROWN ONE GO AND ITS KIND RUNS BIGGER ALL WINTER.",
    "IN HARD FROST AND BLIZZARDS THE LEGENDARY FISH TAKE THE KIRP TWICE AS OFTEN.",
    "WEARY? NOTHING BRINGS YOUR STRENGTH BACK AS FAST AS A SMOKE SAUNA.",
    "MAKE A BIRCH TENT FOR THE FAR ICE. WHILE ITS STOVE BURNS, FISHING THERE TAKES NO ENERGY.",
    "A BETTER AXE IS FASTER AND SOMETIMES GIVES TWO LOGS AT ONCE. FORGE IT IN THE SMITHY, OF IRON AND BONES.",
    "A HOOKED FISH WAITS 26 HOURS FOR YOU, THEN IT IS GONE. MIND YOUR FLAGS.",
    "THE NEIGHBOUR ON THE FAR ICE GIVES FISHING TASKS. HIS POINTS BUY LURES, A STRONGER LINE AND SILVER.",
    "EVERY 5TH TASK OF THE NEIGHBOUR PAYS TRIPLE. ONE A DAY YOU MAY SWAP FOR FREE.",
    "BRING THE NEIGHBOUR HIS FISH RAW. GO BY HIM BEFORE YOU GO HOME TO COOK.",
    "WHITEFISH ARE SHY. THEY SWIM HALF WAY DOWN IN THE LAKE AND LIKE A CALM KIRP: DON'T TAP A.",
    "UP AND DOWN MOVE THE KIRP. ROACH AND IDE SWIM NEAR THE ICE, BREAM AND RUFF AT THE BOTTOM.",
    "PERCH, ROACH AND RUFF HOOK THEMSELVES. FOR ANY OTHER FISH HOLD A OR UP WHEN THE KIRP BITES, AND LET GO WHEN IT PULLS TOO HARD.",
    "ZANDER HUNT AT THE BOTTOM, MOST OF THEM UNDER THE FAR ICE. TAP A AND KEEP THE KIRP FAST.",
    "ROACH IS THE BEST BAIT FOR PIKE, RUFF FOR BURBOT. BURBOT HUNT AT NIGHT.",
    "WHEN YOU SEE THE WELS IN THE BLACK RIVER, SET A LINE WITH THE LONGEST PERCH OR ROACH YOU HAVE.",
    "IN THE BLACK RIVER, DEEP IN THE DARKEST FOREST, THE ASP HUNTS NEAR THE ICE. TAP A AND KEEP THE KIRP FAST.",
};
#define NTIPS ((int)(sizeof TIPS / sizeof TIPS[0]))
/* Messages from bottles (Silver, Dec 24; texts are Claude's). Kalev's tell a story. */
static const char *const NOTE[] = {
    "IF YOU CAN READ THIS, YOU HAVE NOTHING BITING EITHER.",
    "I BURIED MY GOOD HATCHET. NOW I FORGET WHERE. KALEV",
    "THIS BOTTLE WAS FULL WHEN I STARTED WRITING.",
    "THERE IS SILVER IN THE BEAR'S CAVE! KALEV",
    "LOST AT SEA! CORRECTION: IT IS A LAKE. WALKED HOME.",
    "A CAT TOOK THREE FISH FROM ME. NOW IT HAS MY BED TOO.",
    "THE BEAR SLEEPS ALL WINTER. I WILL JUST GO IN. KALEV",
    "PLEASE RETURN THE BOTTLE. DEPOSIT 10 CENTS.",
    "THE BEAR DOES NOT SLEEP ALL WINTER. KALEV",
    "DEAR SANTA, I WISH FOR A WARMER HOLE IN THE ICE.",
    "LOOKING FOR A FRIEND WITH A SAUNA. SEND SAUNA PHOTO.",
    "TELL MY WIFE I AM FISHING. SHE KNOWS. TELL HER AGAIN.",
};
#define NNOTES ((int)(sizeof NOTE / sizeof NOTE[0]))
/* The tips and the bottles' messages are one set (Silver, Dec 26): the radio goes through it between its news, and each
 * bottle has the next one of it (S.notes). A message, a tip, a message... then the rest of the tips. */
#define NPOST (NNOTES + NTIPS)
_Static_assert(NTIPS >= NNOTES && NPOST < 100, "post() takes a tip for every message, and news_text ids 200 to 299");
static int post_note(int i) { return i < 2 * NNOTES && !(i & 1); }
static const char *post(int i) { return post_note(i) ? NOTE[i / 2] : TIPS[i < 2 * NNOTES ? i / 2 : i - NNOTES]; }
static const char *const FACTS[] = {
    "A HAABJAS IS A BOAT CARVED FROM A SINGLE ASPEN LOG. ITS SIDES ARE SPREAD OPEN OVER A FIRE.",
    "THE BURBOT IS THE ONLY COD OF FRESH WATER. IT SPAWNS UNDER THE ICE IN MIDWINTER.",
    "A PIKE'S TEETH POINT BACKWARDS: WHAT GOES IN DOES NOT COME OUT.",
    "ZANDER EYES SHINE IN THE DARK. THEY HUNT BEST IN MURKY WATER.",
    "FRESH GRAYLING SMELL OF THYME. ITS LATIN NAME COMES FROM IT.",
    "PERCH LAY THEIR EGGS IN LONG SLIMY RIBBONS.",
    "A BREAM CAN LIVE FOR MORE THAN 20 YEARS.",
    "THE ASP IS THE ONLY CARP FISH HERE THAT LIVES BY HUNTING. IT HAS NO TEETH IN ITS MOUTH, THEY ARE IN ITS THROAT.",
    "RUFF ARE COVERED IN SLIME THAT KEEPS THEM SAFE.",
    "A ROACH'S EYES TURN RED AS IT GROWS OLD.",
    "A FISH'S AGE CAN BE READ FROM RINGS ON ITS SCALES, LIKE A TREE.",
    "UNDER THE ICE THE WATER AT THE BOTTOM IS THE WARMEST: ABOUT 4 DEGREES.",
};
#define NFACTS ((int)(sizeof FACTS / sizeof FACTS[0]))
enum { NK_NEWS, NK_TIP, NK_FACT, NK_NOTE };
static int news_text(SB *b, int k, int *kind)
{
    _Static_assert(NNEWS + NPOST + NFACTS + 7 <= 99, "Silver, Dec 26: 99 texts on the radio at most, a new one takes an old one's place");
    int ids[NNEWS + NPOST + NFACTS + 7], n = 0;
    for (int i = 0; i < NNEWS || i < NPOST || i < NFACTS; i++) {
        if (i < NNEWS) ids[n++] = i;
        if (i < NPOST) ids[n++] = 200 + i;
        if (i < NFACTS) ids[n++] = 300 + i;
    }
    if (S.best_pike_cm) ids[n++] = 100;
    if (S.t - S.born >= DAY) ids[n++] = 101;
    if (day_pct(day_now()) > 100) ids[n++] = 106;
    if (S.wolf_dead) ids[n++] = 102;
    if (S.bear_suit == 2) ids[n++] = 103;
    if (S.cat_home) ids[n++] = 104;
    int caught = S.caught_perch + S.caught_pike + S.caught_trout + S.caught_roach + S.caught_burbot + S.caught_ruff +
                 S.caught_bream + S.caught_zander + S.caught_grayling + S.caught_salmon + S.caught_whitefish + S.caught_black[0] + S.caught_black[1] + S.caught_deep[0] + S.caught_deep[1];
    if (caught >= 10) ids[n++] = 105;
    uint32_t seed = R.news_seed + (uint32_t)(k / n);              /* shuffled (Silver, Dec 26): none again until all have been, then another order */
    for (int i = n - 1; i > 0; i--) { int j = (int)(wx_hash(seed * 0x9E3779B1u + (uint32_t)i) % (uint32_t)(i + 1)), o = ids[i]; ids[i] = ids[j]; ids[j] = o; }
    int id = ids[k % n];
    *kind = id >= 300 ? NK_FACT : id >= 200 && post_note(id - 200) ? NK_NOTE : id >= 200 || id == 106 ? NK_TIP : NK_NEWS;
    if (id >= 300) { ss(b, FACTS[id - 300]); return n; }
    if (id >= 200) { ss(b, post(id - 200)); return n; }
    switch (id) {
    case 100: ss(b, "LOCAL ANGLER'S BIGGEST PIKE: "); si(b, S.best_pike_cm); ss(b, " CM. 'IT WAS BIGGER,' SAYS THE ANGLER."); break;
    case 101: ss(b, "DAY "); si(b, gt() / DAY + 1); ss(b, ": SOMEONE STILL LIVES UNDER THE SNOW BY THE LAKE. NEIGHBOURS CURIOUS."); break;
    case 102: ss(b, "WOLF FOUND FULL OF ARROWS. WOLVES DEMAND ANSWERS."); break;
    case 103: ss(b, "BEAR SEEN FISHING ON TWO LEGS. EXPERTS PUZZLED."); break;
    case 104: ss(b, "CAT MOVES INTO A BUNKER. SAYS IT WAS HER IDEA."); break;
    case 105: ss(b, "ANGLER HAS CAUGHT "); si(b, caught); ss(b, " FISH. THE FISH UNION CALLS A MEETING."); break;
    case 106: ss(b, "THE COLD TODAY: FISH AND LOGS GO "); si(b, day_pct(day_now()) - 100); ss(b, "% FASTER THAN ON DAY 1. FROST DOWN TO "); si(b, WEATHER[WX_FROST].lo - TUN.day_cold_drop * cold_pm(day_now()) / 1000); ss(b, "C."); break;
    default: ss(b, NEWS[id]); break;
    }
    return n;
}

/* What the kirp gets at a depth is settled by the hour, the hole, your fishing XP and the fish missed so far: moving up
 * and down, or stopping and starting again, is no new draw; the next catch or miss is. kirp_roll: 0..n-1 of that draw,
 * another one for every what. */
static uint32_t kirp_key(int x, int dep) { return wx_hash(wx_hash(S.wx_seed ^ (uint32_t)S.fish_xp * 2654435761u ^ (uint32_t)(x + wx_now() * 8192) * 0x9E3779B1u) + (uint32_t)(dep + S.misses * NDEP) * 0x85EBCA6Bu); }
enum { KR_SPECIAL, KR_HOT, KR_KIND, KR_ROACH, KR_LEG, KR_WHICH, KR_WAIT };
static int kirp_roll(uint32_t key, int what, int n) { return (int)(wx_hash(key + (uint32_t)what * 0xC2B2AE3Du) % (uint32_t)imax(1, n)); }
/* The forecast's fish at its own depth: hot_pct of the draws there are it, the rest as in any weather. */
static int kirp_hot(int f, uint32_t key) { return f == hot_fish() && kirp_roll(key, KR_HOT, 100) < TUN.hot_pct; }
static int lake_small(int dep, int far, uint32_t key)   /* the lake's common fish at a depth */
{
    static const uint8_t HOT[NDEP][4] = {{F_ROACH, F_PERCH}, {F_ROACH, F_PERCH}, {F_BREAM, F_RUFF, F_PERCH}};   /* F_NONE ends each */
    int r = kirp_roll(key, KR_KIND, 100), r2 = kirp_roll(key, KR_ROACH, 100);
    for (const uint8_t *p = HOT[dep]; *p; p++) if (kirp_hot(*p, key)) return *p;
    if (dep == DEP_TOP) return r < TUN.ide_pct ? F_IDE : r2 < TUN.roach_pct ? F_ROACH : F_PERCH;
    if (dep == DEP_MID) return r < TUN.roach_mid_pct ? F_ROACH : F_PERCH;
    return r < (far ? TUN.bream_far_pct : TUN.bream_pct) ? F_BREAM : r2 < TUN.ruff_pct ? F_RUFF : F_PERCH;
}
static int net_small(int far)            /* the net's small fish: it hangs through every depth, so any of them, and the forecast's fish as often as anywhere */
{
    static const uint8_t POOL[] = {F_PERCH, F_ROACH, F_RUFF, F_BREAM, F_NONE};
    int h = hot_pick(POOL), r = rndn(100), b = far ? TUN.net_bream_far_pct : TUN.net_bream_pct;
    if (h) return h;
    if (r < b) return F_BREAM;
    if (r < b + TUN.net_ruff_pct) return F_RUFF;
    if (r < b + TUN.net_ruff_pct + TUN.net_ide_pct) return F_IDE;
    return rndn(100) < TUN.net_roach_pct ? F_ROACH : F_PERCH;
}
/* The lake's und: pike, burbot or zander, and the bait matters (Dec 26): roach for pike, ruff for burbot and zander.
 * Burbot hunt at night, by the clock on the screen. */
static int und_night(void) { int h = gt() % DAY / 60; return TUN.night_from > TUN.night_to ? h >= TUN.night_from || h < TUN.night_to : h >= TUN.night_from && h < TUN.night_to; }
static int lake_big(int bait, int far, int night)
{
    static const uint8_t POOL[] = {F_PIKE, F_BURBOT, F_ZANDER, F_NONE};
    int h = hot_pick(POOL);
    if (h) return h;
    int b = bait == F_ROACH ? TUN.und_roach_burbot : bait == F_RUFF ? TUN.und_ruff_burbot : TUN.und_perch_burbot;
    int z = bait == F_ROACH ? TUN.und_roach_zander : bait == F_RUFF ? TUN.und_ruff_zander : TUN.und_perch_zander;
    if (far) z += TUN.und_far_zander;
    if (night) b += TUN.und_night_burbot;
    int r = rndn(100);
    return r < b ? F_BURBOT : r < b + z ? F_ZANDER : F_PIKE;   /* past 100 the pike goes first, then zander */
}
/* The salmon (Silver, Dec 22: seldom in the river, but when it is there you can catch it) and the wels (Silver, Dec 26: it comes to the
 * black river the same way) take turns, one every visit_h weather periods (hours), each for one of them. The bait only lets some of the
 * salmon stay for a second hour. You see them under the ice. salmon_p is the hour whose fish is taken: the salmon once caught, the wels
 * once a line set there gets it (set_line). The radio looks ahead with these. */
static int visit_hour(int wp, int f)
{
    int n = imax(1, TUN.visit_h), at = wp % n, c = wp / n;
    if (((c & 1) ? F_WELS : F_SALMON) != f || (uint32_t)S.salmon_p == (uint32_t)wp + 1u) return 0;
    return !at || (at == 1 && f == F_SALMON && river_good(RG_BAIT) && (int)(wx_hash(S.wx_seed ^ (uint32_t)(c + 1) * 0x68E31DA4u) % 100u) < RSHOP[RG_BAIT].pct - 100);
}
static int salmon_hour(int wp) { return visit_hour(wp, F_SALMON); }
static int wels_hour(int wp) { return visit_hour(wp, F_WELS); }
static int visitor(int wp) { return salmon_hour(wp) ? F_SALMON : wels_hour(wp) ? F_WELS : F_NONE; }
static int wels_seen(void)               /* it swims there: its hour, or it goes round a line until it bites */
{
    for (int i = 0; i < S.nholes; i++) if (S.holes[i].fish == F_WELS && !S.holes[i].flag) return 1;
    return wels_hour(wx_now());
}
static int salmon_here(void)
{
    if (!salmon_hour(wx_now())) return 0;
    for (int i = 0; i < S.nholes; i++) if (S.holes[i].fish == F_SALMON) return 0;
    return 1;
}
/* The black river in the darkest forest (Dec 26), its und: burbot, zander, asp now and then, and while it is there the wels (Silver), the
 * biggest fish of all: only there, and it wants a big bait fish. */
static int black_big(int bait_cm)        /* the wels before the forecast's burbot: weather and visits both go by the hour, so in some winters they always meet */
{
    static const uint8_t POOL[] = {F_BURBOT, F_NONE};
    int h = hot_pick(POOL), wels = !wels_hour(wx_now()) ? 0 : bait_cm > TUN.wels_big_cm ? TUN.wels_big_pct : TUN.wels_line_pct;
    int r = rndn(100);
    return r < wels ? F_WELS : h ? h : r < wels + TUN.asp_line_pct ? F_ASP : r < wels + TUN.asp_line_pct + TUN.zander_line_pct ? F_ZANDER : F_BURBOT;
}
/* The small fish in the pack an und can take (BAITS): a roach, a ruff, else a perch (F_ kinds; the raw ones), and which one of a kind goes on: the biggest in
 * the black river, for the wels, the smallest in the lake. -1 = none. */
static int bait_item(int kind, int big)
{
    int best = -1;
    for (int i = 0; i < S.npack; i++)
        if (S.pack[i].k == RAW_OF[kind] && (best < 0 || (big ? S.pack[i].cm > S.pack[best].cm : S.pack[i].cm < S.pack[best].cm))) best = i;
    return best;
}
static int long_bite(int k)              /* what takes hook k of the longline, now: the same as an und set there */
{
    int x = long_x(), f;
    if (on_river(x)) return rndn(100) < TUN.grayling_line_pct ? F_GRAYLING : F_TROUT;
    if (!on_black(x)) return lake_big(BAITS[imax(1, S.hooks >> 2 * k & 3) - 1], on_far(x), und_night());
    f = black_big(S.hook_cm[k]);
    if (f == F_WELS) S.salmon_p = wx_now() + 1;   /* as in set_line */
    return f;
}
static int bait_kinds(void) { int n = 0; for (int i = 0; i < 3; i++) n += bait_item(BAITS[i], 0) >= 0; return n; }
static int bait_auto(int black)          /* the kind you chose last, if you have it; in the black river first of all the biggest */
{
    int best = 0;
    if (R.bait_k && bait_item(R.bait_k, 0) >= 0 && (!black || R.bait_open)) return R.bait_k;
    for (int i = 0; i < 3; i++) {
        int k = bait_item(BAITS[i], 1);
        if (k >= 0 && (!best || (black && S.pack[k].cm > S.pack[bait_item(best, 1)].cm))) best = BAITS[i];
    }
    return best;
}
static int line_ok(int hi, int fish)     /* may an und go in here? Says why not */
{
    const Hole *h = &S.holes[hi];
    if (hole_resting(h)) {
        SB b = sb(R.msg, sizeof R.msg); ss(&b, "FISHED OUT. BACK IN "); si(&b, h->empty - S.t); ss(&b, " MIN");
        return 0;
    }
    if (lines_out() >= max_lines()) { SB b = sb(R.msg, sizeof R.msg); ss(&b, "MAX "); si(&b, max_lines()); ss(&b, max_lines() > 1 ? " LINES" : " LINE"); return 0; }
    if (fish == F_TROUT && !trout_ok()) return 0;
    if (on_black(h->x) && !black_ok()) return 0;
    if (S.npack >= pack_cap()) { say("PACK FULL"); return 0; }   /* Silver: no und with a full pack */
    if (fish == F_PIKE && !bait_kinds()) { say("BAIT: RAW ROACH/PERCH"); return 0; }
    return 1;
}
static void set_line(int hi, int fish)
{
    Hole *h = &S.holes[hi];
    int bait = fish == F_PIKE, black = on_black(h->x), cm = 0;
    if (!line_ok(hi, fish)) return;
    if (bait) {
        int i = bait_item(bait_auto(black), black);
        h->bait = (uint8_t)item_fish(S.pack[i].k); cm = S.pack[i].cm;
        remove_item(i);
    }
    int wait = (bait ? TUN.pike_wait_s : TUN.trout_wait_s) * jitter_pct() / 100 * wait_pct() / 100;
    if (on_far(h->x)) wait = wait * TUN.far_wait_pct / 100;
    wait = wait * rod_wait_pct() / 100;
    int lu = fish == F_TROUT ? LU_MINNOW : LU_SPINNER;
    if (bait) fish = black ? black_big(cm) : lake_big(h->bait, on_far(h->x), und_night());
    if (fish == F_WELS) S.salmon_p = wx_now() + 1;   /* one at a time: no other line gets it */
    else if (fish == F_TROUT && rndn(100) < TUN.grayling_line_pct) fish = F_GRAYLING;   /* the first river's und (Silver, Dec 26: some grayling too) */
    if (bait && fish != F_PIKE) lu = LU_SPOON;      /* the und's other fish */
    wait = hot_wait(fish, wait);                    /* the radio's fish bites sooner */
    if (S.lures & (1 << lu)) wait = wait * (100 - SHOP[lu].pct) / 100;
    wait = imax(5, wait * (100 - lure_bonus()) / 100);
    h->fish = (uint8_t)fish; h->flag = 0;
    h->ready_s = R.now_s + wait;
    say(bait ? "BAITED LINE SET" : "LINE SET");
    S.tips |= TIP_LINE;
    start_act(ACT_SETLINE, &SPR_a_setline, 600);
}

/* A at a wild potato plant: dig it up when ripe. The compost pile feeds it (spread_dig). */
static void plot_act(int i)
{
    Plot *p = &S.plots[i];
    int st = plot_stage(i);
    SB b = sb(R.msg, sizeof R.msg);
    R.chop = -1;
    if (st < 4) {
        int left = p->planted + plot_grow(p) - S.t;
        ss(&b, p->fed ? "GROWING. RIPE IN " : "RIPE IN "); dur(&b, left);
        if (!p->fed) { ss(&b, ". "); ss(&b, "NO COMPOST"); }
        return;
    } else {
        int n = plot_yield(p->fed);
        S.potatoes = (uint16_t)imin(999, S.potatoes + n);
        p->fed = 0; p->planted = S.t;               /* a new plant comes up from what is left */
        ss(&b, "DUG UP "); si(&b, n); ss(&b, " POTATOES");
        sfx(SFX_CATCH, 3);
        start_act(ACT_FARM, &SPR_a_pull, 1040);
        R.dirty = 1;
    }
}

/* Fibres for cord (Dec 25, an idea from the players): bark from the old willow in the bog, again after
 * willow_back_min; a bird's nest has some now and then too (nest_take). */
#define TO_WILLOW 255                  /* R.chop_to: walking to the willow */
static int at_willow(int x)                /* as near as a tree, tree_at, and no standing tree nearer */
{
    int d = iabs(x - WILLOW_X), t = tree_at(x);
    return !S.under && d <= (S.tmap ? 14 : TUN.chop_reach_px) && (t < 0 || tree(t)->left <= 0 || iabs(TREE_POS[t].x - x) >= d);
}
static int willow_side(void) { int d = px() - WILLOW_X; return d < 0 || (d == 0 && S.face > 0) ? -1 : 1; }
/* Stripping it (Silver, Dec 25: an animation for it) is three pulls of 8 frames (anim.py 'bark'): 0..23. */
static int bark_step(void) { return iclamp((int)((R.now - R.phase_start) * 24 / (uint32_t)imax(1, (int)R.phase_ms)), 0, 23); }
static void willow_act(void)
{
    SB b = sb(R.msg, sizeof R.msg);
    R.chop = -1;
    if (S.willow_wait) { ss(&b, "STRIPPED BARE. MORE BARK IN "); dur(&b, S.willow_wait); return; }
    if (S.fibres >= 99) { ss(&b, "YOU HAVE PLENTY OF FIBRES"); return; }
    R.chop_to = TO_WILLOW; R.chop_go = R.now;              /* input() walks there and starts */
}
static void willow_start(void)
{
    int side = willow_side();
    set_px(WILLOW_X + 12 * side); S.face = (int8_t)-side;
    R.chop_to = 0; R.walking = 0; R.auto_dir = 0; R.swings = 0;
    say("STRIPPING BARK...");
    start_act(ACT_FIBRE, &SPR_a_bark, (uint32_t)imax(200, TUN.fibre_ms));
}
static void willow_finish(void)
{
    if (!at_willow(px()) || S.willow_wait) return;
    S.willow_wait = (uint16_t)iclamp(TUN.willow_back_min, 0, 65535);
    S.fibres = (uint8_t)imin(99, S.fibres + TUN.fibre_willow);
    SB b = sb(R.msg, sizeof R.msg); ss(&b, "FIBRES FOR CORD: "); si(&b, S.fibres);
    sfx(SFX_CATCH, 2);
    R.dirty = 1;
}

/* Bog iron (Silver, Dec 30: "add dig option and animation to gather the ore"): A digs up the lump under the moss, and iron_back_min later there is another.
 * Three spadefuls of ten steps, then he holds it up: 0..39. It is for the smithy; a beast takes what you carry, not what lies in the basket there. */
#define TO_IRON (TO_WILLOW - NIRON)    /* R.chop_to: walking to a lump */
enum { IRON_REACH = 18, IRON_SIDE = 15 };      /* as near as this; he digs from so far beside it */
static int iron_at(int x) { if (!S.under) for (int i = 0; i < NIRON; i++) if (iabs(IRON_X[i] - x) <= IRON_REACH) return i; return -1; }
static int iron_side(int i) { int d = px() - IRON_X[i]; return d < 0 || (d == 0 && S.face > 0) ? -1 : 1; }
static int iron_step(void) { return iclamp((int)((R.now - R.phase_start) * 40 / (uint32_t)imax(1, (int)R.phase_ms)), 0, 39); }
static void iron_act(int i)
{
    R.chop = -1;
    if (S.iron_wait[i]) { SB b = sb(R.msg, sizeof R.msg); ss(&b, "DUG UP. MORE IRON IN "); dur(&b, S.iron_wait[i]); return; }
    if (S.iron >= 999) { say("YOU CAN'T CARRY MORE ORE"); return; }
    R.chop_to = (uint8_t)(TO_IRON + i); R.chop_go = R.now;        /* input() walks there and starts */
}
static void iron_start(int i)
{
    int side = iron_side(i);
    set_px(IRON_X[i] + IRON_SIDE * side); S.face = (int8_t)-side;
    R.chop_to = 0; R.walking = 0; R.auto_dir = 0; R.swings = 0;
    say("DIGGING FOR IRON...");
    start_act(ACT_IRON, &SPR_a_dig, (uint32_t)imax(400, TUN.iron_ms));
}
static void iron_finish(void)
{
    int i = iron_at(px());
    if (i < 0 || S.iron_wait[i]) return;
    S.iron_wait[i] = (uint16_t)iclamp(TUN.iron_back_min, 0, 65535);
    S.iron = (uint16_t)imin(999, S.iron + 1 + (S.spade ? TUN.spade_ore : 0));
    SB b = sb(R.msg, sizeof R.msg); ss(&b, "BOG IRON: "); si(&b, S.iron);
    sfx(SFX_CATCH, 2);
    R.dirty = 1;
}

/* A at the compost pile (Silver, Dec 23) digs it all out: every spadeful has worms in it and goes on a potato plant.
 * Then the pile needs food again: A gives it compost_bones, UP a fish from the pack, and one more, and one more (wbed_up). */
static void compost_side(void)
{
    S.face = px() <= COMPOST_X ? 1 : -1;
    R.walking = 0; R.auto_dir = 0; set_px(COMPOST_X - 23 * S.face);   /* beside the pile, the spade in its flank */
}
static void compost_feed(int n, int fat)
{
    S.heap = (uint16_t)imin(65535, S.heap + n); if (fat) S.heap_fat = (uint8_t)imin(255, S.heap_fat + n); S.worm_out = imax(1, S.t);
    compost_side();
    SB b = sb(R.msg, sizeof R.msg); si(&b, S.heap); ss(&b, fat ? " FAT WORMS IN " : " WORMS IN "); dur(&b, worm_wait());
    sfx(SFX_LOG, 2);
    R.dirty = 1;
    start_act(ACT_FARM, &SPR_a_addlog, 660);
}
static void compost_act(void)
{
    SB b = sb(R.msg, sizeof R.msg);
    R.chop = -1;
    if (compost_empty()) {
        if (S.bonemeal) { S.bonemeal--; compost_feed(TUN.meal_worms, 1); return; }
        if (S.bones < TUN.compost_bones) { ss(&b, "NOT ENOUGH BONES"); sfx(SFX_BAD, 2); return; }
        S.bones = (uint16_t)(S.bones - TUN.compost_bones);
        compost_feed(TUN.worm_dig, 0);
        return;
    }
    if (!worms_left()) { ss(&b, "NO WORMS YET. MORE IN "); dur(&b, worm_wait()); return; }
    ss(&b, "DIGGING FOR WORMS...");
    compost_side();
    sfx(SFX_LOG, 1);
    R.swings = 0;
    start_act(ACT_SPREAD, &SPR_a_dig, (uint32_t)imax(500, TUN.spread_ms));
}
static void spread_dig(int k)              /* spadeful k of NPLOTS: its share of the worms, the last one takes the rest */
{
    int n = S.heap / (NPLOTS - k), fat = imin(n, S.heap_fat / (NPLOTS - k));
    Plot *p = &S.plots[NPLOTS - 1 - k];
    p->fed = (uint8_t)imax(p->fed, S.heap_fat ? 2 : 1);
    worms_add(n, fat); S.heap = (uint16_t)(S.heap - n); S.heap_fat = (uint8_t)(S.heap_fat - fat);
    sfx(SFX_LOG, 1);
    R.dirty = 1;
}
static int near_shop(int x) { return SPR_a_neighbour_jig.frames && iabs(x - NEIGH_X) < 16; }
/* The neighbour's fishing tasks (Silver, Dec 26: he gives tasks, and the points buy all that he sells; the kinds, counts and points are
 * Claude's). It took the place of his order of the day. One at a time and no hurry: bring him the raw fish, a few at a time if you like,
 * and he has the next one. A task takes some 5 to 10 minutes of fishing for its kind, and pays about a point a minute: `each` is the work in
 * one fish, in tenths of a point. lv: the Fishing level he asks for it from (the rivers' own levels count too), then n0 at that level up to n1 at the top. */
typedef struct { uint8_t fish, lv, n0, n1, each; } TaskKind;
#define NTASKS 14
static TUNE_CONST TaskKind TASK[NTASKS] = {
    {F_PERCH, 1, 4, 9, 10}, {F_ROACH, 1, 4, 8, 10}, {F_RUFF, 1, 3, 6, 17}, {F_PIKE, 3, 1, 3, 35}, {F_WHITEFISH, 5, 2, 5, 18},
    {F_BURBOT, 5, 1, 2, 50}, {F_BREAM, 8, 1, 3, 38}, {F_IDE, 8, 1, 2, 50}, {F_ZANDER, 8, 1, 3, 32}, {F_GRAYLING, 10, 3, 6, 24},
    {F_TROUT, 10, 2, 3, 40}, {F_SALMON, 15, 1, 1, 120}, {F_EEL, 20, 2, 4, 32}, {F_ASP, 20, 1, 2, 65}};
static const char *const TASK_HOW[NTASKS] = {
    "HALF WAY DOWN, OR AT THE BOTTOM", "THE KIRP, NEAR THE ICE", "THE KIRP, AT THE LAKE'S BOTTOM", "A BAITED LINE, BEST WITH A ROACH", "HALF WAY DOWN. LEAVE A ALONE",
    "A BAITED LINE: A RUFF, OR AT NIGHT", "AT THE BOTTOM, BEST ON FAR ICE", "THE KIRP, NEAR THE ICE. IT IS RARE", "THE BOTTOM, FAST. BEST ON FAR ICE", "THE RIVER, NEAR THE ICE",
    "THE RIVER: A LINE, OR THE BOTTOM", "THE RIVER'S BOTTOM, SOON", "THE BLACK RIVER, AT THE BOTTOM", "THE BLACK RIVER, HIGH, A FAST KIRP"};
static const TaskKind *task_kind(int f) { for (int i = 0; i < NTASKS; i++) if (TASK[i].fish == f) return &TASK[i]; return TASK; }
static int task_lv(const TaskKind *k)
{
    int f = k->fish;
    return imax(k->lv, f == F_TROUT || f == F_GRAYLING ? TUN.trout_lv : f == F_SALMON ? TUN.salmon_lv : f == F_EEL || f == F_ASP ? TUN.black_lv : 1);
}
static int task_ok(const TaskKind *k)    /* could you catch it now? A salmon only when one comes by within task_salmon_h hours */
{
    if (lv(S.fish_xp) < task_lv(k)) return 0;
    if (k->fish == F_EEL || k->fish == F_ASP) return has_lamp();
    if (k->fish != F_SALMON) return 1;
    for (int a = 0; a < TUN.task_salmon_h; a++) if (salmon_hour(wx_now() + a)) return 1;
    return 0;
}
static int can_be_big(int f) { return f == F_PERCH || f == F_ROACH || f == F_RUFF || f == F_WHITEFISH || f == F_GRAYLING; }   /* the common ones: one in a few is big */
static int task_more(void) { return S.task_run + 1 >= TUN.task_bonus_every; }   /* this one pays more */
static int task_pay(void)
{
    int each = task_kind(S.task)->each;
    return imax(1, ((S.task_cm ? each * TUN.task_big_pay : each * S.task_n) + 5) / 10) * (task_more() ? TUN.task_bonus_x : 1);
}
/* The next task: a kind you can catch and not the last one's, twice as likely while its level is still new to you. */
static void task_new(void)
{
    int l = lv(S.fish_xp), was = S.task, w[NTASKS], sum = 0, i = 0;
    for (int k = 0; k < NTASKS; k++) sum += w[k] = TASK[k].fish == was || !task_ok(&TASK[k]) ? 0 : l - task_lv(&TASK[k]) < TUN.task_new_lvls ? 2 : 1;
    for (int r = rndn(sum); r >= w[i]; i++) r -= w[i];
    const TaskKind *k = &TASK[i];
    int from = task_lv(k), n = k->n0 + (k->n1 - k->n0) * (l - from) / imax(1, TUN.max_lvl - from), lo, hi;
    S.task = k->fish; S.task_cm = 0;
    if (can_be_big(k->fish) && rndn(imax(1, TUN.task_big_one_in)) == 0) {
        fish_cm_range(k->fish, &lo, &hi);
        n = 1; S.task_cm = (uint8_t)(lo + (hi - lo) * TUN.task_big_pct / 100);
    }
    S.task_n = S.task_left = (uint8_t)iclamp(n, 1, 99);
    R.dirty = 1;
}
static int task_fits(const Item *it) { return S.task && is_raw(it->k) && item_fish(it->k) == S.task && it->cm >= S.task_cm; }
static int task_have(void) { int n = 0; for (int i = 0; i < S.npack; i++) n += task_fits(&S.pack[i]); return n; }
/* " TASK 3/5" after a catch he wants: those he has and those in the pack */
static void task_say(SB *b)
{
    ss(b, " TASK "); si(b, imin(S.task_n, S.task_n - S.task_left + task_have())); ss(b, "/"); si(b, S.task_n);
}
/* "5 RUFF" would need plurals in Estonian: RUFF X5, or RUFF 16CM+ */
static void task_name(SB *b)
{
    ss(b, FISH_NAME[fish_ok(S.task)]);
    if (S.task_cm) { ss(b, " "); si(b, S.task_cm); ss(b, "CM+"); } else { ss(b, " X"); si(b, S.task_n); }
}
static void task_give(void)
{
    SB b = sb(R.msg, sizeof R.msg);
    int n = 0;
    while (S.task_left) {
        int best = -1;                       /* the smallest that will do: the big ones feed you */
        for (int i = 0; i < S.npack; i++) if (task_fits(&S.pack[i]) && (best < 0 || S.pack[i].cm < S.pack[best].cm)) best = i;
        if (best < 0) break;
        remove_item(best); S.task_left--; n++;
    }
    if (!n) { ss(&b, "BRING THEM RAW: "); task_name(&b); sfx(SFX_BAD, 2); return; }
    R.dirty = 1;
    if (S.task_left) { ss(&b, "NEIGHBOUR: GOOD. STILL TO COME: "); si(&b, S.task_left); sfx(SFX_CATCH, 3); return; }
    int pay = task_pay();
    S.points = (uint16_t)imin(9999, S.points + pay);
    S.task_run = (uint8_t)(task_more() ? 0 : S.task_run + 1);
    ss(&b, "NEIGHBOUR: THANKS, EH! +"); si(&b, pay); ss(&b, " POINTS");
    SFX(SFX_LEVEL);
    task_new();
}
/* His rows after the task: the lures, then these */
enum { SR_LINE = NLURES, SR_SILVER, SR_SWAP, NSROWS };
#define LINE_MAX 3
static int swap_free(void) { return S.order_day != gt() / DAY + 1; }
static int shop_price(int u)             /* points, -1 = you have it */
{
    if (u < NLURES) return S.lures >> u & 1 ? -1 : SHOP[u].points;
    if (u == SR_LINE) return S.line >= LINE_MAX ? -1 : S.line == 0 ? TUN.line_pts1 : S.line == 1 ? TUN.line_pts2 : TUN.line_pts3;
    return u == SR_SILVER ? TUN.silver_pts : swap_free() ? 0 : TUN.task_swap_pts;
}
static void shop_buy(int u)
{
    SB b = sb(R.msg, sizeof R.msg);
    int p = shop_price(u);
    if (p < 0) { ss(&b, "YOU HAVE THAT ONE"); return; }
    if (u == SR_SILVER && !S.bed_fur) { ss(&b, "SILVER ONLY AFTER YOUR FIRST WOLF"); sfx(SFX_BAD, 2); return; }   /* the wolf still gives the first */
    if (u == SR_SILVER && S.silver >= 99) { ss(&b, "YOU HAVE PLENTY OF SILVER"); return; }
    if (S.points < p) { ss(&b, "NOT ENOUGH POINTS. DO HIS TASKS"); sfx(SFX_BAD, 2); return; }
    S.points = (uint16_t)(S.points - p);
    if (u == SR_SWAP) { S.order_day = gt() / DAY + 1; task_new(); ss(&b, "NEIGHBOUR: THEN BRING ME "); task_name(&b); sfx(SFX_LOG, 1); return; }
    if (u == SR_SILVER) { S.silver++; ss(&b, "+1 SILVER"); }
    else if (u == SR_LINE) { S.line++; ss(&b, "STRONG LINE "); si(&b, S.line); ss(&b, "! FISH TEAR LOOSE LESS"); }
    else { S.lures |= (uint8_t)(1 << u); ss(&b, "BOUGHT THE "); ss(&b, SHOP[u].name); }
    sfx(SFX_CATCH, 3);
    R.dirty = 1;
}

/* The river neighbour's shop (shop_open 2): gear for puskar (Silver). */
static int near_rshop(int x) { return !S.under && iabs(x - RNPC_X) <= 16; }
static void rshop_buy(int u)
{
    const RiverGood *g = &RSHOP[u];
    SB b = sb(R.msg, sizeof R.msg);
    if (river_good(u)) { ss(&b, "YOU HAVE THAT ONE"); return; }
    if (u == RG_WAX && !S.skis) { ss(&b, "MAKE SKIS FIRST"); sfx(SFX_BAD, 2); return; }
    if (S.puskar < g->puskar) { ss(&b, "NOT ENOUGH PUSKAR"); sfx(SFX_BAD, 2); return; }
    S.puskar = (uint8_t)(S.puskar - g->puskar);
    S.lures |= (uint8_t)(1 << (NLURES + u));
    ss(&b, "BOUGHT THE "); ss(&b, g->name);
    sfx(SFX_CATCH, 3);
    R.dirty = 1;
}

/* A at the wild cat with a fish in the pack (Silver): after cat_offers meals it moves in. */
static void cat_offer(void)
{
    if (S.cat_fed && S.t - S.cat_offer < TUN.cat_offer_gap_min) { say("THE CAT IS NOT HUNGRY YET"); return; }
    int i = cat_pick(S.pack, S.npack);
    if (i < 0) { say("THE CAT WANTS A FISH"); return; }
    int k = S.pack[i].k;
    remove_item(i);
    S.cat_fed++; S.cat_offer = S.t;
    sfx(SFX_CATCH, 2);
    R.dirty = 1;
    if (S.cat_fed >= TUN.cat_offers) {
        S.cat_home = 1; S.cat_ate = S.t; S.cat_missed = 0;
        say("THE CAT MOVED INTO THE BUNKER!");
        return;
    }
    SB b = sb(R.msg, sizeof R.msg); ss(&b, "THE CAT ATE THE "); ss(&b, FISH_NAME[item_fish(k)]); ss(&b, " "); si(&b, S.cat_fed); ss(&b, "/"); si(&b, TUN.cat_offers);
}
static int near_cat(int x) { return !S.cat_home && !S.under && iabs(x - CAT_X) <= 10; }

/* Keep it or let it go (Silver, Dec 26): he holds the catch up for hold_ms() and you choose. It is in the pack already, so no answer keeps it, and so
 * does A, which goes straight on (Silver, Dec 27: "a: continue fishing"); the longer flop before it takes the time that saves. B: a picture is taken
 * and the fish goes back. The catch, its XP and the record stay. An undersized one let go earns respect (a list on the radio); that nature then sends
 * bigger fish is the secret, no text in the game or the guides tells of it (Silver). */
#define KEEP_MIN_MS 400                   /* so long he has it in his hand, however fast you tap */
static int keep_ask(void) { return R.act == ACT_LAND && R.phase == 2 && R.keep_min && !R.show_pack; }
static void send_respect(void);
static void let_go(void)
{
    int f = R.flop_kind & 0x7f;
    if (!S.npack || S.pack[S.npack - 1].k != RAW_OF[f]) return;
    remove_item(S.npack - 1);
    if (R.catch_size < 0 && S.respect < 65535 && ++S.respect % (uint32_t)imax(1, TUN.respect_every) == 0) {   /* nature's thanks (Silver): the next few fish are likely bigger */
        S.thanks = (uint8_t)iclamp(TUN.thanks_fish, 0, 255);
        SB n = sb(R.banner, sizeof R.banner); ss(&n, "MOTHER NATURE REWARDS YOUR KINDNESS");
        R.banner_until = R.now + 5000;
    }
    if (R.catch_size < 0) send_respect();
    if (f == F_SALMON) S.roe = (uint16_t)imax(0, S.roe - roe_in(R.fish_cm));   /* it takes that along */
    SB b = sb(R.msg, sizeof R.msg); ss(&b, "CLICK! "); ss(&b, FISH_NAME[f]); ss(&b, " SWIMS OFF");
    R.keep_min = 0; R.catch_until = R.now; R.phase = 3; R.dirty = 1;
    static const uint16_t SFX_SHUTTER[] = {2400, 12, 0, 45, 1500, 16};
    SFX(SFX_SHUTTER);
    start_phase(&SPR_a_hold, 450);                 /* phase 3: the picture; 4: into the hole */
}
static void land(int hi);
/* The bow (Silver, Dec 18; on B since Dec 20): B outside or in the cave. Hold B to draw (frames
 * 0-2 of the shoot strip over draw_ms), let go to loose (frames 3-4). A full draw flies arrow_ms,
 * a short one less far; it can't leave before draw_min_pct of a full draw. The arrow drops into
 * the snow; walk over it to pick it up (arrow_end). */
#define ARROW_ROW 35                 /* picture row of the drawn arrow (angler's hands) */
#define LOOSE_MS 400
/* Skis (Silver, Dec 18): made of maple at the bench, worn outside on snow and ice (the bog has no
 * snow, so not there): you walk skis_pct as fast. */
static int on_skis(void) { return S.skis && !S.under && px() >= BOG_W; }
static int ski_pct(void) { return on_skis() ? TUN.skis_pct * (river_good(RG_WAX) ? RSHOP[RG_WAX].pct : 100) / 100 : 100; }
/* Running (Silver, Dec 23), anywhere: two quick taps left or right walk on by themselves (free), three run on
 * by themselves, a little faster, until you stop like the walk. It takes a lot of energy; with none left you walk. */
static int can_run(void) { return S.energy > imax(0, TUN.run_stop) * ENERGY_ONE; }   /* Silver, Dec 23: no running on the last 20 */
static int running(void) { return R.run && R.auto_dir && can_run(); }
static int run_pct(void) { return !running() ? 100 : on_skis() ? TUN.run_ski_pct : TUN.run_pct; }
static int maple_bow(void) { return S.tier[UP_BOW] > 1; }
static int draw_full_ms(void) { return imax(100, maple_bow() ? TUN.bow2_draw_ms : TUN.draw_ms); }
static int arrow_speed(void) { return maple_bow() ? TUN.bow2_speed : TUN.arrow_speed; }
static int shoot(void)
{
    if (!S.tier[UP_BOW]) return 0;
    if (!S.arrows) { say("NO ARROWS. MAKE SOME AT THE BENCH"); return 1; }
    S.face = (int8_t)(S.face < 0 ? -1 : 1);
    start_act(ACT_SHOOT, &SPR_a_shoot, 3600000);   /* phase 0: drawing, until B is let go */
    R.chop = -1;
    return 1;
}
/* Silver-tipped arrows (Silver, Dec 23) are among S.arrows. One is nocked by itself when the wolf is
 * in front of you, or the cave bear once you have the maple bow, or when there are no plain ones left; other game
 * gets the plain ones. */
static int plain_arrows(void) { return imax(0, S.arrows - S.sil_arrows); }
static int wolf_ahead(void);
static int were_ahead(void);
static int bear_ahead(void);
static void arrow_drop(void);
static uint32_t draw_held(void) { return R.now - R.phase_start; }
/* Called every frame while drawing: once B is up and the draw is long enough, the arrow goes. */
static void bow_update(uint32_t b)
{
    if (R.act != ACT_SHOOT || R.phase != 0) return;
    uint32_t full = (uint32_t)draw_full_ms(), held = draw_held();
    if ((b & BTN_B) || held < full * (uint32_t)TUN.draw_min_pct / 100) return;
    uint32_t pct = (uint32_t)imin(100, (int)(held * 100 / full));
    arrow_drop();
    R.arr_sil = S.sil_arrows && (!plain_arrows() || wolf_ahead() || bear_ahead() || were_ahead());
    S.sil_arrows = (uint8_t)(S.sil_arrows - R.arr_sil);
    S.arrows--;
    R.arr_state = 1; R.arr_dir = S.face; R.arr_ug = S.under;
    R.arr_x0 = (int16_t)(px() + R.arr_dir * 14);
    R.arr_d = 0; R.arr_t0 = R.now; R.arr_fly = (uint16_t)(TUN.arrow_ms * pct / 100);
    R.phase = 1; start_phase(&SPR_a_shoot, LOOSE_MS);
    sfx(SFX_BOW, 3);
}
/* Game in the woods (Silver, Dec 18): white hares that hop about and bolt when you come near,
 * and one wolf with burning eyes that patrols the old forest and stops to stare at you. An arrow
 * kills a hare, the wolf takes wolf_arrows; both give bones. Where they are is not saved; when
 * one died is, and it comes back after a while. */
#define NHARES 3
static const int16_t HARE_HOME[NHARES] = {BOG_OLD + 70, MIX_X + 96, WEST + 300};
#define WOLF_HOME (DARK_X + 320)   /* Silver: the wolf lives in the dark forest */
#define FOX_HOME (WEST + 320)       /* the fox trots the deep woods (Silver: it can be shot too) */
#define FOX_RANGE 230
#define FOX_FAR_W (OLD_X + 30)      /* it runs from you this far, past its range (Silver, Dec 30: it galloped in place at the end of that), then doubles back past you */
#define FOX_FAR_E (OFS + 200)
#define BEAST_RANGE 150
#define WOLF_REACH 23                /* it stops this far from you to bite: its snout (21 px ahead) reaches you */
static int hare_alive(int i) { return !S.hare_dead[i] || S.t - S.hare_dead[i] >= TUN.hare_respawn_min; }
static int wolf_alive(void) { return !S.wolf_dead || S.t - S.wolf_dead >= TUN.wolf_respawn_min; }
static int fox_alive(void) { return !S.fox_dead || S.t - S.fox_dead >= TUN.fox_respawn_min; }
/* The cave bear (Silver, Dec 18): it lives by its den at the cave's west end, walks slowly, comes
 * for you as soon as it smells you down there and takes bear_arrows. It gives bear bones and,
 * the first time, the bear suit. It never leaves the cave. */
#define BEAR_HOME (CAVE_L + 150)
#define BEAR_RANGE 110
#define BEAR_REACH 34                /* it stops this far from you to strike: reared up, its paws reach you */
#define BEAR_REAR_MS 500             /* it rears up this long before a swipe lands */
/* Once the werewolf is lured out the cave is its own, and no new bear moves in that winter: asleep in the den it would shut off the silver you need. */
static int bear_alive(void) { return !S.bear_dead || (!S.were && S.t - S.bear_dead >= TUN.bear_respawn_min); }
static int in_cave(void) { return S.under && S.px >= DARK_X; }
/* The werewolf (libahunt; Dec 25, an idea from the players): behind the bear's den goes a burrow. With the winter's first bear shot
 * and the den empty, a salmon laid there brings it out. Only silver hurts it, were_arrows of them, and the tips stay
 * in it. Once out it prowls by the den as the bear did (prowl) until it is dead, wounds and all, and
 * were_respawn_min later it is back and prowls again, with no salmon. Once silver has hit it, or it has been killed,
 * it roams the whole cave (were_roams; Silver, Dec 26), and always while you are not down there: from the forest above you see it go
 * (Silver, Dec 27). Its pelt keeps the wolf off you. */
#define WERE_REACH 34                /* its claws reach you from here */
#define WERE_EDGE 40                 /* roaming, it turns this far from the cave's ends */
#define WERE_HOWL_MS 1600            /* it comes out howling: time to back off */
#define WERE_TURN_MS 280             /* roaming, turning back takes this long */
static int burrow_open(void) { return S.were == 0 && S.bear_suit && !bear_alive(); }
static int were_up(void) { return S.were == 1 || S.were == 3; }
static int were_out(void) { return were_up() && !R.were_wake; }
static int were_roams(void) { return S.were == 3 || S.were_hits; }   /* S.were 3: killed before */
static int were_ahead(void)
{
    int d = ((R.were.xf >> 8) - px()) * (S.face < 0 ? -1 : 1);
    return in_cave() && were_out() && d > 0;
}
static void burrow_a(void);
static void beast_got_you(const char *msg, int who);
static void were_update(uint32_t dt, int x);
/* It sleeps deep in its den (Dec 25), where no arrow reaches, until you have laid bear_bait raw fish before it: bots
 * killed it on day 1 without fishing at all. bear_wake_ms after the last one it comes out, and stays out until it is
 * killed. A wounded one is always out. */
#define LAIR_X (CAVE_L + 20)         /* the hollow in the wall, c_lair, 72 px wide */
#define LAIR_CX (LAIR_X + 36)
#define BAIT_X (CAVE_L + 104)        /* the first fish lies here, the others nearer the den */
static int bear_asleep(void) { return bear_alive() && (S.bear_dead || (!S.bear_hits && (S.bear_bait < TUN.bear_bait || R.bear_wake))); }
static int at_lair(int x) { return x <= BAIT_X + 30; }
static void burrow_a(void)
{
    if (salmon_at() < 0) { say("WHAT LIVES HERE WANTS A SALMON"); sfx(SFX_BAD, 2); return; }
    if (S.sil_arrows < TUN.were_arrows) {      /* nothing else hurts it, so don't let it out without them */
        SB b = sb(R.msg, sizeof R.msg); ss(&b, "SILVER ARROWS FIRST: "); si(&b, S.sil_arrows); ss(&b, "/"); si(&b, TUN.were_arrows); sfx(SFX_BAD, 2); return;
    }
    set_px(BAIT_X + 14); S.face = -1;
    say("LAYING OUT THE SALMON...");
    R.act_flag = 1;
    start_act(ACT_BAIT, &SPR_a_addlog, 900);
}
/* The bear, and the werewolf after it, pads about between two places (lo, hi), stopping now and then; after turn % of the stops it goes back the other way. */
static void prowl(Beast *b, uint32_t dt, int speed, int lo, int hi, int turn)
{
    if ((int32_t)(R.now - b->until) >= 0) {
        b->moving = !b->moving;
        b->until = R.now + (b->moving ? 4000 + (uint32_t)rndn(5000) : 2500 + (uint32_t)rndn(3000));
        if (b->moving && rndn(100) < turn) b->dir = (int8_t)-b->dir;
    }
    if (!b->moving) return;
    b->xf += b->dir * (int32_t)dt * speed * 256 / 1000;
    if (b->xf < lo << 8) b->dir = 1;
    if (b->xf > hi << 8) b->dir = -1;
}
enum { NP_NONE, NP_EMPTY, NP_SILVER, NP_BONES, NP_WORMS, NP_FIBRES, NP_MAP, NP_NOTE, NP_BOTTLE_MAP /* these two: from a bottle */, NP_FANG, NP_CRYSTAL };   /* the popup, R.nest_pop */
static void were_update(uint32_t dt, int x)
{
    if (R.fang_at && (int32_t)(R.now - R.fang_at) >= 0 && !R.show_pack && !R.menu_open && !S.dead) {
        R.fang_at = 0; R.nest_pop = NP_FANG; R.nest_pop_t = R.now; SFX(SFX_GIFT);
    }
    int near = TUN.were_notice_px;
    if (S.were == 2 && S.were_rest >= imin(255, TUN.were_respawn_min / WERE_REST_MIN) && !bear_alive()) {      /* back again (a bear from before the werewolf had the cave goes first) */
        S.were = 3; S.were_hits = 0;
        R.were_mad = 0; R.were_body = 0; R.were_hurt_at = 0; R.were.xf = LAIR_CX << 8; R.were.dir = 1; R.were.moving = 0; R.were.until = R.now + 3000;
    }
    if (!were_up()) return;
    if (!in_cave() && (R.were_mad || R.were_wake)) {       /* you got away: it sniffs about under the rope for a bit, then goes off towards its den. You see it from above, so it can't just be back there */
        if (R.were_wake) R.were.xf = LAIR_CX << 8;
        R.were.dir = R.were_wake || (R.were.xf >> 8) < LAIR_CX ? 1 : -1;
        R.were_mad = 0; R.were_wake = 0; R.were_howl = R.now; R.were.moving = 0; R.were_turn = 0; R.were_stop = R.now | 1; R.were.until = R.now + 3000;
    }
    if (R.were_wake) {
        if ((int32_t)(R.now - R.were_wake) < 0) return;
        R.were_wake = 0; R.were.xf = LAIR_CX << 8; near = 100000;       /* lured, it comes at once, wherever you are down there */
    }
    int d = x - (R.were.xf >> 8);
    if (!R.were_mad) {
        if (!in_cave() || iabs(d) >= near || S.dead || R.act == ACT_CLIMB_DOWN) {       /* on the rope it lets you be: it may stand right under it */
            int all = were_roams() || !in_cave(), dir = R.were.dir, went = R.were.moving;
            if (R.were_turn && R.now - R.were_turn < WERE_TURN_MS) return;
            prowl(&R.were, dt, TUN.were_speed, all ? CAVE_L + WERE_EDGE : BEAR_HOME - BEAR_RANGE, all ? CAVE_R - WERE_EDGE : BEAR_HOME + BEAR_RANGE, all ? TUN.were_turn_pct : 50);
            if (R.were.dir != dir) R.were_turn = R.now | 1;
            if (went && !R.were.moving) R.were_stop = R.now | 1;
            return;
        }
        R.were.moving = 0;
        R.were_mad = 1; R.were.until = R.were_howl = R.were_look = R.now + WERE_HOWL_MS; R.were_hit_at = R.were_hurt_at = 0;
        say("A WEREWOLF! ONLY SILVER HURTS IT"); SFX(SFX_HOWL);
    }
    R.were.dir = (int8_t)(d < 0 ? -1 : 1);
    if ((int32_t)(R.now - R.were.until) < 0) { R.were.moving = 0; return; }   /* howling, or stung by silver */
    if (iabs(d) > WERE_REACH) {
        R.were.moving = 1;
        R.were.xf += R.were.dir * (int32_t)dt * TUN.were_charge * 256 / 1000;
        R.were_swipe = R.now + 360;      /* the arm goes back first */
        return;
    }
    R.were.moving = 0;
    if ((int32_t)(R.now - R.were_swipe) < 0) return;
    R.were_swipe = R.now + (uint32_t)TUN.were_swipe_ms; R.were_hit_at = R.now;
    if (S.hp > 0) S.hp--;
    sfx(SFX_GROWL, 3);
    if (S.hp <= 0) beast_got_you("THE WEREWOLF TOOK ALL YOU CARRIED", CORE_WERE);
    else say("THE WEREWOLF CLAWS! -1 HEART");
    R.dirty = 1;
}
static void bait_a(void)
{
    R.act_flag = 0;
    if (R.bear_wake) { say("BACK OFF! IT WAKES UP"); return; }
    if (spare_fish() < 0) { SB b = sb(R.msg, sizeof R.msg); ss(&b, "BAIT "); si(&b, S.bear_bait); ss(&b, "/"); si(&b, TUN.bear_bait); ss(&b, ": IT WANTS FISH"); sfx(SFX_BAD, 2); return; }
    set_px(BAIT_X + 14); S.face = -1;
    say("LAYING OUT A FISH...");
    start_act(ACT_BAIT, &SPR_a_addlog, 900);
}
static void bait_finish(void)
{
    if (R.act_flag == 1) {                 /* the salmon, before the burrow */
        int k = salmon_at();
        if (k < 0 || !burrow_open()) return;
        remove_item(k);
        S.were = 1; S.were_hits = 0; R.were_mad = 0;
        R.were_wake = (R.now + (uint32_t)imax(0, TUN.were_wake_ms)) | 1;
        say("SOMETHING COMES! BACK OFF"); sfx(SFX_GROWL, 3);
        return;
    }
    int i = spare_fish();
    if (i < 0 || !bear_asleep()) return;
    remove_item(i);
    S.bear_bait++;
    if (S.bear_bait >= TUN.bear_bait) {
        R.bear_wake = (R.now + (uint32_t)imax(0, TUN.bear_wake_ms)) | 1;
        say("THE BEAR SMELLS FISH! BACK OFF"); sfx(SFX_GROWL, 3);
        return;
    }
    SB b = sb(R.msg, sizeof R.msg); ss(&b, "BAIT "); si(&b, S.bear_bait); ss(&b, "/"); si(&b, TUN.bear_bait); ss(&b, ". IT SNIFFS IN ITS SLEEP");
    sfx(SFX_LOG, 1);
}
/* The bear within an arrow's flight in front of you, out of its den, and a bow that can hurt it. */
static int bear_ahead(void)
{
    int d = ((R.bear.xf >> 8) - px()) * (S.face < 0 ? -1 : 1);
    return in_cave() && maple_bow() && R.beasts_ok && bear_alive() && !S.bear_dead && !bear_asleep() && d > -16 && d < TUN.arrow_ms * arrow_speed() / 1000 + 30;
}
/* Silver: the wolf doesn't end the winter. You lose everything you carry (pack, sled, arrows,
 * potatoes, bones, bottles, v27: the skis you wore) and wake up in the bunker bed with one heart;
 * the winter, skills, the other upgrades, rooms and what is stored at home (cellar, log box) stay.
 * who: CORE_*, 0 = you starved. */
static const char *const LOST_NAME[NLOST] = {"FISH", "LOGS", "BONES", "BONE MEAL", "ARROWS", "SILVER ARROWS", "IRON HEADS", "SILVER ORE", "BOG IRON", "FIBRES", "SPUDS", "PUSKAR", "ROE", "WORMS", "LEGENDARY FISH", "SKIS", "TREASURE MAP"};
static void lost_count(void)
{
    const int n[NLOST] = {S.npack, S.nsled, S.bones, S.bonemeal, plain_arrows(), S.sil_arrows, S.iron_heads, S.ore, S.iron, S.fibres, S.potatoes, S.puskar, S.roe, S.worms, jars(), S.skis > 0, S.tmap > 0};
    for (int i = 0; i < NLOST; i++) R.lost[i] = (uint16_t)n[i];
}
static void core_ends(int who);
static void beast_got_you(const char *msg, int who)
{
    int over = who && hardcore();
    arrow_drop();
    if (over) core_ends(who);
    S.npack = 0; S.nsled = 0; S.sled_water = 0; S.arrows = 0; S.sil_arrows = 0; S.iron_heads = 0; S.ore = 0; S.iron = 0; S.potatoes = 0; S.bones = 0; S.puskar = 0; S.roe = 0; S.worms = 0; S.fat = 0; S.bonemeal = 0; S.fibres = 0; S.skis = 0;   /* the skis too: make them again */
    S.tmap = 0;
    mset(S.jar, 0, sizeof S.jar); R.leg = 0;             /* and the jars; the aquarium's fish are safe at home */
    S.hp = 1; S.starve_acc = 0; S.regen_acc = 0; S.wolf_hits = 0;   /* one whole heart */
    S.under = 2; S.asleep = 1; set_px(BED_SPOT); S.face = -1;
    R.wolf_mad = 0; R.wolf.xf = WOLF_HOME << 8; R.wolf.moving = 1; R.wolf.seen = 0;
    R.bear_mad = 0; R.bear.xf = BEAR_HOME << 8; R.bear.moving = 1; R.were_mad = 0; R.were.xf = LAIR_CX << 8;
    R.arr_state = 0; R.chop = -1; R.chop_to = 0; R.act = ACT_NONE; R.jig_x = 0; R.land_jig = 0; R.esc = 0; R.bottle = 0; R.flop_kind = 0; R.walking = 0; R.auto_dir = 0; R.sitting = 0;
    R.show_pack = 0; R.craft_open = 0; R.shop_open = 0; R.radio_open = 0; R.nest_pop = 0;
    say(msg);
    sfx(SFX_BAD, 2);
    R.dirty = 1;
    if (over) save_now();                /* at once: closing the page doesn't undo it */
}
/* Second chance (Silver, Dec 23): once a winter, starving is like being killed by the bear: you wake up in bed with
 * one heart and without what you carried, and the winter goes on. It no longer counts as harsh in the tables.
 * Offered on the death screen, so nobody uses it up with the game closed. */
static int second_ok(void) { return S.dead && !S.second; }
static void second_chance(void)
{
    if (!R.winter_dead_sent) send_winter();              /* the result up to here, still harsh if it was */
    S.dead = 0; S.second = 1; S.hard_all = 0; S.starve_acc = 0; S.regen_acc = 0;
    R.winter_dead_sent = 0; R.winter_sent = -100000;     /* the winter that goes on is sent at once */
    beast_got_you("YOU LOST ALL YOU CARRIED", 0);
}
/* You died in a hardcore winter (Silver, Dec 30: "after death you return to normal winter", "death screen should show what u lost and ask to continue harsh or normal"):
 * the hardcore one goes to its list as ended, and the same winter goes on at once as a normal one, its second chance used. The last screen
 * (draw_core_dead) lies over that: A makes it harsh, and whoever closes the game there has a normal one. */
static void core_ends(int who)
{
    lost_count();
    R.core_pop = 1; R.core_pop_t = R.now; R.core_who = (uint8_t)who; R.menu_open = 0;
    winter_over(); send_winter();
    S.dead = 0; S.second = 1; S.mode = 0; S.hard_all = S.core = 0;
    R.winter_dead_sent = 0; R.winter_sent = -100000;     /* the winter that goes on is sent at once */
}
/* Starved in one, maybe with the game off: the time after that didn't count (catch_up), so you wake up now. */
static void core_starved(void)
{
    if (!S.dead || !hardcore()) return;
    core_ends(0);
    beast_got_you("HUNGER TOOK ALL YOU CARRIED", 0);
    save_now();
}
static void bear_update(uint32_t dt, int x)
{
    if (!bear_alive()) return;
    if (S.bear_dead) { S.bear_dead = 0; S.bear_hits = 0; S.bear_bait = 0; R.bear_wake = 0; R.bear.xf = BEAR_HOME << 8; R.bear_mad = 0; }   /* the new one sleeps too */
    if (R.bear_wake && (int32_t)(R.now - R.bear_wake) >= 0) {        /* out it comes, to eat */
        R.bear_wake = 0;
        R.bear.xf = LAIR_CX << 8; R.bear.dir = 1; R.bear.moving = 1; R.bear.until = R.now + 4000;
        if (in_cave()) { say("THE BEAR IS OUT OF ITS DEN"); sfx(SFX_GROWL, 3); }
    }
    if (bear_asleep()) { R.bear_mad = 0; return; }
    int bx = R.bear.xf >> 8, d = x - bx, near = in_cave();
    if (R.bear_mad && (!near || iabs(d) > TUN.bear_give_px || S.dead)) { R.bear_mad = 0; R.bear.until = R.now + 3000; }
    if (!R.bear_mad && near && iabs(d) < TUN.bear_notice_px) {      /* it smells you: Silver's bear is angry */
        R.bear_mad = 1; R.bear.until = R.bear_roar = R.now + 1100; R.bear.moving = 0; R.bear.dir = (int8_t)(d < 0 ? -1 : 1);
        say("A BEAR! IT COMES FOR YOU"); sfx(SFX_GROWL, 3);
    }
    if (R.bear_mad) {
        R.bear.dir = (int8_t)(d < 0 ? -1 : 1);
        if ((int32_t)(R.now - R.bear.until) < 0) { R.bear.moving = 0; return; }   /* roaring, or stung by an arrow */
        if (iabs(d) > BEAR_REACH) {
            R.bear.moving = 1;
            R.bear.xf += R.bear.dir * (int32_t)dt * TUN.bear_charge * 256 / 1000;
            R.bear_swipe = R.now + BEAR_REAR_MS;     /* reaching you: it rears up, then swipes */
            return;
        }
        R.bear.moving = 0;
        if ((int32_t)(R.now - R.bear_swipe) >= 0) {
            R.bear_swipe = R.now + (uint32_t)TUN.bear_swipe_ms; R.bear_hit_at = R.now;
            if (S.hp > 0) S.hp--;
            sfx(SFX_GROWL, 3);
            if (S.hp <= 0) beast_got_you("BEAR TOOK ALL YOU CARRIED", CORE_BEAR);
            else say("THE BEAR HITS! -1 HEART");
            R.dirty = 1;
        }
        return;
    }
    prowl(&R.bear, dt, TUN.bear_speed, BEAR_HOME - BEAR_RANGE, BEAR_HOME + BEAR_RANGE, 50);
}
/* The frog by the bog's warm pool (Silver, Dec 23: "add a frog to the bog"; awake, its pool
 * never freezes). It sits on the bank and croaks; come close and it leaps in, only its eyes showing, until you leave.
 * To look at only. Not saved. */
enum { FROG_SITS, FROG_IN, FROG_SWIMS, FROG_OUT };
#define FROG_X (BOG_OLD + 309)    /* on the bank, west of its pool, art/hd/raba.py FROG */
#define FROG_POOL (BOG_OLD + 331)
#define FROG_LEAP_MS 440
static void frog_update(void)
{
    int d = S.under ? 9999 : iabs(px() - FROG_X);
    uint32_t t = R.now - R.frog_t;
    int next = R.frog;
    if (R.frog == FROG_SITS && d < 34) next = FROG_IN;
    else if (R.frog == FROG_IN && t >= FROG_LEAP_MS) next = FROG_SWIMS;
    else if (R.frog == FROG_SWIMS && t > 3000 && d > 64) next = FROG_OUT;
    else if (R.frog == FROG_OUT && t >= FROG_LEAP_MS) next = FROG_SITS;
    if (next == R.frog) return;
    R.frog = (uint8_t)next; R.frog_t = R.now;
    if (next == FROG_SWIMS && d < 160 && R.sfx_i >= R.sfx_n) SFX(SFX_PLOP);
}
/* The cat on your lap (Silver, Dec 23): sit on the bench by the stove with the cat at home and it hops up
 * after a moment; you stroke it (SPR_a_pet has the cat in it) until you stand up. For show, not saved. */
enum { LAP_FLOOR, LAP_UP, LAP_ON, LAP_DOWN };
#define LAP_WAIT_MS 900
#define LAP_LEAP_MS 340
static void cat_update(void)
{
    int sat = S.cat_home && R.sitting && S.under == 1 && S.px != STOOL_X && !R.radio_open;
    uint32_t t = R.now - R.lap_t;
    int next = R.lap;
    if (R.lap == LAP_FLOOR && sat && R.now - R.sit_start >= LAP_WAIT_MS) next = LAP_UP;
    else if (R.lap == LAP_UP && t >= LAP_LEAP_MS) next = LAP_ON;
    else if (R.lap == LAP_ON && !sat) next = LAP_DOWN;
    else if (R.lap == LAP_DOWN && t >= LAP_LEAP_MS) next = LAP_FLOOR;
    if (next != R.lap) { R.lap = (uint8_t)next; R.lap_t = R.now; }
}
/* What the fox does (Silver, Dec 30: "make the fox's animations and movement better, and sometimes a hare in its teeth"; the times are Claude's): it trots to and
 * fro, stops to listen, noses in the snow, springs up and comes down nose first, and sometimes has a hare then. That one is its own: yours are left alone.
 * Come near, or hit it, and it gallops off, hare and all. The hare is gone once the fox is out of sight. The speeds go with the strides of its strips. */
enum { FOX_TROTS, FOX_LISTENS, FOX_SNIFFS, FOX_LEAPS, FOX_RUNS };
#define FOX_BREATH_MS 1800
#define FOX_SNIFF_MS 1600
#define FOX_LEAP_MS 1500
static int cam;      /* the view's left edge, set with the picture */
static void fox_do(int what, int ms) { R.fox_does = (uint8_t)what; R.fox_t = R.now; R.fox_next = R.now + (uint32_t)ms; }
static void fox_update(uint32_t dt, int x, int out)
{
    if (S.fox_dead) { S.fox_dead = 0; S.fox_hits = 0; R.fox.xf = FOX_HOME << 8; R.fox_hare = 0; fox_do(FOX_TROTS, 3000); }
    int fx = R.fox.xf >> 8, d = fx - x, t = (int)(R.now - R.fox_t);
    if (out && iabs(d) < TUN.fox_flee_px) {
        int away = d < 0 ? -1 : 1;
        if (!R.fox.seen || away == R.fox.dir) { R.fox.dir = (int8_t)away; R.fox.seen = 0; }   /* seen: it doubles back past you */
        R.fox.until = R.now + 1500;
    }
    int flees = (int32_t)(R.now - R.fox.until) < 0;
    if (!flees) R.fox.seen = 0;
    if (flees != (R.fox_does == FOX_RUNS)) fox_do(flees ? FOX_RUNS : FOX_TROTS, 3000 + rndn(4000));
    else if (!flees && (int32_t)(R.now - R.fox_next) >= 0) switch (R.fox_does) {
        case FOX_TROTS:
            if (!R.fox_hare) fox_do(FOX_LISTENS, FOX_BREATH_MS);
            else if (fx < cam - 60 || fx > cam + SCREEN_W + 60 || !out) { R.fox_hare = 0; R.fox_next = R.now + 8000; }
            break;
        case FOX_LISTENS: if (rndn(3)) fox_do(FOX_SNIFFS, FOX_SNIFF_MS); else fox_do(FOX_TROTS, 4000 + rndn(5000)); break;
        case FOX_SNIFFS: if (rndn(4)) fox_do(FOX_LEAPS, FOX_LEAP_MS); else fox_do(FOX_TROTS, 4000 + rndn(5000)); break;
        default: R.fox_hare = rndn(100) < TUN.fox_catch_pct; fox_do(FOX_TROTS, 6000 + rndn(5000));
    }
    int speed = R.fox_does == FOX_RUNS ? 100 : R.fox_does == FOX_TROTS ? 40 : R.fox_does == FOX_LEAPS && t > FOX_LEAP_MS * 22 / 100 && t < FOX_LEAP_MS * 66 / 100 ? 39 : 0;
    R.fox.moving = speed > 0;
    R.fox.xf += R.fox.dir * (int32_t)dt * speed * 256 / 1000;
    if (R.fox_does == FOX_LEAPS) return;                                 /* it does not turn round in the air */
    int lo = flees ? FOX_FAR_W : FOX_HOME - FOX_RANGE, hi = flees ? FOX_FAR_E : FOX_HOME + FOX_RANGE;   /* from farther off it trots back */
    if (R.fox.xf < lo << 8) { R.fox.dir = 1; R.fox.seen = (uint8_t)flees; }
    if (R.fox.xf > hi << 8) { R.fox.dir = -1; R.fox.seen = (uint8_t)flees; }
}
static const Sprite *fox_sprite(void)
{
    if (!fox_alive()) return &SPR_a_fox_dead;
    switch (R.fox_does) {
    case FOX_LISTENS: return &SPR_a_fox_stand;
    case FOX_SNIFFS: return &SPR_a_fox_sniff;
    case FOX_LEAPS: return &SPR_a_fox_leap;
    case FOX_RUNS: return R.fox_hare ? &SPR_a_fox_hare_run : &SPR_a_fox_run;
    default: return R.fox_hare ? &SPR_a_fox_hare : &SPR_a_fox_trot;
    }
}
static void beasts_update(uint32_t dt)
{
    if (!R.beasts_ok) {
        for (int i = 0; i < NHARES; i++) R.hare[i].xf = HARE_HOME[i] << 8, R.hare[i].dir = (int8_t)(i & 1 ? -1 : 1);
        R.wolf.xf = WOLF_HOME << 8; R.wolf.dir = 1;
        R.fox.xf = FOX_HOME << 8; R.fox.dir = -1; R.fox_hare = 0; fox_do(FOX_TROTS, 5000);
        R.bear.xf = BEAR_HOME << 8; R.bear.dir = 1;
        R.were.xf = LAIR_CX << 8; R.were.dir = 1;
        R.beasts_ok = 1;
    }
    int x = px(), out = !S.under;
    for (int i = 0; i < NHARES; i++) {
        if (!hare_alive(i)) continue;
        if (S.hare_dead[i]) { S.hare_dead[i] = 0; R.hare[i].xf = HARE_HOME[i] << 8; }
        Beast *h = &R.hare[i];
        int hx = h->xf >> 8, d = hx - x, speed;
        h->seen = 0;                                             /* 1: it bolts (its strip) */
        if (out && iabs(d) < TUN.hare_flee_px) {                 /* bolt away from you */
            h->moving = h->seen = 1; h->dir = (int8_t)(d < 0 ? -1 : 1); speed = 80; h->target = (int16_t)(hx + h->dir * 60);
            h->until = R.now + 1200;
        } else if (h->moving) {
            speed = 34;
            if (iabs(h->target - hx) <= 2) { h->moving = 0; h->until = R.now + 1500 + (uint32_t)rndn(4000); }
        } else {
            speed = 0;
            if ((int32_t)(R.now - h->until) >= 0) {
                h->target = (int16_t)(HARE_HOME[i] - 100 + rndn(201));
                h->dir = (int8_t)(h->target < hx ? -1 : 1); h->moving = 1;
            }
        }
        if (h->moving) {
            h->xf += h->dir * (int32_t)dt * speed * 256 / 1000;
            int lo = imax(12, HARE_HOME[i] - BEAST_RANGE), hi = HARE_HOME[i] + BEAST_RANGE;
            if (h->xf < lo << 8 || h->xf > hi << 8) { h->xf = iclamp(h->xf, lo << 8, hi << 8); h->moving = 0; h->until = R.now + 2000; }
        }
    }
    if (fox_alive()) fox_update(dt, x, out);
    bear_update(dt, x);
    were_update(dt, x);
    if (!wolf_alive()) return;
    if (S.wolf_dead) { S.wolf_dead = 0; S.wolf_hits = 0; R.wolf.xf = WOLF_HOME << 8; R.wolf_mad = 0; }
    int wx = R.wolf.xf >> 8, d = x - wx;
    if (R.wolf_mad && (!out || iabs(d) > TUN.wolf_give_px || S.dead)) R.wolf_mad = 0;   /* it gives up */
    if (R.wolf_mad) {                         /* hit (Silver): it charges and bites until it dies or you get away */
        R.wolf.dir = (int8_t)(d < 0 ? -1 : 1);
        if ((int32_t)(R.now - R.wolf.until) < 0) { R.wolf.moving = 0; return; }   /* flinching from an arrow */
        if (iabs(d) > WOLF_REACH) {
            if (!R.wolf.moving) R.wolf.moving = 1;
            R.wolf.xf += R.wolf.dir * (int32_t)dt * TUN.wolf_charge * 256 / 1000;
            R.wolf_bite = R.now + 150;        /* first bite a moment after it reaches you */
            return;
        }
        R.wolf.moving = 0;
        if ((int32_t)(R.now - R.wolf_bite) >= 0) {
            R.wolf_bite = R.now + (uint32_t)TUN.wolf_bite_ms;
            if (S.hp > 0) S.hp--;
            sfx(SFX_GROWL, 3);
            if (S.hp <= 0) beast_got_you("WOLF TOOK ALL YOU CARRIED", CORE_WOLF);
            else say("THE WOLF BITES! -1 HEART");
            R.dirty = 1;
        }
        return;
    }
    if (out && iabs(d) < TUN.wolf_stare_px && (int32_t)(R.now - R.wolf.until) >= 0) {   /* stop and stare */
        R.wolf.moving = 0; R.wolf.dir = (int8_t)(d < 0 ? -1 : 1);
        if (!R.wolf.seen) { R.wolf.seen = 1; say(S.were >= 2 ? "THE WOLF TAKES YOU FOR ITS OWN" : "A WOLF! ITS EYES BURN"); sfx(SFX_GROWL, 3); }
        return;
    }
    if (iabs(d) > TUN.wolf_stare_px + 60) R.wolf.seen = 0;
    R.wolf.moving = 1;
    R.wolf.xf += R.wolf.dir * (int32_t)dt * 30 * 256 / 1000;
    if (R.wolf.xf < (WOLF_HOME - BEAST_RANGE) << 8) R.wolf.dir = 1;
    if (R.wolf.xf > (WOLF_HOME + BEAST_RANGE) << 8) R.wolf.dir = -1;
}
/* Is there game within an arrow's flight in front of you? Then A shoots even by a tree. */
static int arrow_reach(void) { return TUN.arrow_ms * arrow_speed() / 1000 + 14; }
static int wolf_ahead(void)
{
    int d = ((R.wolf.xf >> 8) - px()) * (S.face < 0 ? -1 : 1);
    return R.beasts_ok && !S.under && wolf_alive() && !S.wolf_dead && d > 0 && d < arrow_reach() + 14;   /* + 14: arrow_hits' reach */
}
static int game_ahead(void)
{
    if (!S.tier[UP_BOW] || !S.arrows || !R.beasts_ok || S.under) return 0;
    int x = px(), f = S.face < 0 ? -1 : 1, reach = arrow_reach();
    for (int i = 0; i < NHARES; i++) {
        int d = ((R.hare[i].xf >> 8) - x) * f;
        if (hare_alive(i) && !S.hare_dead[i] && d > 8 && d < reach) return 1;
    }
    int d = ((R.fox.xf >> 8) - x) * f;
    if (fox_alive() && !S.fox_dead && d > 8 && d < reach) return 1;
    d = ((R.wolf.xf >> 8) - x) * f;
    return wolf_alive() && !S.wolf_dead && d > 8 && d < reach;
}
/* An arrow in flight at world x ax: does it hit something? 0 no, AH_FALLS it drops there,
 * AH_STUCK + ST_* it sticks in that one. */
enum { AH_FALLS = 1, AH_GONE /* used up: silver in the werewolf */, AH_STUCK };
static int arrow_hits(int ax)
{
    if (R.arr_ug && were_out() && iabs((R.were.xf >> 8) - ax) <= 16) {
        SB b = sb(R.msg, sizeof R.msg);
        if (!R.arr_sil) { ss(&b, "IT DOESN'T FEEL IT. ONLY SILVER HURTS"); sfx(SFX_GROWL, 3); return AH_FALLS; }
        R.were_hurt_at = R.now | 1; R.were_howl = R.now; R.were_mad = 1;
        if (++S.were_hits >= TUN.were_arrows) {
            R.were_die_at = R.now;
            int first = S.were == 1;
            S.fangs = (uint8_t)imin(99, S.fangs + 1);
            R.fang_at = (R.now + 2500) | 1;           /* a popup shows it once the werewolf lies there */
            S.were = 2; S.were_rest = 0; R.were_mad = 0;
            R.were_body = 1; R.wolf_mad = 0;
            S.bones = (uint16_t)imin(9999, S.bones + TUN.bones_were);
            sfx(SFX_LEVEL, 4);
            if (!first) { ss(&b, "THE WEREWOLF IS DOWN! +"); si(&b, TUN.bones_were); ss(&b, " BONES AND A FANG"); return AH_GONE; }
            R.crystal = 1;                            /* and has_lamp() from now on */
            ss(&b, "+"); si(&b, TUN.bones_were); ss(&b, " BONES AND A FANG. WOLVES WILL LET YOU BE");
            S.were_min = imax(1, S.t - S.born);       /* the winter's first is its speedrun time */
            SB bb = sb(R.banner, sizeof R.banner); ss(&bb, "WEREWOLF SPEEDRUN "); dur(&bb, S.were_min); R.banner_until = R.now + 6000;
            send_were();
        } else {
            ss(&b, "SILVER BURNS IT "); si(&b, S.were_hits); ss(&b, "/"); si(&b, TUN.were_arrows);
            R.were.until = R.now + (uint32_t)TUN.were_hurt_ms; R.were.moving = 0;
            R.were.xf += R.arr_dir * 10 * 256;               /* knocked back a little */
            sfx(SFX_GROWL, 3);
        }
        return AH_GONE;
    }
    if (R.arr_ug) {                           /* shot in the cave: else only the bear is down there */
        if (!bear_alive() || S.bear_dead || bear_asleep() || iabs((R.bear.xf >> 8) - ax) > 16) return 0;
        SB b = sb(R.msg, sizeof R.msg);
        int soft = !R.arr_sil && !S.iron_heads;    /* a bone arrow: it takes a head of iron (Silver, Dec 30), or of silver */
        if (!maple_bow() || soft) {            /* Silver: the first bow can't take the bear, its arrows bounce off */
            ss(&b, !maple_bow() ? "BOUNCED OFF! THE BEAR NEEDS A MAPLE BOW" : "BOUNCED OFF! IT TAKES IRON ARROWHEADS");
            if (!R.bear_mad) R.bear_mad = 1;
            sfx(SFX_GROWL, 3);
            return AH_FALLS;
        }
        /* Silver (Dec 23): a silver arrow takes 3 points, so 3 fell it; the tip stays in the bear, as in the wolf */
        S.bear_hits = (uint8_t)imin(TUN.bear_arrows, S.bear_hits + (R.arr_sil ? TUN.bear_silver_pts : 1));
        R.arr_sil = 0;
        if (S.bear_hits >= TUN.bear_arrows) {
            S.bear_dead = S.t | 1; R.bear_mad = 0; S.bear_bait = 0;
            S.bones = (uint16_t)imin(9999, S.bones + TUN.bones_bear);
            if (!S.bear_suit) { S.bear_suit = 2; ss(&b, "+"); si(&b, TUN.bones_bear); ss(&b, " BONES AND A BEAR SUIT!"); }
            else { ss(&b, "THE BEAR IS DOWN! +"); si(&b, TUN.bones_bear); ss(&b, " BONES"); }
            if (!S.bear_min) {                 /* the winter's first bear: the speedrun time (Silver) */
                S.bear_min = imax(1, S.t - S.born);
                SB bb = sb(R.banner, sizeof R.banner);   /* Silver: show it big, the footer cut it off */
                ss(&bb, "BEAR SPEEDRUN "); dur(&bb, S.bear_min);
                R.banner_until = R.now + 6000;
                send_bear();
            }
            sfx(SFX_LEVEL, 4);
        } else {
            ss(&b, "HIT THE BEAR "); si(&b, S.bear_hits); ss(&b, "/"); si(&b, TUN.bear_arrows);
            if (!R.bear_mad) R.bear_mad = 1;
            R.bear.until = R.now + 250; R.bear.moving = 0;   /* it flinches, then keeps coming */
            sfx(SFX_GROWL, 3);
        }
        return AH_STUCK + ST_BEAR;
    }
    for (int i = 0; i < NHARES; i++) {
        if (!hare_alive(i) || S.hare_dead[i] || iabs((R.hare[i].xf >> 8) - ax) > 6) continue;
        S.hare_dead[i] = S.t | 1;
        S.bones = (uint16_t)imin(9999, S.bones + TUN.bones_hare);
        SB b = sb(R.msg, sizeof R.msg); ss(&b, "GOT A HARE! +"); si(&b, TUN.bones_hare); ss(&b, " BONES");
        sfx(SFX_CATCH, 4);
        return AH_FALLS;
    }
    if (fox_alive() && !S.fox_dead && iabs((R.fox.xf >> 8) - ax) <= 8) {
        SB b = sb(R.msg, sizeof R.msg);
        if (++S.fox_hits >= TUN.fox_arrows) {
            S.fox_dead = S.t | 1;
            S.bones = (uint16_t)imin(9999, S.bones + TUN.bones_fox);
            ss(&b, "GOT THE FOX! +"); si(&b, TUN.bones_fox); ss(&b, " BONES");
            sfx(SFX_CATCH, 4);
        } else {                              /* hit: it bolts away from you */
            ss(&b, "HIT THE FOX "); si(&b, S.fox_hits); ss(&b, "/"); si(&b, TUN.fox_arrows);
            R.fox.dir = R.arr_dir; R.fox.until = R.now + 2500;
            sfx(SFX_BAD, 2);
        }
        return AH_STUCK + ST_FOX;
    }
    if (wolf_alive() && !S.wolf_dead && iabs((R.wolf.xf >> 8) - ax) <= 14) {
        SB b = sb(R.msg, sizeof R.msg);
        int sil = R.arr_sil;                   /* Silver: one silver arrow fells it; the tip stays in the wolf */
        R.arr_sil = 0;
        if (++S.wolf_hits >= TUN.wolf_arrows || sil) {
            S.wolf_dead = S.t | 1; R.wolf_mad = 0;
            S.bones = (uint16_t)imin(9999, S.bones + TUN.bones_wolf);
            ss(&b, "THE WOLF IS DOWN! +"); si(&b, TUN.bones_wolf); ss(&b, " BONES");
            if (!S.bed_fur) { S.bed_fur = 1;
                S.silver = (uint8_t)imin(99, S.silver + TUN.wolf_silver);   /* Dec 25: silver before the bear, enough for a batch of tips. Only the first: a wolf comes back every hour */
                if (TUN.wolf_silver) { ss(&b, ", "); si(&b, TUN.wolf_silver); ss(&b, " SILVER"); }
                ss(&b, ", FUR");
            }   /* Silver: its fur goes on the bed */
            if (!S.wolf_head) { S.wolf_head = 2; ss(&b, ", HEAD"); }   /* and its head on yours (Silver, Dec 26); a winter whose first wolf fell while the werewolf had it gets it from the next */
            sfx(SFX_LEVEL, 4);
        } else {
            ss(&b, R.wolf_mad || S.were >= 2 ? "HIT THE WOLF " : "THE WOLF ATTACKS! "); si(&b, S.wolf_hits); ss(&b, "/"); si(&b, TUN.wolf_arrows);
            R.wolf_mad = S.were < 2; R.wolf.until = R.now + 200;   /* who killed the werewolf is one of its own */
            R.wolf.moving = 0;   /* a short flinch, then at you */
            sfx(SFX_GROWL, 3);
        }
        return AH_STUCK + ST_WOLF;
    }
    return 0;
}
/* Arrows that landed (Silver, Dec 23): arrow_loss_pct of them break, every other one stays until you pick it up,
 * with the game closed too: on the ground (S.lying, a few px apart they are one bundle) or stuck in the bear, the
 * wolf or the fox (S.stuck), which drops them all where it falls. */
static void lying_remove(int i) { S.nlying--; for (; i < S.nlying; i++) S.lying[i] = S.lying[i + 1]; }
static void arrow_lie(int x, int ug, int left, int n, int sil)
{
    if (!n) return;
    x = iclamp(x, ug ? CAVE_L + 24 : 12, ug ? CAVE_R - 24 : walk_end());   /* as far as you can walk */
    for (int i = 0; i < S.nlying; i++) {
        Bundle *q = &S.lying[i];
        if (!(q->at & LIE_UG) == !!ug || iabs((q->at & LIE_X) - x) > 3 || q->n + n > 255) continue;
        q->n = (uint8_t)(q->n + n); q->sil = (uint8_t)(q->sil + sil);
        return;
    }
    if (S.nlying >= NLYING) {                 /* no room: the two bundles nearest each other become one, so none is lost */
        int bi = -1, bj = 0, best = 1 << 30;
        for (int i = 0; i < S.nlying; i++)
            for (int j = i + 1; j < S.nlying; j++) {
                int d = iabs((S.lying[i].at & LIE_X) - (S.lying[j].at & LIE_X));
                if (((S.lying[i].at ^ S.lying[j].at) & LIE_UG) || S.lying[i].n + S.lying[j].n > 255 || d >= best) continue;
                best = d; bi = i; bj = j;
            }
        if (bi < 0) return;
        S.lying[bi].n = (uint8_t)(S.lying[bi].n + S.lying[bj].n); S.lying[bi].sil = (uint8_t)(S.lying[bi].sil + S.lying[bj].sil);
        lying_remove(bj);
    }
    Bundle *q = &S.lying[S.nlying++];
    q->at = (uint16_t)(x | (ug ? LIE_UG : 0) | (left ? LIE_LEFT : 0)); q->n = (uint8_t)n; q->sil = (uint8_t)sil;
}
/* The flying arrow stops at x: hit is what arrow_hits said, 0 = the ground. */
static void arrow_end(int x, int hit)
{
    int k = hit - AH_STUCK;
    R.arr_state = 0; R.dirty = 1;
    if (hit == AH_GONE) { R.arr_sil = 0; return; }
    int iron = S.iron_heads && !R.arr_sil;       /* an iron head: it is gone only when its arrow breaks */
    if (rndn(100) < (iron ? TUN.arrow_iron_pct : TUN.arrow_loss_pct)) { S.iron_heads = (uint8_t)(S.iron_heads - iron); if (!hit) say("THE ARROW BROKE"); }
    else if (k < 0) arrow_lie(x, R.arr_ug, R.arr_dir < 0, 1, R.arr_sil);
    else { S.stuck[k]++; S.stuck_sil[k] = (uint8_t)(S.stuck_sil[k] + R.arr_sil); }
    R.arr_sil = 0;
    if (k < 0 || !(k == ST_BEAR ? S.bear_dead : k == ST_WOLF ? S.wolf_dead : S.fox_dead)) return;
    arrow_lie((k == ST_BEAR ? R.bear.xf : k == ST_WOLF ? R.wolf.xf : R.fox.xf) >> 8, k == ST_BEAR, R.arr_dir < 0, S.stuck[k], S.stuck_sil[k]);
    S.stuck[k] = S.stuck_sil[k] = 0;
}
/* Whatever is still in the air comes down now: before the next shot, a knock-out or the game closing. */
static void arrow_drop(void)
{
    if (R.arr_state == 1) arrow_end(R.arr_x0 + R.arr_dir * R.arr_fly * arrow_speed() / 1000, 0);
}
static void arrow_update(void)
{
    if (R.arr_state == 1 && (int32_t)(R.now - R.arr_t0) >= 0) {
        int to = imin((int)(R.now - R.arr_t0), R.arr_fly) * arrow_speed() / 1000, d = R.arr_d, hit = 0;
        do { d = imin(d + 8, to); hit = arrow_hits(R.arr_x0 + R.arr_dir * d); } while (!hit && d < to);   /* step by step: a slow frame doesn't carry it past a hare */
        R.arr_d = (uint16_t)d;
        if (hit) arrow_end(R.arr_x0 + R.arr_dir * d, hit);
        else if ((int32_t)(R.now - R.arr_t0) >= R.arr_fly) arrow_drop();
    }
    int x = px(), x0 = iabs(x - R.arr_px) > 40 ? x : R.arr_px;     /* all you passed since the last frame */
    R.arr_px = (int16_t)x;
    for (int i = S.nlying - 1; i >= 0; i--) {
        Bundle *q = &S.lying[i];
        int lx = q->at & LIE_X, n = imin(q->n, 99 - S.arrows);      /* a full quiver leaves the rest */
        if (!(q->at & LIE_UG) != !S.under || lx < imin(x, x0) - 4 || lx > imax(x, x0) + 4 || n <= 0) continue;
        int sil = imin(q->sil, n);
        S.arrows = (uint8_t)(S.arrows + n); S.sil_arrows = (uint8_t)(S.sil_arrows + sil);
        q->n = (uint8_t)(q->n - n); q->sil = (uint8_t)(q->sil - sil);
        if (!q->n) lying_remove(i);
        if (n == 1) say("PICKED UP THE ARROW");
        else { SB b = sb(R.msg, sizeof R.msg); ss(&b, "PICKED UP "); si(&b, n); ss(&b, " ARROWS"); }
        R.dirty = 1;
    }
}
/* Chopping goes on by itself till the sled is full (Silver, Dec 24): when a tree falls you walk to the nearest
 * standing one of its kind within chop_walk_px (input() walks) and start on it. */
static void chop_start(int i)
{
    R.chop_to = 0; R.walking = 0;
    R.chop = i; R.chop_start = R.now; R.swings = 0; R.need = log_swings(tree(i)->kind);
    int side = chop_side(i);
    set_px(TREE_POS[i].x + 13 * side); S.face = (int8_t)-side;
    SB b = sb(R.msg, sizeof R.msg); ss(&b, "CHOPPING "); ss(&b, TREE[tree(i)->kind].name); ss(&b, "...");
}
static int next_tree(int from)
{
    int best = -1, d = TUN.chop_walk_px + 1;
    for (int i = 0; i < NTREES_ALL; i++) {
        int di = iabs(TREE_POS[i].x - TREE_POS[from].x);
        if (i != from && tree(i)->kind == tree(from)->kind && tree(i)->left > 0 && di < d) { d = di; best = i; }
    }
    return best;
}
/* Treasure maps (Silver, Dec 24): a nest holds one now and then, one at a time. Each shows a place in the woods
 * with an X (draw_tmap: the trees and landmarks as they stand); with a map in the pack A on open ground digs,
 * and right on the X there is a chest: Kalev's hatchet the first time in a winter (a look for the axe),
 * then his mittens, then his thermos, then something by luck (Silver, Dec 24). */
enum { CH_AXE, CH_MITTENS, CH_THERMOS, CH_SILVER, CH_BONES, CH_WORMS, CH_PUSKAR, CH_SPOON };
static const struct { int16_t x, left; } TMAP[] = {   /* the X, and where the picture starts (TMAP_SPAN px of the world) */
    {BOG_OLD + 128, BOG_OLD}, {MIX_X + 56, MIX_X - 94}, {RIVER_X + 34, RIVER_X - 120}, {OLD_X + 177, OLD_X + 20}, {WEST + 251, WEST + 100}, {DARK_X + 151, DARK_X + 20}};
#define NTMAPS ((int)(sizeof TMAP / sizeof TMAP[0]))
#define TMAP_SPAN 300
static int pack_grid(void);
static void treasure_finish(void)
{
    int x = TMAP[(S.tmap - 1) % NTMAPS].x, d = iabs(px() - x);
    if (d > TUN.map_dig_px) { say(d <= 24 ? "NOTHING, BUT IT IS CLOSE!" : "NOTHING HERE"); sfx(SFX_LOG, 1); return; }
    S.tmap = 0;
    R.chest_x = (int16_t)(px() + 17 * S.face); R.chest_t = R.now | 1;
    if (!S.hatchet) {
        R.chest_has = CH_AXE;
        S.hatchet = 2;
        SB b = sb(R.banner, sizeof R.banner); ss(&b, "KALEV'S HATCHET!"); R.banner_until = R.now + 5000;
        say("ON AND OFF: THE CHANGING ROOM");
    } else if (!S.mittens) {
        R.chest_has = CH_MITTENS;
        S.mittens = 1;
        SB b = sb(R.banner, sizeof R.banner); ss(&b, "KALEV'S MITTENS!"); R.banner_until = R.now + 5000;
        say("YOU TIRE SLOWER OUTSIDE");
    } else if (!S.thermos) {
        R.chest_has = CH_THERMOS;
        S.thermos = 1;
        SB b = sb(R.banner, sizeof R.banner); ss(&b, "KALEV'S THERMOS!"); R.banner_until = R.now + 5000;
        say("HOT TEA: DRINK IT IN THE PACK");
    } else {
        SB b = sb(R.msg, sizeof R.msg); ss(&b, "A CHEST! ");
        int r = rndn(100);
        if ((r -= TUN.chest_silver_pct) < 0) { R.chest_has = CH_SILVER; S.silver = (uint8_t)imin(99, S.silver + TUN.map_silver); ss(&b, "+"); si(&b, TUN.map_silver); ss(&b, " SILVER"); }
        else if ((r -= TUN.chest_bones_pct) < 0) { R.chest_has = CH_BONES; S.bones = (uint16_t)imin(9999, S.bones + TUN.chest_bones); ss(&b, "+"); si(&b, TUN.chest_bones); ss(&b, " BONES"); }
        else if ((r -= TUN.chest_worms_pct) < 0) { R.chest_has = CH_WORMS; worms_add(TUN.chest_worms, 0); ss(&b, "+"); si(&b, TUN.chest_worms); ss(&b, " WORMS"); }
        else if ((r -= TUN.chest_puskar_pct) < 0) { R.chest_has = CH_PUSKAR; S.puskar = (uint8_t)imin(99, S.puskar + TUN.chest_puskar); ss(&b, "+"); si(&b, TUN.chest_puskar); ss(&b, " PUSKAR"); }
        else {                                       /* a fancy lure; it goes on its string */
            uint16_t *n = &S.spoon[TR_MAPLE][SPN_GOLD];
            R.chest_has = CH_SPOON; *n = (uint16_t)imin(9999, *n + 1);
            ss(&b, "A GOLDEN LURE");
        }
    }
    SFX(SFX_LEVEL);
    R.dirty = 1;
}
/* A by a bird's nest (Silver, Dec 24): what is in it is yours at once, and a popup says what it was (draw_nest_pop).
 * Chopping goes on meanwhile. With a full pack it stays where it is, whatever is in it (Silver, Dec 24). */
static void map_found(void)
{
    R.pack_sel = (uint8_t)pack_grid();                     /* the pack opens on it */
    S.tmap = (uint8_t)(1 + rndn(NTMAPS));
    SFX(SFX_LEVEL);
}
/* A bottle on the kirp (Silver, Dec 24: bottles from fishing with a clue scroll or just a short message; odds and
 * texts are Claude's). It comes up instead of the fish, which stays at the hole, and the worm stays on the hook.
 * What they say is post(): one after another, so none repeats until all are read. */
static void bottle_finish(void)
{
    int map = !S.tmap && S.npack < pack_cap() && (R.bottle_next ? R.bottle_next == 2 : rndn(100) < TUN.bottle_map_pct);
    R.bottle_next = 0;
    R.nest_pop_t = R.now; R.msg[0] = 0;
    if (map) { map_found(); R.nest_pop = NP_BOTTLE_MAP; }
    else {
        R.note = (uint8_t)(S.notes % NPOST); S.notes = (uint8_t)((R.note + 1) % NPOST);
        R.nest_pop = NP_NOTE; SFX(SFX_GIFT);
    }
    R.dirty = 1;
}
static int note_ms(void) { int n = 0; for (const char *t = tr(post(R.note % NPOST)); *t; t++) n++; return TUN.note_pop_ms * imax(60, n) / 60; }   /* a long one takes longer to read */
static void nest_take(int i)
{
    int r = rndn(100) - TUN.nest_silver_pct, map = R.nest_map == i + 1;
    if (S.tmap) map = 0;
    else if (!map) { int m = r - TUN.nest_bones_pct - TUN.nest_worms_pct - TUN.nest_fibre_pct; map = m >= 0 && m < TUN.nest_map_pct; }
    R.nest_pop_t = R.now; R.msg[0] = 0;
    R.walking = 0; R.auto_dir = 0; R.run = 0;
    R.nest_map = 0; tree(i)->nest = 0;
    if (map) { map_found(); R.nest_pop = NP_MAP; }
    else if (r < 0) { S.silver = (uint8_t)imin(99, S.silver + 1); R.nest_pop = NP_SILVER; SFX(SFX_LEVEL); }
    else if ((r -= TUN.nest_bones_pct) < 0) { S.bones = (uint16_t)imin(9999, S.bones + TUN.nest_bones); R.nest_pop = NP_BONES; SFX(SFX_GIFT); }
    else if ((r -= TUN.nest_worms_pct) < 0) { worms_add(TUN.nest_worms, 0); R.nest_pop = NP_WORMS; SFX(SFX_GIFT); }
    else if ((r -= TUN.nest_fibre_pct) < 0) { S.fibres = (uint8_t)imin(99, S.fibres + TUN.nest_fibres); R.nest_pop = NP_FIBRES; SFX(SFX_GIFT); }
    else { R.nest_pop = NP_EMPTY; sfx(SFX_LOG, 1); }
    R.dirty = 1;
}
static void dip_water(int hi, int x);
static int gear_at(int x);
static void gear_a(int g);
static void press_a(void)
{
    if (busy()) return;
    int z = zone(), x = px();
    if (z == Z_WOODS) {
        if (near_cat(x)) { cat_offer(); return; }
        if (near_rshop(x)) { R.shop_open = 2; R.shop_sel = 0; say(S.fangs ? "RIVER NEIGHBOUR: A FANG? DON'T LOSE IT" : "RIVER NEIGHBOUR: GOT PUSKAR?"); return; }
        int pi = plot_at(x);
        if (pi >= 0) { plot_act(pi); return; }
        if (at_compost(x)) { compost_act(); return; }
        if (at_willow(x)) { willow_act(); return; }
        if (iron_at(x) >= 0 && !(S.tmap && S.iron_wait[iron_at(x)])) { iron_act(iron_at(x)); return; }
        if (iabs(x - CAVE_X) <= 10) { say("A CAVE. ↓:CLIMB IN"); return; }
        int i = tree_at(x);
        if (i < 0 && S.tmap) { say("DIGGING..."); sfx(SFX_LOG, 1); start_act(ACT_TREASURE, &SPR_a_dig, 900); return; }
        if (i < 0) { say("FIND A TREE"); return; }
        Tree *tr = tree(i);
        const TreeInfo *info = &TREE[tr->kind];
        if (tr->left <= 0) { say("ONLY A STUMP"); return; }
        if (lv(S.wc_xp) < info->req) { SB b = sb(R.msg, sizeof R.msg); ss(&b, "NEED WOODCUT "); si(&b, info->req); return; }
        if (S.nsled >= sled_cap()) { say("THE SLED IS FULL"); return; }
        if (R.chop == i) { R.chop = -1; say("STOPPED"); return; }
        R.chop_to = (uint8_t)(i + 1); R.chop_go = R.now; R.msg[0] = 0;   /* input() walks there and starts */
        return;
    }
    if (gear_at(x)) { gear_a(gear_at(x)); return; }
    if (z == Z_HOME) { if (iabs(x - HATCH_X) <= 8) say("↓:CLIMB IN"); else say("THE HATCH >"); return; }
    if (z == Z_CAVE) { if (iabs(x - CAVE_X) <= 8) say("↑:CLIMB OUT"); else if (at_ore(x)) mine_a(); else if (at_lair(x) && bear_asleep()) bait_a(); else if (at_lair(x) && burrow_open()) burrow_a(); else say("COLD, DARK AND QUIET"); return; }
    if (z == Z_LOW) {
        int lk = lroom_dig_at(x);
        if (lk < 0) R.dig_ask = 0;
        if (lk >= 0) lroom_dig(lk);
        else if (at_tank(x)) tank_a();
        else if (at_altar(x)) altar_a();
        else if (at_sauna(x)) smoke_a();
        else if (at_wbed(x)) wbed_a();
        else if (at_anvil(x)) { R.craft_open = 3; R.walking = 0; R.auto_dir = 0; R.msg[0] = 0; }
        else if (at_smith(x)) smelt_a();
        else if (iabs(x - HATCH_X) <= 8) say("↑:CLIMB UP");
        else if (at_bed(x)) { S.asleep = 1; R.walking = 0; set_px(BED_SPOT); S.face = -1; say("SLEEPING... ZZZ"); R.dirty = 1; }
        else say("THE SLEEPING ROOM");
        return;
    }
    if (z == Z_BUNKER) {
        int sp = spot(x);
        if (sp != SP_DIG && sp != SP_RDIG && sp != SP_LADDER) R.dig_ask = 0;
        switch (sp) {
        case SP_DIG: dig(); return;
        case SP_SHOP: R.craft_open = 1; return;
        case SP_SHED: { SB b = sb(R.msg, sizeof R.msg); log_counts(&b); return; }
        case SP_CELLAR: cellar_store(); return;
        case SP_STILL: still_a(); return;
        case SP_RDIG: radio_dig(); return;
        case SP_RADIO:
            R.radio_open = 1; R.radio_rec = 0; R.radio_sel = 0; R.walking = 0; R.auto_dir = 0; R.news_k = 0; R.news_seed = rnd();
            if (!R.radio_on_ms) R.radio_on_ms = R.now | 1;
            set_px(STOOL_X); S.face = -1;                   /* on the stool, facing the radio */
            say("RADIO ON");
            sfx(SFX_LOG, 1);
            return;
        case SP_LADDER: say("↑:CLIMB OUT ↓:DOWN"); return;
        case SP_CLOTHES:                                    /* Silver: the coat and boots right of the ladder */
            if (PART_N) { R.char_open = 1; R.char_sel = 0; R.walking = 0; R.auto_dir = 0; } else say("THE CHANGING ROOM");
            return;
        case SP_STOVE: break;
        default: say("STOVE < LADDER. BED BELOW"); return;
        }
        if (S.stove <= 0) { say("COLD STOVE. ↓:ADD LOG"); return; }
        /* Silver: potatoes are money (and later moonshine), not food: no baking */
        if (raw_big() < 0) { say("NO RAW FISH"); return; }
        cook_start(OFS + 404);
        return;
    }
    /* ice */
    int hi = hole_at(x);
    if (hi < 0 && near_shop(x)) {
        int first = !S.task;
        if (first) task_new();
        R.shop_open = 1; R.shop_sel = 0; say(first ? "NEIGHBOUR: BRING ME FISH, I PAY IN POINTS" : "NEIGHBOUR: ANY FISH FOR ME, EH?");
        return;
    }
    if (hi < 0) {
        if (tent_cook_at(x)) { tent_cook(); return; }
        if (tent_round(x)) { say("TOO CLOSE TO THE TENT"); return; }
        if (in_tent(x)) x = TENT_X;   /* always its middle */
        else for (int i = 0; i < S.nholes; i++) if (iabs(S.holes[i].x - x) < TUN.hole_gap) { say("TOO CLOSE"); return; }
        if (SPR_a_neighbour_jig.frames && iabs(x - NEIGH_HOLE) < TUN.hole_gap) { say("THAT IS HIS SPOT"); return; }
        if (on_lake(x) && x < OFS + 628) { say("FURTHER OUT"); return; }   /* before the limit: no hole freezes for nothing */
        int old = drill_room(x);
        if (old == -1) {
            SB b = sb(R.msg, sizeof R.msg);
            if (rest_left()) { ss(&b, "HOLES RESTING. ONE BACK IN "); si(&b, rest_left()); ss(&b, " MIN"); }
            else { ss(&b, "MAX "); si(&b, max_holes()); ss(&b, " HOLES"); }
            sfx(SFX_BAD, 2); return;
        }
        for (; old >= 0; old = drill_room(x)) {   /* Silver: at the limit the oldest hole without a line freezes over (more if rested ones are back); a fished-out one waits out its rest */
            for (int i = old; i < S.nholes - 1; i++) S.holes[i] = S.holes[i + 1];
            S.nholes--;
            if (R.act_hole == old) R.act_hole = -1; else if (R.act_hole > old) R.act_hole--;
        }
        Hole *h = &S.holes[S.nholes++];
        mset(h, 0, sizeof *h);
        h->x = (int16_t)x; h->made = S.t;
        set_px(x);
        say("DRILLING...");
        S.tips |= TIP_ICE;                /* done it: skip the hint */
        sfx(SFX_DRILL, 7);
        start_act(ACT_DRILL, &SPR_a_drill, (uint32_t)imax(200, S.auger ? TUN.drill_ms * TUN.auger_pct / 100 : TUN.drill_ms));
        return;
    }
    Hole *h = &S.holes[hi];
    if (h->flag) { R.land_jig = 0; land(hi); return; }
    if (h->fish >= F_NET) { say("THE OTHER END GOES IN A HOLE CLOSE BY"); return; }
    if (h->fish) { say("WAITING..."); return; }
    { int k = leg_out(h->x); if (k >= 0) { leg_free(k, h->x); return; } }
    dip_water(hi, x);                     /* Silver (Dec 20): A draws water, UP sets the und */
}

__attribute__((noinline)) static int gear_at(int x)                       /* standing at the net or the longline, at either of its holes or between them: which one, 0 = neither */
{
    int a, b, hi = S.under ? -1 : hole_at(x);
    if (hi >= 0) return S.holes[hi].fish >= F_NET && gear_out(S.holes[hi].fish) ? S.holes[hi].fish : 0;   /* another hole between its two (net_span) is its own */
    for (int g = F_NET; g <= F_LONG && !S.under; g++) if (gear_ends(g, &a, &b) == 2 && x >= S.holes[a].x - 12 && x <= S.holes[b].x + 12) return g;
    return 0;
}
/* A hole they can hang from: not the tent's, not fished out. */
static int net_hole(const Hole *h) { return !(S.tent && h->x == TENT_X) && !hole_resting(h); }
/* The net only goes in the lake, the longline wherever an und does: the rivers too, once your level is enough for them (Silver, Dec 27). */
static int gear_water(int g, int x) { return on_lake(x) || (g == F_LONG && lv(S.fish_xp) >= (on_black(x) ? TUN.black_lv : TUN.trout_lv)); }
/* The free hole, or the one with g's first end in it, close enough to x; -1: none, or g is out or not made. hi: the hole at x itself, -1 none yet */
static int gear_pair(int g, int x, int hi)
{
    int a, b, best = -1, n = gear_ends(g, &a, &b);
    if (!(g == F_NET ? S.net_min : S.long_min) || n == 2) return -1;
    for (int i = 0; i < S.nholes; i++) {
        const Hole *h = &S.holes[i];
        int d = iabs(h->x - x);
        if (i == hi || !net_hole(h) || d > TUN.net_span || (n ? i != a : h->fish) || on_river(h->x) != on_river(x) || on_black(h->x) != on_black(x)) continue;
        if (best < 0 || d < iabs(S.holes[best].x - x)) best = i;
    }
    return best;
}
/* Which of them can hang from a hole at x, no nearer than gap to the other one: the one with an end in already, else, with a line to spare, the net first. 0 = neither */
__attribute__((noinline)) static int gear_for(int x, int hi, int gap)
{
    int a, b;
    for (int ends = 1; ends >= (lines_out() >= max_lines()); ends--)
        for (int g = F_NET; g <= F_LONG; g++) {
            int i = gear_water(g, x) && gear_ends(g, &a, &b) == ends ? gear_pair(g, x, hi) : -1;
            if (i >= 0 && iabs(S.holes[i].x - x) >= gap) return g;
        }
    return 0;
}
static int net_drill(int x) { return gear_for(x, -1, TUN.hole_gap); }   /* a hole drilled here would do for it */
static int net_fits(int hi) { return !S.holes[hi].fish && net_hole(&S.holes[hi]) ? gear_for(S.holes[hi].x, hi, 0) : 0; }
/* A small fish from the pack on every empty hook of the longline, the kind you chose last for an und first, in the black river the biggest. The first
 * river needs none, as with an und. How many hooks are ready then */
__attribute__((noinline)) static int hooks_bait(void)
{
    int n = hooks_baited(), k = 0, x = long_x(), black = on_black(x);
    for (; n < long_hooks() && (on_river(x) || (k = bait_auto(black)) != 0); n++) {
        int b = 0;
        S.hook_cm[n] = 0; S.on_hook[n] = 0;
        if (!on_river(x)) {
            int i = bait_item(k, black);
            while (BAITS[b] != k) b++;
            S.hook_cm[n] = (uint8_t)imax(1, S.pack[i].cm);
            remove_item(i);
        }
        S.hooks = (uint16_t)(S.hooks | (b + 1) << 2 * n);
    }
    R.dirty = 1;
    return n;
}
static void say_hooks(const char *t, int n) { SB b = sb(R.msg, sizeof R.msg); ss(&b, t); si(&b, n); ss(&b, "/"); si(&b, long_hooks()); }
static void net_set(int hi)                     /* UP at such a hole: an und with an end of it. Both ends together take one of your lines */
{
    int a, b, g = net_fits(hi), n = gear_ends(g, &a, &b);
    Hole *h = &S.holes[hi];
    h->fish = (uint8_t)g; h->flag = 0; h->ready_s = 0x7fffffffffffffffLL;   /* it never bites like a line */
    if (g == F_NET) S.net_min = 1; else { S.long_min = 1; S.hooks = 0; }
    if (n && g == F_LONG && on_river(h->x)) { hooks_bait(); say("THE LONGLINE IS SET"); }
    else if (!n) say("ONE END IS IN. NOW THE OTHER HOLE");
    else if (g == F_NET) say("THE NET IS SET");
    else say_hooks("LONGLINE SET. HOOKS BAITED: ", hooks_bait());
    S.tips |= TIP_LINE;
    start_act(ACT_SETLINE, &SPR_a_setline, 600);
    R.dirty = 1;
}
__attribute__((noinline)) static void put_fish(int f, int64_t mm)         /* a raw one into the pack, there must be room */
{
    int w = imin(65535, (int)(mm * mm * mm * GK[f] / 10000 / 1000));
    add_item(RAW_OF[f]);
    Item *it = &S.pack[S.npack - 1];
    it->cm = (uint8_t)imin(255, (int)(mm / 10)); it->g[0] = (uint8_t)w; it->g[1] = (uint8_t)(w >> 8);
}
static void gear_lift(int g)
{
    R.walking = 0; R.auto_dir = 0;
    if (S.npack >= pack_cap()) { say("PACK FULL"); sfx(SFX_BAD, 2); return; }
    say(g == F_NET ? "HAULING THE NET..." : "HAULING THE LONGLINE...");
    start_act(ACT_LIFT, &SPR_a_pull, 1040);
}
static void gear_take(int g)                    /* UP at an end of it: the fish first, then all of it, to set it elsewhere */
{
    if (gear_out(g) && gear_fish(g)) { gear_lift(g); return; }
    int n = g == F_LONG && !on_river(long_x()) ? hooks_baited() : 0;
    if (S.npack + n > pack_cap()) { say("PACK FULL"); sfx(SFX_BAD, 2); return; }
    for (int k = 0; k < n; k++) put_fish(BAITS[(S.hooks >> 2 * k & 3) - 1], S.hook_cm[k] * 10);   /* the bait comes along */
    gear_free(g);
    say(g == F_NET ? "YOU TOOK THE NET OUT" : "YOU TOOK THE LONGLINE OUT");
    start_act(ACT_SETLINE, &SPR_a_pull, 1040);
    R.dirty = 1;
}
static int hooks_free(void) { return hooks_baited() < long_hooks() && bait_kinds(); }   /* a hook to bait, and something to put on it */
static void gear_a(int g)                       /* A: lifts the fish, or baits the longline's empty hooks */
{
    if (gear_fish(g)) { gear_lift(g); return; }
    R.walking = 0; R.auto_dir = 0;
    if (g == F_LONG && hooks_free()) { say_hooks("HOOKS BAITED: ", hooks_bait()); start_act(ACT_SETLINE, &SPR_a_setline, 600); return; }
    if (g == F_LONG && !S.hooks) { say("BAIT: RAW ROACH/PERCH"); return; }
    int e = g == F_NET ? net_every() : long_every();
    SB b = sb(R.msg, sizeof R.msg); ss(&b, "NOTHING IN IT YET. A FISH IN "); dur(&b, e - ((g == F_NET ? S.net_min : S.long_min) - 1) % e);
}
static void long_lift_finish(void);
/* Everything that fits goes into the pack. From the net an ordinary size for its kind: no trophies and no records, those take a line. */
static void gear_lift_finish(void)
{
    if (gear_at(px()) == F_LONG) { long_lift_finish(); return; }
    int n = 0, xp = 0, l0 = lv(S.fish_xp), far = px() >= FAR_X;
    while (net_fish() && S.npack < pack_cap()) {
        int r = rndn(100), f, lo, hi;
        f = r < TUN.net_white_pct ? F_WHITEFISH : r < TUN.net_white_pct + TUN.net_big_pct ? lake_big(F_PERCH, far, 0) : net_small(far);
        fish_cm_range(f, &lo, &hi);
        r = rndn(1000);
        put_fish(f, lo * 10 + r * r / 1000 * (hi - lo) / 100);
        ++*(f == F_PIKE ? &S.caught_pike : f == F_ROACH ? &S.caught_roach : f == F_BURBOT ? &S.caught_burbot : f == F_RUFF ? &S.caught_ruff : f == F_BREAM ? &S.caught_bream :
            f == F_ZANDER ? &S.caught_zander : f == F_WHITEFISH ? &S.caught_whitefish : f == F_IDE ? &S.caught_black[0] : &S.caught_perch);
        xp += fish_xp_of(f) * TUN.net_xp_pct / 100;
        S.net_min = (uint16_t)(S.net_min - net_every());
        n++;
    }
    if (!n) return;
    S.fish_xp += xp; pop_xp(xp);
    SB b = sb(R.msg, sizeof R.msg); ss(&b, "FROM THE NET: "); si(&b, n); ss(&b, " FISH");
    if (net_fish()) ss(&b, ". PACK FULL");
    if (task_have()) task_say(&b);
    sfx(SFX_CATCH, 4);
    if (lv(S.fish_xp) > l0) banner("FISHING", lv(S.fish_xp));
    R.dirty = 1;
}

/* The size of a fish that is caught at x: R.fish_cm, R.fish_g. */
static void roll_size(int f, int x, int pulled)
{
    int l = lv(S.fish_xp);
    int far = on_far(x), lo, hi2;
    fish_cm_range(f, &lo, &hi2);
    hi2 += far * (hi2 - lo) / 10;               /* Silver, Dec 22: the fish like the shore too, only the biggest keep to the deep */
    int r = rndn(1000);
    if (luck_on() && rndn(100) < TUN.luck_pct) r = imax(r, rndn(1000));   /* the altar (Silver): big ones a bit likelier */
    int r2 = rndn(1000);
    if (pulled) r = imax(r, r2);           /* pulled out in time (Dec 26): the same second try */
    uint32_t rest = hash32(rnd());         /* the dice after the tries, however many those are: what you see on the hook stays (catch_size) */
    int fat = (R.jig_x || R.land_jig) && R.jig_worm == 2;
    for (int i = 0; fat && i < TUN.fat_tries; i++) r = imax(r, rndn(1000));   /* a fat worm (Silver, Dec 26: bigger fish, not faster bites) */
    if ((R.jig_x || R.land_jig) && R.jig_dep == DEP_BOT && f != F_SALMON)   /* the bigger ones keep to the bottom (Dec 26); the salmon bites only there and is hard enough to land */
        for (int i = 0; i < TUN.deep_tries; i++) r = imax(r, rndn(1000));
    for (int i = 0; S.thanks && i < TUN.thanks_tries; i++) r = imax(r, rndn(1000));   /* nature's thanks: each fish landed takes one (land_finish) */
    if (leg_freed(f)) r = imax(r, rndn(1000));      /* its legend was let go (Silver, Dec 24): the same second try, every time */
    S.rng = rest;
    int top = imax(1, TUN.max_lvl) * 100, miss = imax(0, TUN.max_lvl - l) * TUN.size_lvl_pct;   /* Silver, Dec 22: the level matters only a little */
    int skew = (r * r / 1000 * miss + r * (top - miss)) / top;
    int mm = lo * 10 + skew * (hi2 - lo) / 100;
    /* More different sizes (Silver, Dec 26): now and then a really small one, under its kind's usual sizes, or one a bit over them. A fat worm or nature's
     * thanks brings no small ones and twice the big. The very big ones are still the trophies below. */
    int more = fat || S.thanks, p = rndn(100);
    if (p < TUN.small_pct) { if (!more) mm = lo * 10 - lo * TUN.small_by_pct * rndn(1000) / 10000; }
    else if (p >= 100 - TUN.large_pct * (1 + more)) mm = hi2 * 10 + 10 + hi2 * TUN.large_by_pct * rndn(1000) / 10000;
    /* Trophy fish (Silver, Dec 21: "all players must not share the top of the hiscores"): a rare fish
     * outgrows its kind's usual range; every trophy_step_pct longer is half as likely again, so a
     * record can always be beaten but each one is rarer. Weights vary, so two never tie. The server's
     * fish_ok mirrors this. */
    int one = imax(1, TUN.trophy_one_in) * (top + miss) / top;
    if (luck_on()) one = imax(1, one * 2 / 3);
    if (fat) one = imax(1, one / imax(1, TUN.fat_trophy_x));
    if (rndn(one) == 0) {
        int k = 0;
        while (k < 14 && (rnd() >> 16 & 1)) k++;
        mm = hi2 * 10 + hi2 * (k * 1000 + rndn(1000)) / 1000 * TUN.trophy_step_pct / 10;
    }
    R.fish_cm = mm / 10;
    R.fish_g = (int)((int64_t)mm * mm * mm * GK[fish_ok(f)] / 10000 * (950 + rndn(101)) / 1000000);
}
/* The size of the fish at the kirp (h 0) or on h's und is settled before you land it, so it can be seen (Silver, Dec 28: sizes as they really are): dice of its own, from the
 * kirp's draw (kirp_key) or the second the und's fish bites. A small fish so doesn't get bigger by moving the kirp or loading again. */
static void catch_size(const Hole *h, int f, int x, int pulled)
{
    uint32_t rng = S.rng;
    int jx = R.jig_x;
    uint8_t lj = R.land_jig;
    if (h) { R.jig_x = 0; R.land_jig = 0; }                 /* no worm, no depth */
    S.rng = hash32((h ? S.wx_seed ^ hash32((uint32_t)h->ready_s) ^ (uint32_t)h->x * 2654435761u : R.jig_key) + (uint32_t)f * 0x9E3779B1u);
    roll_size(f, x, pulled);
    S.rng = rng; R.jig_x = jx; R.land_jig = lj;
}
static int seen_cm(const Hole *h, int f, int x)            /* the same, only to look at */
{
    int cm = R.fish_cm, g = R.fish_g, out;
    catch_size(h, f, x, !h);
    out = R.fish_cm; R.fish_cm = cm; R.fish_g = g;
    return out;
}
/* How a hooked fish lies in the water (Silver, Dec 26: pulling it in more realistic, then dialled down a bit; the angles and speeds are Claude's). The line holds it by the
 * mouth and the body follows: nose up when it is reeled in, hanging down from the line near the ice, nose down when it runs. It turns round
 * in a quarter of a second, and its tail beats as hard as it swims. Only looks: the meter and the reel know nothing of it. */
static int hook_len(int f, int cm);
static int line_end(int hx);
static int land_y(int hx, int len);
__attribute__((noinline)) static int bed_row(int hx);
static int sin1k(int deg)                 /* sine * 1000 (Bhaskara), any whole angle */
{
    int d = ((deg % 360) + 360) % 360, neg = d >= 180, q;
    d %= 180; q = d * (180 - d);
    q = 4000 * q / (40500 - q);
    return neg ? -q : q;
}
static void pose_reset(void) { R.f_turn = 256; R.f_ang = 0; R.f_beat = 30; R.f_v = 0; R.f_bob = R.f_sag = 0; }
static void fish_pose(int dt, int mx, int y, int len, int want, int look, int beat)      /* its mouth is at mx and screen row y */
{
    int c = len * 3 / 4, tail = mx - look * c, bed = bed_row(mx);
    if (on_river(tail) == on_river(mx) && on_black(tail) == on_black(mx)) bed = imin(bed, bed_row(tail));
    int down = vy(bed) + 6 - y, up = y - vy(64) - len / 8;   /* room for the tail over the bed and under the ice */
    while (want > 0 && len * sin1k(want) / 1000 > down) want -= 2;
    while (want < 0 && len * sin1k(-want) / 1000 > up) want += 2;
    int k = imin(dt, 200);
    R.f_ang = (int16_t)(R.f_ang + (want * 64 - R.f_ang) * k / 200);
    R.f_beat = (int16_t)(R.f_beat + (beat - R.f_beat) * k / 200);
    R.f_turn = (int16_t)iclamp(R.f_turn + (look < 0 ? -2 : 2) * k, -256, 256);
    R.f_tail += (uint32_t)(dt * (1 + beat / 18) * 40 / (20 + len));   /* a big one beats slower */
}
#define SWING_IN_MS 240                   /* out of the hole and over to the ice beside it, before it flops there */
static void land_pose(void)               /* landing: up the line, tired, straight up through the hole, and over onto the ice */
{
    int hx = S.holes[R.act_hole].x, f = fish_ok(R.phase ? R.flop_kind & 0x7f : S.holes[R.act_hole].fish), len = hook_len(f, R.fish_cm);
    int dt = (int)imin(100, (int)(R.now - R.reel_last)), t = (int)(R.now - R.phase_start);
    R.reel_last = R.now;
    if (R.phase) {
        R.f_turn = S.face < 0 ? -256 : 256; R.f_ang = (int16_t)(90 * 64 * imax(0, SWING_IN_MS - t) / SWING_IN_MS); R.f_beat = 60; R.f_tail += (uint32_t)(dt * 6);
        return;
    }
    int y = land_y(hx, len);
    fish_pose(dt, hx, y, len, R.esc ? 65 : 90, R.esc ? (R.f_turn < 0 ? -1 : 1) : S.face < 0 ? -1 : 1, 40);
    if (!R.splash_t && !R.esc && y <= vy(52)) R.splash_t = R.now;
}
static int line_esc(int f, int x)        /* how often (%) a fish gets off an und as it is pulled up: only in the rivers, less with a better rod and the strong line */
{
    return on_lake(x) ? 0 : imax(0, (f == F_ASP ? TUN.asp_esc_pct : f == F_WELS ? TUN.wels_esc_pct : TUN.river_esc_pct) - TUN.rod_hold_pct * S.tier[UP_ROD] - TUN.line_hold_pct * S.line);
}
/* The longline's fish are an und's (Silver, Dec 27): their size, trophies, records and XP, and in the rivers some get away. The card shows a record, else the heaviest. */
static void long_lift_finish(void)
{
    int n = 0, off = 0, xp = 0, l0 = lv(S.fish_xp), x = long_x(), bf = 0, bcm = 0, bg = 0, rec = 0;
    SB b = sb(R.msg, sizeof R.msg);
    R.land_jig = 0; R.jig_x = 0; R.leg = 0;       /* roll_size: no worm, no depth */
    long_bites();
    while (long_fish() && S.npack < pack_cap()) {
        int f = fish_ok(S.on_hook[0]);
        S.long_min = (uint16_t)(S.long_min - long_every()); S.hooks >>= 2;
        for (int k = 0; k < 7; k++) { S.hook_cm[k] = S.hook_cm[k + 1]; S.on_hook[k] = S.on_hook[k + 1]; }
        S.hook_cm[7] = S.on_hook[7] = 0;
        if (rndn(100) < line_esc(f, x)) { off++; continue; }
        roll_size(f, x, 0); S.thanks -= S.thanks > 0;
        put_fish(f, R.fish_cm * 10);
        S.pack[S.npack - 1].g[0] = (uint8_t)imin(65535, R.fish_g); S.pack[S.npack - 1].g[1] = (uint8_t)(imin(65535, R.fish_g) >> 8);
        count_catch(f); xp += fish_xp_of(f); n++;
        if (!bf || R.catch_rec > rec || (R.catch_rec == rec && R.fish_g > bg)) { bf = f; bcm = R.fish_cm; bg = R.fish_g; rec = R.catch_rec; }
    }
    if (on_river(x)) hooks_bait();                /* no bait to put on: it goes straight back in */
    R.dirty = 1;
    ss(&b, "FROM THE LONGLINE: "); si(&b, n); ss(&b, " FISH");
    if (off) { ss(&b, ", "); si(&b, off); ss(&b, " GOT AWAY"); }
    if (rec) ss(&b, rec == 2 ? " TOP OF THE HISCORES!" : " NEW RECORD!");
    if (long_fish()) ss(&b, ". PACK FULL");
    if (!n) { sfx(SFX_BAD, 2); return; }
    S.fish_xp += xp; pop_xp(xp);
    if (task_have()) task_say(&b);
    R.catch_leg = 0; R.catch_f = (uint8_t)bf; R.catch_rec = (uint8_t)rec; R.catch_size = (int8_t)size_class(bf, bcm); R.catch_until = R.now + (rec == 2 ? 6000 : 3000);
    { SB c = sb(R.catch_sub, sizeof R.catch_sub); si(&c, bcm); ss(&c, "CM "); weight(&c, bg); }
    if (rec == 2) SFX(SFX_LEVEL); else sfx(SFX_CATCH, 4);
    if (lv(S.fish_xp) > l0) banner("FISHING", lv(S.fish_xp));
}
static void land(int hi)
{
    Hole *h = &S.holes[hi];
    {
        if (S.npack >= pack_cap()) { say("PACK FULL"); return; }
        int f = h->fish;
        if (!(R.land_jig && R.strike && R.sized)) catch_size(R.land_jig ? 0 : h, f, h->x, R.land_jig && R.strike);   /* one you fought has its size since it was hooked */
        R.sized = 0;
        R.leg = R.land_jig ? R.jig_leg : 0;
        if (R.leg) { R.fish_cm = 5 + rndn(5); R.fish_g = imax(1, R.fish_cm * R.fish_cm * R.fish_cm * GK[fish_ok(f)] / 10000); }   /* small (Silver) */
        /* Silver, Dec 22: river fish fight in the current and can get away; a better rod holds them. Dec 26: only on the und; on the kirp the fight decides, no luck after it (Silver). */
        R.bottle = R.land_jig && !R.leg && R.jig_bottle;   /* settled when it bit */
        if (R.bottle) R.jig_bottle = 0;
        int esc = R.land_jig ? 0 : line_esc(f, h->x);
        R.esc = (uint8_t)(rndn(100) < esc ? f : 0);
        R.flop_kind = R.esc || R.bottle ? 0 : (uint8_t)h->fish;
        R.flop_x = h->x + (S.face > 0 ? 14 : -14);
        R.act_hole = hi;
        if (!(R.land_jig && R.strike)) pose_reset();   /* one you fought lies as it did */
        R.reel_last = R.now; R.splash_t = 0;
        say("REELING IN...");
        S.tips |= TIP_FLAG;
        start_act(ACT_LAND, R.land_jig ? &SPR_a_jig_hook : &SPR_a_pull, R.land_jig && R.strike ? 480 : 1040);   /* Silver: kirp and und land their own way; reeled in, only the lift is left */
    }
}

/* Which kirp is on the line, the frame of kirp.png (Silver, Dec 23: each looks different): the neighbour's
 * lure in its own water, else the one you start with. Frames 1, 4 and 5 were the silver kirp's. */
static int kirp_look(int river)
{
    return S.lures & (1 << (river ? LU_MINNOW : LU_JIG)) ? (river ? 3 : 2) : 0;
}

/* Jigging: stay at an empty hole working the lure; a perch takes it in about
 * TUN.jig_wait_s (a little faster with Fishing level, and with the rod). Moving or any
 * button stops it. Not saved: closing the game stops jigging. */
#define JIG_SEEN_S 20                     /* the jig's fish shows by the lure this long before it bites */
static int working_fast(void) { return R.boost_ms && R.now - R.boost_ms < (uint32_t)imax(1, TUN.spam_ms); }
/* The picture rows the kirp hangs at (Dec 26). The bottom follows the bed: it slopes down from the lake's shore, is a V
 * under the first river and flat with steep sides under the black one. */
__attribute__((noinline)) static int bed_row(int hx)
{
    int d = on_black(hx) ? iabs(hx - (BLACK_ICE0 + BLACK_ICE1) / 2) - 90 : on_river(hx) ? iabs(hx - RIVER_X - RIVER_W / 2) : hx - OFS - 640;
    int y = on_black(hx) ? 162 - imax(0, d) * 11 / 10 : on_river(hx) ? 142 - d * 7 / 10 : 106 + d * 45 / 100;   /* rows as if the view had no cut */
    y = iclamp(y - 10, 72, 138);
    return y >= TUN.view_cut_y ? y + view_cut_h() : y;
}
__attribute__((noinline)) static int jig_row(int hx, int dep) { int b = bed_row(hx); return dep == DEP_BOT ? b : dep == DEP_MID ? 136 : imin(90, b - 8); }
/* How hard a middling one of each kind fights on the kirp, 0-10 (numbers Claude's); its size counts too (fight_start). The ones that hook themselves also come up if you only hold UP. */
static const uint8_t FIGHT[NFISH] = {0, 2, 6, 6, 1, 4, 1, 4, 5, 4, 8, 3, 4, 7, 6, 10};
__attribute__((noinline)) static int fight_str(void)       /* in tenths. Heavier ones pull harder (Silver, Dec 26): 60 % for the smallest of its kind, 140 % for the usual biggest, more for a trophy */
{
    if (R.jig_leg || R.jig_bottle) return R.jig_leg ? 30 : 0;
    int lo, hi, f = fish_ok(R.jig_fish);
    fish_cm_range(f, &lo, &hi);
    return imin(TUN.fight_max * 10, FIGHT[f] * (100 - TUN.fight_size_pct + iclamp((R.fish_cm - lo) * 100 / imax(1, hi - lo), 0, 200) * 2 * TUN.fight_size_pct / 100) / 10);
}
/* Reeling in (Dec 26, Silver: "hold the up button and the fish moves up"): the ms UP has to be held from the kirp's depth, and the picture row the
 * fish is at after ms of it. It comes to just under the ice. */
#define REEL_TOP 72
__attribute__((noinline)) static int reel_all(int hx)
{
    int over = R.jig_bite == 2 && !R.jig_leg && !R.jig_bottle && size_class(fish_ok(R.jig_fish), R.fish_cm) > 0;   /* an oversized one takes longer (Silver) */
    return imax(1, (TUN.reel_ms + (vy(jig_row(hx, R.jig_dep)) - vy(REEL_TOP)) * TUN.reel_row_ms) * (1000 + R.fight * TUN.fight_heavy_pct) / 1000 * (100 + over * TUN.fight_over_pct) / 100);
}
__attribute__((noinline)) static int reel_row(int hx, int ms, int all) { int y = vy(jig_row(hx, R.jig_dep)); return vy_row(y - (y - vy(REEL_TOP)) * iclamp(ms, 0, all) / imax(1, all)); }
/* The screen row of the mouth while a fish is landed: up from where it bit, then out through the hole for the last part, as high as the rod's tip (LAND_UP). One that gets away stays under the ice. */
#define LAND_UP 14
static int land_y(int hx, int len)
{
    int t = imax(0, (int)(R.now - R.phase_start)), all = imax(10, (int)R.phase_ms), hit = R.land_jig && R.strike, up = hit ? 0 : R.esc ? all : all * 7 / 10;
    int from = vy(R.land_jig ? jig_row(hx, R.jig_dep) : line_end(hx)), top = vy(REEL_TOP);
    if (t < up) return from - (from - top) * t / up;
    return R.esc ? top : top - (top - vy(52) + imin(len, LAND_UP)) * imin(t - up, all - up) / (all - up);
}
/* The fight (Silver, Dec 26: "some kind of meter so you need to let go when the pull is too high, like actual fishing; fish should move around
 * and pull the line"). The fish rests and runs by turns. Holding UP brings it up and fills the meter, much faster while it runs; letting go
 * empties it, and the fish takes some line back. Full: it tears loose. */
#define FULL_PULL 100000                  /* 1000 = 1 % */
#define PULL_HIGH 60                      /* %: "LET GO!" from here, the mark on the meter */
#define FIGHT_ROOM 44
__attribute__((noinline)) static int fight_room(int hx, int row, int dir)      /* px of water on that side of the hole at that row */
{
    int d = 0;
    while (d < FIGHT_ROOM && on_river(hx + (d + 2) * dir) == on_river(hx) && on_black(hx + (d + 2) * dir) == on_black(hx) && bed_row(hx + (d + 2) * dir) >= row - 2) d += 2;
    return d;
}
static void fight_start(void)
{
    if (!R.jig_leg && !R.jig_bottle) { catch_size(0, R.jig_fish, R.jig_x, 1); R.sized = 1; }
    R.fight = (uint8_t)fight_str();
    R.jig_bite = 2; R.reel = 0; R.reel_up = R.reel_on = 1; R.reel_last = R.reel_snd = R.now;
    R.pull = 0; R.swim = 0; R.run_dir = 0; R.look = 1; R.fight_ms = 500 + rndn(400);
    pose_reset(); R.f_bob = -5 * 64; R.f_beat = 90;   /* the strike jerks it up, and it thrashes */
}
static void kirp_hook(void) { fight_start(); say("REELING IN..."); R.sfx_n = R.sfx_i = 0; }   /* the bite stops ringing, the reel starts (reel_click) */
static int pull_high(void) { return R.pull > FULL_PULL * PULL_HIGH / 100; }
static int pump_ms(void) { return pull_high() ? 90 : 170; }   /* half a pump of the rod */
static void fight_step(int dt)
{
    int str = R.fight, hx = R.jig_x, all = reel_all(hx), row = reel_row(hx, R.reel, all);
    int l = fight_room(hx, row, -1), r = fight_room(hx, row, 1);
    if ((R.fight_ms -= dt) <= 0) {
        if (R.run_dir || !str) { R.run_dir = 0; R.fight_ms = 900 + rndn(900); }
        else {
            R.run_dir = l < 10 && r > l ? 1 : r < 10 && l > r ? -1 : rndn(2) ? 1 : -1;
            R.look = R.run_dir; R.fight_ms = 500 + 6 * str + rndn(400); SFX(SFX_PLOP);
        }
    }
    int run = R.run_dir != 0;
    if (R.reel_on) {
        R.pull += dt * (TUN.fight_pull * 10 + str * (TUN.fight_pull_str + run * TUN.fight_run_str)) / 10 * imax(10, 100 - TUN.fight_rod_pct * S.tier[UP_ROD]) / 100 * imax(10, 100 - TUN.line_pull_pct * S.line) / 100;
        R.reel += run ? dt / 4 : dt;
    } else {
        R.pull -= dt * TUN.fight_ease / (1 + run);
        R.reel -= dt / (run ? 3 : 4);
    }
    if (!str) R.pull = 0;                 /* a bottle only hangs there */
    R.pull = iclamp(R.pull, 0, FULL_PULL); R.reel = iclamp(R.reel, 0, all);
    if (!run && R.reel_on && iabs(R.swim) > 2000) R.look = R.swim > 0 ? -1 : 1;   /* turned back towards the hole */
    int v = run ? R.run_dir * 16 * (24 + str / 2) : iclamp(-R.swim / 25, -224, 224);   /* it gathers speed and glides on, 14 px a second back to the hole */
    R.f_v += (v - R.f_v) * imin(dt, 180) / 180;
    R.swim += R.f_v * dt / 16;
    int lo = -1000 * (l * (all - R.reel) / all), hi = 1000 * (r * (all - R.reel) / all);   /* the nearer the ice, the closer to the hole */
    if (R.swim < lo || R.swim > hi) { R.swim = iclamp(R.swim, lo, hi); R.f_v = 0; }
    /* the rod pumps it up (in step with hook_pose()), and a line nobody pulls on goes slack */
    int pump = pump_ms(), bob = R.reel_on ? sin1k((int)(R.now % (uint32_t)(2 * pump)) * 180 / pump + 90) * (pull_high() ? 64 : 128) / 1000 : 0;
    R.f_bob = (int16_t)(R.f_bob + (bob - R.f_bob) * imin(dt, 60) / 60);
    R.f_sag = (int16_t)(R.f_sag + ((R.reel_on || run ? 0 : 256 - R.pull / (FULL_PULL / 256)) - R.f_sag) * imin(dt, 140) / 140);
    if (!str || R.jig_leg) return;
    int near = R.reel * 100 / all, want = run ? -12 : R.reel_on ? 32 + imax(0, near - 50) : 8 + near / 6;   /* nearly straight up at the ice: that is how it fits the hole */
    fish_pose(dt, hx + R.swim / 1000, vy(reel_row(hx, R.reel, all)) + R.f_bob / 64, hook_len(R.jig_fish, R.fish_cm), want, R.look, run ? 70 : R.reel_on ? 45 : 30);
}
/* The reel tells the meter too (Silver, Dec 26): it clicks while the fish comes up, faster and higher the harder it pulls, and
 * from PULL_HIGH on every other click is the line's low creak. In the last REEL_NEAR % of the way up it clicks at its fastest,
 * the pitch still the meter's (Silver). Not through sfx(): the game's own sounds go first. */
#define REEL_NEAR 20
static void reel_click(void)
{
    int p = R.pull / (FULL_PULL / 100), all = reel_all(R.jig_x), near = R.reel >= all - all * REEL_NEAR / 100;
    if (R.sfx_i < R.sfx_n || (int32_t)(R.now - R.sfx_next) < 0 || R.now - R.reel_snd < (uint32_t)(near ? 70 : 170 - p)) return;
    R.reel_snd = R.now; R.reel_odd ^= 1;
    if (pull_high() && R.reel_odd) plat_tone((uint16_t)(90 + p), 34);
    else plat_tone((uint16_t)(500 + 14 * p), 14);
}
static int has_mid(int hx) { return on_lake(hx) && bed_row(hx) >= 148; }
/* These hook themselves, so they come up hands-free; every other fish is gone unless you pull it out with UP (Dec 26, Silver: "hands free
 * jigging possible for certain fish only", and none in the black river). */
static int self_hook(int f) { return f == F_PERCH || f == F_ROACH || f == F_RUFF; }
/* What the kirp gets at x at that depth. Two of them mind how you work it: the whitefish (Silver, Dec 23) is shy, and the first tap on A
 * mostly scares it off; the zander at the lake's bottom and the asp near the black river's ice hunt what runs, so a tap brings them (jig_scare).
 * The salmon is at the river's bottom, where you see it swim. */
static int kirp_fish(int x, int dep, int fast, uint32_t key)
{
    int r = kirp_roll(key, KR_SPECIAL, 100), far = on_far(x);
    if (on_black(x)) {                    /* eel, and something else often enough (Silver, Dec 26: not the same fish all the time) */
        int k = kirp_roll(key, KR_KIND, 100);
        if (dep == DEP_BOT) return kirp_hot(F_BURBOT, key) || k < TUN.black_burbot_pct ? F_BURBOT : F_EEL;
        return r < (fast ? TUN.asp_tap_pct : TUN.asp_pct) ? F_ASP : kirp_hot(F_TROUT, key) || k < TUN.black_trout_pct ? F_TROUT : F_EEL;
    }
    if (!on_lake(x)) {
        if (dep == DEP_BOT && lv(S.fish_xp) >= TUN.salmon_lv && salmon_here() && r < TUN.salmon_pct * (river_good(RG_FLY) ? RSHOP[RG_FLY].pct : 100) / 100) return F_SALMON;
        if (kirp_hot(dep == DEP_BOT ? F_TROUT : F_GRAYLING, key)) return dep == DEP_BOT ? F_TROUT : F_GRAYLING;
        return kirp_roll(key, KR_KIND, 100) < (dep == DEP_BOT ? TUN.trout_kirp_pct : TUN.trout_top_pct) ? F_TROUT : F_GRAYLING;
    }
    if (dep == DEP_MID && r < (fast ? TUN.whitefish_tap_pct : TUN.whitefish_pct)) return F_WHITEFISH;
    if (dep == DEP_BOT && fast && (kirp_hot(F_ZANDER, key) || r < (far ? TUN.zander_tap_far_pct : TUN.zander_tap_pct))) return F_ZANDER;
    return lake_small(dep, far, key);
}
/* A legendary fish: a kind of this depth you don't have yet (Silver: one of each). Once it has shown itself it waits at the
 * hole, also with the game closed, until you catch it (Hole.kleg). The roll is the same at every depth, so dipping through them all is no extra chance.
 * 0 = none, else its LEG_FISH index + 1. */
static const uint8_t LEG_DEP[NLEG] = {DEP_TOP, DEP_TOP, DEP_BOT, DEP_BOT, DEP_BOT, DEP_TOP};   /* as LEG_FISH */
static int kirp_leg(Hole *h, int dep)
{
    uint32_t key = kirp_key(h->x, DEP_TOP);
    if (h->kleg > NLEG || !h->kleg || leg_have(h->kleg - 1)) h->kfish = h->kleg = 0;
    if (h->kleg) return LEG_DEP[h->kleg - 1] == dep ? h->kleg : 0;
    if (on_black(h->x)) return 0;
    int harsh = wx_h(wx_now()) == 3;        /* Silver: harsh weather and the altar's fish luck bring them out */
    int one_in = harsh && luck_on() ? TUN.leg_both_in : harsh ? TUN.leg_harsh_in : luck_on() ? TUN.leg_luck_in : TUN.leg_one_in;
    int river = !on_lake(h->x), k0 = river ? NLEG_LAKE : 0, k1 = river ? NLEG : NLEG_LAKE, left = 0;
    for (int k = k0; k < k1; k++) left += LEG_DEP[k] == dep && !leg_have(k);
    if (!left || kirp_roll(key, KR_LEG, 10000) >= 10000 / imax(1, one_in)) return 0;
    int k = k0;
    for (int n = kirp_roll(key, KR_WHICH, left); LEG_DEP[k] != dep || leg_have(k) || n--; k++) { }
    h->kleg = (uint8_t)(k + 1); h->kfish = LEG_FISH[k]; R.dirty = 1;
    return k + 1;
}
/* The fish at the kirp's depth and how long it takes, with left_pm of 1000 of the wait still to go. */
static void jig_draw(Hole *h, int left_pm)
{
    int river = !on_lake(h->x), black = on_black(h->x), lu = river ? LU_MINNOW : LU_JIG;   /* each water its own lure, the two rivers the same */
    int l = lv(S.fish_xp) - 1, top = imax(1, TUN.max_lvl - 1);
    uint32_t key = R.jig_key = kirp_key(h->x, R.jig_dep);
    int jit = 100 - TUN.wait_jitter_pct + kirp_roll(key, KR_WAIT, 2 * TUN.wait_jitter_pct + 1);
    int wait = river ? (black ? TUN.black_jig_s : TUN.trout_jig_s) * jit / 100 * imax(0, 100 - TUN.jig_lvl_pct * l) / 100
                     : (TUN.jig_wait_s * top - (TUN.jig_wait_s - TUN.jig_top_s) * l) * jit / (100 * top);
    if (R.jig_worm) wait = wait * imax(0, 100 - TUN.worm_pct) / 100;
    else if (S.lures & (1 << lu)) wait = wait * (100 - SHOP[lu].pct) / 100;
    wait = wait * (100 - lure_bonus()) / 100;
    if (on_far(h->x)) wait = wait * TUN.far_wait_pct / 100;
    wait = imax(5, wait * rod_wait_pct() / 100);
    if (working_fast()) R.tap_key[R.jig_dep] = key;   /* the last tap still counts */
    R.jig_tapped = R.tap_key[R.jig_dep] == key;       /* and so do those before you stopped or moved */
    R.jig_leg = R.leg_rest ? 0 : (uint8_t)kirp_leg(h, R.jig_dep);
    R.jig_fish = R.jig_leg ? LEG_FISH[R.jig_leg - 1] : (uint8_t)kirp_fish(h->x, R.jig_dep, R.jig_tapped, key);   /* the one nibbling at the end */
    wait = imax(5, hot_wait(R.jig_fish, wait)) * 1000;   /* Silver, Dec 23: no 20 s floor any more, the bonuses count in full */
    int left = imax(imin(wait, 5000), (int)((int64_t)wait * left_pm / 1000));
    R.jig_x = h->x; R.jig_bite = 0;
    R.jig_end = R.now + (uint32_t)left; R.jig_start = R.jig_end - (uint32_t)wait;
}
static int jig_go(int hi)
{
    Hole *h = &S.holes[hi];
    if (hole_resting(h)) { say("FISHED OUT"); return 0; }
    if (on_river(h->x) && !trout_ok()) return 0;
    if (on_black(h->x) && !black_ok()) return 0;
    if (S.npack >= pack_cap()) { say("PACK FULL"); return 0; }   /* Silver: no jigging with a full pack */
    R.jig_worm = S.fat ? 2 : S.worms > 0;   /* Silver, Dec 23: a worm on the hook if you have one, else the lure; the fat ones (2) first */
    if (R.jig_dep == DEP_MID && !has_mid(h->x)) R.jig_dep = DEP_TOP;
    jig_draw(h, 1000);
    R.walking = 0;
    if (S.tent && h->x == TENT_X) S.face = -1;                  /* the tent's: on its bench */
    else if (in_tent(h->x - 12 * S.face)) S.face = (int8_t)-S.face;   /* one by its wall: sit outside */
    set_px(h->x - 12 * S.face);  /* sit on the sled: the jig pose's line drops 12 px in front */
    S.tips |= TIP_JIG | TIP_LINE | TIP_FLAG;
    return 1;
}
static void jig_start(int hi)
{
    if (!jig_go(hi)) return;
    int fat = R.jig_worm == 2, best = lure_best();
    SB b = sb(R.msg, sizeof R.msg);
    if (R.jig_worm) { ss(&b, fat ? "FAT WORM ON THE HOOK, " : "WORM ON THE HOOK, "); si(&b, fat ? S.fat : S.worms); ss(&b, " LEFT"); }
    if (best >= 0) { if (R.jig_worm) ss(&b, ", "); ss(&b, LURE_NAME[best]); ss(&b, " -"); si(&b, lure_bonus()); ss(&b, "%"); }      /* the carved one works too */
    else if (!R.jig_worm) ss(&b, "JIGGING WITH THE LURE");
}
static int jig_left_ms(void) { return (int32_t)(R.jig_end - R.now); }
static int jig_seen(void) { return jig_left_ms() / 1000 <= JIG_SEEN_S; }
/* UP and DOWN move the kirp (Dec 26, Silver: "set how deep u jig"). The wait goes on, but a fish you already see is scared
 * and the wait starts over. */
static void jig_move(int d)
{
    int hi = hole_at(R.jig_x), dep = R.jig_dep + d;
    if (hi < 0) return;
    if (dep == DEP_MID && !has_mid(R.jig_x)) dep += d;
    if (dep < 0 || dep >= NDEP) return;
    int all = (int)(R.jig_end - R.jig_start), seen = jig_seen();
    R.jig_dep = (uint8_t)dep;
    jig_draw(&S.holes[hi], seen ? 1000 : (int)((int64_t)imax(0, jig_left_ms()) * 1000 / imax(1, all)));
    sfx(SFX_LOG, 1);
}
/* Tap A over and over while chopping or jigging (Silver, Dec 21: "more like spam click to work
 * faster"): each tap keeps the work fast for TUN.spam_ms. Fast chopping runs the swing clock at
 * chop_spam_pct, so the axe really swings faster and every hit still lands on the impact frame;
 * fast jigging runs the jig (and its bite timer) at jig_spam_pct (jig_spam_lake_pct in the lake), mining the silver at mine_spam_pct (Dec 25). */
static void work_fast_update(void)
{
    uint32_t dt = R.now - R.work_last;
    R.work_last = R.now;
    if (dt > 200 || !working_fast()) return;
    if (R.chop >= 0) R.chop_start -= dt * (uint32_t)imax(0, TUN.chop_spam_pct - 100) / 100;
    else if (R.act == ACT_MINE) {
        uint32_t k = dt * (uint32_t)imax(0, TUN.mine_spam_pct - 100) / 100;
        R.act_start -= k; R.phase_start -= k;   /* the blows ring and swing faster too */
    } else if (R.jig_x && !R.act && !R.jig_bite) {
        uint32_t k = dt * (uint32_t)imax(0, (on_lake(R.jig_x) ? TUN.jig_spam_lake_pct : TUN.jig_spam_pct) - 100) / 100;
        R.jig_start -= k;   /* the lure bobs faster too */
        R.jig_end = (int32_t)(R.jig_end - R.now) > (int32_t)k ? R.jig_end - k : R.now;
    }
}
static void jig_scare(void)              /* A was tapped: only a jig's first tap counts, and not once the fish is on */
{
    if (R.jig_bite || R.jig_tapped) return;
    R.jig_tapped = 1; R.tap_key[R.jig_dep] = R.jig_key;
    if (R.jig_leg) return;
    int was = R.jig_fish, f = kirp_fish(R.jig_x, R.jig_dep, 1, R.jig_key);
    if (was == f || (f != F_ASP && f != F_ZANDER && was != F_WHITEFISH)) return;
    R.jig_fish = (uint8_t)f;
    if (jig_seen()) say(f == F_ASP ? "AN ASP CHASES IT OFF" : f == F_ZANDER ? "A ZANDER CHASES IT OFF" : "WHITEFISH SCARED OFF");   /* you saw it */
}
static void jig_stop(const char *why) { if (R.jig_x) { R.jig_x = 0; if (why) say(why); } }
/* The bite is over: reeled in with UP (pulled 1), torn loose by pulling too hard (-1), or the time ran out (0). Then a bottle and the fish that hook themselves come up; a legendary
 * one stays and bites again after the next fish, any other is gone, with the worm, and the kirp goes on for the next. */
static void jig_take(int hi, int pulled)
{
    Hole *h = &S.holes[hi];
    int bottle = R.jig_bottle && !R.jig_leg;
    R.jig_x = 0; R.jig_bite = 0;
    if (!bottle) R.leg_rest = R.jig_leg && pulled <= 0;   /* or it would keep a hands-free kirp to itself */
    if (pulled < 0 || (!pulled && !bottle && (R.jig_leg || !self_hook(R.jig_fish)))) {
        int f = R.jig_fish, stays = R.jig_leg;
        if (!stays) { S.misses++; if (R.jig_worm) worm_used(); R.dirty = 1; }
        R.miss_ms = R.now;
        if (!jig_go(hi)) return;
        if (pulled < 0) { SB b = sb(R.msg, sizeof R.msg); ss(&b, stays ? "IT" : FISH_NAME[f]); ss(&b, " TORE LOOSE! EASE OFF"); }
        else if (stays) say("IT LET GO. HOLD A OR ↑ NEXT TIME");
        else { SB b = sb(R.msg, sizeof R.msg); ss(&b, FISH_NAME[f]); ss(&b, " GOT AWAY!"); ss(&b, " HOLD A OR ↑"); }
        sfx(SFX_BAD, 2);
        return;
    }
    h->fish = R.jig_fish; h->flag = 1; h->ready_s = R.now_s;
    R.land_jig = 1; R.jig_quit = 0; R.strike = (uint8_t)pulled;
    land(hi);
    R.land_jig = R.act == ACT_LAND;
    if (R.land_jig && R.leg) h->kfish = h->kleg = 0;
    if (R.land_jig && !R.bottle && R.jig_worm) worm_used();            /* the bite takes the worm; stopping early keeps it */
    if (R.act != ACT_LAND) { h->fish = F_NONE; h->flag = 0; }   /* pack full: it gets away */
}
static void jig_update(void)
{
    if (!R.jig_x) return;
    int hi = hole_at(R.jig_x);
    if (hi < 0 || S.holes[hi].fish) { jig_stop(0); return; }
    if (!R.jig_bite) {
        if (jig_left_ms() > TUN.strike_ms) return;
        R.jig_bite = 1; R.jig_end = R.now + (uint32_t)TUN.strike_ms;   /* it is on: from here UP pulls it out */
        if (!R.jig_leg && !R.jig_bottle) R.jig_bottle = R.bottle_next || rndn(imax(1, TUN.bottle_one_in)) == 0;
        say("BITE! HOLD A OR ↑"); sfx(SFX_FLAG, 5);
        return;
    }
    if (R.jig_bite == 2) {                /* hooked */
        int dt = (int)imin(100, (int)(R.now - R.reel_last));
        R.reel_last = R.now; R.reel_on = R.reel_up; R.reel_up = 0;
        fight_step(dt);
        if (R.pull >= FULL_PULL) { jig_take(hi, -1); return; }
        if (R.reel_on) {
            R.jig_end = R.now + (uint32_t)TUN.strike_ms;
            reel_click();
            if (R.reel >= reel_all(R.jig_x)) { jig_take(hi, 1); return; }
        }
    }
    if (jig_left_ms() <= 0) jig_take(hi, 0);
}
static void stove_log(void)               /* DOWN at the stove at home (Silver, Dec 24; it was UP) */
{
    if (box_total() <= 0) { say("NO LOGS IN THE BOX"); return; }
    if (S.stove > STOVE_MAX - hand_heat(burn_kind())) { say("THE STOVE IS FULL"); return; }
    set_px(OFS + 404); S.face = -1;
    R.log_go = 1; R.log_n = R.log_sum = 0; R.log_kind = (uint8_t)burn_kind();
    stove_next();
}

static int long_wants(int hi) { int a, b; return net_fits(hi) == F_LONG && gear_ends(F_LONG, &a, &b) == 1 && !on_river(S.holes[hi].x); }   /* its second end goes in here, and then its hooks are baited */
/* How many rows lower than its picture the hatch lies */
#define HATCH_LOW 0
#define LID_STEP (HATCH_LOW ? 8 : 9)    /* of the climb's 12 steps up: your head is at the hatch's lid */
static int hatch_deep(void)             /* the snow on the shut lid, 0-80, 16 a layer */
{
    int snow = 0, in = imax(0, (int)(S.t - S.shut_at)), from = 0, need = imax(1, TUN.hatch_snow_min);
    for (int step = need; snow < 5 && in >= need; snow++) { from = need; need += step *= 2; }
    return snow * 16 + (snow < 5 ? (in - from) * 16 / (need - from) : 0);
}
static int hatch_snow(void) { return hatch_deep() / 16; }   /* its layers, 0-5 */
static void press_up(void)
{
    if (busy()) return;
    int z = zone(), x = px();
    if (z == Z_CAVE) {
        if (iabs(x - CAVE_X) <= 8) { S.under = 0; set_px(CAVE_X); say("CLIMBING..."); start_act(ACT_CLIMB_UP, &SPR_a_climb, CLIMB_CAVE_MS); }
        else say("THE ROPE IS UP THERE");
        return;
    }
    if (z == Z_LOW) {
        if (at_wbed(x)) { wbed_up(); return; }
        if (at_sauna(x)) { smoke_a(); return; }           /* UP as at the stove, or A */
        if (iabs(x - HATCH_X) <= 8) {
            S.under = 1; set_px(HATCH_X);
            say("CLIMBING...");
            start_act(ACT_CLIMB_UP, &SPR_a_climb, 900); R.climb_low = 1;
        } else say(x < HATCH_X ? "THE LADDER >" : "< THE LADDER");
        return;
    }
    if (z == Z_BUNKER) {
        if (iabs(x - HATCH_X) <= 8) {
            R.lid_snow = hatch_snow(); R.lid_deep = hatch_deep();
            S.under = 0; set_px(HATCH_X);
            say("CLIMBING...");
            start_act(ACT_CLIMB_UP, &SPR_a_climb, 900);
            R.lid_t = R.now + R.phase_ms * LID_STEP / 12;
            return;
        }
        if (spot(x) == SP_CELLAR) { cellar_open(); return; }
        if (spot(x) == SP_SHOP) { R.craft_open = 2; R.rack_sel = (uint8_t)imax(0, lure_best()); R.msg[0] = 0; return; }
        if (spot(x) == SP_STOVE) { dry_up(); return; }
        return;
    }
    if (heap_fish()) { wbed_up(); return; }
    if (z != Z_ICE) return;
    int hi = hole_at(x);
    if (hi < 0) { say("STAND AT A HOLE"); return; }
    /* Silver (Dec 20): UP sets the und, DOWN jigs (kirp), A draws water */
    Hole *h = &S.holes[hi];
    if (h->flag) { R.land_jig = 0; land(hi); return; }
    if (h->fish >= F_NET) { gear_take(h->fish); return; }
    if (h->fish) { say("WAITING..."); return; }
    if (net_fits(hi) && !(long_wants(hi) && bait_kinds() > 1)) { net_set(hi); return; }
    int fish = on_river(h->x) ? F_TROUT : F_PIKE;
    if (fish == F_PIKE && bait_kinds() > 1) {         /* which small fish goes on (Dec 26) */
        if (!long_wants(hi) && !line_ok(hi, fish)) return;
        R.bait_k = (uint8_t)bait_auto(on_black(h->x)); R.bait_open = 1; R.walking = 0; R.auto_dir = 0;
        R.msg[0] = 0;
        return;
    }
    set_line(hi, fish);
}
/* Choosing the bait at a hole: left and right change it, UP or A sets the line, anything else leaves. */
static void bait_input(uint32_t pr)
{
    int hi = hole_at(px());
    if (hi < 0 || S.holes[hi].fish || busy() || !bait_kinds()) { R.bait_open = 0; return; }
    if (pr & (BTN_LEFT | BTN_RIGHT)) {
        int i = 0;
        while (i < 2 && BAITS[i] != R.bait_k) i++;
        do i = (i + ((pr & BTN_LEFT) ? 2 : 1)) % 3; while (bait_item(BAITS[i], 0) < 0);
        R.bait_k = BAITS[i]; sfx(SFX_LOG, 1);
    } else if (pr & (BTN_UP | BTN_A)) { if (long_wants(hi)) net_set(hi); else set_line(hi, F_PIKE); R.bait_open = 0; }
    else if (pr) R.bait_open = 0;
}

static void dip_water(int hi, int x)
{
    if (S.holes[hi].fish) { say("A LINE IS IN THIS HOLE"); return; }
    if (!S.bucket) { say("MAKE A BUCKET FIRST"); return; }   /* Silver: craft it of spruce */
    if (S.sled_water >= water_cap()) { say("THE BUCKET IS FULL"); return; }
    R.act_hole = hi;
    S.face = S.holes[hi].x >= x ? 1 : -1;
    set_px(S.holes[hi].x - 12 * S.face);       /* beside the hole, so you see the bucket go in */
    say("DIPPING A BUCKET...");
    start_act(ACT_WATER, &SPR_a_dip, (uint32_t)imax(300, TUN.water_ms));
}

static void press_down(void)
{
    if (busy()) return;
    int z = zone(), x = px();
    if (z == Z_WOODS && iabs(x - CAVE_X) <= 10) {
        S.under = 1; set_px(CAVE_X); R.chop = -1; S.face = 1;
        say("DOWN THE ROPE...");
        start_act(ACT_CLIMB_DOWN, &SPR_a_climb, CLIMB_CAVE_MS);
        return;
    }
    if (z == Z_HOME && iabs(x - HATCH_X) <= 8) {
        S.under = 1; set_px(HATCH_X); R.chop = -1;
        say("CLIMBING DOWN...");
        start_act(ACT_CLIMB_DOWN, &SPR_a_climb, 900);
        return;
    }
    if (z == Z_BUNKER && iabs(x - HATCH_X) <= 8) {   /* on down to the lower floor */
        S.under = 2; set_px(HATCH_X); S.face = -1;
        say("CLIMBING DOWN...");
        start_act(ACT_CLIMB_DOWN, &SPR_a_climb, 900); R.climb_low = 1;
        return;
    }
    if (z == Z_LOW && at_tank(x)) { tank_take(); return; }
    if (z == Z_BUNKER && spot(x) == SP_STOVE) { stove_log(); return; }
    if (z == Z_LOW && at_sauna(x)) { sauna_a(); return; }   /* logs go in with DOWN here too */
    if (z != Z_ICE) return;
    int hi = hole_at(x);
    if (hi < 0 && in_tent(x)) { tent_log(); return; }   /* as at home: anywhere in the tent but at its hole (Silver, Dec 23: A is for drilling) */
    if (hi < 0) return;
    if (!S.holes[hi].fish) { jig_start(hi); return; }
    if (!S.holes[hi].flag) say("WAITING...");   /* Silver: DOWN no longer pulls a set line (the bait was lost) */
}

/* Food units an item gives once cooked (raw fish counted as if cooked). */
/* Silver (Dec 18): a fish's length sets its food. The kind's food is for a fish of the middle of its
 * size range; a longer one gives that much more, a shorter one less (by length, not weight, so a
 * big one is not worth ten small ones). Fish of unknown size (cm 0) give the kind's food. */
static int stored_food(int k, int cm)
{
    int f = item_fish(k);
    int base = k == IT_B ? FOOD_BURNT : fish_food_min(f) * DRAIN_WARM;
    if (k != IT_B && cm && TUN.food_by_cm) {
        int lo, hi;
        fish_cm_range(f, &lo, &hi);
        base = (int)((int64_t)base * cm * 2 / imax(1, lo + hi));
    }
    if (is_smoked(k)) base = base / 100 * TUN.smoke_food_pct;
    if (is_dried(k)) base = base / 100 * TUN.dry_food_pct;
    return base / 100 * (100 + 2 * (lv(S.cook_xp) - 1));
}
/* Silver (Dec 22): river fish can be eaten raw, right on the ice. */
static int river_kind(int f) { return f == F_TROUT || f == F_GRAYLING || f == F_SALMON; }
/* Food units an item gives when eaten (raw lake fish: 0, cook it first). */
static int food_value(int k, int cm)
{
    return !is_raw(k) ? stored_food(k, cm) : river_kind(item_fish(k)) ? stored_food(k, cm) / 100 * TUN.raw_river_pct : 0;
}

/* Silver: idle time the stores give, staying home and doing nothing.
 * Wood: stove heat + every log in the box. Food: the bar + every fish in pack and cellar
 * (raw counted as cooked) + baked potatoes, eaten at the warm rate while the wood lasts,
 * then at the cold rate. Both in game minutes. */
__attribute__((noinline)) static int wood_idle_min(void)        /* Silver (Dec 23): in the weather that is coming, hour by hour */
{
    int h = S.stove, t = gt(), end = t + 100 * DAY, per = imax(30, TUN.wx_period_min);
    for (int k = 0; k < NTR; k++) h += *box_of(k) * log_heat(k);
    h *= 100;
    for (;;) {
        int w = home_pct(stove_pct_at(t)), left = imin(per - t % per, DAY - t % DAY);   /* to the next weather or midnight */
        if (h <= left * w || t >= end) return t - gt() + h / w;
        h -= left * w; t += left;
    }
}
static int food_idle_work(void)
{
    /* Silver: the cat and the cellar mice count too. Played forward on copies, meal by meal:
     * the stores are eaten in home_upkeep's order and the cat/mice take theirs on time. */
    static Item p[MAX_PACK], c[MAX_CELLAR], d[MAX_DRY], m[MAX_SMOKE];
    int np = S.npack, nc = S.ncellar, nd = S.ndry, nm = S.nsmoke, baked = S.baked;
    mcpy(p, S.pack, sizeof p); mcpy(c, cellar_items(), sizeof c); mcpy(d, S.dry, sizeof d); mcpy(m, S.smoke, sizeof m);
    int f = imax(0, S.food), w1 = DRAIN_WARM * mode_pct() / 100 * TUN.hunger_pct / 100, cr1 = DRAIN_COLD * mode_pct() / 100 * TUN.hunger_pct / 100;
    int day = day_now(), night = DAY - gt() % DAY;            /* each day at its own cold */
    int w = imax(1, w1 * day_pct(day) / 100), cr = imax(1, cr1 * day_pct(day) / 100);
    int heat = wood_idle_min(), t = 0, far = 1 << 30;
    int cat = S.cat_home ? imax(1, TUN.cat_meal_min - (int)(S.t - S.cat_ate)) : far;
    int mice = !S.cat_home && TUN.mice_min > 0 && S.rooms > RM_CELLAR ? TUN.mice_min - (int)(S.t % TUN.mice_min) : far;
    for (int guard = 0; guard < 1000; guard++) {
        int rate = t < heat ? w : cr;
        if (f < rate) {                           /* the bar is empty: eat the next thing */
            int at = 0, e = eat_choose(p, np, c, nc, d, nd, m, nm, baked, &at);
            if (e == 0) break;
            if (e == 1) { baked--; f += FOOD_POTATO; continue; }
            Item *a = e == 2 ? p : e == 3 ? c : e == 4 ? d : m; int *n = e == 2 ? &np : e == 3 ? &nc : e == 4 ? &nd : &nm;
            f += home_food(a[at].k, a[at].cm);
            for (int j = at; j < *n - 1; j++) a[j] = a[j + 1];
            (*n)--;
            continue;
        }
        int end = t + f / rate, ev = imin(night, imin(cat, mice));
        if (t < heat && end > heat) end = heat;   /* the fire goes out: colder from then on */
        if (end < ev) { f -= (end - t) * rate; t = end; continue; }
        f -= (ev - t) * rate; t = ev;
        if (ev == night) {
            day++; night += DAY;
            w = imax(1, w1 * day_pct(day) / 100); cr = imax(1, cr1 * day_pct(day) / 100);
        } else if (ev == cat) {                   /* the cat: cellar first, the small ones */
            int i = cat_pick(c, nc);
            if (i >= 0) { for (int j = i; j < nc - 1; j++) c[j] = c[j + 1]; nc--; }
            else if ((i = cat_pick(p, np)) >= 0) { for (int j = i; j < np - 1; j++) p[j] = p[j + 1]; np--; }
            cat += TUN.cat_meal_min;
        } else {
            if (nc) { int i = cat_pick(c, nc); if (i < 0) i = nc - 1; for (int j = i; j < nc - 1; j++) c[j] = c[j + 1]; nc--; }
            mice += TUN.mice_min;
        }
    }
    return t + f / (t < heat ? w : cr);
}
/* The panels ask every frame, and with a full cellar the answer takes over a millisecond on the Game & Watch (Dec 29):
 * work it out again only when the minute, the bar or the stores have changed. */
static uint32_t key_of(uint32_t h, const void *d, uint32_t n) { const uint8_t *p = d; while (n--) h = (h ^ *p++) * 16777619u; return h; }
static int food_idle_min(void)
{
    static uint32_t key;
    static int min;
    const int32_t v[] = {S.t, S.t_ofs, S.food, S.stove, S.cat_ate, S.cat_home, S.mode, S.rooms, S.baked, S.npack, S.ncellar, S.ndry, S.nsmoke, S.box_maple, (int32_t)S.wx_seed, S.born};
    uint32_t k = key_of(key_of(2166136261u, v, sizeof v), S.box, sizeof S.box);
    k = key_of(key_of(k, S.pack, S.npack * sizeof S.pack[0]), S.cellar, S.ncellar * sizeof S.cellar[0]);
    k = key_of(key_of(k, S.dry, S.ndry * sizeof S.dry[0]), S.smoke, S.nsmoke * sizeof S.smoke[0]) | 1;
    if (k != key) { key = k; min = food_idle_work(); }
    return min;
}

/* Bones left over when a fish is eaten (Silver: bones and bone meal are one thing). */
static int fish_bones(int k)
{
    int f = item_fish(k);
    switch (f) {
    case F_PIKE: return TUN.bones_pike; case F_TROUT: return TUN.bones_trout; case F_ROACH: return TUN.bones_roach;
    case F_BURBOT: return TUN.bones_burbot; case F_RUFF: return TUN.bones_ruff; case F_BREAM: return TUN.bones_bream;
    case F_ZANDER: return TUN.bones_zander; case F_GRAYLING: return TUN.bones_grayling; case F_SALMON: return TUN.bones_salmon; case F_WHITEFISH: return TUN.bones_whitefish; case F_IDE: return TUN.bones_ide; case F_ASP: return TUN.bones_asp; case F_EEL: return TUN.bones_eel; case F_WELS: return TUN.bones_wels; default: return TUN.bones_perch;
    }
}

/* A fish was eaten: its bones (Silver: bones come from eating fish) and the message. */
static void got_bones(int k, int bn)
{
    S.bones = (uint16_t)imin(9999, S.bones + bn);
    SB b = sb(R.msg, sizeof R.msg);
    if (k == IT_B) ss(&b, "ATE BURNT FISH"); else { ss(&b, is_smoked(k) ? "ATE SMOKED " : is_dried(k) ? "ATE DRIED " : "ATE "); ss(&b, FISH_NAME[item_fish(k)]); }
    ss(&b, " +"); si(&b, bn); ss(&b, " BONES");
}

static void eat_item(int i);
/* Which ROOM_TEXT row B shows here (-1: not at home), and whether that room is still to be dug. */
static int info_at(int x, int *undug)
{
    int z = zone();
    *undug = 0;
    if (z == Z_LOW) {
        int k = lroom_dig_at(x);
        *undug = k >= 0;
        if (k >= 0) return k == LR_AQUA ? RT_AQUA : k == LR_ALTAR ? RT_ALTAR : k == LR_SAUNA ? RT_SAUNA : k == LR_WORMS ? RT_WORMS : RT_SMITH;   /* the room to come, not the one you stand in */
        return at_tank(x) ? RT_AQUA : at_altar(x) ? RT_ALTAR : at_sauna(x) ? RT_SAUNA : at_wbed(x) ? RT_WORMS : at_smith(x) ? RT_SMITH : RT_BED;
    }
    if (z != Z_BUNKER) return -1;
    int sp = spot(x);
    if (sp == SP_DIG) { *undug = 1; return S.rooms; }
    if (x >= RADIO_X - 5) { *undug = S.radio != 1; return RT_RADIO; }
    return sp >= SP_SHOP && sp < SP_SHOP + NROOMS ? sp - SP_SHOP : sp == SP_STOVE ? RT_STOVE : sp == SP_CLOTHES ? RT_CLOTHES : RT_HOME;
}
/* B (Silver, Dec 20): the bow, anywhere outside and in the cave; at home the room's info (Silver,
 * Dec 22). Eating is in the pack only (TIME, pick a fish, A); staying home still eats by itself. */
static void press_b(void)
{
    if (busy()) return;
    int undug, i = info_at(px(), &undug);
    if (i >= 0) { R.info = (uint8_t)(i + 1); R.msg[0] = 0; sfx(SFX_LOG, 1); return; }
    if (!shoot()) say("NO BOW. MAKE ONE AT THE BENCH");
}
/* Silver (Dec 22): salmon roe can be eaten raw too, one at a time. */
static void eat_roe(void)
{
    if (!S.roe) return;
    S.roe--;
    S.food = imin(FOOD_MAX, S.food + TUN.roe_food_min * DRAIN_WARM);
    S.energy = imin(ENERGY_MAX, S.energy + TUN.energy_eat * ENERGY_ONE);
    say("ATE SALMON ROE");
    sfx(SFX_EAT, 5);
    start_act(ACT_EAT, &SPR_a_eat, 960);
}
/* Eat pack item i (cooked, smoked or burnt): its food, some energy, its bones. */
static void eat_item(int i)
{
    int k = S.pack[i].k;
    int val = food_value(k, S.pack[i].cm);
    remove_item(i);
    S.food = imin(FOOD_MAX, S.food + val);
    S.energy = imin(ENERGY_MAX, S.energy + TUN.energy_eat * ENERGY_ONE);   /* Silver: eating gives energy */
    got_bones(k, fish_bones(k));
    sfx(SFX_EAT, 5);
    start_act(ACT_EAT, &SPR_a_eat, 960);
}

/* The fish cellar has 7 tiers, the pack 5, the sled 2 here and 2 at the anvil, rod and woodshed 3, the bow 2 (the second of maple), arrows are made again and again,
 * skis once. */
static int tier_max(int u) { return u == UP_SLED2 ? NSLED - SLED_BENCH : u == UP_HEADS ? 99 : u > UP_HEADS ? 1 : u == UP_AXE ? NAXE : u == UP_PACK ? NPACK : u == UP_MEAL || u == UP_TIPS || u == UP_SPOON || u == UP_CORD ? 99 : u == UP_TENT || u == UP_NET || u == UP_LONG ? 1 : u == UP_SLED ? SLED_BENCH : u == UP_CELLAR ? NCELLAR : u == UP_BUCKET || u == UP_SHED || u < UP_BOW ? 3 : u == UP_BOW || u >= UP_BUCKET ? 2 : u == UP_SKIS ? 1 : 99; }
static int tier_of(int u) { return u == UP_SLED ? imin(S.tier[u], SLED_BENCH) : u == UP_SLED2 ? imax(0, S.tier[UP_SLED] - SLED_BENCH) : u == UP_HEADS ? 0 : u == UP_AUGER ? S.auger : u == UP_SPADE ? S.spade : u == UP_PLATE ? S.plate : u == UP_AXE ? S.axe : u == UP_NET ? S.net_min > 0 : u == UP_LONG ? S.long_min > 0 : u == UP_SKIS ? S.skis : u == UP_TENT ? S.tent : u == UP_BUCKET ? S.bucket : u == UP_CELLAR ? S.cellar_tier : u == UP_SHED ? S.shed_tier : u == UP_PACK ? S.pack_tier : u == UP_STILL ? S.still_tier : u == UP_ARROWS || u == UP_TIPS || u == UP_SPOON || u == UP_CORD || u == UP_MEAL ? 0 : S.tier[u]; }
static int cord_cost(int u) { return u == UP_BOW ? TUN.bow_cord : u == UP_NET ? TUN.net_cord : u == UP_LONG ? TUN.long_cord : u == UP_PACK && (S.pack_tier == 2 || S.pack_tier == 3) ? TUN.pack_cord : 0; }   /* the bowstring and the net (Dec 25), the bigger packs' straps */
static int fish_need(int u) { return u == UP_NET ? TUN.net_lv : u == UP_LONG ? TUN.long_lv : 0; }
static int axe_lv(int t) { return t <= 1 ? TUN.axe1_lv : t == 2 ? TUN.axe2_lv : t == 3 ? TUN.axe3_lv : t == 4 ? TUN.axe4_lv : TUN.axe5_lv; }
static int wood_need(int u) { return u == UP_AXE ? axe_lv(S.axe + 1) : 0; }
static int silver_cost(int u) { return u == UP_TIPS ? TUN.silver_per_tips : (u == UP_CELLAR || u == UP_SHED) && tier_of(u) == 2 ? TUN.silver_per_store : u == UP_AXE && S.axe == NAXE - 1 ? TUN.silver_per_axe : u == UP_PACK && S.pack_tier == NPACK - 1 ? TUN.silver_per_pack : 0; }
static int axe_iron(int t) { return t <= 1 ? TUN.axe1_iron : t == 2 ? TUN.axe2_iron : t == 3 ? TUN.axe3_iron : t == 4 ? TUN.axe4_iron : 0; }   /* the 5th is of silver */
static int iron_cost(int u) { return u == UP_AXE ? axe_iron(S.axe + 1) : u == UP_HEADS ? TUN.heads_iron : u == UP_AUGER ? TUN.auger_iron : u == UP_SPADE ? TUN.spade_iron : u == UP_PLATE ? TUN.plate_iron : u == UP_SLED2 ? (tier_of(u) ? TUN.sled4_iron : TUN.sled3_iron) : 0; }
static int roe_cost(int u) { return u == UP_CELLAR && S.cellar_tier >= CELLAR_LOGS ? TUN.roe_per_cellar : 0; }
/* the stores grow only once their room is dug, and the anvil goes on with the sled from the workbench */
static int store_dug(int u) { return u == UP_CELLAR ? S.rooms > RM_CELLAR : u == UP_SHED ? S.rooms > RM_SHED : u == UP_STILL ? S.rooms > RM_STILL : u == UP_SLED2 ? S.tier[UP_SLED] >= SLED_BENCH : 1; }
static const char *dig_first(int u) { return u == UP_SLED2 ? "UPGRADE THE SLED AT THE BENCH" : u == UP_CELLAR ? "DIG THE FISH CELLAR FIRST" : u == UP_SHED ? "DIG THE WOODSHED FIRST" : "DIG THE PUSKAR ROOM FIRST"; }
static const Recipe *recipe(int u) { return u == UP_AXE ? &AXE[imin(S.axe, NAXE - 1)] : u == UP_PACK && S.pack_tier >= 2 ? &PACK_MORE[imin(S.pack_tier, NPACK - 1) - 2] : roe_cost(u) ? &CELLAR_ROE : &RECIPE[u][imin(tier_of(u), 2)]; }
/* The open list: the workbench's, or the anvil's. */
static int craft_rows(void) { return R.craft_open == 3 ? NFORGE : NBENCH; }
static int craft_at(int i) { return R.craft_open == 3 ? FORGE_ORDER[i] : CRAFT_ORDER[i]; }
static int forged(int u) { return u == UP_TIPS || u == UP_AXE || u >= UP_HEADS; }   /* these take Smithing, the others Crafting */
static const char *make_name(int u) { return u == UP_AXE ? AXE_NAME[imin(S.axe, NAXE - 1)] : UP_NAME[u]; }
static int make_lv(int u) { return lv(forged(u) ? S.smith_xp : S.craft_xp); }
static int can_craft(int u, int report)
{
    if (u == UP_ARROWS && S.arrows > 99 - TUN.arrows_made) { if (report) say("THE QUIVER IS FULL"); return 0; }
    if (u == UP_HEADS && S.iron_heads > 99 - TUN.heads_made) { if (report) say("YOU HAVE PLENTY OF ARROWHEADS"); return 0; }
    if (u == UP_MEAL && S.bonemeal >= 99) { if (report) say("YOU HAVE PLENTY OF BONE MEAL"); return 0; }
    if (u == UP_CORD && S.cord >= 99) { if (report) say("YOU HAVE PLENTY OF CORD"); return 0; }
    if (tier_of(u) >= tier_max(u)) { if (report) say(u == UP_BOW ? "YOU HAVE THE MAPLE BOW" : u == UP_SKIS ? "YOU HAVE SKIS" : u == UP_TENT ? "YOU HAVE THE TENT" : u == UP_SLED && S.tier[u] < NSLED ? "BIGGER ONES AT THE ANVIL" : "FULLY UPGRADED"); return 0; }
    if (!store_dug(u)) { if (report) say(dig_first(u)); return 0; }
    const Recipe *r = recipe(u);
    if (make_lv(u) < r->lv) { if (report) { SB b = sb(R.msg, sizeof R.msg); ss(&b, forged(u) ? "NEED SMITHING " : "NEED CRAFTING "); si(&b, r->lv); } return 0; }
    if (lv(S.fish_xp) < fish_need(u)) { if (report) { SB b = sb(R.msg, sizeof R.msg); ss(&b, "NEED FISHING "); si(&b, fish_need(u)); } return 0; }
    if (lv(S.wc_xp) < wood_need(u)) { if (report) { SB b = sb(R.msg, sizeof R.msg); ss(&b, "NEED WOODCUT "); si(&b, wood_need(u)); } return 0; }
    if (u == UP_CORD && S.fibres < TUN.cord_fibres) { if (report) say("FIBRES: WILLOW BARK, BIRD'S NESTS"); return 0; }
    if (S.cord < cord_cost(u)) { if (report) say(u == UP_BOW ? "IT NEEDS A CORD FOR THE STRING" : "NOT ENOUGH CORD"); return 0; }
    if (u == UP_SPOON && !*box_of(WOOD_ORDER[R.spoon_wood])) { if (report) say("NOT ENOUGH LOGS"); return 0; }
    if (S.box[TR_SPRUCE] < r->spruce || S.box[TR_PINE] < r->pine || S.box[TR_BIRCH] < r->birch) { if (report) say("NOT ENOUGH LOGS"); return 0; }
    if (S.box_maple < r->maple) { if (report) say("NOT ENOUGH MAPLE"); return 0; }
    if (S.bones < r->bones) { if (report) say("NOT ENOUGH BONES"); return 0; }
    if (S.bars < iron_cost(u)) { if (report) { SB b = sb(R.msg, sizeof R.msg); ss(&b, "IT TAKES "); si(&b, iron_cost(u)); ss(&b, " IRON. SMELT BOG IRON"); } return 0; }
    if (S.silver < silver_cost(u)) { if (report) say(S.ore ? "SMELT THE ORE IN THE SMITHY" : !S.bed_fur && TUN.wolf_silver ? "YOUR FIRST WOLF GIVES SILVER" : "SILVER IS IN THE BEAR'S CAVE"); return 0; }
    if (S.roe < roe_cost(u)) { if (report) say("IT TAKES ROE: CATCH SALMON"); return 0; }
    if (u == UP_TIPS && !plain_arrows()) { if (report) say("MAKE BONE ARROWS FIRST"); return 0; }
    return 1;
}

static void smith_xp(int xp)
{
    int l0 = lv(S.smith_xp);
    S.smith_xp += imax(0, xp);
    if (xp > 0) pop_xp(xp);
    if (lv(S.smith_xp) > l0) banner("SMITHING", lv(S.smith_xp));
}
static void craft(int u)
{
    if (!can_craft(u, 1)) { sfx(SFX_BAD, 2); return; }
    R.craft_open = 0;
    R.act_flag = (uint8_t)u;
    if (forged(u)) {                           /* at the anvil, with the hammer */
        set_px(ANVIL_X); S.face = 1; R.swings = 0;
        SB b = sb(R.msg, sizeof R.msg); ss(&b, "FORGING: "); ss(&b, make_name(u)); ss(&b, "...");
        start_act(ACT_FORGE, &SPR_a_forge, (uint32_t)imax(840, TUN.forge_ms));
        return;
    }
    set_px(room_x(RM_SHOP) + 30); S.face = 1;
    if (u == UP_SPOON) {
        R.spoon_n = R.spoon_new = 0; R.spoon_stop = 0; R.spoon_until = 0;
        say("CARVING..."); sfx(SFX_CHOP, 1);
        start_act(ACT_CRAFT, &SPR_a_chop, (uint32_t)imax(200, TUN.spoon_ms));
        return;
    }
    SB b = sb(R.msg, sizeof R.msg); ss(&b, "WORKING ON THE "); ss(&b, UP_NAME[u]); ss(&b, "...");
    sfx(SFX_CHOP, 1);
    start_act(ACT_CRAFT, &SPR_a_chop, (uint32_t)imax(200, TUN.craft_ms));
}

static void craft_finish(int u)
{
    if (!can_craft(u, 0)) return;
    const Recipe *r = recipe(u);
    S.box[TR_SPRUCE] -= r->spruce; S.box[TR_PINE] -= r->pine; S.box[TR_BIRCH] -= r->birch; S.box_maple -= r->maple; S.bones -= r->bones;
    S.silver = (uint8_t)(S.silver - silver_cost(u));
    S.cord = (uint8_t)(S.cord - cord_cost(u));
    S.bars = (uint16_t)(S.bars - iron_cost(u));
    S.roe = (uint16_t)(S.roe - roe_cost(u));
    int l0 = lv(S.craft_xp);
    if (!forged(u)) S.craft_xp += r->xp;
    SB b = sb(R.msg, sizeof R.msg);
    if (u == UP_ARROWS) { S.arrows = (uint8_t)(S.arrows + TUN.arrows_made); ss(&b, "ARROWS: "); si(&b, S.arrows); }
    else if (u == UP_HEADS) { S.iron_heads = (uint8_t)(S.iron_heads + TUN.heads_made); ss(&b, "IRON ARROWHEADS: "); si(&b, S.iron_heads); }
    else if (u == UP_AUGER) { S.auger = 1; ss(&b, "THE ICE AUGER BITES! HOLES IN A SECOND"); }
    else if (u == UP_SPADE) { S.spade = 1; ss(&b, "AN IRON SPADE! MORE BOG IRON FROM EACH LUMP"); }
    else if (u == UP_PLATE) { S.plate = 1; ss(&b, "THE STOVE HAS A PLATE. LOGS BURN LONGER"); }
    else if (u == UP_SLED2) { S.tier[UP_SLED]++; ss(&b, "THE SLED HOLDS "); si(&b, sled_cap()); ss(&b, " LOGS"); }
    else if (u == UP_AXE) { ss(&b, AXE_NAME[S.axe++]); ss(&b, "! FASTER, AND MORE LOGS"); }
    else if (u == UP_MEAL) { S.bonemeal++; ss(&b, "BAGS OF BONE MEAL: "); si(&b, S.bonemeal); }
    else if (u == UP_LONG) { S.long_min = 1; ss(&b, "THE LONGLINE IS READY. DRILL TWO HOLES CLOSE TOGETHER"); }
    else if (u == UP_NET) { S.net_min = 1; ss(&b, "THE NET IS READY. DRILL TWO HOLES CLOSE TOGETHER"); }
    else if (u == UP_CORD) { S.fibres = (uint8_t)(S.fibres - TUN.cord_fibres); S.cord++; ss(&b, "CORD: "); si(&b, S.cord); }
    else if (u == UP_TIPS) { S.sil_arrows = (uint8_t)(S.sil_arrows + imin(plain_arrows(), TUN.silver_tips)); ss(&b, "SILVER ARROWS: "); si(&b, S.sil_arrows); }
    else if (u == UP_BOW) { if (++S.tier[u] > 1) ss(&b, "MAPLE BOW: FAST, FLIES FAR"); else ss(&b, "A BOW! OUTSIDE HOLD B, LET GO"); }
    else if (u == UP_SKIS) { S.skis = 1; ss(&b, "SKIS! FASTER ON SNOW AND ICE"); }
    else if (u == UP_TENT) { S.tent = 1; tent_ice(); ss(&b, "THE TENT STANDS ON THE FAR ICE"); }
    else if (u == UP_BUCKET) { if (++S.bucket > 1) ss(&b, S.bucket > 2 ? "MAPLE BUCKET: 3X WATER" : "BIG BUCKET: 2X WATER"); else ss(&b, "A BUCKET! A AT AN ICE HOLE"); }
    else if (u == UP_PACK) { S.pack_tier++; ss(&b, "THE PACK HOLDS "); si(&b, pack_size()); }
    else if (u == UP_STILL) { S.still_tier++; ss(&b, "THE STILL MAKES "); si(&b, 1 + S.still_tier); ss(&b, " BOTTLES"); }
    else if (u == UP_CELLAR) { S.cellar_tier++; ss(&b, "THE CELLAR HOLDS "); si(&b, cellar_cap()); ss(&b, " FISH"); }
    else if (u == UP_SHED) { S.shed_tier++; ss(&b, "THE WOODSHED HOLDS "); si(&b, box_cap()); ss(&b, " LOGS"); }
    else { S.tier[u]++; ss(&b, UP_NAME[u]); ss(&b, " UPGRADED TO "); si(&b, S.tier[u]); }
    if (forged(u)) smith_xp(r->xp); else pop_xp(r->xp);
    sfx(SFX_CATCH, 4);
    if (lv(S.craft_xp) > l0) banner("CRAFTING", lv(S.craft_xp));
    R.dirty = 1;
}

/* One spoon lure is done (Silver, Dec 24: one log each). Returns 1 to carve the next: it goes on by itself while there is
 * that wood and more than spoon_keep logs in the box, so the stove keeps some. The first one never asks about those. */
static int spoon_xp(int wood) { return wood == TR_SPRUCE ? TUN.spoon_xp_spruce : wood == TR_PINE ? TUN.spoon_xp_pine : wood == TR_BIRCH ? TUN.spoon_xp_birch : TUN.spoon_xp_maple; }
__attribute__((noinline)) static int spoon_finish(void)
{
    int wood = WOOD_ORDER[R.spoon_wood], l0 = lv(S.craft_xp);
    if (!*box_of(wood)) return 0;             /* the stove took it meanwhile */
    (*box_of(wood))--;
    int q = R.spoon_wood + 1;                 /* the luck by wood: spruce a quarter of the spoon_*_pct .. maple all of it */
    int r = rndn(100 * NTR), d = (r -= q * TUN.spoon_gold_pct) < 0 ? SPN_GOLD : (r -= q * TUN.spoon_perch_pct) < 0 ? SPN_PERCH : r < q * TUN.spoon_red_pct ? SPN_RED : SPN_PLAIN;
    if (S.silver >= TUN.silver_per_lure && rndn(100 * NTR) < q * TUN.spoon_silver_pct) { d = SPN_SILVER; S.silver = (uint8_t)(S.silver - TUN.silver_per_lure); }      /* the top one takes some silver, but only when it comes out */
    uint16_t *n = lure_n(wood, d);
    int t = d == SPN_PLAIN ? R.spoon_wood : NTR + d - 1, first = !lure_have(t);
    *n = (uint16_t)imin(9999, *n + 1);
    R.spoon_n++; R.spoon_new = (uint16_t)(R.spoon_new + first);
    R.spoon_card = (uint8_t)t; R.spoon_first = (uint8_t)first; R.spoon_until = R.now + 2500;
    S.craft_xp += spoon_xp(wood);
    pop_xp(spoon_xp(wood));
    R.dirty = 1;
    int more = !R.spoon_stop && *box_of(wood) && box_total() > TUN.spoon_keep;
    if (first && spoon_kinds() == NLT) SFX(SFX_LEVEL); else if (first) SFX(SFX_GIFT); else sfx(SFX_CHOP, 1);
    if (lv(S.craft_xp) > l0) banner("CRAFTING", lv(S.craft_xp));
    if (more) return 1;
    SB b = sb(R.msg, sizeof R.msg);
    if (first && spoon_kinds() == NLT) ss(&b, "YOU HAVE EVERY LURE!");
    else { ss(&b, "LURES CARVED: "); si(&b, R.spoon_n); if (R.spoon_new) { ss(&b, ", NEW: "); si(&b, R.spoon_new); } }
    return 0;
}

static void swing_update(void)
{
    if (R.chop < 0) return;
    int sw = (int)((R.now - R.chop_start) / (uint32_t)SWING_MS);
    if (sw <= R.swings) return;
    R.swings = sw;
    Tree *tr = tree(R.chop);
    sfx(SFX_CHOP, 1);
    if (--R.need > 0) return;
    R.need = log_swings(tr->kind);
    const TreeInfo *info = &TREE[tr->kind];
    int l0 = lv(S.wc_xp);
    S.wc_xp += info->xp;
    S.sled[S.nsled++] = tr->kind;
    tr->left--;
    int more = S.nsled < sled_cap() && S.axe && rndn(100) < TUN.axe_log_pct * S.axe;   /* a good axe: another log from the same cut */
    if (more) { S.sled[S.nsled++] = tr->kind; S.wc_xp += info->xp; }
    int fell = tr->left <= 0, full = S.nsled >= sled_cap(), on = fell && !full ? next_tree(R.chop) : -1;
    int nest = !tr->nest && rndn(imax(1, TUN.nest_one_in)) == 0;
    if (fell) { tr->back = S.t + regrow_min(tr->kind); R.falling = R.chop; R.fall_left = S.face < 0; R.fall_start = R.now; sfx(SFX_FELL, 5); }
    else sfx(SFX_LOG, 2);
    pop_xp(info->xp * (1 + more));
    if (nest) {
        if (R.nest_map == R.chop + 1) R.nest_map = 0;
        tr->nest = (uint8_t)iclamp(TUN.nest_min + 1, 1, 255);   /* + 1: this minute has already begun */
        tr->nest_l = S.face < 0;                                /* behind the tree, not under your boots */
        say("A BIRD'S NEST FELL DOWN!"); SFX(SFX_GIFT);
    }
    else if (full) say("THE SLED IS FULL");
    else if (fell && on < 0 && TUN.chop_walk_px > 0) { SB b = sb(R.msg, sizeof R.msg); ss(&b, "NO MORE NEAR HERE: "); ss(&b, info->name); }
    else if (fell) say("THE TREE FALLS");
    else { SB b = sb(R.msg, sizeof R.msg); ss(&b, info->name); ss(&b, more ? " LOG X2" : " LOG"); }
    if (fell || full) R.chop = -1;
    R.chop_to = (uint8_t)(on + 1); R.chop_go = R.now + 1650;
    if (lv(S.wc_xp) > l0) {
        banner("WOODCUTTING", lv(S.wc_xp));
        if (S.axe < NAXE && l0 < axe_lv(S.axe + 1) && lv(S.wc_xp) >= axe_lv(S.axe + 1)) say(S.smithy == 1 ? "A BETTER AXE WAITS AT THE ANVIL" : "DIG THE SMITHY FOR A BETTER AXE");
    }
    R.dirty = 1;
}

FAST_CODE
/* ------------------------------------------------------------------ character look
 * The player recolours the angler's parts (art/png/people, art/export.py). Each colour is a
 * pair: main and second (shade, highlight or scarf end), swapped for the part's PART_BASE. */
typedef struct { const char *name; uint8_t c[2]; } Colour;
static const Colour HAT_COL[] = {
    {"GREY", {C_L, C_S}}, {"BROWN", {C_M, C_O}}, {"BLACK", {C_B2, C_B1}}, {"RED", {C_R, C_O}},
    {"WHITE", {C_S, C_W}}, {"BLUE", {C_B1, C_I}}, {"GREEN", {C_G2, C_G1}},
};
static const Colour COAT_COL[] = {
    {"GREEN", {C_G1, C_G2}}, {"BLUE", {C_B1, C_B2}}, {"RED", {C_R, C_M}}, {"YELLOW", {C_Y, C_O}},
    {"GREY", {C_L, C_B2}}, {"TEAL", {C_Q1, C_Q2}}, {"WHITE", {C_S, C_L}},
};
static const Colour SCARF_COL[] = {
    {"RED", {C_R, C_Y}}, {"YELLOW", {C_Y, C_R}}, {"BLUE", {C_B1, C_I}}, {"GREEN", {C_G1, C_Y}},
    {"WHITE", {C_W, C_R}}, {"TEAL", {C_Q1, C_S}},
};
static const char *const PART_NAME[3] = {"HAT", "COAT", "SCARF"};
static const Colour *const PART_COL[3] = {HAT_COL, COAT_COL, SCARF_COL};
static const int PART_NCOL[3] = {7, 7, 6};
_Static_assert(NPARTS == 3, "one colour list per part");

/* The colour a part has now: Save.look, or the art's own when unset. -1 = the art's own,
 * not in the list. */
static int look_col(int p)
{
    if (S.look[p]) return (S.look[p] - 1) % PART_NCOL[p];
    for (int i = 0; i < PART_NCOL[p]; i++)
        if (PART_COL[p][i].c[0] == PART_BASE[p][0] && (PART_BASE[p][1] == 255 || PART_COL[p][i].c[1] == PART_BASE[p][1])) return i;
    return -1;
}
static void look_step(int p, int d)
{
    int n = PART_NCOL[p], i = look_col(p);
    i = i < 0 ? (d > 0 ? 0 : n - 1) : (i + d + n) % n;
    S.look[p] = (uint8_t)(i + 1);
    R.dirty = 1;
}
static uint8_t look_map[PART_MAPS][256];    /* + the mittens, the trousers with the boots */
static uint8_t pal_near(int r, int g, int b);
#define SNOW_PALE 0xdde7f4            /* tones of the snow on the ground that have no name (art/scripts/snow.py) */
#define SNOW_SHADE 0x96b2d6
static uint8_t pal_find(uint32_t rgb)       /* a palette colour by its RGB (the bear's browns have no name) */
{
    for (int c = 0; c < PAL_COLOURS; c++) if (PALETTE_RGB[c] == rgb) return (uint8_t)c;
    return C_M;
}
/* suit: the bear's (every piece of clothing turns to fur, the scarf's red end stays as a tassel); whead: the wolf's head, the hat grey under it */
static void look_build(int suit, int whead)
{
    static uint32_t have;
    uint32_t want = 1u + 2u * S.look[0] + 512u * S.look[1] + 131072u * S.look[2] + (S.mittens ? 1u << 26 : 0) + (suit ? 1u << 27 : 0) + (whead ? 1u << 28 : 0);
    if (have == want) return;
    have = want;
    uint8_t fur = pal_find(0x7a4a2a);
    for (int p = 0; p < PART_MAPS; p++) for (int c = 0; c < 256; c++) look_map[p][c] = (uint8_t)c;
    for (int p = 0; p < NPARTS; p++) {
        int i = look_col(p);
        for (int k = 0; k < 2 && i >= 0; k++) look_map[p][PART_BASE[p][k]] = PART_COL[p][i].c[k];
    }
    if (S.mittens) look_map[NPARTS][C_M] = C_R;                     /* Kalev's are red */
    if (suit) {
        look_map[1][C_B1] = fur; look_map[1][C_B2] = C_M;
        look_map[NPARTS + 1][C_B2] = fur;                           /* the trousers */
        look_map[2][C_Y] = pal_find(0xa8683a);                      /* a fur collar */
    }
    if (suit || whead) for (int c = 1; c < 16; c++) look_map[0][c] = whead ? pal_find(0x67666a) : fur;
    static const uint8_t MAIN[PART_MAPS] = {C_R, C_B1, C_Y, C_M, C_B2};
    for (int p = 0; p < PART_MAPS; p++) {                           /* a piece in another colour: the lines in it are a dark shade of that */
        uint32_t c = PALETTE_RGB[look_map[p][MAIN[p]]];
        if (look_map[p][MAIN[p]] != MAIN[p]) look_map[p][PART_LINE[p]] = pal_near((int)(c >> 16 & 255) / 2, (int)(c >> 8 & 255) / 2, (int)(c & 255) / 2);
    }
}
#define LOOK_BODY 3                     /* Save.look[3]: 0 man, LOOK_WOMAN woman */
#define LOOK_WOMAN 1
static int woman(void) { return PART_FEMALE && S.look[LOOK_BODY] == LOOK_WOMAN; }
/* The animation to draw for the angler animation a (the woman's when picked) and its part map. */
static const Sprite *parts_of(const Sprite **a)
{
    for (int i = 0; i < PART_N; i++) {
        if (PART_SPR[i][0] != *a) continue;
        if (woman() && PART_SPR[i][2]) { *a = PART_SPR[i][2]; return PART_SPR[i][3]; }
        return PART_SPR[i][1];
    }
    return 0;
}
/* Draw an angler frame with the player's body and colours, at screen x,y. */
/* The bear suit (Silver: "a whole new look, like a real bear fur costume"): every piece of
 * clothing turns to fur (coat, trousers, the hat under it), the scarf's red end stays as a
 * tassel, the fur gets a shaggy speckle, and the bear's head is worn over the hat with its upper
 * jaw on the brow. */
static void draw_angler_body(const Sprite *a, int f, int x, int y, int flip, int scale)
{
    const Sprite *p = parts_of(&a);
    int bath = a == &SPR_a_sauna || a == &SPR_a_sleep, suit = S.bear_suit == 2 && p && !bath, whead = S.wolf_head == 2 && p && !bath;      /* the suit and the wolf's head come off in the sauna and in bed */
    if (!p && scale == 1) { gfx_sprite(a, f, x, y, flip); return; }
    look_build(suit, whead);
    uint8_t fur = pal_find(0x7a4a2a), light = pal_find(0xa8683a);
    gfx_sprite_parts(a, p, (const uint8_t (*)[256])look_map, f, x, y, flip, scale);
    int x0, x1, top;
    if (!(suit || whead) || (top = gfx_part_top(p, f, 1, 2, &x0, &x1)) < 0) return;
    for (int j = 0; suit && j < a->h * scale; j++) {                        /* shaggy speckle, fixed to the angler */
        int sy = y + j;
        if (sy < 0 || sy >= SCREEN_H) continue;
        for (int i = 0; i < a->fw * scale; i++) {
            int sx = x + i;
            if (sx < 0 || sx >= SCREEN_W) continue;
            uint8_t *q = &g_fb[sy * SCREEN_W + sx];
            if (*q != fur && *q != C_M) continue;
            int u = i / scale, v = j / scale;
            if (flip) u = a->fw - 1 - u;
            uint32_t h = (uint32_t)(u * 73 + v * 151) * 2654435761u >> 27;
            if (h < 3) *q = *q == fur ? light : fur;
        }
    }
    const Sprite *hd = whead ? &SPR_wolf_head : &SPR_suit_head;     /* the bear's (or the wolf's, Silver) head, worn as a hood */
    int left = flip ? a->fw - 1 - (x0 - 3) - (hd->fw - 1) : x0 - 3;
    gfx_sprite_parts(hd, 0, 0, 0, x + left * scale, y + (top + 5 - (hd->h - 1)) * scale, flip, scale);
}

static int bright(int c) { uint32_t q = PALETTE_RGB[c]; return (int)((q >> 16 & 255) + (q >> 8 & 255) + (q & 255)); }
static void draw_angler(const Sprite *a, int f, int x, int y, int flip, int scale)
{
    draw_angler_body(a, f, x, y, flip, scale);
    if (a != &SPR_a_chop || (S.hatchet != 2 && !S.axe)) return;
    uint8_t map[1][256];
    if (S.hatchet != 2) {                   /* the axe forged in the smithy: the same blade in its own colours */
        const uint8_t *col = AXE_COL[imin(S.axe, NAXE) - 1];
        for (int c = 0; c < 256; c++) map[0][c] = col[c == C_Y ? 1 : bright(c) > bright(C_Y) ? 0 : 2];
    }
    gfx_sprite_parts(&SPR_a_axe, 0, S.hatchet == 2 ? 0 : (const uint8_t (*)[256])map, f, x, y, flip, scale);   /* Kalev's hatchet: a golden blade */
}

/* Character menu rows: BODY (when the build has the woman), a row per part, DONE. */
enum { CR_BODY = NPARTS, CR_SUIT, CR_WOLF, CR_AXE, CR_NAME, CR_CODE, CR_DONE };   /* CR_CODE: the backup's restore code (web); CR_SUIT: once the bear gave you its suit; CR_WOLF: the wolf its head; CR_AXE: Kalev's hatchet from the treasure */
static int char_rows(uint8_t *r)
{
    int n = 0;
    if (PART_FEMALE) r[n++] = CR_BODY;
    for (int p = 0; p < NPARTS; p++) r[n++] = (uint8_t)p;
    if (S.bear_suit) r[n++] = CR_SUIT;
    if (S.wolf_head) r[n++] = CR_WOLF;
    if (S.hatchet) r[n++] = CR_AXE;
    r[n++] = CR_NAME;
    if (plat_restore_status() != 3) r[n++] = CR_CODE;
    r[n++] = CR_DONE;
    return n;
}

/* GAME menu items. CHARACTER moved to the clothes in the bunker (Silver, Dec 21), the changing room now. */
enum { MI_CONTINUE, MI_CHARACTER, MI_NEW, MI_LANG, MI_MODE, MI_HELP, MI_CODE, MI_NAME, NMI };
static int menu_items(uint8_t *it)
{
    int n = 0;
    it[n++] = MI_CONTINUE;
    it[n++] = MI_MODE;
    it[n++] = MI_NAME;   /* also in the clothes corner (Silver, Dec 24) */
    it[n++] = MI_LANG;
    it[n++] = MI_HELP;
    if (plat_restore_status() != 3) it[n++] = MI_CODE;   /* the web's online backup (Silver, Dec 22) */
    it[n++] = MI_NEW;
    return n;
}

SMALL_CODE
/* ------------------------------------------------------------------ pack: item cards */
/* In the pack (TIME) the D-pad picks an item and shows its card. B or TIME closes the pack.
 * (Grinding fish into bone meal is gone since v19: eating a fish gives its bones.) */
static const char *item_name(int k)
{
    switch (k) {
    case IT_PR: return "RAW PERCH"; case IT_PC: return "COOKED PERCH"; case IT_KR: return "RAW PIKE";
    case IT_KC: return "COOKED PIKE"; case IT_PS: return "SMOKED PERCH"; case IT_KS: return "SMOKED PIKE";
    case IT_TR: return "RAW TROUT"; case IT_TC: return "COOKED TROUT"; case IT_TS: return "SMOKED TROUT";
    case IT_RR: return "RAW ROACH"; case IT_RC: return "COOKED ROACH"; case IT_RS: return "SMOKED ROACH";
    case IT_LR: return "RAW BURBOT"; case IT_LC: return "COOKED BURBOT"; case IT_LS: return "SMOKED BURBOT";
    case IT_UR: return "RAW RUFF"; case IT_UC: return "COOKED RUFF"; case IT_US: return "SMOKED RUFF";
    case IT_ER: return "RAW BREAM"; case IT_EC: return "COOKED BREAM"; case IT_ES: return "SMOKED BREAM";
    case IT_ZR: return "RAW ZANDER"; case IT_ZC: return "COOKED ZANDER"; case IT_ZS: return "SMOKED ZANDER";
    case IT_GR: return "RAW GRAYLING"; case IT_GC: return "COOKED GRAYLING"; case IT_GS: return "SMOKED GRAYLING";
    case IT_AR: return "RAW SALMON"; case IT_AC: return "COOKED SALMON"; case IT_AS: return "SMOKED SALMON";
    case IT_WR: return "RAW WHITEFISH"; case IT_WC: return "COOKED WHITEFISH"; case IT_WS: return "SMOKED WHITEFISH";
    case IT_D1 + F_PERCH - 1: return "DRIED PERCH"; case IT_D1 + F_PIKE - 1: return "DRIED PIKE"; case IT_D1 + F_TROUT - 1: return "DRIED TROUT";
    case IT_D1 + F_ROACH - 1: return "DRIED ROACH"; case IT_D1 + F_BURBOT - 1: return "DRIED BURBOT"; case IT_D1 + F_RUFF - 1: return "DRIED RUFF";
    case IT_D1 + F_BREAM - 1: return "DRIED BREAM"; case IT_D1 + F_ZANDER - 1: return "DRIED ZANDER"; case IT_D1 + F_GRAYLING - 1: return "DRIED GRAYLING";
    case IT_D1 + F_SALMON - 1: return "DRIED SALMON"; case IT_D1 + F_WHITEFISH - 1: return "DRIED WHITEFISH";
    case IT_IR: return "RAW IDE"; case IT_IC: return "COOKED IDE"; case IT_IS: return "SMOKED IDE"; case IT_ID: return "DRIED IDE";
    case IT_QR: return "RAW ASP"; case IT_QC: return "COOKED ASP"; case IT_QS: return "SMOKED ASP"; case IT_QD: return "DRIED ASP";
    case IT_NR: return "RAW EEL"; case IT_NC: return "COOKED EEL"; case IT_NS: return "SMOKED EEL"; case IT_ND: return "DRIED EEL";
    case IT_SR: return "RAW WELS"; case IT_SC: return "COOKED WELS"; case IT_SS: return "SMOKED WELS"; case IT_SD: return "DRIED WELS";
    default: return "BURNT FISH";
    }
}
/* The cards: the fish and the legends' jars in the places, then the pocket row under them, which takes no places
 * (Silver, Dec 22): the potatoes, puskar and roe you have. */
enum { PK_SPUD, PK_BOTTLE, PK_ROE, PK_THERMOS, NPOCKET };
static int pack_grid(void) { return S.npack + jars() + (S.tmap > 0); }
static int map_at(int i) { return S.tmap && i == S.npack + jars(); }   /* the treasure map's place, after the fish and the jars */
static int pocket_n(int p) { return p == PK_SPUD ? S.potatoes : p == PK_BOTTLE ? S.puskar : p == PK_ROE ? S.roe : S.thermos > 0; }
static int pack_cards(void) { int n = pack_grid(); for (int p = 0; p < NPOCKET; p++) n += pocket_n(p) > 0; return n; }
__attribute__((noinline)) static int pocket_at(int i)   /* what the pocket row holds at card i (PK_), or -1 */
{
    i -= pack_grid();
    for (int p = 0; i >= 0 && p < NPOCKET; p++) if (pocket_n(p) && !i--) return p;
    return -1;
}
static int sel_bottle(void) { return pocket_at(R.pack_sel) == PK_BOTTLE; }
static int sel_tea(void) { return pocket_at(R.pack_sel) == PK_THERMOS; }
static int sel_roe(void) { return pocket_at(R.pack_sel) == PK_ROE; }
__attribute__((noinline)) static int jar_at(int i)                            /* the legend (LEG_FISH index) in the grid's place i, or -1 */
{
    i -= S.npack;
    for (int k = 0; i >= 0 && k < NLEG; k++) if (S.jar[k] && !i--) return k;
    return -1;
}
static const char *const POCKET_NAME[NPOCKET] = {"SPUDS", "PUSKAR", "ROE", "THERMOS"};
static void pack_pick(int i)
{
    int n = pack_cards();
    if (!n) { R.pack_card = 0; say("THE PACK IS EMPTY"); return; }
    R.pack_card = 1;
    R.pack_sel = (uint8_t)iclamp(i, 0, n - 1);
    int j = jar_at(R.pack_sel);
    say(map_at(R.pack_sel) ? "TREASURE MAP" : j >= 0 ? LEG_NAME[j] : R.pack_sel >= S.npack ? POCKET_NAME[imax(0, pocket_at(R.pack_sel))] : item_name(S.pack[R.pack_sel].k));
}
/* B stops whatever he is doing (Silver, Dec 26). These take and give nothing until they are done, so they stop at once; the compost pile
 * keeps the spadefuls already dug. A kirp landing runs to its end, but no new jig follows. Not here: cooking (the fish in the pan is finished,
 * by then you see whether it burns), climbing, the bow (B draws it), and the short ones that have already happened when they start. */
static int act_stoppable(void)
{
    switch (R.act) {
    case ACT_DRILL: case ACT_FIBRE: case ACT_LIFT: case ACT_CRAFT: case ACT_SMOKE: case ACT_HANG: case ACT_WATER:
    case ACT_SAUNA: case ACT_MINE: case ACT_TREASURE: case ACT_FEED: case ACT_SPREAD: case ACT_BAIT: case ACT_IRON: case ACT_FORGE: return 1;
    case ACT_LAND: return R.land_jig && !R.jig_quit && !keep_ask();
    default: return 0;
    }
}
static void act_stop(void)
{
    R.dirty = 1;
    if (R.act == ACT_LAND) { R.jig_quit = 1; say("STOPPED JIGGING"); return; }
    if (R.act == ACT_SAUNA) { R.phase_ms = 0; return; }  /* he gets up; the stones stay hot for sauna_min */
    if (R.act == ACT_DRILL && S.nholes) S.nholes--;      /* the hole begun is the last one */
    R.act = ACT_NONE; R.chop = -1;
    R.sfx_n = R.sfx_i = 0;                               /* the drill falls silent */
    say("STOPPED");
}
static uint32_t ui_pack_input(uint32_t pr);
static void pack_input(uint32_t pr)      /* the tabs, and what A does with the picked one; the places are ui_pack_input's */
{
    if (!(pr = ui_pack_input(pr))) return;
    if (pr & BTN_B) {                               /* B: leave the item card first, then the pack */
        if (R.pack_card) { R.pack_card = 0; R.msg[0] = 0; return; }
        R.show_pack = 0; R.msg[0] = 0; return;
    }
    if (!R.pack_card) return;
    int i = R.pack_sel, n = pack_grid();
    if ((pr & BTN_A) && map_at(R.pack_sel)) { say("STAND ON THE X, A: DIG"); return; }
    if ((pr & BTN_A) && jar_at(R.pack_sel) >= 0) {
        int k = jar_at(R.pack_sel);
        say(S.jar[k] == 2 ? (k < NLEG_LAKE ? "LET IT GO AT A HOLE IN THE LAKE" : "LET IT GO AT A HOLE IN THE RIVER") : S.aqua == 1 ? "A AT THE AQUARIUM LETS IT SWIM" : "IT NEEDS AN AQUARIUM");
        return;
    }
    if ((pr & BTN_A) && i >= n) {             /* A on the bottle: drink one; on the roe: eat one */
        if (busy()) return;
        if (sel_bottle()) drink(); else if (sel_roe()) eat_roe(); else if (sel_tea()) drink_tea();
        if (!pack_cards()) R.pack_card = 0;
        else R.pack_sel = (uint8_t)imin(i, pack_cards() - 1);
        return;
    }
    if ((pr & BTN_A) && R.pack_sel < S.npack) {   /* A on the card: eat this one */
        int k = S.pack[R.pack_sel].k;
        if (wbed_fish() || heap_fish()) { if (!busy()) wbed_give(R.pack_sel); return; }
        if (!food_value(k, S.pack[R.pack_sel].cm)) { say("COOK IT FIRST"); return; }
        if (busy()) return;
        eat_item(R.pack_sel);
        if (!pack_cards()) R.pack_card = 0;
        else R.pack_sel = (uint8_t)imin(i, pack_cards() - 1);
    }
}

/* ------------------------------------------------------------------ input */
static int radio_rows(void);
static void input(uint32_t dt)
{
    uint32_t b = plat_buttons();
    uint32_t pr = b & ~R.prev_btn;
    if (pr & BTN_A) R.a_down = R.now;
    R.prev_btn = b;
    bow_update(b);
    /* Silver: stand still by the stove a moment and you sit down on the bench; any button stands you up */
    /* Silver: the radio room's stool is a seat too: stand still by it, or turn the radio on.
     * The radio's own buttons (A next, arrows page) keep you sitting; closing it stands you up. */
    if (b || busy() || R.walking) R.stood_ms = R.now;
    darkest_update();
    if (R.radio_open) { if (!R.sitting) { R.sitting = 1; R.sit_start = R.now; } set_px(STOOL_X); S.face = -1; R.still_ms = R.now; }
    else if (b || busy() || R.walking || R.jig_x || (S.under != 1 && !in_tent(px())) || S.asleep || S.dead) { R.still_ms = R.now; R.sitting = 0; }
    else if (!S.under) {   /* in the ice fishing tent: the bench by its hole and stove (Silver, Dec 24) */
        if (!R.sitting && R.now - R.still_ms >= (uint32_t)TUN.sit_ms && in_tent(px())) {
            R.sitting = 1; R.sit_start = R.now; set_px(TSEAT_X); S.face = -1;
        }
    }
    else if (!R.sitting && R.now - R.still_ms >= (uint32_t)TUN.sit_ms && iabs(px() - BENCH_X) <= 26) {
        R.sitting = 1; R.sit_start = R.now;
        S.px = (int16_t)(BENCH_X + 2); R.pxf = S.px << 8; S.face = -1;   /* onto the bench, facing the fire */
    }
    else if (!R.sitting && R.now - R.still_ms >= (uint32_t)TUN.sit_ms && S.radio == 1 && iabs(px() - STOOL_X) <= 12) {
        R.sitting = 1; R.sit_start = R.now; set_px(STOOL_X); S.face = -1;   /* onto the stool, facing the radio */
    }

    if (R.core_pop) {   /* the last screen of a hardcore winter; it waits as the other one does, so that no tap skips it unseen */
        if ((pr & (BTN_A | BTN_B)) && R.now - R.core_pop_t >= 1500) { S.mode = pr & BTN_A ? 2 : 0; R.core_pop = 0; R.dirty = 1; }
        return;
    }
    if (R.code_pop) {   /* the backup code; GAME types another one, to bring its winter back */
        if (pr & BTN_GAME) { R.name_open = R.code_mode = 1; R.name_pos = 0; mcpy(R.name_ed, "AAAAAA", 6); }
        if (pr & (BTN_A | BTN_B | BTN_GAME)) R.code_pop = 0;
        return;
    }
    if (R.intro) {   /* the intro (Silver): A or > next page, < back, B or GAME closes */
        if (pr & (BTN_A | BTN_RIGHT)) R.intro++;
        if ((pr & BTN_LEFT) && R.intro > 1) R.intro--;
        if ((pr & (BTN_B | BTN_GAME)) || R.intro > NINTRO) { R.intro = 0; R.msg[0] = 0; }
        return;
    }
    if (R.name_open) {   /* the name picker: up/down change the letter, left/right move, A next / done, B back */
        if (R.code_mode && plat_restore_status() == 1) return;   /* asking the server; success reloads the page */
        static const char CH[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ";
        int len = R.code_mode ? 6 : 5, nch = R.code_mode ? 26 : 37;   /* a restore code is 6 letters */
        char *c = &R.name_ed[R.name_pos % len];
        int i = 0;
        while (i < nch && CH[i] != *c) i++;
        if (i == nch) i = 0;
        if (pr & (BTN_UP | BTN_DOWN)) { i = (i + ((pr & BTN_UP) ? 1 : nch - 1)) % nch; *c = CH[i]; sfx(SFX_LOG, 1); }
        if ((pr & BTN_LEFT) && R.name_pos) R.name_pos--;
        if ((pr & BTN_RIGHT) && R.name_pos < len - 1) R.name_pos++;
        if (R.code_mode) {   /* restoring a winter from its online backup (Silver, Dec 21) */
            if (pr & BTN_B) { if (R.name_pos) R.name_pos--; else { R.name_open = R.code_mode = 0; R.code_pop = 1; } }
            if (pr & BTN_A) {
                if (R.name_pos < len - 1) R.name_pos++;
                else { char code[7]; mcpy(code, R.name_ed, 6); code[6] = 0; plat_restore(code); }
            }
            return;
        }
        if (pr & BTN_B) { if (R.name_pos) R.name_pos--; else R.name_open = 0; }
        if (pr & (BTN_A | BTN_GAME)) {
            if (R.name_pos < 4 && !(pr & BTN_GAME)) R.name_pos++;
            else if (R.name_ed[0] != ' ' || R.name_ed[1] != ' ' || R.name_ed[2] != ' ' || R.name_ed[3] != ' ' || R.name_ed[4] != ' ') {
                mcpy(S.name, R.name_ed, sizeof S.name); R.name_open = 0; R.dirty = 1;
                sfx(SFX_LOG, 2); online_sync();
            }
        }
        return;
    }
    if (R.char_open) {
        uint8_t rows[NPARTS + 7];
        int n = char_rows(rows), row = rows[R.char_sel % n];
        if (pr & BTN_UP) R.char_sel = (uint8_t)((R.char_sel + n - 1) % n);
        if (pr & BTN_DOWN) R.char_sel = (uint8_t)((R.char_sel + 1) % n);
        if (row == CR_BODY && (pr & (BTN_LEFT | BTN_RIGHT | BTN_A))) { S.look[LOOK_BODY] ^= LOOK_WOMAN; R.dirty = 1; }
        if (row == CR_SUIT && (pr & (BTN_LEFT | BTN_RIGHT | BTN_A))) { S.bear_suit = S.bear_suit == 2 ? 1 : 2; R.dirty = 1; }
        if (row == CR_WOLF && (pr & (BTN_LEFT | BTN_RIGHT | BTN_A))) { S.wolf_head = S.wolf_head == 2 ? 1 : 2; R.dirty = 1; }
        if (row == CR_AXE && (pr & (BTN_LEFT | BTN_RIGHT | BTN_A))) { S.hatchet = S.hatchet == 2 ? 1 : 2; R.dirty = 1; }
        if (row == CR_NAME && (pr & BTN_A)) { name_open(); return; }
        if (row == CR_CODE && (pr & BTN_A)) { R.code_pop = 1; return; }
        if (row < NPARTS && (pr & (BTN_LEFT | BTN_RIGHT))) look_step(row, (pr & BTN_LEFT) ? -1 : 1);
        if (row < NPARTS && (pr & BTN_A)) look_step(row, 1);
        if ((pr & (BTN_B | BTN_GAME)) || (row == CR_DONE && (pr & BTN_A))) R.char_open = 0;
        return;
    }
    if (R.menu_open) {
        uint8_t it[NMI];
        int n = menu_items(it);
        if (pr & BTN_UP) { R.menu_sel = (uint8_t)((R.menu_sel + n - 1) % n); R.menu_sure = 0; }
        if (pr & BTN_DOWN) { R.menu_sel = (uint8_t)((R.menu_sel + 1) % n); R.menu_sure = 0; }
        if (pr & (BTN_B | BTN_GAME)) R.menu_open = 0;
        if (pr & BTN_A) {
            if (it[R.menu_sel] == MI_CONTINUE) R.menu_open = 0;
            else if (it[R.menu_sel] == MI_HELP) { R.menu_open = 0; R.intro = 1; }
            else if (it[R.menu_sel] == MI_NAME) name_open();      /* comes back to the menu too */
            else if (it[R.menu_sel] == MI_CODE) R.code_pop = 1;   /* B comes back to the menu */
            else if (it[R.menu_sel] == MI_CHARACTER) { R.menu_open = 0; R.char_open = 1; R.char_sel = 0; }
            else if (it[R.menu_sel] == MI_LANG) game_set_lang(!S.lang);
            else if (it[R.menu_sel] == MI_MODE) {   /* normal -> harsh -> hardcore, any time (Silver), hardcore only as the winter begins; it counts at once, the hearts when the menu shuts */
                int first = S.t - S.born < CORE_PICK_MIN && !S.second;
                if (S.mode != 2) S.mode = 2;
                else if (hardcore()) { S.core = 0; R.core_held = 1; R.soft_min = 0; S.mode = 0; }
                else if (first || R.core_held) { S.core = 1; S.hard_all = 1; R.core_held = 0; }
                else S.mode = 0;
                R.dirty = 1;
            }
            else if (!R.menu_sure) R.menu_sure = 1;
            else {
                winter_over(); send_winter();       /* the winter you end goes to the tables as ended */
                new_winter(plat_unix_time());
                R.menu_open = 0;
            }
        }
        return;
    }
    if (!(S.tips & TIP_INTRO) && !S.dead) {   /* the first start's menu is shut: it doesn't open by itself again */
        S.tips |= TIP_INTRO; R.dirty = 1;
        if (S.t - S.born < 60) { S.hp = (int8_t)hp_max(); R.w_hp = S.hp; S.hard_all = S.mode == 2; }   /* a winter picked there starts with all its hearts, and harsh all the way if it is */
    }
    R.core_held = 0;                     /* the menu is shut on another winter: it is not hardcore any more */
    if (S.mode != 2 && S.hard_all && S.t - S.born < CORE_PICK_MIN && S.hp == iclamp(TUN.hard_hearts, 1, 5)) { S.hp = (int8_t)hp_max(); R.w_hp = S.hp; R.dirty = 1; }   /* a normal winter picked as it begins, unhurt: all its hearts */
    if (S.mode != 2) S.hard_all = 0;     /* the harsh record is for a winter played harsh all the way; stepping round to harsh again in the menu is that too (sim_minute) */
    /* A harsh winter has fewer hearts. Only now that the menu is shut: stepping past harsh costs none */
    if (S.hp > hp_max()) { S.hp = (int8_t)hp_max(); R.w_hp = S.hp; R.dirty = 1; }   /* w_hp: not a wound, no sound */
    /* The death screen waits 1.5 s before a press starts a new winter, so the tap that opens
     * the app (or wakes its sound) can't skip past it unseen (iOS home screen reset, Dec 21). */
    if (S.dead) {
        if (!R.dead_ms) R.dead_ms = R.now | 1;
        if (R.now - R.dead_ms < 1500) return;
    } else R.dead_ms = 0;
    if (R.info && (pr || (b & (BTN_LEFT | BTN_RIGHT)))) {   /* any button shuts the room info; A and B do nothing more */
        R.info = 0;
        if (pr & (BTN_A | BTN_B)) return;
    }
    if (S.dead) R.nest_pop = 0;
    int fang_new = R.nest_pop == NP_FANG && R.now - R.nest_pop_t < (uint32_t)imax(0, TUN.fang_pop_ms);   /* it comes right after the fight: it stays a moment, and the buttons work on */
    if (R.nest_pop && pr && !fang_new) {   /* any button shuts the nest's popup, A only after a moment: you may be tapping it to chop faster */
        if ((pr & ~BTN_A) || R.now - R.nest_pop_t >= (uint32_t)imax(0, R.nest_pop == NP_NOTE ? note_ms() : TUN.nest_pop_ms)) {
            int more = R.nest_pop == NP_FANG && R.crystal;
            R.nest_pop = 0;
            if (more) { R.crystal = 0; R.nest_pop = NP_CRYSTAL; R.nest_pop_t = R.now; SFX(SFX_GIFT); }
        }
        pr &= ~BTN_A;
        if (pr & BTN_B) return;   /* A and B do nothing more */
    }
    if (pr & BTN_GAME) {
        if (S.dead) { if (!second_ok()) new_winter(plat_unix_time()); return; }
        R.menu_open = 1; R.menu_sel = 0; R.menu_sure = 0; R.walking = 0; R.auto_dir = 0; R.run = 0;
        return;
    }
    if (S.dead) {
        if (second_ok() && (pr & BTN_A)) second_chance();
        else if (pr & (second_ok() ? BTN_B : BTN_A)) new_winter(plat_unix_time());
        return;
    }
    if (R.away) {
        if (pr & (BTN_A | BTN_B | BTN_TIME)) R.away = 0;
        return;
    }
    if (S.asleep) {
        if (pr) { S.asleep = 0; say("YOU WAKE UP"); R.dirty = 1; }
        return;
    }
    if (R.craft_open == 2) {                  /* the lure rack */
        if (pr & (BTN_LEFT | BTN_RIGHT)) R.rack_sel = (uint8_t)((R.rack_sel + ((pr & BTN_LEFT) ? NLT - 1 : 1)) % NLT);
        if (pr & (BTN_UP | BTN_DOWN)) R.rack_sel = (uint8_t)((R.rack_sel + NLT / 2) % NLT);
        if (pr & (BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN)) sfx(SFX_LOG, 1);
        if (pr & (BTN_A | BTN_B | BTN_TIME)) R.craft_open = 0;
        return;
    }
    if (R.craft_open) {
        int forge = R.craft_open == 3, n = craft_rows();
        uint8_t *cs = forge ? &R.forge_sel : &R.craft_sel;
        if (craft_at(*cs) == UP_SPOON && (pr & (BTN_LEFT | BTN_RIGHT))) { R.spoon_wood = (uint8_t)((R.spoon_wood + ((pr & BTN_LEFT) ? NTR - 1 : 1)) % NTR); sfx(SFX_LOG, 1); }
        /* one list (Silver, Dec 22): UP/DOWN scrolls; held, it keeps going and stops at the ends */
        int fresh = !!(pr & (BTN_UP | BTN_DOWN));
        if ((b & (BTN_UP | BTN_DOWN)) && (fresh || (int32_t)(R.now - R.craft_rep) >= 0)) {
            int i = *cs + ((b & BTN_UP) ? -1 : 1);
            R.craft_rep = R.now + (fresh ? 400 : 120);
            if (fresh || (i >= 0 && i < n)) *cs = (uint8_t)((i + n) % n);
        }
        if (pr & BTN_A) craft(craft_at(*cs));
        if (pr & (BTN_B | BTN_TIME)) R.craft_open = 0;
        if (forge) R.forge_at = R.now | 1;
        return;
    }
    if (R.radio_open) {
        /* Silver: B shows the record fish; B again (or any way out) closes, A goes back to the news */
        /* Silver: six pages, <> turns them round, A the next news, B closes (it keeps playing) */
        if (pr & (BTN_LEFT | BTN_RIGHT)) { R.radio_rec = (uint8_t)((R.radio_rec + ((pr & BTN_LEFT) ? RADIO_PAGES - 1 : 1)) % RADIO_PAGES); R.radio_sel = 0; sfx(SFX_LOG, 1); }
        if (b & (BTN_UP | BTN_DOWN)) {   /* Silver (Dec 22): scroll the records; held, it keeps going */
            int n = radio_rows();
            if (n && ((pr & (BTN_UP | BTN_DOWN)) || (int32_t)(R.now - R.radio_rep) >= 0)) {
                R.radio_rep = R.now + ((pr & (BTN_UP | BTN_DOWN)) ? 400 : 90);
                R.radio_sel = (uint8_t)((imin(R.radio_sel, n - 1) + ((b & BTN_UP) ? n - 1 : 1)) % n);
            }
        }
        if ((pr & BTN_A) && !R.radio_rec) { R.news_k++; sfx(SFX_LOG, 1); }
        if (pr & (BTN_B | BTN_TIME)) { R.radio_open = 0; R.radio_rec = 0; R.msg[0] = 0; }
        return;
    }
    if (R.shop_open) {
        int n = R.shop_open == 2 ? NRGOODS - 1 : NSROWS;   /* the lure shop's row 0 is the task */
        R.shop_sel = (uint8_t)imin(R.shop_sel, n);
        if (pr & BTN_UP) R.shop_sel = (uint8_t)((R.shop_sel + n) % (n + 1));
        if (pr & BTN_DOWN) R.shop_sel = (uint8_t)((R.shop_sel + 1) % (n + 1));
        if ((pr & BTN_A) && R.shop_open == 2) rshop_buy(R.shop_sel);
        else if (pr & BTN_A) { if (R.shop_sel) shop_buy(R.shop_sel - 1); else task_give(); }
        if (pr & (BTN_B | BTN_TIME | BTN_LEFT | BTN_RIGHT)) { R.shop_open = 0; R.msg[0] = 0; }
        return;
    }
    if (R.bait_open) { bait_input(pr); return; }
    if ((pr & BTN_A) && !busy() && !R.show_pack) {           /* a nest by the tree goes before everything else A does there */
        int n = nest_at(px());
        if (n >= 0 && S.npack < pack_cap()) { nest_take(n); pr &= ~BTN_A; }
        else if (n >= 0 && R.chop < 0 && !R.chop_to) {       /* no room: A still chops the tree, if it stands */
            int t = tree_at(px());
            if (t < 0 || tree(t)->left <= 0) { say("PACK FULL"); sfx(SFX_BAD, 2); pr &= ~BTN_A; }
        }
    }
    if (R.act == ACT_COOK && !R.show_pack && !R.cook_stop && raw_count() > 1 && (pr & ~(BTN_A | BTN_TIME))) { R.cook_stop = 1; say("THE REST STAY RAW"); return; }
    if (stove_more() && !R.show_pack && (pr & ~(BTN_A | BTN_DOWN | BTN_TIME))) { R.log_go = 0; say("STOPPED"); return; }   /* DOWN is only a tap too many */
    if (R.act == ACT_CRAFT && R.act_flag == UP_SPOON && !R.show_pack && !R.spoon_stop && (pr & ~(BTN_A | BTN_B | BTN_TIME))) { R.spoon_stop = 1; say("THE LAST ONE"); return; }
    if (R.chop_to && !R.show_pack) {         /* on the way to a tree: A is only a tap too many, the pack only a pause */
        if ((pr & ~(BTN_A | BTN_TIME)) || (b & (BTN_LEFT | BTN_RIGHT))) { R.chop_to = 0; say("STOPPED"); if (pr & BTN_B) return; }
        pr &= ~BTN_A;
    }
    if (keep_ask() && (pr & (BTN_A | BTN_B))) {
        if (pr & BTN_B) let_go(); else { R.phase_ms = (uint32_t)imax((int)(R.now - R.phase_start), KEEP_MIN_MS); R.keep_min = 0; }
        pr &= ~(BTN_A | BTN_B);
    }
    if ((pr & BTN_B) && !R.show_pack && act_stoppable()) { act_stop(); return; }
    /* A pulls as UP does (Silver, Dec 26): it hooks the fish that bites, held it reels it in, and just before the bite it waits for it. Such a press
     * is no tap to work faster, nor is one that came too late, or it would scare the next whitefish. */
    R.a_held = (b & BTN_A) != 0;
    if (!R.a_held) R.a_pull = 0;
    if (R.jig_x && !R.show_pack && (pr & BTN_A) && !(pr & BTN_B)) {
        int early = !R.jig_bite && jig_left_ms() <= TUN.strike_ms + TUN.strike_early_ms;
        if (R.jig_bite == 1) kirp_hook();
        if (early) R.up_early = BTN_A;
        if (R.jig_bite || (early && !R.jig_tapped) || (R.miss_ms && R.now - R.miss_ms <= 900)) { R.a_pull = 1; pr &= ~BTN_A; }
    }
    /* Silver: keep tapping A while chopping or jigging to work faster. A doesn't stop either;
     * B or walking does. */
    if ((pr & BTN_A) && (R.chop >= 0 || R.jig_x) && !busy()) {
        R.boost_ms = R.now;
        S.tips |= R.chop >= 0 ? TIP_CHOP2 : TIP_JIG2;
        if (R.chop < 0) jig_scare();
        pr &= ~BTN_A;
    }
    if (R.act == ACT_MINE && (pr & BTN_A)) { R.boost_ms = R.now; pr &= ~BTN_A; }
    /* Held, A works as fast as tapped (Silver, Dec 26), from hold_ms on: the press that began the work is no tap yet */
    if ((b & BTN_A) && !R.a_pull && !R.show_pack && R.now - R.a_down >= (uint32_t)TUN.hold_ms && ((R.chop >= 0 && !busy()) || (R.jig_x && !busy()) || R.act == ACT_MINE)) {
        R.boost_ms = R.now;
        if (R.act != ACT_MINE) S.tips |= R.chop >= 0 ? TIP_CHOP2 : TIP_JIG2;
        if (R.jig_x && R.chop < 0 && R.act != ACT_MINE) jig_scare();
    }
    if (R.act == ACT_MINE && (pr & ~BTN_A)) {     /* it takes a while and the bear is near: anything but A stops it */
        R.act = ACT_NONE; say("STOPPED");
        if (pr & BTN_B) return;
    }
    if (R.chop >= 0 && (pr & BTN_B)) { R.chop = -1; say("STOPPED"); return; }
    if (R.jig_x && R.jig_bite && !R.show_pack) { b &= ~(BTN_LEFT | BTN_RIGHT); pr &= ~(BTN_LEFT | BTN_RIGHT); }   /* a fish is on: left and right don't walk away from it (Silver, Dec 26), B still stops */
    if (!(b & R.up_early) || !R.jig_x || R.show_pack) R.up_early = 0;
    if (R.up_early && R.jig_bite == 1) { if (R.up_early == BTN_A) R.a_pull = 1; R.up_early = 0; kirp_hook(); }   /* a moment too soon, and still held */
    if (R.jig_bite == 2) R.reel_up = ((b & BTN_UP) || R.a_pull) && !R.show_pack;   /* an A held since before the bite, to jig fast, doesn't pull */
    if (R.jig_x && !R.show_pack && (pr & (BTN_UP | BTN_DOWN)) && !(pr & (BTN_B | BTN_LEFT | BTN_RIGHT))) {   /* UP hooks the fish, held it reels it in (A too, above); else they move the kirp */
        if (R.jig_bite) {
            if (R.jig_bite == 1 && (pr & BTN_UP)) kirp_hook();
        }
        else if ((pr & BTN_UP) && jig_left_ms() <= TUN.strike_ms + TUN.strike_early_ms) R.up_early = BTN_UP;   /* meant for the bite: no move */
        else if (!R.miss_ms || R.now - R.miss_ms > 900) jig_move((pr & BTN_UP) ? -1 : 1);   /* a pull that came too late is no move */
        return;
    }
    if (R.jig_x && (pr & (BTN_B | BTN_LEFT | BTN_RIGHT))) { jig_stop("STOPPED JIGGING"); return; }
    if (R.jig_x) b &= ~(BTN_LEFT | BTN_RIGHT);   /* still held from the fight: not a step either */
    if (pr & BTN_TIME) { R.show_pack = !R.show_pack; R.pack_card = 0; R.pack_tab = 0; R.msg[0] = 0; R.walking = 0; R.auto_dir = 0; R.run = 0; return; }
    if (R.show_pack) { if (R.show_pack == 2) cellar_input(pr); else pack_input(pr); return; }

    /* B only stops the walk, it doesn't open the room's info or draw the bow too, unless there is something to shoot */
    if (R.auto_dir && (pr & BTN_B) && !game_ahead() && !bear_ahead() && !were_ahead()) { R.auto_dir = 0; R.run = 0; R.walking = 0; return; }
    /* Silver: double tap left or right to walk on by itself; any other press stops it */
    if (pr & (BTN_LEFT | BTN_RIGHT)) {
        int d = (pr & BTN_LEFT) ? -1 : 1;
        if (!busy()) R.msg[0] = 0;
        R.tap_n = d == R.tap_dir && R.now - R.tap_ms < (uint32_t)TUN.spam_ms ? (uint8_t)imin(9, R.tap_n + 1) : 1;
        if (R.tap_n >= 3 && !busy()) {         /* too tired: he walks on */
            R.auto_dir = (int8_t)d;
            R.run = 1;
        }
        else if (R.auto_dir) R.auto_dir = 0;
        else if (d == R.tap_dir && R.now - R.tap_ms < (uint32_t)TUN.double_tap_ms) R.auto_dir = (int8_t)d;
        R.tap_dir = (int8_t)d; R.tap_ms = R.now;
    }
    if ((pr & ~(BTN_LEFT | BTN_RIGHT)) || busy()) R.auto_dir = 0;
    if (R.run && R.auto_dir && !can_run()) say("TOO TIRED TO RUN");
    if (!R.auto_dir || !can_run()) R.run = 0;
    int to = R.chop_to == TO_WILLOW ? WILLOW_X + 12 * willow_side() : R.chop_to >= TO_IRON ? IRON_X[R.chop_to - TO_IRON] + IRON_SIDE * iron_side(R.chop_to - TO_IRON) : R.chop_to ? chop_spot(R.chop_to - 1) : 0;
    int dir = (b & BTN_LEFT) ? -1 : (b & BTN_RIGHT) ? 1 : !R.chop_to ? R.auto_dir : (int32_t)(R.now - R.chop_go) < 0 ? 0 : to < px() ? -1 : 1;   /* the tree comes down first */
    if (dir && !busy()) {
        int lo = S.under ? (S.px >= DARK_X ? CAVE_L + 24 : S.under == 2 ? low_left() : bunker_left() + 8) : 12, hi = S.under ? (S.px >= DARK_X ? CAVE_R - 24 : S.under == 2 ? low_right() : S.radio == 1 ? RADIO_X + RADIO_W - 6 : RADIO_X - 3) : walk_end();
        if (!R.walking) { R.walking = 1; R.walk_start = R.now; }
        R.chop = -1;
        S.face = (int8_t)dir;
        R.pxf += dir * (int32_t)dt * TUN.walk_speed * tired_pct() / 100 * ski_pct() / 100 * run_pct() / 100;   /* 23: ~90 px per second; slower when tired */
        if (running() && R.pxf > lo << 8 && R.pxf < hi << 8) S.energy = imax(imax(0, TUN.run_stop) * ENERGY_ONE, S.energy - (int32_t)dt * (TUN.run_energy * ENERGY_ONE / 1000));
        if (R.pxf <= lo << 8 || R.pxf >= hi << 8) R.auto_dir = 0;
        R.pxf = iclamp(R.pxf, lo << 8, hi << 8);
        S.px = (int16_t)(R.pxf >> 8);
        int area = S.under ? 0 : S.px < BOG_W ? 4 : S.px < RIVER_X ? 5 : S.px < OLD_X ? 6 : S.px < WEST ? 3 : S.px < OFS ? 1 : on_black(S.px) ? 9 : S.px >= DARKER_X ? 8 : S.px >= DARK_X + 70 ? 7 : S.px >= FAR_X ? 2 : 0;
        int by = !S.under && iabs(S.px - BOAT_X) <= 12;      /* a hint each time you come to it */
        if (by && !R.at_boat) { say("A BOAT, SNOWED IN TILL SPRING"); R.boat_ms = R.now | 1; }
        if (R.boat_ms && (int32_t)(R.now - R.boat_ms) > 3000) R.boat_ms = 0;
        R.at_boat = (uint8_t)by;
        int end = !S.under && S.px >= walk_end() - 12;
        if (end && !R.at_end) say(has_lamp() ? "NO WAY ON FROM HERE" : "TOO DARK TO GO ON. YOU NEED A LIGHT");
        R.at_end = (uint8_t)end;
        if (area != R.area && !by && !R.boat_ms) {                         /* the old forest begins by the boat: its name after the hint */
            if (area == 1) say("DEEP WOODS: PINE AND BIRCH");
            else if (area == 2) say("FAR ICE: BIGGER FISH");
            else if (area == 3) say("OLD FOREST: BIG SPRUCES");
            else if (area == 4) say("THE BOG: WARM PEAT, NO SNOW");
            else if (area == 6 && salmon_here() && lv(S.fish_xp) < TUN.salmon_lv) { SB b = sb(R.msg, sizeof R.msg); ss(&b, "A SALMON! IT NEEDS FISHING "); si(&b, TUN.salmon_lv); }
            else if (area == 6) say(salmon_here() ? "A SALMON IS IN THE RIVER!" : "THE RIVER: TROUT UNDER THE ICE");
            else if (area == 5) say("MIXED WOODS: SPRUCE, BIRCH, PINE");
            else if (area == 7) say("THE DARK FOREST. KEEP CLOSE");
            else if (area == 8 && R.area != 9) say("THE DARKEST FOREST. HEADLAMP ON");
            else if (area == 9) {
                static const uint16_t SFX_ICE[] = {180, 40, 120, 60, 84, 160, 0, 70, 70, 260};   /* the ice groans under you */
                SFX(SFX_ICE);
                if (black_ok()) say(wels_hour(wx_now()) ? "A WELS IS IN THE RIVER! SET A LINE" : "THE BLACK RIVER. SOMETHING HUNTS UNDER THE ICE");
            }
            R.area = (uint8_t)area;
        }
        if (R.chop_to && (dir < 0 ? px() <= to : px() >= to)) { if (R.chop_to == TO_WILLOW) willow_start(); else if (R.chop_to >= TO_IRON) iron_start(R.chop_to - TO_IRON); else chop_start(R.chop_to - 1); }
    } else {
        R.walking = 0;
    }

    if (pr & BTN_A) press_a();
    if (pr & BTN_UP) press_up();
    if (pr & BTN_DOWN) press_down();
    if (pr & BTN_B) press_b();
}

FAST_CODE
/* ------------------------------------------------------------------ drawing */
static int cam;

static int anim_at(const Sprite *s, uint32_t start, int pct)
{
    uint32_t f = (R.now - start) * (uint32_t)imax(10, pct) / 100 / (s->ms ? s->ms : 100);
    if (s->loop) return (int)(f % s->frames);
    return (int)imin((int)f, s->frames - 1);
}
static int anim_frame(const Sprite *s, uint32_t start)
{
    uint32_t f = (R.now - start) / (s->ms ? s->ms : 100);
    if (s->loop) return (int)(f % s->frames);
    return (int)imin((int)f, s->frames - 1);
}
/* View (tune.h "View"): the picture is drawn view_lift rows lower, with new sky on top,
 * and picture rows view_cut_y .. view_cut_y + view_cut_h - 1 are left out (a lower bunker,
 * a shallower lake). Every world y in this file is a picture row; vy() turns it into a
 * screen row. Sprites keep their bottom edge on the mapped row, so things standing on a
 * floor stay on it whatever the cut. The snow lies EARTH_H rows lower still and as many rows of
 * earth from EARTH_Y on are left out, so everything from there down is where it was. */
static int view_cut_h(void) { return imax(0, TUN.view_cut_h); }
static int vy(int y)
{
    int c = iclamp(y - TUN.view_cut_y, 0, view_cut_h());
    return y + LIFT - c - iclamp(y - EARTH_Y, 0, EARTH_H);
}
__attribute__((noinline)) static int vy_row(int y) { y -= LIFT; if (y >= EARTH_Y) y += EARTH_H; return y < TUN.view_cut_y ? y : y + view_cut_h(); }   /* back: the picture row at a screen row */
static int earth(int y) { return y < EARTH_Y ? y : y + EARTH_H; }   /* the row as deep under the snow as y would be with no earth left out */
static void spr_world(const Sprite *s, int f, int wx, int wy, int flip)
{
    int top = wy < EARTH_Y && wy + s->h > EARTH_Y;         /* from over the snow or the ice to under it, like a hole or the cave's roof: it keeps to the snow */
    if (EARTH_H && top && wy + s->h < 66) gfx_clip_y1 = vy(62) + 3;   /* a hole in the ice, which lost 2 rows there: no deeper under it than before */
    gfx_sprite(s, f, wx - cam, top ? vy(wy) : vy(wy + s->h) - s->h, flip);
    gfx_clip_y1 = 0x7fff;
}
/* Fish in the water (Silver: "blend them in, not stickers"): every colour pulled toward the
 * lake's teal, more the deeper they swim (tune fish_tint / fish_tint_deep, % of the way). */
static uint8_t pal_near(int r, int g, int b)            /* the palette's colour closest to this one */
{
    int best = 1 << 30, n = 0;
    for (int k = 0; k < PAL_COLOURS; k++) {
        uint32_t q = PALETTE_RGB[k];
        int dr = (int)(q >> 16 & 255) - r, dg = (int)(q >> 8 & 255) - g, db = (int)(q & 255) - b;
        int d = 2 * dr * dr + 4 * dg * dg + db * db;
        if (d < best) { best = d; n = k; }
    }
    return (uint8_t)n;
}
static uint8_t pal_mix(int c, uint32_t to, int pct)     /* colour c pulled pct % of the way to an RGB colour */
{
    int o[3];
    for (int i = 0; i < 3; i++) {
        int a = (int)(PALETTE_RGB[c] >> (16 - 8 * i) & 255), b = (int)(to >> (16 - 8 * i) & 255);
        o[i] = a + (b - a) * pct / 100;
    }
    return pal_near(o[0], o[1], o[2]);
}
static uint8_t water_lut[2][256];
static void water_lut_init(void)
{
    for (int m = 0; m < 2; m++)                            /* toward the lake's middle teal */
        for (int c = 0; c < 256; c++) water_lut[m][c] = c < PAL_COLOURS ? pal_mix(c, 0x174554, m ? TUN.fish_tint_deep : TUN.fish_tint) : (uint8_t)c;
}
static const uint8_t *water_map(int row)   /* how a sprite's colours look at this row of the water */
{
    static int ready, a0 = -1, a1 = -1;
    if (!ready || a0 != TUN.fish_tint || a1 != TUN.fish_tint_deep) { water_lut_init(); ready = 1; a0 = TUN.fish_tint; a1 = TUN.fish_tint_deep; }
    return water_lut[row >= TUN.fish_deep_row];
}
static void spr_water(const Sprite *s, int f, int wx, int wy, int flip)
{
    if (on_black(wx + s->fw / 2)) { gfx_sprite(s, f, wx - cam, vy(wy + s->h / 2) - s->h / 2, flip); return; }   /* no teal there: black_light. By its middle: the wels is tall */
    gfx_sprite_parts(s, 0, (const uint8_t (*)[256])water_map(wy + s->h / 2), f, wx - cam, vy(wy + s->h) - s->h, flip, 1);
}
/* Draw with the sprite's anchor (ax, ay) at world point wx, wy; empty sprites draw nothing. */
static void spr_anchor(const Sprite *s, int f, int wx, int wy, int flip)
{
    if (!s->frames) return;
    spr_world(s, f, wx - (flip ? s->fw - 1 - s->ax : s->ax), wy - s->ay, flip);
}
/* Out and back over d px in period_ms, where it is at time t (R.now or later); returns 1 on the way back. */
static int pingpong(uint32_t t, uint32_t period_ms, int d, int *off)
{
    uint32_t ph = t % period_ms, half = period_ms / 2;
    int back = ph >= half;
    *off = back ? (int)((period_ms - ph) * (uint32_t)d / half) : (int)(ph * (uint32_t)d / half);
    return back;
}
/* -amp..amp and back over period ms */
static int sway(uint32_t period, int amp, uint32_t phase)
{
    int p = (int)((R.now + phase) % period), h = (int)period / 2;
    return (p < h ? p : (int)period - p) * 4 * amp / (int)period - amp;
}
/* Light in the water (Silver): a soft shaft under every open hole that sways and
 * shimmers (only under holes, Silver). gfx_shaft lights water colours only. */
static void water_light(void)
{
    if (!TUN.water_light) return;
    int top = vy(62), h = vy(150) - top;
    for (int i = 0; i < S.nholes; i++) {
        int x = S.holes[i].x - cam;
        if (half_drilled(i)) continue;
        if (x < -40 || x > SCREEN_W + 40) continue;
        gfx_shaft(x, top, h, 8, 36, sway(4300, 6, (uint32_t)i * 900), TUN.water_light * 3 / 2, R.now + (uint32_t)i * 700, cam);
    }
}
/* Life in the water (Silver: more pleasing water): specks drifting slowly and bubbles rising
 * from the bottom, placed per 320 px of world so they stay put as you walk. Dots only show
 * on water pixels, so they stop at the ice and the lake bed by themselves. */
static void water_life(void)
{
    if (!TUN.water_life) return;
    int top = vy(60), bot = vy(170), span = bot - top;
    for (int tile = cam / 320; tile <= (cam + SCREEN_W) / 320; tile++) {
        for (int i = 0; i < 10; i++) {                       /* current: faint streaks gliding along */
            uint32_t h = hash32((uint32_t)tile * 389u + (uint32_t)i * 71u + 11u);
            int len = 5 + (int)(h % 9), sp = 45 + (int)(h >> 8) % 50;       /* ms per px */
            int x = tile * 320 + (int)((h >> 4) + R.now / (uint32_t)sp) % 320 - cam;
            int y = top + 4 + (int)((h >> 12) % (uint32_t)(span - 8)) + sway(7000 + h % 5000, 2, h);
            for (int k = 0; k < len; k++)
                if (k > 1 && k < len - 2 ? 1 : !((x + k) & 1)) gfx_water_dot(x + k, y, 1 + (k > 2 && k < len - 3));   /* soft ends */
        }
        for (int i = 0; i < 26; i++) {                       /* specks: sink slowly, carried by the current */
            uint32_t h = hash32((uint32_t)tile * 977u + (uint32_t)i * 131u + 7u);
            int x = tile * 320 + (int)((h % 320) + R.now / (140 + h % 120)) % 320 + sway(5000 + h % 3000, 3, h) - cam;
            int y = top + (int)((h >> 9) + R.now / (260 + h % 200)) % span;
            gfx_water_dot(x, y, 1 + (int)(h >> 30 & 1));
        }
        for (int i = 0; i < 18; i++) {                       /* glints just under the ice, coming and going */
            uint32_t h = hash32((uint32_t)tile * 151u + (uint32_t)i * 17u + (uint32_t)(R.now / 600 + i) / 3u);
            int x = tile * 320 + (int)(h % 320) - cam, y = top + (int)((h >> 10) % 6);
            gfx_water_dot(x, y, 1); gfx_water_dot(x + 1, y, 1);
        }
        for (int i = 0; i < 6; i++) {                        /* bubbles: one rises every few seconds */
            uint32_t h = hash32((uint32_t)tile * 613u + (uint32_t)i * 29u + 3u);
            uint32_t per = 5000 + h % 4000, ph = (R.now + h) % (per * 3 / 2);
            if (ph >= per) continue;                            /* rests a third of the time */
            int x = tile * 320 + (int)(h % 300) + 10 - cam + ((int)(ph / 400) & 1);
            int y = bot - (int)(ph * (uint32_t)span / per);
            gfx_water_dot(x, y - 1, 2); gfx_water_dot(x - 1, y, 2); gfx_water_dot(x + 1, y, 2); gfx_water_dot(x, y + 1, 2);
            gfx_water_dot(x - 1, y - 1, 3);                     /* a ring with a bright glint */
        }
    }
}
/* How big a kind is in the water (Silver, Dec 26: true size differences): every fish by its length in cm on one scale, fish_px_m px to
 * the metre. cm 0: the middle of what its kind gets. True up to fish_big_px (Silver, Dec 29: real proportions, the pike was too small); of what is over a metre only
 * fish_big_pct % counts, and FISH_MAX is as long as the pictures get: only salmon, wels and trophies are that long.
 * Nothing goes under FISH_MIN px, or a ruff is no longer a fish. The pictures (art/png/fish) are drawn for these numbers. */
#define FISH_MIN 9
#define FISH_MAX 110
static int hook_len(int f, int cm)                         /* px */
{
    int lo, hi, big = TUN.fish_big_px;
    fish_cm_range(fish_ok(f), &lo, &hi);
    int len = imax(FISH_MIN, ((cm > 0 ? cm : (lo + hi) / 2) * TUN.fish_px_m + 50) / 100);
    return imin(FISH_MAX, len > big ? big + (len - big) * TUN.fish_big_pct / 100 : len);
}
static int swim_cm(int f, uint32_t seed)                   /* any length its kind is caught at, always the same one for the same fish (Silver, Dec 28: sizes as they really are); most are middling, as in a lake: the mean of two */
{
    int lo, hi;
    fish_cm_range(fish_ok(f), &lo, &hi);
    uint32_t n = (uint32_t)(hi - lo + 1);
    return lo + (int)((hash32(seed) % n + hash32(seed ^ 32464u) % n) / 2);
}
/* While a fish is on the kirp, those near it are only half there, so you see which is yours */
#define FIGHT_CLEAR 80
#define BLACK_D 134
static int black_in(int d);
static int16_t bed_y[SCREEN_W];
#include "fish.inc"      /* they swim, turn, fight and flop by themselves */

/* The live bait on an und (Silver: the actual small fish): hooked through the back, it swims to and
 * fro as far as the line lets it and tugs now and then. With a big fish near (scared) it pulls away
 * from it and trembles (2: that one comes from the right). cm: its length, 0 = not known. Draws the line down from the tip-up too, its end leaning after the fish; returns its x. */
__attribute__((noinline)) static int draw_bait_fish(int kind, int cm, int hx, int end, uint32_t seed, int scared)
{
    uint32_t t = R.now + seed * 1733u, leg = t / 2600u;
    int in = (int)(t % 2600u), back = (int)(leg & 1), tug = hash32(leg + seed) % 3 == 0 && in > 1400 && in < 2000;
    int dx = -4 + imin(8, in / 160);                       /* turns, then swims across to the other side */
    if (tug) dx += (in / 100) & 1 ? 2 : 1;
    if (back) dx = -dx;
    int dy = (int)(t / 650u & 1);
    if (scared) { back = scared == 2; dx = 4 + (int)(R.now / 90 & 1); if (back) dx = -dx; dy = (int)(R.now / 130 & 1); }
    for (int y = 65; y < end; y++) gfx_rect(hx + dx * imax(0, y - (end - 14)) / 14 - cam, vy(y), 1, 1, C_I);
    int len = imax(hook_len(kind, cm) * iclamp(TUN.bait_fish_pct, 20, 100) / 100, FISH_MIN);   /* Silver (Dec 23): a bit smaller than its own kind swimming free */
    fish_bait(fish_ok(kind), len, hx + dx, end + dy + fish_half(fish_ok(kind), len), back, scared ? 9999 : in, scared ? 2 : tug, seed);
    return hx + dx;
}
/* A fish that lives in d px of water from x on (Silver: "not all the same direction", "speed as well"), in its own way: see fish.inc.
 * A school shares a seed so it turns together; every fish still has its own size (from its x). */
static void swim(int kind, int x, int y, int d, uint32_t seed)
{
    sw_swim(kind, x, y, d, seed, hook_len(kind, swim_cm(kind, seed + (uint32_t)x * 2654435761u)));
}
/* A fish at the hook: its mouth at mx, looking right (flip: left), its middle at row y. cm: its length, 0 = not known yet; on: it has the hook in it */
static void fish_at(int kind, int cm, int mx, int y, int flip, int mine, int on)
{
    fish_hang(fish_ok(kind), hook_len(kind, cm), mx, y, flip, mine, on);
}
/* A fish on the line, lying as fish_pose() has it: its mouth at mx and screen row y.
 * hole: 0 = it stays under the ice, else the x of the hole it comes up through, and it is seen in it and over the ice. */
static void draw_hooked(int f, int cm, int mx, int y, int shake, int hole)
{
    fish_hooked(fish_ok(f), hook_len(f, cm), mx - cam, y, shake, hole);
}
#define FLOP_MIN 20                        /* px: no landed fish is drawn smaller */

/* New sky above the picture: its top rows are a B2/K dither, so carry that on and fade it
 * to plain black over view_sky_fade rows. d = rows above the picture (1..). Stars: draw_stars. */
static uint8_t sky_px(int wx, int d)
{
    static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    int fade = imax(1, TUN.view_sky_fade);
    int lvl = d >= fade ? 0 : 11 * (fade - d) / fade;      /* picture top is ~11/16 B2 */
    return BAYER[d & 3][wx & 3] < lvl ? C_B2 : C_K;
}


static const Sprite *pile_spr(int k)
{
    int f = item_fish(k);
    static const Sprite *const PILE[NFISH] = {&SPR_a_pile_perch, &SPR_a_pile_perch, &SPR_a_pile_pike, &SPR_a_pile_trout,
        &SPR_a_pile_roach, &SPR_a_pile_burbot, &SPR_a_pile_ruff, &SPR_a_pile_bream, &SPR_a_pile_zander, &SPR_a_pile_grayling, &SPR_a_pile_salmon, &SPR_a_pile_whitefish, &SPR_a_pile_ide, &SPR_a_pile_asp, &SPR_a_pile_eel, &SPR_a_pile_wels};
    return PILE[fish_ok(f)];
}

/* A fish hung by the head from a line, x its middle, y the screen row under the line: in the kind's colours,
 * golden once dry, brown once smoked. */
/* Its back and belly */
static const uint8_t *hung_col(int k)
{
    static const uint8_t COL[NFISH][2] = {{C_G1, C_Y}, {C_G1, C_Y}, {C_G2, C_G1}, {C_M, C_O}, {C_I, C_S}, {C_M, C_Y}, {C_M, C_G1},
                                          {C_B1, C_I}, {C_B1, C_S}, {C_B1, C_L}, {C_I, C_O}, {C_L, C_W}, {C_L, C_S}, {C_B1, C_S}, {C_G2, C_Y}, {C_B2, C_L}};
    static const uint8_t DONE[2][2] = {{C_O, C_Y}, {C_O, C_M}};
    return is_raw(k) ? COL[fish_ok(item_fish(k))] : DONE[is_smoked(k)];
}
static void draw_hung(int k, int x, int y)
{
    static const char FISH[9][6] = {".KBK.", "KeBBK", "KaBBK", "KaaBK", "KaaBK", ".KaB.", "..K..", ".BKB.", "B...B"};   /* back, belly, eye */
    const uint8_t *c = hung_col(k);
    for (int v = 0; v < 9; v++)
        for (int u = 0; u < 5; u++) {
            char q = FISH[v][u];
            if (q != '.') gfx_rect(x - 2 + u - cam, y + v, 1, 1, q == 'K' ? C_K : q == 'e' ? C_W : c[q == 'a']);
        }
}
/* The two lines over the stove and the fish on them, 6 on each. Drawn in screen rows from the line down: the
 * picture's rows under it are partly cut out (vy). */
static void draw_dry_lines(void)
{
    enum { HALF = 27 };
    if (DRY_CX + HALF < cam || DRY_CX - HALF > cam + SCREEN_W) return;
    for (int l = 0; l < 2; l++) {
        int y0 = vy(78) + l * 11;
        for (int d = -HALF; d <= HALF; d++) gfx_rect(DRY_CX + d - cam, y0 + (iabs(d) < 16), 1, 1, iabs(d) == HALF ? C_L : C_O);
        for (int i = l * 6; i < S.ndry && i < l * 6 + 6; i++) {
            int d = -23 + i % 6 * 9;
            draw_hung(S.dry[i].k, DRY_CX + d, y0 + 1 + (iabs(d) < 16));
        }
    }
}
static int smoking(void) { return hung_wait(S.smoke, S.nsmoke) > 0; }
/* The fire in the smoke sauna's stove, while there is raw fish on the lines or the stones are hot; those glow then. */
static int sauna_fire(void) { return S.sroom == 1 && (S.sauna || smoking()); }
/* The fish on the smoke sauna's lines, those by the stove first. The lines are in the picture
 * (draw_smoke in art/bunker.py): x in the room and the row under the line there. */
static void draw_smoke_lines(void)
{
    static const uint8_t AT[MAX_SMOKE][2] = {{10, 178}, {18, 179}, {26, 179}, {34, 179}, {42, 178}, {9, 169}, {17, 170}, {25, 171}, {33, 171},
                                             {41, 171}, {50, 170}, {58, 169}};   /* the lantern hangs at 68 */
    for (int i = 0; i < S.nsmoke && i < MAX_SMOKE; i++) draw_hung(S.smoke[i].k, SAUNA_X + AT[i][0], vy(AT[i][1]));
}

/* The spoon lures you have (Silver, Dec 27), on the string in the workshop's picture (draw_workshop in art/bunker.py), the plainest
 * first; a loop waits for each one you don't have. */
static void draw_lures(void)
{
    if (S.rooms <= RM_SHOP) return;
    int x = room_x(RM_SHOP) + 11;
    for (int t = 0; t < NLT; t++) spr_world(&SPR_a_lures, lure_have(t) ? t : NLT, x + t * 5, 93, 0);
}

/* The sled, its rope to the right or the left. With all its upgrades it has iron runners and bands (Silver, Dec 30; art/scripts/sled.py) */
static const Sprite *sled_spr(int right) { return S.tier[UP_SLED] >= NSLED ? (right ? &SPR_sled4_r : &SPR_sled4_l) : right ? &SPR_sled_r : &SPR_sled_l; }

/* The sled stays on the snow when you go into the bog (Silver, Dec 30): at SLED_STOP, between the first two trees of the mixed woods, so you don't stand on it
 * while you chop them. Coming out you walk past it and it follows again. Only the picture: birch cut in the bog still goes on it. */
#define SLED_STOP (MIX_X + 44)
static int sled_x(int x) { return S.face > 0 ? x - (R.chop >= 0 ? 30 : 28) : x + (R.chop >= 0 ? 12 : 10); }   /* its left edge, pulled behind you */
static int sled_left(int x) { return !S.under && sled_x(x) < SLED_STOP; }

/* The catch on the sled: up to 3 raw fish piled like the logs, on top of them. x: left of the pile,
 * base: the world row the pile rests on. */
static void draw_sled_fish(int x, int base)
{
    static const int8_t dx[3] = {0, 3, 1};
    int n = 0;
    for (int i = 0; i < S.npack && n < 3; i++) {
        int k = S.pack[i].k;
        if (!is_raw(k)) continue;
        const Sprite *f = pile_spr(k);
        base -= n ? 3 : 0;          /* each fish lies 3 rows up on the one below */
        spr_world(f, 0, x + dx[n], base - f->h, n & 1);
        n++;
    }
}

/* Flickering light in the bunker (gfx_light over what is drawn, the angler too). The art
 * (art/bunker.py) has each light baked in; this moves it a little around that, in 1/64
 * steps of SHADE. A cold stove darkens its corner instead. Picture x, row, radius. */
enum { L_LAMP, L_CANDLE, L_STOVE, L_EMBER, L_FORGE };
#define RM_RADIO_L 99                 /* a light of the radio room (S.radio, not S.rooms) */
#define RM_AQUA_L 97
#define RM_ALTAR_L 96
#define RM_WORMS_L 95
#define RM_SAUNA_L 94
#define RM_SMITH_L 93
static const struct { int16_t x, y; uint8_t r, kind; int8_t room; } LIGHTS[] = {
    {377, 140, 84, L_STOVE, -1}, {424, 82, 60, L_LAMP, -1}, {491, 80, 60, L_LAMP, -1},
    {310, 81, 60, L_LAMP, RM_SHOP}, {236, 80, 60, L_LAMP, RM_SHED},
    {112, 81, 56, L_LAMP, RM_STILL}, {87, 146, 46, L_EMBER, RM_STILL},
    {522, 79, 56, L_LAMP, RM_RADIO_L},
    {438, 184, 46, L_CANDLE, -1},
    {479, 171, 50, L_LAMP, RM_AQUA_L}, {338, 183, 46, L_CANDLE, RM_ALTAR_L}, {366, 182, 46, L_CANDLE, RM_ALTAR_L},
    {307, 171, 46, L_LAMP, RM_SAUNA_L}, {257, 203, 56, L_EMBER, RM_SAUNA_L},
    {227, 171, 50, L_LAMP, RM_WORMS_L},
    {134, 171, 52, L_LAMP, RM_SMITH_L}, {87, 200, 46, L_EMBER, RM_SMITH_L}, {131, 186, 34, L_FORGE, RM_SMITH_L},
};
static int nhash(uint32_t x)
{
    x *= 0x9E3779B1u; x ^= x >> 15; x *= 0x85EBCA77u; x ^= x >> 13;
    return (int)(x & 127) - 64;
}
/* Smooth noise -64..64 that changes about every `period` ms. */
static int vnoise(uint32_t t, uint32_t period, uint32_t seed)
{
    uint32_t k = t / period;
    int f = (int)(t % period), a = nhash(k * 31u + seed), b = nhash((k + 1) * 31u + seed);
    return a + (b - a) * f / (int)period;
}
static void draw_sauna_fire(void)
{
    int mx = SAUNA_X + 17 - cam;
    if (!sauna_fire() || mx < -60 || mx > SCREEN_W + 60) return;
    static const uint8_t FIRE[4] = {C_R, C_O, C_Y, C_O};
    for (int x = -5; x < 5; x++)
        for (int y = 201; y < 207; y++) {
            int h = nhash(R.now / 110 * 131u + (uint32_t)(x * 17 + y * 7)) + 64;   /* 0..127 */
            if (h < 20 + (y - 201) * 22 - iabs(x) * 6) gfx_rect(mx + x, vy(y), 1, 1, FIRE[(h + y) & 3]);
        }
    if (S.sauna) for (int i = -7; i <= 7; i += 7) gfx_rect(mx + i - 1, vy(193), 2, 1, C_R);
}
/* The smithy's two fires over its cold picture (art/bunker.py draw_smithy): the furnace's white-hot mouth, its slag on the floor, and the hearth's flames. */
static void smith_px(int x, int y, uint8_t c) { gfx_rect(SMITH_X + x - cam, vy(y), 1, 1, c); }
static void draw_smith_fire(void)
{
    if (SMITH_X - cam >= SCREEN_W || SMITH_X + SMITH_W <= cam) return;
    if (smelt_on()) {
        static const uint8_t HEAT[5] = {C_R, C_O, C_Y, C_Y, C_W}, HALF[11] = {2, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5};      /* the arch, rows 197..207 */
        for (int j = 0; j < 11; j++) for (int i = -HALF[j]; i <= HALF[j]; i++) {
            int hot = 9 + j - iabs(i) * 2 + (vnoise(R.now + (uint32_t)(i + 9) * 977u + (uint32_t)j * 353u, 260, (uint32_t)(i * 5 + j)) + 64) / 32;      /* 0..23 */
            int ore = nhash((uint32_t)(i + 7) / 2u * 31u + (uint32_t)j / 2u * 7u + R.now / 2600u) > 40 && j > 2 && j < 9;       /* lumps, dark before the fire */
            smith_px(30 + i, 197 + j, ore ? (hot > 13 ? C_R : C_M) : HEAT[iclamp((hot - 3) / 4, 0, 4)]);
        }
        static const int8_t SLAG[7][2] = {{30, 208}, {31, 208}, {31, 209}, {32, 209}, {33, 209}, {34, 210}, {35, 210}};
        for (int i = 0; i < 7; i++) smith_px(SLAG[i][0], SLAG[i][1] & 255, (R.now / 180u + 7u - (uint32_t)i) % 5u ? C_O : C_Y);
    }
    if (forge_lit()) {
        for (int i = -7; i <= 7; i++) {
            int tall = 9 - i * i / 8 + vnoise(R.now + (uint32_t)(i + 8) * 331u, 150, (uint32_t)(i + 8) / 2u + 60u) / 16;
            for (int j = 0; j < tall; j++) smith_px(74 + i, 187 - j, j * 3 < tall ? (iabs(i) < 4 ? C_W : C_Y) : j * 3 < 2 * tall ? C_Y : j < tall - 1 ? C_O : C_R);
            if (i & 1) smith_px(74 + i, 187, C_O);
        }
        for (int k = 0; k < 3; k++) {                            /* sparks go up and out */
            uint32_t t = (R.now + (uint32_t)k * 430u) % 1300u, h = hash32((R.now + (uint32_t)k * 430u) / 1300u * 3u + (uint32_t)k);
            if (t < 900) smith_px(70 + (int)(h % 9u) + (int)(t / 260u) * (h & 16 ? 1 : -1), 182 - (int)(t / 60u), t < 500 ? C_Y : C_O);
        }
    }
}
/* A little four-point glint that comes and goes: legendary fish and fish luck. */
__attribute__((noinline)) static void glint(int x, int y, uint32_t seed, uint8_t c)
{
    uint32_t t = (R.now + hash32(seed) % 1200u) % 1200u;
    if (t > 420) return;
    gfx_rect(x, y, 1, 1, C_W);
    if (t > 120 && t < 300) { gfx_rect(x - 1, y, 1, 1, c); gfx_rect(x + 1, y, 1, 1, c); gfx_rect(x, y - 1, 1, 1, c); gfx_rect(x, y + 1, 1, 1, c); }
}
/* A legendary fish (k: LEG_FISH index) of a size (leg_size) with its middle at the screen point cx, cy, glinting. */
static const Sprite *const LEG_SPR[3] = {&SPR_a_legend_s, &SPR_a_legend, &SPR_a_legend_b};
__attribute__((noinline)) static void draw_legend(int k, int size, int cx, int cy, int flip, uint32_t seed)
{
    const Sprite *s = LEG_SPR[size];
    int x = cx - s->fw / 2, y = cy - s->h / 2;
    gfx_sprite(s, k * 2 + (int)((R.now + seed * 97u) / (size == 2 ? 260u : 180u) & 1), x, y, flip);
    glint(x + 3 + (int)(hash32(seed + R.now / 1200u) % (uint32_t)(s->fw - 5)), y + 2 + (int)(seed % (uint32_t)(s->h - 4)), seed, C_Y);
}
/* The tank's fish, one of a kind, each on its own row and pace, the big ones slow and behind; bubbles from the boot, and
 * worms sinking when you feed them. */
__attribute__((noinline)) static void draw_tank(void)
{
    int left = TANK_X0 + 1 - cam, wide = TANK_X1 - TANK_X0 - 2, top = vy(TANK_Y0);
    if (left >= SCREEN_W || left + wide < 0) return;
    int fresh = R.splash_at && R.now - R.splash_at < 1500;
    for (int i = 0; i < 4 + fresh * 8; i++) {
        uint32_t per = fresh ? 700 : 3200, t = (R.now + (uint32_t)i * per * 5u / 13u) % per;
        int by = 24 - (int)(t * 21u / per), bx = fresh ? 6 + i * 5 : 45 + (i & 1) * 2 + (int)(t / 260u & 1);
        gfx_rect(left + bx, top + by, 1, 1, i & 1 ? C_S : C_I);
    }
    for (int size = 2; size >= 0; size--)
        for (int k = 0; k < NLEG; k++) {
            if (!S.tank[k] || leg_size(k) != size) continue;
            const Sprite *s = LEG_SPR[size];
            uint32_t h = hash32((uint32_t)(k * 2) + 71u), half = (5200u + h % 4200u) * (size == 2 ? 3u : 2u) / 2u, u = R.now + h % 20000u;
            int back = (int)(u / half & 1), t = imin(1024, (int)(u % half * 1200u / half));      /* rests at each end */
            int e = t * t / 1024 * (3072 - 2 * t) / 1024;
            int x = (back ? 1024 - e : e) * (wide - s->fw) / 1024, y = 3 + k * 5 % 13 * (21 - s->h) / 12 + sway(4200 + h % 1700u, 1, h);
            draw_legend(k, size, left + x + s->fw / 2, top + y + s->h / 2, back, h);
        }
    if (R.act == ACT_FEED) {
        int el = (int)(R.now - R.act_start), n = imin(S.worms, tank_count(1));
        for (int i = 0; i < n; i++) {
            int t = el - 150 - i * 70;
            if (t < 0) continue;
            int fall = t < 200 ? -8 + t * 9 / 200 : 1 + (t - 200) * 20 / 900;      /* quick through the air, slow in the water */
            gfx_sprite(&SPR_a_worm, (int)(R.now / 160u + (uint32_t)i) & 1, left + 5 + i * 10, top + imin(22, fall), i & 1);
        }
    }
}
/* The altar's fire: a low ember, tall and green-gold while the luck lasts; bones fly into it. */
__attribute__((noinline)) static void draw_altar_fire(void)
{
    int cx = ALTAR_CX - cam, by = vy(BOWL_Y);
    if (cx < -40 || cx >= SCREEN_W + 40) return;
    uint32_t el = R.now - R.offer_at;
    int leap = R.offer_at && el > 450 && el < 1700, on = luck_on() && !(R.act == ACT_OFFER && el <= 450);
    for (int i = -3; i <= 3; i++) {
        int hgt = (on ? 8 : 2) - iabs(i) * (on ? 2 : 1) + (leap ? 6 - iabs(i) : 0) + (vnoise(R.now + (uint32_t)(i + 4) * 331u, 140, (uint32_t)i + 40u) + 32) / (on ? 24 : 48);
        for (int y = 0; y < hgt; y++)
            gfx_rect(cx + i, by - y, 1, 1, y * 3 < hgt ? C_W : y * 3 < hgt * 2 ? C_Y : on ? C_G1 : C_R);
    }
    if (on) {
        for (int i = 0; i < 4; i++) {                       /* sparks drift up */
            uint32_t t = (R.now + (uint32_t)i * 430u) % 1700u;
            gfx_rect(cx - 6 + i * 4 + (int)(t / 300u & 1), by - 7 - (int)(t / 130u), 1, 1, i & 1 ? C_Y : C_G1);
        }
        gfx_light(cx, by - 4, 44, 46 + vnoise(R.now, 200, 77) / 3 + leap * 40, ALTAR_X - cam, vy(LOW_CEIL), ALTAR_X + ALTAR_W - cam, vy(LOW_FLOOR + 6));
    }
    if (R.act == ACT_OFFER && el < 500)
        for (int i = 0; i < 3; i++) {                       /* the bones, out of the hand into the bowl */
            int t = (int)el - i * 60;
            if (t < 0 || t > 380) continue;
            int x = cx + 16 - 16 * t / 380, y = by - 6 - 10 * t * (380 - t) / 36100;
            gfx_rect(x, y, 3, 1, C_W); gfx_rect(x - 1 + (t / 60 & 1) * 4, y - 1, 1, 3, C_S);
        }
}
/* The worm bed: the bones not eaten yet (one drawn for every 5), and the grown worms wriggling in the earth, each in its own time. */
__attribute__((noinline)) static void draw_wbed(void)
{
    static const int8_t AT[10][2] = {{21, 5}, {5, 9}, {37, 4}, {30, 10}, {12, 12}, {43, 11}, {13, 4}, {21, 9}, {36, 13}, {3, 4}};
    if (WBED_X >= cam + SCREEN_W || WBED_X + 50 <= cam) return;
    int feed = (S.wgrow + 4) / 5, show = S.wbed <= 10 ? S.wbed : 10;
    for (int i = 0; i < feed && i < 5; i++) {
        int x = WBED_X + 6 + i * 23 % 40 - cam, y = vy(WBED_Y - 2 + (i & 1));
        gfx_rect(x, y, 4, 1, C_W); gfx_rect(x - 1 + (i & 1) * 5, y - 1, 1, 3, C_S);
    }
    for (int i = 0; i < show; i++)
        spr_world(&SPR_a_worm, (int)((R.now + (uint32_t)i * 370u) / (uint32_t)(520 + i * 70) % 2), WBED_X + AT[i][0], WBED_Y + AT[i][1], i & 1);
}
/* The side rooms, over the ground (see AQUA_X), opening column by column while dug. */
__attribute__((noinline)) static void draw_lower_rooms(void)
{
    for (int k = 0; k < NLR; k++) {
        int digging = lroom_digging() == k;
        if (*lroom(k) != 1 && !digging) continue;
        int x = LROOM[k].x - cam;
        if (digging && k == LR_AQUA) gfx_clip_x1 = lroom_face(k) - cam;
        if (digging && k != LR_AQUA) gfx_clip_x0 = lroom_face(k) - cam;
        gfx_sprite(LROOM[k].spr, 0, x, vy(LOW_CEIL), 0);
        gfx_clip_x0 = 0; gfx_clip_x1 = 0x7fff;
        if (digging) continue;
        if (k == LR_AQUA) draw_tank(); else if (k == LR_ALTAR) draw_altar_fire(); else if (k == LR_SAUNA) { draw_smoke_lines(); draw_sauna_fire(); } else if (k == LR_WORMS) draw_wbed(); else if (k == LR_SMITH) draw_smith_fire();
    }
}
/* Clods fly while a side room of the lower floor is dug out. */
static void low_clods(void)
{
    uint32_t el = R.now - R.act_start;
    int k = lroom_digging(), fx = lroom_face(k), dir = k == LR_AQUA ? -1 : 1;
    for (int i = 0; i < 8; i++) {
        uint32_t u = el + (uint32_t)i * 173u, t = u % 640u, h = hash32(u / 640u * 7u + (uint32_t)i);
        int x = fx + dir * (int)((10 + h % 30) * t / 1000), y = LOW_FLOOR - 30 + (int)(h >> 8 & 15) - (int)((40 + (h >> 16 & 31)) * t / 1000) + (int)(t * t / 6000);
        if (y > LOW_FLOOR - 1) y = LOW_FLOOR - 1;
        int sz = 1 + (int)(h >> 28 & 1);
        gfx_rect(x - cam, vy(y), sz, sz, (h >> 24 & 1) ? C_O : C_M);
    }
}
/* Smoke filling the smoke sauna (Silver, Dec 21: no chimney, the room full of smoke). Every
 * pixel of the room is pulled toward a warm smoke grey by a density that moves: it pools
 * under the ceiling and rolls along it, a plume rises from the hearth and spreads out, and
 * two layers of drifting noise (the slow one bending the fast one) make it curl. A fresh
 * billow when a fish is hung (R.smoke_puff). Densities are dithered into SMOKE_N steps of a
 * remap table built from the palette once. Some spills into the woodshed past the post. */
#define SMOKE_N 5
static uint8_t smoke_lut[SMOKE_N][256];
static void smoke_lut_init(void)
{
    static const int T[3] = {132, 114, 100};               /* smoke, lit warm by the hearth */
    for (int m = 0; m < SMOKE_N; m++) {
        int a = 13 * (m + 1);                              /* 13 .. 65 % of the way */
        for (int c = 0; c < 256; c++) {
            uint32_t v = PALETTE_RGB[c];
            int r = v >> 16 & 255, g = v >> 8 & 255, b = v & 255;
            int wr = r + (T[0] - r) * a / 100, wg = g + (T[1] - g) * a / 100, wb = b + (T[2] - b) * a / 100, best = 1 << 30;
            smoke_lut[m][c] = (uint8_t)c;
            if (c >= PAL_COLOURS) continue;
            for (int k = 0; k < PAL_COLOURS; k++) {
                uint32_t q = PALETTE_RGB[k];
                int dr = (int)(q >> 16 & 255) - wr, dg = (int)(q >> 8 & 255) - wg, db = (int)(q & 255) - wb;
                int d = 3 * dr * dr + 4 * dg * dg + 2 * db * db;
                if (d < best) { best = d; smoke_lut[m][c] = (uint8_t)k; }
            }
        }
    }
}
/* Value noise 0..255 at x, y in 1/256 cells, smoothed between lattice points. */
static __attribute__((noinline)) int vnoise2(int x, int y)
{
    int ix = x >> 8, iy = y >> 8, fx = x & 255, fy = y & 255;
    fx = fx * fx * (768 - 2 * fx) >> 16; fy = fy * fy * (768 - 2 * fy) >> 16;
    #define VN_H(i, j) ((int)(hash32((uint32_t)(i) * 73856093u ^ (uint32_t)(j) * 19349663u) & 255))
    int a = VN_H(ix, iy), b = VN_H(ix + 1, iy), c = VN_H(ix, iy + 1), d = VN_H(ix + 1, iy + 1);
    #undef VN_H
    int top = a + ((b - a) * fx >> 8), bot = c + ((d - c) * fx >> 8);
    return top + ((bot - top) * fy >> 8);
}
/* 256..0: a fresh billow, fading over ms */
static int smoke_puff_at(uint32_t at, uint32_t ms) { return at && R.now - at < ms ? 256 - (int)((R.now - at) * 256u / ms) : 0; }
/* rx, w: the room; spill: px past its right post; top..bottom: under the ceiling beam .. floor; hearth: its x in
 * the room; thick: more smoke everywhere, 256 = twice as much. */
__attribute__((noinline)) static void smoke_room(int rx, int w_, int spill, int top, int bottom, int hearth, int thick)
{
    static const uint8_t B[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    if (TUN.smoke_room_pct <= 0) return;
    int xa = imax(0, rx + 4 - cam), xb = imin(SCREEN_W, rx + w_ + spill - cam);
    if (xa >= xb) return;
    static int ready;
    if (!ready) { smoke_lut_init(); ready = 1; }
    const int hx = rx + hearth;
    uint32_t t = R.now;
    int amt = TUN.smoke_room_pct * (256 + thick) / 256, puff = imin(256, thick * 4);
    int ty1 = (int)(t / 9u), ty2 = (int)(t / 4u), tx1 = (int)(t / 14u), tx2 = (int)(t / 6u);
    for (int sy = imax(0, vy(top)); sy < imin(SCREEN_H, vy(bottom)); sy++) {
        int y = vy_row(sy);
        /* thick under the ceiling, thinning toward the floor: 0..256 */
        int up = iclamp((bottom - y) * 256 / (bottom - top), 0, 256);
        int base = 24 + up * up / 256 * 150 / 256;
        uint8_t *row = g_fb + sy * SCREEN_W;
        for (int sx = xa; sx < xb; sx++) {
            int x = sx + cam, d;
            /* slow warp, then the fast curls it bends; everything rises and drifts right */
            int w = vnoise2((x * 256 - tx1 * 16) / 22, (y * 256 + ty1 * 16) / 18) - 128;
            int n = vnoise2((x * 256 - tx2 * 16 + w * 48) / 10, (y * 256 + ty2 * 16 + w * 36) / 7);
            int c = iclamp((n - 64) * 2 + w / 2, 0, 300);      /* wisps and clear pockets */
            d = base * c / 256;
            /* the plume over the hearth: a wavering column that widens as it rises */
            int ph = bottom - 12 - y;
            if (ph > -6) {
                int cx = hx + (vnoise2(y * 256 / 10 + ty2 * 4, 77 * 256) - 128) * (6 + ph / 6) / 128;
                int wid = 5 + imax(0, ph) / 3, dx = x - cx; if (dx < 0) dx = -dx;
                if (dx < wid) d += (wid - dx) * (70 + puff / 3) / wid * (64 + c) / 256;
            }
            /* along the ceiling it rolls in a band, frayed at its lower edge */
            int band = top + 10 + (w >> 4);
            if (y < band) d += (band - y) * (20 + (c >> 3)) / 10;
            /* soft, ragged walls: thin at the beam and the left post, spills thin past the right one */
            int ragged = (n >> 6);                                 /* 0..3 */
            if (y < top + 4) d = d * (1 + y - top + ragged) / 8;
            int fl = x - (rx + 4) - ragged, fr = rx + w_ + spill - x;
            if (fl < 8) d = fl <= 0 ? 0 : d * fl / 8;
            if (!spill && fr < 8) d = d * fr / 8;
            if (spill && fr <= spill) d = y < top + 24 ? d * fr * (top + 24 - y) / (spill * 24) : 0;
            d = d * amt / 100;
            int l = d * SMOKE_N, li = l >> 8;                  /* dithered into SMOKE_N steps */
            if (((l & 255) >> 4) > B[sy & 3][sx & 3]) li++;
            if (li > SMOKE_N) li = SMOKE_N;
            if (li > 0) row[sx] = smoke_lut[li - 1][row[sx]];
        }
    }
}
/* The smoke sauna's smoke: a billow for each fish hung, a big one for the water on the stones. */
static void smoke_rooms(void)
{
    int hearth = 17;
    if (S.sroom == 1) smoke_room(SAUNA_X, SAUNA_W, 0, LOW_CEIL + 8, LOW_FLOOR, hearth, imax(smoke_puff_at(R.smoke_puff, 6000) / 4, smoke_puff_at(R.steam_at, 9000) * 5 / 2));
}
/* Does the fire of this light burn now? */
static int ember_lit(int k, int rm) { return k == L_FORGE ? forge_lit() : rm == RM_SMITH_L ? smelt_on() : rm == RM_STILL ? still_on() : sauna_fire(); }
/* Is the room dug? A room number, -1 = the core, or RM_*_L: the radio room and the lower floor */
static int room_there(int rm)
{
    switch (rm) {
    case RM_AQUA_L: return S.aqua == 1;
    case RM_ALTAR_L: return S.altar == 1;
    case RM_WORMS_L: return S.wroom == 1;
    case RM_SMITH_L: return S.smithy == 1;
    case RM_SAUNA_L: return S.sroom == 1;
    case RM_RADIO_L: return S.radio == 1;
    default: return rm < S.rooms;
    }
}
/* The angler's shadow in the bunker (Silver, Dec 24): on the back wall, pushed away from the lamps and the fire (the
 * near ones count most), and on the floor under the feet. Drawn before the angler; f, sx, sy, flip as the sprite's. */
static void draw_shadow(const Sprite *a, int f, int sx, int sy, int flip, int x, int top)
{
    enum { MW = 48, MH = 48 };
    static uint8_t mask[MW * MH];
    if (TUN.shadow_max <= 0 || a->fw > MW || a->h > MH) return;
    int low = S.under == 2, sum = 0, w = 0, floor = vy(low ? LOW_FLOOR : 152);
    for (int i = 0; i < (int)(sizeof LIGHTS / sizeof LIGHTS[0]); i++) {
        int d = x - OFS - LIGHTS[i].x, k = LIGHTS[i].kind;
        if ((LIGHTS[i].y > 158) != low || !room_there(LIGHTS[i].room) || iabs(d) > 120) continue;
        if ((k == L_STOVE && S.stove <= 0) || (k >= L_EMBER && !ember_lit(k, LIGHTS[i].room))) continue;
        int g = LIGHTS[i].r * (k == L_LAMP ? 300 : 1000) / (d * d + 300);   /* a lamp overhead throws less of it on the wall than a fire */
        sum += g * iclamp(d, -40, 40); w += g;
    }
    int dx = w ? sum * TUN.shadow_max / (w * 14) : 0;
    dx = iclamp(dx, -TUN.shadow_max, TUN.shadow_max);
    mset(mask, GFX_KEY, sizeof mask);
    gfx_sprite_into(mask, MW, MH, a, f, 0, 0, flip);
    for (int j = -2; j < a->h; j++) {
        int y = sy + j - 1;
        if (y < 0 || y >= floor) continue;                       /* the wall ends at the floor */
        for (int i = -2; i < a->fw + 2; i++) {
            static const int8_t NEAR[9][2] = {{0, 0}, {-2, 0}, {2, 0}, {0, -2}, {0, 2}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
            int q = sx + i + dx, n = 0;
            if (q < 0 || q >= SCREEN_W) continue;
            for (; n < 9; n++) {
                int u = i + NEAR[n][0], v = j + NEAR[n][1];
                if (u >= 0 && u < a->fw && v >= 0 && v < a->h && mask[v * MW + u] != GFX_KEY) break;
            }
            if (n < 9) { uint8_t *c = &g_fb[y * SCREEN_W + q]; *c = SHADE[SHADE_LEVELS - (n ? 1 : 2)][*c]; }   /* a softer edge, 2 px */
        }
    }
    if (top + 40 != (low ? LOW_FLOOR : 152)) return;             /* on the ladder: no feet on the floor */
    static const uint8_t HALF[4] = {7, 10, 10, 7};
    for (int r = 0; r < 4; r++)
        for (int d = -HALF[r]; d <= HALF[r]; d++) {
            int px_ = x + d + dx / 3 - cam, y = floor - 1 + r;
            if (px_ < 0 || px_ >= SCREEN_W || y >= SCREEN_H) continue;
            uint8_t *q = &g_fb[y * SCREEN_W + px_];
            *q = SHADE[SHADE_LEVELS - (iabs(d) < HALF[r] - 2 ? 2 : 1)][*q];
        }
}
static void bunker_lights(void)
{
    int x0 = bunker_left() - 12 - cam, x1 = (S.radio == 1 ? RADIO_X + RADIO_W : CORE_X + 168) - cam, y0 = vy(66), y1 = vy(158);
    for (int i = 0; i < (int)(sizeof LIGHTS / sizeof LIGHTS[0]); i++) {
        int k = LIGHTS[i].kind, r = LIGHTS[i].r, cx = OFS + LIGHTS[i].x - cam;
        int rm = LIGHTS[i].room, lw = LIGHTS[i].y > 158;              /* on the lower floor */
        int lk = rm == RM_AQUA_L ? LR_AQUA : rm == RM_ALTAR_L ? LR_ALTAR : rm == RM_SAUNA_L ? LR_SAUNA : rm == RM_WORMS_L ? LR_WORMS : rm == RM_SMITH_L ? LR_SMITH : -1;
        int lx0 = lk >= 0 ? LROOM[lk].x : LOW_X, lx1 = lx0 + (lk >= 0 ? LROOM[lk].w : LOW_W);
        if (!room_there(rm)) continue;
        if (cx + r < 0 || cx - r >= SCREEN_W) continue;
        uint32_t t = R.now + (uint32_t)i * 7919u;
        int n = (3 * vnoise(t, k == L_LAMP ? 420 : 240, (uint32_t)i) + vnoise(t, 130, (uint32_t)i + 99)) / 4;
        n = n * TUN.flicker_pct / 100;
        int lvl;
        if (k == L_STOVE) lvl = S.stove > 0 ? 12 + n * 28 / 64 : -110;
        else if (k == L_EMBER) lvl = ember_lit(k, rm) ? 40 + n * 26 / 64 : n * 10 / 64;
        else lvl = n * (k == L_CANDLE ? 22 : 16) / 64;
        if (lw) gfx_light(cx, vy(LIGHTS[i].y), r, lvl, lx0 - cam, vy(LOW_CEIL), lx1 - cam, vy(LOW_FLOOR + 6));
        else {
            gfx_light(cx, vy(LIGHTS[i].y), r, lvl, x0, y0, x1, y1);
        }
    }
}

#define GATE_X (DARKER_X - 8)         /* a giant wider than the rest: the old picture ends behind it */
#define DUSK_W 110                    /* px over which the dark forest turns into the darkest */
#define SEAM_W 120                    /* px after DARK_X where the far ice fades into the shore */
#define SEAM_ROW 46                   /* picture rows from here down; only water pixels fade */
/* The lake's and the first river's bottom in every column of the screen, from the picture: the first row under the water. The fish keep over it (fish.inc) */
static int16_t bed_y[SCREEN_W];
static void find_bed(void)
{
    const int low = SCREEN_H - TUN.foot_h - 1, top = vy(62);
    for (int i = 0, y = low; i < SCREEN_W; i++) {
        for (y = imin(low, y + 12); y > top; y--) {        /* the bottom is no steeper than this */
            uint8_t a = g_fb[y * SCREEN_W + i], b = g_fb[(y - 2) * SCREEN_W + i];
            if ((a == C_Q1 || a == C_Q2 || a == C_Q3) && (b == C_Q1 || b == C_Q2 || b == C_Q3)) break;
        }
        bed_y[i] = (int16_t)(y + 1);
    }
}
/* Draw the visible slice of the world from the unpacked picture, strip by strip. */
static void draw_ground(void)
{
    const int stride = SPR_world.w, ph = SPR_world.h;
    const int lift = LIFT, cut_y = TUN.view_cut_y, cut_h = view_cut_h();
    /* Per column: its picture column and, inside the bunker's kept strip, its woods_keep column
     * (-1 outside). Then row by row in memory order: most rows are a plain gather. */
    static int16_t cols[SCREEN_W], kcols[SCREEN_W], acols[SCREEN_W];
    static uint8_t aw[SCREEN_W];
    int si = 0, k_lo = SCREEN_W, k_hi = -1, s_lo = SCREEN_W, s_hi = -1;
    for (int i = 0; i < SCREEN_W; i++) {
        int wx = cam + i;
        while (si < (int)(sizeof SEGS / sizeof SEGS[0]) - 1 && wx >= SEGS[si].x + SEGS[si].w) si++;
        const Seg *g = &SEGS[si];
        int col = g->mirror ? g->src + g->w - 1 - (wx - g->x) : g->src + (wx - g->x);
        cols[i] = (int16_t)col;
        kcols[i] = (int16_t)(g->x != OFS && col >= KEEP_X0 && col < KEEP_X1 ? col - KEEP_X0 : -1);
        if (g->x != OFS && col >= SHORE_X0 && col < SHORE_X0 + SHORE_KW) kcols[i] = (int16_t)(KEEP_W + col - SHORE_X0);   /* past woods_keep: shore_keep */
        if (kcols[i] >= 0) { k_lo = imin(k_lo, i); k_hi = i; }
        /* Silver: the far ice's water met the shore strip at DARK_X in a hard line. Within SEAM_W of
         * it the ice and water rows fade from the far ice into the shore (ordered dither): aw = how
         * much far ice (16 = all), acols = its column carried on */
        aw[i] = 0;
        int d = wx - DARK_X;
        if (d >= 0 && d < SEAM_W) {                              /* the shore strip starts as far ice and turns into shore */
            acols[i] = (int16_t)iclamp(1356 - 1 - d, 0, stride - 1);   /* the far ice carried on, mirrored back */
            aw[i] = (uint8_t)((SEAM_W - d) * 16 / SEAM_W);
            s_lo = imin(s_lo, i); s_hi = i;
        }
    }
    const int seen = iclamp(DARKER_X - 8 - cam, 0, SCREEN_W);   /* from GATE_X on the darkest forest covers it all, but for the row under the bar */
    for (int y = 0; y < SCREEN_H; y++) {
        uint8_t *dst = g_fb + y * SCREEN_W;
        int r = y - lift, sw = y > TUN.hud_h ? seen : SCREEN_W;
        if (!sw) continue;
        if (r < 0) { for (int i = 0; i < sw; i++) dst[i] = sky_px(cam + i, -r); continue; }
        if (r >= EARTH_Y) r += EARTH_H;
        if (r >= cut_y) r += cut_h;
        if (r >= ph) { mset(dst, C_K, SCREEN_W); continue; }
        const uint8_t *src = world_pix + r * stride;
        for (int i = 0; i < sw; i++) dst[i] = src[cols[i]];
        if (s_hi >= 0 && r >= SEAM_ROW) {
            static const uint8_t B[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
            for (int i = s_lo; i <= s_hi; i++)
                if (aw[i] && B[y & 3][(cam + i) & 3] < aw[i]) {   /* water only: the shore's soil and weed stay crisp */
                    uint8_t a = src[acols[i]], c = dst[i];
                    if ((c == C_Q1 || c == C_Q2 || c == C_Q3) && (a == C_Q1 || a == C_Q2 || a == C_Q3)) dst[i] = a;
                }
        }
        if (k_hi >= 0 && r >= ROOM_Y && r < ROOM_Y + KEEP_H) {
            const uint8_t *ks = woods_keep + (r - ROOM_Y) * KEEP_W;
            for (int i = k_lo; i <= k_hi; i++)
                if (kcols[i] >= 0) dst[i] = kcols[i] < KEEP_W ? ks[kcols[i]] : shore_keep[r - ROOM_Y][kcols[i] - KEEP_W];
        }
    }
    find_bed();
}

/* Things buried under the western woods (art/scripts/under.py): x, picture row of the
 * sprite's top. Scenery only. Rows 102..125 are cut from the view and the woodcutting panel
 * covers the rows below, so everything sits in rows 56..101; the snow goes down to 57-59. */
static const struct { int16_t x, y; const Sprite *s; } UNDER[] = {
    {BOG_OLD + 446, 64, &SPR_u_frog}, {BOG_OLD + 120, 92, &SPR_u_sword}, {BOG_OLD + 396, 82, &SPR_u_hoard},
    {MIX_X + 108, 58, &SPR_u_roots}, {MIX_X + 160, 74, &SPR_u_fox}, {MIX_X + 250, 84, &SPR_u_antler},
    {OLD_X + 120, 58, &SPR_u_roots}, {OLD_X + 300, 70, &SPR_u_bear}, {OLD_X + 488, 58, &SPR_u_roots},
};
#define BEAR_I 7

static void draw_under(void)
{
    if (cam < BOG_W) { spr_world(&SPR_bed_bog, 0, 0, 56, 0); spr_world(&SPR_bed_bog_low, 0, 0, 126, 0); }      /* the peat under the bog, in the rows the view keeps (art/scripts/raba.py) */
    for (int i = 0; i < (int)(sizeof UNDER / sizeof UNDER[0]); i++) {
        const Sprite *s = UNDER[i].s;
        int x = UNDER[i].x;
        if (x >= cam + SCREEN_W || x + s->w <= cam) continue;
        spr_world(s, 0, x, UNDER[i].y + (UNDER[i].y < 66 ? EARTH_H : 0), 0);   /* what lies just under the snow keeps its depth */
        if (i == BEAR_I) {                 /* the bear snores: z's drift up out of the den */
            int t = (int)(R.now / 12 % 300);
            gfx_text_shadow(x + 50 + t / 30 - cam, vy(UNDER[i].y + 6) - t / 15, t < 150 ? "z" : "Z", C_S, C_K);
        }
    }
}

/* The western areas' own sky and treeline, over the strip's top rows. */
static void draw_bands(void)
{
    for (int i = 0; i < (int)(sizeof SEGS / sizeof SEGS[0]); i++) {
        const Seg *g = &SEGS[i];
        if (!g->band) continue;
        const Sprite *s = g->band == BAND_BOG ? &SPR_band_bog : g->band == BAND_MIX ? &SPR_band_mix :
                          g->band == BAND_RIVER ? &SPR_band_river : &SPR_band_old;
        if (g->x >= cam + SCREEN_W || g->x + s->fw <= cam) continue;
        spr_world(s, 0, g->x, 0, g->band == BAND_OLD_FLIP);
    }
}

/* The interface is of wood (ui.inc). WOODEN: letters and gfx_rect in its colours; UNWOOD: a picture inside it, in the colours it has */
#define WOODEN(...) do { const uint8_t *was_ = ui_look(1); __VA_ARGS__; gfx_inks = was_; } while (0)
#define UNWOOD(...) do { const uint8_t *was_ = gfx_inks; gfx_inks = 0; __VA_ARGS__; gfx_inks = was_; } while (0)
static const uint8_t *ui_look(int on);
static void ui_rect(int x, int y, int w, int h, uint8_t c);
static void ui_box(int x, int y, int w, int h, uint8_t bg, uint8_t border);
static void ui_gauge(int x, int y, int w, int h, int fill, uint8_t c);
static void ui_tag(int x, int y, int w, int h, int on, int hot, int pct, uint8_t c);
static void ui_top(void);
static void ui_slot(int x, int y, int w, int h, int sel);
static int ui_cap(int x, int y, const char *t);
static void ui_hint(int xr, int y, const char *h);
static void ui_stores(int x, int y);
static void draw_box(int x, int y, int w, int h, uint8_t bg, uint8_t border) { ui_box(x, y, w, h, bg, border); }
static void draw_bar(int x, int y, int w, int h, int pct, uint8_t fill) { ui_gauge(x, y, w, h, (w - 2) * iclamp(pct, 0, 100) / 100, fill); }

/* One potato: an oval w x h (outline included) with a light top-left, a shaded underside and
 * an eye or two, at screen x, y (top-left). v varies the eyes and the lean. */
static void draw_potato(int x, int y, int w, int h, int v)
{
    int rx2 = w * w, ry2 = h * h;                      /* in half-pixel units: (2dx/w)^2 + (2dy/h)^2 <= 1 */
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int dx = 2 * i + 1 - w, dy = 2 * j + 1 - h;
            if (dx * dx * ry2 + dy * dy * rx2 > rx2 * ry2) continue;
            int ex = dx + (dx > 0 ? 2 : -2), ey = dy + (dy > 0 ? 2 : -2);
            int edge = ex * ex * ry2 + dy * dy * rx2 > rx2 * ry2 || dx * dx * ry2 + ey * ey * rx2 > rx2 * ry2;
            uint8_t c = edge ? C_K : (dx + dy < -w / 2) ? C_Y : (dx + dy > w / 2 + 1) ? C_M : C_O;
            if (!edge && w > 4 && ((i == 1 + (v % 2) && j == h / 2) || (i == w - 2 && j == 1 && (v & 2)))) c = C_M;   /* eyes */
            gfx_rect(x + i + ((v & 4) && j == 0), y + j, 1, 1, c);
        }
}

/* The potatoes under a plant, seen through the soil (Silver): more and bigger as it grows,
 * all of the harvest (2, 5 when fed, 8 with bone meal) once it is ripe. Roots run down to them. */
static void draw_tubers(int i, int st)
{
    static const int8_t OX[8] = {-5, 3, -1, 6, -8, -4, 3, -9}, OY[8] = {61, 63, 67, 68, 66, 72, 73, 71};
    int full = plot_yield(plot_fed(i));
    int n = imin(8, st >= 4 ? full : (full * st + 3) / 4 - (st == 1));
    int big = st >= 3, x0 = PLOT_X[i] - cam;
    if (x0 < -12 || x0 > SCREEN_W + 12) return;
    for (int y = 56; y < 60 + 2 * st; y++) gfx_rect(x0 + ((y / 3) & 1) - 1, vy(earth(y)), 1, 1, C_M);   /* roots */
    for (int k = 0; k < n; k++)                    /* Silver: round potatoes, not squares */
        draw_potato(x0 + OX[k] - 1, vy(earth(OY[k])) - 1, big ? 7 + (k & 1) : 5 + (k & 1), big ? 5 + (k == 2) : 4, k);
}

static void draw_arrow(void)
{
    if (R.arr_state == 1 && (int32_t)(R.now - R.arr_t0) >= 0) {
        int t = (int)(R.now - R.arr_t0), d = R.arr_dir;
        int x = R.arr_x0 + d * t * arrow_speed() / 1000 - cam;
        int fly = imax(1, R.arr_fly);
        int dy = R.arr_ug ? CAVE_FLOOR - GROUND_Y : 0;  /* in the cave: the angler stands that much lower */
        int y = vy(dy + ARROW_ROW + (GROUND_Y - 1 - ARROW_ROW) * t / fly * t / fly);
        int tilt = t * 3 > fly * 2;                       /* nose down at the end */
        for (int k = 0; k < 8; k++) gfx_rect(x - d * k, y - (tilt ? k / 3 : 0), 1, 1, k <= R.arr_sil ? (R.arr_sil ? C_W : C_S) : k >= 6 ? C_R : C_O);
    }
}
static void draw_lying(void)              /* stuck in the snow, tail up and back; a bundle shows up to five */
{
    static const int8_t OX[5] = {0, 3, -3, 6, -6};
    for (int i = 0; i < S.nlying; i++) {
        const Bundle *q = &S.lying[i];
        if (!(q->at & LIE_UG) != !S.under) continue;
        int x = (q->at & LIE_X) - cam, y = vy(S.under ? CAVE_FLOOR : GROUND_Y), d = (q->at & LIE_LEFT) ? -1 : 1;
        if (x < -16 || x > SCREEN_W + 16) continue;
        for (int j = 0; j < imin(5, q->n); j++)
            for (int k = 1; k < 7; k++) gfx_rect(x + OX[j] - d * k, y - k / 2 - 1, 1, 1, k >= 5 ? C_R : C_O);
    }
}
/* The arrows stuck in the bear, wolf or fox (Silver, Dec 23): up to six shafts along its back round x, y. */
static void draw_stuck(int k, int x, int y, int step, int flip)
{
    static const int8_t OX[6] = {0, 2, -2, 1, -1, 3}, OY[6] = {0, 1, 1, 3, 4, 3};
    int d = flip ? -1 : 1;
    for (int j = 0; j < imin(6, S.stuck[k]); j++)
        for (int i = 0; i < 9; i++) gfx_rect(x + d * (OX[j] * step - i / 2) - cam, vy(y + OY[j]) - i, 1, 1, i >= 7 ? C_R : C_Y);
}
/* The wolf's eyes burn (Silver): two ember pixels drawn over everything, so they glow even
 * through the trees it slinks behind, with a faint warm halo that flickers. */
static const Sprite *wolf_sprite(void)
{
    if (!wolf_alive()) return &SPR_a_wolf_dead;
    if (R.wolf_mad && !R.wolf.moving && iabs(px() - (R.wolf.xf >> 8)) <= WOLF_REACH) return &SPR_a_wolf_bite;
    return !R.wolf.moving ? &SPR_a_wolf_stand : R.wolf_mad ? &SPR_a_wolf_run : &SPR_a_wolf_trot;
}
/* The wolf slinks behind the trees, but once it comes for you (or lies near you) it is drawn in
 * front of you and the trees (Silver). */
static int wolf_front(void) { return R.wolf_mad || iabs(px() - (R.wolf.xf >> 8)) <= 40; }
/* The wolf's fur on the bed (Silver, Dec 21: killing a wolf upgrades the bed): a grey pelt
 * thrown over the foot of the bunk, dark along the back, pale belly fur at the ragged hem that
 * hangs over the bunk's front, the bushy tail down the end. Asleep, it lies over your legs on
 * the quilt (art/sleep.py's mound). Drawn pixel by pixel in the lit bunker's greys: no sprite. */
static void draw_bed_fur(void)
{
    if (!S.bed_fur) return;
    static const uint32_t RGB[6] = {0x1a0f11, 0x382e3a, 0x545460, 0x786254, 0x836b60, 0xa19f9c};
    uint8_t c[6];
    for (int i = 0; i < 6; i++) c[i] = pal_find(RGB[i]);
    int x0 = OFS + (S.asleep ? 428 : 416), x1 = OFS + 438;
    for (int x = x0; x <= x1 + 2; x++) {
        uint32_t h = hash32((uint32_t)x * 7919u);
        int tail = x > x1, top;
        if (S.asleep) {                                   /* on the quilt: 199 - (8 - 3t), 2 lower at the feet */
            int q = x - (OFS + 415), n = 28;
            top = 199 - (8 * n - 3 * q + n / 2) / n + (q * 10 > n * 9 ? 2 : 0);
        } else top = 196;
        if (tail) top = 199 + (x - x1) * 2;               /* the tail hangs down the bunk's end */
        else if ((x & 1) && (h & 1)) top--;               /* tufts along the back */
        if (x == x0) top++;
        int hem = tail ? 210 + (x - x1) : 203 + (int)(h % 3) + ((x & 1) ? 0 : 1);   /* ragged, in spikes */
        if (x == x0) hem -= 3;
        for (int y = top; y <= hem; y++) {
            uint32_t r = hash32((uint32_t)(x * 131 + y * 17));
            int d = y - top, k;
            if (d == 0) k = (h >> 3 & 3) ? 0 : 1;                        /* the outline, broken by hairs */
            else if (tail) k = y >= hem - 1 ? 0 : y >= hem - 3 ? 1 : (x & 1) ? 2 : 3;   /* dark tip */
            else if (d <= 2) k = (r & 3) ? 1 : 2;                         /* dark along the back */
            else if (y >= hem - 2) k = y == hem ? 2 : 4;                  /* pale belly fur at the hem */
            else k = ((x + (int)(r & 1)) % 3 == 0) ? 1 : (r & 7) == 0 ? 3 : 2;   /* hair streaks */
            if (d == 1 && (r & 7) == 1) k = 5;                            /* lamp light on the guard hairs */
            if (x == x0 && d > 1) k = 1;
            gfx_rect(x - cam, vy(y), 1, 1, c[k]);
        }
    }
}
static void draw_wolf(void)
{
    if (!R.beasts_ok || !(wolf_alive() || S.t - S.wolf_dead <= TUN.body_min)) return;
    int wx = R.wolf.xf >> 8, dead = !wolf_alive(), flip = R.wolf.dir < 0;
    const Sprite *s = dead ? &SPR_a_wolf_dead : wolf_sprite();
    spr_anchor(s, anim_frame(s, 0), wx, GROUND_Y, flip);
    draw_stuck(ST_WOLF, wx, GROUND_Y - 17, 3, flip);
}
/* The cave bear: on all fours, or reared up to swipe when it is at you; ember eyes like the
 * wolf's. In front of you when it comes for you. */
#define BEAR_FLOOR CAVE_FLOOR
static const Sprite *bear_sprite(int *f)
{
    *f = 0;
    if (!bear_alive()) return &SPR_a_bear_dead;
    if (R.bear_mad && (int32_t)(R.now - R.bear_roar) < 0) return &SPR_a_bear_swipe;   /* up on its hind legs, roaring */
    if (R.bear_mad && !R.bear.moving && iabs(px() - (R.bear.xf >> 8)) <= BEAR_REACH + 2) {
        uint32_t since = R.now - R.bear_hit_at;
        int32_t next = (int32_t)(R.bear_swipe - R.now);
        if (since < 250) { *f = 1; return &SPR_a_bear_swipe; }        /* the swipe */
        if (since < 550) { *f = 2; return &SPR_a_bear_swipe; }        /* coming down */
        if (next < 650) return &SPR_a_bear_swipe;                     /* rearing for the next one */
        return &SPR_a_bear_stand;
    }
    if (!R.bear.moving) { *f = anim_frame(&SPR_a_bear_stand, 0); return &SPR_a_bear_stand; }
    const Sprite *s = R.bear_mad ? &SPR_a_bear_run : &SPR_a_bear_walk;   /* Silver: it bounds, hind paws then front paws */
    *f = anim_frame(s, 0);
    return s;
}
static int bear_front(void) { return R.beasts_ok && !bear_asleep() && bear_alive() && !S.bear_dead && (R.bear_mad || iabs(px() - (R.bear.xf >> 8)) <= 60); }
static void draw_bear(void)
{
    if (!R.beasts_ok || bear_asleep() || !(bear_alive() || S.t - S.bear_dead <= TUN.body_min)) return;
    int bx = R.bear.xf >> 8, f;
    if (bx < cam - 60 || bx > cam + SCREEN_W + 60) return;
    const Sprite *s = bear_sprite(&f);
    spr_anchor(s, f, bx, BEAR_FLOOR, R.bear.dir < 0);
    draw_stuck(ST_BEAR, bx, BEAR_FLOOR - 46, 5, R.bear.dir < 0);
}
/* its eye (column, row) in each 96x72 frame of art/scripts/bear.py (anchor 48, 71): walk 6, run 6, stand 2, swipe 3 */
static const uint8_t BEAR_EYE[17][2] = {{86, 35}, {86, 36}, {86, 35}, {86, 35}, {86, 34}, {86, 33}, {86, 35}, {88, 33}, {89, 28},
                                        {88, 34}, {86, 38}, {85, 32}, {86, 35}, {86, 36}, {51, 8}, {59, 12}, {65, 20}};
static void draw_bear_eyes(void)
{
    if (!R.beasts_ok || !bear_alive() || S.bear_dead || bear_asleep()) return;
    int bx = R.bear.xf >> 8, flip = R.bear.dir < 0, f;
    if (bx < cam - 60 || bx > cam + SCREEN_W + 60) return;
    const Sprite *s = bear_sprite(&f);
    int i = (s == &SPR_a_bear_run ? 6 : s == &SPR_a_bear_stand ? 12 : s == &SPR_a_bear_swipe ? 14 : 0) + f;
    int c = BEAR_EYE[i][0], y = BEAR_FLOOR - 71 + BEAR_EYE[i][1], ex = flip ? bx + 48 - c : bx - 48 + c;
    gfx_light(ex - cam, vy(y), 8, 44 + sway(700, 30, 0), 0, 0, SCREEN_W, SCREEN_H);
    for (int k = 0; k < 2; k++)
        gfx_rect((flip ? ex - k : ex + k) - cam, vy(y), 1, 1, sway(520, 1, (uint32_t)k * 90u) >= 0 ? C_Y : C_O);
}
/* The werewolf (art/scripts/libahunt.py). Always in front. Until it is lured out, there are only
 * its eyes in the den (draw_cave). It prowls on its hind legs, howls, charges on all fours, gets up on its hind legs when it is near, draws its arm
 * back before each blow, flinches from silver, and falls down dead. */
#define WERE_STEP 2                       /* a frame of the prowl for every so many px, the ground its feet cover in it (libahunt.py PROWL), so they don't slide */
static int were_steps(void) { return (R.were.dir < 0 ? WORLD_W - (R.were.xf >> 8) : R.were.xf >> 8) / WERE_STEP; }
static const Sprite *were_sprite(int *f)
{
    uint32_t t;
    *f = 0;
    if (S.were == 2) {                                   /* staggers, on its knees, on its face */
        static const uint16_t AT[6] = {160, 420, 720, 900, 1020, 1900};
        t = R.now - R.were_die_at;
        while (*f < 6 && t >= AT[*f]) ++*f;
        return &SPR_a_were_die;
    }
    if (R.were_hurt_at && (t = R.now - R.were_hurt_at) < (uint32_t)TUN.were_hurt_ms) { *f = t * 2 > (uint32_t)TUN.were_hurt_ms; return &SPR_a_were_hurt; }
    if ((int32_t)(R.were_howl - R.now) > 0) {            /* down, up, and the head thrown back */
        t = WERE_HOWL_MS - (R.were_howl - R.now);
        *f = t < 560 ? (int)(t / 112) : 5 + (int)(R.now / 80 & 1);
        return &SPR_a_were_howl;
    }
    if (!R.were_mad) {                                   /* roaming (Silver, Dec 27: better): it stalks, sniffs the ground and the air where it stops, and turns round */
        if (R.were_turn && R.now - R.were_turn < WERE_TURN_MS) return &SPR_a_were_turn;
        if (R.were.moving) { *f = were_steps() % SPR_a_were_prowl.frames; return &SPR_a_were_prowl; }
        t = R.now - R.were_stop;
        if (R.were_stop >> 4 & 1) t += 1500;             /* every other time only the air */
        if (R.were_stop && t < 2850) {
            *f = t < 180 ? 0 : t < 1500 ? 1 + (int)(t / 170 & 1) : t < 1700 || t >= 2700 ? 3 : 4 + (int)(t / 260 & 1);
            return &SPR_a_were_sniff;
        }
        *f = anim_frame(&SPR_a_were_idle, 0);
        return &SPR_a_were_idle;
    }
    if (R.were.moving) {
        const Sprite *s = iabs(px() - (R.were.xf >> 8)) > WERE_REACH + 34 ? &SPR_a_were_run : &SPR_a_were_walk;
        *f = anim_frame(s, 0);
        return s;
    }
    if (R.were_hit_at && (t = R.now - R.were_hit_at) < 480) { *f = t < 130 ? 2 : t < 260 ? 3 : t < 370 ? 4 : 5; return &SPR_a_were_claw; }
    int32_t next = (int32_t)(R.were_swipe - R.now);
    if (next < 360) { *f = next < 190; return &SPR_a_were_claw; }
    *f = anim_frame(&SPR_a_were_idle, 0);
    return &SPR_a_were_idle;
}
static int were_down(void) { return S.were == 2 && R.now - R.were_die_at > 1000; }   /* it lies there: behind you */
/* its eyes (column, row) in the 128x98 frames, anchor (60, 97), as libahunt.py prints them: idle 4, prowl 20, sniff 6, turn 1 */
static const uint8_t WERE_EYE[31][2] = {{87, 45}, {87, 44}, {88, 43}, {87, 44},
    {90, 55}, {90, 56}, {91, 57}, {91, 58}, {91, 57}, {91, 56}, {91, 55}, {91, 54}, {91, 54}, {90, 54}, {90, 55}, {90, 56}, {90, 56}, {89, 55}, {89, 54}, {89, 53}, {89, 52}, {89, 51}, {90, 52}, {90, 53},
    {88, 64}, {89, 79}, {92, 79}, {85, 54}, {81, 33}, {81, 31}, {74, 56}};
static void draw_were(void)                 /* from the forest above too */
{
    if (!R.beasts_ok || !(were_out() || (S.were == 2 && R.were_body))) return;
    int x = R.were.xf >> 8, f, flip = R.were.dir < 0;
    if (x < cam - 80 || x > cam + SCREEN_W + 80) return;
    const Sprite *s = were_sprite(&f);
    if (s == &SPR_a_were_prowl) x = flip ? WORLD_W - were_steps() * WERE_STEP : were_steps() * WERE_STEP;
    if (s == &SPR_a_were_turn && R.now - R.were_turn < WERE_TURN_MS / 2) flip = !flip;      /* still the old way */
    spr_anchor(s, f, x, CAVE_FLOOR, flip);
    if (!R.were_mad && S.were != 2) {        /* they burn in the dark as the bear's do */
        const uint8_t *e = WERE_EYE[f + (s == &SPR_a_were_prowl ? 4 : s == &SPR_a_were_sniff ? 24 : s == &SPR_a_were_turn ? 30 : 0)];
        if (s != &SPR_a_were_hurt && s != &SPR_a_were_howl) gfx_light((flip ? x + 60 - e[0] : x - 60 + e[0]) - cam, vy(CAVE_FLOOR - 97 + e[1]), 9, 46 + sway(700, 26, 0), 0, 0, SCREEN_W, SCREEN_H);
    }
    /* silver smokes in the wound, and longer when it is dead */
    uint32_t t = R.now - R.were_hurt_at, len = S.were == 2 ? 3200 : 900;
    if (!R.were_hurt_at || t >= len) return;
    for (uint32_t i = 0; i < 18; i++) {
        uint32_t h = (i + 3) * 2654435761u, age = (t + (h >> 8 & 511)) % 640;
        if (t < age || t - age > len - 640) continue;    /* not before the arrow; the last puffs rise and are gone */
        int down = S.were == 2 ? imin(30, (int)t / 36) : 0;
        int sx = x + (4 + down / 2) * R.were.dir + (int)(h >> 18 & 15) - 8 + sway(900, 1 + (int)age / 160, h), sy = CAVE_FLOOR - 46 + down + (int)(h >> 24 & 7) - (int)age / 16;
        int z = age < 120 ? 1 : age < 420 ? 3 : 2;       /* a spark, a puff, and it thins out */
        gfx_rect(sx - cam, vy(sy), z, z == 3 ? 2 : 1, age < 120 ? C_W : age < 420 ? C_S : C_L);
    }
}
static void draw_were_bar(void)
{
    if (!in_cave() || !were_out() || !(R.were_mad || S.were_hits)) return;
    int n = imax(1, TUN.were_arrows), w = 180, x = (SCREEN_W - w) / 2, y = TUN.hud_h + 5, bx = x + 78, bw = w - 84;
    draw_box(x, y, w, 16, C_K, C_R);
    gfx_text(x + 6, y + 4, "WEREWOLF", C_Y);
    for (int i = 0; i < n; i++) {
        int x0 = bx + i * bw / n, x1 = bx + (i + 1) * bw / n - 1;
        gfx_rect(x0, y + 5, x1 - x0, 6, i < n - S.were_hits ? C_S : C_B2);
    }
}
/* The boss bar (Silver: a real boss): while the bear is after you, or wounded and you are down there. */
static void draw_boss_bar(void)
{
    if (!R.beasts_ok || !in_cave() || !bear_alive() || S.bear_dead || !(R.bear_mad || S.bear_hits)) return;
    int n = imax(1, TUN.bear_arrows), left = imax(0, n - S.bear_hits), w = 150, x = (SCREEN_W - w) / 2, y = TUN.hud_h + 5;
    draw_box(x, y, w, 16, C_K, C_R);
    gfx_text(x + 6, y + 4, "BEAR", C_Y);
    int bx = x + 48, bw = w - 54;
    for (int i = 0; i < n; i++) {
        int x0 = bx + i * bw / n, x1 = bx + (i + 1) * bw / n - 1;
        gfx_rect(x0, y + 5, x1 - x0, 6, i < left ? C_R : C_B2);
    }
}
static void draw_wolf_eyes(void)
{
    if (!R.beasts_ok || !wolf_alive() || S.wolf_dead) return;
    int wx = R.wolf.xf >> 8, flip = R.wolf.dir < 0;
    if (wx < cam - 40 || wx > cam + SCREEN_W + 40) return;
    /* its eye (column, row) in the frames of art/scripts/wild.py: the painted one, which moves with the head. Anchor (22, 24), running (23, 24) */
    const Sprite *s = wolf_sprite();
    int f = anim_frame(s, 0), c = 37, row = 6, glow = 40;
    if (s == &SPR_a_wolf_trot) row = 7 - (f & 1);
    else if (s == &SPR_a_wolf_run) { c = 38; row = 9 - (f & 1); }
    else if (s == &SPR_a_wolf_stand) { c = 40; row = 10 + f; }
    int y = GROUND_Y - 24 + row;
    #define WOLF_EX(col) (flip ? wx + 22 - (col) : wx - 22 + (col))
    gfx_light(WOLF_EX(c) - cam, vy(y), 7, glow + sway(600, 30, 0), 0, 0, SCREEN_W, SCREEN_H);
    for (int k = 0; k < 2; k++) gfx_rect(WOLF_EX(c + k) - cam, vy(y), 1, 1, sway(450, 1, (uint32_t)k * 90u) >= 0 ? C_Y : C_O);
    #undef WOLF_EX
}
/* More eyes in the woods (Silver): pairs that glow between the trees, blink, come and go, and
 * slip away when you come near. Only scenery. {world x, height above the snow, kind}:
 * 0 ember (fox, lynx), 1 red (something small), 2 owl up in a tree (bigger, wider apart). */
static const int16_t EYES[][3] = {       /* the places go with the woods, not with the world's edge: the wider bog had left the owls in the open sky (Silver, Dec 30). An owl sits in a spruce */
    {BOG_OLD + 150, 8, 1}, {BOG_OLD + 250, 10, 0}, {BOG_OLD + 372, 9, 0}, {BOG_OLD + 420, 12, 1},
    {MIX_X + 20, 9, 1}, {MIX_X + 106, 11, 1}, {MIX_X + 132, 30, 2}, {MIX_X + 160, 14, 0},
    {OLD_X + 29, 36, 2}, {OLD_X + 64, 12, 1}, {OLD_X + 120, 10, 0}, {OLD_X + 182, 9, 0}, {OLD_X + 327, 28, 2}, {OLD_X + 414, 11, 1}, {OLD_X + 513, 34, 2}, {OLD_X + 532, 10, 0}, {OLD_X + 592, 9, 1},
    {WEST + 124, 12, 1}, {WEST + 140, 32, 2}, {WEST + 190, 11, 0}, {WEST + 264, 9, 0}, {WEST + 316, 30, 2}, {WEST + 392, 13, 1},
    {DARK_X + 196, 11, 0}, {DARK_X + 294, 33, 2}, {DARK_X + 318, 9, 1}, {DARK_X + 372, 12, 0}, {DARK_X + 410, 10, 1},
    {DARK_X + 540, 12, 0}, {DARK_X + 600, 31, 2}, {DARK_X + 626, 9, 1}, {DARK_X + 668, 11, 0}, {DARK_X + 712, 13, 1}, {DARK_X + 756, 10, 0}, {DARK_X + 856, 11, 1}, {DARK_X + 924, 9, 0},
};
static int owl_gone(int x)                  /* the tree an owl sat in is felled, or coming down */
{
    for (int i = 0; i < NTREES_ALL; i++) if (iabs(TREE_POS[i].x - 3 - x) < 8) return tree(i)->left <= 0 || R.falling == i;
    return 0;
}
static void draw_forest_eyes(void)
{
    for (int i = 0; i < (int)(sizeof EYES / sizeof EYES[0]); i++) {
        int x = EYES[i][0], k = EYES[i][2];
        if (x < cam - 8 || x > cam + SCREEN_W + 8 || iabs(px() - x) < 70 || (k == 2 && owl_gone(x))) continue;
        uint32_t t = (R.now + (uint32_t)i * 3777u) % (11000u + (uint32_t)i * 700u);
        if (t >= 9000 || t % 2900u < 130) continue;              /* gone for a while; a blink now and then */
        int y = vy(GROUND_Y - EYES[i][1]), sx = x - cam;
        uint8_t c = k == 1 ? C_R : sway(500, 1, (uint32_t)i * 170u) >= 0 ? C_Y : C_O;
        gfx_light(sx + 2, y, 6, 36 + sway(700, 10, (uint32_t)i * 90u), 0, 0, SCREEN_W, SCREEN_H);
        int gap = k == 2 ? 4 : 3;                                    /* owls: wider apart, taller */
        for (int e = 0; e < 2; e++) {
            gfx_rect(sx + e * gap, y, 2, 1, c);
            if (k == 2) gfx_rect(sx + e * gap, y + 1, 2, 1, C_O);
        }
    }
}
/* The dark forest (Silver): close-packed old trees (scenery, too old and black to chop; the
 * choppable maples stand at its edge, in TREE_POS), the cave's mouth, then everything east of the
 * shore one to two shades darker, dithered, and the cave mushrooms glowing through it. */
static const int16_t DARK_TREES[] = {214, 258, 297, 346, 391, 428, 472, 522, 561, 603, 646, 688, 731, 772, 788, 872, 906, 940};
/* The cavern (art/scripts/cave.py prints these tables): end, 4 middles (every other one
 * mirrored), end mirrored; its shaft and rope up to the mouth; the things lying about, and the
 * mushrooms' light (x from CAVE_L, picture row). */
enum { DC_DEN, DC_BONES, DC_MUSH, DC_MUSH_LEDGE, DC_CRYSTAL, DC_POOL };
static const Sprite *const DECO_SPR[] = {&SPR_c_den, &SPR_c_bones, &SPR_c_mush, &SPR_c_mush_ledge, &SPR_c_crystal, &SPR_c_pool};
static const struct { uint8_t k; int16_t x, row; } CAVE_DECO[] = {   /* row = its bottom picture row */
    {DC_DEN, 22, 194}, {DC_BONES, 96, 192}, {DC_BONES, 300, 192}, {DC_BONES, 470, 192}, {DC_MUSH, 136, 192}, {DC_MUSH, 214, 192},
    {DC_MUSH, 336, 192}, {DC_MUSH, 398, 192}, {DC_MUSH, 452, 192}, {DC_MUSH, 588, 192}, {DC_MUSH, 650, 192}, {DC_MUSH, 704, 192},
    {DC_MUSH_LEDGE, 252, 138}, {DC_MUSH_LEDGE, 430, 100}, {DC_MUSH_LEDGE, 540, 150}, {DC_CRYSTAL, 120, 154}, {DC_CRYSTAL, 356, 128},
    {DC_CRYSTAL, 590, 138}, {DC_CRYSTAL, 690, 158}, {DC_POOL, 520, 198},
};
static const int16_t MUSH_LIGHT[][2] = {{140, 188}, {218, 188}, {340, 188}, {402, 188}, {456, 188}, {592, 188}, {654, 188},
                                       {708, 188}, {259, 132}, {437, 94}, {547, 144}};
static void draw_cave(void)
{
    if (CAVE_R <= cam || CAVE_L >= cam + SCREEN_W) return;
    int x = CAVE_L;
    for (int i = 0; i < 6; i++) {
        int m = i > 0 && i < 5, flip = i == 5 || (m && !(i & 1));
        const Sprite *t = m ? &SPR_cave_mid_top : &SPR_cave_end_top, *b = m ? &SPR_cave_mid_bot : &SPR_cave_end_bot;
        if (x < cam + SCREEN_W && x + t->w > cam) { spr_world(t, 0, x, 30, flip); spr_world(b, 0, x, 126, flip); }
        x += t->w;
    }
    spr_world(&SPR_cave_shaft, 0, CAVE_X - 10, 50, 0);
    for (int y = 51; y < CAVE_FLOOR - 2; y++)                       /* the rope, knotted, coiled on the floor */
        if ((y < TUN.view_cut_y || y >= TUN.view_cut_y + view_cut_h()) && (y < EARTH_Y || y >= EARTH_Y + EARTH_H))
            gfx_rect(CAVE_X + 3 + ((y >> 3) % 3 == 1) - cam, vy(y), 1, 1, y % 4 ? C_O : C_M);
    for (int k = 0; k < 9; k++) { gfx_rect(CAVE_X + 1 + k - cam, vy(CAVE_FLOOR - 1), 1, 1, k & 1 ? C_O : C_M); gfx_rect(CAVE_X + 2 + k - cam, vy(CAVE_FLOOR - 2), 1, 1, C_M); }
    for (int i = 0; i < (int)(sizeof CAVE_DECO / sizeof CAVE_DECO[0]); i++) {
        const Sprite *d = DECO_SPR[CAVE_DECO[i].k];
        int dx = CAVE_L + CAVE_DECO[i].x;
        if (CAVE_DECO[i].k == DC_DEN) spr_world(&SPR_c_lair, 0, LAIR_X, CAVE_FLOOR - SPR_c_lair.h + 1, 0);   /* behind its bed */
        if (dx + d->w > cam && dx < cam + SCREEN_W) spr_world(d, 0, dx, CAVE_DECO[i].row - d->h + 1, 0);
    }
    spr_world(ore_left() ? &SPR_c_ore : &SPR_c_ore_e, 0, ORE_X - 22, CAVE_FLOOR - 40, 0);
    if (burrow_open() || (S.were == 1 && R.were_wake)) {   /* red eyes deep in the empty den; they narrow, blink and turn after you */
        int look = iclamp((px() - LAIR_CX) / 40, -2, 3), y = CAVE_FLOOR - 27 + sway(1900, 1, 0);
        if ((R.now / 90) % 37 > 1) for (int k = 0; k < 2; k++) {
            int ex = LAIR_CX + 2 + look + k * 8 - cam;
            gfx_rect(ex, vy(y), 4, 1, C_R); gfx_rect(ex + 1, vy(y) + 1, 2, 1, C_R); gfx_rect(ex + 1 + (look > 0), vy(y), 1, 1, C_Y);
        }
        if (S.were == 1 && R.were_wake) { const Sprite *s = fish_little(F_SALMON); spr_world(s, 0, BAIT_X - s->fw, CAVE_FLOOR - s->h + 2, 0); }
        return;
    }
    if (!bear_asleep()) return;
    for (int i = 0; i < S.bear_bait; i++) spr_world(fish_little(F_ROACH), 0, BAIT_X - i * 13 - 8, CAVE_FLOOR - 6 + (i & 1), i & 1);
    if (R.bear_wake) {                        /* two eyes open in the dark */
        if ((R.now / 90) % 14) for (int k = 0; k < 2; k++) gfx_rect(LAIR_CX + 2 + k * 9 - cam, vy(CAVE_FLOOR - 21), 2, 2, C_Y);
        return;
    }
    int t = (int)(R.now / 12 % 300);          /* it snores: z's drift out, as over the one under the old forest */
    gfx_text_shadow(LAIR_CX + 8 + t / 20 - cam, vy(CAVE_FLOOR - 24) - t / 12, t < 150 ? "z" : "Z", C_S, C_K);
}
static void draw_dark_forest(void)
{
    static const uint8_t B[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    if (cam + SCREEN_W <= DARK_X) return;
    for (int i = 0; i < (int)(sizeof DARK_TREES / sizeof DARK_TREES[0]); i++) {
        int tx = DARK_X + DARK_TREES[i];
        if (tx + 20 < cam || tx - 20 > cam + SCREEN_W) continue;
        spr_world((i % 3) == 1 ? &SPR_tree_pine : &SPR_tree_spruce, 0, tx - 16, -9, i & 1);
    }
    spr_world(&SPR_cave_mouth, 0, CAVE_X - 22, 52 - SPR_cave_mouth.h + 1, 0);
    /* The shade step depends only on the column and y & 3: work it out for the 4 row phases,
     * then darken row by row, in memory order. */
    static uint8_t lv[4][SCREEN_W];
    int i0 = imax(0, DARK_X + 41 - cam), i1 = imin(SCREEN_W, GATE_X - cam);   /* past the gate it is all hidden behind the darkest forest */
    for (int i = i0; i < i1; i++) {
        int fp = imin(TUN.dark_lvl, (cam + i - (DARK_X + 40)) * TUN.dark_lvl / 140);
        for (int ph = 0; ph < 4; ph++)
            lv[ph][i] = (uint8_t)imin(SHADE_LEVELS, (fp >> 6) + (((fp & 63) >> 2) > B[ph][i & 3]));
    }
    for (int y = 0; y < SCREEN_H; y++) {
        const uint8_t *l = lv[y & 3];
        uint8_t *row = g_fb + y * SCREEN_W;
        for (int i = i0; i < i1; i++)
            if (l[i]) row[i] = SHADE[SHADE_LEVELS - l[i]][row[i]];
    }
    for (int i = 0; i < (int)(sizeof MUSH_LIGHT / sizeof MUSH_LIGHT[0]); i++) {
        int mx = CAVE_L + MUSH_LIGHT[i][0] - cam;
        if (mx < -20 || mx > SCREEN_W + 20) continue;
        gfx_light(mx, vy(MUSH_LIGHT[i][1]), 16, 110 + sway(2600, 24, (uint32_t)i * 700u), 0, 0, SCREEN_W, SCREEN_H);
    }
    if (ore_left() && ORE_X > cam - 30 && ORE_X < cam + SCREEN_W + 30) {   /* the silver shines through the dark, a glint now and then on a vein */
        static const uint8_t GLINT[4][2] = {{12, 17}, {33, 4}, {25, 9}, {30, 22}};
        gfx_light(ORE_X - cam, vy(CAVE_FLOOR - 26), 28, 130, 0, 0, SCREEN_W, SCREEN_H);
        uint32_t t = R.now % 1100u, k = R.now / 1100u & 3;
        int gx = ORE_X - 22 + GLINT[k][0] - cam, gy = vy(CAVE_FLOOR - 40 + GLINT[k][1]);
        if (t < 260) { gfx_rect(gx - 1, gy, 3, 1, C_W); gfx_rect(gx, gy - 1, 1, 3, C_W); }
    }
}
/* The darkest forest (Silver, Dec 26: "focus on the darkness"). Its trees are giants and shut out the sky (draw_darker_trees). draw_darkest lays
 * the dark over the finished picture: you see just a little of it, and a little more in the beam of your headlamp, the
 * werewolf's crystal (has_lamp; without it you can't go in), which lights by itself out here. It shines the way you face and reaches less far the deeper you go; behind
 * you it is dark. Something is out there, one thing and never more (Silver: fewer eyes, scary): its eyes open right behind you
 * when the crystal's light gutters, and when you stand still it comes closer with every blink. Walk and it is gone. It never touches you. */
#define LAMP_X (DARKER_X - 40)             /* lit from here on */
static int lamp_dx = 5, lamp_dy = 28;      /* the lamp on his hat in this frame: px ahead of him, px over the ground (lamp_find) */
static int lamp_on(void) { return has_lamp() && !S.under && !S.asleep && px() >= LAMP_X; }
static int lamp_dir(void) { return S.face < 0 ? -1 : 1; }
static int lamp_wx(void) { return px() + lamp_dir() * lamp_dx; }
static int lamp_wy(void) { return GROUND_Y - lamp_dy; }
/* The light gutters once in FLAME_MS: ms into it, -1 while it shines well */
#define FLAME_MS 17000u
#define GUTTER_MS 1700
static int gutter_t(void)
{
    if (!lamp_on() || px() < DARKER_X + 160) return -1;
    int t = (int)(R.now % FLAME_MS) - 3000 - (int)(hash32(R.now / FLAME_MS * 2654435761u + 3u) % 12000u);
    return t >= 0 && t < GUTTER_MS ? t : -1;
}
static int lamp_r(void)                    /* how far the beam reaches */
{
    int deep = iclamp((px() - DARKER_X) * 256 / 700, 0, 256), t = gutter_t();
    int rad = TUN.lamp_px + (TUN.lamp_deep_px - TUN.lamp_px) * deep / 256 + sway(1700, 2, 0) + sway(430, 1, 77);
    if (t >= 0)                                             /* sinks, all but out, then leaps up again */
        rad = rad * (t < 350 ? 100 - t * 88 / 350 : t < 1400 ? 12 + ((t / 70) & 1) * 4 : 12 + (t - 1400) * 88 / 300) / 100;
    return imax(8, rad);
}
/* The light at a place: 0 at the lamp .. 256 where it ends, more = dark. A beam that opens ahead of him, a little downwards, and
 * a glow round his head. dx is ahead of the lamp, dy below it. */
#define LAMP_GLOW 17
static int lamp_q(int dx, int dy, int reach)
{
    int glow = imin(LAMP_GLOW, reach), q = (dx * dx + dy * dy) * 256 / (glow * glow);
    if (dx > 0 && dx < reach) {
        int half = 5 + dx * 2 / 5, off = iabs(dy - dx / 4);
        if (off < half) q = imin(q, dx * dx * 220 / (reach * reach) + off * off * 250 / (half * half));
    }
    return q;
}
/* How near the thing has come while you stand: 0 = not there, then a step with every blink, up to STALK_N */
#define STALK_N 5
#define STALK_MS 2400
static int stalk(int *in)
{
    int t = (int)imin(60000, (int)((R.now - R.stood_ms) & 0x7fffffff)) - 5000;
    *in = t < 0 ? 0 : t % STALK_MS;
    return !lamp_on() || px() < DARKER_X + 160 || on_black(px()) || t < 0 ? 0 : imin(STALK_N, 1 + t / STALK_MS);
}
/* Bats (Silver, Dec 26): they sleep in bunches under the canopy. Come under one and it wakes, drops round your lamp and is
 * off into the dark; it hangs there again once you have been well away. And now and then one flits through the light. */
#define NROOST 5
#define BAT_MS 2600                          /* a woken bunch is gone after this */
static int roost_x(int i) { return DARKER_X + 120 + i * 300 + (int)(hash32((uint32_t)i * 7919u + 31u) % 90u); }
static int roost_n(int i) { return 3 + (int)(hash32((uint32_t)i * 7919u + 31u) >> 16 & 3); }
static void bats_update(void)
{
    static const uint16_t SFX_BATS[] = {2600, 12, 0, 34, 3000, 10, 0, 22, 2750, 12, 0, 60, 3100, 10, 0, 28, 2500, 14, 0, 90, 2900, 10};
    for (int i = 0; i < NROOST; i++) {
        int d = iabs(px() - roost_x(i));
        if (R.bat_ms[i] && d > 220 && R.now - R.bat_ms[i] > 20000) R.bat_ms[i] = 0;
        if (!R.bat_ms[i] && lamp_on() && d < 24) { R.bat_ms[i] = R.now | 1; SFX(SFX_BATS); }
    }
}
static void darkest_update(void)                            /* its sounds */
{
    bats_update();
    static const uint16_t SFX_NEAR[] = {62, 240, 0, 60, 55, 300, 0, 40, 49, 420}, SFX_HEART[] = {58, 70, 0, 110, 52, 90};
    int in, n = stalk(&in), g = gutter_t() >= 350;
    if (g && !R.guttered) SFX(SFX_NEAR);
    R.guttered = (uint8_t)g;
    if (n < 3 || R.sfx_i < R.sfx_n || R.now - R.heart_ms < (uint32_t)(1500 - n * 160)) return;
    R.heart_ms = R.now; SFX(SFX_HEART);                     /* your heart, faster as it comes */
}
/* Why it is so dark (Silver): the trees are giants here and their crowns close overhead. All drawn in code, straight in the
 * night's own colours, NIGHT (export.py puts them in the palette; no picture uses them): mist that is palest low down, far and
 * middle trunks standing in it (they pass slower than the near ones), a rare thread of moonlight, the giants, the canopy, a
 * little snow, and under it all their roots, with a faint glow running through them. A value v is a shade in 1/16 steps of
 * NIGHT, 0..111; draw_darkest leaves these colours as they are, darkens only what else is in the picture, and lights both. */
#define CANOPY_X (DARKER_X - 110)          /* the first boughs reach out from here */
#define GATE_W 40
#define GIANT_GAP 74
#define NNIGHT 9
enum { N_GLOW_DIM = 7, N_GLOW = 8 };
static const uint32_t NIGHT_RGB[NNIGHT] = {0x05080e, 0x0a111a, 0x0e1a25, 0x13242f, 0x19313d, 0x21414d, 0x2b5460, 0x3d8a8c, 0x86e0d2};
static uint8_t night[NNIGHT], night_no[256];   /* their palette places, and back (255 = not one of them) */
#define MIST_H 96
static uint8_t mist_px[MIST_H][SCREEN_W / 8];   /* 1 = the mist or a trunk in it: the beam only hazes these */
static const uint8_t BAY[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
static void night_init(void)
{
    static int ready;
    if (ready) return;
    ready = 1;
    mset(night_no, 255, sizeof night_no);
    for (int i = 0; i < NNIGHT; i++) { night[i] = pal_find(NIGHT_RGB[i]); night_no[night[i]] = (uint8_t)i; }
}
static int wave(int ph) { int p = ph & 255, t = p & 127, a = t * (128 - t) / 64; return p & 128 ? -a : a; }   /* a smooth -64..64 over 256 */
static inline uint8_t shade_at(int x, int y, int v) { return night[iclamp((v + BAY[y & 3][(cam + x) & 3]) >> 4, 0, 6)]; }
static void npx(int x, int y, int v)       /* something near */
{
    if (x < 0 || x >= SCREEN_W || y <= TUN.hud_h || y >= SCREEN_H) return;
    g_fb[y * SCREEN_W + x] = shade_at(x, y, v);
    if (y < MIST_H) mist_px[y][x >> 3] &= (uint8_t)~(1 << (x & 7));
}
static void glow_px(int x, int y, int n) { if (x >= 0 && x < SCREEN_W && y > TUN.hud_h && y < SCREEN_H) g_fb[y * SCREEN_W + x] = night[n]; }
static void glow_round(int cx, int cy, int r, int amt)      /* light on what is there: amt more at the middle */
{
    for (int y = imax(TUN.hud_h + 1, cy - r); y <= imin(SCREEN_H - 1, cy + r); y++)
        for (int x = imax(0, cx - r); x <= imin(SCREEN_W - 1, cx + r); x++) {
            int d2 = (x - cx) * (x - cx) + (y - cy) * (y - cy), n = night_no[g_fb[y * SCREEN_W + x]];
            if (d2 < r * r && n < 6) g_fb[y * SCREEN_W + x] = shade_at(x, y, n * 16 + amt * (r * r - d2) / (r * r));
        }
}
static int off_screen(int x0, int x1) { return x1 < cam || x0 >= cam + SCREEN_W; }
static int canopy_in(int wx) { return iclamp((wx - CANOPY_X) * 256 / 170, 0, 256); }   /* 0..256: how closed it is */
/* How far the crowns hang down over column x (px under the top bar): the lowest of the round clumps by it */
static int clumps(int x, int cell, int seed, int least)
{
    int best = 0, c0 = x / cell;
    for (int c = c0 - 1; c <= c0 + 1; c++) {
        uint32_t h = hash32((uint32_t)c * 2654435761u + (uint32_t)seed);
        int d = iabs(x - (c * cell + (int)(h % (uint32_t)cell))), half = cell * 2 / 3 + (int)(h >> 8 & 7);
        if (d < half) best = imax(best, least + (int)(h >> 12) % 12 + 11 - d * d * 11 / (half * half));
    }
    return best;
}
static int crown(int wx) { return imax(clumps(wx, 27, 77, 6), 5 + wave(wx * 5) / 32) * canopy_in(wx) / 256; }
static int canopy_low(int wx) { return TUN.hud_h + 1 + crown(wx); }   /* screen row just under them */
static int giant_x(int i) { return i < 0 ? GATE_X : DARKER_X + 62 + i * GIANT_GAP + (int)(hash32((uint32_t)i * 2654435761u + 9u) % 34u); }
static int giant_w(int i) { return i < 0 ? GATE_W : 13 + (int)(hash32((uint32_t)i * 2654435761u + 9u) >> 8) % 12; }
static uint8_t crown_px[SCREEN_W];                          /* crown() of every column on the screen, worked out once a frame */
#define NGIANTS ((WORLD_W - DARKER_X - 60) / GIANT_GAP)
/* The mist, and what stands in it */
static void draw_mist(int i0, int g)
{
    int top = TUN.hud_h + 1, H = iclamp(g - top, 1, MIST_H - 1), now = (int)(R.now / 60 & 0xffffff);
    static uint8_t shaft_on[8];
    for (int k = 0; k < 8; k++) shaft_on[k] = (uint8_t)(24 + wave((int)(R.now / 90) + k * 71) * 10 / 64);
    static uint8_t shaft_x[8];
    for (int k = 0; k < 8; k++) shaft_x[k] = (uint8_t)(60 + hash32((uint32_t)k * 97u + 3u) % 150u);
    static uint8_t lowt[MIST_H], basev[MIST_H];
    for (int d = 0; d < H && d < MIST_H; d++) { lowt[d] = (uint8_t)(d * d / H); basev[d] = (uint8_t)(9 + lowt[d] * 48 / H); }
    int cf = -1, cm = -1, slope = 16384 / (H * 5);
    uint8_t tone[128];                                      /* shade_at's colour of v + dither */
    for (int k = 0; k < 128; k++) tone[k] = night[imin(k >> 4, 6)];
    uint32_t hf = 0, hm = 0;
    for (int i = i0; i < SCREEN_W; i++) {
        int wx = cam + i, fx = i + cam * 3 / 10 + 4000, mx = i + cam * 6 / 10 + 4000;
        int m1 = wave(fx * 2 + now / 2), m2 = wave(fx * 5 - now + 90), far_low = clumps(fx, 31, 5, 15);
        if (fx / 15 != cf) { cf = fx / 15; hf = hash32((uint32_t)cf * 2654435761u + 71u); }
        if (mx / 46 != cm) { cm = mx / 46; hm = hash32((uint32_t)cm * 2654435761u + 13u); }
        int f0 = (int)(hf >> 4 & 7), fw = 2 + (int)(hf & 3), m0 = 8 + (int)(hm >> 4 & 15), mw = 6 + (int)(hm & 3), lean = (int)(hm >> 9 & 7) - 3;
        int fu = fx % 15 - f0, mx0 = mx % 46 - m0, c0 = wx / 290, s0 = wx % 290;
        int y0 = top + imax(0, canopy_in(wx) == 256 ? crown_px[i] - 1 : 0), s1 = s0 - shaft_x[c0 & 7];   /* not what the canopy hides */
        if ((s1 >= 15 || s1 + H * 2 / 5 < 0 || (c0 * 7 & 3) == 1) && fu >= fw && (mx0 < -4 - H / 10 || mx0 > mw + 2 + H / 10)) {   /* mist and nothing in it: most columns */
            uint8_t *to = g_fb + y0 * SCREEN_W + i, *mp = &mist_px[y0][i >> 3], bit = (uint8_t)(1 << (i & 7));
            for (int y = y0; y < g; y++, to += SCREEN_W, mp += sizeof mist_px[0]) {
                int d = y - top, v = d < far_low ? d > far_low - 2 ? 19 : 11 + ((d * 5 + fx) % 9 == 0) * 5 : basev[d] + ((m1 * d + m2 * lowt[d]) * slope >> 14);
                *to = tone[iclamp(v, 2, 111) + BAY[y & 3][wx & 3]];
                *mp |= bit;
            }
            continue;
        }
        for (int y = y0; y < g; y++) {
            int d = y - top, low = lowt[d], fog = imax(0, d - H + 30) * 7;      /* 0..210 near the ground */
            int v = basev[d] + ((m1 * d + m2 * low) * slope >> 14);
            int s = s0 + d * 2 / 5 - shaft_x[c0 & 7], shaft = s >= 0 && s < 15 && (c0 * 7 & 3) != 1 ? shaft_on[c0 & 7] * imin(s + 1, 15 - s) / 8 : 0;
            int mu = mx0 - d * lean / 40;
            if (fu >= 0 && fu < fw) v -= 9 * (256 - fog) / 256;
            v += shaft * (H + d) / (2 * H);
            if (mu >= -(d < 8) && mu < mw + (d > H - 5) + (d > H - 3)) v = v - (17 + (mu == 0 ? -7 : 0)) * (256 - fog * 3 / 4) / 256;
            if (d < far_low) v = d > far_low - 2 ? 19 : 11 + ((d * 5 + fx) % 9 == 0) * 5;
            g_fb[y * SCREEN_W + i] = shade_at(i, y, imax(v, 2));
            if (y < MIST_H) mist_px[y][i >> 3] |= (uint8_t)(1 << (i & 7));
        }
    }
}
static int by_black(int x, int pad) { return x > BLACK_ICE0 - pad && x < BLACK_ICE1 + pad; }
static int giant_ok(int i) { return !by_black(giant_x(i), giant_w(i) + 16); }   /* none stand in the black river */
static void draw_giant(int k, int g)
{
    uint32_t h = hash32((uint32_t)k * 7919u + 3u);
    int w = giant_w(k), x = giant_x(k) - cam, top = TUN.hud_h + 1;
    if (x + w + 26 < 0 || x - w - 26 >= SCREEN_W) return;
    int hid = 99;                                           /* rows the canopy will cover anyway */
    for (int i = imax(0, x - w - 26); i <= imin(SCREEN_W - 1, x + w + 26); i++) hid = imin(hid, cam + i < CANOPY_X ? 0 : crown_px[i]);
    int hole = k >= 0 && (h & 3) == 1 ? g - 34 - (int)(h >> 5 & 7) : -99;       /* an old hollow */
    for (int y = top + imax(0, hid); y <= g; y++) {
        int bark = -99, spot = 0;
        int up = g - y, foot = up < 14 ? (14 - up) * (14 - up) * (w + 8) / 420 : 0, d = y - top;
        int hw = w / 2 + foot + (d < 24 ? (24 - d) * (24 - d) / 70 : 0), cx = x + wave(y * 3 + (int)(h & 255)) * 2 / 64;
        for (int i = -hw; i <= hw; i++) {
            int u = i * 64 / hw, bend = wave(y * 4 + u * 3) / 16;                /* the bark's ridges widen with the trunk */
            if (u / 9 != bark) { bark = u / 9; spot = hash32((uint32_t)(bark * 31 + y / 5 * 97) + h) % 5 == 0 ? 7 : 0; }
            int ridge = ((u + bend + 128) * w / 128) % 4, v = 8 + (ridge == 0 ? 13 : ridge == 2 ? 5 : 0) + spot;
            if (i == -hw) v = 40 - d / 4; else if (i == -hw + 1) v = 22;          /* the mist behind catches its edge */
            else if (i >= hw - 1) v = 0;
            if (foot > 5 && iabs(u) % 26 < 5) v = up < 5 ? 0 : v / 2;             /* between the feet */
            int hy = y - hole;
            if (iabs(hy) < 6 && i * i * 9 + hy * hy * 4 < 110) v = i * i * 9 + hy * hy * 4 > 74 ? 26 : 0;
            npx(cx + i, y, v);
        }
    }
}
static void draw_canopy(int i0)
{
    int top = TUN.hud_h + 1;
    for (int i = imax(0, CANOPY_X - cam); i < SCREEN_W; i++) {
        int wx = cam + i, e = crown_px[i], back = (clumps(wx, 35, 31, 12) + 2) * canopy_in(wx) / 256;
        uint32_t q = hash32((uint32_t)wx * 389u + 3u);
        for (int d = 0; d < imax(e, back); d++) {
            int in = e - 1 - d, v = d >= e ? (d == back - 1 ? 18 : 9) : 2;         /* the crowns behind are a little paler */
            if (in == 0) v = q & 1 ? 20 : 8;                                       /* leaves along the edge */
            else if (in > 0 && (in % 7 == 3 || in % 7 == 4) && ((wx + in / 7 * 5) / 3 % 4) < 2) v = in % 7 == 3 ? 17 : 10;   /* and in tiers over it */
            npx(i, top + d, v);
        }
        if (canopy_in(wx) > 200 && q % 23 == 0 && i >= i0) {                        /* old man's beard, stirring a little */
            int len = 6 + (int)(q >> 8) % 17;
            for (int k = 0; k < len; k++) npx(i + wave((int)(R.now / 24) + k * 9 + (int)(q >> 16)) * k / 640, top + imax(e, back) + k, 26 - k + (k % 3 == 0) * 8);
        }
    }
}
/* The ground: a thin, uneven snow, then dark soil with stones, and the giants' roots going down through it. A glow runs along
 * the roots (Claude's), brighter near your feet. */
static void draw_soil(int i0, int g)
{
    static uint8_t mott[256];
    static int16_t snow0[SCREEN_W], snow1[SCREEN_W], bed1[SCREEN_W], bed2[SCREEN_W];
    int snow_lo = 0, bed1_lo = 999, bed1_hi = 0, bed2_lo = 999, bed2_hi = 0;
    for (int k = 0; k < 256; k++) mott[k] = (uint8_t)(wave(k) / 26 + 8);
    for (int i = i0; i < SCREEN_W; i++) {
        int wx = cam + i;
        snow0[i] = (int16_t)(g - 1 - (wave(wx * 3) / 40 + wave(wx * 7 + 40) / 50 > 1)); snow1[i] = (int16_t)(g + 3 + wave(wx * 4 + 99) / 40);
        bed1[i] = (int16_t)(g + 34 + wave(wx) / 9 + wave(wx * 3) / 24); bed2[i] = (int16_t)(g + 82 + wave(wx + 120) / 7);
        snow_lo = imax(snow_lo, snow1[i]);
        bed1_lo = imin(bed1_lo, bed1[i]); bed1_hi = imax(bed1_hi, bed1[i]); bed2_lo = imin(bed2_lo, bed2[i]); bed2_hi = imax(bed2_hi, bed2[i]);
        for (int y = snow0[i]; y <= snow1[i]; y++) npx(i, y, y == snow1[i] ? 6 : y < g ? 84 : y == g ? 100 : 84 - (y - g) * 14);
    }
    for (int y = g + 2; y < SCREEN_H; y++) {                /* row by row, straight into the frame: most of the screen is this */
        uint8_t *row = g_fb + y * SCREEN_W;
        const uint8_t *b = BAY[y & 3];
        int v0 = 27 - imin(19, (y - g) / 6) - 8;
        int band = y > snow_lo && y < bed1_lo ? 0 : y > bed1_hi && y < bed2_lo ? 1 : y > bed2_hi ? 2 : -1;
        static const int8_t PALER[4] = {0, -3, -5, 9};      /* over, between and under the beds, and a bed itself */
        uint8_t tone[4][32];
        for (int n = 0; n < 4; n++) if (band < 0 || n == band) for (int k = 0; k < 32; k++) tone[n][k] = night[imax(0, v0 + PALER[n] + k) >> 4];
        if (band >= 0) {                                    /* the same soil all the way across, and its grain comes again every 128 px */
            int n = SCREEN_W - i0, done = imin(n, 128);
            for (int i = i0; i < i0 + done; i++) row[i] = tone[band][mott[((cam + i) * 2 + y * 5) & 255] + b[(cam + i) & 3]];
            for (; done < n; done += 128) mcpy(row + i0 + done, row + i0, (uint32_t)imin(128, n - done));
            continue;
        }
        for (int i = i0; i < SCREEN_W; i++)
            if (y > snow1[i]) row[i] = tone[y == bed1[i] || y == bed2[i] ? 3 : y > bed2[i] ? 2 : y > bed1[i]][mott[((cam + i) * 2 + y * 5) & 255] + b[(cam + i) & 3]];
    }
    for (int row = 0; row < 5; row++) for (int c = (cam + i0) / 58 - 1; c <= (cam + SCREEN_W) / 58; c++) {   /* stones */
        uint32_t h = hash32((uint32_t)(c * 131 + row * 7) + 17u);
        if (h % 3) continue;
        int rx = 4 + (int)(h >> 4 & 3), ry = 2 + (int)(h >> 7 & 1), x = c * 58 + 12 + row * 23 + (int)(h >> 9 & 31) - cam, y = g + 14 + row * 28 + (int)(h >> 14 & 7), v = 24 - row * 3;
        if (x - rx < i0) continue;
        for (int b = -ry; b <= ry; b++) for (int a = -rx; a <= rx; a++)
            if (a * a * ry * ry + b * b * rx * rx <= rx * rx * ry * ry) npx(x + a, y + b, b == -ry || (b == 1 - ry && a < 0) ? v + 24 : v + 9);
    }
}
/* The black river (Dec 26): bare ice, under it water that is black but for the current's streaks, a few glowing specks it carries and
 * the banks. black_in: how far from the ice's ends its bed is, d rows under the ice. */
#define BLACK_ICE 11                    /* rows of ice, as thick as the hole's picture has it */
static int black_in(int d) { return d < 6 ? 0 : (d - 6) * (d - 6) * 110 / (BLACK_D * BLACK_D) + wave(d * 7) / 24 + 2; }
static void swim(int kind, int x, int y, int d, uint32_t seed);
static void draw_got_away(void);
static void draw_set_free(void);
static void draw_black_river(int g)
{
    if (off_screen(BLACK_ICE0 - 4, BLACK_ICE1 + 4)) return;
    const int W = BLACK_ICE1 - BLACK_ICE0, x0 = BLACK_ICE0 - cam;
    static uint8_t ripple[256];
    for (int k = 0; k < 256; k++) ripple[k] = (uint8_t)(wave(k) / 18 + 4);
    for (int y = g - 2; y < SCREEN_H; y++) {
        int d = y - g, in = black_in(d), a = x0 + in, b = x0 + W - in, flow = (int)(R.now / 160);
        const uint8_t *q = BAY[y & 3];
        if (d >= 3 && d < BLACK_D) for (int e = 1; e < 5; e++) { npx(a - e, y, 60 - e * 10 - d / 5); npx(b + e, y, 60 - e * 10 - d / 5); }   /* the bank, washed pale */
        if (d >= BLACK_D) {                                 /* the bed */
            if (d < BLACK_D + 3) for (int i = imax(0, a - 3); i <= imin(SCREEN_W - 1, b + 3); i++) npx(i, y, 30 - (d - BLACK_D) * 7 + wave(cam + i) / 12);
            continue;
        }
        uint8_t *row = g_fb + y * SCREEN_W;
        int base = 22 - imin(18, (d - BLACK_ICE) * 2 / 3);
        const int i0 = imax(0, a), i1 = imin(SCREEN_W - 1, b);
        if (d >= BLACK_ICE) {                               /* the water: its ripple comes again every 128 px, like the soil's grain */
            uint8_t tone[32];
            int n = i1 + 1 - i0, done = imin(n, 128);
            for (int k = 0; k < 32; k++) tone[k] = night[iclamp((base + k - 4) >> 4, 0, 6)];
            for (int i = i0; i < i0 + done; i++) row[i] = tone[ripple[((cam + i) * 2 + d * 9 - flow) & 255] + q[(cam + i) & 3]];
            for (; done < n; done += 128) mcpy(row + i0 + done, row + i0, (uint32_t)imin(128, n - done));
            continue;
        }
        for (int i = i0; i <= i1; i++) {                    /* the ice: a skin of light on top, blown snow here and there, dark below, a crack now and then */
            int wx = cam + i, v;
            int snow = d <= 0 && wave(wx * 3 + 50) + wave(wx * 7) > 62;
            if (d < 0 && !(snow && d == -1)) continue;
            v = d <= 0 ? (snow ? 100 : 78) : d == BLACK_ICE - 1 ? 52 : 52 - d * 3 + (wave(wx * 3 + d * 40) > 52) * 10;
            if (d > 0 && d < 8 && (wx + d * (wx / 53 & 1 ? 1 : -1)) % 53 == 0) v = 74 - d * 3;
            row[i] = night[iclamp((v + q[wx & 3]) >> 4, 0, 6)];
        }
    }
    for (int k = 0; k < 16; k++) {                          /* the current: streaks gliding east */
        uint32_t h = hash32((uint32_t)k * 389u + 23u);
        int d = 9 + (int)(h >> 5) % (BLACK_D - 16), len = 7 + (int)(h >> 14 & 15), x = x0 + (int)((h & 1023) + R.now / (38 + (h >> 20 & 31))) % W, in = black_in(d);
        for (int i = 0; i < len; i++) if (x + i > x0 + in && x + i < x0 + W - in) {
            npx(x + i, g + d, 30 - iabs(2 * i - len) - d / 12);
        }
    }
    swim(F_BURBOT, BLACK_ICE0 + 150, 181, 60, 8017u);
    if (wels_seen()) swim(F_WELS, BLACK_ICE0 + 134, 155, 102, 7001u);
    static const struct { int16_t x, y, d; } EELS[] = {{58, 98, 110}, {200, 106, 100}, {150, 126, 110}, {84, 148, 70}};
    for (int k = 0; k < 4; k++) swim(F_EEL, BLACK_ICE0 + EELS[k].x, EELS[k].y, EELS[k].d, 9001u + (uint32_t)k * 10u);
    swim(F_ASP, BLACK_ICE0 + 80, 138, 180, 60013u); swim(F_ASP, BLACK_ICE0 + 170, 114, 140, 60029u);
    draw_got_away(); draw_set_free();
    for (int k = 0; k < 13; k++) {                          /* glowing specks, carried along; they come and go */
        uint32_t h = hash32((uint32_t)k * 7717u + 5u), t = R.now + (h & 0xffff);
        int d = 12 + (int)(h >> 8) % (BLACK_D - 20) + wave((int)(t / 40)) / 24, x = x0 + (int)((h & 1023) + R.now / (90 + (h >> 22 & 63))) % W, in = black_in(d) + 1;
        int on = wave((int)(t / 26));
        if (on < -30 || x < x0 + in || x > x0 + W - in) continue;
        glow_px(x, g + d, on > 40 ? N_GLOW : on > 0 ? N_GLOW_DIM : 5);
        if (on > 40 && k % 3 == 0) { glow_px(x - 1, g + d, 5); glow_px(x + 1, g + d, 5); glow_px(x, g + d - 1, 5); glow_px(x, g + d + 1, 5); }
    }
}
static void draw_root(int x0, int y0, int len, int reach, int w, uint32_t h, int kids)
{
    int me = px() - cam, far_ = iabs(reach) + 5 + w + kids * 50;   /* as far as it and its own roots can get */
    if (x0 + far_ < 0 || x0 - far_ >= SCREEN_W) return;
    for (int s = 0; s < len; s++) {
        if (y0 + s >= SCREEN_H) return;
        int t = s * 256 / len, out = reach * (512 - t) / 512 * t * 2 / 256;         /* out fast at first, then down */
        int x = x0 + out + wave(s * 5 + (int)(h & 255)) * 3 / 64, y = y0 + s, hw = w * (256 - t) / 512;
        for (int i = -hw; i <= hw; i++) npx(x + i, y, (i == -hw ? 44 : i == hw && hw ? 12 : 30) - t / 16);
        if (kids == 2 && y > y0 + 5) {                       /* the glow: a vein in the main roots, and pulses going down it */
            int near_ = iabs(x - me) + (y - y0) * 2 / 3, ph = (s - (int)(R.now / 45) + (int)(h >> 8 & 511)) & 511;
            if (ph < 6) glow_px(x, y, ph < 2 ? 5 : ph < 5 ? N_GLOW_DIM : near_ < 80 ? N_GLOW : N_GLOW_DIM);
            else if (near_ < 84) npx(x, y, 82 - near_ / 2);
        }
        if (kids && s > 8 && s % (24 + (int)(h >> 5 & 7)) == 9) {
            uint32_t q = hash32(h + (uint32_t)s);
            draw_root(x, y, (len - s) * 2 / 3, (q & 1 ? 1 : -1) * (12 + (int)(q >> 3 & 31)), imax(1, w * (256 - t) / 420), q, kids - 1);
        }
    }
}
static void draw_foot(int k, int g)                         /* what grows at a giant's foot: ferns, glowing mushrooms */
{
    uint32_t h = hash32((uint32_t)k * 6007u + 11u);
    int x = giant_x(k) - cam + (h & 1 ? 1 : -1) * (giant_w(k) + 5 + (int)(h >> 4 & 7)), fx = giant_x(k) - cam - (h & 1 ? 1 : -1) * (giant_w(k) + 9);
    for (int b = -3; b <= 3; b++) for (int s = 0; s < 11 - iabs(b); s++)           /* a fern, its fronds bowed */
        npx(fx + b * s * 2 / 5 + (b > 0 ? s * s / 40 : b < 0 ? -s * s / 40 : 0), g - s + iabs(b) * s * s / 34, 14 + s * 2 + (s & 1) * 10);
    if (h % 5) return;
    glow_round(x, g - 4, 21, 34 + wave((int)(R.now / 22) + (int)(h & 255)) / 8);
    static const int8_t CAP[3][3] = {{0, 7, 3}, {-6, 4, 2}, {5, 3, 2}};             /* x, height, half width */
    for (int c = 0; c < 3; c++) {
        int cx = x + CAP[c][0], cy = g - CAP[c][1], r = CAP[c][2];
        for (int y = cy + 1; y < g; y++) glow_px(cx, y, 6);
        for (int i = -r; i <= r; i++) glow_px(cx + i, cy, iabs(i) == r ? N_GLOW_DIM : N_GLOW);
        for (int i = 1 - r; i < r; i++) glow_px(cx + i, cy - 1, i < 0 ? N_GLOW : N_GLOW_DIM);
    }
    for (int c = 0; c < 4; c++) {                           /* spores drift up from them */
        uint32_t q = hash32(h + (uint32_t)c * 71u); int t = (int)((R.now + (q & 0xffff)) % 7000u);
        if (t < 5200) glow_px(x + wave(t / 14 + (int)(q >> 16)) * 7 / 64 + (int)(q >> 20 & 7) - 3, g - 8 - t / 150, t < 3200 ? N_GLOW_DIM : 6);
    }
}
/* Two hints of what is to come (Silver, Dec 26: "it is just a teaser"), only to look at, and faint: a stag out in the mist, and
 * under the roots the bones of something big. */
#define STAG_X (DARKER_X + 1090)             /* you see it ahead of you when you are about here */
#define BONES_X (DARKER_X + 1230)
static void draw_stag(int g)                                /* it goes with the middle trunks, and is not there when you get near */
{
    static const char STAG[29][31] = {
        "..g..g......g..g..............", "..g.gg......gg.g..............", "g.ggg........ggg.g............", "gg.g..........g.gg............",
        ".ggg.........ggg..............", "...gg.......gg................", "....gg.....gg.................", ".....gg...gg..................",
        "......#####...................", "....########..................", "..##o#######..................", ".###########..................",
        "..###..######.................", ".......#######................", "........#######...............", "........###################...",
        "........####################..", ".........###################.#", ".........####################.", ".........####################.",
        "..........##################..", "..........####.......#######..", "..........###.........###.##..", "..........##..........##..##..",
        "..........##..........##..##..", "..........##..........##...##.", "..........##..........##...##.", "..........##..........##...##.", "..........##..........##...##."};
    int sx = 160 + 98 + (STAG_X - 160 - cam) * 6 / 10, d = iabs(sx + 12 - (px() - cam)), seen = iclamp((d - 50) / 2, 0, 16);
    if (sx < -32 || sx >= SCREEN_W || !seen) return;
    int nod = (R.now / 1000) % 9 == 4;                      /* it looks up at you now and then */
    for (int j = 0; j < 29; j++) for (int i = 0; i < 30; i++) {
        char c = STAG[j][i];
        int x = sx + i, y = g - 32 + j + (nod && j < 13 ? -1 : 0);
        if (c == '.' || x < 0 || x >= SCREEN_W) continue;
        int fog = imax(0, j - 18) * 2;
        if (BAY[j & 3][i & 3] >= seen) continue;
        g_fb[y * SCREEN_W + x] = c == 'o' || c == 'g' ? night[N_GLOW_DIM] : shade_at(x, y, (j > 14 && (!j || STAG[j - 1][i] == '.') ? 58 : 3) + fog);
    }
}
static void draw_bones(int g)
{
    static const char SKULL[16][29] = {
        "..........########..........", "......###############.......", "....####################....", "..#######################...",
        ".#####....################..", ".####......###############..", "#####......################.", "#####......################.",
        "#######...#########..#####..", "##..#############....####...", "#...###########.....####....", ".##.##.##.###......####.....",
        "..#..#..#..........###......", "..#..#..#..#.....####.......", ".##################.........", "...#############............"};
    if (off_screen(BONES_X - 10, BONES_X + 170)) return;
    int x0 = BONES_X - cam, y0 = g + 46;
    for (int k = 0; k < 23; k++) {                          /* the back, bowed, and its ribs */
        int x = x0 + 27 + k * 6, y = y0 + 8 - wave(k * 5 + 4) / 6, v = 44 - k;
        for (int j = -1; j <= 2; j++) for (int i = -2; i <= 1; i++) npx(x + i, y + j, j < 0 ? v + 16 : i == 1 ? 14 : v);
        npx(x, y - 2, v); npx(x, y - 3, v - 12);
        if (k < 3 || k > 15 || k & 1) continue;
        int len = 40 - iabs(k - 8) * 3;
        for (int s = 0; s < len; s++) {
            int rx = x + wave(s * 128 / (len + 14)) * 11 / 64, ry = y + 3 + s;
            if (k == 10 && s > 18) break;                    /* one is broken */
            npx(rx, ry, v - s / 2 + 12); npx(rx + 1, ry, v - s / 2 - 6);
        }
    }
    for (int j = 0; j < 16; j++) for (int i = 0; i < 28; i++) {
        if (SKULL[j][i] != '#') { if (j > 3 && j < 9 && i > 3 && i < 12) npx(x0 + i, y0 + j, 0); continue; }
        int top = !j || SKULL[j - 1][i] != '#', low = j == 15 || SKULL[j + 1][i] != '#';
        npx(x0 + i, y0 + j, top ? 62 : low ? 26 : 48 - j - (hash32((uint32_t)(i / 2 * 31 + j / 2)) % 6 == 0) * 10);
    }
}
static void bpx(int x, int y, int body)      /* a bat's pixel: black against the mist, pale before the black, and in the light you see what it is */
{
    int q = lamp_on() ? lamp_q((x + cam - lamp_wx()) * lamp_dir(), y - vy(lamp_wy()), lamp_r()) : 999;
    if (x < 0 || x >= SCREEN_W || y <= TUN.hud_h || y >= SCREEN_H) return;
    uint8_t *p = &g_fb[y * SCREEN_W + x];
    *p = q < 200 ? body ? C_M : C_L : night_no[*p] < 3 ? night[body ? 3 : 4] : night[0];
}
static void draw_bat(int x, int y, uint32_t seed)           /* flying: wings up, level, down */
{
    static const char BAT[3][5][12] = {
        {"M.........M", "MM.......MM", ".MMM.M.MMM.", "...MMOMM...", ".....M....."},
        {"...........", "..MM.M.MM..", "MMMMMOMMMMM", "M..M.M.M..M", "..........."},
        {"...........", ".....M.....", "...MMOMM...", ".MMM.M.MMM.", "MM.......MM"}};
    static const uint8_t BEAT[4] = {0, 1, 2, 1};
    const char (*b)[12] = BAT[BEAT[(R.now + seed) / 55 & 3]];
    for (int j = 0; j < 5; j++) for (int i = 0; i < 11; i++) if (b[j][i] != '.') bpx(x - 5 + i, y - 2 + j, i > 3 && i < 7);
}
static void draw_bats(void)                                 /* over the night, in their own colours (bpx) */
{
    if (cam + SCREEN_W <= DARKER_X) return;
    for (int i = 0; i < NROOST; i++) {
        int rx = roost_x(i), n = roost_n(i), t = (int)imin(60000, (int)((R.now - R.bat_ms[i]) & 0x7fffffff));
        if (rx < cam - 200 || rx > cam + SCREEN_W + 200 || (R.bat_ms[i] && t >= BAT_MS)) continue;
        for (int k = 0; k < n; k++) {
            uint32_t h = hash32((uint32_t)(i * 16 + k) * 2654435761u + 5u);
            int x = rx + (k * 2 - n + 1) * 7 / 2 + (int)(h >> 20 & 3) - 1, y = canopy_low(x);
            if (!R.bat_ms[i]) {                              /* asleep, head down in folded wings; one stirs */
                int s = (R.now / 170 + h) % 23 == 0;
                for (int j = 0; j < 6; j++) for (int c = -1; c <= 1; c++) if ((j && j < 5) || !c) bpx(x + c - cam + s, y - 1 + j, !c);
                continue;
            }
            int u = t - (int)(h % 260); if (u < 0) u = 0;    /* down round the light, then up and away */
            int dir = h >> 9 & 1 ? 1 : -1, away = imax(0, u - 700);
            int fx = x + dir * (u * 14 / 1000 + away * (110 + (int)(h >> 10 & 63)) / 1000) + sway(640 + (int)(h >> 4 & 255), 13, h) * imin(u, 500) / 500;
            int fy = y + 4 + imin(u, 600) * (14 + (int)(h >> 16 & 15)) / 600 - away * 12 / 1000 + sway(410 + (int)(h >> 12 & 127), 5, h >> 3);
            draw_bat(fx - cam, fy, h);
        }
    }
    if (!lamp_on() || px() < DARKER_X + 100 || gutter_t() >= 0) return;
    uint32_t per = 11000, q = R.now / per, h = hash32(q * 97u + 41u);
    int t = (int)(R.now % per) - 1500 - (int)(h % 7000u), dir = h >> 13 & 1 ? 1 : -1;
    if (t >= 0 && t < 1700) draw_bat(lamp_wx() - cam + lamp_dir() * 34 + dir * (t - 850) * 130 / 1000, vy(GROUND_Y - 24) + sway(700, 8, h), h);
}
static void draw_darker_trees(void)
{
    night_init();
    mset(mist_px, 0, sizeof mist_px);
    if (cam + SCREEN_W <= CANOPY_X) return;
    int i0 = imax(0, GATE_X - cam), g = vy(GROUND_Y);
    for (int i = 0; i < SCREEN_W; i++) crown_px[i] = (uint8_t)crown(cam + i);
    draw_mist(i0, g);
    draw_stag(g);
    draw_soil(i0, g);
    draw_black_river(g);
    draw_bones(g);
    for (int k = -1; k < NGIANTS; k++) {
        int x = giant_x(k) - cam, w = giant_w(k);
        if (x < -110 || x > SCREEN_W + 110 || !giant_ok(k)) continue;
        uint32_t h = hash32((uint32_t)k * 4051u + 7u);
        for (int r = 0; r < 4; r++) {
            uint32_t q = hash32(h + (uint32_t)r * 13u);
            int side = r * 2 - 3;
            draw_root(x + side * w / 6, g + 3, 55 + (int)(q % 70u), side * (11 + (int)(q >> 8 & 15)), imax(3, w / 4), q, 2);
        }
    }
    for (int k = -1; k < NGIANTS; k++) if (giant_ok(k)) draw_giant(k, g);
    draw_canopy(i0);
    for (int k = 0; k < NGIANTS; k++) if (giant_ok(k)) draw_foot(k, g);
}
/* The thing: only its eyes, taller than you. Behind you while the flame is down, else out in front as you stand still. */
static void draw_stalker(int lx, int rad)
{
    int in, n = stalk(&in), g = gutter_t(), dir = lamp_dir(), x, y = vy(GROUND_Y - 27), wide = 5;
    if (g >= 350 && g < 1400) x = px() - cam - dir * 38;
    else if (n && g < 0) {
        if (in < 260) return;                               /* the blink, and it is nearer */
        x = lx + dir * (rad + 6 + (STALK_N - n) * 13); wide = 3 + (n > 2) + (n > 4);
    }
    else return;
    int big = wide > 4;
    gfx_light(x, y, 5 + wide, 40, 0, 0, SCREEN_W, SCREEN_H);
    for (int e = -1; e <= 1; e += 2) {
        int ex = x + (e > 0 ? wide - 2 : -wide);
        gfx_rect(ex, y, 2 + big, 1, C_R);
        if (big) { gfx_rect(ex + (e > 0 ? 0 : 1), y + 1, 2, 1, C_R); gfx_rect(ex + 1, y, 1, 1, C_Y); }
    }
}
/* The night over the finished picture. Three kinds of pixels: the forest's own colours (NIGHT) stay, the lamp warms them, and
 * only hazes the mist; all else (you, the sled, animals) is turned down to moonlight blue, and comes back in the light. */
#define DARK_STEPS 5
#define LAMP_STEPS 8
static uint8_t near_lut[LAMP_STEPS + 1][NNIGHT], haze_lut[LAMP_STEPS + 1][NNIGHT], thing_lut[LAMP_STEPS + 1][256], dusk_lut[DARK_STEPS][256], river_lut[256];
static int mix8(int a, int b, int l, int n) { return a + (b - a) * l / n; }
static void night_luts(void)
{
    static const uint32_t WARM[NNIGHT] = {0x0f0a0a, 0x261610, 0x452a1b, 0x6c4428, 0x966539, 0xc38f55, 0xe8bd80, 0x3d8a8c, 0x86e0d2};
    static int ready = -1, fish = -1;
    if (ready == TUN.night_pct && fish == TUN.black_fish_pct) return;
    ready = TUN.night_pct; fish = TUN.black_fish_pct;
    for (int c = 0; c < 256; c++) {                         /* a fish of the black river out of the lamp: its own colours, a little cold; its outline is the water's black */
        int r = (int)(PALETTE_RGB[c] >> 16 & 255), g = (int)(PALETTE_RGB[c] >> 8 & 255), b = (int)(PALETTE_RGB[c] & 255);
        river_lut[c] = c >= PAL_COLOURS ? (uint8_t)c : c == C_K ? night[0] : pal_near(r * fish * 8 / 1000 + 4, imin(255, g * fish / 100 + 14), imin(255, b * fish / 100 + 20));
    }
    for (int l = 0; l <= LAMP_STEPS; l++) {
        for (int n = 0; n < NNIGHT; n++) {
            int r = (int)(NIGHT_RGB[n] >> 16), g = (int)(NIGHT_RGB[n] >> 8 & 255), b = (int)(NIGHT_RGB[n] & 255), w = (int)WARM[n], hz = n >= N_GLOW_DIM ? 0 : l;
            near_lut[l][n] = pal_near(mix8(r, w >> 16, l, LAMP_STEPS), mix8(g, w >> 8 & 255, l, LAMP_STEPS), mix8(b, w & 255, l, LAMP_STEPS));
            haze_lut[l][n] = pal_near(r + 84 * hz / LAMP_STEPS, g + 46 * hz / LAMP_STEPS, b + 14 * hz / LAMP_STEPS);
            if (!l) near_lut[l][n] = haze_lut[l][n] = night[n];
        }
        for (int c = 0; c < 256; c++) {
            if (c >= PAL_COLOURS) { thing_lut[l][c] = (uint8_t)c; continue; }
            int r = (int)(PALETTE_RGB[c] >> 16 & 255), g = (int)(PALETTE_RGB[c] >> 8 & 255), b = (int)(PALETTE_RGB[c] & 255), p = ready;
            int nr = r * p * 8 / 1000 + 3, ng = g * p / 100 + 5, nb = b * p * 13 / 1000 + 9;
            thing_lut[l][c] = pal_near(mix8(nr, r, l, LAMP_STEPS), mix8(ng, g * 9 / 10, l, LAMP_STEPS), mix8(nb, b * 3 / 4, l, LAMP_STEPS));
            if (l < DARK_STEPS) dusk_lut[l][c] = l ? pal_near(mix8(r, nr, l, DARK_STEPS), mix8(g, ng, l, DARK_STEPS), mix8(b, nb, l, DARK_STEPS)) : (uint8_t)c;
        }
    }
}
/* Into the black river the headlamp shines through the ice: a cone under where you look, paler water in it and the fish's own colours. Out of it
 * they glimmer in them too (Silver, Dec 26: better looking; they were near black). */
static void black_light(int on, int lx, int g, int rad)
{
    if (off_screen(BLACK_ICE0, BLACK_ICE1)) return;
    int cx = lx + lamp_dir() * 7, reach = 100 * rad / imax(1, TUN.lamp_deep_px);
    on = on && on_black(cx + cam);
    for (int y = g + 4; y < SCREEN_H; y++) {
        uint8_t *row = g_fb + y * SCREEN_W;
        int d = y - g, half = 15 + d * 2 / 5, in = d < BLACK_D ? black_in(d) : SCREEN_W;
        int a = BLACK_ICE0 + in - cam, b = BLACK_ICE1 - in - cam;
        for (int i = imax(0, BLACK_ICE0 - cam); i <= imin(SCREEN_W - 1, BLACK_ICE1 - cam); i++) {
            int n = night_no[row[i]], dx = i - cx, l = 0;
            int lit = on && d < reach && iabs(dx) < half && i >= a && i <= b;
            if (!lit && n != 255) continue;
            if (lit) l = ((256 - dx * dx * 256 / (half * half)) * (reach - d) / reach * LAMP_STEPS * TUN.lamp_pct / 100 + BAY[y & 3][(cam + i) & 3] * 16) >> 8;
            if (n == 255) row[i] = l < 3 && d >= BLACK_ICE ? river_lut[row[i]] : thing_lut[d >= BLACK_ICE ? imin(LAMP_STEPS, l + 2) : l][row[i]];
            else if (n < 6) row[i] = night[imin(5, n + (l + 1) / 3)];
        }
    }
}
static void draw_darkest(void)
{
    if (cam + SCREEN_W <= GATE_X - DUSK_W) return;
    night_init(); night_luts();
    int i0 = imax(0, GATE_X - DUSK_W - cam), on = lamp_on(), dir = lamp_dir(), lx = lamp_wx() - cam, ly = vy(lamp_wy()), rad = on ? lamp_r() : 1, g = vy(GROUND_Y);
    for (int y = TUN.hud_h + 1; y < SCREEN_H; y++) {
        uint8_t *row = g_fb + y * SCREEN_W;
        int dy = y - ly, under = imax(0, y - g - 3), i1 = under >= 12 ? iclamp(GATE_X - cam, 0, SCREEN_W) : SCREEN_W;   /* deep in the ground it is all night's own colours */
        const int w0 = y > g + 3 ? BLACK_ICE0 - cam : SCREEN_W, w1 = BLACK_ICE1 + 1 - cam;   /* the black river's water is black_light's */
        for (int i = i0; i < i1; i++) {
            if (i >= w0 && i < w1) { i = w1 - 1; continue; }
            int dx = (i - lx) * dir, n = night_no[row[i]];
            int lit = on && under < 12 && dx > -LAMP_GLOW && dx < imax(rad, LAMP_GLOW);
            if (!lit && n != 255) { continue; }
            int b = BAY[y & 3][(cam + i) & 3], l = 0;
            if (lit) {
                int q = lamp_q(dx, dy, rad) + under * 24;    /* it hardly gets into the ground */
                if (q < 256) l = ((256 - q) * LAMP_STEPS * TUN.lamp_pct / 100 + b * 16) >> 8;
            }
            if (n != 255) { if (l) row[i] = y < MIST_H && mist_px[y][i >> 3] >> (i & 7) & 1 ? haze_lut[l][n] : near_lut[l][n]; continue; }
            int k = cam + i >= GATE_X ? DARK_STEPS : ((cam + i - (GATE_X - DUSK_W)) * DARK_STEPS * (LAMP_STEPS - l) * 2 / DUSK_W + b) >> 4;
            row[i] = k >= DARK_STEPS ? thing_lut[l][row[i]] : dusk_lut[k][row[i]];
        }
    }
    black_light(on, lx, g, rad);
    if (!on) return;
    draw_stalker(lx, rad);
    if (!R.wolf_mad || (R.wolf.xf >> 8) < DARKER_X - 60) return;
    draw_wolf_eyes();                                       /* it may have followed you in */
}
static void lamp_find(const Sprite *a, int f)              /* where the front of his hat is in this frame */
{
    int x0, x1, top = -1;
    const Sprite *p = parts_of(&a);
    if (p) top = gfx_part_top(p, f, 1, 2, &x0, &x1);
    if (top < 0) { lamp_dx = 5; lamp_dy = 28; return; }
    lamp_dx = x1 - a->ax; lamp_dy = a->ay - top - 2;
}
static void draw_lamp(void)                                 /* the crystal in a miner's lamp on the front of the hat */
{
    if (!lamp_on()) return;
    int x = lamp_wx() - cam, y = vy(lamp_wy()), d = lamp_dir(), low = gutter_t() >= 350;
    gfx_rect(d > 0 ? x - 1 : x, y - 1, 2, 3, C_I);         /* the reflector and the crystal in it */
    gfx_rect(x + d, y - 1, 1, 3, low ? C_M : C_Y); gfx_rect(x + d, y, 1, 1, low ? C_O : C_W);
    if (!low) gfx_rect(x + 2 * d, y, 1, 1, C_W);
}
/* Skis under a standing angler (Silver: of maple): the two boards of the 'ski' animation
 * (anim.py ski_board) with the boots at their standing place: far board at -3, near at +3, the
 * front tips turned up. o = column from the angler's centre in its facing. */
static void ski_board(int sx, int dir, int fx, uint8_t top, uint8_t edge)
{
    int y = vy(GROUND_Y + 1);
#define SKI_COL(o) (dir > 0 ? sx + (o) : sx - 1 - (o))
    for (int o = fx - 11; o <= fx + 12; o++) { gfx_rect(SKI_COL(o), y, 1, 1, top); gfx_rect(SKI_COL(o), y + 1, 1, 1, edge); }
    gfx_rect(SKI_COL(fx + 13), y - 1, 1, 1, top); gfx_rect(SKI_COL(fx + 14), y - 2, 1, 1, top); gfx_rect(SKI_COL(fx + 14), y - 1, 1, 1, edge);
#undef SKI_COL
}
static void draw_skis(int sx, int dir)
{
    ski_board(sx, dir, -3, C_M, C_K);
    ski_board(sx, dir, 3, C_O, C_M);
}

/* The next room to dig (Silver: "make the room building easier to notice, also when you're
 * not at the wall", then "thin outlines instead of the NEW ROOM text"): its walls as a thin
 * dashed line in the soil, the dashes creeping round, yellow when you have the logs, grey when
 * not; off screen, a blinking arrow at the screen's edge points the way. */
static void dig_dot(int x, int y, int k, uint8_t c)
{
    if (x >= 0 && x < SCREEN_W && y >= 0 && y < SCREEN_H && ((k + (int)(R.now / 140)) & 3) < 2) g_fb[y * SCREEN_W + x] = c;
}
static void dig_hint(int x0, int x1, int top, int bot, int label_row, const RoomInfo *ri)
{
    int ok = room_logs_ok(ri);
    uint8_t c = ok ? C_Y : C_L;
    int l = x0 - cam, r = x1 - 1 - cam, t = vy(top), b = vy(bot);
    if (r < 0 || l >= SCREEN_W) {
        if (!ok || R.now / 450 % 3 == 2) return;          /* off screen: only when you can dig, blinking */
        int bob = (int)(R.now / 160 % 6), d = bob > 3 ? 6 - bob : bob;
        if (r < 0) gfx_text_shadow(2 + d, vy(label_row + 4), "←", C_Y, C_K);
        else gfx_text_shadow(SCREEN_W - 10 - d, vy(label_row + 4), "→", C_Y, C_K);
        return;
    }
    int k = 0;                                            /* one walk round the box, so the dashes join up */
    for (int x = l; x <= r; x++) dig_dot(x, t, k++, c);
    for (int y = t + 1; y <= b; y++) dig_dot(r, y, k++, c);
    for (int x = r - 1; x >= l; x--) dig_dot(x, b, k++, c);
    for (int y = b - 1; y > t; y--) dig_dot(l, y, k++, c);
    /* Silver: no panel at the bottom (room for a floor further down later): near the face, the
     * room's name and the logs it takes are written inside its outline, each wood green or red */
    if (iabs(px() - (px() < x0 ? x0 : x1)) > 90 && !(px() >= x0 && px() < x1)) return;
    int cx = (l + r) / 2, ty = vy(label_row);
    gfx_text_small_c(cx, ty, ri->name, c, C_K);
    const int need[3] = {ri->spruce, ri->pine, ri->birch}, kind[3] = {TR_SPRUCE, TR_PINE, TR_BIRCH};
    char a[16];
    for (int i = 0, row = 0; i < 3; i++) {
        if (!need[i]) continue;
        SB sbb = sb(a, sizeof a); si(&sbb, need[i]); ss(&sbb, " "); ss(&sbb, TREE[kind[i]].name);
        gfx_text_small_c(cx, ty + 9 + 7 * row++, a, room_logs(kind[i]) >= need[i] ? C_G1 : C_R, C_K);
    }
}
/* The radio room at run time: the dial glows and notes float out of the speaker while it plays;
 * before it is dug, its dig face glows as you come near, like the other one. */
static void radio_fx(void)
{
    if (S.radio == 1) {
        if (!S.under) R.radio_on_ms = 0;                 /* off when you climb out */
        if (!R.radio_on_ms) return;
        int warm = imin(64, (int)((R.now - R.radio_on_ms) / 12));      /* valves warm up */
        int x0 = RADIO_X - cam, lvl = warm + sway(900, 10, 0);
        gfx_light(x0 + 34, vy(129), 22, lvl, x0, vy(66), x0 + RADIO_W, vy(158));
        for (int i = 0; i < 3; i++) {
            uint32_t t = (R.now - R.radio_on_ms + (uint32_t)i * 800u) % 2400u;
            if (R.now - R.radio_on_ms < (uint32_t)i * 800u) continue;
            int nx = x0 + 22 + i * 3 + (int)(t / 300) % 2, ny = vy(126) - (int)(t / 90);
            uint8_t c = t > 1800 ? C_O : C_Y;
            gfx_rect(nx, ny + 3, 2, 2, c); gfx_rect(nx + 1, ny, 1, 4, c); gfx_rect(nx + 2, ny, 1, 1, c);
        }
        return;
    }
    if (S.radio == 2) return;
    int fx = RADIO_X + 2, d = iabs(px() - fx);
    if (d >= 110) return;
    int lvl = (150 + sway(1600, 60, 0)) * (110 - d) / 110;
    gfx_light(fx - cam, vy(110), 44, lvl, RADIO_X - 18 - cam, vy(62), RADIO_X + 16 - cam, vy(160));
}

/* The radio room's aerial (Silver: tall, out into the sky, easy to see): a mast on the snow
 * above the room, guyed, with two crossbars, insulators, a rag that flutters and a red light
 * that blinks on top. Drawn over the sky at run time, so it can rise above the picture. */
static void draw_mast(void)
{
    if (S.radio != 1) return;
    int mx = RADIO_X + 44 - cam, base = vy(56), top = base - TUN.mast_h;
    if (mx < -40 || mx > SCREEN_W + 40) return;
    int hud = TUN.hud_h + TUN.hud_line;
    #define MP(x, y, c) do { if ((y) >= hud) gfx_rect((x), (y), 1, 1, (c)); } while (0)
    for (int t = 0; t <= 24; t++) {                                   /* guy wires from two thirds up */
        int gy = top + TUN.mast_h / 3;
        MP(mx - t, gy + (base - gy) * t / 24, C_L);
        MP(mx + 1 + t * 2 / 3, gy + (base - gy) * t / 24, C_L);
    }
    for (int y = top; y < base; y++) { MP(mx, y, C_W); MP(mx + 1, y, C_L); }
    for (int k = 0; k < 2; k++) {                                     /* crossbars with hanging ends */
        int y = top + 4 + k * 9, half = 9 - k * 3;
        for (int i = -half; i <= half + 1; i++) MP(mx + i, y, C_W);
        for (int d = 1; d <= 3; d++) { MP(mx - half, y + d, C_L); MP(mx + half + 1, y + d, C_L); }
        MP(mx - half, y + 1, C_I); MP(mx + half + 1, y + 1, C_I);
    }
    int f = (int)(R.now / 260) % 3;                                   /* the rag flutters */
    for (int i = 0; i < 4; i++) for (int j = 0; j < 3 - i / 2; j++) MP(mx + 2 + i, top + 1 + j + (f == 1 && i > 1), j == 0 ? C_R : C_O);
    if ((R.now / 700) % 2 == 0) { MP(mx, top - 1, C_R); MP(mx + 1, top - 1, C_R); MP(mx, top - 2, C_R); MP(mx + 1, top - 2, C_R); }
    else { MP(mx, top - 1, C_M); MP(mx + 1, top - 1, C_M); }
    #undef MP
}


/* ------------------------------------------------------------------ weather you can see (Silver, Dec 20)
 * Drawn over the outside strip (top bar to the snow) after everything else, with no art: snow
 * falling in three depths (near flakes move with the camera, far ones less), a blizzard's slanting
 * snow and grey haze, snow blown along the ground by the north wind, fog, glints on
 * the snow in frost and sun, and your breath in the cold. All from R.now: nothing saved. */
static int wx_top(void) { return TUN.hud_h + TUN.hud_line; }
/* No weather in the hatch's shaft while the picture shows it cut open. */
static int shaft_px(int x, int y) { return !HATCH_LOW && iabs(x + cam - HATCH_X) <= 7 && y >= vy(43 + HATCH_LOW) && (S.under || R.act == ACT_CLIMB_UP); }
/* Screen point x, y is inside the tent or on its walls, down to the lowest row of drifting snow: the walls lean, art/scripts/tent.py half(). */
static int tent_px(int x, int y)
{
    int r = y - vy(GROUND_Y - 51);
    return S.tent && r >= 0 && r <= 53 && iabs(x + cam - TENT_X) <= 27 + r * 16 / 51;
}
/* Every flake, grain and glint goes through here, and none of it gets into the tent (Silver, Dec 23); only your breath does. */
static uint8_t wx_breathing;
static void wx_px(int x, int y, uint8_t c) { if ((tent_px(x, y) || shaft_px(x, y)) && !wx_breathing) return; if (x >= 0 && x < SCREEN_W && y >= wx_top() && y < SCREEN_H) g_fb[y * SCREEN_W + x] = c; }
/* smooth 0..255 noise along a: hashes at every 'step', blended between them */
static int wx_noise(int a, int step, uint32_t seed)
{
    int i = a >= 0 ? a / step : (a - step + 1) / step, f = a - i * step;
    int v0 = (int)(hash32((uint32_t)i * 2654435761u + seed) & 255), v1 = (int)(hash32((uint32_t)(i + 1) * 2654435761u + seed) & 255);
    return v0 + (v1 - v0) * f / step;
}
/* n flakes falling at about fall px/s, blown sideways at wind px/s (+ = right), each at its own pace
 * and fluttering. near 0: far, small, slow and dim, drawn behind the trees; near 1: big and quick, in
 * front of everything. gust > 0: a storm. The wind comes in waves, flakes swing gust px with it and
 * draw slanting streaks, and the far snow blows past in thick and thin sheets. Never only a few: a
 * thin snowfall looks like falling stars (Silver). */
__attribute__((noinline)) static void wx_snow(int n, int fall, int wind, int gust, int near)
{
    int top = wx_top(), H = vy(GROUND_Y) + 1 - top;
    for (int i = 0; i < n; i++) {
        uint32_t h = hash32((uint32_t)i * 2654435761u + 977u + (uint32_t)near);
        int d = near * 2 + (int)(h & 1), sc = 45 + d * 25;            /* depth 0 far .. 3 near */
        int own = 80 + (int)(h >> 3 & 31), fy = imax(1, fall * sc / 100 * own / 100), fx = wind * sc / 100 * own / 100;
        int y = top + ((int)((h >> 8) % (uint32_t)H) + (int)(R.now % ((uint32_t)H * 1000u)) * fy / 1000) % H;
        int x = (int)((h >> 16) % 640u) - cam * (40 + d * 20) / 100 + (int)(R.now % 640000u) * fx / 1000;
        x += sway(2600 + (h >> 4) % 1800, 1 + d, h) + sway(900 + (h >> 7) % 700, 1, h >> 5);
        if (gust) x += sway(7000, gust, 0) * sc / 100 * (fx > 0 ? 1 : -1);
        x = ((x % 640) + 640) % 640 - 160;
        if (x < 0 || x >= SCREEN_W) continue;
        if (gust && !near && wx_noise(x + y + (int)(R.now % 4000000u) / 6, 70, 21u) < 90) continue;
        uint8_t c = d == 3 ? C_S : d ? C_L : C_B1;
        wx_px(x, y, c);
        if (gust) {
            int sx = fx > 0 ? -1 : 1;
            if (d == 3) { wx_px(x + sx, y - 1, C_L); wx_px(x + 2 * sx, y - 1, C_L); wx_px(x + 3 * sx, y - 1, C_B1); }
            else if (d) wx_px(x + sx, y, d == 2 ? C_L : C_B1);
        } else if (d == 3) {
            wx_px(x + 1, y, c); wx_px(x, y + 1, c); wx_px(x + 1, y + 1, C_L);
            if (!(h >> 9 & 7)) { wx_px(x, y, C_W); wx_px(x - 1, y, C_L); wx_px(x, y - 1, C_L); }    /* a big clump */
        } else if (d == 2) wx_px(x, y + 1, C_L);
    }
}
/* snow blown along the ground (Silver: natural, modest): fine grains in loose wisps that snake low over
 * the snow and thin out at their edges, the same way as the flakes in the air. The lowest grains are
 * slowed by the ground, the higher ones quicker and fainter. speed in px/s, a grain does 75-125 % of
 * it: keep that well over walking (~90) or the snow hangs beside you as you walk (Silver) */
__attribute__((noinline)) static void wx_drift(int n, int speed, int high)
{
    const uint8_t pale = pal_find(SNOW_PALE);
    int y1 = vy(GROUND_Y) + 1, t = (int)(R.now % 4000000u);
    for (int i = 0; i < n; i++) {
        uint32_t h = hash32((uint32_t)i * 40503u + 31u);
        int up = (int)((h >> 20) % 64u) * (int)((h >> 26) % 64u) / 64;              /* 0..62, mostly low */
        int sp = speed * (75 + up / 2 + (int)(h % 20)) / 100;
        int x = (int)((h >> 8) % 640u) - (int)(R.now % 640000u) * sp / 1000 - cam;
        x = ((x % 640) + 640) % 640 - 160;
        if (x < 0 || x >= SCREEN_W - 1) continue;
        int wisp = wx_noise(x + cam + t * speed / 1200, 85, 77u);                   /* where the wind lifts snow just now */
        if (wisp < 80 + (int)(h >> 3 & 63)) continue;
        int y = y1 - up * high / 64 - (wx_noise(x + cam + t * speed / 1000, 34, 5u) - 90) * high / 512;
        if (y > y1) continue;
        uint8_t u = g_fb[y * SCREEN_W + x];                                          /* over white snow a grain shows as its shadow */
        int white = u == C_W || u == C_S || u == pale;
        wx_px(x, y, white ? C_I : up > 40 ? C_B1 : i % 3 ? C_L : C_S);
        if (!(i & 3) && !white) wx_px(x + 1, y, up > 40 ? C_B1 : C_L);
    }
}
/* frost and sun: snow crystals glint for a moment here and there */
__attribute__((noinline)) static void wx_glints(int n)
{
    int y0 = vy(GROUND_Y - 6), y1 = vy(GROUND_Y + 1);
    for (int i = 0; i < n; i++) {
        uint32_t h = hash32((uint32_t)i * 69069u + R.now / 700u * 2246822519u);
        int x = (int)(h % (uint32_t)SCREEN_W), y = y0 + (int)((h >> 10) % (uint32_t)(y1 - y0));
        uint8_t c = g_fb[y * SCREEN_W + x];
        if (c == C_S || c == C_L || c == C_I) wx_px(x, y, C_W);
    }
}
/* your breath in the cold, outside: a puff every 2 s from the mouth, drifting forward and up */
__attribute__((noinline)) static void wx_breath(void)
{
    if (S.under || S.asleep || tent_warm() || R.act == ACT_CLIMB_DOWN || R.act == ACT_CLIMB_UP) return;
    uint32_t t = R.now % 2000u;
    if (t > 900) return;
    int dir = S.face > 0 ? 1 : -1, sit = R.jig_x && !R.act;
    int mx = px() + dir * 5 - cam, my = vy(GROUND_Y - (sit ? 23 : 31));
    int k = (int)t / 150;                                       /* 0..6: grows, rises, thins out */
    for (int i = 0; i < 1 + k / 3; i++) {
        uint32_t h = hash32((uint32_t)i * 131u + R.now / 2000u);
        if (k > 4 && (h & 1)) continue;
        int bx = mx + dir * (k + (int)(h % 3)), by = my - k / 2 - (int)((h >> 4) % 2);
        wx_px(bx, by, k < 3 ? C_S : C_L);
    }
}
/* Silver (Dec 21): two kinds of snowfall, a proper normal one and an all-out storm. near: see wx_snow */
static void snow_fx(int near)
{
    int k = TUN.wx_fx ? wx_kind(wx_now()) : -1;
    if (k == WX_BLIZZARD) wx_snow(near ? 1150 + sway(7000, 450, 1750) : 2000, 85, -180, 22, near);
    else if (k == WX_SNOW) wx_snow(near ? 380 : 750, 38, -8, 0, near);
}
static void weather_fx(void)
{
    if (!TUN.wx_fx) return;
    int k = wx_kind(wx_now());
    switch (k) {                      /* Silver: subtle, not flashy */
    case WX_BLIZZARD: {
        int g = sway(7000, 50, 1750) + 50;                    /* 0..100: the gust, rising and falling */
        wx_drift(500 + g * 4, 260, 24); snow_fx(1);
        break;
    }
    case WX_SNOW: snow_fx(1); break;
    case WX_NWIND: wx_drift(800, 170, 19); break;              /* only snow off the ground */
    case WX_LOWP: break;              /* heavy cloud: the stars are gone, no snow yet */
    case WX_FOG: break;               /* fog: the stars are gone (Silver: the haze pattern looked odd) */
    case WX_MOON: break;              /* draw_stars has the moon, behind the trees */
    case WX_FROST: wx_glints(5); break;
    case WX_SUN: wx_glints(3); break;
    default: break;                   /* thaw: quiet */
    }
    wx_breathing = 1;
    if (WEATHER[k].lo <= -10) wx_breath();
    wx_breathing = 0;
}


/* Stars and the full moon (Silver, Dec 21: "stay in place"): fixed on the screen, so the woods and
 * the lake pass in front of them as you walk. Drawn right after the picture and the bands, before
 * trees, mast and everything else. The art's own stars are taken out by art/export.py (unstar). */
static int sky_c(uint8_t c) { return c == C_B2; }
static int open_sky(int x, int y)
{
    int r = y - LIFT;
    if (x < 0 || x >= SCREEN_W || y < TUN.hud_h + TUN.hud_line) return 0;
    if (r < 0) return 1;
    if (r >= TUN.star_rows) return 0;
    const uint8_t *p = g_fb + y * SCREEN_W + x;
    int in = (x == 0 || sky_c(p[-1])) && (x == SCREEN_W - 1 || sky_c(p[1]));
    /* the sky is B2 with K dither at the top and B1 dither lower down; more K or B1 is a tree */
    return r < 14 ? sky_c(p[0]) || (in && (p[0] == C_K || p[0] == C_B1)) : in && p[0] == C_B2;
}
/* Northern lights (Silver picked, Dec 20) on frosty and full moon nights, and the moon's glow. The
 * lights hang as folded curtains: sharp and bright along the hem, fading upward in thin rays that
 * brighten and die slowly, in solid colours (Silver: no dither), art/export.py SKY_MIX. Fixed in the
 * sky, behind the trees. */
#define AUR_N 6
#define MOON_X 262
#define MOON_R 5
__attribute__((noinline)) static void draw_sky_light(int moon)
{
    static uint8_t aur[AUR_N + 1], glow[3][2], ready;
    static uint8_t hem[SCREEN_W], ray[SCREEN_W];
    if (!ready) {
        for (int i = 1; i <= AUR_N; i++) aur[i] = pal_mix(C_B2, 0x4fd6a4, i * 11 - 3);
        for (int i = 0; i < 6; i++) glow[i / 2][i & 1] = pal_mix(i & 1 ? C_B2 : C_K, 0xc3d4ea, 7 + i / 2 * 7);
        ready = 1;
    }
    const int top = TUN.hud_h + TUN.hud_line, bot = imin(SCREEN_H, LIFT + TUN.star_rows), my = top + 6;
    int t = (int)(R.now / 40u % 4000000u);                       /* 25 steps a second */
    for (int x = 0; x < SCREEN_W; x++) {
        int band = wx_noise(x - t / 5, 90, 13u), fold = wx_noise(x + t / 9, 26, 5u), fine = wx_noise(x * 4 + t / 3, 13, 7u);
        hem[x] = (uint8_t)(top + 12 + wx_noise(x + t / 7, 60, 11u) * 9 / 256 + fold * 4 / 256);
        ray[x] = (uint8_t)(iclamp((band - 70) * 2, 0, 255) * (90 + fold / 3 + fine * 80 / 256) / 255);
    }
    for (int y = top; y < bot; y++) {
        uint8_t *p = g_fb + y * SCREEN_W, was = C_B2;
        for (int x = 0; x < SCREEN_W; x++) {
            uint8_t c = p[x], left = was;
            was = c;
            int k = hem[x] - y, len = 5 + ray[x] / 12, lv = 0;    /* k rows above the hem */
            if (k >= 0 && k < len) lv = ray[x] * (len - k) / len * AUR_N / 210;
            else if (k == -1) lv = ray[x] / 110;                 /* the hem's soft edge */
            int dx = x - MOON_X, dy = y - my, d = moon ? dx * dx + dy * dy : 999;
            if (!lv && d > 169) continue;
            if (y >= LIFT && !(c == C_B2 || (sky_c(left) && (x == SCREEN_W - 1 || sky_c(p[x + 1])) && (c == C_K || c == C_B1)))) continue;
            if (c != C_K && c != C_B2 && c != C_B1) continue;    /* the stars shine through */
            if (d <= 169) p[x] = glow[d > 121 ? 0 : d > 72 ? 1 : 2][c != C_K];
            if (lv > (d <= 169)) p[x] = aur[imin(lv, AUR_N)];
        }
    }
    if (!moon) return;
    /* the full moon's face, with its seas */
    static const char FACE[11][12] = {
        "...SWWWS...", ".SWWLLWWWS.", ".WWLLLSWWW.", "SWLLLSSLWWS", "WWSLLSLLLWW", "WWWSSWSLLSW",
        "WWLSWWWSSWW", "SWLLSWWWWWS", ".WSLLSWWWW.", ".SWWSWWLWS.", "...SWWWS..."};
    for (int y = 0; y < 11; y++)
        for (int x = 0; x < 11; x++) {
            char f = FACE[y][x];
            int sy = my - MOON_R + y;
            if (f != '.') g_fb[sy * SCREEN_W + MOON_X - MOON_R + x] = f == 'W' ? C_W : f == 'S' ? C_S : C_L;
        }
}
/* clear nights (Silver picked, Dec 20): about once in 40 s a shooting star streaks across the sky */
__attribute__((noinline)) static void draw_meteor(void)
{
    uint32_t win = R.now / 40000u, h = hash32(win * 40503u + 17u), at = h % 37000u, t = R.now % 40000u;
    if (t < at || t >= at + 600u) return;
    int age = (int)(t - at), dir = h & 1 ? 1 : -1;
    int hx = 40 + (int)((h >> 8) % 240u) + dir * age / 8;                 /* the head: fast across, a little down */
    int hy = TUN.hud_h + TUN.hud_line + 2 + (int)((h >> 16) % 10u) + age / 24;
    for (int k = age < 450 ? 0 : (age - 450) / 15; k < 10; k++) {         /* the last 150 ms it burns out from the head */
        int x = hx - dir * k, y = hy - k / 3;
        if (open_sky(x, y)) g_fb[y * SCREEN_W + x] = k == 0 ? C_W : k < 4 ? C_S : k < 7 ? C_L : C_B1;
    }
}
#define HAZE_RGB 0x65738f                        /* as in art/export.py SKY_MIX */
#define NSTARS 96
static void draw_stars(void)
{
    if (R.cloudy) return;                                     /* no stars under cloud or fog */
    int wx = TUN.wx_fx ? wx_kind(wx_now()) : -1;
    const int top = TUN.hud_h + TUN.hud_line, rows = imax(1, LIFT + TUN.star_rows - top);
    for (int i = 0; i < NSTARS; i++) {
        uint32_t h = hash32((uint32_t)i * 2654435761u + 5u);
        int x = (i * SCREEN_W + (int)(h % SCREEN_W)) / NSTARS, y = top + (int)((h >> 10) % (uint32_t)rows);
        if (!open_sky(x, y)) continue;
        /* Silver: a little more sparkle. Every star flares up for half a second now and then on its
         * own beat, or dims for one; every 9th is a bright one that
         * flashes a small 4-point glint. As in a real sky most are faint, a few are bright */
        int big = i % 9 == 2;
        uint32_t per = 1800 + (h >> 4) % 2200, t = R.now + (h >> 8), k = hash32(h + t / per) % 8, f = t % per;
        uint8_t c = big ? C_S : i % 9 < 5 ? C_B1 : C_L;
        if (k < 4 && f < 540) {
            int peak = f >= 160 && f < 380;
            c = c == C_B1 ? C_L : peak || c == C_S ? C_W : C_S;
            if (big && peak) {
                static const int8_t D[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
                for (int j = 0; j < 4; j++)
                    if (open_sky(x + D[j][0], y + D[j][1])) g_fb[(y + D[j][1]) * SCREEN_W + x + D[j][0]] = C_L;
            }
        } else if (k == 7 && f < 900) c = c == C_S ? C_L : C_B1;
        g_fb[y * SCREEN_W + x] = c;
    }
    if (TUN.wx_fx) draw_meteor();
    if (wx == WX_FROST || wx == WX_MOON) draw_sky_light(wx == WX_MOON);
}

/* Mist lies on the bog in patches (Silver, Dec 30: "too thick, make it patches of fog"), flat below and round above, with clear air between them, more and
 * bigger in fog and thaw. All go with the wind, the way the snow blows (left): slowly on a calm day, in gusts and fast in a storm, the near ones faster. Three flat tones, no dither. front: the low ones before your boots, drawn after you. And on dark and foggy nights a will-o'-the-wisp
 * (virvatuli) far out. */
#define BOG_ROW(v) (LIFT + (v))
static void bog_mist(int front)
{
    static const struct { uint8_t foot, tall, step, pace; } BANK[4] = {{35, 6, 210, 55}, {42, 8, 250, 75}, {48, 7, 190, 100}, {54, 5, 230, 130}};      /* pace: % of the wind */
    static uint32_t blown, last;                                 /* 1/1000 px so far, so a change of weather changes the speed and not the place */
    static uint8_t lut[3][256];
    static int had = -1;
    if (cam >= BOG_W || S.under || !TUN.wx_fx) return;
    int wx = wx_kind(wx_now()), storm = wx == WX_BLIZZARD || wx == WX_NWIND, east = BOG_W - 30;
    if (!front) {
        int wind = wx == WX_BLIZZARD ? 80 : wx == WX_NWIND ? 55 : wx == WX_SNOW || wx == WX_LOWP ? 12 : wx == WX_FROST || wx == WX_MOON ? 5 : 8;      /* px/s */
        blown += (uint32_t)(imin((int)(R.now - last), 100) * wind * (60 + wx_noise((int)(R.now % 4000000u), 3500, 71u) * 80 / 255) / 100);
        last = R.now;
    }
    int from = wx == WX_FOG ? 140 : wx == WX_THAW || wx == WX_LOWP ? 152 : storm ? 180 : 162;      /* of 255: how much of the bog is clear */
    if (had != wx) for (int i = 0; i < 3; i++) for (int c = 0; c < PAL_COLOURS; c++) lut[i][c] = pal_mix(c, wx == WX_SUN ? 0xd9a7ae : wx == WX_MOON || wx == WX_FROST ? 0x8fa3c8 : 0x98a6bc, 10 + 9 * i);
    had = wx;
    for (int i = front ? 3 : 0; i < (front ? 4 : 3); i++) for (int x = 0; x < SCREEN_W; x++) {
        int at = cam + x, go = (int)(blown / 500u) * BANK[i].pace / 100;
        if (at >= east) break;
        int n = (wx_noise(2 * at + go + 9000, BANK[i].step, 61u + (uint32_t)i) * 7 + wx_noise(2 * at + go * 9 / 8 + 9000, 30, 67u + (uint32_t)i)) / 8 - from;
        if (n <= 0) continue;
        n = 70 - imin(n, 70);
        int h = imin(BANK[i].tall * (4900 - n * n) / 4900 + 1, (east - at) / 12), low = h / 4;      /* round, and it runs out towards the woods */
        for (int j = -low; j < h; j++) {
            uint8_t *p = g_fb + (BOG_ROW(BANK[i].foot) - 1 - j) * SCREEN_W + x;
            *p = lut[j < 0 || j >= h - 1 - h / 4 ? 0 : h > 4 && j < h / 2 ? 2 : 1][*p];
        }
    }
}
static void bog_wisp(void)
{
    static const uint8_t ROW[5] = {0, 1, 1, 1, 0};
    if (cam >= BOG_OLD || !TUN.wx_fx) return;
    int wx = wx_kind(wx_now());
    if (wx != WX_FOG && wx != WX_MOON && wx != WX_THAW) return;
    uint32_t win = R.now / 21000u, h = hash32(win * 7919u + 3u), u = R.now % 21000u;
    int life = 9000 + (int)(h % 5000u), x = 30 + (int)((h >> 8) % (uint32_t)(BOG_OLD - 30)) + vnoise(R.now, 2600, 5) / 5 - cam;
    if ((int)u > life || h >> 28 < 6 || x < 5 || x > SCREEN_W - 5 || iabs(x + cam - px()) < 60) return;      /* most of the time there is none, and it goes out when you come near */
    int y = BOG_ROW(41) + vnoise(R.now, 1700, 9) / 24, dim = imin((int)u, life - (int)u) < 700;
    gfx_light(x, y, 9, dim ? 40 : 90, 0, 0, SCREEN_W, SCREEN_H);
    for (int j = 0; j < 5; j++) gfx_rect(x - ROW[j] + (j ? 0 : (int)(R.now / 130u & 1)), y - 3 + j, 2 * ROW[j] + 1, 1, dim ? C_I : C_S);
    if (!dim) gfx_rect(x, y - 1, 1, 2, C_W);
}
/* Falling snow, storm and fog swallow the distance (Silver: "more realistic"): the picture's sky and
 * treeline are pulled toward the cloud's grey blue, in solid colours, while the near trees, drawn
 * later, stay clear. */
static void draw_haze(void)
{
    static uint8_t lut[256];
    static int had = -1;
    const uint8_t pale = pal_find(SNOW_PALE), shade = pal_find(SNOW_SHADE);
    int k = TUN.wx_fx ? wx_kind(wx_now()) : -1;
    int pct = k == WX_BLIZZARD ? 55 : k == WX_SNOW ? 30 : k == WX_FOG ? 55 : k == WX_LOWP ? 15 : 0;
    if (!pct) return;
    if (k == WX_FOG) pct -= 3 * iclamp((BOG_W - SCREEN_W / 2 - cam) / 20, 0, 10);      /* thinner the further you walk into the bog, where it lies in patches: bog_mist */
    if (had != k * 100 + pct) for (int c = 0; c < PAL_COLOURS; c++) lut[c] = pal_mix(c, HAZE_RGB, pct);
    had = k * 100 + pct;
    uint8_t *p = g_fb + wx_top() * SCREEN_W, *low = g_fb + (LIFT + 33) * SCREEN_W, *end = g_fb + vy(GROUND_Y - 2) * SCREEN_W;
    for (int left = 0; p < end; p++) {                       /* the snow on the ground stays white, not the flecks on the trees */
        #define SNOWY(c) ((c) == C_S || (c) == C_W || (c) == C_I || (c) == pale || (c) == shade)
        int c = *p, white = SNOWY(c);
        if (p < low || !white || !left || !SNOWY(p[1])) { *p = lut[c]; }
        else { }      /* snow in the small picture, but a bough in this one */
        left = white;
        #undef SNOWY
    }
}

/* Silver (Dec 21): whole round logs stacked with their cut ends out, as a real woodpile, each
 * about as thick as the trunks on the surface (5 px ends, art/scripts/log_ends.py): rows of per and
 * per - 1, each in the gaps of the one below, the bottom row first, in its tree's bark, the dark of
 * the pile showing between them. cnt: logs by order[]; more than show of them fill it in proportion. */
#define BOX_SHOW 30                                 /* the box by the stove: 7 + 6 + 7 + 6 + 4 */
static void draw_log_stack(int x0, int y0, int per, int shift, const uint8_t *order, const int *cnt, int show)
{
    int n = 0, k = 0, acc = 0;
    for (int i = 0; i < NTR; i++) n += cnt[i];
    show = imin(show, n);
    for (int i = 0, r = 0, c = 0; i < show; i++) {
        while (k < NTR - 1 && (i + 1) * n > (acc + cnt[k]) * show) acc += cnt[k++];
        int x = x0 + c * 5 + (r & 1) * shift, y = y0 - r * 4;
        gfx_rect(x + 1 - cam, vy(y + 5) - 4, 4, 3, C_K);                    /* the dark between */
        spr_world(&SPR_a_log_ends, order[k] * 2 + (hash32((uint32_t)i * 2654435761u + 7u) % 3 == 0), x, y, 0);
        if (++c == per - (r & 1)) { c = 0; r++; }
    }
}

/* The compost pile shrinks with every spadeful dug out of it; the ones left wriggle, each in its own time. Fed, it
 * grows again as the bones in it go. */
static void draw_compost(void)
{
    static const int8_t WORM_AT[5][2] = {{25, 4}, {18, 9}, {33, 11}, {11, 15}, {35, 17}};   /* from art/scripts/compost.py */
    const Sprite *s = &SPR_a_compost;
    int left = worms_left(), wait = worm_wait(), food = imin(5, (wait * 5 + TUN.worm_back_min - 1) / imax(1, TUN.worm_back_min)), dug = left <= 0 ? wait ? food : 5 : R.act == ACT_SPREAD ? iclamp(R.swings, 0, 4) : 5 - imin(5, left);
    int x = COMPOST_X - s->ax, y = GROUND_Y + 1 - s->ay;
    if (x >= cam + SCREEN_W || x + s->fw <= cam) return;
    spr_world(s, dug, x, y, 0);
    static const int8_t BONE_AT[5][2] = {{25, 20}, {10, 19}, {43, 19}, {17, 17}, {35, 17}};
    for (int i = 0; i < food; i++) {
        int bx = x + BONE_AT[i][0] - cam, by = vy(y + BONE_AT[i][1]);
        gfx_rect(bx, by, 5, 1, C_W); gfx_rect(bx, by - 1, 1, 3, C_W); gfx_rect(bx + 4, by - 1, 1, 3, C_S);
    }
    for (int i = dug; i < 5 && !wait; i++)
        spr_world(&SPR_a_worm, (int)((R.now + (uint32_t)i * 370u) / (uint32_t)(520 + i * 90) % 2), x + WORM_AT[i][0], y + WORM_AT[i][1], 0);
}

/* The lumps of bog iron under the moss, the pit he digs for one and the bare patch after it (art/scripts/bog_iron.py). Rows as in raba.py: 24 under the picture's 48th. */
static void draw_iron(void)
{
    for (int i = 0; i < NIRON; i++) {
        int x = IRON_X[i] - cam, y = LIFT + 48, dig = R.act == ACT_IRON && iron_at(px()) == i, st = dig ? iron_step() : 0;
        if (x < -20 || x > SCREEN_W + 20) continue;
        if (dig && R.swings) gfx_sprite(&SPR_a_iron_pit, imin(R.swings, 3) - 1, x - 14, y, S.face < 0);
        else if (S.iron_wait[i]) gfx_sprite(&SPR_a_iron_pit, 3, x - 14, y, 0);
        if (!S.iron_wait[i] && st < 30) gfx_sprite(&SPR_bog_iron, 0, x - 5, y + 7, i & 1);
    }
}
static void draw_iron_dug(int x)           /* what flies from the spade, and the lump on its way up to his hand */
{
    int t = iron_step(), ms = (int)((R.now - R.phase_start) * 400 / (uint32_t)imax(1, (int)R.phase_ms)), d = S.face, ix = x + IRON_SIDE * d, g = vy(GROUND_Y);
    for (int k = 0; k < 3; k++) {
        int u = ms - k * 100 - 60;                                 /* 0..39 on its way to the heap */
        if (u < 0 || u > 39) continue;
        for (int j = 0; j < 3; j++) {
            int v = iclamp(u - j * 3, 0, 39), cx = ix + d * (2 + (9 + 2 * j) * v / 40), cy = g - 12 + 12 * v / 40 - 10 * 4 * v * (40 - v) / 1600;
            gfx_rect(cx - 1, cy - 1, 3 - (j > 0), 3 - (j > 0), C_K); gfx_rect(cx, cy, 1, 1, C_M);
        }
    }
    if (t < 30) return;
    int u = imin(40, (ms - 300) * 100 / 100), hx = x + 10 * d, x0 = ix + (hx - ix) * u / 40, y0 = g + 6 + (-26) * u / 40;
    gfx_sprite(&SPR_bog_iron, 0, x0 - 5 - cam, y0 - 4, d < 0);
}

/* The old willow in the bog, with its bark or stripped (art/scripts/willow.py). */
static void draw_willow(void)
{
    static const uint8_t BARK_ROW[8] = {0, 43, 46, 50, 54, 58, 64, 64}, COL[4] = {25, 29, 32, 36};   /* a pull bares a third of the trunk down to this row of the picture, frame by frame */
    if (iabs(WILLOW_X - cam - SCREEN_W / 2) >= SCREEN_W / 2 + 32) return;
    spr_anchor(&SPR_a_willow, S.willow_wait > 0, WILLOW_X, GROUND_Y, 0);
    if (R.act != ACT_FIBRE) return;
    int st = bark_step(), x0 = WILLOW_X - SPR_a_willow.ax - cam, y0 = vy(GROUND_Y - SPR_a_willow.ay + SPR_a_willow.h) - SPR_a_willow.h;
    for (int k = 0; k <= st / 8; k++) {
        int c = S.face > 0 ? k : 2 - k;                    /* his side first */
        gfx_clip_x0 = imax(0, x0 + COL[c]); gfx_clip_x1 = imax(0, x0 + COL[c + 1]); gfx_clip_y1 = imax(0, y0 + (k < st / 8 ? 64 : BARK_ROW[st % 8]));
        spr_anchor(&SPR_a_willow, 1, WILLOW_X, GROUND_Y, 0);
    }
    gfx_clip_x0 = 0; gfx_clip_x1 = gfx_clip_y1 = 0x7fff;
}

/* Christmas (Silver, Dec 24): from xmas_from to xmas_to (month * 100 + day, by the device's own date) the spruces
 * you can chop wear a star, baubles and lights. Drawn here, over the tree's picture: x, row in it. When the
 * tree comes down they drop off it. The spruces of the dark forest stay bare. */
static int xmas(void)
{
    int64_t z64 = (R.now_s + plat_utc_offset()) / 86400 + 719468;       /* days since March 1 of year 0 */
    uint32_t doe = (uint32_t)(z64 % 146097), yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    int md = (int)((mp < 10 ? mp + 3 : mp - 9) * 100 + doy - (153 * mp + 2) / 5 + 1);
    return TUN.xmas_from <= TUN.xmas_to ? md >= TUN.xmas_from && md <= TUN.xmas_to : md >= TUN.xmas_from || md <= TUN.xmas_to;
}
static const uint8_t XLIGHT[][2] = {{14, 11}, {16, 12}, {18, 11}, {12, 20}, {14, 22}, {17, 23}, {20, 21}, {9, 31}, {12, 33}, {15, 34}, {19, 34}, {22, 32},
                                    {6, 42}, {9, 44}, {13, 46}, {17, 46}, {21, 45}, {25, 43}, {3, 53}, {7, 55}, {12, 56}, {17, 56}, {22, 55}, {27, 53}};
static const uint8_t XBALL[][2] = {{15, 16}, {11, 27}, {18, 28}, {8, 38}, {15, 39}, {22, 37}, {5, 49}, {12, 51}, {19, 50}, {25, 48}};
static void draw_xstar(int x, int y)       /* its middle, on the screen */
{
    gfx_rect(x, y - 3, 1, 7, C_Y); gfx_rect(x - 3, y, 7, 1, C_Y); gfx_rect(x - 1, y - 1, 3, 3, C_Y);
    gfx_rect(x, y - 1, 1, 3, C_W); gfx_rect(x - 1, y, 3, 1, C_W);
}
static void draw_xmas(int i, int wx, int fall_ms)      /* tree i, its picture's left edge; fall_ms: since it started to fall, or -1 */
{
    const uint8_t BALL[3] = {C_R, C_Y, C_L}, LIGHT[4] = {C_Y, C_R, C_W, C_L};
    int x0 = wx - cam;
    if (x0 <= -40 || x0 >= SCREEN_W + 8) return;
    int drop = fall_ms < 0 ? 0 : fall_ms * fall_ms / 6000;              /* px fallen */
    for (int k = 0; k < (int)(sizeof XBALL / sizeof XBALL[0]); k++) {
        int x = x0 + XBALL[k][0], y = -9 + XBALL[k][1] + drop;
        if (drop && y > GROUND_Y - 1) { y = GROUND_Y - 1; x += (k & 1 ? 1 : -1) * imin(6, fall_ms / 160); }     /* they roll a little */
        gfx_rect(x, vy(y), 2, 2, BALL[(k + i) % 3]);
        gfx_rect(x, vy(y), 1, 1, C_W);
    }
    draw_xstar(x0 + 16, vy(imin(-7 + drop, GROUND_Y - 3)));
    if (fall_ms >= 0) return;                                            /* the lights are out */
    for (int k = 0; k < (int)(sizeof XLIGHT / sizeof XLIGHT[0]); k++) {
        uint32_t ph = (R.now + hash32((uint32_t)(i * 64 + k)) % 2400u) % 2400u;     /* each blinks in its own time */
        if (ph < 1700) gfx_rect(x0 + XLIGHT[k][0], vy(-9 + XLIGHT[k][1]), 1, 1, LIGHT[(k + i) & 3]);
    }
}

/* The raven on the bunker's roof. With a radio it flies up on the aerial's upper crossbar when you come out or walk up to it, and now and then
 * by itself (out: climbing out, not before the lid flies open and its snow with it; Silver, the same day); it comes down again once you are gone (Silver, Dec 30: "when the player goes outside the crow flys on the antenna"; the times are
 * Claude's). Without a radio it hops about on the roof and stays when you walk past (Silver, Dec 30; until then it was not there when you were near). Scenery: not saved, and hash32, not the game's own dice, moves it. */
enum { RAVEN_MS = 1900 };
static int raven_x(uint32_t t, int *back) { int off; *back = pingpong(t, 23000, 34, &off); return OFS + 404 + off; }
static void draw_raven(void)
{
    if (!SPR_a_raven_hop.frames) return;
    int back, gx = raven_x(R.now, &back), out = !S.under && (int32_t)(R.now - R.lid_t) >= 50, near = out && iabs(px() - (OFS + 421)) < 80, el = (int)imin(60000, (int)(R.now - R.raven.t));
    uint32_t h = hash32(R.now * 37u + 11u);
    if (S.radio != 1) {
        R.raven.up = 0; R.raven.until = 0;
        spr_anchor(&SPR_a_raven_hop, anim_frame(&SPR_a_raven_hop, 0), gx, 46, back);
        return;
    }
    if (!R.raven.until) { R.raven.t = R.now - 60000u; R.raven.until = (R.now + 12000 + h % 30000) | 1; el = 60000; }
    int due = (int32_t)(R.now - R.raven.until) >= 0;
    if (!R.raven.up && (near || (el >= RAVEN_MS && due))) {
        if (el < RAVEN_MS) R.raven.t = R.now - (uint32_t)(RAVEN_MS - el);      /* on its way down: it turns round where it is */
        else { R.raven.t = R.now; R.raven.x = (int16_t)gx; }
        R.raven.up = 1; R.raven.until = (R.now + RAVEN_MS + 15000 + h % 20000) | 1;
    } else if (R.raven.up && !near && el >= RAVEN_MS && due) {
        int b;
        R.raven.t = R.now; R.raven.x = (int16_t)raven_x(R.now + RAVEN_MS, &b);
        R.raven.up = 0; R.raven.until = (R.now + RAVEN_MS + 35000 + h % 50000) | 1;
    }
    el = (int)imin(60000, (int)(R.now - R.raven.t));
    int mx = RADIO_X + 37, top = vy(56) - TUN.mast_h + 2, snow = vy(46);       /* its feet on the bar's left arm, clear of the rag and the lamp */
    if (el < RAVEN_MS) {
        int k = el * 256 / RAVEN_MS, f = R.raven.up ? k : 256 - k, e = f * f / 256 * (768 - 2 * f) / 256;
        int x = R.raven.x + (mx - R.raven.x) * (f + e) / 512, y = snow + (top - snow) * e / 256, fr = anim_frame(&SPR_a_raven_fly, 0), flip = !R.raven.up;
        gfx_sprite(&SPR_a_raven_fly, fr, x - (flip ? SPR_a_raven_fly.fw - 1 - SPR_a_raven_fly.ax : SPR_a_raven_fly.ax) - cam, y - SPR_a_raven_fly.ay, flip);
    } else if (R.raven.up) {
        int flip = hash32(R.now / 2300u + 5u) % 3 == 0;                      /* it looks about */
        gfx_sprite(&SPR_a_raven_hop, 5, mx - (flip ? SPR_a_raven_hop.fw - 1 - SPR_a_raven_hop.ax : SPR_a_raven_hop.ax) - cam, top - SPR_a_raven_hop.ay, flip);
    } else spr_anchor(&SPR_a_raven_hop, anim_frame(&SPR_a_raven_hop, 0), gx, 46, back);
}

/* Tiny birds in the trees (Silver, Dec 24): each sits on a tree, looks about and pecks, and flits to another
 * one near now and then, or at once when you chop its tree. Scenery: not saved, and hash32, not the
 * game's own dice, moves them. Two perches a kind of tree, in its picture: x, and the row under the feet. */
static const int8_t PERCH[NTR][2][2] = {[TR_SPRUCE] = {{16, 2}, {24, 24}}, [TR_BIRCH] = {{15, 3}, {23, 23}},
                                        [TR_PINE] = {{10, 7}, {21, 7}}, [TR_MAPLE] = {{14, 6}, {20, 6}}};
static int bird_ok(int b, int i)          /* may bird b land on tree i */
{
    if (tree(i)->left <= 0 || R.chop == i || R.chop_to == i + 1) return 0;
    for (int o = 0; o < NBIRDS; o++) if (o != b && R.bird[o].until && R.bird[o].on == i) return 0;
    return 1;
}
static int perch_y(int i, int p, int noel) { int k = TREE_POS[i].kind; return -10 + PERCH[k][p][1] - (noel && k == TR_SPRUCE && !p ? 3 : 0); }   /* up on the star at Christmas */
static void draw_birds(void)
{
    int noel = xmas();
    for (int b = 0; b < NBIRDS; b++) {
        uint32_t h = hash32(R.now * 31u + (uint32_t)b * 7919u);
        if (!R.bird[b].until) {               /* spread over the woods at the start */
            R.bird[b].on = R.bird[b].from = (uint8_t)(b * NTREES_ALL / NBIRDS);
            R.bird[b].pon = R.bird[b].pfrom = h & 1; R.bird[b].t = R.now - 60000u; R.bird[b].until = (R.now + 3000 + h % 15000) | 1;
        }
        int on = R.bird[b].on, shoo = R.chop == on || tree(on)->left <= 0;
        int x1 = TREE_POS[on].x - 16 + PERCH[TREE_POS[on].kind][R.bird[b].pon][0], y1 = perch_y(on, R.bird[b].pon, noel);
        int from = R.bird[b].from, x0 = TREE_POS[from].x - 16 + PERCH[TREE_POS[from].kind][R.bird[b].pfrom][0], y0 = perch_y(from, R.bird[b].pfrom, noel);
        int ms = 300 + iabs(x1 - x0) * 9, el = (int)imin(60000, (int)(R.now - R.bird[b].t)), kind = b & 1 ? 4 : 0;
        if (el < ms) {                        /* in the air: up and over, wings going */
            int x = x0 + (x1 - x0) * el / ms, k = el * 256 / ms, y = y0 + (y1 - y0) * k / 256 - 12 * 4 * k * (256 - k) / 65536;
            spr_anchor(&SPR_a_birds, kind + 2 + (int)(R.now / 90 & 1), x, y, x1 < x0);
            continue;
        }
        if (shoo || (int32_t)(R.now - R.bird[b].until) >= 0) {   /* off to a tree near by; any tree when its own is coming down */
            int best = -1, n = 0;
            for (int far = 0; far <= shoo && best < 0; far++)
                for (int i = 0; i < NTREES_ALL; i++)
                    if (i != on && (far || iabs(TREE_POS[i].x - TREE_POS[on].x) < 260) && bird_ok(b, i) && hash32(h + (uint32_t)i) % (uint32_t)++n == 0) best = i;
            R.bird[b].until = (R.now + 6000 + h % 22000) | 1;
            if (best >= 0) {
                R.bird[b].from = (uint8_t)on; R.bird[b].pfrom = R.bird[b].pon;
                R.bird[b].on = (uint8_t)best; R.bird[b].pon = h >> 8 & 1; R.bird[b].t = R.now;
            }
        }
        if (tree(on)->left <= 0) continue;    /* nothing to sit on */
        uint32_t look = hash32(R.now / 1300u + (uint32_t)b * 131u);
        spr_anchor(&SPR_a_birds, kind + (look % 3 == 0 && R.now % 1300u % 400u < 170), x1, y1, look >> 8 & 1);
    }
}

static void draw_frog(void)
{
    const Sprite *s = &SPR_a_frog;
    if (cam > FROG_POOL + 20 || cam + SCREEN_W < FROG_X - 20) return;
    int t = (int)(R.now - R.frog_t);
    if (R.frog == FROG_SITS) {                 /* a double croak now and then, a blink between */
        int c = (int)(R.now % 7300), f = (c < 1500 && c % 500 < 280) ? 2 : (c > 3900 && c < 4050) || (c > 5600 && c < 5750) ? 1 : 0;
        spr_anchor(s, f, FROG_X, GROUND_Y, 0);
    } else if (R.frog == FROG_SWIMS) {
        spr_anchor(s, 4, FROG_POOL, GROUND_Y - 1 + (t / 900 & 1), 0);
        if (t < 420)                           /* the splash */
            for (int i = 0; i < 6; i++) {
                int dir = i & 1 ? 1 : -1, x = FROG_POOL + dir * (2 + (i + 2) * t / 120), up = (10 + i * 3) * t / 200 - t * t / 6000;
                gfx_rect(x - cam, vy(GROUND_Y - 3 - imax(0, up)), 1, 1, i % 3 ? C_S : C_W);
            }
    } else {
        int in = R.frog == FROG_IN, k = imin(t, FROG_LEAP_MS) * 100 / FROG_LEAP_MS;
        int x = in ? FROG_X + (FROG_POOL - FROG_X) * k / 100 : FROG_POOL - (FROG_POOL - FROG_X) * k / 100;
        spr_anchor(s, 3, x, GROUND_Y - 14 * k * (100 - k) / 2500, !in);
    }
}

/* The ice fishing tent (Silver, Dec 23), cut open like the bunker: the fire in its stove, smoke from its pipe, and
 * under the ice how long the stove lasts. */
static int line_end(int hx)                     /* the picture row a line in a hole at hx hangs down to */
{
    return on_black(hx) ? iclamp(130 - iabs(hx - (BLACK_ICE0 + BLACK_ICE1) / 2) / 3, 70, 100) : on_river(hx) ? iclamp(118 - iabs(hx - RIVER_X - RIVER_W / 2), 70, 100)   /* deepest mid-river */
                        : iclamp(60 + (hx - OFS - 610) * 6 / 10, 70, 100);
}
static void hole_tag(int cx, int y, int hot, const char *text, uint8_t c, int pct);
static int gear_cap(int g) { return g == F_NET ? net_cap() : hooks_baited(); }
__attribute__((noinline)) static void draw_gear_box(int g, int cx, int y)  /* how many fish are in the net or on the longline */
{
    int n = gear_fish(g), cap = gear_cap(g);
    char buf[16];
    SB b = sb(buf, sizeof buf);
    if (!cap) { hole_tag(cx - cam, vy(y), 0, "NO BAIT", C_G1, -1); return; }
    si(&b, n); ss(&b, "/"); si(&b, cap);
    hole_tag(cx - cam, vy(y), n >= cap, buf, C_G1, n * 100 / cap);
}
/* The net between its two holes (Dec 25): as wide as they are apart and less deep near the shore, so it is drawn here (net.png is only for the wiki). */
static void draw_net(void)
{
    int a, b;
    if (gear_ends(F_NET, &a, &b) < 2) return;
    int x0 = S.holes[a].x, x1 = S.holes[b].x, w = x1 - x0, y = 60, h = iclamp(line_end(x0) - y, 12, 34);
    if (x1 + 30 < cam || x0 - 30 > cam + SCREEN_W) return;
    for (int x = 0; x <= w; x++) {
        int sx = x0 + x - cam, sag = 8 * x * (w - x) / imax(1, w * w);   /* 2 rows in the middle */
        if (sx < 0 || sx >= SCREEN_W) continue;
        for (int r = sag + 1; r < h - 2; r++) if ((x + r - sag) % 6 == 0 || (x - r + sag + 600) % 6 == 0) gfx_rect(sx, vy(y + r), 1, 1, r & 1 ? C_L : C_I);
        gfx_rect(sx, vy(y + sag), 1, 1, C_O);
        if (x % 9 >= 3 && x % 9 <= 5) gfx_rect(sx, vy(y + sag - 1), 1, 1, C_Y);                              /* floats */
        if (x % 9 == 4) { gfx_rect(sx, vy(y + h - 2), 1, 1, C_S); gfx_rect(sx, vy(y + h - 1), 1, 1, C_L); }   /* stones hold it down */
    }
    for (int k = 0; k < net_fish(); k++) {                   /* spread out, up and down */
        int f = k & 1 ? F_WHITEFISH : F_ROACH, fx = x0 + 1 + k * imax(0, w - 26) / imax(1, net_cap() - 1), fy = y + 3 + k * 3 % 4 * imax(0, h - 13) / 3;
        fish_net(f, hook_len(f, swim_cm(f, (uint32_t)k * 7919u + 3u)), fx + 10, fy + 5, k & 1, (uint32_t)k);
    }
    draw_gear_box(F_NET, (x0 + x1) / 2, y + h + 4);
}
static int long_cm(int k) { return swim_cm(S.on_hook[k], (uint32_t)S.hook_cm[k] * 131u + (uint32_t)k * 7919u + S.on_hook[k]); }      /* only looks: its size is settled when it is lifted */
/* The longline between its two holes (Silver, Dec 27): a cord with a hook every so often, the bait on it or the fish that took it. */
static void draw_long(void)
{
    int a, b, n = long_hooks(), fish = long_fish();
    if (gear_ends(F_LONG, &a, &b) < 2) return;
    int x0 = S.holes[a].x, x1 = S.holes[b].x, w = imax(1, x1 - x0), deep = 0;
    if (x1 + 50 < cam || x0 - 50 > cam + SCREEN_W) return;
    for (int x = 0; x <= w; x++) gfx_rect(x0 + x - cam, vy(61 + 12 * x * (w - x) / (w * w)), 1, 1, C_O);
    for (int k = 0; k < n; k++) {
        int x = (2 * k + 1) * w / (2 * n), top = 61 + 12 * x * (w - x) / (w * w), end = top + 6 + (n > 1 ? (2 * k < n ? 2 * k : 2 * k - ((n - 1) | 1)) * imax(12, line_end(x0 + x) - top - 4) / (n - 1) : 0), bait = S.hooks >> 2 * k & 3;
        x += x0; deep = imax(deep, end);
        if (k < fish || !bait) gfx_rect(x - cam, vy(top), 1, vy(end) - vy(top), C_I);
        if (k < fish) fish_at(fish_ok(S.on_hook[k]), long_cm(k), x, end, 2 * k >= n || (on_lake(x0) && x0 < OFS + 700), 0, 1);   /* tails outwards, by the shore away from it */
        else if (bait && on_river(x)) { gfx_rect(x - cam, vy(top), 1, vy(end) - vy(top), C_I); spr_world(&SPR_a_bait, anim_frame(&SPR_a_bait, 0), x - 2, end, 0); }   /* as on an und there */
        else if (bait) draw_bait_fish(BAITS[bait - 1], S.hook_cm[k], x, end, (uint32_t)k + 40u, 0);
        else { gfx_rect(x - 2 - cam, vy(end) - 1, 1, 2, C_S); gfx_rect(x - 1 - cam, vy(end) + 1, 1, 1, C_S); gfx_rect(x - cam, vy(end), 1, 1, C_S); }   /* a bare hook */
    }
    draw_gear_box(F_LONG, (x0 + x1) / 2, deep + 9);
}
/* The und over a hole with an end of the net or the longline: its flag is up when the net is full or the longline has a fish. One end alone hangs down in a bundle. */
static void draw_gear_end(int g, int hx)
{
    int out = gear_out(g), full = out && gear_cap(g) && gear_fish(g) >= (g == F_LONG ? 1 : gear_cap(g));
    spr_world(full ? &SPR_tipup_up : &SPR_tipup_down, 0, hx - 11, 22 + (full && ((R.now / 250) & 1) ? -1 : 0), 0);
    gfx_rect(hx - cam, vy(52), 1, vy(60) - vy(52), C_O);
    if (out) return;
    for (int r = 0; r < 14; r++) for (int x = -3; x <= 3; x++)
        if (g == F_LONG ? r < 8 && (r % 3 == 0 || iabs(x) == 3) : (x + r) % 3 == 0 || (x - r + 30) % 3 == 0) gfx_rect(hx + x - cam, vy(60 + r), 1, 1, g == F_LONG ? C_O : r & 1 ? C_L : C_I);
}
/* A hole in the black river's ice (Silver, Dec 26: a dark one of its own): in NIGHT's colours like the ice there (draw_black_river),
 * so the headlamp lights it up with the rest. Flatter than the lake's, the ice is seen from the side. */
static void draw_black_hole(int hx)
{
    static const char ROWS[14][19] = {
        "......444444......",
        "...445555555544...",
        "..45310000001354..",
        "..53001233210035..",
        "..42012455421024..",
        "..52001233210015..",
        "..41000111100014..",
        "..42000000000014..",
        "..51000000000024..",
        "..41000000000014..",
        "..42001000000015..",
        "..41000000100014..",
        "..42000000000024..",
        ".4310000000000134."};
    for (int y = 0; y < 14; y++) for (int x = 0; x < 18; x++)
        if (ROWS[y][x] != '.') gfx_rect(hx - 9 + x - cam, vy(48 + y), 1, 1, night[ROWS[y][x] - '0']);
}
/* Dipping the bucket (Silver, Dec 26: no rope): it hangs from his hand, goes under in the hole and comes up full.
 * The hand's place in each frame is art/scripts/anim.py's DIP. */
static int dip_frame(void) { return iclamp((int)((R.now - R.phase_start) * 8 / (uint32_t)imax(1, (int)R.phase_ms)), 0, 7); }
static void draw_dip(int hx)
{
    static const int8_t DIP_HAND[8][2] = {{10, -10}, {11, -7}, {12, -4}, {12, -3}, {12, -3}, {12, -5}, {11, -8}, {10, -11}};
    enum { WATER = GROUND_Y };                     /* the water's top in the hole: art/scripts/hole.py's row 7 */
    int f = dip_frame(), full = f >= 4, wx = hx - 3 - S.face * (12 - DIP_HAND[f][0]), wy = GROUND_Y + DIP_HAND[f][1];
    const Sprite *s = full ? &SPR_bucket_s : &SPR_bucket_se;
    spr_water(s, 0, wx, wy, 0);                    /* all of it as under water, then the dry part over it */
    gfx_clip_y1 = vy(WATER);
    spr_world(s, 0, wx, wy, 0);
    gfx_clip_y1 = 0x7fff;
    int t = (int)(R.now - R.phase_start);
    if (f >= 2 && f <= 5) for (int k = -1; k <= 1; k += 2) gfx_rect(hx + k * (5 + t / 90 % 2) - (k < 0) - cam, vy(WATER), 2, 1, C_S);   /* ripples */
    if (f >= 6) for (int i = 0; i < 2; i++) {      /* drips off its bottom */
        int y = wy + s->h + (t / 30 + i * 4) % 8;
        if (y < WATER) gfx_rect(wx + 1 + i * 4 - cam, vy(y), 1, 1, C_S);
    }
}
static void draw_tent(void)
{
    if (!S.tent || TENT_X + 60 < cam || TENT_X - 60 > cam + SCREEN_W) return;
    spr_world(&SPR_tent, 0, TENT_X - 44, GROUND_Y - 59, 0);
    if (S.tent_heat) {
        static const uint8_t FIRE[4] = {C_R, C_O, C_Y, C_O};
        int f = (int)(R.now / 110);
        for (int x = 0; x < 7; x++)
            for (int y = 0; y < 5; y++) {
                int h = nhash((uint32_t)(f * 131 + x * 17 + y * 7)) + 64;   /* 0..127, as in the puskar still */
                if (h < 30 + y * 22) gfx_rect(TSTOVE_X - 4 + x - cam, vy(GROUND_Y - 11 + y), 1, 1, FIRE[(h + y) & 3]);
            }
        spr_anchor(&SPR_a_smoke, anim_frame(&SPR_a_smoke, 0), TSTOVE_X + 4, GROUND_Y - 59, 0);
    }
}
/* The time its stove has left, in the air left of the tent (Silver, Dec 26: not in the water, not on the roof). */
static void draw_tent_time(void)
{
    if (!S.tent || (!S.tent_heat && !in_tent(px()))) return;
    char buf[16];
    SB b = sb(buf, sizeof buf);
    if (S.tent_heat) { int m = burn_time(S.tent_heat); si(&b, m / 60); ss(&b, ":"); si2(&b, m % 60); } else ss(&b, "COLD");
    int w = gfx_text_w(buf) + 17, x = TENT_X - 37 - w - cam, y = imax(wx_top() + 1, vy(GROUND_Y) - 51);
    if (x >= SCREEN_W || x + w <= 0) return;
    const uint8_t *was = ui_look(1);
    draw_box(x, y, w, 14, C_K, S.tent_heat ? C_O : C_B2);
    gfx_sprite(S.tent_heat ? &SPR_flame : &SPR_flame_out, 0, x + 4, y + 3, 0);
    gfx_text(x + 13, y + 3, buf, C_W);
    gfx_inks = was;
}
/* Firelight on the tent's canvas and on you in it. */
static void tent_light(void)
{
    if (!S.tent_heat) return;
    int n = (3 * vnoise(R.now, 240, 41u) + vnoise(R.now, 130, 140u)) / 4 * TUN.flicker_pct / 100;
    for (int r = 0; r <= 51; r++) {                /* row by row, so none of it falls outside the leaning walls */
        int y = vy(GROUND_Y - 51) + r, w = 26 + r * 16 / 51;
        gfx_light(TSTOVE_X - cam, vy(GROUND_Y - 9), 62, 80 + n * 28 / 64, TENT_X - w - cam, y, TENT_X + w + 1 - cam, y + 1);
    }
}
/* The walls between the rooms stand in front of you (Silver, Dec 24: "so it feels more 3d, the player inside the
 * rooms"): walls_keep copies the posts near you off the screen before the angler is drawn, walls_put lays them
 * back over. The lights come after both. */
enum { WALL_W = 4, WALL_ROWS = 100, WALL_N = 4 };
static uint8_t wall_px[WALL_N][WALL_ROWS * WALL_W];
static int16_t wall_x[WALL_N], wall_y[WALL_N], wall_h[WALL_N];
static int walls;
static void wall_keep(int wx, int ceil, int floor, int x, int top)   /* wx: the post's left column; rows ceil .. floor + 5 */
{
    int sx = wx - cam, y0 = imax(0, vy(ceil)), h = imin(imin(SCREEN_H, vy(floor + 6)) - y0, WALL_ROWS);
    if (walls >= WALL_N || iabs(wx - x) > 32 || sx < 0 || sx > SCREEN_W - WALL_W || h <= 0) return;
    if (top + 44 < ceil || top > floor + 6) return;                  /* you are on another floor */
    for (int y = 0; y < h; y++) mcpy(wall_px[walls] + y * WALL_W, g_fb + (y0 + y) * SCREEN_W + sx, WALL_W);
    wall_x[walls] = (int16_t)sx; wall_y[walls] = (int16_t)y0; wall_h[walls] = (int16_t)h;
    walls++;
}
static void walls_keep(int x, int top)
{
    walls = 0;
    if (!S.under && R.act != ACT_CLIMB_UP) return;
    for (int k = 0; k < S.rooms && k < NROOMS; k++) wall_keep(room_x(k), 66, 152, x, top);
    wall_keep(CORE_X, 66, 152, x, top);
    wall_keep(RADIO_X - 4, 66, 152, x, top);
    if (S.radio == 1) wall_keep(RADIO_X + RADIO_W - 4, 66, 152, x, top);
    wall_keep(LOW_X, LOW_CEIL, LOW_FLOOR, x, top);
    wall_keep(LOW_X + LOW_W - 4, LOW_CEIL, LOW_FLOOR, x, top);
    if (S.aqua == 1) wall_keep(AQUA_X + AQUA_W - 4, LOW_CEIL, LOW_FLOOR, x, top);
    if (S.altar == 1) wall_keep(ALTAR_X, LOW_CEIL, LOW_FLOOR, x, top);
    if (S.sroom == 1) wall_keep(SAUNA_X, LOW_CEIL, LOW_FLOOR, x, top);
    if (S.wroom == 1) wall_keep(WORMS_X, LOW_CEIL, LOW_FLOOR, x, top);
    if (S.smithy == 1) wall_keep(SMITH_X, LOW_CEIL, LOW_FLOOR, x, top);
}
static void walls_put(void)
{
    for (int i = 0; i < walls; i++)
        for (int y = 0; y < wall_h[i]; y++) mcpy(g_fb + (wall_y[i] + y) * SCREEN_W + wall_x[i], wall_px[i] + y * WALL_W, WALL_W);
    walls = 0;
}
/* The floor between the bunker and the lower floor (Silver, Dec 25: visible, and you climb through it): its front edge over
 * the hole, laid over the angler on the ladder. x and rows as in bed_only, art/bunker.py. */
static void floor_put(void)
{
    if (!R.climb_low || (R.act != ACT_CLIMB_DOWN && R.act != ACT_CLIMB_UP)) return;
    for (int y = 152; y < 158; y++)
        for (int x = HATCH_X - 11; x < HATCH_X + 9; x++) {
            gfx_rect(x - cam, vy(y), 1, 1, world_pix[y * PIC_WORLD_W + x - OFS]);
        }
}
/* The bunker's hatch (Silver, Dec 25: "make it close when u go inside"): the lid stands open while you are out. Climbing
 * down it shuts over you once your head is below it, climbing up it opens when your head gets to it (Silver, Dec 27: not
 * when the climb starts). The curb is in the sprite too.
 * Snow gathers on it the longer you stay in (Silver), in 5 layers, also with the game off. */
static void draw_hatch(void)
{
    int last = SPR_a_hatch.frames - 1, f = S.under ? last : 0;   /* 0: from outside, with the curb's front; 1 open .. last shut: cut open */
    if ((R.act == ACT_CLIMB_DOWN || R.act == ACT_CLIMB_UP) && !R.climb_low && S.px < DARK_X) {
        int k = (int)((R.now - R.act_start) * 100 / (uint32_t)imax(1, (int)R.phase_ms));
        f = R.act == ACT_CLIMB_DOWN ? iclamp((k - 34) / 12, 1, last) : iclamp(last + LID_STEP - 1 - k * 12 / 100, 1, last);   /* a frame a step */
    }
    if (HATCH_LOW) gfx_clip_y1 = vy(60);
    gfx_sprite(&SPR_a_hatch, f, HATCH_X - SPR_a_hatch.ax - cam, vy(55 - SPR_a_hatch.ay) + HATCH_LOW, 0);
    gfx_clip_y1 = 0x7fff;
    int snow = S.under ? hatch_snow() : R.lid_snow;
    if (!snow) return;
    if (f == last) {                              /* a rounded heap on the shut lid, whose top row is 43 */
        for (int d = -12; d <= 12; d++) {
            uint32_t h = hash32((uint32_t)(d / 3 + 40));
            int top = snow == 1 ? hash32((uint32_t)d + 90u) % 3 > 0 : imin(snow + (int)(h & 1), (12 - iabs(d)) * 3 / 2 + 1);
            for (int i = 0; i < top; i++) gfx_rect(HATCH_X + d - cam, vy(42 - i), 1, 1, i == 0 && top > 1 ? C_S : i < top - 2 ? pal_find(SNOW_PALE) : C_W);
        }
    } else if (!S.under && R.now - R.lid_t < 1000u) {   /* it slides off as the lid goes up, the last of it when you are out */
        int t = (int)(R.now - R.lid_t);
        int n = snow * 6;
        for (int i = 0; i < n; i++) {
            uint32_t h = hash32((uint32_t)i + 7u);
            int dir = i & 1 ? 1 : -1, y = 40 + HATCH_LOW - (int)(h >> 8 & 3) - (20 + (int)(h >> 12 & 31)) * t / 1000 + t * t / 9000;
            if (y < 51) gfx_rect(HATCH_X + dir * (int)((h & 7) + 5 + (8 + (h >> 4 & 7)) * (uint32_t)t / 1000) - cam, vy(y), 1 + (int)(h >> 20 & 1), 1 + (int)(h >> 21 & 1), h >> 22 & 1 ? C_W : C_S);
        }
    }
}
static void draw_got_away(void)                 /* down from the hole and off, faster and faster */
{
    if (R.act != ACT_LAND || R.phase != 1 || !R.esc) return;
    int t = imin(1000, (int)((R.now - R.phase_start) * 1000 / imax(1, (int)R.phase_ms)));
    int side = R.flop_x > (R.flop_x > FAR_X ? (BLACK_ICE0 + BLACK_ICE1) / 2 : RIVER_X + RIVER_W / 2) ? -1 : 1;
    fish_off(fish_ok(R.esc), hook_len(R.esc, R.fish_cm), R.flop_x + side * (t * t / 1000) * 120 / 1000, 62 + 34 * (2000 - t) / 1000 * t / 1000, side, (int)(R.now - R.phase_start), 0, 0, (int)(R.now - R.phase_start) * 17);
}
/* A fish let go (Silver, Dec 26: an animation for it), drawn on its own while he already jigs again: it sinks from the hole and gets its breath back, turns
 * round to look at you, and is off with a few bubbles. FREE_MS in all. */
#define FREE_MS 3000
#define FREE_REST 700                      /* till here it sinks, */
#define FREE_LOOK 1500                     /* till here it looks back */
static void draw_set_free(void)
{
    int t = (int)(R.now - R.free_t);
    if (!R.free_t || t < 0 || t >= FREE_MS) return;
    int x = R.free_x, f = fish_ok(R.free_f), len = hook_len(f, R.free_cm), mid = x > FAR_X ? (BLACK_ICE0 + BLACK_ICE1) / 2 : RIVER_X + RIVER_W / 2;
    int side = on_lake(x) ? (fight_room(x, 90, 1) >= fight_room(x, 90, -1) ? 1 : -1) : x > mid ? -1 : 1;
    int u = imax(0, t - FREE_LOOK), look = t >= FREE_REST && !u, go = (on_lake(x) ? 190 : 120) * (u * u / 1000) / ((FREE_MS - FREE_LOOK) * (FREE_MS - FREE_LOOK) / 1000);
    int row = 62 + 24 * imin(t, FREE_REST) / FREE_REST + 10 * u / (FREE_MS - FREE_LOOK) + (look && (t / 200 & 1));
    row = imin(row, bed_row(x) - fish_half(f, len) - 2);
    x += side * (go - 5 * imin(t, FREE_REST) / FREE_REST);
    fish_off(f, len, x, row, side, t, FREE_REST, FREE_LOOK, u ? FREE_LOOK * 5 + u * 14 : t * 5);
    for (int i = 0; i < 4; i++) {                /* bubbles: up from its mouth, then a trail behind it */
        int b = t + i * 170, k = b % 680, bx = u ? x - side * (8 + i * 8) : x + (look ? -side : side) * (len / 2) + (i & 1);
        if (vy(row) - 3 - k / 45 > vy(58)) gfx_rect(bx - cam, vy(row) - 3 - k / 45, 1 + (i == 1), 1 + (i == 1), i & 1 ? C_S : C_W);
    }
}
/* The tag under a line or a jig (Silver, Dec 26: the old box was ugly, and the fish and the lure on the line say what it is): only the time, in a
 * dark tag as wide as its text. Its lower edge fills up in c as the wait goes by (pct; -1: not known). hot: a bite, red and blinking.
 * On the black river it waits until the dark is laid over the picture (hole_boxes), to be readable. */
typedef struct { int16_t x, y; int8_t pct; uint8_t hot, c; char text[12]; } HoleBox;
static HoleBox box_late[MAX_HOLES];
static int nbox_late;
/* How much lower the tag hangs under a big fish, so that it doesn't hide it */
static int tag_drop(int f, int cm) { f = fish_ok(f); return imax(0, (FISH_HALF[f - 1] * hook_len(f, cm) >> 8) - 2); }
static void hole_tag(int cx, int y, int hot, const char *text, uint8_t c, int pct)
{
    int w = imax(26, gfx_text_w(text) + 9), x = cx - w / 2;
    const uint8_t *was = ui_look(1);
    ui_tag(x, y, w, 13, hot && (R.now / 250 & 1), hot, pct, c);
    gfx_text_center(cx + 1, y + 3, text, hot ? C_Y : C_W);
    gfx_inks = was;
}
static void put_box(const HoleBox *b) { hole_tag(b->x, b->y, b->hot, b->text, b->c, b->pct); }
static void hole_box(int hx, int y, int hot, const char *text, uint8_t c, int pct)
{
    HoleBox b = {(int16_t)(hx - cam), (int16_t)y, (int8_t)iclamp(pct, -1, 100), (uint8_t)hot, c, {0}};
    for (int i = 0; i < (int)sizeof b.text - 1 && text[i]; i++) b.text[i] = text[i];
    if (on_black(hx) && nbox_late < MAX_HOLES) box_late[nbox_late++] = b; else put_box(&b);
}
/* A fished-out hole is frozen over (Silver, Dec 26): a plug of new ice in its shaft, snow on top and cracks in it. It thaws from
 * below while the hole rests: left is what is still to go, in percent. */
static void draw_frozen(int hx, int left)
{
    int black = on_black(hx), thick = 5 + 11 * iclamp(left, 0, 100) / 100;
    for (int j = 0; j < thick; j++) {
        int half = j == 0 ? 4 : j < 3 ? 6 : 7;
        for (int i = -half; i < half; i++) {
            uint32_t h = hash32((uint32_t)(hx * 31 + j * 17 + i + 64) * 2654435761u);
            int crack = i == (j < 7 ? j / 2 - 3 : 6 - j) || (j > 4 && j < 10 && i == j - 5), low = j == thick - 1;
            uint8_t c = j < 2 ? h % 5 ? C_W : C_S : low || i == -half || i == half - 1 ? C_B1 : crack ? C_W : h % 11 == 0 ? C_S : j > 8 && (i + j) & 1 ? C_L : C_I;   /* clear blue ice, darker rim */
            if (black) c = c == C_W ? C_I : c == C_S ? C_L : c == C_I ? C_B1 : C_B2;
            gfx_rect(hx + i - cam, vy(47 + j), 1, 1, c);
        }
    }
}
static void hole_boxes(void) { for (int i = 0; i < nbox_late; i++) put_box(&box_late[i]); nbox_late = 0; }
/* Where the hand that holds the rod is in 'jig_hook''s first four frames, which have no rod: px ahead of him, px over his boots */
static const int8_t HOOK_HAND[4][2] = {{9, 15}, {8, 14}, {7, 13}, {5, 13}};
#define LURE_H 18                          /* px of line it takes over a worm or a kirp, with a gap */
/* The fish on the kirp, fighting: the line slants to where it has swum. The meter is draw_pull(). */
/* The best spoon lure you have carved, on the jig's line (Silver, Dec 27: "make the lures actually be in use when jigging"): world x, its ring at screen row y. turn: quarters it has
 * turned, front, side, back, side. */
static void draw_line_lure(int x, int y, int turn)
{
    int i = lure_best();
    if (i >= 0) gfx_sprite(&SPR_a_lure_line, 3 * i + (turn & 1 ? 1 : (turn & 3) / 2), x - 4 - cam, imax(vy(52), y), (turn & 3) == 3);
}
static void ct_seen(int wx, int y);
static void draw_fight(int hx, int end)
{
    int dx = R.swim / 1000, mx = hx + dx, y0 = vy(62), y1 = vy(end) + R.f_bob / 64, n = imax(1, y1 - y0), sag = R.f_sag * imin(8, n / 6) / 256 * (dx > 0 ? -1 : 1), was = 0;
    gfx_rect(hx - cam, vy(52), 1, y0 - vy(52), pull_high() ? C_Y : C_I);   /* straight down the hole, then over to the fish; slack, it hangs in a bow */
    for (int y = 0; y < n; y++) {
        int b = dx * (y + 1) / n + sag * 4 * (y + 1) * (n - y - 1) / (n * n);
        gfx_rect(hx + imin(was, b) - cam, y0 + y, imax(1, iabs(b - was)), 1, pull_high() ? C_Y : C_I);
        was = b;
    }
    int angry = R.run_dir ? R.reel_on : R.fight > 30 && R.now / 640 % 5 == 0;   /* held in a run, or now and then: it shakes its head */
    if (R.jig_leg) draw_legend(R.jig_leg - 1, 0, mx - 4 * R.look - cam, y1 - 1, R.look < 0, 3);
    else if (R.jig_bottle) spr_world(&SPR_a_bottle, 0, mx - 3, end - 1, 0);
    else { draw_hooked(R.jig_fish, R.sized ? R.fish_cm : 0, mx, y1, angry, 0); ct_seen(mx, y1); }
    if (!R.jig_bottle) {                         /* it hangs before its lip on a short end of line, and spins when the fish runs */
        int d = R.f_turn * 3 / 256;
        if (lure_best() >= 0) gfx_rect(mx + imin(0, d) - cam, y1 - 1, iabs(d) + 1, 1, C_S);
        draw_line_lure(mx + d, y1 - 1, R.run_dir ? (int)(R.now / 90) : 0);
    }
    for (int i = 0; R.run_dir && i < 3; i++) {   /* it runs: bubbles trail behind */
        int t = (int)((R.now + (uint32_t)i * 170) % 500);
        gfx_rect(mx - R.run_dir * (10 + i * 7) - cam, y1 - 6 - t / 60, 1, 1, C_W);
    }
}
/* The fish breaks the water: drops fly from the hole */
static void draw_splash(int hx)
{
    int u = (int)(R.now - R.splash_t);
    if (!R.splash_t || u > 500) return;
    for (int i = 0; i < 8; i++) {
        int v = 14 + i * 7 % 24, y = (70 + i * 23 % 45) * u / 1000 - u * u / 4000;
        if (y >= 0) gfx_rect(hx + (i & 1 ? v : -v) * u / 1000 - cam, vy(50) - y, 1 + (i & 1), 1 + (i % 3 == 0), i & 2 ? C_Q1 : C_B1);   /* dark enough to show on the snow */
    }
}
static int hook_pose(void)                 /* how far he leans back against it; reeling, he pumps */
{
    int p = R.pull / (FULL_PULL / 100), k = p < 25 ? 1 : p <= PULL_HIGH ? 2 : 3;
    return R.reel_on && R.now / (uint32_t)pump_ms() % 2 ? k - 1 : k;
}
SMALL_CODE
#include "catch.inc"
FAST_CODE
/* The pull meter, where the kirp's timer and then BITE! were (Silver, Dec 26; it was up over the hole): it stays there while the fish comes up. */
static void draw_pull(void)                /* over everything, the dark woods too */
{
    if (!R.jig_x || R.jig_bite != 2 || S.dead) return;
    int w = 50, x = iclamp(R.jig_x - cam - w / 2, 2, SCREEN_W - w - 2), y = vy(jig_row(R.jig_x, R.jig_dep)) + TUN.hole_box_dy + 14, hot = pull_high(), blink = hot && (R.now / 120 & 1);
    gfx_text_small_c(x + w / 2, y + 11, hot ? "LET GO!" : R.reel_on ? "PULL" : "HOLD", hot ? C_Y : C_W, C_K);
    WOODEN(draw_box(x, y, w, 9, C_K, blink ? C_R : C_W));
    gfx_rect(x + 2, y + 2, (w - 4) * (R.pull / 100) / (FULL_PULL / 100), 5, hot ? C_R : R.pull > FULL_PULL * 4 / 10 ? C_Y : C_G1);
    gfx_rect(x + 2 + (w - 4) * PULL_HIGH / 100, y + 2, 1, 5, C_W);   /* from here on: let go */
}
static void draw_world(void)
{
    int x = px();
    cam = iclamp(x - 160, 0, WORLD_W - SCREEN_W);
    int left = (int32_t)(R.were_look - R.now);
    if (in_cave() && R.were_look && left > 0 && left <= WERE_HOWL_MS) {   /* you look at the werewolf while it howls; the howl shakes the cave */
        int w = R.were.xf >> 8, ease = imin(300, imin(left, WERE_HOWL_MS - left));
        int to = imax(iclamp(cam, w - 240, w - 80), x - 290);
        cam += (imin(to, x - 30) - cam) * ease / 300;
        if (left < WERE_HOWL_MS - 560 && left > 200) cam += (int)(R.now / 40 & 1) * 2 - 1;
        cam = iclamp(cam, 0, WORLD_W - SCREEN_W);
    }
    {
        int k = wx_kind(wx_now());
        R.cloudy = TUN.wx_fx && (k == WX_BLIZZARD || k == WX_SNOW || k == WX_LOWP || k == WX_FOG);
    }
    draw_ground();
    draw_lower_rooms();
    draw_bands();
    bog_wisp();
    bog_mist(0);
    draw_stars();
    draw_haze();
    snow_fx(0);
    draw_under();
    draw_cave();
    draw_mast();

    /* bunker stores: logs in the woodshed racks, fish on the cellar's ice and shelf */
    {   /* every log is shown once (Silver, Dec 22: the box shows the wood that is really there): the box by
         * the stove holds the ones that burn next, up to box_cap, the woodshed's racks the rest */
        static const uint8_t ORDER[NTR] = {TR_SPRUCE, TR_PINE, TR_BIRCH, TR_MAPLE};   /* bottom first: auto_kind's from the top */
        int near[NTR], far[NTR], room = imin(BOX_SHOW, S.rooms > RM_SHED ? TUN.box_cap : BOX_SHOW), n = 0;
        for (int i = NTR - 1; i >= 0; i--) {
            int all = *box_of(ORDER[i]);
            near[i] = imin(all, room); room -= near[i]; far[i] = all - near[i]; n += far[i];
        }
        draw_log_stack(OFS + 405, 146, 7, 3, ORDER, near, BOX_SHOW);
        if (S.rooms > RM_SHED) {         /* one for one up to 40, the first woodshed's worth; more squeeze into the 13 places left */
            int more = imax(1, box_cap() - TUN.box_cap - 40);
            draw_log_stack(room_x(RM_SHED) + 9, 145, 11, 3, ORDER, far, n <= 40 ? n : imin(53, 40 + imax(1, (n - 40) * 13 / imax(13, more))));
        }
    }
    if (S.rooms > RM_CELLAR)
    {   /* up to 12 fish as before, then a third row: 18 shown for a full cellar */
        int n = S.ncellar, show = n <= 12 ? n : 12 + imin(6, (n - 12) * 6 / imax(1, cellar_cap() - 12));
        for (int i = 0; i < show; i++) {
            int src = n <= 12 ? i : i * (n - 1) / imax(1, show - 1);   /* spread over the items */
            const Sprite *f = pile_spr(S.cellar[src].k);
            int x = 9 + (i % 6) * 10, y = 142 - (i / 6) * 11;
            spr_world(f, 0, room_x(RM_CELLAR) + x, y - f->h, i & 1);
        }
    }

    /* the calendar by the ladder (Silver liked the old cabin's): a mark for every day survived,
     * in fives (four strokes and one across), two groups a row, 20 to a page; then a new page */
    {
        /* Silver: today's day number in black, in the middle of the white page (3x5 digits,
         * twice as big while it is 1 or 2 digits). It replaced the tally marks. */
        static const uint16_t DIG[10] = {0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF};
        char d[6]; int nd = 0;
        for (int v = imax(0, gt()) / DAY + 1; v && nd < 4; v /= 10) d[nd++] = (char)(v % 10);
        int sc = nd <= 2 ? 2 : 1, w = nd * 3 * sc + (nd - 1), dx = OFS + 429 + (15 - w) / 2 - cam, y0 = 90 + (10 - 5 * sc) / 2;
        for (int i = nd - 1; i >= 0; i--, dx += 3 * sc + 1)
            for (int b = 0; b < 15; b++)
                if (DIG[(int)d[i]] >> (14 - b) & 1)
                    for (int r = 0; r < sc; r++) gfx_rect(dx + (b % 3) * sc, vy(y0 + (b / 3) * sc + r), sc, 1, S.mode == 2 ? C_R : C_K);   /* red in a harsh winter (Silver) */
    }
    draw_dry_lines();
    draw_lures();
    /* the puskar still while it runs: fire in its stove door, a drip at the spout, smoke from
     * its own chimney (Silver: "wood stove with another chimney") */
    if (S.rooms > RM_STILL && still_on()) {
        int sx = room_x(RM_STILL), f = (int)(R.now / 110);
        static const uint8_t FIRE[4] = {C_R, C_O, C_Y, C_O};
        for (int x = 11; x < 20; x++)
            for (int y = 144; y < 149; y++) {
                int h = nhash((uint32_t)(f * 131 + x * 17 + y * 7)) + 64;   /* 0..127 */
                if (h < 30 + (y - 144) * 18) gfx_rect(sx + x - cam, vy(y), 1, 1, FIRE[(h + y) & 3]);
            }
        if ((R.now / 160) % 5 < 2) gfx_rect(sx + 45 - cam, vy(146 + (int)((R.now / 160) % 5)), 1, 1, C_S);
        int top = -1;
        spr_world(&SPR_a_smoke, anim_frame(&SPR_a_smoke, 0), sx + 7, top, 0);
    }
    /* stove fire and chimney smoke */
    spr_world(S.stove > 0 ? &SPR_a_fire : &SPR_a_fire_cold, anim_frame(S.stove > 0 ? &SPR_a_fire : &SPR_a_fire_cold, 0), OFS + 367, 134, 0);
    if (S.stove > 0) spr_world(&SPR_a_smoke, anim_frame(&SPR_a_smoke, 0), OFS + 370, -5, 0);

    /* fish swimming under the ice (burbot and roach only when picked in the Graphics tab) */
    for (int i = 0; i < NSWIM; i++)
        swim(SWIM[i].pike == 2 ? F_TROUT : SWIM[i].pike ? F_PIKE : F_PERCH, SWIM[i].x, SWIM[i].y, SWIM[i].d, (uint32_t)i * 7919u + 5u);
    for (int i = 0; i < (int)(sizeof EXTRA_SWIM / sizeof EXTRA_SWIM[0]); i++)
        swim(i < NBURBOT ? F_BURBOT : F_ROACH, EXTRA_SWIM[i].x, EXTRA_SWIM[i].y, EXTRA_SWIM[i].d, EXTRA_SWIM[i].seed * 104729u);
    for (int i = 0; i < (int)(sizeof NEW_SWIM / sizeof NEW_SWIM[0]); i++)
        swim(NEW_SWIM[i].fish, NEW_SWIM[i].x, NEW_SWIM[i].y, NEW_SWIM[i].d, NEW_SWIM[i].school ? NEW_SWIM[i].school * 15485863u : (uint32_t)(i + 40) * 7919u + 5u);
    if (!on_black(R.flop_x)) draw_got_away();
    if (!on_black(R.free_x)) draw_set_free();
    if (salmon_here() && !(R.jig_x && R.jig_bite && R.jig_fish == F_SALMON) && !(R.act == ACT_LAND && (R.esc == F_SALMON || R.flop_kind == F_SALMON))) swim(F_SALMON, RIVER_X + 118, 104, 84, 271828u);   /* Silver: seldom, and you see it */
    water_light();
    water_life();

    /* game in the woods: hares, the wolf (its eyes glow) and the ones shot lately */
    if (were_down()) draw_were();
    for (int i = 0; i < NHARES && R.beasts_ok; i++) {
        int hx = R.hare[i].xf >> 8, dead = S.hare_dead[i] && !hare_alive(i);
        if (dead && S.t - S.hare_dead[i] > TUN.body_min) continue;
        const Sprite *s = dead ? &SPR_a_hare_dead : !R.hare[i].moving ? &SPR_a_hare_sit : R.hare[i].seen ? &SPR_a_hare_run : &SPR_a_hare_hop;
        spr_anchor(s, anim_frame(s, (uint32_t)i * 300u), hx, GROUND_Y, R.hare[i].dir < 0);
    }
    if (S.under || !wolf_front()) draw_wolf();
    if (!bear_front()) draw_bear();
    /* fox in the deep woods, raven on the bunker roof or the radio's mast (extras) */
    if (R.beasts_ok && (fox_alive() || S.t - S.fox_dead <= TUN.body_min)) {
        const Sprite *f = fox_sprite();
        int fx = R.fox.xf >> 8;
        if (!fox_alive() && R.fox_hare) spr_anchor(&SPR_a_hare_dead, 0, fx + (R.fox.dir < 0 ? -30 : 30), GROUND_Y, R.fox.dir < 0);   /* it let go of its hare */
        spr_anchor(f, anim_frame(f, R.fox_t), fx, GROUND_Y, R.fox.dir < 0);
        draw_stuck(ST_FOX, fx, GROUND_Y - 11, 2, R.fox.dir < 0);
    }
    draw_raven();

    spr_anchor(&SPR_a_river_npc, anim_frame(&SPR_a_river_npc, 0), RNPC_X, GROUND_Y, 0);   /* the river neighbour (Silver) */
    /* trees */
    int noel = xmas();
    for (int i = 0; i < NTREES_ALL; i++) {
        Tree *tr = tree(i);
        int tx = TREE_POS[i].x;
        int falling = R.falling == i && R.now - R.fall_start < 1650 + 300;
        if (tr->left <= 0) spr_world(&SPR_stump, 0, tx - 8, 46, 0);
        if (tr->left > 0 && !falling) {
            int shake = 0;
            if (R.chop == i) {
                uint32_t p = (R.now - R.chop_start + CHOP_LEAD) % (uint32_t)SWING_MS * 1200 / (uint32_t)SWING_MS;   /* as on a 1.2 s swing */
                shake = (p >= 790 && p < 860) ? 1 : (p >= 860 && p < 930) ? -1 : 0;
            }
            const Sprite *s = tr->kind == TR_SPRUCE ? &SPR_tree_spruce : tr->kind == TR_PINE ? &SPR_tree_pine :
                              tr->kind == TR_MAPLE ? &SPR_tree_maple : tx < BOG_W ? &SPR_tree_birch_bog : &SPR_tree_birch;   /* the bog has no snow */
            spr_world(s, 0, tx - 16 + shake, -9, 0);
            if (noel && tr->kind == TR_SPRUCE) draw_xmas(i, tx - 16 + shake, -1);
        }
        if (falling) {
            const Sprite *s = tr->kind == TR_SPRUCE ? &SPR_a_fall_spruce : tr->kind == TR_BIRCH ? &SPR_a_fall_birch :
                              tr->kind == TR_MAPLE ? &SPR_a_fall_maple : &SPR_a_fall_pine;
            spr_world(s, anim_frame(s, R.fall_start), R.fall_left ? tx + 24 - s->fw : tx - 24, -12, R.fall_left);
            if (noel && tr->kind == TR_SPRUCE) draw_xmas(i, tx - 16, (int)(R.now - R.fall_start));
        }
    }
    spr_anchor(&SPR_a_boat, 0, BOAT_X, GROUND_Y, 0);   /* in front of the spruce by it */
    draw_birds();
    if (R.chest_t && R.now - R.chest_t < 7000) {       /* the treasure, just dug up */
        int t = (int)(R.now - R.chest_t);
        spr_anchor(&SPR_a_chest, 0, R.chest_x, GROUND_Y + 1, 0);
        int up = GROUND_Y - 9 - imin(14, t / 60);         /* it rises out of the chest; bones and silver only glitter */
        const Sprite *in = R.chest_has == CH_MITTENS ? &SPR_i_mittens : R.chest_has == CH_THERMOS ? &SPR_i_thermos : R.chest_has == CH_WORMS ? &SPR_i_worm : R.chest_has == CH_PUSKAR ? &SPR_i_puskar : 0;
        if (R.chest_has == CH_AXE) spr_anchor(&SPR_a_hatchet, 0, R.chest_x, up, 0);
        else if (R.chest_has == CH_SPOON) spr_anchor(&SPR_a_lure_line, 3 * LT_GOLD, R.chest_x, up, 0);
        else if (in) spr_world(in, 0, R.chest_x - in->fw / 2, up - in->h + 1, 0);
        for (uint32_t i = 0; i < 4; i++) glint(R.chest_x - 9 + (int)i * 6 - cam, vy(GROUND_Y - 12 - (int)(i * 7 % 13)), i + 40u, C_Y);
    }
    for (int i = 0; i < NTREES_ALL; i++) if (tree(i)->nest) spr_anchor(&SPR_a_nest, 0, TREE_POS[i].x + (tree(i)->nest_l ? -13 : 13), GROUND_Y, 0);
    draw_dark_forest();
    draw_darker_trees();
    draw_wolf_eyes();
    if (!bear_front()) draw_bear_eyes();
    draw_forest_eyes();

    draw_compost();
    draw_willow();
    draw_iron();
    draw_frog();
    /* potato plots (bog field) */
    for (int i = 0; i < NPLOTS; i++) {
        int st = plot_stage(i);
        spr_world(&SPR_a_potato, st, PLOT_X[i] - 8, 40, 0);
        if (plot_fed(i) && st > 0) spr_world(&SPR_a_potato, 5, PLOT_X[i] - 8, 40, 0);
        if (plot_fed(i) > 1) for (int k = 0; k < 5; k++) gfx_rect(PLOT_X[i] - 7 + k * 3 + (k & 1) - cam, vy(GROUND_Y + 1 + (k * 2 + i) % 3), 1, 1, C_W);   /* the bone meal in it */
        draw_tubers(i, st);
    }

    draw_tent();
    draw_net();
    draw_long();
    /* holes, lines, fish on the line */
    for (int i = 0; i < S.nholes; i++) {
        Hole *h = &S.holes[i];
        int hx = h->x;
        if (half_drilled(i)) continue;
        if (on_black(hx)) draw_black_hole(hx); else spr_world(&SPR_hole, 0, hx - 12, 44, 0);
        if (hole_resting(h) && !h->fish) draw_frozen(hx, (h->empty - S.t) * 100 / imax(1, TUN.hole_rest_min));
        else {   /* a glint drifting across the water in the hole's mouth */
            int gx = hx - 3 + (int)((R.now / 380 + (uint32_t)i * 3) % 6);
            if (gx - cam >= 0 && gx - cam < SCREEN_W) g_fb[vy(51) * SCREEN_W + gx - cam] = C_W;
        }
        if (h->fish >= F_NET) { draw_gear_end(h->fish, hx); continue; }
        int jl = R.act == ACT_LAND && R.land_jig && R.act_hole == i;   /* a kirp catch: no tip-up, no box */
        int end = jl ? (R.strike ? REEL_TOP : reel_row(hx, (int)(R.now - R.phase_start), (int)R.phase_ms))   /* it comes up by itself, or is there already */
                : R.jig_x != hx ? line_end(hx) : R.jig_bite == 2 ? reel_row(hx, R.reel, reel_all(hx)) : jig_row(hx, R.jig_dep);
        char buf[16];
        if (h->fish) {
            int f = h->fish, bait = big_fish(f);
            int flap = h->flag && ((R.now / 250) & 1) ? -1 : 0;
            if (!jl) spr_world(h->flag ? &SPR_tipup_up : &SPR_tipup_down, 0, hx - 11, 22 + flap, 0);
            int left = (int)(h->ready_s - R.now_s);    /* seconds */
            int up = R.act == ACT_LAND && R.phase == 0 && R.act_hole == i && !R.bottle && !R.leg;   /* on its way up and out */
            int yu = up ? land_y(hx, hook_len(f, R.fish_cm)) : vy(end);
            int cm = up || (!h->flag && left > 30) ? 0 : seen_cm(h, f, hx), right = 0;      /* right: it comes from there, by the shore a big one has no room on the other side */
            int live = bait && !h->flag, mouth = right ? hx + 2 : hx - 2;    /* the small fish is still on the hook; where the big one's mouth comes */
            if (!live) gfx_rect(hx - cam, vy(65), 1, imax(0, yu - vy(65)), C_I);
            if (!h->flag) {
                if (live) mouth = draw_bait_fish(h->bait == F_PERCH || h->bait == F_RUFF ? h->bait : F_ROACH, 0, hx, end - 10, (uint32_t)i, left <= 30 ? 1 + right : 0) - (right ? -10 : 10);   /* above its box */
                else spr_world(&SPR_a_bait, anim_frame(&SPR_a_bait, 0), hx - 2, end, 0);
                if (left <= 30) {
                    int nib = (R.now % 1400) * 3 / 700; nib = nib > 3 ? 6 - nib : nib;
                    fish_at(f, cm, right ? mouth + 4 - nib : mouth - 4 + nib, end - (live ? 4 : 0), right, 0, 0);
                }
            } else {
                if (jl && R.bottle) spr_world(&SPR_a_bottle, 0, hx - 3, end - 1, 0);
                else if (jl && R.leg) draw_legend(R.leg - 1, 0, hx - 4 - cam, vy(end) - 1, 0, 3);
                else if (up) { draw_hooked(f, R.fish_cm, hx, yu, 0, R.esc ? 0 : hx); draw_splash(hx); }
                else fish_at(f, cm, right ? hx - 1 : hx + 1, end, right, 0, 1);
            }
            if (jl || up) continue;
            SB b = sb(buf, sizeof buf);
            if (h->flag) ss(&b, "BITE!");
            else if (left >= 3600) { si(&b, left / 3600); ss(&b, "H"); si2(&b, left / 60 % 60); }
            else { left = imax(0, left); si(&b, left / 60); ss(&b, ":"); si2(&b, left % 60); }
            hole_box(hx, vy(end) + TUN.hole_box_dy + (h->flag || left <= 30 ? tag_drop(f, cm) : 0), h->flag, buf, C_I, -1);   /* a surprise until landed */
        } else if (R.jig_x == hx && R.jig_bite == 2) {
            draw_fight(hx, end);
        } else if (R.jig_x == hx) {        /* jigging: lure hops, a perch comes in near the end */
            if (luck_on()) for (int i = 0; i < 3; i++) glint(hx - 9 + i * 9 - cam, vy(43) - 3 * (i & 1), (uint32_t)i + 11u, C_Y);   /* fish luck over the hole */
            for (int d = 0; d < NDEP; d++)     /* the depths there are: a tick each, bright where the kirp is */
                if (d != DEP_MID || has_mid(hx)) gfx_rect(hx + 5 - cam, vy(jig_row(hx, d)) + 1, d == R.jig_dep ? 5 : 3, 1, d == R.jig_dep ? C_Y : C_I);
            int jend = vy_row(ct_jig(hx, vy(end), jig_left_ms(), jig_left_ms() / 1000 <= JIG_SEEN_S && !R.jig_leg && !(R.jig_bite && R.jig_bottle)));
            if (R.jig_bite && R.jig_bottle && !R.jig_leg) spr_world(&SPR_a_bottle, 0, hx - 3, jend - 1, 0);
            if (working_fast())                            /* tapping A: bubbles stream off the lure */
                for (int i = 0; i < 3; i++) {
                    int t = (int)((R.now + i * 170) % 500);
                    gfx_rect(hx - 3 + i * 3 + (t / 120 & 1) - cam, vy(jend + 4 - t * (24 + i * 6) / 1000), 1, 1, C_W);
                }
            int left = (int)((int32_t)(R.jig_end - R.now) / 1000);
            if (left <= JIG_SEEN_S && R.jig_leg) {
                int nib = (R.now % 1400) * 3 / 700; nib = nib > 3 ? 6 - nib : nib;
                draw_legend(R.jig_leg - 1, 0, hx - 8 + nib - cam, vy(end) - 1, 0, 3);
            }
            SB b = sb(buf, sizeof buf); left = imax(0, left); si(&b, left / 60); ss(&b, ":"); si2(&b, left % 60);
            int drop = R.jig_leg || R.jig_bottle || jig_left_ms() > JIG_SEEN_S * 1000 ? 0 : tag_drop(R.jig_fish, seen_cm(0, R.jig_fish, hx)) * imin(1000, JIG_SEEN_S * 1000 - jig_left_ms()) / 1000;
            if (R.jig_bite) hole_box(hx, vy(end) + TUN.hole_box_dy + 12 + drop, 1, "BITE!", C_Y, -1);   /* lower, or it hides the fish */
            else hole_box(hx, vy(end) + TUN.hole_box_dy + 3 + drop, 0, buf, R.jig_worm == 2 ? C_O : C_Y,
                          100 - imax(0, jig_left_ms()) / imax(1, (int)(R.jig_end - R.jig_start) / 100));
        } else if (R.bait_open && hole_at(px()) == i && bait_item(R.bait_k, 0) >= 0) {   /* choosing the bait: the fish itself and its name (Silver, Dec 26; it was how many you have) */
            draw_bait_fish(R.bait_k, 0, hx, end - 10, (uint32_t)i, 0);
            SB b = sb(buf, sizeof buf); ss(&b, "< "); ss(&b, FISH_NAME[fish_ok(R.bait_k)]); ss(&b, " >");
            hole_box(hx, vy(end) + TUN.hole_box_dy, 0, buf, C_Y, -1);
        } else if (hole_resting(h)) {
            int e = h->empty - S.t;
            SB b = sb(buf, sizeof buf); si(&b, e / 60); ss(&b, ":"); si2(&b, e % 60);
            hole_box(hx, vy(TUN.hole_box_y), 0, buf, C_I, 100 - e * 100 / imax(1, TUN.hole_rest_min));
        }   /* Silver: no "fish left" box */
    }
    ct_gone();

    if (S.tent) spr_anchor(&SPR_a_bench, 0, TBENCH_X, GROUND_Y, 0);   /* the tent's bench, in front of its hole's edge (Silver, Dec 26) */

    /* the neighbour on his bucket, with his own hole (extra) */
    if (SPR_a_neighbour_jig.frames) {
        spr_world(&SPR_hole, 0, NEIGH_HOLE - 12, 44, 0);
        spr_anchor(&SPR_a_neighbour_jig, anim_frame(&SPR_a_neighbour_jig, 0), NEIGH_X, GROUND_Y, 0);
    }

    if (R.act == ACT_WATER && R.act_hole >= 0 && R.act_hole < S.nholes) draw_dip(S.holes[R.act_hole].x);
    draw_hatch();
    /* sled and logs */
    int sit = ((R.jig_x && !R.act) || (R.act == ACT_LAND && R.land_jig && (R.phase == 0 || ct_heave()))) && !(in_tent(x) && x == TSEAT_X);   /* jigging: he sits on the sled, in the tent on the bench */
    int sx = S.under ? (S.px >= DARK_X ? CAVE_X - 34 : OFS + 425) : sit ? (S.face > 0 ? x - 13 : x - 4) : sled_left(x) ? SLED_STOP : sled_x(x);
    int east = S.under || (S.face > 0 && !sled_left(x));       /* left behind it still points at the bog */
    spr_world(sled_spr(east), 0, sx, 43, 0);
    for (int i = 0; i < imin(3, S.nsled); i++) spr_world(&SPR_log, 0, sx + 2, 40 - i * 5, 0);
    int load = S.nsled ? 46 - 5 * imin(3, S.nsled) : 48;
    draw_sled_fish(sx + 2, load);
    if (S.sled_water && R.act != ACT_WATER)                    /* Silver: the bucket is on the sled only once it is filled */
        spr_world(&SPR_bucket_s, 0, sx + (east ? 9 : 2), load - SPR_bucket_s.h + 1, 0);   /* smaller than at home (Silver, Dec 26) */

    if (!S.asleep) draw_bed_fur();                                /* asleep, it is drawn over you */
    spr_anchor(&SPR_a_bench, 0, BENCH_X, 152, 0);               /* on the bunker floor, in front of the fire */
    if (S.radio == 1) spr_anchor(&SPR_a_chair, 0, STOOL_X, 152, 0);   /* the radio room's chair (Silver) */
    spr_world(S.water ? &SPR_bucket : &SPR_bucket_e, 0, WATER_X, 152 - SPR_bucket.h, 0);   /* the bucket at home, full or empty */
    /* angler */
    const Sprite *a = &SPR_a_idle;
    uint32_t st = 0;
    if (R.sitting && R.lap == LAP_ON) { a = &SPR_a_pet; st = R.lap_t; }
    else if (R.sitting) { a = &SPR_a_sit; st = R.sit_start; }
    else if (R.act && R.act_anim) { a = R.act_anim; st = R.phase_start; }
    else if (R.act == ACT_LAND && R.phase == 1) { a = !ct_heave() ? &SPR_a_idle : R.land_jig ? &SPR_a_jig_hook : &SPR_a_pull; }
    else if (R.chop >= 0) { a = &SPR_a_chop; st = R.chop_start - CHOP_LEAD; }
    else if (R.walking) { a = on_skis() ? &SPR_a_ski : running() ? &SPR_a_run : &SPR_a_walk; st = R.walk_start; }   /* Silver: skiing has its own */
    else if (R.jig_x) a = &SPR_a_jig_hook;
    int flip = S.face < 0 && a != &SPR_a_climb;
    int low = S.px >= DARK_X ? CAVE_FLOOR - 40 : S.under == 2 ? LOW_TOP : 112;   /* top row when down: the cave is deeper than the bunker */
    int top = S.under ? low : 11;
    if (R.sitting && S.under && S.px == STOOL_X) top -= STOOL_UP;   /* the stool is taller than the bench */
    if (R.act == ACT_SAUNA) top -= STOOL_UP;                        /* the smoke sauna's upper bench too */
    if (R.act == ACT_CLIMB_DOWN || R.act == ACT_CLIMB_UP) {
        int n = !R.climb_low && low > 112 ? 24 : 12;
        int k = imin(n, (int)((R.now - R.act_start) * n / imax(1, (int)R.phase_ms)));
        int y0 = R.climb_low ? 112 : 11, y1 = R.climb_low ? LOW_TOP : low;   /* between the floors, or out to the snow */
        top = R.act == ACT_CLIMB_DOWN ? y0 + (y1 - y0) * k / n : y1 - (y1 - y0) * k / n;
    }
    walls_keep(x, top);
    if (S.asleep) {
        draw_angler(&SPR_a_sleep, anim_frame(&SPR_a_sleep, 0), OFS + 404 - cam, vy(180 + SPR_a_sleep.h) - SPR_a_sleep.h, 0, 1);
        draw_bed_fur();
        for (int i = 0; i < 3; i++) {             /* Zs drift up and to the right */
            int t = (int)((R.now / 10 + i * 100) % 300);
            gfx_text_shadow(OFS + 417 + t / 20 - cam, vy(176 - t / 12), t < 150 ? "z" : "Z", C_W, C_K);
        }
    } else {
        int pct = R.act && a == R.act_anim ? (a->loop ? act_pct()   /* a one-shot strip plays whole in its phase */
                                                     : (int)((uint32_t)a->ms * a->frames * 100 / imax(1, (int)R.phase_ms))) : a == &SPR_a_walk || a == &SPR_a_run ? TUN.walk_speed * 100 / 23 : a == &SPR_a_ski ? run_pct() :
                  a == &SPR_a_chop ? 1200 * 100 / SWING_MS : 100;   /* the chop strip is drawn for a 1.2 s swing */
        int fr = R.jig_x && !R.act ? (int)((R.now - R.jig_start) / 350 % 4) : anim_at(a, st, pct);
        if (R.jig_x && !R.act && R.jig_bite == 2) fr = hook_pose();
        if (R.act == ACT_LAND && R.land_jig && R.strike && R.phase == 0) fr = 4 + imin(1, (int)((R.now - R.phase_start) * 2 / (uint32_t)imax(1, (int)R.phase_ms)));   /* the lift out of the hole */
        if (a == &SPR_a_jig_hook) {                          /* only its frames without a rod: ct_rod draws it */
            if (R.jig_x && !R.act && R.jig_bite != 2) fr = ct_pose();
            else if (ct_heave()) fr = 3;
            else if (R.act == ACT_LAND) fr = !R.strike ? imin(fr, 3) : R.now - R.phase_start < 120 ? 2 : 3;
        }
        if (R.act == ACT_SHOOT)            /* hold B: nock, half, full draw; let go: loose, follow through */
            fr = R.phase == 0 ? (int)imin(4, (int)(draw_held() * 5 / (uint32_t)draw_full_ms()))
                              : 5 + (int)imin(1, (int)((R.now - R.phase_start) * 2 / LOOSE_MS));
    if (R.act == ACT_FIBRE) fr = bark_step() % 8;
    if (R.act == ACT_WATER) fr = dip_frame();
    if (R.act == ACT_IRON) { int u = iron_step() % 10; fr = u < 3 ? 1 : u < 5 ? 2 : u < 7 ? 3 : 4; if (iron_step() >= 30) { a = &SPR_a_addlog; fr = 5; } }
    if (R.act == ACT_SPREAD) {              /* stab, lift, and a toss over to the potatoes in the west */
        int t = spread_at(), u = t % 10;
        fr = t >= 40 ? 0 : u < 3 ? 1 : u < 5 ? 2 : u < 7 ? 3 : 4;
        if (fr == 4) flip = 1;
    }
    if (R.act == ACT_OFFER || R.act == ACT_RELEASE || R.act == ACT_FEED || (R.act == ACT_LAND && R.phase == 4)) fr = SPR_a_addlog.frames - 1;   /* the arm held out, without the log of this strip */
    if (S.under && S.px < DARK_X) draw_shadow(a, fr, x - (flip ? 28 : 20) - cam, vy(top + a->h) - a->h, flip, x, top);
    draw_angler(a, fr, x - (flip ? 28 : 20) - cam, vy(top + a->h) - a->h, flip, 1);
    if (a == &SPR_a_jig_hook && fr < 4) {
        static const uint8_t SELF[4] = {10, 45, 70, 90};   /* it comes up by itself: no meter */
        int on = R.jig_x && !R.act, hx = on ? R.jig_x : x + (flip ? -12 : 12), p = R.pull / (FULL_PULL / 100);
        int bend = !on ? SELF[fr] : iclamp(10 + p * 9 / 10 + (R.reel_on && pull_high() ? (int)(R.now / 45 % 2) * 8 - 4 : 0), 0, 100);   /* it trembles when it is too much */
        int ly = vy(on ? 52 : 58);
        if (!on && R.act == ACT_LAND && R.phase == 0 && R.act_hole >= 0 && R.act_hole < S.nholes && !R.bottle && !R.leg) ly = imin(ly, land_y(hx, hook_len(S.holes[R.act_hole].fish, R.fish_cm)));   /* to its mouth, over the ice too */
        ct_angler_rod(x - cam, vy(top + a->h) - a->h + a->ay, flip ? -1 : 1, fr, bend, hx, ly);
    }
    if (lamp_on()) lamp_find(a, fr);
    if (R.act == ACT_LAND && R.phase == 4 && R.act_hole >= 0 && R.act_hole < S.nholes) {   /* let go: it slips from his hand into the hole */
        int t = (int)(R.now - R.phase_start), T = 300, hx = S.holes[R.act_hole].x - cam, hy = vy(top + 40);
        if (t < T) ct_drop(S.holes[R.act_hole].x, t);
        else for (int i = 0; i < 6; i++) {
            int u = t - T, v = 26 + i * 7 % 20, y = (70 + i * 23 % 40) * u / 1000 - u * u / 5000;
            if (y >= 0) gfx_rect(hx + (i & 1 ? v : -v) * u / 1000, hy - 2 - y, 1 + (i & 1), 1, i & 2 ? C_I : C_Q1);
        }
    }
    if (R.act == ACT_RELEASE) {                    /* the jar in his hand, emptied into the tank or a hole, or filled from the tank */
        int jx = x + (flip ? -8 : 4) - cam, jy = vy(top + 40) - 23, full = (R.now - R.act_start < R.phase_ms / 2) == (R.act_flag != 1);
        gfx_rect(jx, jy, 5, 6, full ? C_Q1 : C_I); gfx_rect(jx, jy - 1, 5, 1, C_S); gfx_rect(jx + 1, jy + 1, 1, 3, C_W);
        if (full) gfx_rect(jx + 2, jy + 3, 2, 1, C_Y);
        int t = (int)(R.now - R.act_start) - (int)R.phase_ms / 2, T = 420, k = R.leg_show - 1;
        if (R.act_flag == 2 && k >= 0 && t >= 0) {  /* set free: a leap from the jar into the hole, and the splash */
            int d = flip ? -1 : 1, hx = x + 12 * d - cam, hy = vy(top + 40);
            if (t < T) draw_legend(k, 2, jx + 2 + (hx - jx - 2) * t / T, jy - 4 + (hy - jy + 4) * t / T - 88 * t / T * (T - t) / T, flip, 3);
            else for (int i = 0; i < 8; i++) {
                int u = t - T, v = 26 + i * 7 % 20, up = 60 + i * 23 % 40, y = up * u / 1000 - u * u / 5000;
                if (y >= 0) gfx_rect(hx + (i & 1 ? v : -v) * u / 1000, hy - 2 - y, 1 + (i & 1), 1, i & 2 ? C_S : C_W);
            }
        }
    }
    if (R.act == ACT_IRON) draw_iron_dug(x);
    for (int k = 0; R.act == ACT_SPREAD && k < NPLOTS; k++) {     /* the compost in the air */
        int t = (int)((R.now - R.phase_start) * 500 / (uint32_t)imax(1, (int)R.phase_ms)) - k * 100 - 70;   /* 0..99 on its way */
        if (t < 0 || t > 99) continue;
        int x0 = x - 22, y0 = GROUND_Y - 20, cx = x0 + (PLOT_X[NPLOTS - 1 - k] - x0) * t / 100 - cam, cy = vy(y0 + 14 * t / 100 - 22 * 4 * t * (100 - t) / 10000);
        gfx_rect(cx - 2, cy - 2, 5, 4, C_K); gfx_rect(cx - 1, cy - 1, 3, 2, C_M); gfx_rect(cx, cy - 1, 1, 1, C_G1);
        gfx_rect(cx + 5, cy + 2, 1, 1, C_M); gfx_rect(cx + 7, cy - 1, 1, 1, C_O); gfx_rect(cx + 4, cy - 4, 1, 1, C_M);
    }
    if (a == &SPR_a_chop && working_fast()) {      /* tapping A: chips fly from every hit */
        static const uint8_t CHIP[] = {C_O, C_Y, C_W, C_O, C_S, C_Y};
        int t = (int)((R.now - R.chop_start) % (uint32_t)SWING_MS) * 800 / SWING_MS;
        for (int i = 0; t < 300 && i < 6; i++) {
            int dir = i & 1 ? -1 : 1, v = 30 + i * 9, up = 50 + (i * 23) % 40;
            gfx_rect(x + (flip ? -15 : 14) + dir * v * t / 1000 - cam, vy(top + 19 - up * t / 1000 + t * t / 2500), 1 + (i < 2), 1, CHIP[i]);
        }
    }
    if (a == &SPR_a_hold && R.act == ACT_LAND) {   /* the fish in his hand, its own kind (one pose for all) */
        int hx = x + (flip ? -8 : 7), hy = vy(top + 40) - 20 + (fr & 1);
        if (R.bottle) gfx_sprite(&SPR_a_bottle, 0, hx - cam - 3, hy, flip);
        else if (R.leg) draw_legend(R.leg - 1, 0, hx - cam, hy + 6, flip, 3);
        else ct_hold(hx, hy, flip ? -1 : 1);
    }
    if (on_skis() && a != &SPR_a_ski && R.act != ACT_CLIMB_DOWN && R.act != ACT_CLIMB_UP) draw_skis(x - cam, flip ? -1 : 1);
    }
    walls_put();
    floor_put();
    draw_lying();
    if (!S.under == !R.arr_ug) draw_arrow();
    if (!S.under && wolf_front()) { draw_wolf(); draw_wolf_eyes(); }
    if (bear_front()) { draw_bear(); draw_bear_eyes(); }
    if (!were_down()) draw_were();
    bog_mist(1);
    /* the cat (Silver), in front of you: wild in the mixed woods, then on the hearth; asleep while the stove is warm */
    if (!S.cat_home) spr_anchor(&SPR_a_cat_sit, anim_frame(&SPR_a_cat_sit, 0), CAT_X, GROUND_Y, x < CAT_X);
    else if (R.lap == LAP_ON && R.sitting) {                      /* on your lap, drawn with you; it purrs */
        int t = (int)((R.now - R.lap_t) % 4200);
        if (t > 900 && t < 2700) gfx_text_shadow(CAT_HOME_X - 31 - (t - 900) / 450 - cam, vy(133 - (t - 900) / 200), "prr", C_I, C_K);
    }
    else if (R.lap == LAP_UP || R.lap == LAP_DOWN) {              /* the hop between the hearth and your lap */
        int k = imin(LAP_LEAP_MS, (int)(R.now - R.lap_t)) * 100 / LAP_LEAP_MS, h = R.lap == LAP_UP ? k : 100 - k;
        spr_anchor(&SPR_a_cat_sit, 1, CAT_HOME_X - 4, 152 - 5 * h / 100 - 3 * k * (100 - k) / 2500, 1);
    }
    else if (S.stove > 0) spr_anchor(&SPR_a_cat_sleep, anim_frame(&SPR_a_cat_sleep, 0), CAT_HOME_X, 152, 0);
    else spr_anchor(&SPR_a_cat_sit, anim_frame(&SPR_a_cat_sit, 0), CAT_HOME_X, 152, 0);

    if (R.act == ACT_LAND && R.phase == 1 && !R.esc) {
        int hop = (int)((R.now - R.phase_start) * (uint32_t)(R.bottle ? 100 : TUN.flop_speed_pct) / 100 % 300u);
        if (R.bottle) spr_world(&SPR_a_bottle, 0, R.flop_x - 3, 52 - SPR_a_bottle.h + 1 - 3 * hop * (300 - hop) / 22500, S.face < 0);
        else if (R.leg) draw_legend(R.leg - 1, 0, R.flop_x - cam, vy(52) - 3 - 6 * hop * (300 - hop) / 22500, S.face < 0, 3);
        else {
            if (R.act_hole >= 0 && R.act_hole < S.nholes) ct_landed(S.holes[R.act_hole].x);
            if (R.act_hole >= 0 && R.act_hole < S.nholes) draw_splash(S.holes[R.act_hole].x);
        }
    }
    smoke_rooms();
    bunker_lights();
    tent_light();
    if (S.under && S.px < DARK_X) radio_fx();
    if (R.act == ACT_DIG && lroom_digging() >= 0) low_clods();
    else if (R.act == ACT_DIG && (S.radio == 2 || (S.dig_until && S.rooms < NROOMS))) {   /* clods of soil fly off the face */
        int e = dig_face_x(), rad = S.radio == 2, fx = rad ? e + 5 : e + 10, dir = rad ? -1 : 1;
        uint32_t el = R.now - R.act_start;
        gfx_light(fx + 4 * dir - cam, vy(118), 30, 70 + sway(500, 20, 0), fx - 34 - cam, vy(62), fx + 34 - cam, vy(158));
        for (int i = 0; i < 7; i++) {
            uint32_t u = el + (uint32_t)i * 173u, t = u % 640u, h = hash32(u / 640u * 7u + (uint32_t)i);
            int x = fx + dir * (int)((18 + h % 40) * t / 1000), y = 104 + (int)(h >> 8 & 31) - (int)((40 + (h >> 16 & 31)) * t / 1000) + (int)(t * t / 6000);
            if (y > 151) y = 151;
            uint8_t c = world_pix[(ROOM_Y + 74 + (int)(h >> 20 & 31)) * PIC_WORLD_W + iclamp((rad ? e + 4 : e + 12) - OFS, 0, PIC_WORLD_W - 1)];
            int sz = 1 + (int)(h >> 28 & 1);
            gfx_rect(x - cam, vy(y), sz, sz, c);
        }
    }
    if (S.under && S.px < DARK_X && !busy()) {            /* Silver: show where to dig from anywhere in the bunker */
        RoomInfo rr = {"RADIO ROOM", (uint8_t)TUN.radio_spruce, (uint8_t)TUN.radio_pine, 0, 0};
        if (S.rooms < NROOMS && !S.dig_until) dig_hint(room_x(S.rooms), bunker_left() - 6, TUN.dig_box_top, TUN.dig_box_bot, 96, &ROOM[S.rooms]);
        if (!S.radio) dig_hint(RADIO_X + 6, RADIO_X + RADIO_W, TUN.dig_box_top, TUN.dig_box_bot, 96, &rr);
        if (S.under == 2) {                               /* its side rooms, once you are down there */
            RoomInfo qa = lroom_info(LR_AQUA), qb = lroom_info(LR_ALTAR);
            if (!S.aqua) dig_hint(AQUA_X + 2, AQUA_X + AQUA_W, LOW_CEIL + 2, LOW_FLOOR + 5, 174, &qa);
            if (S.altar == 1 && !S.sroom) { RoomInfo qs = lroom_info(LR_SAUNA); dig_hint(SAUNA_X, ALTAR_X - 2, LOW_CEIL + 2, LOW_FLOOR + 5, 174, &qs); }
            if (S.altar == 1 && S.sroom == 1 && !S.wroom) { RoomInfo qw = lroom_info(LR_WORMS); dig_hint(WORMS_X, SAUNA_X - 2, LOW_CEIL + 2, LOW_FLOOR + 5, 174, &qw); }
            if (at_worms() && !S.smithy) { RoomInfo qm = lroom_info(LR_SMITH); dig_hint(SMITH_X, WORMS_X - 2, LOW_CEIL + 2, LOW_FLOOR + 5, 174, &qm); }
            if (!S.altar) dig_hint(ALTAR_X, LOW_X - 2, LOW_CEIL + 2, LOW_FLOOR + 5, 174, &qb);
        }
    }
    if (S.rooms < NROOMS && !S.dig_until) {             /* the dig face glows as you come near */
        int fx = bunker_left() - 4, d = iabs(px() - fx);
        if (d < 110) {
            int lvl = (150 + sway(1600, 60, 0)) * (110 - d) / 110;
            gfx_light(fx - cam, vy(110), 44, lvl, bunker_left() - 14 - cam, vy(62), bunker_left() + 30 - cam, vy(160));
        }
    }
    weather_fx();
    draw_darkest();
    draw_bats();
    draw_lamp();
    hole_boxes();
    draw_tent_time();
    draw_pull();
    if ((int32_t)(R.pop_until - R.now) > 0) {
        /* Silver: "add frames": it shoots up fast and slows down (ease out), so it moves a pixel
         * every frame or two at first instead of one step every 125 ms */
        int pm = imax(200, TUN.pop_ms), u = imin(pm, pm - (int)(R.pop_until - R.now)), v = pm - u;
        int rise = TUN.pop_rise - (int)((int64_t)TUN.pop_rise * v * v / ((int64_t)pm * pm));
        int tx = x - 20 - cam, ty = vy(S.under ? TUN.pop_y_under : TUN.pop_y) - rise;
        if (!S.under && ((int32_t)(R.catch_until - R.now) > 0 || R.act == ACT_LAND)) {   /* the catch card is up there: beside him, away from the fish in his hand */
            int w = gfx_text_w(R.pop);
            tx = iclamp(S.face < 0 ? x + 18 - cam : x - 18 - w - cam, 2, SCREEN_W - w - 2); ty += TUN.pop_card_dy;
        }
        gfx_text_shadow(tx, ty, R.pop, C_Y, C_K);
    }
}

SMALL_CODE
static void draw_hud(void)
{
    char buf[32];
    const int y = TUN.hud_y, bh = imax(3, TUN.hud_bar_h);
    ui_top();
    for (int i = 0; i < hp_max(); i++) gfx_sprite(i < S.hp ? &SPR_heart : &SPR_heart_empty, 0, TUN.hud_hearts_x + i * 9, y, 0);
    if (S.hp > 0 && S.starve_acc > 0) {      /* hunger empties the last heart from the top, food fills it again (Dec 25) */
        int all = imax(1, TUN.starve_heart_min), x = TUN.hud_hearts_x + (S.hp - 1) * 9;
        int gone = 1 + iclamp((S.starve_acc * 5 + all - 1) / all, 1, 4);   /* the heart is rows 1..5 of its picture; its tip stays red until it is lost */
        ui_rect(x, y, SPR_heart_empty.w, gone, U_BG);
        gfx_sprite_into(g_fb, SCREEN_W, y + gone, &SPR_heart_empty, 0, x, y, 0);   /* the picture ends at row y + gone: only the top of the empty heart */
    }
    gfx_sprite(&SPR_food, 0, TUN.hud_food_x, y, 0);
    draw_bar(TUN.hud_food_x + 11, y, imax(3, TUN.hud_food_w), bh, S.food / FOOD_ONE, S.food < 20 * FOOD_ONE ? C_R : C_Y);
    gfx_sprite(S.stove > 0 ? &SPR_flame : &SPR_flame_out, 0, TUN.hud_stove_x, y - 1, 0);
    draw_bar(TUN.hud_stove_x + 10, y, imax(3, TUN.hud_stove_w), bh, S.stove * 100 / STOVE_MAX, C_R);
    gfx_sprite(&SPR_energy, 0, TUN.hud_energy_x + 1, y, 0);   /* Silver: a smaller bolt, as tall as the bars */
    int e = S.energy / ENERGY_ONE;
    draw_bar(TUN.hud_energy_x + 8, y, imax(3, TUN.hud_energy_w), bh, e, e < TUN.energy_tired ? C_R : C_I);
    SB b = sb(buf, sizeof buf);
    ss(&b, "DAY "); si(&b, gt() / DAY + 1); ss(&b, " "); si2(&b, (gt() % DAY) / 60); ss(&b, ":"); si2(&b, gt() % 60);
    gfx_text_right(314, y, buf, C_W);
    int dw = gfx_text_w(buf);
    b = sb(buf, sizeof buf); si(&b, wx_temp(wx_now())); ss(&b, "C");   /* Silver: the temperature, just the number */
    gfx_text_right(314 - dw - 3, y, buf, C_S);   /* -50C and a two-digit day just fit */
}

/* "SPRUCE 12  PINE 4  BIRCH 0": the woodshed's logs by kind (Silver, Dec 17) */
static void log_counts(SB *b)
{
    static const uint8_t ORDER[NTR] = {TR_SPRUCE, TR_PINE, TR_BIRCH, TR_MAPLE};
    for (int i = 0; i < NTR; i++) {
        if (i) ss(b, " ");
        ss(b, TREE[ORDER[i]].name); ss(b, " "); si(b, *box_of(ORDER[i]));
    }
}
/* Silver: no panels along the bottom in the bunker (room for a floor further down later): what a room has to say
 * stands in small letters at its top while you are in it, and only what you wait for, no counts. */
#define TAG_Y 70                                    /* picture row of the first line, under the ceiling beam */
/* At the stove with fish on the lines: how many, and when they are dry (one line: the fish hang right under it) */
static void draw_dry_panel(void)
{
    char a[40];
    int left = hung_wait(S.dry, S.ndry);
    SB b = sb(a, sizeof a);
    if (!left) ss(&b, "DRY"); else if (S.stove <= 0) ss(&b, "NO FIRE"); else { ss(&b, "DRY IN "); dur(&b, left); }
    gfx_text_small_c(OFS + 397 - cam, vy(TAG_Y), a, !left ? C_G1 : S.stove <= 0 ? C_R : C_Y, C_K);
}
/* The same in the smoke sauna: shorter, the room is narrow */
static void draw_smoke_panel(void)
{
    char a[32];
    int left = hung_wait(S.smoke, S.nsmoke);
    SB b = sb(a, sizeof a);
    if (left) dur(&b, left); else ss(&b, "READY");
    gfx_text_small_c(SAUNA_X + SAUNA_W / 2 - cam, vy(LOW_CEIL + 1), a, left ? C_Y : C_G1, C_K);
}
static void draw_cellar_panel(void)
{
    int cx = room_x(RM_CELLAR) + ROOM_WS[RM_CELLAR] / 2 - cam;
    if (!S.cat_home && TUN.mice_min > 0 && S.ncellar)   /* no cat: the mice get a fish every few hours */
        gfx_text_small_c(cx, vy(TAG_Y) + 8, "MICE!", C_R, C_K);
}
/* At the tank: who is hungry and the worms you have, or how long till the next feeding (Silver, Dec 24) */
static void draw_tank_panel(void)
{
    char a[32];
    int cx = AQUA_X + AQUA_W / 2 - cam, y = vy(LOW_CEIL + 1), n = tank_count(1), wait = 1 << 30;
    if (tank_count(0) == tank_count(2)) return;          /* nobody left to feed */
    SB b = sb(a, sizeof a);
    if (n) {
        ss(&b, "HUNGRY "); si(&b, n);
        ss(&b, "  "); ss(&b, "WORMS "); si(&b, S.worms);
        gfx_text_small_c(cx, y, a, S.worms ? C_Y : C_R, C_K);
        return;
    }
    for (int k = 0; k < NLEG; k++) if (S.tank[k] && !leg_full(k)) wait = imin(wait, leg_wait(k));
    ss(&b, "HUNGRY IN "); dur(&b, wait);
    gfx_text_small_c(cx, y, a, C_W, C_K);
}
/* At the worm bed: the worms in it, and what is still growing (Silver: no second line when nothing is) */
static void draw_wbed_panel(void)
{
    char a[32];
    int cx = WORMS_X + WORMS_W / 2 - 6 - cam, y = vy(LOW_CEIL + 1);   /* on the ceiling beam, clear of the shelf */
    SB b = sb(a, sizeof a); ss(&b, "WORMS "); si(&b, S.wbed); if (bed_fat()) { ss(&b, ", FAT: "); si(&b, bed_fat()); }
    gfx_text_small_c(cx, y, a, S.wbed ? C_G1 : C_Y, C_K);
    if (!S.wgrow) return;
    b = sb(a, sizeof a); ss(&b, "+"); si(&b, S.wgrow); ss(&b, " IN "); dur(&b, wbed_wait());
    gfx_text_small_c(cx, y + 8, a, C_W, C_K);
}
/* In the smithy, over the furnace: what lies ready, what is in the fire and for how long, and the ore in the basket. Over the anvil: the iron there is. */
static void draw_smith_panel(void)
{
    char a[40];
    int anvil = at_anvil(px()), cx = SMITH_X + (anvil ? 78 : 36) - cam, y = vy(LOW_CEIL + 1);
    SB b = sb(a, sizeof a);
    if (anvil) { ss(&b, "IRON "); si(&b, S.bars); gfx_text_small_c(cx, y, a, S.bars ? C_G1 : C_Y, C_K); return; }
    if (S.got_iron || S.got_sil) {
        if (S.got_iron) { si(&b, S.got_iron); ss(&b, " IRON"); }
        if (S.got_sil) { if (S.got_iron) ss(&b, " + "); si(&b, S.got_sil); ss(&b, " SILVER"); }
        ss(&b, " READY");
    } else { ss(&b, "BOG IRON "); si(&b, S.ore_bin + S.iron); if (S.ore) { ss(&b, "  SILVER "); si(&b, S.ore); } }
    gfx_text_small_c(cx, y, a, S.got_iron || S.got_sil ? C_G1 : C_Y, C_K);
    if (!smelt_on()) return;
    b = sb(a, sizeof a); si(&b, S.sm_iron + S.sm_sil); ss(&b, " IN "); dur(&b, smelt_wait());
    gfx_text_small_c(cx, y + 8, a, C_W, C_K);
}
static void draw_land_panel(void)
{
    if (zone() == Z_LOW && at_smith(px()) && !busy()) { draw_smith_panel(); return; }
    if (zone() == Z_LOW && at_tank(px()) && !busy()) { draw_tank_panel(); return; }
    if (zone() == Z_LOW && at_wbed(px()) && !busy()) { draw_wbed_panel(); return; }
    if (zone() == Z_BUNKER && spot(px()) == SP_STOVE && S.ndry && (!busy() || R.act == ACT_HANG)) { draw_dry_panel(); return; }
    if (zone() == Z_LOW && at_sauna(px()) && S.nsmoke && (!busy() || R.act == ACT_SMOKE)) { draw_smoke_panel(); return; }
    if (zone() == Z_BUNKER && spot(px()) == SP_CELLAR && !busy()) { draw_cellar_panel(); return; }
    if (zone() != Z_WOODS) return;     /* the progress panel: woodcutting, or a potato plot */
    if (px() >= DARK_X) return;        /* nothing to chop in the dark forest: keep the view clear */
    char t[32], r[16], a[40], bb[24];
    SB b;
    int ti = R.chop >= 0 ? R.chop : R.chop_to ? R.chop_to - 1 : tree_at(px()), pi = plot_at(px());
    if (pi >= 0) {
        const Plot *p = &S.plots[pi];
        int st = plot_stage(pi), el = S.t - p->planted;
        b = sb(t, sizeof t); ss(&b, "WILD POTATOES");
        b = sb(r, sizeof r); si(&b, plot_yield(p->fed)); ss(&b, " UNDER");
        b = sb(a, sizeof a);
        if (st == 4) ss(&b, "RIPE! A: DIG UP");
        else { ss(&b, "RIPE IN "); dur(&b, p->planted + plot_grow(p) - S.t); }
        b = sb(bb, sizeof bb);
        if (p->fed) ss(&b, p->fed > 1 ? "BONE MEAL" : "FED");
        else ss(&b, "NO COMPOST");
        int pct = imin(100, el * 100 / plot_grow(p));
        int y = TUN.panel_y;
        int x0 = TUN.panel_x, w = imax(8, TUN.panel_w), l = x0 + TUN.panel_pad, rt = x0 + w - TUN.panel_pad;
        draw_box(x0, y, w, imax(6, TUN.panel_h), C_K, C_B1);
        gfx_text(l, y + TUN.panel_title_dy, t, C_Y);
        gfx_text_right(rt, y + TUN.panel_title_dy, r, C_I);
        draw_bar(l, y + TUN.panel_bar_dy, imax(3, rt - l), imax(3, TUN.panel_bar_h), pct, C_G1);
        gfx_text(l, y + TUN.panel_row_dy, a, C_W);
        gfx_text_right(rt, y + TUN.panel_row_dy, bb, p->fed ? C_Y : C_W);
        return;
    }
    if (at_compost(px())) {
        int left = worms_left(), wait = worm_wait(), y = TUN.panel_y;
        int x0 = TUN.panel_x, w = imax(8, TUN.panel_w), l = x0 + TUN.panel_pad, rt = x0 + w - TUN.panel_pad;
        draw_box(x0, y, w, imax(6, TUN.panel_h), C_K, C_B1);
        gfx_text(l, y + TUN.panel_title_dy, "COMPOST PILE", C_Y);
        b = sb(r, sizeof r); ss(&b, "WORMS "); si(&b, S.worms); gfx_text_right(rt, y + TUN.panel_title_dy, r, C_I);
        draw_bar(l, y + TUN.panel_bar_dy, imax(3, rt - l), imax(3, TUN.panel_bar_h), left ? R.act == ACT_SPREAD ? 100 - R.swings * 100 / NPLOTS : 100 : compost_empty() ? 0 : 100 - wait * 100 / imax(1, TUN.worm_back_min), left ? C_G1 : C_B1);
        b = sb(a, sizeof a);
        if (left) { ss(&b, "IN THE PILE: "); si(&b, left); }
        else if (compost_empty()) {
            SB c = sb(bb, sizeof bb);
            if (S.bonemeal) { ss(&b, "EMPTY: BONE MEAL OR FISH"); ss(&c, "BAGS "); si(&c, S.bonemeal); }
            else { ss(&b, "EMPTY: "); si(&b, TUN.compost_bones); ss(&b, " BONES OR FISH"); ss(&c, "BONES "); si(&c, S.bones); }
            gfx_text_right(rt, y + TUN.panel_row_dy, bb, !S.bonemeal && S.bones < TUN.compost_bones ? C_R : C_W);
        } else { si(&b, S.heap); ss(&b, S.heap_fat >= S.heap ? " FAT WORMS IN " : " WORMS IN "); dur(&b, wait); }
        gfx_text(l, y + TUN.panel_row_dy, a, C_W);
        return;
    }
    if (at_willow(px())) {
        int wait = S.willow_wait, full = imax(1, TUN.willow_back_min), y = TUN.panel_y;
        int x0 = TUN.panel_x, w = imax(8, TUN.panel_w), l = x0 + TUN.panel_pad, rt = x0 + w - TUN.panel_pad;
        draw_box(x0, y, w, imax(6, TUN.panel_h), C_K, C_B1);
        gfx_text(l, y + TUN.panel_title_dy, "WILLOW", C_Y);
        b = sb(r, sizeof r); ss(&b, "FIBRES "); si(&b, S.fibres); gfx_text_right(rt, y + TUN.panel_title_dy, r, C_I);
        draw_bar(l, y + TUN.panel_bar_dy, imax(3, rt - l), imax(3, TUN.panel_bar_h), imax(0, 100 - wait * 100 / full), wait ? C_B1 : C_G1);
        b = sb(a, sizeof a);
        if (wait) { ss(&b, "AGAIN IN "); dur(&b, wait); } else { ss(&b, "GIVES "); si(&b, TUN.fibre_willow); ss(&b, " FIBRES"); }
        gfx_text(l, y + TUN.panel_row_dy, a, C_W);
        return;
    }
    if (iron_at(px()) >= 0) {
        int wait = S.iron_wait[iron_at(px())], full = imax(1, TUN.iron_back_min), y = TUN.panel_y;
        int x0 = TUN.panel_x, w = imax(8, TUN.panel_w), l = x0 + TUN.panel_pad, rt = x0 + w - TUN.panel_pad;
        draw_box(x0, y, w, imax(6, TUN.panel_h), C_K, C_B1);
        gfx_text(l, y + TUN.panel_title_dy, "BOG IRON", C_Y);
        b = sb(r, sizeof r); ss(&b, "ORE "); si(&b, S.iron); gfx_text_right(rt, y + TUN.panel_title_dy, r, C_I);
        draw_bar(l, y + TUN.panel_bar_dy, imax(3, rt - l), imax(3, TUN.panel_bar_h), R.act == ACT_IRON ? 100 - iron_step() * 100 / 40 : imax(0, 100 - wait * 100 / full), wait ? C_B1 : C_G1);
        b = sb(a, sizeof a);
        if (wait) { ss(&b, "AGAIN IN "); dur(&b, wait); } else ss(&b, "A LUMP UNDER THE MOSS");
        gfx_text(l, y + TUN.panel_row_dy, a, C_W);
        return;
    }
    b = sb(t, sizeof t); ss(&b, "WOODCUTTING LV "); si(&b, lv(S.wc_xp));
    b = sb(r, sizeof r); si(&b, lv_pct(S.wc_xp)); ss(&b, "%");
    int pct = lv_pct(S.wc_xp);
    b = sb(a, sizeof a);
    if (ti < 0) ss(&b, "WALK TO A TREE");
    else if (tree(ti)->left > 0) {
        const TreeInfo *in = &TREE[tree(ti)->kind];
        ss(&b, in->name); ss(&b, " LV "); si(&b, in->req); ss(&b, " ~"); si(&b, chop_secs(tree(ti)->kind)); ss(&b, "S");
    } else { ss(&b, "STUMP "); dur(&b, tree(ti)->back - S.t); }
    b = sb(bb, sizeof bb); ss(&b, "SLED "); si(&b, S.nsled); ss(&b, "/"); si(&b, sled_cap());
    int y = TUN.panel_y - (S.under ? TUN.panel_under_dy : 0);
    int x0 = TUN.panel_x, w = imax(8, TUN.panel_w), l = x0 + TUN.panel_pad, rt = x0 + w - TUN.panel_pad;
    draw_box(x0, y, w, imax(6, TUN.panel_h), C_K, C_B1);
    gfx_text(l, y + TUN.panel_title_dy, t, C_Y);
    gfx_text_right(rt, y + TUN.panel_title_dy, r, C_I);
    draw_bar(l, y + TUN.panel_bar_dy, imax(3, rt - l), imax(3, TUN.panel_bar_h), pct, C_G1);
    gfx_text(l, y + TUN.panel_row_dy, a, C_W);
    gfx_text_right(rt, y + TUN.panel_row_dy, bb, C_W);
}

static void row(int x, int xr, int y, const char *l, const char *v, uint8_t vc)
{
    gfx_text(x, y, l, C_I);
    gfx_text_right(xr, y, v, vc);
}

/* Right half of the pack while an item is picked: the fish 4x big, a ruler under it in cm
 * (Silver), and what it is worth. */
static void draw_ruler(int x0, int w, int cm, int y)
{
    char buf[12];
    gfx_rect(x0, y, w, 6, C_Y);
    gfx_rect(x0, y + 6, w, 1, C_M);
    int step = w >= cm * 3 ? 1 : 5;                   /* a tick every cm when they are 3 px apart */
    for (int c = 0; c <= cm; c += step) {
        int tx = x0 + (w - 1) * c / cm;
        gfx_rect(tx, y, 1, c % 10 == 0 ? 5 : c % 5 == 0 ? 4 : 2, C_M);
    }
    gfx_text(x0, y + 9, "0", C_I);
    SB b = sb(buf, sizeof buf); si(&b, cm); ss(&b, " CM");
    gfx_text_right(x0 + w, y + 9, buf, C_W);
}
/* Cooked, smoked, burnt and dried colours of every palette colour, by brightness (built once in RAM). */
static uint8_t fish_lut[4][256];
static void fish_lut_init(void);
/* An item drawn as its fish from the water, centred on (cx, cy), scale sc: raw ones swim,
 * cooked / smoked / burnt / dried ones are frame 0 recoloured. */
static const uint8_t (*fish_colours(int k))[256]   /* the item's colours, 0 = as it swims */
{
    static int lut_ready;
    int m = k == IT_B ? 2 : is_smoked(k) ? 1 : is_cooked(k) ? 0 : is_dried(k) ? 3 : -1;
    if (m < 0) return 0;
    if (!lut_ready) { fish_lut_init(); lut_ready = 1; }
    return (const uint8_t (*)[256])fish_lut[m];
}
static void draw_fish_item(int k, int cx, int cy)
{
    const uint8_t (*col)[256] = fish_colours(k);
    const Sprite *s = fish_little(item_fish(k));
    gfx_sprite_parts(s, 0, col, col ? 0 : little_frame(s), cx - s->fw / 2, cy - s->h / 2, 0, 1);
}
static void fish_lut_init(void)
{
    static const uint32_t RAMP[4][5] = {{0x3a2014, 0x7a4220, 0xc27a3a, 0xe8b060, 0xf6dc9a},
                                        {0x24140c, 0x5a3016, 0x94561e, 0xc4862e, 0xe0b05a},
                                        {0x0b1020, 0x1e1612, 0x2e1e16, 0x3a2418, 0x5a3a24},
                                        {0x3a2a1c, 0x6e5638, 0xa88a5c, 0xd0b888, 0xf0e0b8}};
    for (int m = 0; m < 4; m++)
        for (int c = 0; c < 256; c++) {
            uint32_t v = PALETTE_RGB[c];
            int r = v >> 16 & 255, g = v >> 8 & 255, b = v & 255, lum = (r * 3 + g * 6 + b) / 10;
            fish_lut[m][c] = (uint8_t)c;
            if (c >= PAL_COLOURS || lum < 30) continue;          /* keep the dark outline */
            int t = imin(4, lum * 5 / 256);
            uint32_t w = RAMP[m][t];
            int wr = w >> 16 & 255, wg = w >> 8 & 255, wb = w & 255, best = 1 << 30;
            for (int k = 0; k < PAL_COLOURS; k++) {
                uint32_t q = PALETTE_RGB[k];
                int dr = (int)(q >> 16 & 255) - wr, dg = (int)(q >> 8 & 255) - wg, db = (int)(q & 255) - wb;
                int d = dr * dr + dg * dg + db * db;
                if (d < best) { best = d; fish_lut[m][c] = (uint8_t)k; }
            }
        }
}
/* Silver: the same fish as in the water, big (raw ones keep swimming); cooked, smoked and burnt ones are that fish
 * recoloured. In a box from row y, a ruler under it; returns the row under the box. */
static int draw_fish_big(const Item *it, int cx, int y)
{
    const Sprite *s = FISH_BIG[item_fish(it->k) - 1];
    int w = s->fw, bot = y + s->h + 10;
    draw_box(cx - w / 2 - 6, y, w + 12, s->h + 10, C_B2, C_B1);
    gfx_sprite_parts(s, 0, fish_colours(it->k), 0, cx - w / 2, y + 5, 0, 1);
    if (it->cm) draw_ruler(cx - w / 2 + 1, w - 2, it->cm, bot + 3);
    return bot;
}
static void draw_item_card(const Item *it, int x, int xr)   /* in the pack, or in the cellar (R.show_pack 2) */
{
    char buf[32];
    SB b;
    int k = it->k, g = it->g[0] | it->g[1] << 8;
    gfx_text(x, 30, item_name(k), C_Y);
    int bot = draw_fish_big(it, (x + xr) / 2, 42);
    int y = imin(136, it->cm ? bot + 24 : bot + 6);
    b = sb(buf, sizeof buf);
    if (it->cm) { si(&b, it->cm); ss(&b, "CM "); weight(&b, g); } else ss(&b, "-");
    row(x, xr, y, "SIZE", buf, C_W);
    int fv = food_value(k, it->cm);
    b = sb(buf, sizeof buf); if (fv) dur(&b, fv / DRAIN_WARM); else ss(&b, "COOK IT");
    row(x, xr, y + 14, "FOOD", buf, fv ? C_W : C_I);
    b = sb(buf, sizeof buf); ss(&b, "+");
    if (wbed_fish() || heap_fish()) { si(&b, heap_fish() ? TUN.worm_dig : fish_worms(k)); row(x, xr, y + 28, "WORMS", buf, C_G1); }
    else { si(&b, fish_bones(k)); ss(&b, " EATEN"); row(x, xr, y + 28, "BONES", buf, C_W); }
    if (R.show_pack == 2) {                         /* nothing goes bad down there: the room in the pack instead */
        b = sb(buf, sizeof buf); si(&b, pack_grid()); ss(&b, "/"); si(&b, pack_size());
        row(x, xr, y + 42, "PACK", buf, S.npack >= pack_cap() ? C_R : C_W);
        return;
    }
    b = sb(buf, sizeof buf);
    if (is_cooked(k)) {
        int left = it->made + TUN.spoil_min - S.t;
        if (left > 0) dur(&b, left); else ss(&b, "NOW");
    } else if (is_smoked(k) || is_dried(k)) ss(&b, "NEVER"); else ss(&b, "-");
    row(x, xr, y + 42, "GOES BAD IN", buf, C_W);
    b = sb(buf, sizeof buf); si(&b, R.pack_sel + 1); ss(&b, " OF "); si(&b, pack_cards());
    gfx_text_right(xr, 196, buf, C_I);
}

/* The puskar card: the bottle big, how many, and what one does (A drinks it) */
/* A legend's jar round the point cx, cy: glass, a lid, the water, and the fish swimming in it. */
__attribute__((noinline)) static void draw_jar(int k, int size, int cx, int cy, int sc)
{
    const Sprite *s = LEG_SPR[size];
    int w = (s->fw + 4) * sc, h = (s->h + 2) * sc, x = cx - w / 2, y = cy - h / 2 + sc;
    gfx_rect(x + 2 * sc, y - 2 * sc, w - 4 * sc, sc, C_O);           /* the lid */
    gfx_rect(x + sc, y - sc, w - 2 * sc, h + sc, C_I);
    gfx_rect(x, y, w, h - sc, C_I);
    gfx_rect(x + sc, y, w - 2 * sc, h - sc, C_B2);
    gfx_rect(x + sc, y, w - 2 * sc, sc, C_S);                        /* the water's top */
    gfx_sprite_parts(s, 0, 0, k * 2 + (int)(R.now / 180u & 1), cx - s->fw * sc / 2, y + sc / 2, 0, sc);
    gfx_rect(x + 2 * sc, y + 2 * sc, sc, 3 * sc, C_W);               /* a shine on the glass */
}
/* A log in its tree's bark colour (spruce as drawn, pine red, birch white with black marks,
 * maple grey): SPR_log with its bark and marks recoloured, so no new art. */
static void draw_log_icon(int kind, int x, int y)
{
    static const uint8_t BARK[NTR][2] = {{C_M, C_O}, {C_W, C_K}, {C_R, C_M}, {C_L, C_B1}};   /* by TR_ */
    uint8_t map[1][256];
    for (int c = 0; c < 256; c++) map[0][c] = (uint8_t)c;
    map[0][C_M] = BARK[kind][0]; map[0][C_O] = BARK[kind][1];
    gfx_sprite_parts(&SPR_log, 0, (const uint8_t (*)[256])map, 0, x, y, 0, 1);
    gfx_rect(x + 11, y + 1, 1, 4, C_O); gfx_rect(x + 12, y + 2, 1, 2, C_O);   /* the cut end stays wood coloured */
    gfx_rect(x + 11, y + 1, 1, 1, C_Y); gfx_rect(x + 12, y + 2, 1, 1, C_Y); gfx_rect(x + 11, y + 3, 1, 1, C_Y);
}
/* The treasure map: TMAP_SPAN px of the woods at half size in brown ink on old paper, from the game's own trees
 * and landmarks, so it always matches the world. A pixel of it is 2 of the world. */
static uint8_t ink_lut[256], ink_paper, ink_dark, ink_mid;
static void ink_init(void)
{
    if (ink_paper) return;
    ink_dark = pal_near(0x5c, 0x38, 0x20); ink_mid = pal_near(0xc7, 0x9a, 0x62);
    for (int c = 0; c < 256; c++) {
        uint32_t q = c < PAL_COLOURS ? PALETTE_RGB[c] : 0;
        int l = ((int)(q >> 16 & 255) * 3 + (int)(q >> 8 & 255) * 6 + (int)(q & 255)) / 10;      /* dark stays ink, light fades into the paper */
        ink_lut[c] = pal_near(0x4a + (0xe3 - 0x4a) * l / 255, 0x2f + (0xc0 - 0x2f) * l / 255, 0x22 + (0x86 - 0x22) * l / 255);
    }
    ink_paper = pal_near(0xf1, 0xce, 0x8b);
}
static void ink_sprite(const Sprite *s, int f, int mx, int bottom, int x0, int x1)   /* at half size, its left at mx, kept between x0 and x1 */
{
    static uint8_t buf[64 * 64];
    mset(buf, GFX_KEY, sizeof buf);
    gfx_sprite_into(buf, 64, 64, s, f, 0, 0, 0);
    int h = imin(64, s->h) / 2, w = imin(64, s->fw) / 2;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            uint8_t c = buf[j * 2 * 64 + i * 2];
            if (c == GFX_KEY) c = buf[(j * 2 + 1) * 64 + i * 2 + 1];
            if (c != GFX_KEY && mx + i >= x0 && mx + i < x1) gfx_rect(mx + i, bottom - h + j, 1, 1, ink_lut[c]);
        }
}
static void draw_tmap(int x, int y)
{
    const int w = TMAP_SPAN / 2 + 4, h = 68, gy = y + 50, k = (S.tmap - 1) % NTMAPS, left = TMAP[k].left, x0 = x + 2, x1 = x + w - 2;
    ink_init();
    gfx_rect(x, y, w, h, ink_paper);
    for (int i = 0; i < w; i++) {                       /* worn edges and a few stains */
        uint32_t r = hash32((uint32_t)i * 31u + (uint32_t)k);
        gfx_rect(x + i, y, 1, 1 + (int)(r % 3), r & 8 ? C_K : ink_mid); gfx_rect(x + i, y + h - 1 - (int)(r >> 8) % 2, 1, 2, r & 16 ? C_K : ink_mid);
        if (r % 5 == 0) gfx_rect(x + i, y + 4 + (int)(r >> 10 & 63) % (h - 8), 1 + (int)(r >> 20 & 1), 1, ink_mid);
    }
    for (int j = 0; j < h; j++) { uint32_t r = hash32((uint32_t)j * 77u + 5u); gfx_rect(x, y + j, 1 + (int)(r & 1), 1, ink_mid); gfx_rect(x + w - 1 - (int)(r >> 4 & 1), y + j, 2, 1, ink_mid); }
    for (int mx = x0; mx < x1; mx++) {                  /* the ground, or waves on the river and the far ice */
        int wx = left + (mx - x0) * 2;
        if ((wx >= RIVER_ICE0 && wx <= RIVER_ICE1) || (wx > FAR_X && wx < DARK_X + 110)) { gfx_rect(mx, gy + 2 + (mx / 2 & 1), 1, 1, ink_dark); if (mx % 9 < 5) gfx_rect(mx, gy + 7 + (mx & 1), 1, 1, ink_mid); }
        else gfx_rect(mx, gy, 1, 1, ink_dark);
    }
    if (left < BOG_OLD + 172 && left + TMAP_SPAN > BOG_OLD + 172) {        /* the bog's watchtower */
        int tx = x0 + (BOG_OLD + 172 - left) / 2;
        gfx_rect(tx - 8, gy - 30, 17, 1, ink_dark); gfx_rect(tx - 6, gy - 24, 13, 2, ink_dark);
        gfx_rect(tx - 6, gy - 30, 1, 7, ink_dark); gfx_rect(tx + 6, gy - 30, 1, 7, ink_dark);
        for (int j = 0; j < 22; j++) { gfx_rect(tx - 4 - j / 8, gy - 22 + j, 1, 1, ink_dark); gfx_rect(tx + 4 + j / 8, gy - 22 + j, 1, 1, ink_dark); if (j % 7 == 3) gfx_rect(tx - 4, gy - 22 + j, 9, 1, ink_mid); }
    }
    for (int i = 0; i < NPLOTS; i++) if (PLOT_X[i] - 8 >= left && PLOT_X[i] < left + TMAP_SPAN) ink_sprite(&SPR_a_potato, 3, x0 + (PLOT_X[i] - 8 - left) / 2, gy + 1, x0, x1);
    if (COMPOST_X + 27 >= left && COMPOST_X - 27 < left + TMAP_SPAN) ink_sprite(&SPR_a_compost, 0, x0 + (COMPOST_X - 27 - left) / 2, gy + 1, x0, x1);
    if (RNPC_X + 14 >= left && RNPC_X - 12 < left + TMAP_SPAN) ink_sprite(&SPR_a_river_npc, 0, x0 + (RNPC_X - 12 - left) / 2, gy + 1, x0, x1);
    for (int i = 0; i < NTREES_ALL; i++) {
        int tx = TREE_POS[i].x - 16, kd = TREE_POS[i].kind;
        if (tx + 32 <= left || tx >= left + TMAP_SPAN) continue;
        ink_sprite(kd == TR_SPRUCE ? &SPR_tree_spruce : kd == TR_PINE ? &SPR_tree_pine : kd == TR_MAPLE ? &SPR_tree_maple : &SPR_tree_birch, 0, x0 + (tx - left) / 2, gy + 1, x0, x1);
    }
    for (int i = 0; i < (int)(sizeof DARK_TREES / sizeof DARK_TREES[0]); i++) {   /* as draw_dark_forest has them */
        int tx = DARK_X + DARK_TREES[i] - 16;
        if (tx + 32 > left && tx < left + TMAP_SPAN) ink_sprite((i % 3) == 1 ? &SPR_tree_pine : &SPR_tree_spruce, 0, x0 + (tx - left) / 2, gy + 1, x0, x1);
    }
    int cx = x0 + (TMAP[k].x - left) / 2;               /* the X, in the ground */
    for (int d = -3; d <= 3; d++) { gfx_rect(cx + d, gy + 7 + d, 2, 1, C_R); gfx_rect(cx + d, gy + 7 - d, 2, 1, C_R); }
}
static void draw_map_icon(int cx, int cy)              /* in its place in the pack: old paper, its ends curled up, a dotted way to the X */
{
    ink_init();
    gfx_rect(cx - 10, cy - 4, 20, 9, ink_paper);
    gfx_rect(cx - 12, cy - 5, 2, 11, ink_mid); gfx_rect(cx + 10, cy - 5, 2, 11, ink_mid);
    gfx_rect(cx - 12, cy + 5, 2, 1, ink_dark); gfx_rect(cx + 10, cy + 5, 2, 1, ink_dark); gfx_rect(cx - 10, cy + 4, 20, 1, ink_mid);
    gfx_rect(cx - 8, cy - 2, 2, 1, ink_dark); gfx_rect(cx - 5, cy - 1, 2, 1, ink_dark); gfx_rect(cx - 2, cy + 1, 2, 1, ink_dark); gfx_rect(cx + 1, cy + 1, 1, 1, ink_dark);
    for (int k = 0; k < 5; k++) { gfx_rect(cx + 3 + k, cy - 2 + k, 1, 1, C_R); gfx_rect(cx + 7 - k, cy - 2 + k, 1, 1, C_R); }
}
static void draw_cellar(void)                          /* R.show_pack 2, cellar_open() */
{
    char buf[32];
    uint8_t k[NITEMS], n[NITEMS];
    int m = cellar_piles(k, n), sel = imin(R.pack_sel, m - 1), rows = (m + PACK_COLS - 1) / PACK_COLS, top = imax(0, sel / PACK_COLS - CELLAR_ROWS + 1);
    SB b;
    draw_box(6, 22, 308, 198, C_K, C_B1);
    gfx_text(14, 30, "CELLAR", C_Y);
    b = sb(buf, sizeof buf); si(&b, S.ncellar); ss(&b, "/"); si(&b, cellar_cap());
    gfx_text_right(138, 30, buf, S.ncellar >= cellar_cap() ? C_R : C_I);
    gfx_rect(144, 30, 1, 180, C_B1);
    for (int i = top * PACK_COLS; i < imin(m, (top + CELLAR_ROWS) * PACK_COLS); i++) {
        int cx = 14 + (i % PACK_COLS) * 42, cy = 42 + (i / PACK_COLS - top) * 21;
        ui_slot(cx, cy, 40, 20, i == sel);
        draw_fish_item(k[i], cx + 20, cy + 9);
        b = sb(buf, sizeof buf); si(&b, n[i]);
        gfx_text_small_c(cx + 38 - gfx_text_small_w(buf) / 2, cy + 13, buf, C_W, C_K);
    }
    if (top > 0) gfx_text_center(72, 30, "↑", C_Y);                          /* more above, more below */
    if (top + CELLAR_ROWS < rows) gfx_text_center(76, 209, "↓", C_Y);
    if (m) { Item it = cellar_item(cellar_at(k[sel])); draw_item_card(&it, 152, 306); }
}
#include "ui.inc"         /* the wooden interface, and the pack */

static void cost_text(SB *b, const Recipe *r)
{
    int any = 0;
    if (r->spruce) { si(b, r->spruce); ss(b, " SPRUCE"); any = 1; }
    if (r->pine) { if (any) ss(b, " "); si(b, r->pine); ss(b, " PINE"); any = 1; }
    if (r->birch) { if (any) ss(b, " "); si(b, r->birch); ss(b, " BIRCH"); any = 1; }
    if (r->maple) { if (any) ss(b, " "); si(b, r->maple); ss(b, " MAPLE"); any = 1; }
    if (r->bones) { if (any) ss(b, " "); si(b, r->bones); ss(b, " BONE"); }
}

static void draw_craft(void)
{
    char buf[40];
    SB b;
    static const char *const EFFECT[NUP] = {"", "+5 LOGS", "HOLD B", "+5 ARROWS", "FASTER WALK", "WATER", "+30 FISH", "+30 LOGS", "+3 PLACES", "+1 BOTTLE", "FELLS A WOLF", "SAVES ENERGY", "BITES SOONER", "", "FISHES BY ITSELF", "FISHES BY ITSELF", "", "FEEDS SPUDS AND WORMS",
                                              "FOR THE BEAR", "DRILLS 4.5X AS FAST", "+1 BOG IRON A LUMP", "LOGS LAST LONGER", "+5 LOGS"};   /* the rod's comes from tune.h */
    int forge = R.craft_open == 3, all = craft_rows(), rows = imin(CRAFT_ROWS, all), at = forge ? R.forge_sel : R.craft_sel;
    int top = imax(0, imin(at - CRAFT_ROWS / 2, all - rows));
    draw_box(6, 22, 308, 198, C_K, C_B1);
    b = sb(buf, sizeof buf); ss(&b, forge ? "SMITHING LV " : "WORKBENCH  CRAFT LV "); si(&b, lv(forge ? S.smith_xp : S.craft_xp));
    gfx_text(14, 30, buf, C_Y);
    ui_stores(14, 42);
    b = sb(buf, sizeof buf);
    if (forge) { ss(&b, "IRON "); si(&b, S.bars); if (S.silver) ss(&b, "  "); }
    if (S.silver) { ss(&b, "SILVER "); si(&b, S.silver); }
    gfx_text_right(306, 30, buf, C_W);
    if (all > rows) {                                         /* scroll bar: how far down the list you are */
        int h = CRAFT_ROWS * 27 - 1, hh = h * CRAFT_ROWS / all;
        gfx_rect(310, 54, 2, h, C_B1);
        gfx_rect(310, 54 + (h - hh) * top / (all - rows), 2, hh, C_L);
    }
    for (int n = top; n < top + rows; n++) {
        int u = craft_at(n), y = 54 + (n - top) * 27, sel = n == at;
        draw_box(12, y, 296, 26, sel ? C_B2 : C_K, sel ? C_Y : C_B2);
        b = sb(buf, sizeof buf); ss(&b, make_name(u)); ss(&b, " ");
        if (u == UP_ARROWS) si(&b, S.arrows);
        else if (u == UP_TIPS) si(&b, S.sil_arrows);
        else if (u == UP_SPOON) si(&b, spoon_total());
        else if (u == UP_CORD) si(&b, S.cord);
        else if (u == UP_MEAL) si(&b, S.bonemeal);
        else if (u == UP_HEADS) si(&b, S.iron_heads);
        else if (u == UP_CELLAR) { si(&b, S.ncellar); ss(&b, "/"); si(&b, cellar_cap()); }
        else if (u == UP_SHED) { si(&b, box_total()); ss(&b, "/"); si(&b, TUN.shed_cap + TUN.shed_step * S.shed_tier); }
        else if (u == UP_PACK) { si(&b, pack_grid()); ss(&b, "/"); si(&b, pack_size()); }
        if (u <= UP_BOW || u == UP_SLED2 || (u >= UP_BUCKET && u != UP_TIPS && u != UP_TENT && u != UP_SPOON && u < UP_CORD)) { if (u >= UP_CELLAR && u <= UP_PACK) ss(&b, " "); for (int t = 0; t < tier_max(u); t++) ss(&b, t < tier_of(u) ? "*" : "-"); }
        gfx_text(20, y + 4, buf, C_W);
        if (tier_of(u) >= tier_max(u)) {
            gfx_text_right(300, y + 4, u == UP_SKIS || u == UP_TENT || u == UP_CORD || u == UP_NET || u == UP_LONG || (u > UP_HEADS && u != UP_SLED2) ? "MADE" : "MAX", C_Y);
            gfx_text(20, y + 15, u == UP_BOW ? "MAPLE BOW: HOLD B, LET GO" : u == UP_SKIS ? "WORN ON SNOW AND ICE" : u == UP_BUCKET ? "MAPLE BUCKET: 12 SOUPS" : u == UP_TENT ? "FAR ICE. BRING LOGS FOR ITS STOVE" : u == UP_NET ? "↑ AT TWO LAKE HOLES CLOSE TOGETHER" : u == UP_LONG ? "↑ AT TWO HOLES CLOSE TOGETHER" : u == UP_SLED && S.tier[u] < NSLED ? "BIGGER ONES AT THE ANVIL" : u > UP_HEADS && u != UP_SLED2 ? EFFECT[u] : "FULLY UPGRADED", C_L);
            continue;
        }
        if (u == UP_ROD) { char eb[32]; SB e = sb(eb, sizeof eb); ss(&e, "JIG -"); si(&e, rod_und_pct(S.tier[u] + 1)); ss(&e, "% LINE -"); si(&e, rod_und_pct(S.tier[u] + 1)); ss(&e, "%"); gfx_text_right(300, y + 4, eb, C_Y); }
        else if (u == UP_AXE) { char eb[32]; SB e = sb(eb, sizeof eb); ss(&e, "SPEED +"); si(&e, TUN.axe_fast_pct); ss(&e, "% LOGS +"); si(&e, TUN.axe_log_pct); ss(&e, "%"); gfx_text_right(300, y + 4, eb, C_Y); }
        else if (u == UP_CORD) { char eb[24]; SB e = sb(eb, sizeof eb); ss(&e, "FIBRES "); si(&e, S.fibres); gfx_text_right(300, y + 4, eb, C_Y); }
        else gfx_text_right(300, y + 4, u == UP_BOW && S.tier[u] ? "FAR, TAKES BEAR" : u == UP_BUCKET && S.bucket ? (S.bucket > 1 ? "3X WATER" : "2X WATER") : roe_cost(u) ? "+25 FISH" : EFFECT[u], C_Y);
        if (!store_dug(u)) { gfx_text(20, y + 15, dig_first(u), C_R); continue; }
        const Recipe *r = recipe(u);
        b = sb(buf, sizeof buf); if (fish_need(u)) { ss(&b, "FISHING "); si(&b, fish_need(u)); ss(&b, ":"); } else if (wood_need(u) && (lv(S.wc_xp) < wood_need(u) || make_lv(u) >= r->lv)) { ss(&b, "WOODCUT "); si(&b, wood_need(u)); ss(&b, ":"); } else { ss(&b, "LV"); si(&b, r->lv); } ss(&b, " "); cost_text(&b, r);
        if ((silver_cost(u) || iron_cost(u)) && r->spruce + r->pine + r->birch + r->maple + r->bones) ss(&b, " ");
        if (silver_cost(u)) { si(&b, silver_cost(u)); ss(&b, " SILVER"); }
        if (iron_cost(u)) { si(&b, iron_cost(u)); ss(&b, " IRON"); if (u == UP_HEADS) { ss(&b, " FOR "); si(&b, TUN.heads_made); } }
        if (cord_cost(u)) { ss(&b, " "); si(&b, cord_cost(u)); ss(&b, " CORD"); }
        if (roe_cost(u)) { si(&b, roe_cost(u)); ss(&b, " ROE (YOU HAVE "); si(&b, S.roe); ss(&b, ")"); }
        if (u == UP_CORD) { si(&b, TUN.cord_fibres); ss(&b, " FIBRES"); }
        if (u == UP_SPOON) { int w = WOOD_ORDER[R.spoon_wood]; ss(&b, sel ? "< 1 " : "1 "); ss(&b, TREE[w].name); if (sel) ss(&b, " >"); ss(&b, " +"); si(&b, spoon_xp(w)); ss(&b, " XP"); }
        if (u == UP_TIPS) { ss(&b, " "); si(&b, TUN.silver_tips); ss(&b, " ARROWS"); }
        gfx_text(20, y + 15, buf, can_craft(u, 0) ? C_G1 : C_R);
    }
}

/* A spoon lure of a step of the ladder (LT_), big. have 0: a flat shape in dark, not carved yet. */
__attribute__((noinline)) static void draw_spoon(int t, int x, int y, int have, uint8_t dark)
{
    const Sprite *s = &SPR_a_lure;
    if (have) { gfx_sprite(s, t, x, y, 0); return; }
    uint8_t map[1][256];
    for (int c = 0; c < 256; c++) map[0][c] = ui_ink(dark);
    gfx_sprite_parts(s, 0, (const uint8_t (*)[256])map, t, x, y, 0, 1);
}
/* The lure rack, UP at the workbench: the bare ones on the upper board, the fancy ones on the lower, how many of each and what it gives. A yellow frame round the one in use;
 * the arrows pick one, and the line at the bottom is about it. */
__attribute__((noinline)) static void draw_rack(void)
{
    char buf[64];
    int best = lure_best(), sel = imin(R.rack_sel, NLT - 1), have = lure_have(sel);
    draw_box(6, 22, 308, 198, C_K, C_B1);
    SB b = sb(buf, sizeof buf); ss(&b, "LURES "); si(&b, spoon_kinds()); ss(&b, "/"); si(&b, NLT);
    gfx_text(14, 29, buf, C_Y);
    b = sb(buf, sizeof buf); ss(&b, "CARVED "); si(&b, spoon_total());
    gfx_text_right(306, 29, buf, C_I);
    for (int t = 0; t < NLT; t++) {
        int n = lure_have(t), cx = 50 + t % 4 * 73, y = 41 + t / 4 * 79;
        if (t % 4 == 0) gfx_rect(14, y, 292, 2, C_M);              /* the board they hang on */
        if (t == sel || t == best) draw_box(cx - 35, y + 3, 71, 74, t == sel ? C_B2 : C_K, t == best ? C_Y : C_W);      /* amber: in use */
        draw_spoon(t, cx - 12 - (n ? 9 : 0), y + 5, n, t == sel ? C_B1 : C_B2);
        b = sb(buf, sizeof buf); si(&b, n);
        if (n > 999) gfx_text_small(cx + 9, y + 26, buf, C_W); else if (n) gfx_text_right(cx + 33, y + 24, buf, C_W);
        b = sb(buf, sizeof buf); ss(&b, "-"); si(&b, lure_pct(t)); ss(&b, "%");
        gfx_text_center(cx, y + 54, t < NTR ? TREE[WOOD_ORDER[t]].name : PAINT_NAME[t - NTR], n ? C_W : t == sel ? C_L : C_B1);
        gfx_text_center(cx, y + 65, buf, t == best ? C_Y : n ? C_G1 : t == sel ? C_L : C_B1);
    }
    gfx_rect(14, 201, 292, 1, C_B1);
    b = sb(buf, sizeof buf); ss(&b, LURE_NAME[sel]);
    if (have) { if (sel == best) ss(&b, " IN USE"); else { ss(&b, ": "); si(&b, have); } ss(&b, ", "); si(&b, lure_pct(sel)); ss(&b, "% SOONER"); }
    else ss(&b, sel < NTR ? ": CARVE ITS WOOD" : sel == LT_SILVER ? ": LUCK, CARRY SILVER" : ": LUCK, BETTER WOOD HELPS");
    gfx_text(14, 206, buf, sel == best ? C_Y : have ? C_W : C_L);
}
/* The lure just carved, in the ground under him while he goes on with the next. */
__attribute__((noinline)) static void draw_spoon_card(void)
{
    if ((int32_t)(R.spoon_until - R.now) <= 0 || R.show_pack || R.craft_open || R.menu_open || !S.under) return;
    int t = imin(R.spoon_card, NLT - 1), x = 80, y = 163;
    char buf[24];
    draw_box(x, y, 160, 52, C_K, R.spoon_first ? C_Y : C_B1);
    draw_spoon(t, x + 6, y + 3, 1, 0);
    SB b = sb(buf, sizeof buf); ss(&b, LURE_NAME[t]);
    gfx_text(x + 36, y + 15, buf, C_W);
    b = sb(buf, sizeof buf); if (R.spoon_first) ss(&b, "NEW LURE!"); else { ss(&b, "YOU HAVE "); si(&b, lure_have(t)); }
    gfx_text(x + 36, y + 28, buf, R.spoon_first ? C_Y : C_L);
}

/* The buttons written inside a panel, in its middle */
static void panel_keys(int y, const char *t)
{
    ui_hint(SCREEN_W / 2 + gfx_text_w(t) / 2, y, t);
}
static void draw_shop(void)
{
    char buf[64];
    SB b;
    int sel = R.shop_sel == 0, have = task_have(), k = (int)(task_kind(S.task) - TASK);
    draw_box(6, 22, 308, 198, C_K, C_B1);
    gfx_text(14, 30, "NEIGHBOUR'S TASKS", C_Y);
    b = sb(buf, sizeof buf); ss(&b, "POINTS "); si(&b, S.points); gfx_text_right(306, 30, buf, C_W);
    draw_box(12, 42, 296, 44, sel ? C_B2 : C_K, sel ? C_Y : C_B2);
    b = sb(buf, sizeof buf); ss(&b, "BRING ME "); task_name(&b); gfx_text(20, 48, buf, C_W);
    b = sb(buf, sizeof buf); si(&b, task_pay()); ss(&b, " POINTS"); gfx_text_right(300, 48, buf, task_more() ? C_O : C_Y);
    gfx_text(20, 60, TASK_HOW[k], C_I);
    b = sb(buf, sizeof buf); ss(&b, "GIVEN "); si(&b, S.task_n - S.task_left); ss(&b, "/"); si(&b, S.task_n); ss(&b, ", RAW IN THE PACK "); si(&b, have);
    gfx_text(20, 72, buf, have ? C_G1 : C_L);
    for (int u = 0; u < NSROWS; u++) {
        int y = 93 + u * 14, on = u + 1 == R.shop_sel, p = shop_price(u);
        if (on) gfx_rect(12, y - 3, 296, 13, C_B2);
        b = sb(buf, sizeof buf);
        ss(&b, u < NLURES ? SHOP[u].name : u == SR_LINE ? "STRONG LINE" : u == SR_SILVER ? "1 SILVER" : "ANOTHER TASK");
        if (u == SR_LINE) { ss(&b, " "); si(&b, imin(LINE_MAX, S.line + 1)); ss(&b, "/"); si(&b, LINE_MAX); }
        gfx_text(20, y, buf, on ? C_Y : C_W);
        b = sb(buf, sizeof buf);
        if (p < 0) ss(&b, "YOURS"); else if (!p) ss(&b, "FREE TODAY"); else { si(&b, p); ss(&b, " POINTS"); }
        gfx_text_right(300, y, buf, p < 0 ? C_L : S.points >= p && (u != SR_SILVER || S.bed_fur) ? C_G1 : C_R);
    }
    gfx_rect(14, 192, 292, 1, C_B1);          /* a line on what the picked one does (Silver) */
    int u = R.shop_sel - 1;
    b = sb(buf, sizeof buf);
    if (u < 0) { if (task_more()) ss(&b, "THIS TASK PAYS TRIPLE!"); else { ss(&b, "TASKS TILL ONE PAYS TRIPLE: "); si(&b, TUN.task_bonus_every - 1 - S.task_run); } }
    else ss(&b, u < NLURES ? SHOP[u].effect : u == SR_LINE ? "FISH TEAR LOOSE AND GET AWAY LESS" : u == SR_SILVER ? (S.bed_fur ? "FOR ARROW TIPS, LURES, UPGRADES" : "ONLY AFTER YOUR FIRST WOLF") : "ONE SWAP A DAY IS FREE");
    gfx_text(20, 200, buf, u < 0 && task_more() ? C_O : C_Y);
}

/* The river neighbour's shop (Silver, Dec 22): gear for puskar. */
static void draw_rshop(void)
{
    char buf[40];
    SB b;
    draw_box(6, 22, 308, 190, C_K, C_B1);
    gfx_text(14, 30, "RIVER NEIGHBOUR", C_Y);
    b = sb(buf, sizeof buf); si(&b, S.puskar); ss(&b, " PUSKAR");
    gfx_text_right(300, 30, buf, C_W);
    gfx_text(14, 46, "GEAR FOR PUSKAR, FOR THE WINTER", C_L);
    for (int u = 0; u < NRGOODS; u++) {
        const RiverGood *g = &RSHOP[u];
        int y = 60 + u * 33, on = u == R.shop_sel, own = river_good(u);
        draw_box(12, y, 296, 31, on ? C_B2 : C_K, on ? C_Y : C_B2);
        gfx_text(20, y + 5, g->name, C_W);
        b = sb(buf, sizeof buf);
        if (own) ss(&b, "YOURS"); else { si(&b, g->puskar); ss(&b, " PUSKAR"); }
        gfx_text_right(300, y + 5, buf, own ? C_L : S.puskar >= g->puskar ? C_G1 : C_R);
        gfx_text(20, y + 18, g->effect, C_Y);
    }
    gfx_text(14, 197, "'EAT RIVER FISH RAW. THE ROE TOO!'", C_W);   /* his advice (Silver) */
}

/* The radio (Silver): the weather now and which fish bites well, the next change, and news. */
static int draw_wrapped(int x, int y, int cols, int rows, const char *t, int c)   /* returns its rows; c < 0 only counts them */
{
    const char *(*keep)(const char *) = gfx_tr;
    gfx_tr = 0;                                  /* already translated: don't look the pieces up again */
    char line[64];
    int r = 0;
    for (; r < rows && *t; r++) {
        int n = 0, chars = 0, cut = -1, cut_at = 0;
        const char *p = t;
        while (*p && chars < cols) {
            if (*p == ' ') { cut = n; cut_at = (int)(p - t); }
            int len = ((uint8_t)*p >= 0xC0) ? 2 : 1;
            for (int k = 0; k < len && *p; k++) line[n++] = *p++;
            chars++;
        }
        if (*p && *p != ' ' && cut > 0) { n = cut; p = t + cut_at; }
        line[n] = 0;
        if (c >= 0) gfx_text(x, y + r * 11, line, (uint8_t)c);
        while (*p == ' ') p++;
        t = p;
    }
    gfx_tr = keep;
    return r;
}
/* The radio's record page (Silver, Dec 20): every kind, this winter's biggest and the biggest
 * ever; yellow when this winter's is the record. */
static void fish_best(int f, int *cm, uint32_t *g);
/* The picked row's facts (Silver, Dec 22), under the lists: how long ago, in hours. */
static void ago(SB *b, int h)
{
    if (h < 1) { ss(b, "JUST NOW"); return; }
    if (h < 48) { si(b, h); ss(b, " H AGO"); }
    else { si(b, h / 24); ss(b, " D AGO"); }
}
#define REC_ROWS 15
static void draw_records(void)
{
    static const uint8_t K[REC_ROWS] = {F_PERCH, F_ROACH, F_RUFF, F_BREAM, F_IDE, F_WHITEFISH, F_PIKE, F_ZANDER, F_BURBOT, F_TROUT, F_GRAYLING, F_SALMON, F_EEL, F_ASP, F_WELS};
    char buf[64];
    gfx_text(14, 30, "RECORD FISH", C_Y);
    gfx_text_right(306, 30, "KALAMEES FM", C_L);
    gfx_rect(14, 41, 292, 1, C_B1);
    gfx_text(96, 45, "THIS WINTER", C_L);
    gfx_text_right(306, 45, "EVER", C_L);
    gfx_rect(14, 193, 292, 1, C_B1);
    for (int i = 0; i < REC_ROWS; i++) {
        int f = K[i], y = 56 + i * 9, cm = 0, sel = i == R.radio_sel; uint32_t g = 0;
        fish_best(f, &cm, &g);
        if (sel) gfx_rect(11, y - 1, 298, 9, C_B2);
        gfx_text(14, y, FISH_NAME[f], C_W);
        SB b = sb(buf, sizeof buf);
        if (g) { si(&b, cm); ss(&b, "CM "); weight(&b, (int)g); } else ss(&b, "-");
        gfx_text(96, y, buf, g && g >= *ever_g(f) ? C_Y : C_W);
        /* EVER (Silver): the weight of the biggest one anywhere, then who caught it (Dec 26); offline, your own */
        char nm[6] = {0}; int wcm = 0; uint32_t wg = 0;
        int w = plat_world_record(f, nm, &wcm, &wg);
        if (!w || wg < *ever_g(f)) { name_str(nm); wg = *ever_g(f); w = 2; wcm = 0; }   /* yours, until the server has it */
        b = sb(buf, sizeof buf);
        if (wg) weight_fine(&b, (int)wg); else ss(&b, "-");
        const char *(*keep)(const char *) = gfx_tr; gfx_tr = 0;
        gfx_text_right(260, y, buf, w == 2 && wg ? C_Y : C_I);
        if (wg) gfx_text(267, y, nm, w == 2 ? C_Y : C_I);
        gfx_tr = keep;
        if (!sel) continue;
        /* one line under the list, only what isn't in it (Silver, Dec 26): how long the biggest was and when; your own best when somebody else's is bigger */
        int32_t v[5];
        b = sb(buf, sizeof buf);
        if (wcm) { si(&b, wcm); ss(&b, "CM"); if (plat_top_info(3, f, v) && v[1] >= 0) { ss_raw(&b, ", "); ago(&b, v[1]); } }
        else if (w == 2 && wg) { si(&b, *ever_cm(f)); ss(&b, "CM"); }
        gfx_text(14, 198, buf, C_W);
        if (w == 2 || !*ever_g(f)) continue;
        b = sb(buf, sizeof buf); ss(&b, "YOURS "); weight_fine(&b, (int)*ever_g(f));
        gfx_text_right(306, 198, buf, C_Y);
    }
}
/* Which of the radio's pages is on: a dot for each at the top (Silver). */
static void radio_dots(void)
{
    for (int i = 0; i < RADIO_PAGES; i++) gfx_rect(168 + i * 8, 32, 4, 4, i == R.radio_rec ? C_Y : C_B1);
}
/* This week's biggest fish and the longest winters (Silver, Dec 20): everyone's best, UP/DOWN scrolls (Dec 22) and the picked row's
 * facts are under the list; your own place is in the corner. Still going = green, yours = yellow.
 * list 1 harsh winters, 2 bear speedrun, 4 werewolf speedrun, 6 respect, 5 this week's biggest fish, a player's heaviest of any kind
 * (Silver, Dec 26: instead of list 0, the winters not harsh all the way; 3 is the record fish in plat_top_info). */
#define WIN_ROWS 9
#define LIST_BEAR 2
#define LIST_WERE 4
#define LIST_WEEK 5
#define LIST_RESPECT 6                 /* undersized fish let go (Silver, Dec 26), in the minutes of plat_top_winter */
#define LIST_CORE 7                    /* longest hardcore winters (Silver, Dec 30) */
/* A row's winter: S.mode as it was sent (1: easy, until Dec 30), 3 a hardcore one. */
static const char *const WINTER_NAME[4] = {"NORMAL WINTER", "EASY WINTER", "HARSH WINTER", "HARDCORE WINTER"};
static int winters_n(int list, int *own)
{
    char nm[6]; int32_t min; int mode, fl, n = 0;
    *own = 0;
    for (int r; n < TOP_MAX && (r = plat_top_winter(list, n, nm, &min, &mode, &fl)); n++) if (fl & 2) *own = r;
    return n;
}
/* The list on the radio's page. The sixth page is the werewolf speedrun; until somebody is on it, the bear's stays there. */
static int radio_list(void)
{
    int own;
    return R.radio_rec == 2 ? LIST_WEEK : R.radio_rec == 3 ? 1 : R.radio_rec == 4 ? LIST_CORE : R.radio_rec == 6 ? LIST_RESPECT : winters_n(LIST_WERE, &own) ? LIST_WERE : LIST_BEAR;
}
/* What UP/DOWN moves through on the radio's page. */
static int radio_rows(void)
{
    int own;
    return R.radio_rec == 1 ? REC_ROWS : R.radio_rec ? winters_n(radio_list(), &own) : 0;
}
static void winter_info(int list, int i, int mode, int fl)
{
    char buf[64];
    int32_t v[5];
    int known = plat_top_info(list, i, v);
    SB b = sb(buf, sizeof buf);
    ss(&b, list == LIST_RESPECT ? "MOTHER NATURE SEES WHO IS KIND" : WINTER_NAME[list == LIST_CORE ? 3 : list == 1 && mode != 3 ? 2 : mode & 3]);   /* only a hint at how to earn it */
    int lived = list < LIST_BEAR || list == LIST_CORE;     /* a list of the longest winters */
    if (lived) { ss_raw(&b, ", "); ss(&b, (fl & 1) ? "STILL GOING" : "ENDED"); }
    gfx_text(14, 170, buf, (fl & 1) ? C_G1 : C_W);
    if (!known) return;                          /* the server's older lists have no more to tell */
    b = sb(buf, sizeof buf);
    if (list == LIST_RESPECT) { ss(&b, "LAST EARNED "); ago(&b, v[1]); }
    else if (!lived) { ss(&b, list == LIST_WERE ? "WEREWOLF KILLED " : "BEAR KILLED "); ago(&b, v[1]); }
    else { ss(&b, "BEGAN "); ago(&b, v[0]); ss_raw(&b, ", "); ss(&b, "SEEN "); ago(&b, v[1]); }
    gfx_text(14, 183, buf, C_L);
    if (S.tampered || v[2] < 0) return;
    b = sb(buf, sizeof buf); ss(&b, "BIGGEST FISH: "); ss(&b, FISH_NAME[fish_ok(v[2])]); ss_raw(&b, " ");
    si(&b, v[3]); ss(&b, "CM "); weight_fine(&b, v[4]);
    gfx_text(14, 196, buf, C_L);
}
/* A fish of the week: the kind and the weight in its row, who and when under the list. */
static void week_row(int i, int y, const char *nm, uint8_t c, int sel)
{
    char buf[64];
    int32_t v[5];
    if (!plat_top_info(LIST_WEEK, i, v) || v[2] < 0) return;
    gfx_text(112, y, FISH_NAME[fish_ok(v[2])], c);
    SB b = sb(buf, sizeof buf); weight_fine(&b, v[4]);
    gfx_text_right(298, y, buf, c);
    if (!sel) return;
    b = sb(buf, sizeof buf);
    ss(&b, "CAUGHT BY "); ss_raw(&b, nm); ss_raw(&b, ", "); si(&b, v[3]); ss(&b, "CM");
    if (v[1] >= 0) { ss_raw(&b, ", "); ago(&b, v[1]); }
    gfx_text(14, 170, buf, C_W);
    gfx_text(14, 183, "A NEW LIST STARTS EVERY MONDAY", C_L);
}
static void draw_winters(int list)
{
    static const char MODE_C[3] = {'N', 'E', 'H'};     /* the server keeps a speedrun in a hardcore winter as harsh */
    char buf[24], nm[6];
    gfx_text(14, 30, list == LIST_WERE ? "WEREWOLF SPEEDRUN" : list == LIST_BEAR ? "BEAR SPEEDRUN" : list == LIST_WEEK ? "BIGGEST THIS WEEK" : list == LIST_RESPECT ? "RESPECT" : list == LIST_CORE ? "LONGEST HARDCORE" : "LONGEST HARSH", C_Y);
    int own, n = winters_n(list, &own);
    SB h = sb(buf, sizeof buf); ss(&h, "YOU: "); si(&h, own);
    gfx_text_right(306, 30, own ? buf : "KALAMEES FM", own ? C_Y : C_L);
    gfx_rect(14, 41, 292, 1, C_B1);
    int sel = imin(R.radio_sel, n - 1), top = imax(0, imin(sel - WIN_ROWS / 2, n - WIN_ROWS));
    if (n > WIN_ROWS) {                          /* how far down the list you are */
        int hh = 116 * WIN_ROWS / n;
        gfx_rect(306, 47, 2, 116, C_B1);
        gfx_rect(306, 47 + (116 - hh) * top / (n - WIN_ROWS), 2, hh, C_L);
    }
    for (int i = top; i < imin(n, top + WIN_ROWS); i++) {
        int32_t min = 0; int mode = 0, fl = 0;
        mset(nm, 0, sizeof nm);
        int rank = plat_top_winter(list, i, nm, &min, &mode, &fl);
        if (!rank) break;
        int y = 49 + (i - top) * 13;
        if (i == sel) { gfx_rect(11, y - 2, 292, 12, C_B2); if (list != LIST_WEEK) winter_info(list, i, mode, fl); }
        uint8_t c = (fl & 2) ? C_Y : (fl & 1) ? C_G1 : C_W;
        const char *(*keep)(const char *) = gfx_tr; gfx_tr = 0;   /* names and E/N/H are never translated */
        SB b = sb(buf, sizeof buf); si(&b, rank); ss_raw(&b, ".");
        gfx_text_right(46, y, buf, c);
        gfx_text(56, y, nm, list == 1 && mode == 3 ? C_R : c);     /* a hardcore winter among the harsh ones */
        if (list == LIST_BEAR || list == LIST_WERE) { char m[2] = {MODE_C[mode % 3], 0}; gfx_text(290, y, m, c); }
        gfx_tr = keep;
        if (list == LIST_WEEK) { week_row(i, y, nm, c, i == sel); continue; }
        b = sb(buf, sizeof buf); if (list == LIST_RESPECT) si(&b, min); else dur(&b, min);
        gfx_text_right(list == 1 || list == LIST_CORE || list == LIST_RESPECT ? 298 : 274, y, buf, c);
    }
    if (n) gfx_rect(14, 165, 292, 1, C_B1);
    else gfx_text_center(160, 100, list == LIST_WEEK && winters_n(1, &own) ? "NO FISH YET THIS WEEK" : (list == LIST_RESPECT || list == LIST_CORE) && winters_n(1, &own) ? "NOBODY YET" : "NO SIGNAL. TRY LATER.", C_L);
    if (S.tampered) gfx_text_center(160, 196, "YOUR SAVE WAS CHANGED: OFF THE AIR", C_R);
}
static void draw_radio(void)
{
    char buf[160];
    SB b;
    int p = wx_period(gt()), per = imax(30, TUN.wx_period_min), h = wx_h(p);
    const Weather *w = &WEATHER[wx_kind(p)], *nw = &WEATHER[wx_kind(p + 1)];
    draw_box(6, 22, 308, 190, C_K, C_B1);
    radio_dots();
    if (R.radio_rec == 1) { draw_records(); return; }
    if (R.radio_rec) { draw_winters(radio_list()); return; }
    gfx_text(14, 30, "RADIO KALAMEES", C_Y);
    b = sb(buf, sizeof buf); ss(&b, "DAY "); si(&b, gt() / DAY + 1); ss(&b, " "); si2(&b, (gt() % DAY) / 60); ss(&b, ":"); si2(&b, gt() % 60);
    gfx_text_right(306, 30, buf, C_L);
    gfx_rect(14, 41, 292, 1, C_B1);
    gfx_text(14, 47, "WEATHER", C_L);
    b = sb(buf, sizeof buf); ss(&b, w->name); ss(&b, " "); si(&b, wx_temp(p)); ss(&b, "C");
    gfx_text(110, 47, buf, HARSH_C[h]);
    gfx_text(14, 61, "BITES WELL", C_L);
    gfx_text(110, 61, FISH_NAME[w->fish], C_G1);
    const Sprite *f = fish_little(w->fish);
    gfx_sprite(f, little_frame(f), 300 - f->fw, 58 - f->h / 2 + 4, 0);
    int next = (p + 1) * per;                 /* the forecast, in every winter (Silver, Dec 21: the harsh one too) */
    b = sb(buf, sizeof buf); ss(&b, "FROM "); si2(&b, (next % DAY) / 60); ss(&b, ":"); si2(&b, next % 60);
    gfx_text(14, 75, buf, C_L);
    b = sb(buf, sizeof buf);
    ss(&b, nw->name); ss(&b, ", "); ss(&b, FISH_NAME[nw->fish]);
    gfx_text(110, 75, buf, HARSH_C[wx_h(p + 1)]);
    /* Silver (Dec 20): what the weather does to you, and a warning before the harsh weather */
    gfx_text(14, 89, HARSH_NAME[h], HARSH_C[h]);
    b = sb(buf, sizeof buf); ss(&b, "WOOD "); si(&b, stove_pct()); ss(&b, "%  OUTSIDE "); si(&b, out_pct() * mode_pct() / 100); ss(&b, "%");
    gfx_text(110, 89, buf, C_W);
    int k = 1;
    while (k <= 24 && wx_h(p + k) < 3) k++;
    b = sb(buf, sizeof buf);
    if (h == 3) { ss(&b, "HARSH WEATHER NOW: STAY BY THE STOVE"); }
    else if (k <= 24) { ss(&b, "HARSH WEATHER IN "); si(&b, (k * per - gt() % per + 59) / 60); ss(&b, " H: GET LOGS IN"); }
    else ss(&b, "NO HARSH WEATHER IN SIGHT");
    gfx_text(14, 103, buf, h == 3 || k <= 3 ? C_R : C_I);
    {   /* the neighbour's task (Silver) */
        b = sb(buf, sizeof buf);
        if (S.task) { ss(&b, "NEIGHBOUR WANTS: "); task_name(&b); if (S.task_left < S.task_n) { ss(&b, ", LEFT: "); si(&b, S.task_left); } }
        else ss(&b, "THE NEIGHBOUR HAS FISHING TASKS");
        gfx_text(14, 117, buf, C_G1);
    }
    {   /* Silver (Dec 22, and the wels Dec 26): which of the two is in its river or comes next, and which after it; hours in a row are one stay */
        int a = p, e, now;
        while (a < p + 24 && !visitor(a)) a++;
        for (e = a; e < a + 12 && visitor(e) == visitor(a); ) e++;
        now = a == p;
        int t = (now ? e : a) * per, f0 = visitor(a);
        while (e < a + 24 && !visitor(e)) e++;
        int t1 = e * per;
        b = sb(buf, sizeof buf);
        ss(&b, now ? "" : "NEXT: "); ss(&b, FISH_NAME[f0]); ss(&b, now ? " UNTIL " : " "); si2(&b, t % DAY / 60); ss(&b, ":"); si2(&b, t % 60);
        ss(&b, ", THEN "); ss(&b, FISH_NAME[visitor(e)]); ss(&b, " "); si2(&b, t1 % DAY / 60); ss(&b, ":"); si2(&b, t1 % 60);
        gfx_text(14, 131, buf, now ? C_O : C_I);
    }
    gfx_rect(14, 144, 292, 1, C_B1);
    b = sb(buf, sizeof buf);
    int kind, n = news_text(&b, R.news_k, &kind);
    gfx_text(14, 151, kind == NK_NOTE ? "A MESSAGE IN A BOTTLE!" : kind == NK_TIP ? "TIP" : kind == NK_FACT ? "DID YOU KNOW?" : "NEWS", C_Y);
    char hd[16]; SB hb = sb(hd, sizeof hd); si(&hb, R.news_k % n + 1); ss(&hb, "/"); si(&hb, n);
    gfx_text_right(306, 151, hd, C_L);
    draw_wrapped(14, 165, 36, 4, buf, C_W);
}

static void draw_away(void)
{
    char buf[32];
    SB b;
    draw_box(28, 34, 264, 150, C_K, C_B1);
    gfx_text(40, 46, "WELCOME BACK", C_Y);
    b = sb(buf, sizeof buf); dur(&b, R.away_min); gfx_text_right(280, 46, buf, C_W);
    gfx_rect(40, 60, 240, 2, C_B1);
    b = sb(buf, sizeof buf); si(&b, R.a_food0 / FOOD_ONE); ss(&b, " > "); si(&b, R.a_food1 / FOOD_ONE); row(40, 280, 70, "FOOD", buf, C_W);
    b = sb(buf, sizeof buf); si(&b, R.a_hp0); ss(&b, " > "); si(&b, R.a_hp1); row(40, 280, 84, "HEARTS", buf, C_W);
    b = sb(buf, sizeof buf); si(&b, R.a_flags); row(40, 280, 98, "FLAGS UP", buf, C_Y);
    b = sb(buf, sizeof buf); si(&b, R.a_lost); row(40, 280, 112, "GOT AWAY", buf, C_R);
    b = sb(buf, sizeof buf);
    if (R.a_stove0 > 0) { si(&b, R.a_stove0 / 60); ss(&b, "H"); } else ss(&b, "OUT");
    ss(&b, " > ");
    if (R.a_stove1 > 0) { si(&b, R.a_stove1 / 60); ss(&b, "H"); } else ss(&b, "OUT");
    row(40, 280, 126, "STOVE", buf, C_W);
    b = sb(buf, sizeof buf); si(&b, R.a_spoiled);
    if (R.a_mice) { ss(&b, "  MICE ATE "); si(&b, R.a_mice); }       /* Silver: mice in the cellar while there's no cat */
    row(40, 280, 140, "WENT BAD", buf, C_W);
    b = sb(buf, sizeof buf); si(&b, R.a_ate); ss(&b, " MEALS "); si(&b, R.a_logs); ss(&b, " LOGS"); row(40, 280, 154, "USED", buf, C_W);
    if (R.a_smelted) { b = sb(buf, sizeof buf); si(&b, R.a_smelted); row(40, 280, 168, "SMELTED", buf, C_Y); }
    panel_keys(R.a_smelted ? 182 : 170, "A:OK");
}

static void text2x(int cx, int y, const char *s, uint8_t c)
{
    /* draw at 1x off-screen-free into a temp row then scale: simple per-glyph 2x */
    int x = cx - gfx_text_w(s);
    if (gfx_tr) s = gfx_tr(s);
    while (*s) {
        int ch = next_glyph(&s);
        const uint8_t *g = FONT8_DATA + (ch - 32) * 8;
        for (int r = 0; r < 8; r++)
            for (int bit = 0; bit < 8; bit++)
                if (g[r] & (0x80 >> bit)) gfx_rect(x + bit * 2, y + r * 2, 2, 2, c);
        x += 16;
    }
}

/* This winter's biggest of a kind (cm, g); 0 g = none yet. */
static void fish_best(int f, int *cm, uint32_t *g)
{
    switch (f) {
    case F_PERCH: *cm = S.best_perch_cm; *g = S.best_perch_g; break;
    case F_PIKE: *cm = S.best_pike_cm; *g = S.best_pike_g; break;
    case F_TROUT: *cm = S.best_trout_cm; *g = S.best_trout_g; break;
    case F_ROACH: *cm = S.best_roach_cm; *g = S.best_roach_g; break;
    case F_BURBOT: *cm = S.best_burbot_cm; *g = S.best_burbot_g; break;
    case F_RUFF: *cm = S.best_ruff_cm; *g = S.best_ruff_g; break;
    case F_BREAM: *cm = S.best_bream_cm; *g = S.best_bream_g; break;
    case F_ZANDER: *cm = S.best_zander_cm; *g = S.best_zander_g; break;
    case F_GRAYLING: *cm = S.best_grayling_cm; *g = S.best_grayling_g; break;
    case F_SALMON: *cm = S.best_salmon_cm; *g = S.best_salmon_g; break;
    case F_WHITEFISH: *cm = S.best_whitefish_cm; *g = S.best_whitefish_g; break;
    case F_IDE: case F_ASP: *cm = S.best_black_cm[f - F_IDE]; *g = S.best_black_g[f - F_IDE]; break;
    case F_EEL: case F_WELS: *cm = S.best_deep_cm[f - F_EEL]; *g = S.best_deep_g[f - F_EEL]; break;
    default: *cm = 0; *g = 0; break;
    }
}
static void fish_size(SB *b, int cm, uint32_t g)
{
    if (!g) { ss(b, "-"); return; }
    si(b, cm); ss(b, "CM "); weight(b, (int)g);
}
/* This winter's biggest fish; yellow with a star when it is the biggest ever. */
static void fish_row(int y, const char *label, int cm, uint32_t g, uint32_t rec_g)
{
    char buf[24];
    SB b = sb(buf, sizeof buf);
    int best = g && g >= rec_g;
    if (best) ss(&b, "*");
    fish_size(&b, cm, g);
    row(44, 276, y, label, buf, best ? C_Y : C_W);
}

static void draw_dead(void)
{
    char buf[48];
    SB b;
    gfx_unpack(&SPR_starved, g_fb);     /* a whole screen (see the _Static_assert at world_pix) */
    int life = S.t - S.born;
    draw_box(32, 30, 256, 182, C_K, C_R);
    int core = S.core_best && S.mode != 2;      /* a hardcore winter goes on as a normal one: its best is what counts here */
    text2x(160, 40, "YOU STARVED", C_R);
    int lake4 = S.caught_whitefish || S.caught_black[0], black = S.caught_deep[0] || S.caught_black[1] || S.caught_deep[1], more = lake4 + black;   /* a 4th row when there were whitefish or ide, one more for the black river's */
    int st = 10 - more, cy = more > 1 ? 90 : more ? 97 : 100;
    gfx_rect(44, 62, 232, 2, C_B1);
    b = sb(buf, sizeof buf); si(&b, life / DAY); ss(&b, life / DAY == 1 ? " DAY " : " DAYS "); si(&b, (life % DAY) / 60); ss(&b, "H");
    row(44, 276, more > 1 ? 68 : 72, "SURVIVED", buf, life >= S.record ? C_Y : C_W);
    b = sb(buf, sizeof buf); dur(&b, S.record); row(44, 276, more > 1 ? 79 : 86, "BEST WINTER", buf, C_Y);
    b = sb(buf, sizeof buf); si(&b, S.caught_perch); ss(&b, " PERCH "); si(&b, S.caught_pike); ss(&b, " PIKE ");
    si(&b, S.caught_trout); ss(&b, " TROUT"); row(44, 276, cy, "CAUGHT", buf, C_W);
    b = sb(buf, sizeof buf); si(&b, S.caught_roach); ss(&b, " ROACH "); si(&b, S.caught_burbot); ss(&b, " BURBOT ");
    si(&b, S.caught_grayling); ss(&b, " GRAYLING"); row(44, 276, cy + st, "", buf, C_W);
    b = sb(buf, sizeof buf); si(&b, S.caught_ruff); ss(&b, " RUFF "); si(&b, S.caught_bream); ss(&b, " BREAM ");
    si(&b, S.caught_zander); ss(&b, " ZANDER"); row(44, 276, cy + 2 * st, "", buf, C_W);
    if (lake4) { b = sb(buf, sizeof buf); if (S.caught_whitefish) { si(&b, S.caught_whitefish); ss(&b, " WHITEFISH "); } if (S.caught_black[0]) { si(&b, S.caught_black[0]); ss(&b, " IDE "); }
        row(44, 276, cy + 3 * st, "", buf, C_W); }
    if (black) { b = sb(buf, sizeof buf); if (S.caught_deep[0]) { si(&b, S.caught_deep[0]); ss(&b, " EEL "); } if (S.caught_black[1]) { si(&b, S.caught_black[1]); ss(&b, " ASP "); }
        if (S.caught_deep[1]) { si(&b, S.caught_deep[1]); ss(&b, " WELS"); }
        row(44, 276, cy + (3 + lake4) * st, "", buf, C_W); }
    fish_row(132, "BIG PERCH", S.best_perch_cm, S.best_perch_g, *ever_g(F_PERCH));
    fish_row(143, "BIG PIKE", S.best_pike_cm, S.best_pike_g, *ever_g(F_PIKE));
    if (S.caught_salmon) fish_row(154, "BIG SALMON", S.best_salmon_cm, S.best_salmon_g, S.ever_salmon_g);
    else fish_row(154, "BIG TROUT", S.best_trout_cm, S.best_trout_g, *ever_g(F_TROUT));
    {   /* your place in the longest harsh winters (Silver), or the hardcore ones; the radio shows them */
        char nm[6]; int32_t min; int mode, fl, rank = 0;
        for (int i = 0; i < TOP_MAX && !rank; i++) { int r = plat_top_winter(core ? LIST_CORE : 1, i, nm, &min, &mode, &fl); if (!r) break; if (fl & 2) rank = r; }
        b = sb(buf, sizeof buf); if (rank) { si(&b, rank); ss_raw(&b, "."); } else ss(&b, "-");
        row(44, 276, 166, core ? "PLACE, HARDCORE WINTERS" : "PLACE, HARSH WINTERS", buf, C_I);
    }
    if (core) { b = sb(buf, sizeof buf); dur(&b, S.core_best * 60); row(44, 276, 177, "HARDCORE BEST", buf, C_R); }
    else if (S.hard_record) { b = sb(buf, sizeof buf); dur(&b, S.hard_record); row(44, 276, 177, "HARSH WINTER BEST", buf, C_R); }
    panel_keys(192, second_ok() ? "A:SECOND CHANCE B:NEW WINTER" : "A:NEW WINTER");
}

/* The last screen of a hardcore winter: how long it was, what you carried and lost, and which winter goes on. */
static void draw_core_dead(void)
{
    char buf[24];
    SB b;
    gfx_unpack(&SPR_starved, g_fb);
    draw_box(10, 26, 300, 190, C_K, C_R);
    text2x(160, 35, R.core_who == CORE_WOLF ? "THE WOLF WON" : R.core_who == CORE_BEAR ? "THE BEAR WON" : R.core_who == CORE_WERE ? "WEREWOLF WON" : "YOU STARVED", C_R);
    gfx_rect(20, 56, 280, 2, C_B1);
    b = sb(buf, sizeof buf); dur(&b, S.core_best * 60); row(20, 300, 74, "HARDCORE BEST", buf, C_R);
    b = sb(buf, sizeof buf); dur(&b, S.t - S.born); row(20, 300, 63, "SURVIVED", buf, C_Y);
    gfx_text(20, 88, "YOU LOST:", C_Y);
    int n = 0;
    for (int i = 0; i < NLOST; i++) {
        if (!R.lost[i]) continue;
        b = sb(buf, sizeof buf); si(&b, R.lost[i]);
        row(n & 1 ? 165 : 20, n & 1 ? 300 : 155, 99 + n / 2 * 9, LOST_NAME[i], buf, C_W);
        n++;
    }
    if (!n) gfx_text(20, 99, "NOTHING", C_W);
    gfx_text_center(160, 187, "THE SAME WINTER GOES ON", C_I);
    panel_keys(200, "A:HARSH B:NORMAL");
}

/* The GAME button menu. Time keeps running behind it: the clock is the device's. */
static void draw_menu(void)
{
    char buf[32];
    SB b;
    static const char *const ITEM[NMI] = {"CONTINUE", "CHARACTER", "NEW WINTER", "LANGUAGE: ENGLISH", "NORMAL WINTER", "HOW TO PLAY", "BACKUP CODE", "NAME"};
    int mode = hardcore() ? 3 : S.mode & 3;
    static const char *const MODE_SAY[4] = {"THE WINTER AS IT IS", "", "3 HEARTS, COLDER", "3 HEARTS AND ONE LIFE"};
    uint8_t it[NMI];
    int n = menu_items(it), st = n > 6 ? 18 : n > 5 ? 20 : 24, top = 58 - (n - 2) * st / 2;
    draw_box(70, top, 180, 86 + n * st, C_K, C_B1);
    b = sb(buf, sizeof buf); ss(&b, "DAY "); si(&b, gt() / DAY + 1);
    gfx_text(80, top + 8, buf, C_Y);
    b = sb(buf, sizeof buf); ss(&b, "BEST "); dur(&b, imax(S.record, S.t - S.born));
    gfx_text_right(240, top + 8, buf, C_L);
    for (int i = 0; i < n; i++) {
        int y = top + 24 + i * st, sel = i == R.menu_sel, sure = it[i] == MI_NEW && R.menu_sure;
        draw_box(78, y, 164, st - 4, sel ? C_B2 : C_K, sel ? C_Y : C_B2);
        if (it[i] == MI_NAME) {
            char nm[6]; name_str(nm);
            b = sb(buf, sizeof buf); ss(&b, "NAME"); ss_raw(&b, ": "); ss_raw(&b, nm);
            const char *(*keep)(const char *) = gfx_tr; gfx_tr = 0;   /* a name is never translated */
            gfx_text_center(160, y + (st - 8) / 2 - 1, buf, C_W);
            gfx_tr = keep;
            continue;
        }
        gfx_text_center(160, y + (st - 8) / 2 - 1, sure ? "SURE? A:YES" : it[i] == MI_MODE ? WINTER_NAME[mode] : ITEM[it[i]], sure || (it[i] == MI_MODE && mode == 3) ? C_R : C_W);
    }
    int y = top + 30 + n * st;
    gfx_text_center(160, y, R.menu_sure ? "THIS WINTER ENDS" : it[R.menu_sel] == MI_MODE ? (R.core_held ? "HARDCORE ENDS HERE" : MODE_SAY[mode]) : "TIME KEEPS RUNNING",
                    it[R.menu_sel] == MI_MODE && !R.menu_sure ? C_Y : C_L);
    panel_keys(y + 12, "B:BACK");
}

/* Character menu: a big angler on the left, a row per choice on the right. */
static void draw_char(void)
{
    uint8_t rows[NPARTS + 7];
    int n = char_rows(rows);
    draw_box(22, 30, 276, 176, C_K, C_B1);
    gfx_text(34, 40, "CHARACTER", C_Y);
    draw_box(32, 56, 104, 126, C_I, C_B2);
    const Sprite *a = rows[R.char_sel % n] == CR_AXE ? &SPR_a_chop : &SPR_a_idle;   /* the hatchet's row shows it at work */
    draw_angler(a, anim_frame(a, 0), 84 - a->fw, 172 - (a->ay + 1) * 2, 0, 2);
    int step = n > 9 ? 14 : n > 8 ? 16 : n > 7 ? 18 : n > 5 ? 20 : 26;   /* the name and code rows (and the bear and wolf) make it 6-9 rows */
    for (int k = 0; k < n; k++) {
        int p = rows[k], y0 = 56 + k * step, y = y0 - (26 - step) / 2, sel = k == R.char_sel;
        draw_box(146, y0, 142, step - 4, sel ? C_B2 : C_K, sel ? C_Y : C_B2);
        if (p == CR_DONE) { gfx_text_center(217, y + 7, "DONE", C_W); continue; }
        if (p == CR_NAME) {
            char nm[6]; name_str(nm);
            gfx_text(154, y + 7, "NAME", C_L);
            const char *(*keep)(const char *) = gfx_tr; gfx_tr = 0;   /* a name is never translated */
            gfx_text_right(280, y + 7, nm, C_W);
            gfx_tr = keep;
            continue;
        }
        if (p == CR_CODE) {   /* write it down: it brings this winter back if the phone loses it */
            char c[7] = {0};
            if (!plat_backup_code(c)) c[0] = '-', c[1] = 0;   /* not on the server yet */
            gfx_text(154, y + 7, "BACKUP", C_L);
            const char *(*keep)(const char *) = gfx_tr; gfx_tr = 0;
            gfx_text_right(280, y + 7, c, C_Y);
            gfx_tr = keep;
            continue;
        }
        if (p == CR_AXE) {
            gfx_text(154, y + 7, "AXE", C_L);
            if (sel) { gfx_text(206, y + 7, "<", C_Y); gfx_text(274, y + 7, ">", C_Y); }
            gfx_text_right(sel ? 272 : 280, y + 7, S.hatchet == 2 ? "GOLD" : "PLAIN", C_W);
            continue;
        }
        if (sel) { gfx_text(196, y + 7, "<", C_Y); gfx_text(274, y + 7, ">", C_Y); }
        if (p == CR_WOLF) {
            gfx_text(154, y + 7, "WOLF", C_L);
            gfx_text_right(sel ? 272 : 280, y + 7, S.wolf_head == 2 ? "ON" : "OFF", C_W);
            continue;
        }
        if (p == CR_SUIT) {
            gfx_text(154, y + 7, "BEAR", C_L);
            gfx_text_right(sel ? 272 : 280, y + 7, S.bear_suit == 2 ? "ON" : "OFF", C_W);
            continue;
        }
        if (p == CR_BODY) {
            gfx_text(154, y + 7, "BODY", C_L);
            gfx_text_right(sel ? 272 : 280, y + 7, woman() ? "WOMAN" : "MAN", C_W);
            continue;
        }
        int i = look_col(p);
        gfx_text(154, y + 7, PART_NAME[p], C_L);
        const Colour *col = i >= 0 ? &PART_COL[p][i] : 0;
        if (col) {
            gfx_rect(206, y + 6, 9, 9, C_K);
            UNWOOD(gfx_rect(207, y + 7, 7, 7, col->c[0]));
        }
        gfx_text_right(sel ? 272 : 280, y + 7, col ? col->name : "OWN", C_W);
    }
    if (n <= 6) gfx_text_center(160, 192, "TIME KEEPS RUNNING", C_L);   /* more rows reach down over it */
}

/* The pictures of the intro pages: sprites standing on the row g of the picture's box. */
static void intro_spr(const Sprite *a, int x, int g, int flip, int scale)
{
    if (!a->frames) return;
    int len = a->frames * (a->ms ? a->ms : 100), f = (int)(R.now % (uint32_t)len) / (a->ms ? a->ms : 100);   /* the one-shot strips go round too */
    const Sprite *q = a;
    x -= (flip ? a->fw - 1 - a->ax : a->ax) * scale; g -= (a->ay + 1) * scale - 1;
    if (parts_of(&q)) draw_angler(a, f, x, g, flip, scale);
    else gfx_sprite_parts(a, 0, 0, f, x, g, flip, scale);
}
static void intro_scene(int p)
{
    const int x0 = 20, x1 = 300, top = 126, bot = 204, g = 194;
    const int inside = p == 3 || p == 6, run = p == 4 || p == 5;
    draw_box(x0, top, x1 - x0, bot - top, C_K, C_B1);
    gfx_rect(x0 + 2, top + 2, x1 - x0 - 4, bot - top - 4, inside ? C_M : C_B2);
    gfx_rect(x0 + 2, g + 1, x1 - x0 - 4, bot - g - 3, inside ? pal_find(0x7a4a2a) : C_W);
    if (inside) {   /* at home: a log wall and the fire in its stone hearth */
        for (int y = top + 14; y < g; y += 14) gfx_rect(x0 + 2, y, x1 - x0 - 4, 1, C_K);
        gfx_rect(36, g - 37, 52, 38, pal_find(0x67666a)); gfx_rect(40, g - 29, 44, 30, C_K);
        gfx_sprite_parts(&SPR_a_fire, 0, 0, anim_frame(&SPR_a_fire, 0), 42, g - 23, 0, 2);
    } else
        for (int i = 0; i < 24; i++) {   /* snow; it and the tracks slide by when somebody runs */
            int w = x1 - x0 - 8, x = (i * 67 + (run ? w - (int)(R.now / 12 % (uint32_t)w) : 0)) % w;
            int y = (i * 29 + (int)(R.now / (40 + (uint32_t)i % 3 * 12) % 60)) % 60;
            gfx_rect(x0 + 4 + x, top + 4 + y, 1, 1, C_W);
            if (i < 8) gfx_rect(x0 + 4 + x, g + 3 + i % 3, 3, 1, C_L);
        }
    switch (p) {
    case 0:
        intro_spr(&SPR_a_idle, 130, g, 0, 2);
        intro_spr(&SPR_a_cat_sit, 200, g, 1, 2);
        break;
    case 1:
        gfx_sprite(&SPR_tree_spruce, 0, 158, g - 63, 0);
        gfx_sprite(&SPR_stump, 0, 226, g - 7, 0);
        intro_spr(&SPR_a_chop, 142, g, 0, 1);
        gfx_sprite(&SPR_sled_l, 0, 90, g - 7, 0);
        break;
    case 2:
        intro_spr(&SPR_a_jig, 100, g, 0, 1);
        gfx_sprite((R.now / 2000) % 2 ? &SPR_tipup_up : &SPR_tipup_down, 0, 180, g - 22, 0);
        fish_flop(F_PIKE, 40, 250 + cam, g, 0, (int)(R.now % 1800u));
        break;
    case 3:
        intro_spr(&SPR_a_eat, 150, g, 0, 2);
        intro_spr(&SPR_a_cat_sit, 230, g, 1, 2);
        break;
    case 4:
        intro_spr(&SPR_a_bear_run, 110, g, 0, 1);
        intro_spr(&SPR_a_run, 215, g, 0, 1);
        break;
    case 5:
        intro_spr(&SPR_a_run, 160, g, 0, 2);
        break;
    default:
        intro_spr(&SPR_a_sleep, 120, g, 0, 2);
        intro_spr(&SPR_a_cat_sleep, 230, g, 0, 2);
    }
}
static void draw_intro(void)
{
    int p = imin(R.intro, NINTRO) - 1;
    draw_box(12, 20, 296, 203, C_K, C_B1);
    gfx_text_center(160, 30, INTRO[p][0], C_Y);
    for (int i = 1; i < 6 && INTRO[p][i]; i++) {   /* {A}: a button, drawn [A] in yellow (Silver) */
        const char *t = tr(INTRO[p][i]);
        const char *(*keep)(const char *) = gfx_tr; gfx_tr = 0;
        char seg[48]; int x = 24, n = 0, btn = 0;
        for (const char *c = t;; c++) {
            if (*c == '{' || *c == '}' || !*c || n >= 46) {
                if (*c == '}') seg[n++] = ']';
                seg[n] = 0;
                if (btn) { seg[n - 1] = 0; ui_cap(x + 6, 34 + i * 14, seg + 1); seg[n - 1] = ']'; }
                else gfx_text(x, 34 + i * 14, seg, C_W);
                x += gfx_text_w(seg);
                if (!*c) break;
                n = 0; btn = *c == '{';
                if (btn) seg[n++] = '[';
                continue;
            }
            seg[n++] = *c;
        }
        gfx_tr = keep;
    }
    char buf[8]; SB b = sb(buf, sizeof buf); si(&b, p + 1); ss(&b, "/"); si(&b, NINTRO);
    gfx_text_right(298, 30, buf, C_L);
    UNWOOD(intro_scene(p));
    panel_keys(210, p + 1 < NINTRO ? "A:NEXT B:SKIP" : "A:PLAY");
}

/* The room info: a box over the snow, so the room itself stays in sight. */
static void draw_info(void)
{
    const char *const *t = ROOM_TEXT[R.info - 1];
    int undug;
    info_at(px(), &undug);
    draw_box(20, 24, 280, 66, C_K, C_B1);
    gfx_text(30, 32, t[0], C_Y);
    if (undug) gfx_text_right(290, 32, "NOT DUG YET", C_R);
    for (int i = 1; i < 4; i++) gfx_text(30, 34 + i * 13, t[i], C_W);
}

/* What was in the bottle: a message or a tip, the box as high as it needs, or a treasure map */
static void draw_bottle_pop(void)
{
    const char *t = tr(post(R.note % NPOST));
    const int map = R.nest_pop == NP_BOTTLE_MAP, rows = map ? 2 : draw_wrapped(0, 0, 30, 8, t, -1);
    const int x = 20, w = 280, h = 34 + 11 * rows, y = 126 - h / 2, cx = x + 32 + (w - 32 - 6) / 2;
    draw_box(x, y, w, h, C_K, C_Y);
    gfx_sprite_parts(&SPR_a_bottle, 0, 0, 0, x + 12, y + (h - 2 * SPR_a_bottle.h) / 2, 0, 2);   /* twice its size */
    gfx_text_center(cx, y + 8, "A MESSAGE IN A BOTTLE!", C_Y);
    if (map) { gfx_text_center(cx, y + 24, "YOU FOUND:", C_L); gfx_text_center(cx, y + 38, "TREASURE MAP", C_W); return; }
    draw_wrapped(x + 34, y + 25, 30, 8, t, C_W);
}
/* What was in the bird's nest (Silver, Dec 24: a popup) */
static void draw_fang_pop(void)      /* what the werewolf left (Dec 25) */
{
    const int x = 36, y = 98, w = 248, h = 48, cx = x + 40 + (w - 40 - 6) / 2;
    draw_box(x, y, w, h, C_K, C_Y);
    gfx_sprite_parts(&SPR_i_fang, 0, 0, 0, x + 10, y + (h - 3 * SPR_i_fang.h) / 2, 0, 3);
    gfx_text_center(cx, y + 13, "A WEREWOLF'S FANG!", C_Y);
    gfx_text_center(cx, y + 28, "SOMEONE MAY WANT IT", C_W);
}
static void draw_crystal_pop(void)   /* the winter's first werewolf's other gift (Silver, Dec 26) */
{
    const int x = 30, y = 98, w = 260, h = 48, cx = x + 42 + (w - 42 - 6) / 2;
    draw_box(x, y, w, h, C_K, C_Y);
    gfx_sprite_parts(&SPR_i_crystal, 0, 0, 0, x + 10, y + (h - 3 * SPR_i_crystal.h) / 2, 0, 3);
    gfx_text_center(cx, y + 9, "A GLOWING CRYSTAL!", C_Y);
    gfx_text_center(cx, y + 22, "IT IS YOUR HEADLAMP NOW,", C_W);
    gfx_text_center(cx, y + 33, "FOR THE DARKEST FOREST", C_W);
}
static void draw_nest_pop(void)
{
    if (R.nest_pop == NP_CRYSTAL) { draw_crystal_pop(); return; }
    if (R.nest_pop == NP_FANG) { draw_fang_pop(); return; }
    if (R.nest_pop >= NP_NOTE) { draw_bottle_pop(); return; }
    const int x = 40, y = 98, w = 240, h = 56, cx = x + 46 + (w - 46 - 6) / 2;   /* in the ground, under you: you see the chopping go on */
    char buf[32];
    SB b = sb(buf, sizeof buf);
    draw_box(x, y, w, h, C_K, C_Y);
    gfx_sprite_parts(&SPR_a_nest, 0, 0, 0, x + 12, y + (h - 2 * SPR_a_nest.h) / 2, 0, 2);   /* twice its size */
    gfx_text_center(cx, y + 8, "YOU GOT A BIRD'S NEST!", C_Y);
    if (R.nest_pop == NP_EMPTY) { gfx_text_center(cx, y + 30, "THE NEST IS EMPTY", C_L); return; }
    gfx_text_center(cx, y + 22, "YOU FOUND:", C_L);
    if (R.nest_pop == NP_MAP) { gfx_text_center(cx, y + 36, "TREASURE MAP", C_W); return; }
    si(&b, R.nest_pop == NP_SILVER ? 1 : R.nest_pop == NP_BONES ? TUN.nest_bones : R.nest_pop == NP_FIBRES ? TUN.nest_fibres : TUN.nest_worms);
    ss(&b, R.nest_pop == NP_SILVER ? " SILVER" : R.nest_pop == NP_BONES ? " BONES" : R.nest_pop == NP_FIBRES ? " FIBRES" : " WORMS");
    gfx_text_center(cx, y + 36, buf, C_W);
}
static void draw_code_pop(void)
{
    char c[7] = {0};
    int have = plat_backup_code(c);
    draw_box(30, 40, 260, 150, C_K, C_B1);
    gfx_text_center(160, 52, "YOUR BACKUP CODE", C_Y);
    const char *(*keep)(const char *) = gfx_tr; gfx_tr = 0;
    for (int i = 0; have && i < 6; i++) {
        char ch[2] = {c[i], 0};
        int x = 160 - 6 * 26 / 2 + i * 26 + 2;
        draw_box(x, 66, 22, 24, C_K, C_Y);
        gfx_text(x + 7, 74, ch, C_Y);
    }
    gfx_tr = keep;
    if (!have) gfx_text_center(160, 74, "NONE YET. IT NEEDS THE NETWORK.", C_R);
    else gfx_text_center(160, 102, "WRITE IT DOWN!", C_W);
    gfx_text_center(160, 116, "IF THE PHONE LOSES THE GAME,", C_L);
    gfx_text_center(160, 128, "OPEN THIS FROM THE GAME MENU,", C_L);
    gfx_text_center(160, 140, "PRESS GAME AND TYPE THE CODE.", C_L);
    gfx_text_center(160, 156, "ALSO IN THE CHANGING ROOM.", C_L);
    gfx_text_center(160, 174, "GAME: RESTORE A WINTER", C_Y);
}

/* The name picker (Silver): five letter boxes, the one being changed in yellow with arrows. */
static void draw_name(void)
{
    draw_box(50, 60, 220, R.code_mode ? 126 : 110, C_K, C_B1);
    int len = R.code_mode ? 6 : 5, st = R.code_mode ? plat_restore_status() : 0;
    gfx_text_center(160, 72, R.code_mode ? "RESTORE A WINTER" : "YOUR NAME", C_Y);
    gfx_text_center(160, 86, R.code_mode ? "TYPE ITS BACKUP CODE" : "FOR THE RADIO RECORDS", C_L);
    const char *(*keep)(const char *) = gfx_tr; gfx_tr = 0;
    for (int i = 0; i < len; i++) {
        int x = 160 - len * 26 / 2 + i * 26 + 2, sel = i == R.name_pos;
        char c[2] = {R.name_ed[i], 0};
        draw_box(x, 106, 22, 24, sel ? C_B2 : C_K, sel ? C_Y : C_B2);
        gfx_text(x + 7, 114, c[0] == ' ' ? "_" : c, sel ? C_Y : C_W);
        if (sel && (R.now / 400) % 2) { gfx_text(x + 7, 97, "↑", C_Y); gfx_text(x + 7, 132, "↓", C_Y); }
    }
    gfx_tr = keep;
    if (st == 1) gfx_text_center(160, 152, "LOOKING...", C_Y);
    else if (st == 2) gfx_text_center(160, 152, "NO WINTER WITH THAT CODE", C_R);
    else panel_keys(152, R.name_pos < len - 1 ? "A:NEXT B:BACK" : "A:DONE B:BACK");
    if (R.code_mode) gfx_text_center(160, 168, "THIS WINTER IS KEPT TOO", C_L);
}

static const char *bunker_name(int x)
{
    int sp = spot(x);
    if (sp == SP_DIG) return S.dig_until ? "DIGGING..." : "THE DIG FACE";
    if (sp == SP_RDIG) return S.radio == 2 ? "DIGGING..." : "THE DIG FACE";
    if (sp == SP_RADIO || (S.radio == 1 && x >= RADIO_X - 5)) return "RADIO ROOM";
    return sp >= SP_SHOP ? ROOM[sp - SP_SHOP].name : "BUNKER";
}

static const char *tank_hint(void)
{
    int does = tank_does(), out = tank_count(2) > 0;
    return does == TA_IN || does == TA_BACK ? "A:LET IN" : does == TA_FEED ? (out ? "A:FEED ↓:TAKE OUT" : "A:FEED WORMS") : out ? "A:LOOK ↓:TAKE OUT" : "A:LOOK";
}
static const char *hint(void)
{
    if (R.core_pop) return "A:HARSH B:NORMAL";
    if (S.dead) return second_ok() ? "A:SECOND CHANCE B:NEW WINTER" : "A:NEW WINTER";
    if (R.code_pop) return "A:OK";
    if (R.name_open) return "↑↓:LETTER <>:MOVE";
    if (R.menu_open) return "A:PICK B:BACK";
    if (R.intro) return "<>:PAGE";
    if (R.char_open) return "<>:COLOUR B:BACK";
    if (R.craft_open == 2) return "↑↓<>:PICK B:BACK";
    if (R.craft_open) return R.craft_open == 1 && CRAFT_ORDER[R.craft_sel] == UP_SPOON ? "<>:WOOD A:CARVE B:BACK" : "↑↓:PICK A:MAKE B:BACK";
    if (R.shop_open) return R.shop_open == 1 && !R.shop_sel ? "A:GIVE FISH B:BACK" : R.shop_open == 1 && R.shop_sel == SR_SWAP + 1 ? "A:SWAP B:BACK" : "A:BUY B:BACK";
    if (R.radio_open) return R.radio_rec ? "↑↓:PICK <>:PAGE B:CLOSE" : "<>:PAGE A:NEXT B:CLOSE";
    if (R.show_pack == 2) return "A:TAKE B:BACK";
    if (R.show_pack && !R.pack_card) return R.pack_tab ? "<>:PAGE B:BACK" : "<>:PAGE ↓:PICK B:BACK";
    if (R.show_pack) return sel_bottle() || (sel_tea() && S.thermos == 1) ? "A:DRINK B:BACK" : R.pack_sel < S.npack && (wbed_fish() || heap_fish()) ? "A:TO WORMS B:BACK" : sel_roe() || (R.pack_sel < S.npack && food_value(S.pack[R.pack_sel].k, 0)) ? "A:EAT B:BACK" : "B:BACK";
    if (R.away) return "A:OK";
    if (R.info) return "B:CLOSE";
    if (R.nest_pop == NP_NOTE) return "B:CLOSE";   /* A too, once you had time to read: you may be tapping it to jig */
    if (R.nest_pop) return R.nest_pop == NP_MAP || R.nest_pop == NP_BOTTLE_MAP ? "TIME:LOOK A:OK" : "A:OK";
    if (S.asleep) return "ANY KEY:WAKE";
    if (R.act == ACT_SHOOT && R.phase == 0) return "LET GO:SHOOT";
    if (keep_ask()) return R.land_jig && !R.jig_quit ? "A:KEEP FISHING B:RELEASE" : "A:KEEP B:RELEASE";
    if (R.act == ACT_MINE) return "A:FASTER B:STOP";
    if (R.act == ACT_COOK && !R.cook_stop && raw_count() > 1) return "B:STOP";
    if (stove_more()) return "B:STOP";
    if (act_stoppable()) return "B:STOP";
    if (busy()) return "...";
    if (R.jig_x) return R.jig_bite == 2 && pull_high() ? "LET GO!" : R.jig_bite == 1 && R.a_held ? "PRESS A AGAIN" : R.jig_bite ? "HOLD A OR ↑" : "↑↓ A:FAST B:STOP";
    if (R.bait_open) return "←→:BAIT ↑:SET B:NO";
    int z = zone(), x = px();
    if (z == Z_CAVE) return iabs(x - CAVE_X) <= 8 ? "↑:CLIMB OUT" : at_ore(x) && ore_left() && !R.bear_mad && !R.were_mad && !bear_asleep() ? "A:MINE" : at_lair(x) && bear_asleep() ? (R.bear_wake ? "" : spare_fish() >= 0 ? "A:LAY A FISH" : "BRING FISH") : at_lair(x) && burrow_open() ? (salmon_at() >= 0 && S.sil_arrows >= TUN.were_arrows ? "A:LAY SALMON" : "A BURROW...") : S.tier[UP_BOW] && S.arrows ? "B:SHOOT" : "";
    if (z == Z_WOODS && iabs(x - CAVE_X) <= 10 && !game_ahead()) return "↓:CAVE";
    if (z == Z_WOODS) {
        if (nest_at(x) >= 0 && S.npack >= pack_cap()) {
            int t = tree_at(x);
            return R.chop >= 0 || R.chop_to ? "NEST: PACK FULL B:STOP" : t >= 0 && tree(t)->left > 0 ? "NEST: PACK FULL A:CHOP" : "NEST: PACK FULL";
        }
        if (nest_at(x) >= 0) return R.chop >= 0 || R.chop_to ? "A:NEST B:STOP" : "A:NEST";
        if (R.chop >= 0) return "A:FAST B:STOP";
        if (R.chop_to) return "B:STOP";
        if (near_cat(x)) return "A:GIVE FISH";
        if (near_rshop(x)) return "A:RIVER SHOP";
        int pi = plot_at(x);
        if (pi >= 0) { int st = plot_stage(pi); return st == 4 ? "A:DIG UP" : "GROWING"; }
        if (at_compost(x)) return worms_left() ? "A:DIG WORMS" : compost_empty() ? S.bonemeal ? "A:FEED MEAL ↑:FISH" : "A:FEED BONES ↑:FISH" : "↑:FISH";
        if (at_willow(x) && !game_ahead()) return S.willow_wait ? "" : "A:STRIP BARK";
        if (iron_at(x) >= 0 && !S.iron_wait[iron_at(x)] && !game_ahead()) return "A:DIG IRON";
        if (R.chop < 0 && game_ahead()) return tree_at(x) >= 0 ? "A:CHOP B:SHOOT" : "B:SHOOT";
        return tree_at(x) >= 0 ? "A:CHOP" : S.tmap ? "A:DIG" : S.tier[UP_BOW] && S.arrows ? "B:SHOOT" : "";
    }
    if (z == Z_LOW) return lroom_dig_at(x) >= 0 ? "A:DIG" : iabs(x - HATCH_X) <= 8 ? "↑:CLIMB" : at_tank(x) ? tank_hint() : at_altar(x) ? "A:OFFER BONES" :
                           at_sauna(x) ? (smoke_can_take() ? "A:TAKE ↓:SAUNA" : smoke_can_hang() ? "A:SMOKE ↓:SAUNA" : "↓:SAUNA") :
                           at_wbed(x) ? (S.wbed ? "A:TAKE WORMS ↑:FISH" : S.bonemeal ? "A:FEED MEAL ↑:FISH" : "A:FEED BONES ↑:FISH") : at_anvil(x) ? "A:FORGE" : at_smith(x) ? (S.got_iron || S.got_sil ? "A:TAKE" : smelt_can() || !smelt_on() ? "A:SMELT" : "SMELTING") : at_bed(x) ? "A:SLEEP" : "";
    if (gear_at(x)) {
        int g = gear_at(x), end = hole_at(x) >= 0;
        return gear_fish(g) ? "A:LIFT" : g == F_LONG && hooks_free() ? (end ? "A:BAIT ↑:TAKE OUT" : "A:BAIT") : end ? "NO FISH YET ↑:TAKE OUT" : "NO FISH YET";
    }
    if (z == Z_HOME) return iabs(x - HATCH_X) <= 8 ? "↓:ENTER" : S.tier[UP_BOW] && S.arrows ? "B:SHOOT" : "";
    if (z == Z_BUNKER) {
        switch (spot(x)) {
        case SP_LADDER: return "↑↓:CLIMB";
        case SP_STOVE:
            if (dry_can_take()) return can_soup() ? "A:SOUP ↑:TAKE ↓:LOG" : "A:COOK ↑:TAKE ↓:LOG";
            if (dry_can_hang()) return can_soup() ? "A:SOUP ↑:DRY ↓:LOG" : "A:COOK ↑:DRY ↓:LOG";
            return can_soup() ? "A:SOUP ↓:LOG" : "A:COOK ↓:LOG";
        case SP_CLOTHES: return PART_N ? "A:CLOTHES" : "";
        case SP_DIG: return S.dig_until ? "DIGGING" : "A:DIG";
        case SP_RDIG: return S.radio == 2 ? "DIGGING" : "A:DIG";
        case SP_RADIO: return "A:RADIO";
        case SP_SHOP: return "A:CRAFT ↑:LURES";
        case SP_SHED: return "A:COUNT";
        case SP_CELLAR: return "A:STORE ↑:TAKE";
        case SP_STILL: return still_on() ? "DISTILLING" : S.still_until ? "A:TAKE BOTTLE" : "A:DISTILL";
        default: return "";
        }
    }
    int hi = hole_at(x);
    if (hi < 0 && near_shop(x)) return S.task && task_have() ? "A:GIVE FISH" : "A:FISHING TASKS";
    if (hi < 0) {
        int full = drill_room(x) == -1;   /* A would be refused: say why */
        if (tent_cook_at(x)) return S.tent_heat && raw_big() >= 0 ? "A:COOK ↓:LOG" : "↓:LOG";
        if (in_tent(x)) return !tent_hole() && !full ? "A:DRILL ↓:LOG" : "↓:LOG";
        return tent_round(x) ? "" : !full ? (net_drill(x) == F_NET ? "A:DRILL FOR THE NET" : net_drill(x) ? "A:DRILL FOR THE LONGLINE" : "A:DRILL") : rest_left() ? "HOLES RESTING" : "ALL HOLES IN USE";
    }
    Hole *h = &S.holes[hi];
    if (h->flag) return "A:LAND";
    if (h->fish >= F_NET) return "↑:TAKE OUT";
    if (h->fish) return "WAITING...";
    if (leg_out(h->x) >= 0) return "A:LET GO";
    int w = S.bucket && S.sled_water < water_cap();  /* Silver: A draws water, at every hole */
    if (net_fits(hi) == F_LONG) return w ? "↑:LONGLINE ↓:JIG A:WATER" : "↑:LONGLINE ↓:JIG";
    if (net_fits(hi)) return w ? "↑:NET ↓:JIG A:WATER" : "↑:NET ↓:JIG";
    if (hole_resting(h)) return w ? "FISHED OUT A:WATER" : "FISHED OUT";
    if (S.npack >= pack_cap()) return w ? "PACK FULL A:WATER" : "PACK FULL";
    if (on_river(x)) return w ? "↑:LINE ↓:JIG A:WATER" : "↑:LINE ↓:JIG";
    return w ? "↑:BAIT ↓:JIG A:WATER" : "↑:BAIT ↓:JIG";
}

/* A bite you cannot see (Silver): a small flashing box at the screen's edge when a line is
 * biting out of view, at the edge it is past (Dec 26: there is a river to the east too). */
static void draw_bite_flags(void)
{
    int west = 0, east = 0;
    for (int i = 0; i < S.nholes; i++) {
        const Hole *h = &S.holes[i];
        if (h->fish == F_LONG ? !long_fish() || long_fish() < hooks_baited() : !h->fish || !h->flag) continue;   /* the longline when it can't catch more */
        int seen = !S.under && h->x - cam >= -12 && h->x - cam < SCREEN_W + 12;   /* its own BITE! box shows */
        if (seen) continue;
        if (h->x < cam + SCREEN_W / 2) west = 1; else east = 1;
    }
    const int w = 19, h = 13, y = TUN.hud_h + 8, on = (R.now / 250) & 1;
    if (west) { draw_box(0, y, w, h, on ? C_R : C_K, C_Y); gfx_text(3, y + 3, "<!", C_W); }
    if (east) { draw_box(SCREEN_W - w, y, w, h, on ? C_R : C_K, C_Y); gfx_text(SCREEN_W - w + 4, y + 3, "!>", C_W); }
}
/* The catch card (Silver: "say which fish it is"): the fish, its name, its size. */
static void draw_catch_card(void)
{
    if ((int32_t)(R.catch_until - R.now) <= 0) return;
    const int w = R.catch_rec == 2 ? 176 : 150, h = R.catch_rec || R.catch_leg || R.catch_size ? 38 : 28, x = (SCREEN_W - w) / 2;
    const int y = TUN.hud_h + TUN.hud_line + 4;   /* at the top (Silver, Dec 24); a level-up banner goes down into the water meanwhile */
    draw_box(x, y, w, h, C_K, C_Y);
    const Sprite *sp = fish_little(R.catch_f);
    if (R.catch_leg) gfx_sprite_parts(&SPR_a_legend_s, 0, 0, (R.catch_leg - 1) * 2 + (int)(R.now / 180 & 1), x + 12, y + 12, 0, 2);   /* twice its size */
    else gfx_sprite(sp, little_frame(sp), x + 6 + (36 - sp->fw) / 2, y + (h - sp->h) / 2, 0);
    int cx = x + 44 + (w - 44 - 6) / 2;
    gfx_text_center(cx, y + 6, R.catch_leg ? LEG_NAME[R.catch_leg - 1] : FISH_NAME[fish_ok(R.catch_f)], C_Y);
    gfx_text_center(cx, y + 16, R.catch_sub, C_W);
    if (R.catch_leg) gfx_text_center(cx, y + 27, "LEGENDARY!", (R.now / 300) % 2 ? C_R : C_O);
    if (R.catch_rec == 2 && (!R.catch_size || (R.now / 900) % 2)) gfx_text_center(x + w / 2, y + 27, "TOP OF THE HISCORES!", (R.now / 300) % 2 ? C_R : C_Y);
    else if (R.catch_rec == 1 && (R.now / 300) % 2) gfx_text_center(x + w / 2, y + 27, "NEW RECORD!", C_R);   /* blinks */
    else if (R.catch_size) gfx_text_center(x + w / 2, y + 27, R.catch_size < 0 ? "UNDERSIZED" : "OVERSIZED", R.catch_size < 0 ? C_L : C_G1);   /* by turns with the record or the top of the hiscores */
}
static void draw(void)
{
    if (S.dead) {
        WOODEN(draw_dead());
    } else if (R.core_pop) {
        WOODEN(draw_core_dead());
    } else {
        draw_world();
        if (R.act == ACT_LAND && R.phase == 3 && R.now - R.phase_start < 90) gfx_rect(0, 0, SCREEN_W, SCREEN_H, C_W);   /* the camera's flash (let_go) */
        if (!R.show_pack && !R.away && !R.craft_open && !R.shop_open && !R.radio_open) WOODEN(draw_land_panel());
        if ((int32_t)(R.banner_until - R.now) > 0) {
            const int y = (int32_t)(R.catch_until - R.now) > 0 ? 104 : TUN.banner_y;   /* the catch card has the top */
            const int w = imax(220, gfx_text_w(R.banner) + 16);
            WOODEN(draw_box(160 - w / 2, y, w, 20, C_Y, C_K); gfx_text_center(160, y + 6, R.banner, C_K));
        }
        WOODEN(if (R.show_pack == 2) draw_cellar(); else if (R.show_pack) ui_pack());
        WOODEN(if (R.craft_open == 2) draw_rack(); else if (R.craft_open) draw_craft());
        WOODEN(if (R.shop_open == 2) draw_rshop(); else if (R.shop_open) draw_shop());
        WOODEN(if (R.radio_open) draw_radio(); if (R.info) draw_info(); if (R.nest_pop) draw_nest_pop(); if (R.away) draw_away());
        WOODEN(draw_hud(); draw_bite_flags(); draw_catch_card(); draw_spoon_card(); if (were_out()) draw_were_bar(); else draw_boss_bar());
        WOODEN(if (R.menu_open) draw_menu(); if (R.char_open) draw_char(); if (R.name_open) draw_name(); if (R.intro) draw_intro(); if (R.code_pop) draw_code_pop());
    }
    const int foot = SCREEN_H - TUN.foot_h;
    const int ty = foot + 5;      /* room for the keys' caps */
    ui_foot(0, SCREEN_W);
    const char *h = hint();
    const char *m = R.msg;
    char hb[48];
    if (!m[0]) {
        int undug;
        if (!R.info && !R.menu_open && !R.name_open && !R.intro && !R.code_pop && !R.char_open && !R.craft_open && !R.radio_open && !R.show_pack && !R.away &&
            !S.dead && !S.asleep && !busy() && info_at(px(), &undug) >= 0) {   /* B's hint gives way to messages */
            SB b = sb(hb, sizeof hb); ss(&b, h); if (h[0]) ss(&b, " "); ss(&b, "B:INFO"); h = hb;
        }
        int z = zone();
        int x = px();
        if (SPR_a_neighbour_jig.frames && !S.under && iabs(x - NEIGH_X) < 28) m = "NEIGHBOUR: SLOW DAY, EH?";
        else m = z == Z_WOODS ? (x < BOG_W ? "THE BOG" : x < RIVER_X ? "MIXED WOODS" : near_rshop(x) ? "RIVER NEIGHBOUR" : x < OLD_X ? "THE RIVER" : x < WEST ? "OLD FOREST" : x < WEST + 423 ? "DEEP WOODS" : x >= DARKER_X ? "DARKEST FOREST" : x >= DARK_X ? "DARK FOREST" : "THE WOODS") : z == Z_ICE && on_black(x) ? "BLACK RIVER" : z == Z_ICE && x >= FAR_X ? "FAR ICE" : z == Z_ICE && on_river(x) ? "THE RIVER" : z == Z_HOME ? "HOME" : z == Z_BUNKER ? bunker_name(x) : z == Z_CAVE ? "THE CAVE" : z == Z_LOW ? (at_tank(x) ? "THE AQUARIUM" : at_altar(x) ? "THE BONE ALTAR" : at_sauna(x) ? "SMOKE SAUNA" : at_wbed(x) ? "WORM ROOM" : "SLEEPING ROOM") : in_tent(x) ? (S.tent_heat ? "WARM TENT" : "COLD TENT") : "THE LAKE";
    }
    int hw = gfx_text_w(h);
    /* keep the message clear of the hint; one too long for its place scrolls slowly to its end and starts over (Silver, Dec 23) */
    int room = imax(0, SCREEN_W - 16 - hw - 8), over = gfx_text_w(m) - room, off = 0;
    m = tr(m);
    if (over > 0) {
        uint32_t id = str_hash(m) + (uint32_t)room;
        if (id != R.foot_seen) { R.foot_seen = id; R.foot_t0 = R.now; }
        uint32_t hold = (uint32_t)imax(0, TUN.foot_hold_ms), run = (uint32_t)over * 1000 / (uint32_t)imax(1, TUN.foot_scroll);
        uint32_t t = (R.now - R.foot_t0) % (2 * hold + run + 1);
        off = t < hold ? 0 : imin(over, (int)((t - hold) * (uint32_t)imax(1, TUN.foot_scroll) / 1000));
    } else R.foot_seen = 0;
    WOODEN(gfx_text(6 - off, ty, m, C_W));
    if (off) ui_foot(0, 6);
    if (over > 0) ui_foot(6 + room, SCREEN_W - 6 - room);
    ui_hint(314, ty, h);
}

/* ------------------------------------------------------------------ entry points */
/* Until Dec 27 the bed was right of the ladder and the lower floor had to be dug: everyone has it now, and who sleeps goes on in the bed's new place. */
static void bed_below(void)
{
    S.low = 1;
    if (S.asleep && S.under == 1) { S.under = 2; S.px = BED_SPOT; }
}
void game_init(void)
{
    if (!gfx_tr) { lang_init(); gfx_tr = tr; }
    mset(&R, 0, sizeof R);
    R.now = plat_millis();
    R.last_ms = R.now;
    R.chop = -1; R.falling = -1; R.act_hole = -1; R.tip_at = R.now; R.built_rooms = -1; R.built_radio = -1;
    if (load_save()) {
        bed_below();
        if (S.under == 2 && S.px < DARK_X) S.px = (int16_t)iclamp(S.px, low_left(), low_right());   /* the aquarium moved left (Silver) */
        R.pxf = S.px << 8;
        say(S.under ? "BUNKER" : "BACK ON THE ICE");
        R.now_s = plat_unix_time();
        catch_up(R.now_s); clock_sync(R.now_s);
    } else {
        new_winter(plat_unix_time());
    }
    if (!plat_save_trusted()) { S.tampered = 1; R.dirty = 1; }   /* edited outside the game */
    if (!S.name[0]) name_random();
    online_sync();
    if (!(S.tips & TIP_INTRO) && !S.dead) R.menu_open = 1;   /* a first start begins in the menu (Silver, Dec 24) */
    if (R.save_newer) {
        SB b = sb(R.banner, sizeof R.banner); ss(&b, "NEWER SAVE: NOT SAVING");
        R.banner_until = R.now + 15000; R.menu_open = 0;
    }
    R.prev_btn = plat_buttons();
    night_init(); night_luts();               /* the darkest forest's light: about 50 ms on the Game & Watch, too long to do on the way in */
}

#ifdef KALAMEES_DEV
static int dev_nodraw;       /* the bot's fast winters skip the picture (bot.inc) */
#endif
void game_frame(void)
{
    R.now = plat_millis();
    uint32_t dt = R.now - R.last_ms;
    if (dt > 100) dt = 100;
    R.last_ms = R.now;

    R.now_s = plat_unix_time();
    catch_up(R.now_s); clock_sync(R.now_s);
    core_starved();
    lines_check(R.now_s);
    winter_online();
    input(dt);
    rest_update();
    if (!S.dead && !R.away) {
        act_update();
        rooms_update();
        beasts_update(dt);
        frog_update();
        cat_update();
        arrow_update();
        work_fast_update();
        swing_update();
        jig_update();
        tips_update();
        wx_update();
    }
    if (R.falling >= 0 && R.now - R.fall_start > 2000) R.falling = -1;
    sfx_watch();
    music_update();
    sfx_update();
    if (R.built_rooms != S.rooms) bunker_build();   /* also after a new winter or a dev snapshot */
#ifdef KALAMEES_DEV
    if (!dev_nodraw)
#endif
    { draw(); plat_present(g_fb); }
    if (R.dirty && R.now - R.last_save > 1000) save_now();
}

#ifdef KALAMEES_DEV
#include "dev.inc"      /* test dashboard hooks (dev/), dev build only */
#endif
