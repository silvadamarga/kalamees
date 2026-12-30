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
    X(pike_wait_s,      2880, "Fishing", "Tip-up: pike bites after (real s, fishing lv 1; Silver, Dec 23: a bit slower, was 2400)") \
    X(roach_pct,          60, "Fishing", "Kirp near the ice: % roach, the rest perch (the kirp's depths and what bites where: Dec 26, numbers Claude's)") \
    X(ruff_pct,           40, "Fishing", "Kirp at the bottom: % ruff (kiisk) of what the zander and bream leave, the rest perch") \
    X(bream_pct,          10, "Fishing", "Kirp at the bottom: % bream (latikas) of what the zander leaves (half way down until Dec 26, there 16; they live at the bottom)") \
    X(ide_pct,            10, "Fishing", "Kirp near the ice, lake and far ice: % ide (säinas); Silver, Dec 26: it lives in the lake, not the black river") \
    X(bream_far_pct,      15, "Fishing", "...and on the far ice (was 24 half way down)") \
    X(roach_mid_pct,      35, "Fishing", "Kirp half way down: % roach of what the whitefish leaves, the rest perch (20 while the bream were there too)") \
    X(whitefish_pct,      40, "Fishing", "Kirp half way down: % whitefish (siig) when you don't tap A during that jig (Silver, Dec 23); was 30 while the bream were there too") \
    X(whitefish_tap_pct,   6, "Fishing", "...and when you do tap A (Silver, Dec 23: more often without tapping)") \
    X(zander_tap_pct,      8, "Fishing", "Kirp at the bottom: % zander (koha) when you tap A, none when you don't (was 14 until the bream and the bigger sizes came to the bottom, Dec 26)") \
    X(zander_tap_far_pct, 12, "Fishing", "...and on the far ice (was 20)") \
    X(und_roach_burbot,   15, "Fishing", "Und with a roach: % burbot (all of the und's baits: Dec 26, numbers Claude's)") \
    X(und_roach_zander,   15, "Fishing", "...% zander, the rest pike") \
    X(und_ruff_burbot,    55, "Fishing", "Und with a ruff: % burbot") \
    X(und_ruff_zander,    30, "Fishing", "...% zander, the rest pike") \
    X(und_perch_burbot,   30, "Fishing", "Und with a perch: % burbot") \
    X(und_perch_zander,   15, "Fishing", "...% zander, the rest pike") \
    X(und_night_burbot,   15, "Fishing", "Und set at night: this much more burbot, instead of pike first") \
    X(night_from,         18, "Fishing", "The burbot's night starts (hour on the clock)") \
    X(night_to,            6, "Fishing", "...and ends") \
    X(und_far_zander,     15, "Fishing", "Und on the far ice: this much more zander, instead of pike first") \
    X(trout_kirp_pct,     60, "Fishing", "River kirp at the bottom: % trout, the rest grayling (harjus), but for the forecast (Silver, Dec 23: trout a lot rarer, 20; Dec 26: more of them again); 40 for a while: trout like the bottom, grayling the ice") \
    X(trout_top_pct,      35, "Fishing", "...and near the ice, where the kirp starts (was 0 until Dec 26: Silver got only grayling; then 20 for some hours)") \
    X(jig_wait_s,         52, "Fishing", "Lake jigging: a bite after (real s, fishing lv 1; Silver: faster at the start, was 120, then 60; Dec 26: 43, hands-free not too weak, then 20 % longer: Silver, there are the points' upgrades now)") \
    X(jig_top_s,          50, "Fishing", "Lake jigging: a bite after (real s, top fishing level), even steps between; was 49, then 35, then 42") \
    X(trout_wait_s,     1800, "Fishing", "River line: a fish bites after (real s, fishing lv 1; Silver, Dec 23: a bit slower, was 1500)") \
    X(grayling_line_pct,   30, "Fishing", "River line: % grayling, the rest trout (Silver, Dec 26: some grayling too, was only trout; number Claude's)") \
    X(trout_jig_s,       288, "Fishing", "River jigging: grayling bites after (real s, fishing lv 1; Silver: worth the walk, was 300; Dec 26: 20 % longer, was 240)") \
    X(visit_h,             2, "Fishing", "Every this many hours a big fish comes for an hour, in turns: a salmon to the river, a wels to the black one (Silver, Dec 26; so a salmon one hour in 4 as before, with the salmon bait one in 3)") \
    X(salmon_pct,         45, "Fishing", "While it is there: this % of the kirp's catches at the river's bottom are the salmon (it takes no und since Dec 26)") \
    X(salmon_xp,          90, "Fishing", "Fishing XP for a salmon") \
    X(salmon_cm_lo,       65, "Fishing", "Smallest salmon (cm)") \
    X(salmon_cm_hi,      110, "Fishing", "Biggest salmon (cm)") \
    X(river_esc_pct,      25, "Fishing", "River lines (und): % of trout and grayling, and burbot and zander in the black river, that get away while you pull them up (Silver: they can; number mine). Not on the kirp: there you fight them (Dec 26)") \
    X(rod_hold_pct,        5, "Fishing", "River lines: each rod tier takes this off the chance to get away") \
    X(salmon_lv,          15, "Fishing", "Fishing level needed for the river's salmon (Silver)") \
    X(black_lv,           20, "Fishing", "Fishing level needed for the black river in the darkest forest (all of its numbers: Dec 26, Claude's)") \
    X(black_jig_s,       288, "Fishing", "Black river jigging: a bite after (real s, fishing lv 1), as in the other river") \
    X(asp_pct,            10, "Fishing", "Black river kirp near the ice: % asp (tõugjas) when you don't tap A during that jig (was 6)") \
    X(asp_tap_pct,        25, "Fishing", "...and when you do: the asp hunts what runs (35 for a few hours: the river paid too much)") \
    X(black_trout_pct,    55, "Fishing", "...% trout of what the asp leaves, the rest eel (angerjas) (Silver, Dec 26: not eel all the time; number Claude's); was 40: the eel belong at the bottom") \
    X(black_burbot_pct,   40, "Fishing", "Black river kirp at the bottom: % burbot, the rest eel (was only eel)") \
    X(asp_line_pct,       15, "Fishing", "Black river und (baited line): % asp") \
    X(zander_line_pct,    20, "Fishing", "...% zander (none until Dec 26), the rest burbot but for the wels") \
    X(wels_line_pct,      40, "Fishing", "...while a wels (säga; Silver, Dec 26; its numbers Claude's) is there, a line set gets it: % (10 at any time before that), the biggest fish of all; it never takes the kirp") \
    X(wels_big_pct,       80, "Fishing", "...with a big bait fish") \
    X(wels_big_cm,        25, "Fishing", "A bait fish longer than this is a big one (cm)") \
    X(strike_early_ms,  2000, "Fishing", "Kirp: UP or A this long (ms) before the bite no longer moves the kirp; still held when the fish bites, it hooks it") \
    X(strike_ms,        3000, "Fishing", "Kirp: a fish holds on this long (ms, the end of its wait) until you press UP or A") \
    X(reel_ms,           750, "Fishing", "Kirp: holding UP brings the fish to the ice in this long (ms), and reel_row_ms more for each row of depth (Silver, Dec 26: the fish comes up while you hold)") \
    X(reel_row_ms,        12, "Fishing", "...ms for each row; after strike_ms of slack line it is off") \
    X(fight_size_pct,     40, "Fishing", "Kirp fight: the smallest of a kind pulls this % weaker than its middling one, the biggest this % stronger (Silver, Dec 26: heavier fish pull stronger), a trophy more still") \
    X(fight_max,          11, "Fishing", "Kirp fight: no fish is stronger than this") \
    X(fight_heavy_pct,    10, "Fishing", "Kirp fight: each point of a fish's strength (FIGHT in game.c, 0-10) makes it this % slower to bring up") \
    X(fight_over_pct,     20, "Fishing", "Kirp fight: an oversized fish takes this % longer still to bring up (Silver, Dec 26: a bit longer; number Claude's)") \
    X(fight_pull,          5, "Fishing", "Kirp fight: holding UP fills the pull meter by this % a second (at 100 the fish tears loose; Silver, Dec 26: let go when the pull is too high)") \
    X(fight_pull_str,      6, "Fishing", "...and this much more for each point of strength") \
    X(fight_run_str,       5, "Fishing", "...and this much more again for each point while the fish runs") \
    X(fight_ease,         90, "Fishing", "Kirp fight: letting go empties the meter by this % a second, half as fast while the fish runs") \
    X(fight_rod_pct,      10, "Fishing", "Kirp fight: each rod tier makes the meter fill this % slower") \
    X(asp_esc_pct,        45, "Fishing", "Black river lines: % of asp that get away while you pull them up (burbot: river_esc_pct)") \
    X(wels_esc_pct,       50, "Fishing", "Black river lines: % of wels that get away while you pull them up") \
    X(ide_xp,             32, "Fishing", "Fishing XP for an ide") \
    X(eel_xp,             36, "Fishing", "Fishing XP for an eel (all of its numbers: Dec 26, Claude's)") \
    X(asp_xp,             80, "Fishing", "Fishing XP for an asp") \
    X(ide_cm_lo,          28, "Fishing", "Smallest ide (cm)") \
    X(ide_cm_hi,          55, "Fishing", "Biggest ide (cm)") \
    X(wels_xp,           140, "Fishing", "Fishing XP for a wels") \
    X(wels_cm_lo,         80, "Fishing", "Smallest wels (cm)") \
    X(wels_cm_hi,        150, "Fishing", "Biggest wels (cm); a trophy is up to 46 % longer") \
    X(eel_cm_lo,          45, "Fishing", "Smallest eel (cm)") \
    X(eel_cm_hi,          95, "Fishing", "Biggest eel (cm)") \
    X(asp_cm_lo,          45, "Fishing", "Smallest asp (cm)") \
    X(asp_cm_hi,          85, "Fishing", "Biggest asp (cm)") \
    X(trout_lv,           10, "Fishing", "Fishing level needed for river trout") \
    X(wait_jitter_pct,    10, "Fishing", "Bite waits vary by +- this %") \
    X(wait_lvl_pct,        4, "Fishing", "Und: bite wait -% per fishing level, up to level wait_knee_lv") \
    X(wait_knee_lv,       10, "Fishing", "Und: from this fishing level on each level gives only wait_late_pct (Silver, Dec 23: too fast in the end game)") \
    X(wait_late_pct,       1, "Fishing", "Und: bite wait -% per fishing level after wait_knee_lv (was 4 all the way)") \
    X(wait_floor_pct,     20, "Fishing", "Und: bite wait never below this % of base") \
    X(jig_lvl_pct,         2, "Fishing", "River jigging: bite wait -% per fishing level (the lake goes from jig_wait_s to jig_top_s)") \
    X(far_wait_pct,      100, "Fishing", "Far ice: bite wait is this % of normal (Silver, Dec 22: the fish like the shore too; was 75)") \
    X(rod_und1_pct,       10, "Fishing", "Rod upgrade 1: bite wait -%, und and kirp (the kirp had 10 for each until Dec 26: Silver, jigging too strong in the end game)") \
    X(rod_und2_pct,        6, "Fishing", "Rod upgrade 2: bite wait another -% (Silver, Dec 23: the later ones weaker; was 10 each)") \
    X(rod_und3_pct,        3, "Fishing", "Rod upgrade 3: bite wait another -%") \
    /* the radio room (Silver, Dec 18): its forecast names the fish that bites well now; numbers mine */ \
    X(radio_spruce,        6, "Radio", "Digging the radio room: spruce logs") \
    X(radio_pine,          4, "Radio", "Digging the radio room: pine logs") \
    /* the aquarium and the bone altar (Silver, Dec 21): the effect lasts 30 min (Silver); the other numbers mine */ \
    X(aqua_spruce,         8, "Bunker", "Digging the aquarium (right of the sleeping room): spruce logs") \
    X(aqua_pine,           8, "Bunker", "Digging the aquarium: pine logs") \
    X(altar_spruce,        8, "Bunker", "Digging the bone altar (left of the sleeping room): spruce logs") \
    X(altar_pine,          4, "Bunker", "Digging the bone altar: pine logs (Silver, Dec 25; was maple)") \
    /* the smoke sauna, one room with the smokehouse (Silver, Dec 27), on the lower floor beside the altar (Silver, Dec 28); the costs and sauna_min are Claude's */ \
    X(sauna_pine,          4, "Bunker", "Pine logs to dig the smoke sauna") \
    X(sauna_birch,         6, "Bunker", "Birch logs to dig the smoke sauna") \
    X(sauna_logs,          3, "Bunker", "Birch logs for one heating of the smoke sauna") \
    X(sauna_water,         1, "Bunker", "Water one heating takes from the home bucket, in quarters") \
    X(sauna_min,          10, "Bunker", "One heating keeps the smoke sauna hot this long (game min)") \
    /* the worm room (Silver, Dec 23: "needs bones to feed the worms"); the numbers are mine */ \
    X(wroom_spruce,        8, "Bunker", "Digging the worm room (left of the bone altar): spruce logs") \
    X(wroom_birch,         8, "Bunker", "Digging the worm room: birch logs") \
    X(wroom_bones,         5, "Bunker", "Bones for one feeding of the worm bed, an A tap (Silver, Dec 23; was 3)") \
    X(wroom_worms,         5, "Bunker", "Worms that grow from one feeding") \
    X(wroom_fish,          5, "Bunker", "Worms that grow from a fish in the worm bed, and one more for every bone it has (Silver, Dec 24: a little better than bones; number Claude's)") \
    X(wroom_min,          60, "Bunker", "One worm in the worm bed grows this long, one after another (game min, 255 at most; Silver, Dec 26; was all of them in 60)") \
    X(altar_bones,         5, "Bunker", "Bones for one offering at the altar") \
    X(luck_min,           30, "Bunker", "One offering brings fish luck for (game min; Silver: 30)") \
    X(luck_max_min,      120, "Bunker", "Offerings add up to at most (game min) of fish luck") \
    X(luck_pct,           50, "Bunker", "Fish luck: this % of catches roll their size twice and keep the bigger; trophy fish come half again as often") \
    X(deep_tries,          1, "Fishing", "Kirp at the bottom, lake and rivers: the size is rolled this many times more and the biggest counts (Dec 26: the bigger fish keep deep; not the salmon)") \
    X(trophy_one_in,      40, "Fishing", "One catch in this many (at the top Fishing level, a quarter more at level 1) outgrows its kind's usual biggest") \
    X(size_lvl_pct,       25, "Fishing", "How much the Fishing level matters for fish size (100: as before Dec 22, 0: not at all; Silver: not so much)") \
    X(small_pct,          12, "Fishing", "This % of the catches are smaller than their kind's usual smallest (Silver, Dec 26: more different sizes; these four numbers Claude's)") \
    X(small_by_pct,       35, "Fishing", "...by up to this %") \
    X(large_pct,           6, "Fishing", "This % are a bit bigger than their kind's usual biggest, twice as many with a fat worm or nature's thanks") \
    X(large_by_pct,        9, "Fishing", "...by up to this %; trophies go far past it") \
    X(trophy_step_pct,     3, "Fishing", "Trophy fish: each step this % longer is half as likely again (15 steps at most; the server's fish_ok allows +46%)") \
    X(leg_one_in,         70, "Fishing", "Kirp: one catch in this many is a small legendary fish for the aquarium") \
    X(leg_harsh_in,       40, "Fishing", "Legendary fish in harsh weather (frost, blizzard): one kirp catch in this many (Silver)") \
    X(leg_luck_in,        40, "Fishing", "Legendary fish with the altar's fish luck: one kirp catch in this many (Silver)") \
    X(leg_both_in,        30, "Fishing", "Legendary fish with harsh weather and fish luck together: one kirp catch in this many (Silver)") \
    X(leg_xp,             60, "Fishing", "Fishing XP for a legendary fish") \
    /* worms make the legendary fish grow (Silver, Dec 24: a feeding every 8 hours); the 10 worms are Claude's */ \
    X(leg_worms,          10, "Fishing", "Worms a legendary fish eats till it is full-grown and can be let go (1..99)") \
    X(leg_feed_min,      480, "Fishing", "A legendary fish is hungry again this long after a worm (game min; Silver: 8 h)") \
    X(wx_period_min,      60, "Radio", "Weather changes every (game min; Silver: 1 h); each kind of weather has its own good fish") \
    /* weather v2 (Silver, Dec 20): mild at first, harsher later, in waves; cold weather burns wood faster and tires you outside */ \
    X(wx_wave,            12, "Weather", "One wave calm -> storm -> calm lasts this many weather changes (12 = 12 h)") \
    X(wx_cold_day,         3, "Weather", "From this day (as the calendar shows it) cold weather (2) can come; before it at worst normal (1)") \
    X(wx_harsh_day,        5, "Weather", "From this day harsh weather (3) can come, at the peak of every other wave") \
    X(wx_full_day,         8, "Weather", "From this day every wave peaks at 3 and the calm gaps are never milder than 1") \
    /* Silver (Dec 22): every day harder than the last, weeks 3 and 4 the hardest, down to -50C, then easing; for a few keen players on harsh to last until spring.
     * Dec 25 (Silver: 90 was too easy): 180, rising evenly from day 4, and half of it left at the end; the numbers are Claude's */ \
    X(day_cold_pct,      180, "Weather", "At the peak food and stove logs go this % faster than on day 1 (every mode); was 90 until Dec 25") \
    X(cold_from,           3, "Weather", "No daily cold up to this day, then it rises by the same step every day until peak_day") \
    X(peak_day,           15, "Weather", "The peak begins on this day (Silver: weeks 3 and 4 are the hardest)") \
    X(peak_end_day,       28, "Weather", "...and this is its last day; then it eases a little every day") \
    X(spring_day,         99, "Weather", "...down to spring_cold_pct by this day, and it stays there (spring itself comes later)") \
    X(spring_cold_pct,    50, "Weather", "What is left of the peak's daily cold on spring_day, % (0 = back to day 1; was 0 until Dec 25)") \
    X(day_cold_drop,      26, "Weather", "At the peak hard frost is this many degrees colder (-24 -> -50C); milder weather sinks less, a thaw not at all") \
    X(wx_wood0,           80, "Weather", "Mild weather (thaw, fog): stove burns this % of normal") \
    X(wx_wood1,          100, "Weather", "Normal weather (snowfall, low pressure, sun): stove burn %") \
    X(wx_wood2,          130, "Weather", "Cold weather (north wind, full moon): stove burn %") \
    X(wx_wood3,          170, "Weather", "Harsh weather (frost, blizzard): stove burn %") \
    X(wx_out0,            80, "Weather", "Mild weather: energy outside drains this % of normal") \
    X(wx_out1,           100, "Weather", "Normal weather: energy drain outside %") \
    X(wx_out2,           130, "Weather", "Cold weather: energy drain outside %") \
    X(wx_out3,           160, "Weather", "Harsh weather: energy drain outside %") \
    X(storm_hot_pct,      55, "Weather", "In harsh weather the forecast's fish bites after this % of the wait (normally hot_wait_pct)") \
    X(wx_fx,               1, "Weather", "Weather you can see outside: snow, blizzard, drifting snow, fog, moon, breath (0 = off)") \
    X(hot_pct,            35, "Radio", "The fish the forecast names: this % of catches where it lives are that fish") \
    X(hot_wait_pct,       70, "Radio", "The fish the forecast names bites after this % of the usual wait") \
    X(mast_h,             64, "Radio", "The radio aerial's mast: px above the snow (Silver: up into the sky)") \
    X(escape_s,        93600, "Fishing", "Hooked fish gets away after (real s; Silver, Dec 26: 26 h, so once a day is often enough; was 36000, and 10800 before)") \
    X(hole_catches,       10, "Fishing", "Fish per hole before it is fished out (Silver, Dec 23; was 8)") \
    X(hole_rest_min,      60, "Fishing", "Fished-out hole recovers after (game min)") \
    X(holes_extra,         1, "Fishing", "Open holes allowed = lines you can set + this; resting holes and the net's and the longline's two do not count (Silver: holes need a limit)") \
    X(water_light,        50, "Fishing", "Light shafts in the water: brightness (64 = one shade step, 0 = off); holes get 1.5x") \
    X(water_life,          1, "View: world", "Drifting specks and rising bubbles in the water (0 = off)") \
    X(fish_tint,          24, "View: world", "Fish in the water pulled toward the lake's teal by this % (blends them in)") \
    X(fish_tint_deep,     38, "View: world", "The same for fish deeper than fish_deep_row") \
    X(fish_deep_row,     110, "View: world", "Picture row below which fish count as deep") \
    X(star_rows,          19, "View: world", "Stars reach this many picture rows down into the sky (below is the treeline)") \
    X(hole_life_min,    1440, "Fishing", "Hole freezes over after (game min); one with a line in it once that is out, a resting one once its rest ends") \
    X(lines_start,         2, "Fishing", "Baited lines (und) you can have out from level 1; each level below adds one (Silver, Dec 23: more; was 1)") \
    X(hole_gap,           48, "Fishing", "Holes must be at least this far apart (px; Silver, Dec 23: further; was 24)") \
    X(line2_lv,            5, "Fishing", "Fishing level for one more und (Silver)") \
    X(line3_lv,           20, "Fishing", "Fishing level for one more und, step 2 (Silver)") \
    X(line4_lv,           30, "Fishing", "Fishing level for one more und, step 3 (Silver, Dec 23: the fifth and last)") \
    X(perch_xp,           10, "Fishing", "Fishing XP for a perch") \
    X(pike_xp,            40, "Fishing", "Fishing XP for a pike") \
    X(roach_xp,            8, "Fishing", "Fishing XP for a roach") \
    X(burbot_xp,          30, "Fishing", "Fishing XP for a burbot") \
    X(afk_xp,              9, "Fishing", "Fishing XP for any fish the kirp lands hands-free, without UP (Silver, Dec 26: always the same; number Claude's)") \
    X(ruff_xp,             6, "Fishing", "Fishing XP for a ruff") \
    X(bream_xp,           25, "Fishing", "Fishing XP for a bream") \
    X(whitefish_xp,       26, "Fishing", "Fishing XP for a whitefish (Claude's)") \
    X(zander_xp,          35, "Fishing", "Fishing XP for a zander") \
    X(grayling_xp,        28, "Fishing", "Fishing XP for a grayling") \
    X(perch_cm_lo,        14, "Fishing", "Smallest perch (cm, shore, no lure)") \
    X(perch_cm_hi,        33, "Fishing", "Biggest perch (cm, shore, no lure)") \
    X(pike_cm_lo,         45, "Fishing", "Smallest pike (cm, shore, no lure)") \
    X(pike_cm_hi,         95, "Fishing", "Biggest pike (cm, shore, no lure)") \
    X(roach_cm_lo,        14, "Fishing", "Smallest roach (cm)") \
    X(roach_cm_hi,        32, "Fishing", "Biggest roach (cm)") \
    X(burbot_cm_lo,       35, "Fishing", "Smallest burbot (cm)") \
    X(burbot_cm_hi,       75, "Fishing", "Biggest burbot (cm)") \
    X(ruff_cm_lo,          8, "Fishing", "Smallest ruff (cm)") \
    X(ruff_cm_hi,         18, "Fishing", "Biggest ruff (cm)") \
    X(bream_cm_lo,        30, "Fishing", "Smallest bream (cm)") \
    X(bream_cm_hi,        55, "Fishing", "Biggest bream (cm)") \
    X(whitefish_cm_lo,    25, "Fishing", "Smallest whitefish (cm; Claude's)") \
    X(whitefish_cm_hi,    52, "Fishing", "Biggest whitefish (cm; Claude's)") \
    X(zander_cm_lo,       35, "Fishing", "Smallest zander (cm)") \
    X(zander_cm_hi,       80, "Fishing", "Biggest zander (cm)") \
    X(grayling_cm_lo,     25, "Fishing", "Smallest grayling (cm)") \
    X(grayling_cm_hi,     45, "Fishing", "Biggest grayling (cm)") \
    X(trout_xp,           35, "Fishing", "Fishing XP for a trout") \
    X(trout_cm_lo,        25, "Fishing", "Smallest trout (cm, no lure)") \
    X(trout_cm_hi,        55, "Fishing", "Biggest trout (cm, no lure)") \
    /* food: one game minute = 60 s of device clock */ \
    X(drain_warm_min,    720, "Food", "Full food bar lasts (game min) with the stove lit") \
    X(drain_cold_min,    480, "Food", "Full food bar lasts (game min) with the stove cold") \
    X(energy_out_min,    60, "Energy", "Outside: a full energy bar lasts (game min); Silver: drain fast; 120 until Dec 23") \
    X(tent_log_pct,      90, "Energy", "A log in the far ice tent's stove gives this % of its heat at home (Silver, Dec 23: just a little lower; number Claude's)") \
    X(tent_heat_max,     60, "Energy", "The far ice tent's stove holds at most (min of log heat, 255 at most: a spruce log is 15); lit, you use no energy in the tent (Silver, Dec 23; number Claude's)") \
    X(energy_in_min,    360, "Energy", "In the bunker, up and about: a full energy bar lasts (game min)") \
    X(rest_fast_min,      4, "Energy", "Resting at the plain pace (1x): empty to rest_fast_to takes this long (game min); Silver, Dec 24") \
    X(rest_fast_to,      80, "Energy", "Resting is quick up to this much energy, then slow (Silver, Dec 24)") \
    X(rest_slow_min,    120, "Energy", "Resting at the plain pace (1x) above rest_fast_to: the pace, as empty to full (game min)") \
    X(rest_x_stove,       2, "Energy", "Sitting on the bench by the lit stove: this many times the plain pace (Silver, Dec 27); also while the game is off at home") \
    X(rest_x_bed,         5, "Energy", "Asleep in bed: this many times the plain pace (Silver, Dec 27)") \
    X(rest_x_fur,         7, "Energy", "Asleep under the wolf fur: this many times the plain pace (number Claude's)") \
    X(rest_x_sauna,      10, "Energy", "In the hot smoke sauna: this many times the plain pace (Silver, Dec 27)") \
    X(energy_eat,        15, "Energy", "Energy points from eating anything") \
    X(cat_offers,         3, "Cat", "Fish to give the wild cat before it moves into the bunker") \
    X(cat_offer_gap_min, 60, "Cat", "The wild cat takes a fish at most this often (game min)") \
    X(cat_meal_min,    1440, "Cat", "The bunker cat eats one fish this often (game min), cellar first") \
    X(cat_leave_days,     2, "Cat", "Missed meals in a row before the cat goes back to the woods") \
    X(mice_min,         480, "Cat", "No cat at home: mice take a fish from the cellar this often (game min, 0 = no mice); Silver: 8 h") \
    X(normal_pct,       125, "Energy", "NORMAL winter: food, energy and stove logs drain this % (Silver, Dec 30: survival harder; the number Claude's, 100 until then)") \
    X(hard_pct,         165, "Energy", "HARSH winter: food, energy and stove logs drain this % (Silver, Dec 30: harder; the number Claude's, 150 until then)") \
    X(core_pct,         200, "Energy", "HARDCORE winter (one life): food, energy and stove logs drain this % (Silver, Dec 30)") \
    X(hard_wx_days,        2, "Mode", "Harsh winter: cold and harsh weather come this many days sooner") \
    X(hard_hearts,         3, "Mode", "Harsh winter: hearts you can have (Silver: 3)") \
    X(energy_tired,      20, "Energy", "Below this you walk slower (half speed at 0)") \
    X(hunger_pct,        130, "Food", "Food drains this % (all modes, fish worth the same); Silver Dec 20: eat more, 130 mine") \
    X(wood_burn_pct,      43, "Food", "Stove logs burn this % (all modes and weather); Silver Dec 22: half of the old 85, it is a fishing game") \
    X(sleep_pct,          75, "Food", "Food drain asleep in bed (% of normal)") \
    X(fur_sleep_pct,      50, "Food", "Food drain asleep under the wolf fur (% of normal; Silver: a killed wolf's fur goes on the bed)") \
    X(outside_pct,       200, "Food", "Food drain outside the bunker (% of normal)") \
    X(perch_food_min,     30, "Food", "Cooked perch = this many minutes of warm drain") \
    X(pike_food_min,     180, "Food", "Cooked pike = this many minutes of warm drain (Silver, Dec 20: big fish a bit less, was 240)") \
    X(roach_food_min,     20, "Food", "Cooked roach = this many minutes of warm drain") \
    X(burbot_food_min,   180, "Food", "Cooked burbot = this many minutes of warm drain") \
    X(ruff_food_min,      15, "Food", "Cooked ruff = this many minutes of warm drain") \
    X(bream_food_min,     90, "Food", "Cooked bream = this many minutes of warm drain") \
    X(whitefish_food_min, 110, "Food", "Cooked whitefish = this many minutes of warm drain (Claude's)") \
    X(zander_food_min,   180, "Food", "Cooked zander = this many minutes of warm drain") \
    X(grayling_food_min, 140, "Food", "Cooked grayling = this many minutes of warm drain (Silver, Dec 22: river fish feed a lot)") \
    X(food_by_cm,          1, "Food", "1: a fish's length sets its food (the kind's food at the middle of its size range; Silver)") \
    X(salmon_food_min,   360, "Food", "Cooked salmon = this many minutes of warm drain (Silver: a lot; twice a pike)") \
    X(ide_food_min,      130, "Food", "Cooked ide = this many minutes of warm drain (Claude's)") \
    X(eel_food_min,      150, "Food", "Cooked eel = this many minutes of warm drain: small but fat (Claude's)") \
    X(asp_food_min,      270, "Food", "Cooked asp = this many minutes of warm drain: between a pike and a salmon (Claude's)") \
    X(wels_food_min,     420, "Food", "Cooked wels = this many minutes of warm drain: the most of all (Claude's)") \
    X(roe_food_min,       60, "Food", "One salmon roe eaten raw = this many minutes of warm drain (Silver: roe can be eaten; number mine)") \
    X(raw_river_pct,      80, "Food", "River fish eaten raw: food as % of cooked (Silver: river fish can be eaten raw; number mine)") \
    X(trout_food_min,    180, "Food", "Cooked trout = this many minutes of warm drain (Silver, Dec 22: river fish feed a lot)") \
    X(burnt_food_min,      8, "Food", "Burnt fish = this many minutes of warm drain") \
    X(eat_lvl_pct,         2, "Food", "Food from eating +% per cooking level") \
    X(home_eat_pct,       75, "Food", "A fish he eats by himself at home fills this % of one eaten by hand (Silver, Dec 26: less, so it takes more fish; number Claude's)") \
    X(spoil_min,        2880, "Food", "Cooked fish goes bad after (game min)") \
    X(start_food,         80, "Food", "Food at the start of a winter (of 100)") \
    X(starve_heart_min,  720, "Food", "At 0 food, lose a heart every (game min)") \
    X(starve_back,         1, "Food", "The heart that hunger is emptying fills again by this many minutes for each fed one (Dec 25: a meal used to fill it at once; number Claude's)") \
    X(heart_regen_min,   120, "Food", "Fed and resting (bed or by the lit stove), a heart comes back every (game min) (Silver)") \
    /* stove and wood */ \
    X(stove_max_min,    1440, "Stove & wood", "Stove holds at most (game min of heat)") \
    X(hand_log_pct,      120, "Stove & wood", "A log you put in the stove at home yourself gives this % of its heat (Silver, Dec 26: a bit more; number Claude's)") \
    X(hand_fill_pct,      80, "Stove & wood", "DOWN at the stove, at home or in the tent, goes on adding logs of the same wood till it is this % full (Silver, Dec 26)") \
    X(start_stove_min,   480, "Stove & wood", "Stove heat at the start of a winter (min)") \
    X(start_logs,          2, "Stove & wood", "Spruce logs in the box at the start") \
    X(xmas_from,        1220, "Stove & wood", "The spruces wear Christmas lights from this date (month * 100 + day; Silver, Dec 30: Dec 20 to 30)") \
    X(xmas_to,          1230, "Stove & wood", "The last day of the Christmas lights on the spruces (month * 100 + day)") \
    X(tree_logs,           3, "Stove & wood", "Logs per tree") \
    X(regrow_spruce,      15, "Stove & wood", "A spruce stump grows back after (game min; Silver, Dec 26: was 30, and 60 for all trees until Dec 24, the first hour was a 50 min wait)") \
    X(regrow_pine,        25, "Stove & wood", "A pine stump grows back after (game min; Silver, Dec 26: was 45, 60 until Dec 24)") \
    X(regrow_birch,       35, "Stove & wood", "A birch stump grows back after (game min; Silver, Dec 26: was 60)") \
    X(regrow_maple,       60, "Stove & wood", "A maple stump grows back after (game min)") \
    X(chop_reach_px,      32, "Stove & wood", "A picks the nearest standing tree this near (px) and walks to it; with a treasure map in the pack only 14, as A digs on open ground (Silver, Dec 25; number Claude's)") \
    X(chop_walk_px,      360, "Stove & wood", "A tree falls: walk on to the next one of its kind this near (px), till the sled is full; 0 = stop (Silver, Dec 24; number Claude's)") \
    X(nest_one_in,       100, "Stove & wood", "A bird's nest comes down with one log in this many (Silver: 30 was too common, and 40 too on Dec 30, now that chopping is faster; number Claude's)") \
    X(nest_min,            8, "Stove & wood", "A bird's nest is gone after (game min), also while the game is off (Silver, Dec 24)") \
    X(nest_silver_pct,    10, "Stove & wood", "Bird's nest: % with 1 silver (Silver)") \
    X(nest_bones_pct,     30, "Stove & wood", "Bird's nest: % with bones (Silver)") \
    X(nest_worms_pct,     30, "Stove & wood", "Bird's nest: % with worms, the rest are empty (Silver)") \
    X(nest_map_pct,       15, "Stove & wood", "Bird's nest: % with a treasure map when you carry none, out of the empty ones (number Claude's)") \
    X(nest_pop_ms,      1000, "Stove & wood", "Bird's nest popup: A shuts it only after this long (ms), so tapping A to chop does not (number Claude's)") \
    X(bottle_one_in,      30, "Fishing", "The kirp brings up a bottle instead of the fish one bite in this many (Silver, Dec 24; number Claude's)") \
    X(bottle_map_pct,     50, "Fishing", "Bottle: % with a treasure map when you carry none, the rest have a message (Silver, Dec 24)") \
    X(fang_pop_ms,      2000, "Hunting", "Popup with the werewolf's fang: buttons don't shut it before this long (ms), as you were just shooting (number Claude's)") \
    X(note_pop_ms,      3000, "Fishing", "Bottle with a message: A shuts the popup only after this long (ms; longer for a long text), so tapping A to jig does not (number Claude's)") \
    X(map_dig_px,          5, "Stove & wood", "Treasure map: dig this near the X (px) (number Claude's)") \
    X(map_silver,          2, "Stove & wood", "Silver in a treasure chest that has silver (number Claude's)") \
    X(chest_silver_pct,   30, "Stove & wood", "Treasure chest after the hatchet, the mittens and the thermos: % with silver (Silver, Dec 24: a random chest; the odds are Claude's)") \
    X(chest_bones_pct,    25, "Stove & wood", "Treasure chest: % with bones") \
    X(chest_worms_pct,    20, "Stove & wood", "Treasure chest: % with worms") \
    X(chest_puskar_pct,   20, "Stove & wood", "Treasure chest: % with puskar, the rest have a golden lure") \
    X(chest_bones,        15, "Stove & wood", "Bones in a treasure chest (Claude's)") \
    X(chest_worms,        10, "Stove & wood", "Worms in a treasure chest (Claude's)") \
    X(chest_puskar,        2, "Stove & wood", "Bottles of puskar in a treasure chest (Claude's)") \
    X(mittens_pct,        15, "Energy", "Kalev's mittens from the treasure: outside energy drains this % slower (Silver, Dec 24)") \
    X(thermos_min,        60, "Energy", "Kalev's thermos is full again after (game min, 254 at most); a drink fills the energy (Silver, Dec 24)") \
    X(hatchet_pct,        10, "Stove & wood", "Kalev's hatchet from the treasure: the axe swings this % faster (Silver, Dec 24)") \
    X(nest_bones,          3, "Stove & wood", "Bones in a bird's nest (Claude's)") \
    X(nest_worms,          3, "Stove & wood", "Worms in a bird's nest (Claude's)") \
    X(craft_ms,         4800, "Stove & wood", "Making a thing at the workbench takes (ms, before act_speed_pct; a swing is 1200) (Silver, Dec 24: slower, was 2400; number Claude's)") \
    X(spoon_ms,         3600, "Stove & wood", "Carving a spoon lure takes (ms, before act_speed_pct; a swing is 1200) (Silver, Dec 24: slower, was 1200; number Claude's)") \
    X(spoon_keep,         10, "Stove & wood", "Carving goes on by itself till this many logs are left in the box (number Claude's)") \
    X(spoon_red_pct,       4, "Stove & wood", "Spoon lures: % red and white from maple, birch 3/4 of it, pine 1/2, spruce 1/4, the rest are bare wood; the other paints too (Dec 27, Claude's; the same from any wood for some hours, so spruce skipped the better woods)") \
    X(spoon_perch_pct,     2, "Stove & wood", "Spoon lures: % painted as a perch, from maple (Claude's; was 5)") \
    X(spoon_gold_pct,      1, "Stove & wood", "Spoon lures: % golden, from maple (Claude's)") \
    X(spoon_silver_pct,    1, "Stove & wood", "Spoon lures: % silver, from maple, only while you carry smelted silver (Silver, Dec 27; number Claude's)") \
    X(silver_per_lure,     1, "Stove & wood", "...and so much silver goes into it when it comes out (Claude's)") \
    X(lure_wood_pct,       1, "Stove & wood", "Your best spoon lure, a bare one: bites come so many % sooner for each step of its wood, spruce 1 .. maple 4 (Claude's)") \
    X(lure_red_pct,        5, "Stove & wood", "...a red and white one, of any wood (Claude's)") \
    X(lure_perch_pct,      6, "Stove & wood", "...one painted as a perch (Claude's)") \
    X(lure_gold_pct,       8, "Stove & wood", "...a golden one (Claude's)") \
    X(lure_silver_pct,    20, "Stove & wood", "...a silver one, the best (Silver, Dec 27: 20, was 10, as the silver kirp is gone)") \
    X(spoon_xp_spruce,     3, "Stove & wood", "Crafting XP for a spruce spoon lure (Claude's)") \
    X(spoon_xp_pine,       6, "Stove & wood", "Crafting XP for a pine spoon lure (Claude's)") \
    X(spoon_xp_birch,      9, "Stove & wood", "Crafting XP for a birch spoon lure (Claude's)") \
    X(spoon_xp_maple,     14, "Stove & wood", "Crafting XP for a maple spoon lure (Claude's)") \
    X(chop_lvl_pct,        4, "Stove & wood", "Chop time -% per woodcut level above the tree's") \
    X(chop_floor_pct,     40, "Stove & wood", "Chop time never below this % of base") \
    X(swing_ms,          800, "Stove & wood", "One axe swing (ms); chop times stay the same, it only swings faster") \
    X(sled_base,          10, "Stove & wood", "Sled holds this many logs (max 25 with tiers)") \
    X(sled_tier,           5, "Stove & wood", "Sled upgrade: + logs per tier") \
    X(water_ms,         1400, "Water", "Dipping a bucket in the hole takes (ms)") \
    /* bunker rooms */ \
    X(box_cap,            30, "Bunker", "Log box holds this many logs (without the woodshed; Silver, Dec 22: a bigger box, 30, was 20)") \
    X(shed_cap,           60, "Bunker", "Log box holds this many with the woodshed") \
    X(shed_step,          30, "Bunker", "Woodshed upgrade at the workbench: + logs per tier (3 tiers, the last for silver)") \
    X(cellar_cap,         60, "Bunker", "Fish cellar holds this many fish (max 250 with upgrades)") \
    X(cellar_step,        30, "Bunker", "Fish cellar upgrade at the workbench: + places per tier (3 tiers, the last for silver)") \
    X(cellar_roe_step,    25, "Bunker", "...and + places for each of the 4 tiers after those, for salmon roe (Silver, Dec 27)") \
    X(roe_per_cellar,      3, "Bunker", "Salmon roe each of those takes (Silver, Dec 27)") \
    X(pack_step,           3, "Bunker", "Pack upgrade at the workbench: + places per tier (5 tiers, max 27)") \
    X(smoke_food_pct,    125, "Bunker", "Smoked fish: food as % of cooked (never goes bad)") \
    X(smoke_per_log,       4, "Bunker", "Fish one log smokes (Silver, Dec 25: about 3 logs for the 12)") \
    X(smoke_min,          60, "Bunker", "Fish on the smoke sauna's lines is smoked after (game min; like dry_min; number Claude's)") \
    X(dry_min,            60, "Food", "Fish on the lines over the lit stove is dry after (game min; Silver, Dec 24)") \
    X(dry_max_g,         500, "Food", "Raw fish up to this many grams hang to dry, heavier ones are smoked (Silver, Dec 26: small ones dry, big ones smoke; number Claude's)") \
    X(dry_food_pct,      110, "Food", "Dried fish: food % of a cooked one (number Claude's)") \
    X(dry_xp_pct,         50, "Food", "Cooking XP for a dried fish, % of a cooked one's (number Claude's)") \
    X(hang_ms,           500, "Food", "Hanging one fish on a line, over the stove or in the smoke sauna, takes (ms, before act_speed_pct; number Claude's)") \
    X(smoke_room_pct,    100, "Bunker", "Smoke drifting in the smoke sauna: how thick (%, 0 = none)") \
    X(hatch_snow_min,     10, "View: world", "Snow on the shut hatch: the first layer after this many game min inside, each of the next 4 takes twice as long (Silver, Dec 25; number Claude's)") \
    X(shadow_max,          9, "Bunker", "The angler's shadow on the back wall: how far it moves from the lamps (px, 0 = no shadows; number Claude's)") \
    X(bones_perch,         1, "Bunker", "Bones from eating a perch (any kind, also burnt)") \
    X(bones_pike,          3, "Bunker", "Bones from eating a pike") \
    X(bones_roach,         1, "Bunker", "Bones from eating a roach") \
    X(bones_burbot,        2, "Bunker", "Bones from eating a burbot") \
    X(bones_ruff,          1, "Bunker", "Bones from eating a ruff") \
    X(bones_bream,         2, "Bunker", "Bones from eating a bream") \
    X(bones_whitefish,     1, "Bunker", "Bones from eating a whitefish (Claude's)") \
    X(bones_zander,        3, "Bunker", "Bones from eating a zander") \
    X(bones_grayling,      1, "Bunker", "Bones from eating a grayling") \
    X(bones_ide,           2, "Bunker", "Bones from eating an ide (Claude's)") \
    X(bones_eel,           1, "Bunker", "Bones from eating an eel (Claude's)") \
    X(bones_wels,          5, "Bunker", "Bones from eating a wels (Claude's)") \
    X(bones_asp,           4, "Bunker", "Bones from eating an asp (Claude's)") \
    X(bones_salmon,        4, "Bunker", "Bones from eating a salmon") \
    X(bones_trout,         2, "Bunker", "Bones from eating a trout") \
    X(still_spuds,         3, "Bunker", "Puskar: potatoes for each bottle, upgraded still too (a run also takes 1 log and a full bucket of water)") \
    X(still_min,          60, "Bunker", "Puskar: game minutes one run of the still takes, however many bottles (keeps going while closed)") \
    X(puskar_energy,     100, "Bunker", "Puskar: energy points from drinking a bottle (Silver, Dec 23: all of it; was 40)") \
    X(puskar_below,       90, "Bunker", "Puskar: with full hearts you can drink only below this much energy (so none is wasted)") \
    X(puskar_hearts,       2, "Bunker", "Puskar: hearts a bottle gives back (nothing else heals)") \
    X(puskar_auto_hp,      4, "Bunker", "Unused since Dec 20 (B is the bow now; it was: B drinks a bottle under this many hearts)") \
    X(sit_ms,           2000, "Bunker", "Stand still this long (ms) near the fire and you sit on the bench") \
    X(arrows_made,         5, "Bunker", "Bow: arrows made per craft (1 spruce + 2 bones)") \
    X(arrow_speed,       240, "Bunker", "Bow: arrow speed (px per second)") \
    X(arrow_ms,          560, "Bunker", "Bow: ms an arrow flies before it drops into the snow") \
    X(draw_ms,          1000, "Bunker", "Bow: hold A this long (ms) for a full draw = full range") \
    X(bow2_draw_ms,      600, "Bunker", "Maple bow (level 2, Silver): ms for a full draw") \
    X(arrow_loss_pct,     25, "Bunker", "Bow: % of shot arrows that break; the others stay to be picked up (Silver, Dec 23)") \
    X(bow2_speed,        330, "Bunker", "Maple bow: arrow speed (px/s); it flies as long, so further") \
    X(draw_min_pct,       60, "Bunker", "Bow: the arrow can't leave before this % of a full draw") \
    X(bones_hare,          2, "Hunting", "Bones from a hare shot with the bow") \
    X(wolf_silver,          1, "Silver", "Silver from the first wolf of a winter, smelted (0 = none; number Claude's)") \
    X(bones_wolf,          8, "Hunting", "Bones from the wolf") \
    X(bones_fox,           4, "Hunting", "Bones from the fox") \
    X(fox_arrows,          2, "Hunting", "Arrows it takes to bring the fox down") \
    X(fox_catch_pct,      45, "Hunting", "How often the fox comes up from its leap with a hare of its own in its teeth (%)") \
    X(fox_flee_px,        70, "Hunting", "The fox runs off when you come this close (px)") \
    X(fox_respawn_min,    60, "Hunting", "A new fox turns up after (game min) (Silver, Dec 21: 1 h)") \
    X(cord_fibres,          3, "Cord", "Fibres in one cord (all of this section: Dec 25, numbers Claude's)") \
    X(bow_cord,             1, "Cord", "Cords in a bow, the first one and the maple one (0 = none; Silver, Dec 25: the maple bow too)") \
    X(fibre_willow,         6, "Cord", "Fibres from the bark of the willow in the bog (Silver, Dec 25: 6, enough for both bows; was 5, first 3)") \
    X(willow_back_min,    480, "Cord", "The willow's bark can be stripped again after (game min; Silver, Dec 25: 8 h)") \
    X(fibre_ms,          4000, "Cord", "Stripping the willow takes (ms), three pulls") \
    X(nest_fibre_pct,      15, "Cord", "Bird's nest: % with fibres, out of the empty ones") \
    X(nest_fibres,          3, "Cord", "Fibres in a bird's nest") \
    X(task_bonus_every,     5, "Tasks", "The neighbour's fishing tasks (Silver, Dec 26; all of this section's numbers Claude's, the kinds and counts are TASK in game.c): every so many pays more") \
    X(task_bonus_x,         3, "Tasks", "...this many times the points") \
    X(task_big_one_in,      6, "Tasks", "One task in this many for a common fish wants a single big one") \
    X(task_big_pct,        80, "Tasks", "...at least this far (%) from the kind's smallest to its usual biggest") \
    X(task_big_pay,         5, "Tasks", "...and pays as this many of them") \
    X(task_new_lvls,       10, "Tasks", "A kind comes twice as often until you are this many levels past its own") \
    X(task_salmon_h,        3, "Tasks", "A salmon is asked for only when one swims by within this many hours, this one counted") \
    X(task_swap_pts,        3, "Tasks", "Swapping a task: one a day is free, then it takes these points") \
    X(line_pts1,           40, "Tasks", "Strong line, 1st step: points") \
    X(line_pts2,           90, "Tasks", "...the 2nd") \
    X(line_pts3,          160, "Tasks", "...the 3rd") \
    X(line_pull_pct,        8, "Tasks", "Strong line: each step makes the pull meter fill this % slower") \
    X(line_hold_pct,        8, "Tasks", "...and takes this off the river lines' chance to get away") \
    X(silver_pts,          30, "Tasks", "1 silver from the neighbour, once you have killed a wolf: points") \
    X(net_lv,              12, "Net", "Fishing level for the net (all of this section: Dec 25, numbers Claude's)") \
    X(net_cord,             6, "Net", "Cords in the net") \
    X(pack_cord,            2, "Cord", "Cords in the straps of the 3rd and the 4th pack upgrade, each (Dec 26; number Claude's)") \
    X(net_every_min,       30, "Net", "The net catches one after (game min), also with the game closed (Silver, Dec 27: 30, like the longline; was 90)") \
    X(net_hold,            12, "Net", "Fish the net holds until you lift it (was 8)") \
    X(net_span,           112, "Net", "The net's or the longline's two holes are at most this far apart (px; hole_gap at least; Silver, Dec 27: a bit further, was 80)") \
    X(long_lv,              8, "Longline", "Fishing level for the longline (Silver, Dec 27: between the und and the net; numbers Claude's)") \
    X(long_cord,            3, "Longline", "Cords in the longline") \
    X(long_hooks,           6, "Longline", "Its hooks, a fish each (Silver, Dec 27: 6; 8 at most, Save.on_hook)") \
    X(long_every_min,      30, "Longline", "It catches one after (game min; Silver, Dec 27), also with the game closed, while a hook has bait") \
    X(net_white_pct,       30, "Net", "% of the net's fish that are whitefish") \
    X(net_big_pct,         30, "Net", "% of the net's fish that are pike, burbot or zander, the rest small lake fish") \
    X(net_roach_pct,       40, "Net", "The net's small lake fish: % roach of what the three below leave, the rest perch (the odds the kirp had before its depths)") \
    X(net_ruff_pct,        15, "Net", "...% ruff") \
    X(net_ide_pct,          4, "Net", "...% ide") \
    X(net_bream_pct,        3, "Net", "...% bream") \
    X(net_bream_far_pct,   10, "Net", "...% bream on the far ice") \
    X(net_xp_pct,          50, "Net", "Fishing XP for a fish from the net, % of one you caught yourself") \
    X(ore_pieces,          3, "Silver", "Pieces of ore in the silver veins in the bear's cave") \
    X(ore_regrow_min,    120, "Silver", "Mined out veins have silver again after (game min; Silver, Dec 23: 2 h, was a day)") \
    X(mine_ms,         10400, "Silver", "Breaking off one piece of ore takes (ms, before act_speed_pct) (Silver, Dec 23: longer, was 2400)") \
    X(iron_back_min,     240, "Bog iron", "A lump of bog iron dug up is there again after (game min; Claude's number)") \
    X(iron_ms,          4200, "Bog iron", "Digging up a lump of bog iron takes (ms), three spadefuls (Claude's number)") \
    X(smith_pine,         12, "Smithy", "Digging the smithy: pine logs (all of this section: Dec 30, numbers Claude's)") \
    X(smith_birch,        10, "Smithy", "Digging the smithy: birch logs") \
    X(smelt_ore,           1, "Smithy", "Bog iron in one iron (Silver, Dec 30: each ore gives one iron; was 3)") \
    X(smelt_logs,          2, "Smithy", "Logs to smelt one iron, any wood") \
    X(smelt_min,          60, "Smithy", "One iron takes (game min), also with the game off") \
    X(smelt_max,           6, "Smithy", "Irons the furnace takes in a row") \
    X(smelt_sil_logs,      1, "Smithy", "Logs to smelt one piece of silver ore") \
    X(smelt_sil_min,      10, "Smithy", "One silver takes (game min); the silver goes first") \
    X(smelt_xp,           40, "Smithy", "Smithing XP for each iron smelted, when you take it") \
    X(smelt_sil_xp,       20, "Smithy", "...and for each silver") \
    X(forge_ms,         5040, "Smithy", "Forging takes (ms), six blows") \
    X(heads_iron,          1, "Smithy", "Iron for a batch of arrowheads") \
    X(heads_made,         10, "Smithy", "Arrowheads in a batch") \
    X(arrow_iron_pct,     10, "Smithy", "% of shot arrows with an iron head that break, and the head with them (arrow_loss_pct without)") \
    X(auger_iron,          3, "Smithy", "Iron for the ice auger") \
    X(drill_ms,         4000, "Smithy", "Drilling a hole takes (ms, before act_speed_pct) without the ice auger: 3.1 s on screen (Silver, Dec 30: slower, was 1760, 1.35 s; number Claude's)") \
    X(auger_pct,          22, "Smithy", "With it a hole takes this % of the time: 0.7 s, as when drill_ms was 1760 and this 50") \
    X(spade_iron,          4, "Smithy", "Iron for the spade") \
    X(spade_ore,           1, "Smithy", "With it so much more bog iron from each lump") \
    X(sled3_iron,          3, "Smithy", "Iron for the sled's 3rd upgrade (forged since Dec 30, Silver; how much iron is Claude's)") \
    X(sled4_iron,          5, "Smithy", "...and the 4th (it took 6 silver too until Dec 30; Silver: too much)") \
    X(plate_iron,          8, "Smithy", "Iron for the stove plate") \
    X(plate_pct,          15, "Smithy", "With it the logs in the stove at home burn this % longer") \
    X(silver_per_tips,     1, "Silver", "Silver one batch of arrowheads takes") \
    X(silver_tips,        10, "Silver", "Plain arrows one batch tips with silver, fewer if you have fewer (each fells a wolf; Silver, Dec 23: 10, was 3)") \
    X(silver_per_store,    3, "Silver", "Silver the last fish cellar and woodshed upgrades take, each (Silver, Dec 23; number Claude's)") \
    X(axe1_lv,             8, "Axe", "Woodcutting level for the spruce axe (the axes: Silver, Dec 26, an idea from RuneScape; numbers Claude's)") \
    X(axe2_lv,            13, "Axe", "...the pine axe") \
    X(axe3_lv,            18, "Axe", "...the birch axe") \
    X(axe4_lv,            23, "Axe", "...the maple axe") \
    X(axe5_lv,            28, "Axe", "...the silver axe") \
    X(axe1_iron,           1, "Axe", "Iron the spruce axe takes (the axes are forged since Dec 30, Silver; how much iron is Claude's)") \
    X(axe2_iron,           1, "Axe", "...the pine axe") \
    X(axe3_iron,           2, "Axe", "...the birch axe") \
    X(axe4_iron,           4, "Axe", "...the maple axe; the silver one takes silver") \
    X(axe_fast_pct,        8, "Axe", "Each axe swings this % faster, on top of Kalev's hatchet") \
    X(axe_log_pct,         8, "Axe", "Each axe adds this % chance that a log comes with another one, with its XP") \
    X(silver_per_axe,      4, "Silver", "Silver the silver axe takes") \
    X(silver_per_pack,     4, "Silver", "Silver the last pack upgrade takes (Dec 26; number Claude's)") \
    X(wolf_arrows,         3, "Hunting", "Arrows it takes to bring the wolf down") \
    X(hare_flee_px,       56, "Hunting", "A hare bolts when you come this close (px)") \
    X(wolf_stare_px,     100, "Hunting", "The wolf stops and stares when you are this close (px)") \
    X(wolf_charge,       120, "Hunting", "A hit wolf charges you at this speed (px/s; you walk ~86)") \
    X(wolf_bite_ms,     1000, "Hunting", "A wolf at your side bites every ms (each bite -1 heart) (Silver, Dec 23: a little slower; was 800)") \
    X(wolf_give_px,      250, "Hunting", "The angry wolf gives up when you are this far, or underground (px)") \
    X(dark_lvl,          150, "Hunting", "Dark forest: how much darker (64 = one shade, max 192)") \
    X(night_pct,          30, "Hunting", "Darkest forest: how much of its brightness a thing keeps out of the light (%) (Silver, Dec 26: you see just a little; number Claude's)") \
    X(black_fish_pct,     62, "Hunting", "The black river: how much of its brightness a fish keeps out of the headlamp (%) (Silver, Dec 26: better looking; number Claude's)") \
    X(lamp_pct,           80, "Hunting", "Darkest forest: how bright the headlamp is (%) (Silver, Dec 26: just a little more than without; number Claude's)") \
    X(lamp_px,           124, "Hunting", "Darkest forest: the headlamp's beam reaches this far ahead where it begins (px; number Claude's)") \
    X(lamp_deep_px,       84, "Hunting", "...and this far from 700 px in (px; number Claude's)") \
    X(bear_arrows,         8, "Hunting", "Arrows it takes to bring the cave bear down (Silver, Dec 25: 8, was 10), with iron heads (Silver, Dec 30; without they bounce off)") \
    X(bear_silver_pts,     3, "Hunting", "...a silver arrow counts as this many (Silver, Dec 23: 3, so 3 of them)") \
    X(bones_bear,         10, "Hunting", "Bones from the cave bear (Silver: 10)") \
    X(bear_bait,            3, "Hunting", "Fish to lay before the den until the cave bear wakes and comes out (0 = it is always out; number Claude's)") \
    X(bear_wake_ms,      4000, "Hunting", "...and it comes this long after the last one: time to back off (ms; number Claude's)") \
    X(bear_speed,         18, "Hunting", "The cave bear pads about at (px/s)") \
    X(bear_charge,        70, "Hunting", "An angry bear comes at you at (px/s; you walk ~86) (Silver, Dec 23: faster now that you can run, was 40)") \
    X(run_pct,           132, "Hunting", "Three quick taps left or right: you run at this % of walking speed (Silver, Dec 23; Dec 26 10% faster, was 120)") \
    X(run_ski_pct,       138, "Hunting", "The same on skis: at this % of skiing speed (Silver, Dec 23; Dec 26 10% faster, was 125)") \
    X(run_energy,          6, "Hunting", "Running takes this many energy points a second (Silver, Dec 23: fast, but 8 was a bit much)") \
    X(run_stop,           20, "Hunting", "Running stops at this much energy, you walk on (Silver, Dec 23); below energy_tired the walk is slower too") \
    X(bear_swipe_ms,    1400, "Hunting", "A bear at your side swipes every ms (each swipe -1 heart)") \
    X(bear_notice_px,    120, "Hunting", "The bear smells you in the cave this close and comes (px)") \
    X(were_arrows,         13, "Hunting", "Silver arrows it takes to bring the werewolf down (Silver, Dec 25: 13, was 5; the other were_ numbers: Dec 25, Claude's)") \
    X(were_charge,         95, "Hunting", "The werewolf comes at you at (px/s; you walk ~86 and run ~113; was 80)") \
    X(were_hurt_ms,       250, "Hunting", "A silver arrow stops the werewolf this long (ms; was 500, and quick shots kept it from ever reaching you)") \
    X(were_swipe_ms,     1200, "Hunting", "A werewolf at your side claws every ms (each time -1 heart)") \
    X(were_speed,         18, "Hunting", "Once out, the werewolf prowls the cave at (px/s), as the bear does (Silver, Dec 25; the number is the bear's)") \
    X(were_turn_pct,      25, "Hunting", "Roaming the whole cave (once hit or killed), the werewolf turns back after this % of its stops, else it walks on (number Claude's)") \
    X(were_notice_px,    120, "Hunting", "The prowling werewolf comes for you this close in the cave (px; the bear's; was 180, when it waited in the den)") \
    X(were_wake_ms,      4000, "Hunting", "It comes out of its burrow this long after the salmon is laid (ms)") \
    X(bones_were,          20, "Hunting", "Bones from the werewolf") \
    X(bear_give_px,      300, "Hunting", "The angry bear gives up when you are this far or out of the cave (px)") \
    X(bear_respawn_min,  240, "Hunting", "A new bear moves into the cave after (game min) (Silver, Dec 21: 4 h)") \
    X(were_respawn_min,  480, "Hunting", "The werewolf is back in the cave this long after you kill it, with no salmon (game min, at most 1020) (Silver, Dec 25: 8 h)") \
    X(hare_respawn_min,   60, "Hunting", "A new hare turns up after (game min) (Silver, Dec 21: 1 h)") \
    X(wolf_respawn_min,   60, "Hunting", "The wolf comes back after (game min) (Silver, Dec 21: 1 h)") \
    X(body_min,           10, "Hunting", "What you shot lies in the snow this long (game min)") \
    X(dig_confirm_ms,   4000, "Bunker", "Dig face: second A within this many ms starts digging") \
    X(dig_anim_ms,      4200, "Bunker", "Digging a room: the dig face moves through the soil this long (ms)") \
    X(dig_box_top,        66, "Bunker", "Outline of the next room to dig: top picture row") \
    X(dig_box_bot,       153, "Bunker", "Outline of the next room to dig: bottom picture row") \
    X(flicker_pct,       100, "Bunker", "Lamp and fire flicker strength (%, 0 = steady)") \
    /* potatoes in the bog (v13, Silver): they grow by themselves, compost for more (Dec 25; it was bones), dig up */ \
    X(potato_grow_min,   360, "Potatoes", "Wild potato plants are ripe after (game min), then grow again") \
    X(potato_yield,        2, "Potatoes", "Potatoes dug up from a plant") \
    X(potato_fed_yield,    4, "Potatoes", "Potatoes dug up when it got compost (Silver, Dec 30: a bit fewer, as they ripen sooner; was 5; number Claude's)") \
    X(potato_meal_yield,   8, "Potatoes", "Potatoes dug up when its compost had bone meal in it (Silver, Dec 26: a stronger fertilizer; its numbers are Claude's)") \
    X(potato_fed_min,    240, "Potatoes", "With compost, bone meal in it or not, it is ripe after this (game min) (Silver, Dec 30: as fast as bog iron is back, iron_back_min)") \
    X(potato_food_min,    45, "Potatoes", "Baked potato = this many minutes of warm drain") \
    X(cook_potato_xp,      4, "Potatoes", "Cooking XP for baking a potato") \
    /* the compost pile in the bog (Silver, Dec 23: worms that make the kirp fast; 5 a pile and 1 h are Silver's numbers) */ \
    X(worm_dig,            5, "Fishing", "Worms in the compost pile for its bones, and for every fish (Silver, Dec 26: any number of fish)") \
    X(compost_bones,       5, "Fishing", "Bones the empty compost pile takes, or fish instead (Silver, Dec 25: it needs food like the worm room; number as there)") \
    X(meal_worms,         10, "Fishing", "Fat worms from a bag of bone meal, in the compost pile or the worm bed (Silver, Dec 26; numbers Claude's)") \
    X(fat_tries,           2, "Fishing", "Kirp with a fat worm: the fish's size is rolled this many times more, and the biggest counts") \
    X(fat_trophy_x,        2, "Fishing", "...and trophy fish come this many times as often") \
    X(spread_ms,        5200, "Fishing", "Digging out the compost pile (ms): four spadefuls on the potatoes, the worms on the way") \
    X(worm_back_min,      60, "Fishing", "The compost pile's worms are there this long after it was last fed (game min)") \
    X(worm_ms,           630, "Fishing", "Taking the grown worms out of the worm bed (ms)") \
    X(wfeed_ms,         1150, "Fishing", "Feeding the worm bed (ms; Silver, Dec 27; was 660)") \
    X(worm_pct,           50, "Fishing", "Kirp with a worm: bites come this % sooner, instead of the lure's bonus") \
    /* cooking */ \
    X(burn_start_pct10, 350, "Cooking", "Burn chance at cooking lv 1 (tenths of %)") \
    X(burn_lvl_pct10,    34, "Cooking", "Burn chance -tenths of % per cooking level") \
    X(burn_floor_pct,     5, "Cooking", "Burn chance stops falling here (%)...") \
    X(burn_zero_lv,      25, "Cooking", "...and goes down again, 1 % every 3 levels, to nothing at this Cooking level (Dec 26, Claude's)") \
    X(cook_perch_xp,     12, "Cooking", "Cooking XP for a perch") \
    X(cook_pike_xp,      30, "Cooking", "Cooking XP for a pike") \
    X(cook_roach_xp,      10, "Cooking", "Cooking XP for a roach") \
    X(cook_burbot_xp,     24, "Cooking", "Cooking XP for a burbot") \
    X(cook_ruff_xp,        8, "Cooking", "Cooking XP for a ruff") \
    X(cook_bream_xp,      20, "Cooking", "Cooking XP for a bream") \
    X(cook_whitefish_xp,  16, "Cooking", "Cooking XP for a whitefish (Claude's)") \
    X(cook_zander_xp,     26, "Cooking", "Cooking XP for a zander") \
    X(cook_grayling_xp,   14, "Cooking", "Cooking XP for a grayling") \
    X(cook_ide_xp,        18, "Cooking", "Cooking XP for an ide (Claude's)") \
    X(cook_eel_xp,        22, "Cooking", "Cooking XP for an eel (Claude's)") \
    X(cook_wels_xp,       50, "Cooking", "Cooking XP for a wels (Claude's)") \
    X(cook_asp_xp,        34, "Cooking", "Cooking XP for an asp (Claude's)") \
    X(cook_salmon_xp,     40, "Cooking", "Cooking XP for a salmon") \
    X(cook_trout_xp,     18, "Cooking", "Cooking XP for a trout") \
    X(cook_burnt_xp,      2, "Cooking", "Cooking XP for burning one") \
    /* skills and player */ \
    X(lvl_xp,             12, "Skills", "Level curve: XP for level L is lvl_xp * (L-1)^2") \
    X(max_lvl,            33, "Skills", "Highest skill level (Silver, Dec 23: 33, was 30)") \
    X(walk_speed,         23, "Skills", "Walk speed (1/256 px per ms; 23 = ~90 px/s; the walk animation keeps step)") \
    X(skis_pct,          150, "Skills", "Skis (Silver: of maple): walking speed on snow and ice, % of walking") \
    X(double_tap_ms,     300, "Skills", "Two taps within this many ms: left/right walk on by itself") \
    X(cook_ms,          5440, "Cooking", "Cooking one fish takes (ms, before act_speed_pct; the animation is 1360 a round) (Silver, Dec 24: slower, was 2720; number Claude's)") \
    X(spam_ms,           450, "Skills", "Tap A over and over while chopping or jigging: each tap keeps the work fast this long (ms) (Silver, Dec 21)") \
    X(hold_ms,            250, "Skills", "...and A held longer than this (ms) works as fast as tapping (Silver, Dec 26)") \
    X(chop_spam_pct,     200, "Skills", "...chopping runs at this % speed while you keep tapping (was double tap, ~2x)") \
    X(jig_spam_pct,      200, "Skills", "...the river jig works at this % speed while you keep tapping (Silver, Dec 22: too fast, was 300)") \
    X(jig_spam_lake_pct, 140, "Skills", "...and the lake's, whose wait is shorter since Dec 26: tapped it is as fast as before") \
    X(mine_spam_pct,     200, "Skills", "...mining silver runs at this % speed while you keep tapping (Silver, Dec 25; the number is the chopping's)") \
    X(act_speed_pct,     130, "Skills", "Actions (drill, set line, land, cook, climb, eat...) play at this % speed (Silver, Dec 21: 100 laggy, 160 a bit too fast)") \
    X(under_pct,          35, "Fishing", "A catch in the lowest this % of its kind's usual sizes is undersized (Silver, Dec 26; number Claude's)") \
    X(respect_every,       3, "Fishing", "This many undersized fish let go bring nature's thanks (a secret; Silver, Dec 26, number Claude's)") \
    X(thanks_tries,        2, "Fishing", "...the next thanks_fish fish landed roll their size this many times more and keep the biggest") \
    X(thanks_fish,         5, "Fishing", "...so many fish (Silver: 5 catches)") \
    X(flop_ms,           2400, "Skills", "A landed fish is heaved out and flops on the ice this long (ms, before act_speed_pct and land_time_pct) (Silver, Dec 27: longer; it was 880; number Claude's)") \
    X(flop_speed_pct,     125, "Skills", "...and it flops at this % speed in that time: faster, not shorter (Silver, Dec 27; number Claude's)") \
    X(keep_ms,           3500, "Skills", "The catch is held up this long (ms) for you to keep it (A, or nothing) or let it go (B) (Silver, Dec 26: 5 seconds, Dec 27: a bit shorter; number Claude's)") \
    X(keep_mid_ms,       1800, "Skills", "The same for a usual catch: not undersized, oversized or a record (Silver, Dec 26: goes away faster, Dec 27: a bit shorter still, was 2500; number Claude's)") \
    X(land_time_pct,     115, "Skills", "Landing a fish (reeling in, the flop, holding it up) takes this % of the time it would at act_speed_pct (Silver, Dec 25: a tiny bit slower; number Claude's)") \
    /* view: how the 240-row world picture sits on the screen (no game rules) */ \
    X(view_lift,          30, "View: world", "World moved down by (px); the gap on top is new night sky") \
    X(view_cut_y,        102, "View: world", "Picture row where the cut starts (bunker interior is rows 70-153)") \
    X(view_cut_h,         24, "View: world", "Picture rows cut out there: lower bunker, shallower lake") \
    X(view_sky_fade,      16, "View: world", "New sky: rows from the picture's blue to plain black") \
    /* top bar (screen px) */ \
    X(hud_h,              16, "View: top bar", "Top bar height") \
    X(hud_line,            2, "View: top bar", "Line under the top bar (px thick)") \
    X(hud_y,               5, "View: top bar", "Hearts, icons and bars: top row") \
    X(hud_hearts_x,        6, "View: top bar", "First heart x (hearts are 9 px apart)") \
    X(hud_food_x,         52, "View: top bar", "Food icon x (its bar starts 11 px right)") \
    X(hud_food_w,         28, "View: top bar", "Food bar width") \
    X(hud_stove_x,        94, "View: top bar", "Flame icon x (its bar starts 10 px right)") \
    X(hud_stove_w,        28, "View: top bar", "Stove bar width") \
    X(hud_energy_x,     135, "View: top bar", "Energy bolt x (its bar starts 8 px right)") \
    X(hud_energy_w,      28, "View: top bar", "Energy bar width") \
    X(hud_bar_h,           7, "View: top bar", "Food and stove bar height") \
    /* land panel: woods only (screen px) */ \
    X(panel_x,            10, "View: land panel", "Panel left edge") \
    X(panel_y,           172, "View: land panel", "Panel top on the surface") \
    X(panel_under_dy,      4, "View: land panel", "In the bunker the panel is this much higher") \
    X(panel_w,           300, "View: land panel", "Panel width") \
    X(panel_h,            44, "View: land panel", "Panel height") \
    X(panel_pad,           8, "View: land panel", "Inner margin left and right (text and bar)") \
    X(panel_title_dy,      7, "View: land panel", "Title row: px below the panel top") \
    X(panel_bar_dy,       18, "View: land panel", "Progress bar: px below the panel top") \
    X(panel_bar_h,         6, "View: land panel", "Progress bar height") \
    X(panel_row_dy,       29, "View: land panel", "Bottom text row: px below the panel top") \
    /* other screen text and boxes */ \
    X(hole_box_dy,         6, "View: boxes & text", "Line timer box: px below the bait") \
    X(hole_box_y,         75, "View: boxes & text", "LEFT / OUT box top (picture row)") \
    X(fish_px_m,          76, "View: boxes & text", "Fish under the ice: px to a metre of fish, the same for every kind (Silver, Dec 26: true sizes; number Claude's)") \
    X(fish_big_px,        76, "View: boxes & text", "Fish under the ice: true sizes up to this many px (a metre); of what is over it only fish_big_pct % is drawn, or a wels fills the river (Silver, Dec 29: true proportions, the pike was too small; was 34; number Claude's)") \
    X(fish_big_pct,       50, "View: boxes & text", "...this %; 100 = true sizes") \
    X(bait_fish_pct,      75, "View: boxes & text", "The small fish on a baited line: % of its swimming size (Silver, Dec 23: a bit smaller; was 100)") \
    X(pop_y,              12, "View: boxes & text", "Floating +XP text start, surface (picture row)") \
    X(pop_ms,           1200, "View: boxes & text", "Floating +XP text shows this long (ms) (Silver, Dec 21: 2400 and 1500 too slow)") \
    X(pop_rise,          18, "View: boxes & text", "...and rises this many px, fast first then slowing (Silver: smoother)") \
    X(pop_card_dy,        30, "View: boxes & text", "...this many px lower and beside you while the catch card is up, or it hides the text (number Claude's)") \
    X(pop_y_under,       102, "View: boxes & text", "Floating +XP text start, bunker (picture row)") \
    X(banner_y,           26, "View: boxes & text", "Level-up banner top (screen px)") \
    X(foot_h,             16, "View: boxes & text", "Bottom message bar height (screen px)") \
    X(foot_scroll,        24, "View: boxes & text", "A message too long for the bottom bar scrolls this many px a second (Silver, Dec 23: slowly; number Claude's)") \
    X(foot_hold_ms,     1500, "View: boxes & text", "...and rests this long at its start and at its end (ms)")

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
