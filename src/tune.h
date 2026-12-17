/* Kalamees tuning numbers: one line each, X(name, default, group, help).
 *
 * The game reads them as TUN.name. Device and normal web builds keep TUN const, so the
 * compiler folds every value into the code exactly as plain #defines did. The dev build
 * (-DKALAMEES_DEV, ./build_dev.sh) makes TUN writable and the dashboard (dev/) edits
 * it live. To add a knob: add a line here and use TUN.name in game.c; the dashboard
 * picks it up by itself. Array sizes and save-format numbers are not tunable and stay
 * #defines in game.c. Tree and recipe tables are tunable too (TREE, RECIPE in game.c). */
#ifndef KALAMEES_TUNE_H
#define KALAMEES_TUNE_H
#include <stdint.h>

#define TUNE_LIST(X) \
    /* fishing: set lines are timed in real seconds */ \
    X(perch_wait_s,     1200, "Fishing", "Set line: perch bites after (real s, fishing lv 1)") \
    X(pike_wait_s,      2400, "Fishing", "Tip-up: pike bites after (real s, fishing lv 1)") \
    X(jig_wait_s,        120, "Fishing", "Jigging: perch bites after (real s, fishing lv 1)") \
    X(wait_jitter_pct,    10, "Fishing", "Bite waits vary by +- this %") \
    X(wait_lvl_pct,        4, "Fishing", "Bite wait -% per fishing level") \
    X(wait_floor_pct,     20, "Fishing", "Bite wait never below this % of base") \
    X(far_wait_pct,       75, "Fishing", "Far ice: bite wait is this % of normal") \
    X(rod_pct,            10, "Fishing", "Rod upgrade: bite wait -% per tier") \
    X(lure_pct,           10, "Fishing", "Lure upgrade: pike wait -% per tier") \
    X(escape_s,        10800, "Fishing", "Hooked fish gets away after (real s)") \
    X(hole_catches,        8, "Fishing", "Fish per hole before it is fished out") \
    X(hole_rest_min,      60, "Fishing", "Fished-out hole recovers after (game min)") \
    X(hole_life_min,    1440, "Fishing", "Hole freezes over after (game min)") \
    X(lvls_per_line,       3, "Fishing", "One more line every N fishing levels") \
    X(perch_xp,           10, "Fishing", "Fishing XP for a perch") \
    X(pike_xp,            40, "Fishing", "Fishing XP for a pike") \
    X(perch_cm_lo,        14, "Fishing", "Smallest perch (cm, shore, no lure)") \
    X(perch_cm_hi,        34, "Fishing", "Biggest perch (cm, shore, no lure)") \
    X(pike_cm_lo,         45, "Fishing", "Smallest pike (cm, shore, no lure)") \
    X(pike_cm_hi,         95, "Fishing", "Biggest pike (cm, shore, no lure)") \
    /* food: one game minute = 60 s of device clock */ \
    X(drain_warm_min,   1440, "Food", "Full food bar lasts (game min) with the stove lit") \
    X(drain_cold_min,    960, "Food", "Full food bar lasts (game min) with the stove cold") \
    X(sleep_pct,          75, "Food", "Food drain asleep in bed (% of normal)") \
    X(perch_food_min,     60, "Food", "Cooked perch = this many minutes of warm drain") \
    X(pike_food_min,    1152, "Food", "Cooked pike = this many minutes of warm drain") \
    X(burnt_food_min,     15, "Food", "Burnt fish = this many minutes of warm drain") \
    X(eat_lvl_pct,         2, "Food", "Food from eating +% per cooking level") \
    X(spoil_min,        2880, "Food", "Cooked fish goes bad after (game min)") \
    X(start_food,         80, "Food", "Food at the start of a winter (of 100)") \
    X(starve_heart_min,  720, "Food", "At 0 food, lose a heart every (game min)") \
    X(regen_min,         360, "Food", "Above the regen line, gain a heart every (game min)") \
    X(regen_food,         50, "Food", "Regen line: food needed to heal (of 100)") \
    /* stove and wood */ \
    X(stove_max_min,    1440, "Stove & wood", "Stove holds at most (game min of heat)") \
    X(start_stove_min,   480, "Stove & wood", "Stove heat at the start of a winter (min)") \
    X(start_logs,          2, "Stove & wood", "Spruce logs in the box at the start") \
    X(stove_tier_pct,     25, "Stove & wood", "Stove upgrade: logs give +% heat per tier") \
    X(tree_logs,           3, "Stove & wood", "Logs per tree") \
    X(tree_regrow_min,    60, "Stove & wood", "Stump grows back after (game min)") \
    X(chop_lvl_pct,        4, "Stove & wood", "Chop time -% per woodcut level above the tree's") \
    X(chop_floor_pct,     40, "Stove & wood", "Chop time never below this % of base") \
    X(sled_base,          10, "Stove & wood", "Sled holds this many logs (max 25 with tiers)") \
    X(sled_tier,           5, "Stove & wood", "Sled upgrade: + logs per tier") \
    /* cooking */ \
    X(burn_start_pct10, 350, "Cooking", "Burn chance at cooking lv 1 (tenths of %)") \
    X(burn_lvl_pct10,    34, "Cooking", "Burn chance -tenths of % per cooking level") \
    X(burn_floor_pct,     5, "Cooking", "Burn chance never below (%)") \
    X(cook_perch_xp,     12, "Cooking", "Cooking XP for a perch") \
    X(cook_pike_xp,      30, "Cooking", "Cooking XP for a pike") \
    X(cook_burnt_xp,      2, "Cooking", "Cooking XP for burning one") \
    /* skills and player */ \
    X(lvl_xp,             12, "Skills", "Level curve: XP for level L is lvl_xp * (L-1)^2") \
    X(max_lvl,            20, "Skills", "Highest skill level") \
    X(walk_speed,         23, "Skills", "Walk speed (1/256 px per ms; 23 = ~90 px/s)")

typedef struct {
#define TUNE_FIELD(n, d, g, h) int32_t n;
    TUNE_LIST(TUNE_FIELD)
#undef TUNE_FIELD
} Tune;

#ifdef KALAMEES_DEV
#define TUNE_CONST
#else
#define TUNE_CONST const
#endif

#endif
