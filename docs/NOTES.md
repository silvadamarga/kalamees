# Kalamees developer notes

The running design and code log: every system, its numbers and why. For an overview start with the [README](../README.md).

How to play: [GUIDE.md](../GUIDE.md).
Wiki for players (Silver, Dec 22; Estonian and English, linked under the game): text in web/wiki.et.html and web/wiki.en.html, page style in web/wiki.html, built by
tools/wiki.py into build/wiki.html and build/wiki-en.html (its tech tree is drawn by tools/techtree.py from the same numbers). The link follows the game's language. Numbers, tables and pictures in {{...}} come from src/tune.h, src/game.c and art/png at build time, so only
new systems and changed rules need a text edit there, in both languages.
Play in the browser: https://antifire.quest/ (since Dec 29, 2026; before that https://silvadamarga.github.io/kalamees/).
The old address (Silver, Dec 29): .github/workflows/pages.yml publishes web/moved.html there instead of the game. A browser keeps a save per address, so that page sends the newest save to the online
backup, reads it back, and links to https://antifire.quest/#winter=CODE, where the winter goes on under the same player id. A save on the server that is as new or newer is left alone: a player may
have moved already. Without a winter the page goes straight to the new address. Nothing is deleted here. /staging/ stays on GitHub.

One game core in portable C, two thin platform layers.

```
src/platform.h     the platform API (buttons, ms clock, unix clock, present, save/load, tone)
src/game.c         the whole game: rules, timers, skills, UI, drawing
src/ui.inc         the wooden interface: bars, frames, key caps and the pack (included in game.c)
src/fish.inc       live fish; src/catch.inc the rod, the bite and the landing (both included in game.c)
src/tune.h         tuning numbers (const on the device, live-editable in the dev build)
src/dev.inc        dev build hooks for the dashboard (-DKALAMEES_DEV only)
src/gfx.c/.h       320x240 frame of palette indices, sprite/text drawing
src/assets.c/.h    GENERATED art + font (python3 art/export.py)
art/png/           source pictures (from kalamees-art scripts and the design canvas)
art/scripts/       Python (numpy/Pillow) scripts that drew the pictures
art/export.py      PNG -> 8-bit palette, RLE sprites, LZSS for world/starved screens
art/ideas.py       graphics ideas -> art/ideas/ (Graphics tab in the dev dashboard)
web/               browser layer (online records: a Supabase table, see "Online records") (WebAssembly via plain clang) + page shell
dev/               test/tuning dashboard page (see "Dev dashboard")
gw/                Game & Watch layer for retro-go (see "Game & Watch" below)
tools/             inline_html.py (single-file page), sim.mjs + topng.py (headless test), bot.mjs (a bot plays the early game)
tests/             run.sh: old saves, random play, the built wasm (see "Tests")
build_web.sh       builds build/index.html
build_dev.sh       builds build/dev.wasm + build/dev.html (the dashboard)
```

Rules the core follows so the port stays easy: no malloc, no libc, integer maths only,
fixed-size state, one save struct (~490 bytes). Time: one game minute = 60 s of the
device clock; everything keeps running while the game is off and fast-forwards on start.
Fishing (Silver's check-in pace): set lines are timed in real seconds, perch 20 min, pike 48 min (40 until Dec 23, Silver: a bit slower; the 20 % is Claude's) at level 1
(-4% per level). Jigging: DOWN at an empty hole, stay there, a perch in ~1 min; any button or moving stops it
(not saved). All pace and balance numbers are in src/tune.h (one line each); trees and recipes are the
TREE and RECIPE tables in src/game.c. The dev dashboard (below) changes them live.
A hole gives 10 fish (8 until Dec 23, Silver), then is fished out for 1 h. Cooked perch = 1 h of food (pike 80 points, burnt 15 min).
Trees give 3 logs: spruce (WC 1) 10-20 s, 45 min heat; pine (WC 10) 10-20 s, 66 min; birch (WC 15) ~30 s, 90 min (Dec 18: 15/22/30 min a log).
Faster start (Silver, Dec 26): stumps grow back in 15 min (spruce, was 30), 25 (pine, was 45) and 35 (birch, was 60), maple still 60; a hooked fish waits 26 h (Silver okayed it: with 10 h, for a few hours that day, bots playing 30 min once a day never landed a big fish off a line; 3 h before). A net's fish never get away; it is full after 6 h.
The bots showed why: after the first 4 minutes there was nothing to build until Woodcutting 10, about 1 h away, and with breaks of 4 h every fish on a line was gone. The times are Claude's.
World: the bog (0-1120, from BOG_OLD 640 on the one there was before Dec 30) | mixed woods (1120-1440) | the river (1440-1760) | old forest (1760-2400) |
deep woods (2400-3040) | the picture (3040-4396) | far ice (4396-5036, then the dark forest to 5996 and the darkest forest to 7596, with the black river from 6636; the biggest fish). The western ones are the
deep-woods soil with their own 320x56 sky-and-treeline band on top (band_mix/old/river.png from art/scripts/west.py; the bog's is 1120x56, from raba.py,
about 30 KB together): old forest = giant snowy spruces in front of a moonlit blue forest, spruce and pine to chop;
mixed woods = white birches among dark spruces, spruce and birch to chop; the bog = open raised bog with stunted
pines and dwarf birches, a watchtower, pools and a tilled patch, only birch to chop (Silver).
Since v12 the bog has NO SNOW (Silver: for growing potatoes later): green moss, birches with leaves (tree_birch_bog.png).
Larger bog, worms (Silver, Dec 23, save v40): 160 px went in at x 216, right after the potato field (which
stays as it was), in the old bog's own style (west.py); everything east moved, migrate() shifts px and holes. The numbers in
the older migration steps are the layout of their time, so they are literals. Why no snow: the peat is warm.
Until Dec 30 veins of lava glowed in the soil here and were the reason (u_lava, draw_lava_light, tune lava_glow); Silver had them removed ("get rid of the old lava"). The ground is one mossy, uneven surface with
the pools set into it (Silver: no planks; the boardwalk is gone).
The open raba (Silver, Dec 30: "bog should be expanded further", "with more estonian raba visuals", free hand over the whole area; the details are Claude's; save v56): 640 px (BOG_OLD) went in
west of everything, and all the bog was painted again. art/hd/raba.py is the painter: band() is the picture's rows 0-55 and bed() what lies under them, the EXTRA X_BOGBED, which hd_under
draws like the river's bed. In Low detail all of it is drawn by hand at its own size (Silver, Dec 30): art/scripts/raba.py makes band_bog.png and the peat under it, bed_bog.png and bed_bog_low.png, with everything where High detail has it; bog_mist and bog_wisp in game.c are its fog and will-o'-the-wisp. The horizon lies low behind the path (HOR), so the open bog itself shows (Silver: "make the bog landscape
more visible"): ridges and hollows of moss, far pools, crooked pines smaller the farther off, wooded islands at the edge.
One bog from end to end (Silver, Dec 30: "make the bog less colorful and make the old and new bog more uniform single bog area", yes to a mock): faded straw, grey olive and a little russet, the same mix everywhere, the willow's leaves too
(things.py), and dark pools. Under all of it pale, brown and black peat with stumps in it, the old lake's mud and banded clay (viirsavi), which rise and end at the mixed woods. For a few hours that day the old bog was a dry sandy island in it (rabasaar), and the moss red, orange and green.
The far pools and the frog's are holes in the band: src/hd_raba.inc mirrors the sky of the moment in them. Its fog (raba_fog, Silver: "add fog to the bog") lies there in every weather, in banks of three flat tones: three
behind you, one before your boots; thickest in fog, thaw and low pressure, torn in wind and storm. A will-o'-the-wisp (virvatuli) shows now and then in fog, thaw and moonlight.
Lumps of bog iron lie in the ground, each one alone and far from the next (Silver: nests of them were "way too crowded and ugly"). The deep ones (raba.py ORE) are painted and only to look at.
Six more lie just under the moss and can be dug up (Silver, Dec 30: "add a few more close to surface iron balls and add dig option and animation to gather the ore"; save v57, the numbers are Claude's): IRON_X in game.c, IRON in raba.py, which
keeps the ground flat over them. A walks to 15 px beside the lump (iron_act, R.chop_to TO_IRON + which) and digs (ACT_IRON, anim 'dig', iron_ms 4200): three spadefuls, the pit and its heap grow with each (a_iron_pit, things.py), then he holds the lump up.
B stops it and nothing is dug. One lump gives one ore (Save.iron); it leaves a bare patch (the pit's 4th frame) and is there again after iron_back_min 240 (iron_wait). It is for the smithy (below), and since
that can store it, a beast takes what you carry (beast_got_you).
Pools cut open before the path were tried and dropped (Silver: "get rid of the hole things"); keep the bog sparse. Everything else moved 640 px east: migrate() shifts px, holes and the arrows lying about.
The sled stays outside (Silver, Dec 30: "the sled should be left behind when the player enters swamp"): draw only, nothing saved. sled_left() holds it at SLED_STOP (MIX_X + 44, between the first two trees of the mixed woods, so he
doesn't stand on it while chopping them) whenever its place behind him would be further west; walking out he passes it and it follows again. Birch cut in the bog still goes on it (Claude's choice: carrying logs by hand would be a new rule).
A frog (Silver, Dec 23; art/scripts/frog.py) sits at FROG_X by its pool, croaks, leaps in when you come within 34 px and
climbs out once you are 64 px away. Only to look at, not saved. The one asleep in the soil (u_frog) stays.
Compost pile, 54 px, middle at COMPOST_X (BOG_OLD + 246): A digs it all out (ACT_SPREAD, anim 'dig', spread_ms 5200; until Dec 25 worm after worm), and
it can't be stopped. worm_dig 5 a pile (Silver); it shrinks a step per spadeful (compost.png, draw_compost; WORM_AT is in compost.py and game.c). Save.worms (carried), heap (in the pile), worm_out. Since Dec 25 (Silver:
needs bones or fish like the worm room) a dug out pile stays empty (compost_empty: no heap) until compost_feed: A gives compost_bones 5, UP opens the pack for one fish
(heap_fish, through the worm bed's wbed_up and wbed_give), any fish 5 worms. Since Dec 26 (Silver: more fish for extra worms) it takes fish after fish until the worms are there, worm_dig for each (bones only when empty: Claude's); the pack stays open. worm_out is the minute it was last fed, all ready worm_back_min 60 later; a new winter's pile is full (Claude's).
One animation for the worms and the potatoes (Silver): four spadefuls, each (spread_dig) has its share of the worms, 1, 1, 1 and 2, and sets Plot.fed on one plant, ripe ones too. spread_at says where he is;
plot_fed hides the compost while it is in the air. Closed halfway, A digs out what is left and all four plants get theirs.
A pile of any size is four spadefuls: each takes heap / the spadefuls left.
More worms (Silver, Dec 26, save v49; they were bytes, 99 carried and 25 in the bed): 999 carried (WORMS_MAX; from the pile the rest are lost, in the bed they stay), any number in the pile and the bed. worms, heap, wbed, wgrow and wfed are 16 bits at the end of Save, the old bytes (worms8, wbed8 ...) are only read to move them.
They don't go bad (tried and dropped the same day, Silver). The kirp
takes a worm by itself when you have one (R.jig_worm): bites come worm_pct (50) % sooner, instead of the lure's bonus, not on
top of it; without worms it is the lure as before. The bite takes the worm, stopping early keeps it. The 50 % is Claude's.
How the kirps look (Silver, Dec 23; the old spoon is gone): kirp.png, a frame each (art/scripts/kirps.py, kirp_look): willow
leaf to start with, BLOODWORM JIG a gold bead with red tails, SILVER MINNOW a small fish. The
neighbour's lure shows in its own water (frames 1, 4 and 5 of kirp.png were the silver kirp's, not used since Dec 27); the lure's bonus counts all the same. A carved spoon lure goes in the willow leaf's place, or above the others (draw_line_lure). A worm on the hook hides them: anim 'bait', the compost worm wriggling.
Potatoes (v13, Silver: they grow wild in the bog, no seeds; compost for more): 4 wild plants on the bog field at
x BOG_OLD + 158/174/190/206 (art/scripts/potato.py: mound, sprout, leafy, flowering, ripe + a compost overlay). They grow by
themselves to ripe in 6 h of game time (also while the game is off) and start again after you dig them up.
With compost (Plot.fed 1, from the pile; 2 bones a plant until Dec 25) 4 potatoes instead of 2 (5 until Dec 30), with bone meal in it (Plot.fed 2) 8. Fed, either way, a plant is ripe
after potato_fed_min 240, as fast as bog iron is back (Silver, Dec 30: "as fast as the iron ore spawn by giving compost and reduce the amount a bit"; the 4 is Claude's). A when ripe digs them up.
The potatoes show in the soil under each plant (draw_tubers): more and bigger as it grows, the whole harvest when ripe.
Potatoes are for puskar only since the neighbour takes points (Dec 26; they were money in his lure shop too), not food: the stove no longer bakes them.
Baked potatoes from older saves can still be eaten with B; the pack shows them only while you have some.
Lure shop (v14, Silver): A next to the neighbour on the far ice (NEIGH_X) opens his shop. Paid in the points of his fishing tasks
(Silver, Dec 26, see "The neighbour's fishing tasks"; potatoes and bones before): RED SPOON burbot, zander, asp and wels lines -20%, BLOODWORM JIG lake jigging -25%,
SILVER MINNOW trout and grayling -20%, GOLD SPINNER pike -20%. Bought once, kept for the winter
(S.lures bits); they stack with the rod and lure upgrades. Prices and effects: the SHOP table in game.c. All numbers
are mine.
The river (v12, Silver): a frozen river between the mixed woods and the old forest. Its picture is the lake shore
(strip 560-719 of the picture, then mirrored) with band_river on top; ice from RIVER_X+58 to +262. Fish there:
TROUT, and grayling since Dec 18 (set line A, or jig DOWN; Silver: line 30 min (25 until Dec 23), jig 4.8 min, tune.h trout_wait_s / trout_jig_s; since Dec 26 the kirp gets trout_top_pct 35 % trout near the ice (20 for some hours), where it starts, and trout_kirp_pct 60 at the bottom (40 for some hours), were 0 and 20: Silver got only grayling; no tip-ups), needs Fishing 10 (tune.h trout_lv; Silver). Lines: lines_start (2) + one at Fishing 5, 20, 30 (5 at most; Silver, Dec 23); holes at least hole_gap (48 px) apart (Silver, Dec 23: more lines, wider gap; the numbers are Claude's). Open holes are limited to your lines + holes_extra (1); drilling one more freezes the oldest hole without a line (Silver). Fished-out (resting) holes don't count and never freeze while they rest, so drilling elsewhere can't skip a rest; once rested they count again, and the next drill freezes as many as it takes to get back to the limit; all holes together stop at MAX_HOLES (10). drill_room() decides; when A would be refused the prompt says HOLES RESTING or ALL HOLES IN USE instead of A:DRILL. No "fish left" box. Light shafts in the water: water_light() + gfx_shaft (tune.h water_light, 0 = off).
Trout numbers (mine, all in tune.h): bite 30 min at lv 1, 25-55 cm, 20 XP, cooked = 2 h of food, 18 cooking XP,
1 bone, 2 bone meal. Items IT_TR/TC/TS cook, smoke, spoil, store and grind like the others; anim.py draws
hold_trout, trout_swim/hooked/flop, pile_trout and the i_tr/i_tc icons (art/scripts/trout_icons.py makes i_ts).
Under the ground there (UNDER table, art/scripts/under.py, 2.4 KB): a bear asleep in its den (snoring), a fox in
its earth, giant spruce roots, a shed elk antler, a pot of old coins, an iron sword and a frog
sleeping in the mud. Scenery only, kept in rows 56-101 (the view cut and the wood panel hide the rest).
Trees: the first 17 in Save.trees, bog + old forest in Save.trees_w (v9), mixed woods in Save.trees_w2 (v10);
tree(i) finds any of them. Old saves move east (v8: +1280, v9: +320 for everything east of the bog, v11: +320 for
everything from the river on).
The picture is world_v7.png (art/bunker.py): world_v6 (art/widen_bunker.py) with the old bunker turned back into soil and the
new 8-bit core bunker painted in.
The new areas reuse mirrored strips of the world picture, so they add no art bytes.
View (tune.h, "View: ..." groups): the picture is drawn 30 px lower with generated night sky on top, and picture
rows 102-125 are left out, so the bunker and the lake are 24 px shorter. All world y values in game.c are picture
rows; vy() maps them to the screen, and sprites keep their bottom edge on the mapped row.
The other View groups place the screen furniture: top bar (height, icon row, bar x/width/height), land panel
(position, size, margins, title row, progress bar, bottom row), hole timer boxes, +XP text, level-up banner, bottom bar.
Bunker art (art/bunker.py): every pixel has a material, a brightness and a depth layer (back wall, things in
the room, posts and beams). Coloured lights (lanterns, stove, candle, a cold cellar lamp, the smoke sauna's fire) light
it with soft shadows on what is behind, rim light on edges facing a light, ambient occlusion and a glow halo; floor
and ceiling recede to the room's middle. Light falls off over the rows the game shows (the view cut). All bunker
pictures share 140 colours (k-means, ordered dither). Animated light: game.c's LIGHTS table (same places as the
art's lights) runs gfx_light() over the finished world each frame, so lamps and fire flicker on everything,
the angler too; a cold stove darkens its corner. gfx_light() remaps colours through SHADE (export.py: each
colour 1-3 steps darker or warmer-brighter) with ordered dither for the fractions.
Bunker (warm lamp-lit 8-bit art): a winter starts with the core only, left to right stove, ladder, clothes, and the sleeping room under it (the bed was where the clothes are until Dec 27).
Outside the bunker food drains 2x as fast (tune.h outside_pct 200; also while the game is closed outside).
Energy (Silver, Dec 18, save v17; faster Dec 18, twice as fast outside again Dec 23): outside a full bar lasts 1 h, inside the bunker 6 h; it only comes back sitting on the bench by the lit stove (while the game is off at home you count as sitting there), sleeping or in the hot smoke sauna. Since Dec 27 (Silver: "faster energy (10x) than sitting at the stove (2x) or sleeping in bed (5x)") each is a multiple of one plain pace: rest_x_stove 2, rest_x_bed 5, rest_x_sauna 10, and rest_x_fur 7 for the bed with the wolf fur (Claude's). The plain pace is empty to rest_fast_to 80 in rest_fast_min 4 and above that rest_slow_min 120 as empty to full, chosen (Claude) so that the bench stayed as it was: 2 min to 80 (Silver, Dec 24) and 12 min for the last 20. So 48 s and 5 min in bed, 34 s and 3.5 min under the fur, 24 s and 2.5 min in the sauna; until then bench and bed were alike to 80. rest_update() counts it by the second while you play, sim_minute() by the minute for the time away; each meal +15; puskar fills it (puskar_energy 100, was 40), also with full hearts below puskar_below 90 (drink); below 20 you walk slower. Food now lasts 12 h warm / 8 h cold (2x faster outside).
The winters (Silver, Dec 18, save v18; harder and without easy since Dec 30): GAME menu; until Dec 30 the choice was kept across winters, now every new one starts hardcore. S.mode is 0 normal or 2 harsh, and food, energy and logs go at normal_pct 125 or hard_pct 165 (100 and 150 until Dec 30; Claude's, from the bots). 1 was the easy winter, 60 % and a gift from the neighbour every morning; load_save makes it 0, but the number stays taken: old rows in the hiscores have it.
Hardcore (Silver, Dec 30): a harsh winter (S.mode 2) with S.core set, core_pct 200 (Silver) and one life: a beast or hunger ends it (core_ends), and the save is written at once, so closing the page doesn't undo it. winter_over() is the one place a winter ends.
Every new winter starts hardcore, and after a death it goes on as a normal one (Silver, the same day: "make default hardcore winter and after death you return to normal winter", and that it is the same winter that goes on). new_winter sets it, whatever the last winter was. core_ends sends the ended hardcore winter, sets S.mode 0, S.core 0 and S.second 1, so the second chance is used up, and beast_got_you does the rest and saves. Over that lies the last screen (Silver: "death screen should show what u lost and ask to continue harsh or normal"): draw_core_dead, R.core_pop, not saved. It lists R.lost, counted before it is taken, and asks A:HARSH B:NORMAL; closing the game there leaves a normal winter (Claude's). Harsh is only S.mode 2: hard_all stays 0, as after any second chance. Starved with the game off: S.dead stops the count as before, and core_starved wakes you when the game opens, or the second starving could come in the same absence. The starved screen, at the end of a winter that is not harsh, shows the place and best of the hardcore ones if there is one. Online the hardcore winter stays ended in its list and the rest is a new winter (winter_id). A normal winter picked in the first hour with all 3 hearts left gets its 5 when the menu shuts (Claude's).
Always ask hardcore(), not S.core: it also needs hard_all and no second, so a page from before that gives it a second chance or a softer winter ends it (High and Low detail share a save). It can be picked again in the first CORE_PICK_MIN 60 minutes (Claude's), which sets hard_all too. S.core_best is in hours: there were two bytes left. No SAVE_VERSION bump, both were pad bytes.
The menu goes normal, harsh, hardcore (in the first hour, or while R.core_held: a hardcore winter only looking at the others). The hearts are cut to 3 in input(), once the menu is shut (Dec 23), so passing harsh costs none.
The same for a winter played harsh all the way (hard_all, Dec 25): stepping round to harsh again keeps it. It ends when the menu shuts on another winter, or after two minutes on one with the menu left open (sim_minute).
Pack screen FOOD STOCK / WOOD STOCK (Silver, Dec 18): idle time if you stay home. Wood = stove heat + all logs in the box. Food = bar + every fish in pack and cellar (raw counted as cooked), eaten at the warm rate while wood lasts, then cold.
Bones (Silver, Dec 18, save v19): bones and bone meal are one resource, BONES (bone meal came back on Dec 26 as something else, a fertilizer, see "Bone meal and fat worms"). You get them by EATING a fish (perch/roach/burnt 1, burbot/trout 2, pike 3: tune bones_*), not by cooking; grinding is gone. Bones pay for crafting, potato feeding and lures. Eating always works, even with full food and energy. Older notes below that say bone meal or grind are out of date.
Cat (Silver, Dec 18, save v20): a wild cat sits in the mixed woods (CAT_X). A with a fish in the pack gives it one (small raw fish first), at most once an hour; after 3 fish it moves into the bunker and sleeps in front of the stove (sits when the stove is cold). It eats one fish a day, cellar first; after 2 days with no fish it goes back to the woods. tune.h Cat group; art/scripts/cat.py. On your lap (Silver, Dec 23): 0.9 s after you sit on the bench it hops up and you stroke it (cat_update, R.lap; anim.py 'pet', the cat drawn in the strip between his arms), it purrs, and hops down when you stand up. For show.
Dec 18 (Silver): the western woods reuse picture columns 0..319 where dug rooms are stamped; woods_keep holds the untouched pixels so rooms no longer show under the forest. Pack grid is 3 wide (40x22 cells) and shows each fish as its swim sprite (raw animated, cooked/smoked/burnt recoloured); the old i_* fish icons are no longer exported.
Puskar room (Silver, Dec 18, save v21): the 5th and last room, 56 px wide (ROOM_WS; all the picture has left, x 0..55). A at the still: 3 spuds a bottle + 1 log a run (tune still_spuds; Silver, Dec 22: the upgraded still pays 3 for each of its 2 or 3 bottles, with too few spuds it makes as many as they last for, S.still_n), ready after still_min (60) game minutes, also while the game is off; A again takes it (S.puskar). Only A on its card in the pack drinks a bottle (Silver, Dec 23; DOWN did too before): +puskar_energy. While it runs the still's stove flickers, it drips and its own chimney smokes. Old saves with exactly 2 rooms (workshop + woodshed) get the cellar too.
Room art (Dec 18, Silver: more character, cosy, a bit of humour): art/bunker.py rooms redraws only the room pictures plus the core's wall over the stove and calendar (pasted into world_v7/world_v8), snapping colours to the core's, so the ground art is not re-quantized. Smoked fish hang sideways (hang_fish; the upright ones looked like chickens). Every room has a rag rug and a lantern; boot trophy, mittens, mouse, frozen fish, sock in the smokehouse, XXX jug. The paper calendar by the ladder gets a mark per day survived at run time (fives crossed in red, 20 per page).
Look (Silver, Dec 18, save unchanged): world_v8.png from art/scripts/ground_rich.py (soil layers, root hairs, pebbles, worms, calmer contrast; water re-dithered in view rows so the view cut leaves no line). Runtime water_life: current streaks, drifting specks, glints under the ice, rising bubbles. Fish in the water are tinted toward the teal (tune fish_tint/fish_tint_deep). Stars and the full moon stay in place on the screen as you walk (Silver, Dec 21): draw_stars puts them behind the trees, and art/export.py (unstar) takes the painted stars out of the world picture and the bands. Stars flare up or dim on their own beat, every 9th flashes a small 4-point glint, most are faint. Northern lights (green-teal curtains, solid colours) on frosty and full moon nights, the full moon has its seas and a glow, and a shooting star about every 40 s on clear nights (Silver, Dec 20). Snow falls in two ways only (Silver, Dec 21; a few lone flakes looked like falling stars): SNOWFALL is a proper steady fall of big soft flakes, BLIZZARD an all-out storm in 7 s gusts. Far flakes fall behind the trees and near ones in front (snow_fx); snow, storm and fog fade the painted sky and treeline toward grey blue in solid colours (draw_haze). The mixed colours are listed in art/export.py SKY_MIX. North wind only blows snow along the ground, in low, loose wisps, faster than you walk, low pressure is just cloud. Each fish swims on its own clock and direction (swim seed); roach use the smaller idea fish_roach_small (art/scripts/roach_small.py).
Bow and hunting (Silver, Dec 18, save v22): crafting is ROD, SLED, BOW (once, 4 spruce), ARROWS (5 per 1 spruce + 2 bones); the stove and lure upgrades are gone. Outside, where A has nothing else to do (or with game ahead of you, even by a tree), HOLD A to draw the bow (anim 'shoot' frames 0-2 over draw_ms 1000) and let go to loose (frames 3-4); a full draw flies arrow_ms (~134 px), the arrow can't leave before draw_min_pct 60. It drops into the snow; walk over it to pick it up. Game (art/scripts/hunt.py; nothing but death times saved): 3 white hares (1 arrow, +2 bones, back in 1 h), the fox in the deep woods (flees under 70 px, 2 arrows, +4 bones, back in 1 h; fox_dead.png), and a grey 44x26 wolf with burning eyes in the old forest (stares under 100 px, 3 arrows, +8 bones, back in 1 h). After the first arrow the wolf charges (wolf_charge 120 px/s) and bites every wolf_bite_ms 800 for a heart, drawn in front of you, until it dies or you go underground / 250 px away; if the wolf takes your last heart the winter goes on (wolf_got_you): everything you carry is lost (pack, sled, arrows, potatoes, bones, bottles) and you wake up in the bunker bed with 1 heart; cellar, log box, skills, upgrades and rooms stay. Glowing eye pairs blink between the trees (EYES table; scenery only). All numbers mine, in tune.h "Hunting".
Arrows stay (Silver, Dec 23), save v42: before, only the last arrow could be picked up and a new shot or closing the game lost it. Now arrow_loss_pct 25 (Silver) of the shot ones break (arrow_end), every other one waits: on the ground in S.lying, bundles by place (24; when full the two nearest become one, so none is lost), or stuck in the bear, wolf or fox (S.stuck), which drops them where it dies. A silver tip that hits the wolf or the bear is still used up. Being knocked out loses only the arrows you carry. A quiver of 99 leaves the rest lying. The pack page has an ARROWS row (plain+silver) once there is a bow.
Healing and food (Silver, Dec 18): hearts no longer come back from a full belly; only puskar heals (+puskar_hearts 2 a bottle). Fish fill much less: cooked perch 30 min, roach 20, trout 60, burbot 4 h, pike 4 h, burnt 8. Logs give more heat: spruce 15 min, pine 22, birch 30 (TREE table). Staying home (home_upkeep in sim_minute, also while the game is off): when the stove is about to go out a log from the box goes in; when the food bar is empty the next fish is eaten from the pack, then the cellar (cooked first, then smoked, baked potatoes, raw last at cooked value), with 1 bone whatever the fish, burnt too (Silver, Dec 23), and the same message as by hand (got_bones). Since Dec 26 such a fish fills only home_eat_pct 75 % of one eaten by hand (home_food; Silver: less effective, so it takes more fish; the number is Claude's, and that it goes for every fish eaten so, not only the cellar's, or carrying them in the pack would get round it). Baked potatoes and the energy stay the same. So FOOD STOCK / WOOD STOCK are what really happens; the welcome-back screen shows USED meals and logs.
Bench (Silver, Dec 18): a little bench (art/scripts/bench.py) in front of the fireplace at BENCH_X; stand still within 26 px of it for sit_ms (2 s) in the bunker and the angler sits on it facing the fire (anim 'sit', appended to the atlas); any button stands up.
New winter stays a whole new game (Silver); only the wolf's death keeps the winter (see Bow and hunting). The wolf runs a bit slower (120 px/s) but bites every 1 s (was 0.8; Silver, Dec 23: a little slower).

Eyes in the woods (EYES, draw_forest_eyes): their places are counted from BOG_OLD, MIX_X, OLD_X and WEST, so they move along when the world grows. They were plain numbers until Dec 30, and after the wider bog the owls hung in the open sky (Silver). An owl sits in a spruce of TREE_POS (x - 3) and is gone while that is felled.
Dark forest, cave and the cave bear (Silver, Dec 18, save v23): past the far ice (DARK_X = FAR_X + 640, world now DARK_X + 960) a close-packed old forest, darkened by a dithered SHADE pass (tune dark_lvl), trees not choppable, more glowing eyes; the wolf lives here now (WOLF_HOME). Near its east end is a cave mouth (CAVE_X): DOWN climbs a long rope (1.7 s) into a cavern 736 px wide whose floor is picture row 194 (CAVE_FLOOR; the bunker's is 152), clear of the lake. art/scripts/cave.py builds it from two pieces (end, middle) drawn END MID MID' MID MID' END' so it costs ~10 KB, plus the shaft, mouth and small things placed by CAVE_DECO (den, bones, glowing mushrooms lit by MUSH_LIGHT, crystals, a pool). UP at the rope climbs out. The cave bear is a boss (art/scripts/bear.py, a small rig: 96x72 frames, 6-frame walk, 6-frame bounding run hind paws then front paws, stand, rear/swipe/drop, dead; ~23 KB): it pads about by its den at the west end, smells you within bear_notice_px, rears up roaring, bounds at you (bear_charge 40 px/s), rears and swipes every bear_swipe_ms 1400 for a heart, gives up 300 px away or when you climb out (its wounds stay). A boss bar shows its 8 arrows (bear_arrows; Silver, Dec 25: 8, was 10). Bows work in the cave (R.arr_ug). Only the maple bow hurts it (Silver, Dec 20): a first-bow arrow bounces off and only makes it angry. Killed: +10 bones and, the first time, the bear suit; it comes back after 4 h (Silver, Dec 21; hunting respawns: wolf, fox, hares 1 h, bear 4 h). Death by the bear works like the wolf's. The bear suit (art/scripts/bear_suit.py + draw_angler): clothes recoloured to fur (also trousers, through gfx_part0_map), scarf a fur collar with a red tassel, a shaggy speckle, and the bear's head worn as a hood (upper jaw on the brow, like the Romanian bear dancers' skins); character menu BEAR ON/OFF. Numbers mine unless Silver's (10 arrows, 10 bones), tune.h "Hunting".

The darkest forest (Silver, Dec 26: the darkness is the point, a lamp ready made (a lantern at first, then "like a head lamp"; since the same day you have to win it, see below), a canopy that explains the dark, few eyes, scary, "pleasing to watch but dark"; the rest and the numbers are Claude's):
1600 px more east of the dark forest (DARKER_X, WORLD_W), no save change, no pictures. draw_darker_trees draws all of it in code, from GATE_X on: a giant wide enough to hide where the old picture ends. It draws straight in the night's
own colours, NIGHT (nine that art/export.py adds to the palette, near black to pale teal mist and two of a glow; no picture may use these nine). Back to front: mist, palest near the ground, with a rare thread
of moonlight; far and middle trunks in it at 30 and 60 % of the walking speed; soil with stones; every giant's roots; the giants; the canopy (clumps); ferns, and at one giant in five glowing mushrooms with their spores. A faint pulse runs down the main roots,
which show brighter near your feet. The first version drew bright and darkened it afterwards: muddy, as the palette had no dark teal.
Two hints of what is to come (Silver: "a little more interesting", then "dial it down, it is just a teaser"; what they are is Claude's), faint and only to look at: a stag in the mist ahead, gone when you get near (STAG_X, it moves with the
middle trunks), and a big beast's bones under the roots (BONES_X). A web with a spider, a leaning dead giant with shelf fungi, carved stones that lit up and a hollow with a pool were drawn too and taken out again.
draw_darkest is the light: NIGHT's pixels stay as they are, all else (you, the sled, animals) is turned down to night_pct 30 % and bluer, over DUSK_W px before the gate step by step. In the beam near things turn warm (near_lut), the mist
only hazes (haze_lut, told apart by the bits of mist_px), the rest gets its colours back (thing_lut), at lamp_pct 80 %. Silver: you see just a little without the lamp and just a little more with it.
The headlamp is a miner's lamp on the front of the hat, found in every frame by the hat's part map (lamp_find; an angler without part maps gets a fixed place). lamp_q is the light at a place: a beam that opens ahead, a little downwards, and
LAMP_GLOW px round his head; nothing behind him. lamp_r: it reaches lamp_px 124 where the forest begins, lamp_deep_px 84 from 700 px in. The lamp burns nothing: lamp_on is has_lamp and a place.
The light is a crystal the winter's first werewolf leaves (Silver, Dec 26: "otherwise it's too dark"; amber as the beam is, that it needs no making, and the wall at DARK_STOP are Claude's). has_lamp() is S.were >= 2, so there is no save field: whoever killed the werewolf before has it, a new winter starts without. walk_end() is how far east you
can walk, and arrows land no further (arrow_lie). load_save puts a player without the lamp who was left in there back at DARK_STOP. The popup (NP_CRYSTAL, art/scripts/crystal.py) opens when you shut the first fang's (R.crystal).
The thing (draw_stalker, darkest_update) is only a pair of red eyes, never more than one, from 160 px in: right behind you while the light gutters (gutter_t, once in FLAME_MS 17 s, with a low sound), and when you have stood still for 5 s
it comes a step nearer with every blink (stalk, R.stood_ms), your heart beating faster from the third. Walk and it is gone. It does no harm.
Bats (Silver, Dec 26; how they behave is Claude's): NROOST 5 bunches of 3 to 6 asleep under the canopy. Within 24 px of one it wakes with squeaks (bats_update, R.bat_ms, not saved), drops round the lamp and is gone in BAT_MS;
it hangs there again when you have been over 220 px away and 20 s have passed. Once in 11 s one crosses the light. draw_bats comes after draw_darkest: bpx gives them their colour in the light, black before the mist and a pale one before the black. Nothing is to be done there yet; the first thing to do there came the same day, the black river (see its own part); ideas not taken up: a hook
of the werewolf's fang, Näkk. A frame takes a little under twice as long as in the dark forest (measured on a PC). At first it was 2.7 times, more than the 16.7 ms a frame has on the Game & Watch, and its screen stood still in there (Dec 26, see "Pace" in the Game & Watch part).

Maple, skis and the maple bow (Silver, Dec 18, save v24): a fourth tree, MAPLE (TR_MAPLE, Woodcutting 20 = the top level), three of them where the dark forest begins (TREE_POS DARK_X+86/130/172; the scenery spruce at 180 went). ~35 s a tree, 60 XP, 40 min of heat a log. Maple logs are Save.box_maple (box[] holds the first three kinds; box_of(k), box_total()); the stove, smoker and still burn spruce, pine, birch, maple last (burn_kind). Art: art/scripts/maple.py (tree + an 8-frame fall at 206 ms, ~8 KB). Workbench: SKIS (UP_SKIS, Save.skis, 4 maple + 4 bones, Craft 4): outside on snow and ice (not the bog, not underground) you go skis_pct 150% (on_skis, ski_pct), with their own kick-and-glide animation with poles (anim.py "ski", appended to the atlas; standing still the same boards are drawn by draw_skis). BOW tier 2 = the maple bow (3 maple + 6 bones, Craft 5): full draw bow2_draw_ms 600, arrows fly bow2_speed 330 px/s for as long, so ~185 px instead of 134. Save.tier keeps its 4 slots (NUP_SAVED); the craft list is 5 rows. Numbers mine, tune.h.
Ruff, bream and zander (Silver, Dec 18, save v25): kiisk, latikas and koha, drawn by anim.py's fish_img like perch,
pike and trout (swim, hooked, flop, a pile picture; items IT_U*/IT_E*/IT_Z* raw, cooked, smoked). The kirp (jig, DOWN)
gives perch, roach, ruff and bream; the und (baited line) gives
pike, burbot and zander; a raw ruff is bait too. What bites where changed on Dec 26, see "The kirp's depths, pulling, and the und's bait". Numbers mine, tune.h. Catching (Silver): the und lands hand over hand ('pull'), the kirp lands
sitting on the sled ('jig_hook': the rod bends more and more, then the lift; no tip-up; since Dec 26 the rod is drawn by the game, see "The fight"), and every kind is then held up the same
way: 'hold' is the angler with the raised hand, and ct_hold() (catch.inc) hangs that very fish from it. Food by
length (Silver): a fish's cm sets its food, the kind's food at the middle of its size range (tune food_by_cm).
The pack shows this winter's catch as each kind's pile picture and count. art/export.py stores a frame that repeats an
earlier one only once (this saved ~14 KB). Grayling (harjus, Silver): the river now gives trout and grayling (the big
violet sail fin), same Fishing 10 gate. Trout are a lot rarer on the kirp than grayling
(Silver, Dec 23), and the forecast's fish didn't change that share; both ended on Dec 26, see "Each fish has its place". Size after: art 288 KB, wasm 437 KB.
Lower floor (Silver, Dec 20, no save version bump: S.low and S.wall_fish took v34's two pad bytes): the sleeping room
(art/bunker.py bed -> room_bed.png, 72x78, picture x 400..471, rows 140..217, stamped by bunker_build) under the
core round the ladder, which goes on down through a hatch in the core floor. S.under is 2 down there (zone Z_LOW, floor
row LOW_FLOOR 210, the view shows it above the bottom bar).
Until Dec 27 it was the ladder room, dug for 6 spruce and 6 pine, with the coat peg in it, and the bed was upstairs right of the ladder. Silver: "switch places of the sleeping room and changing room (rename from ladder room)",
and "the sleeping room dug from the start". So S.low is always 1 now (new_winter, bed_below on load) and nothing reads it. bed_below also moves whoever sleeps in the old bed's place down to BED_SPOT. Nobody gets the 12 logs back.
A record fish picture used to hang right of the ladder; Silver (Dec 21) had it removed and the aquarium moved there, so its
right wall (x 567) is under the radio room's. S.wall_fish is unused now. Lights: LIGHTS rows below row 158 are the lower floor's.
Aquarium and bone altar (Silver, Dec 21, save v37): side rooms of the lower floor, dug from the sleeping room's walls
(lroom_*, S.aqua / S.altar 0 not dug, 2 digging, 1 there; tune aqua_*, altar_*). `python3 art/bunker.py aqua` draws room_aqua.png,
room_altar.png (rows 158..215, snapped to the bunker's colours; the palette is nearly full) and legend.png. Their picture
columns also show under the river and the woods, so they are not stamped into world_pix: draw_lower_rooms draws them over
the ground each frame. Legendary fish (LEG_FISH, LEG_NAME): jig_start rolls leg_one_in (70), leg_harsh_in (40) in harsh
weather, leg_luck_in (40, Silver) with fish luck, leg_both_in (30) with both (Silver, Dec 23: harsh and luck the same, more with both; 50/30/25/20 was a bit too easy, 80/50/40/30 before that too rare; the 70 is mine), only kinds of that water you don't have yet (Silver: one of each at most; none left, none bite). They go to S.jar, shown as items after the fish in the pack grid (jar_at, draw_jar; Silver, Dec 22), each taking one of its places (pack_cap), count for
no records, and A at the tank moves them to S.tank (draw_tank shows one a kind).
Feeding them (Silver, Dec 24: worms make them grow, start a little smaller, a feeding every 8 hours, let go in the end; the 10 worms and the reward are Claude's).
Save v44: S.fed_at[k] is the game minute of the last worm (0 never), S.freed has a bit a kind let go. S.tank[k] is 1 + the worms eaten (older saves have 1: just caught), S.jar[k] 2 is a
full-grown one on its way out. tune leg_worms 10, leg_feed_min 480, a timer for each fish: 72 h at the soonest. tank_does decides what A does: let the new ones in, feed
(ACT_FEED, feed_finish), put a full-grown one back, or look. DOWN is tank_take; A at a hole in its own water leg_free (R.act_flag of ACT_RELEASE: 0 in, 1 out, 2 let go). land() rolls
the size of a freed kind twice, every time, on top of the altar's luck; the ranges stay, so the server's fish_ok does too. Freed kinds count as had (leg_have) and don't bite.
Art: legend_s.png 12x7, legend.png 16x9, legend_b.png 26x15 (bunker.py legend_strip, legend_big), picked by leg_size in LEG_SPR.
Altar: dug with 8 spruce and 4 pine (Silver, Dec 25; was 4 maple, and RoomInfo.maple is gone with it), altar_bones (5) for luck_min
(30, Silver) up to luck_max_min; luck_pct (50) of catches roll their size twice in land() and keep the bigger, and trophy fish
(below) come 1.5x as often. Size: art +10 KB, wasm +22 KB.
All bunker rooms have plank walls (Silver, Dec 23); the fish cellar and the altar used to be fieldstone.
Smoke sauna (Silver, Dec 23; one room with the smokehouse since Dec 27, Silver: "make smoke sauna and fish smoking room into one", "somewhere u spend logs for smoking the fish and faster energy"). Since Dec 28 it is on the lower floor (Silver: "sauna goes to 2nd floor next to bone altar"): LR_SAUNA,
dug after the altar and before the worm room, for what the smokehouse cost (sauna_pine 4, sauna_birch 6), so no pipe or tree stands over it any more. S.sroom (save v55) is 0/1/2 like aqua. Until then it was the fourth room upstairs, RM_SMOKE.
sauna_below turns older saves over: who had the sauna or was digging it has it below, and the altar on the way to it; a worm room without a sauna gets the sauna too. The puskar room moved one room right.
 A or UP is the smoking (see Smoking fish), DOWN the heat, as DOWN puts logs in at every other stove. sauna_a takes sauna_logs 3 birch and sauna_water a quarter of the bucket
and keeps the stones hot for sauna_min 10 (Claude's), ACT_SAUNA sits him on the upper bench in a towel and his hat (Silver, Dec 27: "swap to sauna towel not in full clothes"; SPR_a_sauna, bather() in art/scripts/anim.py; the bear suit and the wolf's head come off), resting() counts it and rest_update() gets him up when he is rested or it has cooled. Any button gets him up sooner, and
while it is hot he may sit down again for nothing. It no longer fills the energy at once. S.sauna is the minutes of heat left; until Dec 27 it was 0/1/2 for a room of its own left of the altar (8 pine, 8 birch), and
an older winter's 1 is a minute of heat. The stove burns (draw_sauna_fire) while there is raw fish on the lines or it is hot,
and the stones glow only when hot. Water on them sends up a big billow (R.steam_at). Until Dec 30 the sauna smelted the silver ore too; now the smithy does.
Ice fishing tent (Silver, Dec 23: "a small stove you need to heat up to not use energy while on the lake", at the deep end of the lake; the numbers
are Claude's): TENT_X on the far ice, made once at the workbench for birch (Silver; UP_TENT, 4 birch, Crafting 1: the numbers are Claude's; S.tent is v41's pad byte), gone with a new winter, art/scripts/tent.py (tent.png, cut open; game.c's tent_px and TSTOVE_X follow it).
energy_rate is 0 in it while S.tent_heat > 0, also in catch_up; food is as outside. S.tent_heat is v42's pad byte, so no save version bump; tent_heat_max 60 (4 spruce),
burning at the home stove's rate (burn_min), a log gives tent_log_pct 90 % of its heat at home (Silver: just a little lower). Both stoves say the real minutes a log adds in the weather of now (burn_time); it used to be the bare heat, 15 for spruce. tent_log (DOWN, UP until Dec 26, anywhere in the tent but at its hole, A drills; Silver) takes logs off the sled, the best wood that fits first (Silver). The sled is unloaded only by climbing
down the hatch (Silver, Dec 23): walking past no longer does it, and the small wood pile there is gone from the picture (art/scripts/no_pile.py). The stove stands 9 px off the wall, the tent's one hole is always in the middle (TENT_X) and the bench is right of it (TBENCH_X; Silver, Dec 24): stand still for sit_ms anywhere in the tent and you sit on it at TSEAT_X, facing the hole and the stove, and jigging is done from it too, not from the sled. Sitting there with the stove out still uses energy (Silver: else the stove would be for nothing). tent_ice, on load and when the tent is made, moves the nearest hole in it to the middle, one with a line first, and drops the others. hole_at reaches only 4 px left of that hole, so DOWN by the stove adds logs. Round the tent is a perimeter with no drilling (Silver; tent_round), 58 px from its middle or hole_gap if that is more. No snow, wind-blown snow or glints get in (Silver; tent_px in wx_px), and no breath shows in the warm tent.
Cooking in the tent (Silver, Dec 26): A away from its hole fries on the lit stove (tent_cook), the same ACT_COOK chain and burn risk as at home, going on while cook_fire. Never soup: the water for it is at home (Claude's). With no hole in the tent A drills one, except left of the middle with the stove lit and raw fish in the pack (tent_cook_at).
The stove's time is in a box in the air left of the tent (Silver: not in the water, not on the roof; draw_tent_time, drawn after the weather so no snow falls over it).
No snow is heaped round the holes any more (Silver, Dec 26: every hole like the tent's, where bench and stove hid the heaps). art/scripts/hole.py draws a round mouth seen a little from above, the ice wall behind it, the sky on the water and the shaft down to the lake (Silver: more realistic). The tent's bench is drawn after the holes, so its hole can't cover it.
Dipping the bucket (Silver, Dec 26: no rope): anim.py's 'dip' (row appended to the committed atlas), he kneels and pushes it under by the handle. draw_dip hangs the bucket from his hand (DIP_HAND, the same places as DIP in anim.py) and tints what is under water. Out there and on the sled it is a smaller pail than at home (bucket_s, bucket_se; Silver: too big on the sled).
The stove at home takes the best wood first when it feeds itself (Silver, Dec 23; auto_kind in home_upkeep): maple, birch, pine, spruce. A log you add by hand (DOWN; UP until Dec 24) is the lowest kind first (Silver; burn_kind), as in the smoker and still.
Since Dec 26 (Silver) that log gives a bit more heat, hand_log_pct 120 % (hand_heat; the number is Claude's), and one DOWN goes on adding (stove_next, chained from ACT_ADDLOG as cooking is) till the stove is hand_fill_pct 80 % full or that wood runs out (Silver: one press never starts on another kind, so the better wood is safe for crafting; R.log_kind, log_end says so). B or an arrow but DOWN stops after the log in hand. Above 80 % a press adds one. The tent's stove is filled with DOWN too, not UP (Silver, Dec 26), by the same rule (stove_more, tent_next): the best wood that fits, off the sled, at tent_log_pct without the extra heat. WOOD STOCK counts the box at the plain heat, as the stove would take it.
Worm room (Silver, Dec 23: "a worm growing room that needs bones to feed the worms"; left of the sauna; costs and numbers Claude's): LR_WORMS,
dug after the sauna (for one commit, 8d40c80, it was right of the aquarium). wbed_a takes the grown worms, or with none feeds the bed
wroom_bones (5, was 3) for wroom_worms (5). They grow one after another, wroom_min (60) each, so 24 a day at most (Silver, Dec 26; until then all of them within an hour of the last feeding, and S.wfed had how many: not used now). S.wgrow_min is the
age of the one growing, and feeding more doesn't start it over. The bed holds any number of them (Silver, Dec 26; the limit was 25, wroom_cap); sim_minute grows them, so also
while away. A fish feeds it too (Silver, Dec 24: raw or cooked from the pack, a little better than bones): UP at the bed opens the pack, A gives the picked one (wbed_give; there A never eats);
wroom_fish 5 worms + its fish_bones (Claude's). Any fish, however it was made (Dec 25, spare_fish picks the first one shown). Unfed worms don't die. S.wroom is in v40's pad bytes and S.wgrow_min in v39's; the counts moved to v49. Room art:
bunker.py draw_worms (room_worms.png); draw_wbed puts the worms and the uneaten bones in the earth. `bunker.py aqua` redraws the other
rooms with a few pixels changed: git checkout those.
Smithy (Silver, Dec 30: "make a special smelting and smithing room", built as in the mock Silver saw; the rules and all numbers are Claude's, "Smithy" in tune.h): LR_SMITH, left of the worm room and dug after it, 104 px, SMITH_X. Its left 16 px lie under the woods. Save v58.
Left of FORGE_X is the furnace: smelt_a takes what is ready (got_iron, got_sil), else puts the ore carried into the basket (ore_bin) and loads: silver ore first (Silver: smelted in the same room), smelt_sil_logs 1 each, then irons of smelt_ore 1 (Silver: "each iron ore should give one iron"; 3 for a few hours) and smelt_logs 2, smelt_max 6 waiting at most.
The logs are paid at loading, by burn_kind. smelt_minute (in sim_minute, so also while away; the away page has a SMELTED row) burns one piece at a time, sm_now, for smelt_min 60 or smelt_sil_min 10; one in the fire is finished before silver that came later. Taking a piece gives Smithing XP, smelt_xp 40 or smelt_sil_xp 20.
Smithing is the fifth skill (Silver, Dec 30: "add a smithing skill as well silver and iron arrowheads are made there, bone arrows are starter crafting"), S.smith_xp, on the same level curve as the others. The silver tips moved from the workbench to the anvil and are SILVER ARROWHEADS there; the workbench's ARROWS are BONE ARROWS. The levels are Claude's. Iron sled runners (no slower when tired) were among the forged things for a few hours; Silver: "get rid of the sled runners". Save.runners is still there, unused. The axes came to the anvil the same day, see The axes.
So did two of the sled's four upgrades (Silver: "move the 2 of the 4 sled upgrades to smithing"; that it is the last two, and the numbers, are Claude's): UP_SLED2, IRON SLED, Smithing 6 and 14, the birch they took before and sled3_iron 3, sled4_iron 5. The 4th took 6 silver too until then (Silver: "iron sled costs too much make it without silver"). Save.tier[UP_SLED] still counts all four (NSLED), so a sled made at the bench stays as it is; the bench makes the first SLED_BENCH 2, and the anvil waits for those (store_dug).
With all four the sled looks a little different (Silver, "make a little visible change for the max upgraded sled", yes to a mock): dark iron runners curled up in front and two iron bands, sled4_l and sled4_r (art/scripts/sled.py, sled4 in art/hd/things.py), picked by sled_spr(). Light steel was lost against the snow.
Right of it the anvil: R.craft_open 3 is the workbench's menu with FORGE_ORDER in it (craft_rows, craft_at; forged() says whose level and XP a thing takes), paid in iron, iron_cost(), or silver. ACT_FORGE at ANVIL_X, forge_ms 5040, six blows of anim.py's 'forge' (row appended to the committed atlas); B stops it and no iron is used.
What they do: iron_heads is a count of heads; a plain arrow shot while there are some breaks at arrow_iron_pct 10 % and takes a head with it when it does (arrow_end), a silver one is as before. auger makes ACT_DRILL auger_pct 22 % of drill_ms 4000 (Silver, Dec 30: drilling without it "a little slower", then "even longer"; it was 1760 and 50 %; on screen, start_phase being faster than the ms, 3.1 s for 1.35, and 0.7 s with the auger as before), spade adds spade_ore to iron_finish, plate slows the home stove (home_pct, also in WOOD STOCK), not the tent's.
Art here: draw_smithy in art/bunker.py, by hand (python3 art/bunker.py aqua smithy), its fires in draw_smith_fire. High detail: art/hd/smithy.py paints the room with either fire lit or out. The room's picture is the cold one, and src/hd_smithy.inc lays over it what the fires change (X_SMITH_LIT), the furnace's mouth and the hearth's flames, which burn while you forge and 20 s after (forge_lit). The small picture is made from it, art/scripts/smithy.py.
A fish spear (ahing, 10 iron) for big fish seen under the ice was in the plan with the mock and is not built: it needs a mock of its own first.
Running (Silver, Dec 23), everywhere: double tap left or right walks on by itself, triple tap runs on by itself (R.run with auto_dir, taps
within spam_ms), stopped the same way. run_energy 6 points a second (8 was a bit much, Silver), at run_stop 20 (Silver, Dec 23; was 0) back to a walk, which goes on. Art: anim.py 'run' (row appended to the committed atlas),
run_pct 132 of the walk, on skis run_ski_pct 138 of skiing (Silver; 120 and 125 until Dec 26, when both got 10% faster). bear_charge went from 40 to 50, then 70 (faster still, now that you can run). Both numbers Claude's.
The hunting ladder (Dec 25; PRs 92, 95, 98 and 102 joined): each animal gives what the next one takes. The first wolf's silver (wolf_silver 1) tips 10 arrows, 3 fell the bear (4 until it went from 10 arrows to 8) and 13 the werewolf (Silver; was 5), so it always takes more than one batch.
The werewolf's fang (Silver, Dec 25: a drop): every kill adds one to S.fangs (v44's old pad byte, no save bump). No use yet; the plan is a hook from the river neighbour. The popup (NP_FANG, art/scripts/fang.py) opens 2.5 s after
the kill (R.fang_at), and for fang_pop_ms (2000) buttons don't shut it but still work, as you were just shooting. beast_got_you leaves the fangs. A row in the pack; hints on the radio and from the river neighbour, who greets you differently with one.
Werewolf (Dec 25, an idea from the players: something worse behind the bear's cave that only silver hurts, a libahunt rather than a vampire as it is Estonian; the numbers are
Claude's): burrow_open = the winter's first bear is shot (S.bear_suit) and the den is empty. A salmon there, raw or not (burrow_a, ACT_BAIT with act_flag 1) sets S.were 1, and it comes were_wake_ms later
from anywhere in the cave. On later visits it prowls near the den as the bear did (prowl, shared with the bear; were_speed 18; Silver, Dec 25) until you are within were_notice_px. Once silver has hit it, or it has been killed (were_roams: S.were_hits or S.were 3), it roams the whole cave instead, WERE_EDGE 40 px from either end (Silver, Dec 26: it only seemed to turn up when you came close, as its rounds end 360 px short of the rope). There it turns back after were_turn_pct 25 of its stops, not half of them, or it would hang about in one part (number Claude's). It can stand under the rope, so it doesn't notice you before you are down (ACT_CLIMB_DOWN), and then it howls first. While you are not in the cave it always roams all of it, whatever its wounds, and draw_were draws it from the forest above too, with a glow at its eyes (WERE_EYE, printed by libahunt.py), so you can choose when to climb down (Silver, Dec 27: it should be seen to roam from on top of the cave). So climbing out no longer puts it back in the den: it stays where it is, sniffs about and turns towards the den. S.were 0 in its burrow, 1 out, 2 dead, 3 back again: S.were_rest counts the time since it died in 4-minute steps (WERE_REST_MIN, sim_minute; the last pad byte, so no save bump, and a werewolf killed in an older save starts from 0),
and at were_respawn_min 480 (Silver, Dec 25: 8 h, and it goes on roaming the cave as the bear did) it prowls again with no salmon. Only the first gives the head and the speedrun time; S.were_hits; both old pad bytes, no save
bump. arrow_hits: a plain arrow falls off, a silver one is used up (AH_GONE). S.were 2 and 3 also keep the wolf off you, whatever you wear: it never gets mad (arrow_hits). burrow_a refuses the salmon with fewer than were_arrows silver arrows on you. From the salmon on (S.were not 0) no new bear moves in that winter (bear_alive; a bear already there stays until shot, and the werewolf waits for that):
one asleep in the den shut off both the veins and the bait, so without silver left you were stuck. were_notice_px is 120, the bear's (was 180, while it waited in the den). Before its first wound its rounds end 10 px from where you mine, so you mine
while it is at the den's end: a careful bot got all 3 pieces unseen in 18 of 18 headless runs, in 1 to 4 minutes, without tapping (Dec 25, before it roamed; not measured since). Roaming, it passes the veins and can get between you and the rope.
Harder (Dec 25): were_arrows 5 to 13 (Silver), were_charge 80 to 95 (between your walk and your run), were_hurt_ms 500 to 250. The stun mattered most: a quick shot with the maple bow takes 760 ms (60% of the draw + LOOSE_MS), and after a
500 ms stun and the 10 px knockback it had 260 ms to step back in (WERE_REACH) and wind up its arm (360 ms), so it never clawed anyone who stood and shot, whatever its hit points. In a headless fight (perfect aim, Dec 25) standing still now
loses in normal and harsh, and so does running about in the cave; shooting 3-5, running to the rope and climbing out wins unhurt in 3 or 4 trips. Times from before this were set against the easier one.
Sprite: art/scripts/libahunt.py, a rig with poses like bear.py's, redrawn Dec 25 ("really good", "scary"). were_sprite() picks the strip: were_howl for WERE_HOWL_MS (1600, was 1100) when it comes
(SFX_HOWL; draw_world leans the camera to it until were_look and shakes it), were_run far off, were_walk near, were_claw with the arm going back 360 ms before each blow (were_swipe), were_hurt for were_hurt_ms
(were_hurt_at, with silver smoke), were_die from were_die_at; once down it is drawn behind you (were_down). WERE_REACH 34 (was 24) and the arrow's hit width 16 (was 12) go with its size. It is not drawn before it
is lured out, there are only its eyes in the den. Roaming (Silver, Dec 27: a better animation; it was were_walk) it stalks low, were_prowl, 20 frames, one for every WERE_STEP 2 px, and it is drawn at whole steps, so a foot stays where it is put. Where it stops (were_stop) were_sniff: it smells the ground, then the air, every other time only the air. were_turn for WERE_TURN_MS when it goes back the other way. libahunt.png is the wiki's portrait. The strips take about 157 KB in the external flash.
Bear bait (Dec 25; the numbers are Claude's): the bear sleeps in its den (LAIR_X, c_lair from art/scripts/lair.py) until bear_bait 3 fish lie before it, as bots killed it on day 1 without fishing at all. bait_a / bait_finish (ACT_BAIT) take spare_fish(): any fish, however it was made (Dec 25, from the players: a fish is a fish; the same for the worms, the compost pile and the werewolf's salmon, salmon_at), burnt first, then raw, cooked, smoked or dried, the smallest of them, a salmon last. S.bear_bait is v23's pad byte, zero in every older save, so no version bump. bear_wake_ms 4000 after the last one (R.bear_wake, not saved: reopen the game and it is out) it comes out at LAIR_CX and is the old bear from there on. bear_asleep() is the one test: no arrow hits it, it is not drawn and does not notice you; a wounded bear is never asleep, so one half killed in an older save stays out. mine_a refuses while it sleeps, or the silver would be free. Killed, the count goes back to 0, so every new bear sleeps.
Silver (Silver, Dec 23: "silver rock in the bear cave that you can mine and smelt at the smoke sauna to craft silver arrow tips that 1hit a
wolf and can be smelted into kirp lures"; the numbers are Claude's). Save v39: ore, silver, sil_arrows, sil_kirp, ore_used, ore_out; all zero in
older saves, which means full veins. They are in the cave's back wall (Silver: not a boulder). ORE_X, mine_a / mine_finish (ACT_MINE, mine_ms 10400 a piece; any button but A stops it, as the bear is near), art c_ore and c_ore_e in art/scripts/cave.py. It is smelted
in the smithy (Dec 30; the sauna did it until then). UP_TIPS at the anvil; the silver it takes is silver_cost(), not in RECIPE. The silver kirp (3 tiers, 15/20/25 % sooner, 3 silver each) is gone
(Silver, Dec 27: "get rid of the silver kirp for our silver lures"): kirp_back() gives 3 silver a tier back when a save loads, S.sil_kirp stays in the save, always 0. S.sil_arrows counts
how many of S.arrows have tips; bow_update nocks one only with the wolf ahead (wolf_ahead), the bear out of its den and ahead of the maple bow (bear_ahead), the werewolf ahead (were_ahead) or no plain ones left, so there is no
button for it. A tip that hits the wolf or the bear is used up (R.arr_sil), the arrow lands as a plain one.
On the bear a silver arrow counts as bear_silver_pts (3; Silver, Dec 23), so 3 fell it instead of 8. It still needs the maple bow.
Since Dec 30 (Silver: "iron arrowheads are needed to kill the bear") a plain arrow bounces off it unless there is an iron head left (iron_heads, arrow_hits), as from the first bow. That silver still goes in without iron is Claude's reading.
More different sizes (Silver, Dec 26: "the actual sizes more diverse, not just classification"; numbers Claude's): in roll_size small_pct (12) % of catches are up to small_by_pct (35) % under the kind's
usual smallest and large_pct (6) % up to large_by_pct (9) % over its biggest. With a fat worm or nature's thanks no small ones and twice the big. Trophies reach far past that, so the records stay rare. Not in the net.
Trophy fish (Silver, Dec 21: the hiscores' top fish must be rare, not shared by everyone): sizes used to stop at a fixed
cm with a weight set by the cm, so players tied at the top. Now one catch in trophy_one_in (40 at the top level, ~50 at
level 1; size_lvl_pct 25, Silver, Dec 22: the level "shouldn't matter so much" for size) outgrows its kind's range; each further trophy_step_pct (3%) is half as likely, 15 steps at most. Weight comes
from the length in mm and varies +-5%. Top level perch of 750 g or more: 0.07% by the shore,
0.15% on far ice (a million catches each); only trophy fish get there. Far ice (Silver, Dec 22: "the fish like the shore
actually but the biggest deeper"): bites as fast as the shore (was 25% sooner), smallest the same, biggest a tenth of the range longer.
Real sizes (Silver, Dec 22: perch should reach 750 g at least, but "should be really rare"; checked against FishBase, the
Finnish record list and Estonian catch reports): perch GK 125 -> 135, pike GK 55 -> 63, perch 14-33 cm (was 34); the
other eight kinds already sat inside the real ranges. fish_ok takes old and new weights.
The server's fish_ok must allow this (docs/fish_ok.sql) before the game goes live, or it drops these records.
Radio room (Silver, Dec 18, save v26): a second dig face at the core's right wall (RADIO_X = OFS+512, 56 px,
art/bunker.py radio -> room_radio.png has the aerial wire; the mast is drawn at run time over the sky, draw_mast, tune mast_h 64,
with a fluttering rag and a blinking red light, Silver: tall, out into the sky).
6 spruce + 4 pine (tune radio_spruce/pine). A at the radio opens the panel: weather now, the fish that bites well,
the next change and news (A: next story). Weather: WEATHER table in game.c, a new kind every wx_period_min (360)
from S.wx_seed, never the same twice in a row (wx_kind: (p + 2r) mod 9, r 0..3, then a per-winter shuffle); each kind names a fish, which gets hot_pct (35) of the draws in its
pool (und) or at its own depth (kirp, see "Each fish has its place"), before the others share the rest, and bites after hot_wait_pct (70%) of the wait. News: NEWS table plus a few about
your own winter (news_text). The dial glows and notes rise while it plays; it goes off when you climb out.
Between the stories come TIPS (true rules of this game, keep them in step with tune.h) and FACTS (real fish facts).
The tips and the bottles' messages (NOTE) are one set, post() (Silver, Dec 26): the radio plays all of it, a bottle's message under A MESSAGE IN A BOTTLE!, and a bottle has the next one of it, a message and a tip in turn, then the rest of the tips.
The radio's texts come shuffled (R.news_seed, new each time you sit down), none again until all have been, and its three tunes in random order, never the same twice in a row (Silver, Dec 26). 99 texts at most, those about your own winter counted (Silver): a new one takes an old one's place. Until then the news went story, tip, fact from a place set by the hour, and the music always began with the harmony.
The core's calendar shows today's day number in black in the middle of its page (Silver; it replaced the tallies).
Real clock (Silver, Dec 18): the clock on screen is the device's local time. S.t still counts game minutes from 480;
gt() = S.t + S.t_ofs, and clock_sync() moves t_ofs to the real local time (plat_utc_offset(): web = browser zone,
G&W = 0, its RTC is local) on load, every frame and at a new winter, so no timer moves. The public page uses the
plain device clock (the old testing-tool offset was dropped Dec 21); only the dev dashboard shifts time. Days change at midnight.
A at the bed = sleep: food drains at 75% (also while the game is off), any button wakes you. Sleep animation:
art/sleep.py -> people/sleep.png. More rooms are dug to the left, one at a time, in a fixed order: stand at the dig face
(the bare earth at the left end), A shows the cost, A again pays the logs and digs; the room is ready as soon as the
2.4 s dig animation ends (Silver: no waiting; dig_min 0). ROOM table in game.c (Dec 18 order, Silver: cellar before
woodshed): workshop 6 spruce, fish cellar 8 spruce 2 pine, woodshed 10 spruce (Silver, Dec 24: spruce only, was 4 spruce 6 pine), puskar room 4 pine 8 birch. A dig_min above 0 brings back a wait. Each room is a 72 px
picture (room_*.png) that bunker_build() stamps into the unpacked world, with the dig face left of the last one.
- Workshop: the workbench (crafting needs it). Saves from before v8 get it, since they had the workbench.
- Woodshed: the log box holds 60 logs instead of 30 (tune.h box_cap, shed_cap); logs fill its racks. Sled
  logs that do not fit stay on the sled. Digging a room (all of them, room_pay) takes logs from the sled first, then the box (Silver, Dec 24).
- Fish cellar: A stores every fish in the pack but the raw ones (Silver, Dec 22: they stay for the stove) and the burnt ones, UP opens it (Dec 25: pick which fish; before, UP took the first one of PILE_ORDER at once): R.show_pack 2, a place for each kind with how many there are, cellar_piles / cellar_input / draw_cellar; A takes the one that has been there longest, and it stays open. UP, A is the old quick way. Up to 60 (150 with upgrades: the last tier of the cellar and the woodshed, Silver, Dec 23, takes silver_per_store 3 silver + 8 birch at Crafting 8, numbers Claude's. Save v43: S.cellar grew in place to 150). Four more tiers since save v53 (Silver, Dec 27: 3 roe for 25 more fish, up to 250; CELLAR_ROE, roe_cost, cellar_roe_step 25, roe_per_cellar 3; Crafting 8 and 100 XP are Claude's). For that the cellar's fish became a Stored of 6 bytes instead of an Item of 8 (the age when stored in 16 bits, 45 days at most), the old pack18 went, and SAVE_MAX is 4088, all a 4 KB flash slot holds; load_save moves what comes after the cellar. cellar_item and cellar_items give Items back; nothing goes bad there.
- Smoke sauna: A hangs a raw fish on the lines, a log pays for smoke_per_log 4, smoked after smoke_min (see Smoking fish). Smoked fish never goes bad and gives 25% more food (smoke_food_pct).
Item card: in the pack (TIME) the first D-pad or A press picks an item and shows it 4x big with its size
(fish caught from now on remember cm and weight in the item's spare bytes, no save change), food, bone meal
and time until it goes bad. B leaves the card, B again closes the pack.
Bone meal (save v11): in the pack the D-pad picks an item; A on a fish asks, A again grinds it into
bone meal (perch and burnt fish 1, pike 3: tune.h meal_perch, meal_pike). The count shows in the pack as BONE MEAL
and is kept for a potato-growing room to come. B or TIME closes the pack.
Rooms, the dig and the cellar are part of the winter (save v8) and start over with a new one.
Crafting: workbench in the workshop, the angler hammers for craft_ms (4.8 s, before act_speed_pct). Bones come from cooking and smoking (perch 1, pike 2). The bench top is 16 px above the floor, at the angler's chest (Silver, Dec 24: 6 px lower than before; bunker.py draw_workshop).
Workbench list (Silver, Dec 20, one scrolling list since Dec 22): CRAFT_ORDER, CRAFT_ROWS of them on screen, UP/DOWN moves R.craft_sel (held: every 120 ms, stops at the ends; a new press wraps), a scroll bar on the right.
Fibres and cord (Dec 25, an idea from the players; all numbers are Claude's, tune section Cord): the bark of the old willow in the bog, and a bird's nest with luck (nest_fibre_pct 15,
nest_fibres 3, out of the empty nests). The first version's nettles, river willow and spruce roots at a stump are gone. The willow stood between the two pools; since Dec 25 (Silver) it stands at the west end of the bog of then (WILLOW_X, BOG_OLD + 40) in place of the outer of the two birches there:
NTREES_W is 14, Save.trees_w keeps 15 slots and tree() skips slot 0. at_willow gives way to a standing tree that is nearer (the birch at BOG_OLD + 96). It gives fibre_willow 6, enough for both bows (5 left you one short, an 8 h wait in the middle of the werewolf speedrun), and its bark is back after willow_back_min 480 (both Silver). A within chop_reach_px walks you to it (R.chop_to = TO_WILLOW) and
ACT_FIBRE strips it: three pulls of anim.py's 'bark' (row appended to the committed atlas), bark_step says where he is and draw_willow bares the trunk along with his hands, a third a pull, from the stripped picture (gfx_clip_y1). The willow is not in TREE_POS: it can't be chopped, and birds and nests leave it alone. willow.png has it whole and stripped (art/scripts/willow.py). Keep WILLOW_X off the X of a
treasure map (TMAP): A strips bark there and would never dig. UP_CORD at the bench turns cord_fibres 3 into S.cord, each bow, the maple one too (Silver, Dec 25), takes bow_cord (cord_cost); a bow you have stays.
No save bump, all in old pad bytes: S.fibres (carried, beasts take them), S.cord (at home), S.willow_wait (minutes left, counted down in sim_minute).
Longline (Silver, Dec 27: "between the ordinary und and the net", a line with more hooks than an und between two holes, and the net better still; the numbers are Claude's, tune section Longline): UP_LONG at the bench, Fishing long_lv 8, long_cord 3 and 10 bones.
It hangs and is set like the net below and shares its code: the gear_ functions take g, F_NET or F_LONG (201); which one goes into a hole is gear_for (the one with an end in, else the net first). Each of the long_hooks 6 (Silver) takes a small fish out of the pack (hooks_bait, the kind chosen last first).
S.hooks has them, 2 bits a hook, the next to bite in the lowest: place in BAITS + 1. S.long_min counts as S.net_min, up to long_every_min 30 (Silver) a baited hook. gear_take gives the bait back.
In all else it is an und (Silver, Dec 27: it works like an und, everywhere): gear_water lets it into the first river from trout_lv (no bait, trout or grayling) and the black river from black_lv (the biggest bait first), but not from one water to another. Each fish is drawn when it bites (long_bite, S.on_hook, save v53), so the hour counts: burbot at night, the wels in its own hour, helped by a big bait (S.hook_cm). long_lift_finish gives them an und's sizes, trophies, records, counts and whole XP (count_catch, shared with land_finish), and in the rivers they get off as often as from an und (line_esc). The flag goes up with the first fish. What stays its own: long_every_min, whatever your rod and level are, and one line for all its hooks.
S.hooks and S.long_min are old pad bytes. To stay ahead the net went from 8 fish, one in 90 min, to 12, one in 30 (Silver): full after 6 h; load_save cuts net_min to that. Each of the two takes one of your lines (Silver, Dec 27), from its first end on: lines_out. longline.png is only for the wiki.
Fish net (Dec 25, an idea from the players: fishing should count for more; all numbers are Claude's, tune section Net): UP_NET at the bench, made once a winter for cord
(cord_cost) and a Fishing level (fish_need). S.net_min (old pad bytes, no save bump) is 0 = not made, else 1 + the minutes fished: sim_minute counts it up to net_every * net_cap,
so it works with the game closed. gear_lift_finish draws the fish when you lift them, takes what fits in the pack and leaves the rest. Ordinary sizes, no trophies, no records sent,
net_xp_pct 50 % of the XP. A fish trap by the shore was made with it and taken out before it went live (Silver, Dec 25); its save bytes, pad_trap, are zeroed on load.
It hangs (Silver, Dec 25: two holes close together, an und in each, no bait fish) between two lake holes hole_gap to net_span (112 px; Silver, Dec 27: a bit further, was 80) apart, so another hole can be between them (gear_at leaves that one alone), not the tent's and none that rests. Its ends are holes with
fish = F_NET (200, no fish kind) and a ready_s that never comes, so they stay open and never bite. Together they count as one line (lines_out; Silver, Dec 27; none for a day, 2 before) and not as holes (drill_room), and the hole that makes the pair may be one over the limit. No save bump: the holes were saved already. net_set (UP, before the
baited line when net_fits) puts an end in, gear_take (UP again) lifts the fish first and then takes both ends out. S.net_min counts only while both are in (gear_out) and starts again at 1 when they come out.
draw_net draws it as wide as the holes are apart; net.png is only for the wiki. Far ice or not is asked where you lift it: more bream and zander there.
Spoon lures (Silver, Dec 27: "instead of actual spoons make it wooden lures we can collect", "wood tiers, small bonus, soup need only water", "make a lot of the low tier ones before u make a higher tier rarely"; from
Dec 24 they were wooden spoons, a wood sink that levels Crafting, and soup needed one). Any wood, 1 log 1 lure: UP_SPOON, spoon_finish; the code still says spoon. Save v45: S.spoon[wood][paint], this winter only like the
rest; the spoons players had became lures of the same wood and rarity, no new save version. One ladder of 8 (Silver, Dec 27: "the fancy lures should be top tier with silver and normal tiers should be according to wood tiers";
20 kinds and 1 to 10 % by wood and paint for some hours): LT_ 0-3 are the bare ones, spruce to maple, then red, perch, gold, silver. The save still has the wood of a painted one, lure_have() adds them up, so nothing is lost;
lure_n() finds one count. The paint is luck, better with a better wood: spoon_red_pct 4, spoon_perch_pct 2, spoon_gold_pct 1 and spoon_silver_pct 1 are maple's, birch has 3/4 of them, pine 1/2, spruce 1/4, the rest bare wood (Silver, Dec 27, yes to the table; the numbers are
Claude's). For some hours it was the same from any wood: 25 spruce logs gave a fancy one 84 % of the time, which beat pine, birch and maple before you could chop them. Now 36, 59, 74 and 84 % for the four woods, without silver.
Balance (Dec 27, measured with jig_draw, all shop lures, rod 3, level 33, worm): a lake bite 17.0 s with the gold lure and 14.8 with the silver one (13.0 and 12.7 with the 3rd silver kirp before), at the river's bottom 34.9 and 30.3 (26.4 and 25.9), a lake und 10.8 and
9.4 min (10.8 and 10.6). The silver lure takes 400 spruce, 200 pine, 133 birch or 100 maple logs on average; by regrowing stumps that is 2 to 3 h of cutting everything, but 17 h for maple, as there are only 2 of those trees.
Silver: with silver_per_lure 1 smelted silver in hand each one has spoon_silver_pct 1 % (from maple) to be silver, and only then the silver is used (Claude's; the other fancy ones take none: Silver, "only top tier silver"). They are in S.spoon_sil
(save v54). It goes on by itself (spoon_ms 3600 each) until the wood is out or spoon_keep 10 logs are left in the box; one press always carves at least one. R.craft_open 2 is the rack (draw_rack, UP at the bench). lure_bonus (numbers Claude's):
the best one you have makes the und's lines and the jig bite sooner: lure_wood_pct 1 for each step of the wood (1 .. 4), lure_red_pct 5, lure_perch_pct 6, lure_gold_pct 8, lure_silver_pct 20 (Silver; 10 while there was a silver kirp), on top of the neighbour's lures, worms and the
rod; not the longline and the net, which keep their 30 minutes. The best one is also on the jig's line (Silver, Dec 27: "make the lures
actually be in use when jigging"; draw_line_lure): instead of the willow leaf, else above the worm or the neighbour's lure, which still show; and hanging from the fish's lip while you reel. draw_lures hangs all 8 on the string under the
saw, with a loop for each one still missing (three strings for the 20 until the ladder). Drawn again from a mock Silver said yes to (Dec 27): lure.png the big ones for the
rack and the card, lure_line.png front, side and back of each for the line and the chest, lures.png for the string; art/scripts/lure.py. On the line it spins as it sinks, LURE_H is the gap it keeps over a worm or a kirp,
and in a fight it hangs before the lip, on the side the fish looks to. The rack: a yellow frame round the one in use, the arrows only pick one to read about (R.rack_sel). The jig's message names it and its %.
Rod (bites -10%/tier), sled (+5 logs/tier; a 4th tier, Silver, Dec 24; tiers 3 and 4 are forged since Dec 30, see the smithy;
its 5 new places lie over the old pack12 in the save, so no new save version), stove (logs +25% heat/tier), lures (bigger fish, pike -10%/tier).
Tier 1 needs spruce, tier 2 pine, tier 3 birch; Crafting level 1/3/6.
Bucket: 1 spruce, then the big one (4 pine, 4 bones, Crafting 3), then the maple one (Silver, Dec 26: a last upgrade for bones and maple; 4 maple, 30 bones, Crafting 8 and three times the water are Claude's).
water_cap is S.bucket times WATER_FULL, for the one on the sled and the one at home alike.

Colour: 8-bit. The frame and all art are palette indices, one byte per pixel. art/export.py builds the palette
from the art: indices 0-15 are the original 16 colours (C_K, C_B2, ... in assets.h), and any other RGB colour a
PNG uses is added after them, up to 255 colours (PAL_COLOURS). Index 255 is the transparent pixel in sprites.
Sprite rows are RLE: 1 byte for a transparent run, 2 for a colour run, literal stretches for detailed rows.
Languages (v15, Silver): English and Estonian, switched in the GAME menu (LANGUAGE: ENGLISH / KEEL: EESTI), saved
and kept across winters (S.lang). game.c writes every text in English; tr() swaps a whole text or a text piece
(ss() pieces, say(), and everything gfx_text draws, via gfx_tr) for its Estonian one from lang/et.py, which
tools/lang.py turns into src/lang_et.inc (and lists any game.c text still missing a translation). The font has
Õ Ä Ö Ü Š Ž as glyphs 128-133; gfx.c reads them from UTF-8. New texts: add them to lang/et.py, keep them short.
Pace: woodcutting swings every tune.h swing_ms (800 ms, was 1.2 s; Silver: make the wc animation faster). The
number of swings per log follows, so chop times stay as Silver set them. act_speed_pct (actions) and walk_speed
are knobs too, left at the old pace (100%, 23) after Silver said only woodcutting felt slow.
Dec 21 (Silver: "animations so slow it feels the game is lagging"): act_speed_pct 160, then ("a bit too fast")
130 (landing a fish 3.2 s -> 2.5 s; Dec 24, Silver: cooking and crafting slower per item, cook_ms 5440, craft_ms 4800 and
spoon_ms 3600, twice and for spoons three times what they were, Claude's numbers), +XP text pop_ms 2400 -> 1100 -> 1500, rising 12 px.
Dec 25 (Silver: catching a tiny bit slower): land_time_pct 115 stretches ACT_LAND only, its times and its strips (act_pct), 2.5 s -> 2.8 s. Dec 27: a longer flop, a shorter hold (flop_ms, keep_ms).
Chop till the sled is full (Silver, Dec 24): when a tree falls swing_update picks next_tree (nearest standing one of the kind
within chop_walk_px 360, Claude's number) into R.chop_to; input() waits for the fall, walks there and calls chop_start. A is
ignored on the way, opening the pack only pauses it, anything else stops it. Not saved.
The nearest tree (Silver, Dec 25: no "walk to a tree" when one is close, A walks there; chop from both sides): tree_at is the nearest standing tree
within chop_reach_px 32 (Claude's number, about half the gap between two trees), else the stump you are at (14 px); the panel, the hint and A all use it. With a treasure map
in the pack the reach is 14, or A could never dig on open ground. A sets R.chop_to as after a felled tree, R.chop_go says when he may set off. chop_spot is 13 px from the tree
on your side, S.face is the side while chopping. R.fall_left and Tree.nest_l (the last pad byte, no save version bump): the tree and its nest come down on the far side.
The chop strip (Dec 25, redrawn: the blade flipped over in mid-swing, had holes when turned, and an arm hid the face): 8 frames of 150 ms, impact on frame 5, so CHOP_LEAD is 800 of 1200.
anim.py has the axe's head drawn by hand at three angles (AXE_HEAD), both hands are on the handle, the edge is left out while it is in the wood. Only its row was put into the committed atlas.
Bird's nests (Silver, Dec 24: A picks it up, not an item; 10% silver, 30% bones, 30% worms, 30% nothing; since Dec 25 15 of those 30 have fibres and 15 a map, so a nest is empty only when you carry a map): one log in nest_one_in (100, Claude's; 30 was too common:
Silver, and 40 too on Dec 30: the chance is per log, and the axes and quicker stumps had made more logs an hour), gone after nest_min (8, Silver; sim_minute counts it down, so also while away). Tree.nest holds the minutes left (was a pad byte, so no save version bump), at most one a tree, art/scripts/nest.py. The silver is smelted.
Taking one opens a popup with what was in it (Silver, Dec 24): R.nest_pop, draw_nest_pop. The game goes on behind it, any button shuts it, A only after nest_pop_ms.
With a full pack a nest is not picked up, whatever is in it (Silver, Dec 24); the hint says so and A chops as usual.
Treasure maps (Silver, Dec 24: clues in the nests, a few maps, dig at the exact spot for a hatchet skin that is also 10% faster; places,
odds and the 2 silver after that are Claude's): S.tmap (TMAP index + 1) and S.hatchet are in v32's pad bytes, no save version bump. A new
winter starts without the hatchet (Silver, Dec 24). The map is an item in the pack like a jar (Silver, Dec 24): map_at, one place after the jars, lost to the wolf and the bear.
R.nest_map: the nest the staging cheat put a map in. draw_tmap inks the map from TREE_POS, DARK_TREES and the landmarks at half size, so a moved tree moves on the map too: check
the X is still on open ground (over 14 px from a tree). The dig is ACT_TREASURE, one spadeful (Silver, Dec 30: "digging the treasure chest should be single dig animation"; it was three). The golden blade is a_axe, a strip drawn over a_chop
(art/png/people/axe.png, made by art/scripts/angler.py: the golden blade for each frame of the chop, drawn over it). hatchet_pct shortens SWING_MS, the swings a log takes stay.
lang_hash went to 2048 slots, up to 1800 texts.
Kalev's things (Silver, Dec 24): the chests give the hatchet, the mittens, the thermos, in this order, then something by luck (chest_*, odds and amounts Claude's; a golden lure
is what is left of 100). S.thermos and S.mittens are in v44's pad bytes, no save version bump; for one winter, and no animal takes them, like the hatchet. Mittens: mittens_pct 15 off
the energy drain outside, times the wool socks; part 4 of the angler's part maps, always marked by art/export.py, turns red (look_map[NPARTS]). Thermos: 1 full, else 1 + the
minutes left of thermos_min 60 (Silver: every hour), counted down in sim_minute; PK_THERMOS. Art: art/scripts/kalev.py.
More clues come later (Silver).
Bottles (Silver, Dec 24: from fishing, a clue scroll or just a short message; odds, texts and the rest are Claude's): one kirp bite in bottle_one_in (30) is
a bottle, R.bottle, decided when it bites, never in place of a legendary fish. The fish stays at the hole (kfish), the worm on the hook, the hole's count as it was. bottle_finish
gives a map (bottle_map_pct 50, Silver, if you carry none) or the next post() (see TIPS); S.notes (v32's last pad byte, no save version bump) counts them, kept across winters. The popup is the nest's,
NP_NOTE and NP_BOTTLE_MAP; A shuts a message only after note_pop_ms 3000, later when it is longer than two lines (note_ms). The box is as high as the text needs (draw_wrapped, 30 letters a line). Art: art/scripts/bottle.py. Cheats: DA_BOTTLE.
Christmas spruces (Silver, Dec 24): from xmas_from to xmas_to (Dec 20 to 30, Silver's dates; Dec 1 to Jan 6 until Dec 30, and a Game & Watch just flashed thinks it is Jan 1, 2000) by the device's own date, xmas(), draw_xmas puts a star, baubles
and blinking lights over every spruce in TREE_POS. All in code, no pictures. When one falls they drop off it. Bare: the dark forest's spruces and those on the treasure map.
Tiny birds in the trees (Silver, Dec 24): draw_birds, NBIRDS 12 over all the woods, great tits and bullfinches (art/scripts/birds.py).
They flit between trees within 260 px and leave a tree you chop. Scenery only: R.bird is not saved and hash32 moves them, not S.rng.
Cook all (Silver, Dec 24: the bigger fish first): ACT_COOK chains through cook_next, raw_big picks by weight. The lines over the stove and in the smoke sauna take them the same way.
Drying fish (Silver, Dec 24: "lines that go over the stove that you can attach fish to, that dry for an hour, max 12"): UP at the stove (Silver; DOWN adds a log), dry_up: takes the dry ones down if there are any
and room in the pack, else hangs the raw ones one a press (Silver: one by one; ACT_HANG, raw_big first). Save v46: S.dry[12] and S.ndry; a raw one's Item.made is its minutes left (dry_min 60), counted
in hung_minute only while the stove burns (Claude's), also with the game off. Items IT_D1 + F_ kind - 1, ITEM_STATE 4. Claude's numbers: dry_food_pct 110 (smoked 125), dry_xp_pct 50, hang_ms 500. Staying
home eats from the lines too, after the pack and cellar (eat_choose), and FOOD STOCK counts them; the cat and the mice leave them alone. draw_dry_lines draws lines and fish in screen rows, as the
picture's rows over the stove are partly cut out (view_cut); the painted fish string there is gone (art/bunker.py lines).
Smoking fish (Silver, Dec 25: "smokeroom should function similar to fish drying"; it was instant): smoke_a, on A or UP, takes the smoked ones down, else hangs one raw fish (raw_big first, was small ones first).
Save v47: S.smoke[12], S.nsmoke, and S.smoke_paid, how many more fish the last log pays for (a log is smoke_per_log 4 fish; Silver: "approx 3 logs per set"; taken when a fish is hung with nothing paid). hung_minute, take_down and draw_hung are shared
with the drying. The smokehouse's two upgrades at the workbench are gone (Silver, Dec 25; UP_SMOKE, one more fish a log each), S.smoke_tier stays in the save unused. Claude's: smoke_min 60, 12 fish, and that they smoke without a fire to keep, as the log is paid. Cooking XP is full, given when taken down. smoke_ms is gone, hang_ms does both. The painted fish are gone from the
room's lines (art/bunker.py room smoke); draw_smoke_lines hangs the real ones, and the fire burns while there is raw fish on them (smoking()). Since Dec 27 there are two lines, seven fish and five: the low one makes room for the hatch. Staying home eats from these lines last, FOOD STOCK counts them.
Small fish dry, big ones are smoked (Silver, Dec 26): dries(), raw_for(). dry_max_g 500 is Claude's: perch, roach and ruff dry, most trout and grayling too by their weight; pike, burbot, bream, zander and salmon are smoked. A fish of unknown weight goes by the
middle of its kind. The other place says so (TOO BIG TO DRY, TOO SMALL TO SMOKE). Until the smoke sauna is dug a big fish is only cooked. What hung before the change stays.
The wall right of the ladder (Silver, Dec 24: "the ladder in the main stove room and a wall between the bedroom"): the post left of the ladder moved to its right (art/bunker.py wall); the ladder and the hatch
did not move. Since Dec 27 there is no wall (Silver: "make the changing room one single room connected to the stove room"): the ladder stands free in one plank room, and its right end is still called the changing room.
The hatch (Silver, Dec 25: "redesign the hatch and make it close when u go inside", "add snow on top", "depending how long the player has been inside"): art/scripts/hatch.py draws hatch.png, a curb of round logs
and a plank lid hinged at the back, and takes the old pole and frame out of world_v7 and world_v8. draw_hatch works the frame out from S.under and the climb (on the way up it opens when your head gets to it, LID_STEP; Silver, Dec 27: not when the climb starts;
shuts over your head on the way down, SFX_HATCH). While you are out the curb has its log front, so you walk past it and not over a hole; climbing or inside it is cut open. No weather in the shaft (shaft_px). The snow is drawn in code: S.shut_at (v47) is the last game minute you were out; the first layer lies after hatch_snow_min (10, Claude's), each of the next 4 takes twice
as long (30, 70, 150, 310 min), whatever the weather, also with the game off. It slides off as the lid goes up (R.lid_t, R.lid_snow). Looks only, nothing depends on it.
The floor by the ladder (Silver, Dec 25: "make the floor between second floor visible climb through"): bed_only (art/bunker.py bed) carries the bunker floor's front edge on over the hole, and floor_put lays it
back over the angler during the climb, so you pass behind it. A new look for the ladder itself was tried and dropped (Silver: keep the old style).
Walls in front of the angler (Silver, Dec 24): the posts between the rooms, on both floors, are laid back over the angler (walls_keep, walls_put in draw_world), so you walk behind them.
More depth (Silver, Dec 24; the walls stay thin): draw_shadow darkens the angler's shape on the back wall, pushed away from the lamps and the fire (shadow_max), and a patch under the feet. Things on the front edge
of the floor were tried and dropped (Silver). Round log walls (log_wall in art/bunker.py) in the woodshed and the sleeping room; the smoke sauna has its own.
Keep tapping A (Silver: "more like spam click", replaced the double tap): each tap keeps chopping at chop_spam_pct
200, jigging at jig_spam_pct 200 (300 until Dec 22) and mining silver at mine_spam_pct 200 (Silver, Dec 25) for spam_ms 450. Held longer than hold_ms (250) A does the same as tapped (Silver, Dec 26), also to the fish: jig_scare. The press that starts a job is no tap, and a held A starts nothing new, as everything else goes by fresh presses. The axe really swings faster (chop_start runs ahead) with chips
flying, the lure bobs faster with bubbles. CHOP_LEAD now puts the strip's impact frame on the counted hit. Walking, chopping pace and set-line/jig bite times are unchanged.
Size today (Dec 18, after maple and skis): art 284 KB compressed, whole wasm ~430 KB. World picture in RAM: 325 KB (1356x240 bytes); the
starved screen is unpacked straight into the frame when it is shown.
Test build with resources: add -DKALAMEES_TEST to the clang line (20 of each log, 40 bones, a raw perch, a raw pike and Fishing 5; trout needs 10).

Build the browser version: `./build_web.sh` (needs clang with wasm32 + wasm-ld, python3 with numpy and Pillow).
Headless check: `node tools/sim.mjs build/kalamees.wasm script.json outdir && python3 tools/topng.py outdir`.

Keys in the browser: arrows/WASD move, X/K = A, Z/J = B, T = TIME, G = GAME (menu: continue, winter, name, language, how to play, backup code, new winter),
F = fast time (60x) on/off, H = skip 1 h, N = skip 8 h, P = pause time.

The und's end game (Silver, Dec 23: fish came too fast, make the upgrades weaker towards the end): wait_lvl_pct 4 a level only up to
wait_knee_lv 10, then wait_late_pct 1; the rod takes 10, 6, 3 % (rod_und1..3_pct; the kirp's too since Dec 26), was 10 each. Level 33, full rod and a lure: a lake
und in about 12 min 45 s (was 5 min 20 s), a river one in 8 min (3 min 20 s). Lures, forecast and the kirp are as before. Numbers Claude's.

Fixes from a code review of game.c (Dec 23): a dig face asks for itself (dig_sure, DF_*): the "A again" of one no longer digs
another. A hole with a line or a hooked fish in it doesn't freeze over after hole_life_min; it does once that is out. The same for a fished-out hole until its rest ends (Dec 24). The death
screen's * compares with ever_g(), as the rec_* fields have been 0 since v30. The hint while chopping and jigging is A:FAST B:STOP.
Found and left alone: a salmon landed in a later hour uses up that hour's salmon.

Fixes from the code review before the Game & Watch (Dec 29; all that was open from Dec 23 and 25 is done, but for the salmon): a damaged save's counts and kinds
are cut to what the lists hold (save_counts, save_kinds; test_damaged in tests/save_test.c), as reading past one was a crash at every start. The boat's hint stays 3 s before the area's
name (R.boat_ms). A new winter after an edited save starts without its records and respect. An arrow looks for game every 8 px of its way, so a slow
frame doesn't carry it past a hare. food_idle_min() keeps its answer until the minute or the stores change. The page leaves Cmd, Ctrl and Alt keys to the browser, and
Enter and Space to Sound, VÄRV and the Wiki link when they are picked with Tab. submit_were takes no time under a day and 200 winters a player (docs/hiscores.sql, to be run on the server).
The wiki promised more food per Cooking level (eat_lvl_pct), which the game never gave: the sentence is gone.

Save format: Save in src/game.c is append-only. Add new fields at the end, bump SAVE_VERSION and give
them defaults in migrate(); saves from SAVE_OLDEST (5) upward load and upgrade. A save newer than the
build, or older than SAVE_OLDEST, starts a new winter. A newer one is not overwritten (R.save_newer shows NEWER SAVE: NOT SAVING;
js_save on the web and plat_save on the Game & Watch, since Dec 23, refuse to write an older version over it).
Character menu (GAME > CHARACTER): the player picks a hat, coat and scarf colour (S.look, save v7, kept across winters).
The angler (Silver, Dec 29: "just take the old original character", then "closest to the original just work on the animations"): the original one from before Dec 29, his shape, face, stance and
colours untouched. Three redraws were tried that night and taken back: don't redraw him. Two things are new. The dark lines inside him are a dark shade of the piece they lie in, not black
(soft_lines in art/scripts/angler.py; PART_LINE, and look_build() makes them fit another clothes colour); the outline round him is still black. And he moves smoother, in the same time as before:
idle, walk, run, ski (STEPS) and chop have 16 frames; climb, drill and pull 8; setline 10; addlog and eat 12, a pose halfway between each two of the old ones (smooth() in anim.py); the bow is drawn in 5 steps, was 3.
art/scripts/angler.py draws all his poses from anim.py into art/png/people with their part maps and the golden blade. The atlas keeps his older strips, which only give the times.
The neighbours and the animals (Dec 29): art/png/people has a strip for each animation, made from the big drawings and gone over by hand. The raven hops in 12. people.json has the frames; art/export.py puts them in the place of the older ones
in the atlas and gives an animation the time it had, however many frames it got. The cat is as it was.
The fox, the wolf and the hare (Silver, Dec 30: "everything for the low res should be hand drawn", then yes to a mock; the details are Claude's): art/scripts/wild.py, every pixel typed in, one letter a pixel, after the poses the HD game has. The hare is grey.
When something is redrawn in HD, Low detail gets its own drawing at its own size, never a shrunk one. A strip's ms in art/export.py goes with the speed in beasts_update, so that a paw stays where it stands: change one and the other has to follow.
The run strips are for the fleeing fox, the charging wolf and the bolting hare (h->seen). In the trot, the run and at rest the wolf's head moves a pixel, and draw_wolf_eyes has the rows of its eye.
What the fox does (Silver: "make the fox's animations and movement better, and sometimes a hare in its teeth"; the times are Claude's): fox_update, as in HD. It trots 4 to 9 s, listens, mostly noses in the snow then, mostly leaps then, and comes up with a hare in
fox_catch_pct 45 % of the leaps. That hare is its own: your three (S.hare_dead) are left alone. It is gone once the fox is out of sight; shoot the fox first and it lies beside it, for show. Near you, or hit, it runs as before (fox_flee_px, 100 px/s). Not saved.
  It runs on past its range, from FOX_FAR_W to FOX_FAR_E, and there doubles back past you (R.fox.seen); it trots home afterwards (Dec 30, Silver: "make the fox keep running not run in place when approached": it was held at FOX_RANGE and galloped there).
The snow on the ground (Silver, Dec 30: "make the low res snow a bit thicker and nicer"; the details are Claude's): art/scripts/snow.py paints it over the bands and the world picture, in five flat tones with edges set by hand, where it was nine dithered rows
with a row of black dots behind. It is a bank from row 38-44 behind you down to row 56-58, three rows into the soil, and thins out at the bog and the water. The snow on the lakes is flat too; the ice under it is as before. Two of its tones have no name (SNOW_PALE, SNOW_SHADE):
code that asks whether a pixel is snow (draw_haze, wx_drift) has to know them. After west.py, ground_rich.py or hatch.py run snow.py again.
NAME_part.png says which of his clothes each pixel is (SPR_p_*: 1 hat, 2 coat, 3 scarf, 4 mittens, 5 trousers), found by drawing him again with that piece in another colour. Fish and tools keep theirs.
look_build() makes the tables only when the clothes change. A woman to play as is shelved (PART_FEMALE 0; Save.look[3] is hers).
In bed he wears the hat colour you picked (people/sleep.png and sleep_part.png, made by art/sleep.py from idle.png: run it
after art/scripts/angler.py).
First-run hints: one-time tips (S.tips bits), kept across winters; saves from before v6 skip them.
First start (Silver, Dec 24): the game opens in the GAME menu, not in the intro. TIP_INTRO is set when that menu shuts, so it opens by itself
until then; a winter picked there in the first hour starts with all its hearts. The menu has a NAME row (MI_NAME), 7 rows on the web, 6 on the G&W.
HOW TO PLAY (Silver, Dec 24: update it, make it more fun): 7 pages in INTRO, each with a moving picture from the game's own sprites (intro_scene).
A line fits 34 letters in both languages.
Death screen: days survived, best winter, catches, this winter's biggest perch, pike and trout (* = biggest ever)
and the all-time biggest. The public web page has no testing tools and no save export/import (removed Dec 21, Silver);
the dev dashboard (build_dev.sh) is the place for fast time and skips. An old stored offset (kalamees.debug.v1 off) is still applied so those winters don't run backwards.

### The interface

Dec 28 (Silver, from a mock: "yes build the play view and the pack", "make the top and bottom bars not split just connected"). Wood, iron corners, bone-white letters and amber instead of
the navy boxes: src/ui.inc.

- WOODEN(...) sets gfx_inks, which turns the 16 named colours of texts and gfx_rect into the new ones; UNWOOD(...) inside it is for pictures that keep their own (the intro's scenes, the legends' jars,
  the colour samples). draw_box, draw_bar and hole_tag are always of wood: a yellow, red or white edge is a signal and stays, any other is a plank.
- A box inside a big frame (ui_out) gets a thin edge, only the outer one has planks and iron. Frames up to 40 px high are thin, or the catch card's last line would touch the edge. C_B2 behind something is the picked row.
- The workbench shows its stores as pictures with numbers (ui_stores). In the lure rack a white edge is the picked lure, amber the one in use.
- ui_hint draws a hint's keys, what stands before a colon, as caps (ui_cap; the intro's {A} too). They take the room of the letters and the colon, so the message beside them has as much as before.
- The colours are U_ (UI in art/export.py). To make room for them export.py gives a new colour the place of one that nobody could tell from it (SAME, a distance in CIE Lab); the ones the game
  asks for by their RGB (ASKED) stay as they are. 247 of 255 places are used.
- The pack has three tabs. PACK: the fish on the left, on the right every other thing in a place of its own with its picture and number, only what you have (stuff_n, stuff_list; the pictures that were
  missing: art/scripts/pack_icons.py). SKILLS, and WINTER with the days, the record and the luck. The catches by kind are gone from it (Silver: the fish counts are not needed).
- It opens on the tabs: left and right turn them, down or A goes into the places, up from the top row or B comes back. What A eats or drinks keeps its card number (R.pack_sel), so pack_input does the
  rest; anything else has R.pack_sel 255 and R.stuff_k. What is picked on the left lies big over the stuff: the fish with its ruler, a legend's jar or the treasure map.
- The pack's fish: fish_little() is a strip that fits a place, or a still where all are too big (small_KIND.png: salmon and wels); LONGEST has the longest that goes in, at most 40 x 15 px; draw_fish_big() has one large picture of each kind (FISH_BIG, big_KIND.png), the cellar too.
- The tags in the bunker's rooms show no counts (Silver): only when the fish are dry or smoked, NO FIRE, and the mice. The worm bed and the tank keep theirs.

## Tests

`tests/run.sh` runs these side by side, all offline (Dec 25; about half a minute, PLAY=20000 plays longer). CI runs them on every pull request (tests.yml) and before every deploy (pages.yml).
- save_test.c: tests/saves/ has a save of every SAVE_VERSION from 6 on, each written by that version's last game.c out of the git
  history (make_save.sh COMMIT), with known values in every field (fields.h, save_state.h). Today's game.c must load them all with
  everything there except what migrate() changes on purpose (moved() lists that), and save and load again without a difference.
  v5 is older than the history and is made from the v6 save. Values are written with names like IT_PC, so renumbering an enum fails too.
- rules_test.c: single rules that broke once, played with buttons and a clock. A bug fixed in game.c gets a function here.
- page_test.mjs: the page's own js_load on missing and damaged saves.
- play_test.c: random buttons, gifts and places, from every test save and 12 new winters, built with the address and undefined
  behaviour sanitizers; sane() checks the state after every frame. It reaches about 87% of game.c's lines, but not lifting the net or the longline (rules_test.c does), mining or the shops. A failure
  names the game and the frame; the same run fails at the same place. gifts() must keep to what the game itself could give, or it finds faults of its own.
- wasm_test.mjs: the same saves and a new winter through build/kalamees.wasm in tools/sim.mjs.
A new Save field: a line in fields.h. A new SAVE_VERSION: tests/make_save.sh once, and commit the save.
Found by the first run: v9 saves kept a pine where the bog's last birch stands (the willow's change to migrate() on Dec 25 left one tree out).

## Dev dashboard

A page for playing the game while changing its numbers, state and clock. It uses its own save
(`kalamees.dev.*` in localStorage), so the normal web build's winter is untouched.

    ./build_dev.sh                    # build/dev.wasm and the single-file build/dev.html
    python3 tools/dev_server.py       # http://127.0.0.1:8765/  (Rebuild, Auto rebuild, Apply to source)

build/dev.html also works on its own (file://, no server), without the rebuild and apply buttons.

- Time: pause, 1x-3600x, skip 10 min to 1 day, and an action-speed setting for chopping, jigging and animations.
- Tune: every number in src/tune.h, grouped, with the default beside it. Presets, JSON export/import,
  "Copy changes", and "Apply to source", which writes the values into tune.h and the TREE/RECIPE tables and rebuilds.
- Tables: trees (level, XP, heat, chop times) and recipes (level, logs, bones, XP).
- State: live save fields (food, hearts, stove, XP, logs, bones, gear tiers), the pack and the holes.
- Actions: teleport, give items, bite now, fill the sled or stove, set levels, kill or revive, and scenarios
  (mid game, endgame, cold and hungry...).
- Balance: what the numbers mean in play: perch a day to break even, check-ins, heat per log, chopping
  minutes per day, time from full to dead, crafting totals, XP to max, and a per-level table.
- History: food, stove and hearts per game minute (it also covers skipped time). Events: every message line with its game time.
- Graphics: ideas for other art (angler looks, perch and pike colours, stove fire, smoke, bait, an idle pose)
  and extras (neighbour, fox, raven, burbot, roach), animated side by side with the game's own art.
  "Use" swaps an idea into the game and rebuilds; "Game art" / "Turn off" goes back. Needs the dev server.
- Snapshots: keep a winter and its tuning; restoring one keeps the line timers where they were.
- Notes: a scratchpad; "Stamp state" adds the time, state and changed tuning.
- Rebuild hot-swaps the wasm and keeps the winter, so C or art changes show up without losing your place.

Graphics ideas live in art/ideas/: one small atlas per idea (<id>.png + <id>.json, the anim_atlas format),
made by `python3 art/ideas.py` (add `--sheet` for art/ideas/sheet.png with all of them). Angler and fish
ideas are art/scripts/anim.py run with a LOOK (coat, hat rows, fish colours), so every pose matches;
the rest are drawn in art/scripts/ideas_extra.py. A choice is saved in art/ideas/chosen.json
({slot: idea id}) and art/export.py swaps those animations in, so it reaches every build (web, dev,
Game & Watch). Ideas that replace game art must keep the animation names and cell sizes. Extras use the
names in OPTIONAL_ANIMS (art/export.py); when none is picked the sprite is empty (frames 0) and game.c skips
it. Extras are scenery: the neighbour sits on the far ice (x 2290, no drilling at his hole), the raven hops on the bunker roof (with a radio it flies up on the mast, draw_raven), burbot swim along the bottom
and a few roach near the ice. They are not caught and not saved. Most schools became single fish on Dec 26 (Silver: too crowded).

Add a knob: one `X(name, default, group, help)` line in src/tune.h, then use `TUN.name` in game.c.
The dashboard lists it by itself. Device builds keep `TUN` const, so the values compile to constants as before.

### The pack

Five tiers since save v52 (Silver, Dec 26: more bag upgrades; costs and levels Claude's): 15, 18, 21, 24, 27. The last three are PACK_MORE in src/game.c, with pack_cord and silver_per_pack.
Save.pack had no room to grow, and the save only 40 bytes left on the Game & Watch, so the pack moved into the place of the old 60-place cellar (cellar60, empty since v34; room for 60). pack18 is where it was, free since then and gone in v53.
The pack screen shows up to 7 rows, flatter ones the more there are, and scrolls with the picked place (ui_tab_pack).

### The axes

The axe ladder (Silver, Dec 26: a game true to RuneScape and idle games; numbers Claude's, tune section Axe): UP_AXE, forged at the anvil since Dec 30 (Silver: "all axe upgrades from crafting to smithing"; at the bench before), five of them, AXE and AXE_NAME in src/game.c. S.axe (a pad byte
after misses, no save bump) is the best one made, for this winter. wood_need() is the Woodcutting level, axe1_lv to axe5_lv: 8, 13, 18, 23, 28, between the trees' 10, 15 and 20, so Woodcutting always has something ahead.
The levels past 20 gave nothing before. swing_pct() is how fast the axe swings (with Kalev's hatchet); in swing_update a log brings another one axe_log_pct % of the time a tier. The trees set the pace, not the axe, so the second log is the part you feel. Their recipe's level and XP are Smithing's now (1, 2, 4, 10, 18), and the first four take iron, axe1_iron to axe4_iron 1, 1, 2, 4 (Claude's). The smithy takes birch, Woodcutting 15, so the first two axes come later than their Woodcutting levels say; on reaching one the message tells to dig the smithy. The row shows the level still missing, Woodcutting first. It has no stars: the name says which one is next, and Estonian needs the room.
They cost bones on purpose: this is a fishing game, and the way to a better axe goes over the ice. Bones had little use after the first hours; the bots had 1800 left after a week.
draw_angler colours SPR_a_axe, the golden blade's picture, by AXE_COL; the golden one goes before it when it is on. Burning stays at burn_floor_pct 5 from Cooking 10 to 12, then falls 1 % every 3 levels to nothing at burn_zero_lv 25; before, level 10 was the last that changed it.

### The bots: watching the early game

Bots of different play styles start the same winter side by side, to see how the first hours go (Dec 26). `./build_dev.sh` makes `build/bot.html`; open it
straight from the disk. It has no network and saves nothing, so it makes no players.

- The wall: one bot of each style, all on one clock, from 1x to as fast as it goes. Click one to see it big, with the buttons it presses, its food, stove and hearts; "Take over" lets you
  play on from there while the others go on.
- The table: when each of them first did what (first fish, workshop, rod 1...), the first to get there in yellow; beside it where their playing time goes, and the news as it happens.
- "Play many" runs winters of every style in the background and puts the middle ones in the table; those that died can be watched. The same settings, style and seed
  always give the same winter. "Try other numbers" takes `name = value` lines from tune.h, for the wall and the many.
- "They play" is about breaks: 20 min, then 4 h away means a bot goes home, its clock jumps, and it waits on the wall for the others. Winter time counts the breaks, time played doesn't.
- `node tools/bot.mjs --n 10 --hours 24 --session 20 --away 240 --tune escape_s=21600` does the same in the terminal; `--style lumberjack` shows one style with its quickest and slowest.

The bots are src/bot.inc (dev builds only, never on the live page or the device). They read the state but only press buttons, through bot_buttons(), so they can do nothing
a player couldn't. A style is one line of STYLE there: how fast it reacts, whether it taps along and pulls, what it goes out for first, when it eats, rests and feeds the stove, and the order it builds in
(WANT_*); the page and the tool find a new one by themselves. A new first thing to time is one line in BOT_FIRSTS. dev/botrun.js runs one winter with its own clock, for the page, its workers and the tool.
What they know: spruce, pine and birch up to the old forest, jigging at the depth the neighbour's task needs (else near the ice) and baited lines on the lake, his tasks and his shop (five of the eight styles do them; river tasks they swap), the stove, the bench by the fire, and the first floor's rooms with rod, sled, bucket,
spoon, pack and woodshed. They made the first three axes until those moved to the smithy (Dec 30), which they don't use. Three styles (All-rounder, Angler, Digger) then dig the ladder room (there from the start since Dec 27), altar, sauna and worm room and feed the bed up to 3 bags of bone meal at a time, keeping 60 bones. They do not hunt, trade with the river neighbour, grow potatoes, follow treasure maps, fish the rivers or the far ice, or dig the radio room and the aquarium, so "nothing to do" means nothing of those.
"Stuck" = nothing moved for 5 minutes: a fault in the bot or in the game.
Speed (Dec 26): each bot of the wall has its own thread (`wallworker` in dev/bot.html) and is told how far to play; at Max they stay within 10 game minutes of each other, and the wall waits while "Play many" runs.
While a bot only sits or sleeps the winter goes in 100 ms frames instead of 20 (bot_idle; the idea is from Carl's werewolf_sim.mjs on the branch speedrun-bot). A 24 h winter takes about 1 s on a PC.

## Game & Watch (retro-go)

Kalamees runs as its own tab in [game-and-watch-retro-go](https://github.com/sylverb/game-and-watch-retro-go)
(sylverb fork, written against commit `50c6334`). It works like the Tamagotchi app there: the code runs
from a RAM overlay that the launcher copies in from external flash.

```
gw/main_kalamees.c    platform layer: buttons, RTC, LCD, square-wave sound, flash saves, main loop
gw/kalamees_core.c    game.c + gfx.c + assets.c as one compile unit (avoids clashing with pce-go's gfx.c)
gw/main_kalamees.h    app_main_kalamees() for the launcher
gw/make_logos.py      makes gw/logos_kalamees.c: the tab's header text and perch icon (1-bit)
gw/patch_retro_go.py  copies all of the above into a retro-go tree and edits its build and launcher
```

Add it to a retro-go checkout, then build as usual:

    python3 gw/patch_retro_go.py ~/game-and-watch-retro-go
    cd ~/game-and-watch-retro-go && make -j4 GNW_TARGET=zelda EXTFLASH_SIZE_MB=4

The patcher creates `roms/kalamees/kalamees.kal`; retro-go only builds systems that have a file in `roms/`.
Every edit is anchored on retro-go's text and the script stops if an anchor is missing. Running it again is
safe; it re-copies the sources, so run it after every change to `src/` or `gw/`.

On the device:
- PAUSE/SET opens retro-go's menu (volume, brightness, quit). POWER saves and sleeps.
  D-pad, A, B, GAME and TIME go to the game.
- The save is kept in RAM and written to its 4 KB flash slot when PAUSE/SET is pressed, on power off,
  from the menu's save entries, and every 5 minutes. A build older than the save never writes over it: flash the newer build
  again and the winter goes on. Builds from before Dec 23 don't have this check and do wipe it.
- Game time follows the RTC, so set the clock in retro-go first.
- Pace: 60 frames a second, 16.7 ms each. The main loop shows every frame, however late, and the sound's DMA keeps the pace. It used
  to follow retro-go's common_emu_frame_loop(), which skips pictures until the game has caught up: where every frame was late
  it never did, so the screen froze while the game went on, and came back on the way out. As a rule of thumb the device takes
  about 30 times what a frame takes on Silver's PC (from one set of CPU samples), so keep a frame under about 400 us there.
- Memory: the overlay area (RAM_EMU) is 724 KB, and the link fails with `KALAMEES BSS overflow`
  when the game outgrows it. Since Dec 18 (build of 6f80749 was 8 KB over) three things live outside it:
  - The packed art and the font (`ART_DATA` arrays in assets.c, about 222 KB) stay in memory-mapped
    external flash, in retro-go's `.extflash_emu_data` section, and are read from there while drawing.
    SHADE, the palette and the frame offsets stay in RAM.
  - woods_keep (about 41 KB) and the two buffers of fish.inc (18 KB) are allocated in ITCM (64 KB, otherwise unused) when the bunker is built.
    gw/kalamees_core.c sets both up; the web build keeps them as plain arrays.
  - Since Dec 29 the texts on screen and the Estonian table (about 65 KB) are in external flash too: a line that
    gw/patch_retro_go.py adds to retro-go's linker script puts them beside the art.

  The rules, input and panels are compiled small (-Os), what draws the world each frame fast (-O2): `SMALL_CODE` and
  `FAST_CODE` in game.c mark where each part begins. All of it at -O2 is about 40 KB more code. New code that runs for every
  frame of the world belongs after a `FAST_CODE`.

  `tools/gw_size.sh` works out both sizes without retro-go (every pull request runs it) and fails when the game gets too big. Dec 29: about 673 KB of
  RAM and 1160 of flash, so about 45 KB of RAM free with main_kalamees.c. Its flash limit is a guess from the free space of Dec 26, to be set right by a full build.

  Before Dec 29 it was nearly full: 21 KB of the 724 is free (Dec 26, build of db6f485 with the darkest forest, which takes about 21 KB itself;
  Dec 18 had about 250 KB free). The web build has no such limit, so check the device build before merging anything big:
  `./deploy-kalamees.sh --no-pull --no-flash`, then on the Pi
  `grep -E "_OVERLAY_KALAMEES_BSS_END =" build/gw_retro_go.map`: it must stay below 0x24100000 (0x240fb220 with the faster drawing of the darkest forest, 19 KB free).

  | In the overlay | Dec 18 | Dec 26 |
  |---|---|---|
  | Code and constant data | 71 KB | 263 KB: code 188, text on screen (string literals) 46, tables 29 |
  | BSS | 402 KB | 440 KB: world_pix 318, g_fb 75, the rest 47 |
  | Free | about 250 KB | 21 KB |

  So it is code that fills it, not pictures: a new picture goes to external flash (about 696 KB free there), a new system
  costs RAM. The palette is the second limit: 247 of 255 colours are used (see The interface). Drawing time is the third, see Pace above.

  Where the 724 KB comes from: the STM32H7B0 has 1 MB of AXI SRAM (0x24000000-0x24100000), plus
  DTCM 128 KB, AHB SRAM 128 KB and ITCM 64 KB; none of it can be added to. retro-go gives the first
  300 KB of the AXI SRAM to RAM_UC, which holds the LCD's two RGB565 framebuffers (framebuffer1 and 2,
  150 KB each, shown and drawn in turn), and the other 724 KB to RAM_EMU, the overlay every app
  shares. The ways to get room back, cheapest first (none of them done yet):
  - Build the game with -Os in place of -O2: about 63 KB less (measured by compiling kalamees_core.c both ways). It will
    draw slower, by how much is not known; the drawing functions can keep -O2 with an attribute and give back part of it.
  - The string literals (46 KB) to external flash, where the art is: a change to the linker script that gw/patch_retro_go.py
    makes. Not tried. LANG_ET and the other big tables (about 10 KB) can go the same way with ART_DATA.
  - AHB SRAM: about 124 KB free (retro-go uses 0xF00 for audio). Uncached and slow, so only for data
    touched rarely; not g_fb. Use ahb_malloc() (gw_malloc.h; reset by emulator_start()).
  - ITCM: about 5 KB left after woods_keep and the fish's buffers, through the same allocator.
  - DTCM: not spare. retro-go's own .data/.bss (60 KB) and the 20 KB stack live there, with about
    13 KB of heap headroom.
  - world_pix (325 KB) is the biggest item and ours to change: picture rows 102..125 and 234..239
    are never shown with today's view settings (about 40 KB), but LZSS back-references, the room
    stamps and the web dashboard's live view_cut make dropping them a device-only export; keeping the
    world packed and unpacking only what the camera sees saves more and is more work.
  - Drop g_fb (75 KB) by drawing straight into the LCD framebuffer in RGB565: a large rewrite, since
    gfx_light and the recolouring work on palette indices.
  - One LCD framebuffer instead of two would give RAM_EMU 150 KB more, but means patching retro-go's
    linker script and LCD code for every app, and the screen would tear. Not recommended.

Pack card: the large picture (draw_fish_big; cooked, smoked, burnt recoloured by fish_lut built in RAM) with a cm ruler under it when it has a size (Silver). art/scripts/fish_hd.py
(detailed fish, Dec 17) is not used: Silver preferred the old pictures in the water and in the pack.

Lake catch (Silver, Dec 17, save v16): jigging (DOWN, "kirp") gives perch or roach (tune.h roach_pct); UP sets
the line (Dec 20, Silver: UP und, DOWN kirp, A water; was A) ("und") baited with a raw roach (else perch) from the pack, pike or burbot. The kind is
drawn when the line goes in but the hole only says BAIT until it is landed (no plain line: Silver).
Roach and burbot (F_ROACH, F_BURBOT; items IT_RR/RC/RS, IT_LR/LC/LS) cook, smoke, spoil, store
and grind like the rest; art/scripts/new_fish.py makes their icons and flop frames from the picked roach / burbot
ideas, and they hold / pile like perch / pike. Numbers are mine (tune.h roach_* / burbot_*).
Double tap left or right (within tune.h double_tap_ms, 300) walks on by itself until any button, the other direction or the end of the area (Silver). Opening the pack or the GAME menu and a new winter stop it too (since Dec 23).

## Online records

Silver (Dec 20): players have a 5-letter name (Save.name, v32), random at first since Dec 22 (name_random; nobody is asked), changed in the GAME menu (Dec 24) or the clothes corner; the radio's RECORD FISH page shows, in
the EVER column, the weight of the heaviest fish of each kind and who caught it (in that order since Dec 26, Silver). Under the list is only what isn't in it (Silver, Dec 26, to make room for 15 kinds): the length, when, and your own best if it isn't the top one. Platform calls
plat_send_record / plat_world_record (G&W: stubs, shows your own). The browser (web/shell.html, `online`)
talks to the Supabase project "kalamees" (ref sojgudqwywecoctevxzs, eu-north-1) with the publishable key,
through two SQL functions only: submit_record(p_player, p_name, p_fish, p_cm, p_g) keeps each player's
heaviest per kind, best_fish(p_player) returns the heaviest per kind with a mine flag. Table
fish_records has RLS on and no policies, so the key can't read or change rows directly. A random
player id lives in localStorage (kalamees.player.v1).
A catch heavier than your own best and the list's best sets R.catch_rec = 2 (land_finish): the catch card says
TOP OF THE HISCORES! for 6 s with the level-up sound. No list (offline) or an edited save: only NEW RECORD!.
The catch card is at the top of the screen (Silver, Dec 24; it was in the water), over the sky; a level-up banner at the same time goes to its old place in the water.
Longest winters (Silver, Dec 20): table winters (player, winter = S.wx_seed, name, mode, harsh = hard_all,
minutes, alive), submit_winter(...) every 15 game minutes (Dec 22; was an hour) and when a winter ends (winter_online in game_frame),
top_winters(p_player) gives list 0 (all) and 1 (harsh) top 10, each player's best once, plus the caller's
row. The page reads all the lists at start, every 5 minutes, 3 s after sending something, and when the player
comes back to the game (Dec 22: phones freeze the 5 minute timer, so short visits kept an old list).
Bear speedrun (Silver, Dec 20): Save.bear_min (v33) = minutes from S.born to the winter's first bear; table bear_runs,
submit_bear (first value kept), top_bears(p_player) (fastest first); the radio's 6th page (list 2 of plat_top_winter).
Werewolf speedrun (Dec 25): since the hunting ladder the bear has to be baited and falls to silver, so its old times don't compare. The werewolf takes fishing, crafting and
all three hunts. Save.were_min (v48), table were_runs and submit_were in docs/hiscores.sql (first value kept, a new name is taken over), list 4. radio_list() shows it on the 6th page as soon as
it has a row; until then, and on a server without the new SQL, the bear's list stays there. Bear times are still sent. A werewolf killed before v48 has no time.
Longest hardcore (Silver, Dec 30): the radio's 5th page, list 7. plat_send_winter gets harsh = 2, and only then does the page call submit_winter with p_hardcore, so a server without the new SQL still takes every other winter. winters.hardcore is taken away again when the winter goes on as another one, and an ended winter keeps it. hiscores() gives mode 3 for these rows, in list 1 too (their names are red there).
This week's biggest fish (Silver, Dec 26: instead of the longest normal winter): the radio's 3rd page, list 5, each player's heaviest fish of any kind, the best 50. land_finish gives
every fish to plat_send_catch; the page (online.landed) keeps the week's heaviest in localStorage kalamees.week.v1 and sends it with submit_week, again at every load until the server
has it, so a fish caught offline counts if the page is online before the week ends. Weeks run from Monday 00:00 UTC (Claude's), table week_fish, checked with fish_ok. Fish from the net have no records and don't count here either.
Without the new SQL on the server the page says NO FISH YET THIS WEEK. hiscores() still gives list 0 (winters not harsh all the way) for old pages, the game doesn't show it, nor the place in it on the starved screen.
Scrolling and facts (Silver, Dec 22): hiscores(p_player), docs/hiscores.sql, gives every list in one call: the best 50
plus your own row, with the hours since the winter began and the player was seen, and their biggest fish
(plat_top_info). The page falls back to best_fish / top_winters / top_bears (top tens, no facts) when hiscores fails.
Deaths while away (Silver, Dec 22): submit_winter also gets p_dies = winter_dies(), sim_minute run ahead on a copy until
the death, sent every 15 minutes and when the game is put away (winter_away in game_suspend). sim_minute must stay
free of rnd(), or the forecast is wrong. hiscores() lets the time grow until then and shows the winter as ended after;
it stores nothing, so a player who comes back alive, or played on offline, is alive again with the next send.
An old cached page that can't read a newer save sends nothing (off_air, Dec 25): the winter it makes up instead was taken for
the player's newest, and the real one for ended.
Second chance (Silver, Dec 23): once a winter (Save.second), the starved screen offers A:SECOND CHANCE. It is like being
killed by the bear (second_chance calls beast_got_you): in bed, 1 heart, what you carried is gone, food stays at 0, the
mode stays. The winter goes on but is not harsh any more (hard_all 0). Time while dead doesn't count. Once a winter and
not once a player: Claude's reading. Online it is a new winter (winter_id: wx_seed is odd, the second one even), so the
harsh result up to the death stays in LONGEST HARSH. List 0 no longer has the winters played harsh all the way (Silver
picked it the same day). Only hiscores() changed; the fallback top_winters still has them all.
UP/DOWN moves R.radio_sel, the picked row's facts are drawn under the list (winter_info).
Cheating (Silver, Dec 20: "as safe as possible with only this Supabase"): web/platform_web.c signs the save
(8-byte keyed hash after it; an unsigned save counts as edited since Dec 21). An edited save sets
Save.tampered for the rest of that winter and sends nothing (a new winter clears it; v36 cleared it once). Save export/import was removed Dec 21.
Silver: never punish legit players (fast bears, offline play), cheaters are
removed by hand. So the server only caps a winter's growth to its own clock after the first sighting (first_min =
the first report, trusted), caps a bear time to the winter it saw, and checks fish against land()'s formula and
top sizes (fish_ok mirrors GK and tune.h: change both together).

IP addresses (Silver, Dec 23, to tell bots from players): docs/player_ips.sql. Triggers on winters, bear_runs, were_runs, fish_records and
save_backups write (player, ip) into the private table player_ips, and a nightly pg_cron job deletes an address 30 days after that
player last used it. The page sends nothing new and no function returns it. src says cf (Cloudflare's header) or xff (a client can fake it).

Staging page (Silver, Dec 21): https://silvadamarga.github.io/kalamees/staging/ goes to the newest open PR from this repo
(main when none), rebuilt by .github/workflows/pages.yml on every PR push and on main. It has its own save, player id
and settings (localStorage keys start with staging.) and never submits online records; a yellow tag names the PR.
Every open PR (Dec 25) is at /staging/pr-N/ and main at /staging/main/; the picker top left (web/staging_pick.js) changes between them.
The PR's text from GitHub is under the game, and INFO top right goes to it (in phone landscape INFO opens it over the game, and it
opens by itself the first time you play a PR). tools/staging.sh builds each PR as it would be merged into main, so an old branch has the newest
cheats too; one with conflicts is built from its branch alone, and its text says so. Each PR has its own save
(keys start with staging.pr-N.), because two PRs can give the same new SAVE_VERSION different fields; main has the plain staging. keys.
A PR that doesn't build is greyed out in the picker and stops neither the live game nor the others.
Cheats (Silver, Dec 23): a tap on the yellow tag opens them: skill levels, every live save field, teleports, time skips,
a treasure map in the pack or in a nest by the nearest tree (Silver, Dec 24: clue scroll spawn). Quick buttons (Silver, Dec 25) dig all rooms,
give all gear and upgrades, fill the stocks or do everything at once; "Go to" a room not dug yet digs them all. They are the
dev build's hooks (src/dev.inc), so only the staging build has them: build_web.sh with STAGING=1 adds
-DKALAMEES_DEV; the live game is built without. Skipped time is kept (kalamees.skew.v1) so the clock never runs backwards.
Try it locally: STAGING=1 ./build_web.sh, then open build/staging/index.html. All of staging, with the picker: tools/staging.sh DIR/staging, then serve DIR.
Dec 21 (Silver): smoking a fish took smoke_ms 900 (was 2720) until Dec 25, when the smokehouse (now the smoke sauna) got lines like the stove's. One-shot action strips
now always play whole within their phase. CHARACTER left the GAME menu: A at the coat peg and boots in the
changing room right of the ladder (SP_CLOTHES, hint A:CLOTHES / A:RIIDED) opens it.
While the catch card is up (at the top since Dec 24, it hid the text until Dec 26) the +XP text is beside you, pop_card_dy px lower.
+XP text (Silver "still too slow, add frames"): pop_ms 1200, rises pop_rise 18 px with ease-out from pop_y 12, so it
moves almost every frame at first.
The first wolf's silver (Dec 25, an idea from the players; the 1 is Claude's): almost all silver was behind the bear, so silver arrows only ever met the wolf, who falls to 3 plain ones. wolf_silver goes straight
to S.silver, smelted, together with the fur: S.bed_fur marks it, so nothing new is saved. Only the first, as a wolf comes back every hour. A save whose wolf already fell gets none.
Wolf fur bed and wolf headdress (Silver, Dec 21): the first wolf killed in a winter sets S.bed_fur and S.wolf_head = 2
(on Dec 25 and 26 the head was the werewolf's; Silver, Dec 26: the wolf's again. Any wolf gives it while you have none, so a winter whose first wolf fell in between gets it from the next)
(both in former pad bytes, zero in older saves, so no SAVE_VERSION bump). Fur bed: asleep, food drains fur_sleep_pct 50
(was sleep_pct 75) and energy comes back at rest_x_fur 7 (5 without; until Dec 27 only the last of it was faster); draw_bed_fur() draws the pelt pixel by pixel (no sprite),
before the angler when awake and over the sleeper's legs when asleep. Wolf head: art/scripts/wolf_head.py (19x12, same
anchor as the bear's suit_head), worn over a grey hat; it replaces the bear's head if both are on. Character menu row WOLF
ON/OFF (8 rows max now, step 18). Numbers mine.

Dec 21 (Silver: smoke room full of smoke, no chimney, fish on strings): art/bunker.py draw_smoke has no chimney and no smoke cabinet any more; sooty walls, a low stone hearth with smouldering chips, three sagging clothes lines (clothes_line), the low one over the hearth (the game hangs the fish since Dec 25), and a baked haze (Art.haze). `python3 art/bunker.py room smoke` (or room workshop/shed/cellar) redraws only that room picture snapped to the current palette (no other picture or palette change). The moving smoke is smoke_room() in game.c, drawn before bunker_lights: per pixel a density (pool under the ceiling, a plume over the hearth, a rolling band at the beam, two value-noise layers with the slow one warping the fast one, drifting up and right) dithered into 5 steps of smoke_lut (palette pulled 13..65 % toward a warm grey, built once in RAM), thin spill past the right post. Hanging a fish sets R.smoke_puff: thicker for 6 s. Tune smoke_room_pct (0 = off). ~1.6 KB wasm, 1.3 KB RAM.

Dec 21 (Silver): the woodshed is dug before the fish cellar again (RM_SHED 1, RM_CELLAR 2; the SP_ spots, ROOM costs, ROOM_SPR and the shed lantern light follow; art/bunker.py ROOMS too). Save v35: a save with exactly 2 rooms (workshop + cellar) gets the woodshed as well, so its cellar and fish stay. The woodshed's logs are whole round logs stacked with their cut ends out (Silver: properly stacked, not split; about the size of the surface trunks): SPR_a_log_ends from art/scripts/log_ends.py, 8 frames of 5x5 = tree kind (TR_ order) x a big or slightly smaller end, bark/sapwood/heartwood snapped to the current palette. Up to 53 ends in rows of 11 and 10 in each other's gaps, dark showing between them. Workshop (Silver): a green desk lamp on the bench's right end; its arm and shade sit at rows 96..101 so on screen they join the base at 126..129 across the view cut.

## Keeping the save safe on the web

Dec 21: iOS wiped a home screen app's storage (name asked again). The web page now:
- asks for persistent storage (`navigator.storage.persist()`), so the browser keeps it when space runs low (not in Firefox, which shows a permission popup for it);
- keeps the save as it was at start under `kalamees.save.bak` and loads it if the main copy is missing or damaged (readSave, Dec 25;
  before, a damaged copy was written over the backup first and the winter was gone);
- never writes an older save version over a newer one (a stale cached build would otherwise start a new winter
  over it); it reloads once for the newest build instead. `sw.js` fetches with `cache: 'no-cache'` for the same reason.
- updates itself (Dec 22): build_web.sh puts one build id into index.html and sw.js; an open page reads sw.js every
  5 minutes and on coming back, and reloads for a newer id on coming back or after 10 minutes without a button.
  A new sw.js also reloads open game pages from before this (they don't answer its message).
- The death screen ignores presses for its first 1.5 s, so the tap that opens the app can't skip it.
None of this survives iOS clearing all of the site's data; that needs a copy off the phone.

### Online save backup

Every player's save is copied to Supabase (`save_backups`, one row per player id, via `submit_save`) at most once a
minute and when the app is put away. Each player gets a random 6-letter restore code (no I/O), shown under BACKUP CODE
in the GAME menu and BACKUP in the clothes corner (never by itself: Silver, Dec 22) once the server has stored it; the server keeps only its sha256. On a wiped or new phone GAME in that
box types a code (RESTORE A WINTER); `restore_save(code)` returns the player id and save, the page stores them
and reloads. Staging never uploads. The G&W has no backup (`plat_restore_status` 3 hides it).

## Jigging and river balance

Dec 22 (Silver: the kirp is a bit too fast after the upgrades, the river feels like a gimmick): level, rod, lure, far
ice, forecast fish and tapping A all multiplied, 120 s down to 9 s (3 s tapped). The jig now has its own numbers:
jig_lvl_pct 2 a level (the und kept wait_lvl_pct 4 until Dec 23), jig_spam_pct 200. The 20 s floor with every bonus (jig_floor_s) went on Dec 23 (Silver); only a 5 s safety minimum is left.
The river pays for the walk: trout 90 min of food and 35 XP (was 60 and 20), grayling 70 and 28 (was 50 and 16),
trout_jig_s 240 (was 300; 288 since Dec 26). River jigging uses the SILVER MINNOW, as its text always said, and the BLOODWORM JIG is for
the lake only. Numbers mine, plan okayed by Silver.
Dec 23 (Silver: it is a fishing game, make the level 1 kirp faster at the start): the lake jig takes jig_wait_s 60 at
level 1 (was 120) and goes in even steps to jig_top_s 49 at the top level (50 at level 30, the same as before there). jig_lvl_pct is now
for the river only. Rod, lure, and forecast work as before. Numbers mine.

Dec 23 (Silver): every skill goes to level 33 (max_lvl, was 30) on the same XP curve, 12288 XP. The fifth and last line
comes at Fishing 30 (Silver: 5, not 6; the step at 10 went, Claude's pick). XP was always counted past the top, so an old save with enough of it is at its new level at once.

## Touch buttons on the page

Dec 23 (a friend's iPhone 11: A and B did nothing in landscape; not confirmed on the phone yet): web/shell.html keeps every press for
at least one frame (tapped), as a tap shorter than a frame was lost. A and B take touches a bit outside the button (.ab button::before),
like the D-pad's zone, and turning the phone scrolls the page back to the top: Safari has had bugs where touches on position:fixed
land beside it (WebKit 235684, 235171). fit() also counts the height, so B stays on a low screen.

## Bottom bar

Dec 23 (Silver): a message too long for the room beside the button hint scrolls slowly to its end, rests and starts over
(draw(), tune foot_scroll 24 px/s, foot_hold_ms 1500; Claude's numbers). Before, it was cut off. R.msg holds 95 bytes (was 47).

## The kirp's depths, pulling, and the und's bait

Dec 26 (Silver: up and down set how deep you jig, then up pulls the fish out; hands-free jigging only for certain fish; the fish go where they live in nature).
Plan okayed by Silver, which fish and all numbers Claude's. No new save version.
- Depths: DEP_TOP, DEP_MID, DEP_BOT (R.jig_dep, not saved; the game starts near the ice). jig_row() is where the kirp hangs, bed_row() follows the drawn bed by hand: change
  it with the picture. has_mid() is false in shallow holes and the rivers. The roach and ide that swim about were moved up to where they bite.
- What bites: kirp_fish(x, depth, fast, key), with lake_small() for the common ones. Everything random in it comes from kirp_key(): the weather's seed, fish_xp, the hour, the hole, the depth
  and S.misses (saved in a v51 pad, so opening the page again doesn't bring a lost salmon back). So moving, stopping or reloading is no new draw, a catch or a miss is. R.tap_key remembers per depth that the draw was tapped, so a scared whitefish stays away.
  Hole.kfish and kleg now hold only a legendary fish (LEG_DEP: each kind at one depth); an ordinary kfish in an older save is ignored. kirp_leg() rolls once for the hole, not once a depth, or dipping through all three would triple the chance.
- jig_move() keeps the wait's progress; once the fish is in sight (JIG_SEEN_S) the wait starts over. Late in the game waits are shorter than that, so there every move starts over.
- The bite: the last strike_ms (3000) of the wait (jig_bite 1). UP hooks the fish (jig_bite 2), and it comes up as long as UP is held (Silver: hold the button and the fish moves up): R.reel counts
  to reel_all(). strike_ms of slack and it counts as not pulled. UP held since before the bite hooks nothing, or a stuck button would fish by itself. But UP pressed in the last
  strike_early_ms (2000) before it doesn't move the kirp (it cost the whole wait, up to 3 minutes in a river), and still held at the bite it hooks the fish (R.up_early).
- A pulls as UP does (Silver, Dec 26): the block above "keep tapping A" in input(). R.a_pull is an A pressed for a pull and still held: it hooks, reels (R.reel_up) and doesn't work the jig fast afterwards.
  An A held since before the bite, to jig fast, hooks nothing, as with UP; the bar then says PRESS A AGAIN. In the last strike_early_ms before the bite a first A is no tap, so it scares no whitefish; one within 0.9 s after a miss isn't either.
- A landed fish is on the ice for flop_ms (2400, about 2.1 s; 880 until Dec 27, Silver: longer), and flops at flop_speed_pct 125 % (Silver, Dec 27: "a bit faster but not shorter"; number Claude's): more flops in the same time, the heave out of the hole is as before. The catch and its card stay for keep_ms (3500), a usual one, with nothing on its card, for keep_mid_ms (1800; 5000 and 2500 until Dec 27, Silver: a bit shorter; numbers Claude's): hold_ms() (Silver: pause, 5 seconds, keep or release; "take the picture and release, hidden mechanic"): R.keep_min, keep_ask(), let_go(). The fish is in the pack before that, so closing the game keeps it. A or nothing keeps it,
  and A goes straight on (Silver, Dec 27: "a: continue fishing"), but he has it in his hand for KEEP_MIN_MS (400) at least. With the longer flop a catch you tap away takes 2.5 s, before 1.9, so tapping is no faster than it was. B (Silver; DOWN for the first hours) takes a picture (flash, click), the fish drops back into the hole and swims off under the ice (draw_set_free, while he jigs again): catch, XP and record stay, a salmon takes its roe along. The bar says A:KEEP FISHING B:RELEASE, after an und A:KEEP B:RELEASE
  (the button was a secret for the first hours; Silver: the secret is the bigger fish, not the buttons). Legendary fish and bottles are held up as before.
  The card says UNDERSIZED or OVERSIZED (Silver; size_class(), under_pct 35: undersized are about 2 in 5 hands-free and 1 in 4 pulled, oversized 1 in 13 (Silver: more common; by the sizes, see small_pct); the rest have no text). It takes turns with NEW RECORD! and TOP OF THE HISCORES!. Letting an undersized one go adds 1 to S.respect (Silver: respect points, in the hiscores), kept across winters. Every respect_every (3) of them
  a banner says MOTHER NATURE REWARDS YOUR KINDNESS and the next thanks_fish (5) fish you land roll their size thanks_tries (2) times more (S.thanks; Silver: a bit bigger, the next 5 catches). That the fish get bigger is the secret:
  no text in the game, GUIDE.md or the wiki tells of it. They don't say either which fish earn respect (Claude's).
  Respect online: let_go and online_sync call plat_send_respect, table respect and submit_respect in docs/hiscores.sql (the number only grows, at most one fish in 10 s after the first report), list 6, the radio's 6th page.
  Without the new SQL on the server the page says NOBODY YET.
  Hands-free each fish takes about 4 s longer (not in the XP rates below).
- While a fish is on (jig_bite), left and right do nothing (Silver: they walked away from it); B stops.
- B always stops what he does (Silver, Dec 26; the exceptions are Claude's): act_stoppable() and act_stop() in game.c. The actions there take and give nothing until they are done, so they end at once, and the bar says B:STOP. A hole half drilled
  is gone. It is in S.holes from the start, but not drawn, nor its light, until he is through (half_drilled; Silver, Dec 30). During a kirp landing B sets R.jig_quit: the fish still comes, no new jig follows (at the question B lets it go, and B once more stops). Walking on by himself, B only stops, without the room's info or the bow, unless there is something to shoot.
  Not stopped: cooking until the fish in the pan is done (by then you see whether it burns), climbing, and the short actions that have already happened when they start.
- Reeling in is a little slower (Silver, Dec 26: a bit slower, then less than the first try; number Claude's): reel_ms 700 to 750. The XP rates below are from before that.
- The fight (Silver: a meter, so you have to let go when the pull is too high, like actual fishing; the fish moves around and pulls the line; numbers Claude's): fight_step(). The fish rests and runs by turns.
  Holding fills R.pull by fight_pull + strength * fight_pull_str % a second, and strength * fight_run_str more in a run, when it also comes up at a quarter of the speed. At 100 % jig_take(hi, -1): it tears loose, a perch too,
  but a legendary fish stays (a bottle doesn't pull). The strengths are FIGHT[] for a middling fish, and the size makes it 60 to 140 % of that, more for a trophy, fight_max at most (Silver: heavier fish pull stronger). An oversized one needs fight_over_pct (20) % more reeling too (Silver: a bit longer; about a quarter longer in all, reel_all()). So roll_size() is called when
  the fish is hooked, and land() keeps that size: perch, roach and ruff come up by only holding, the salmon hardly ever does (0 % with the first rod, 3 % with the best). fight_room() keeps the fish's mouth in the water, and R.swim narrows to 0 at the ice.
  The meter hangs where the kirp's timer was before the bite (Silver, Dec 26; it was in the sky over the hole): draw_pull(), under jig_row(), at the height of the BITE! tag, its word below it. It stays there while the fish comes up.
  The rod and the reel show the meter (Silver, Dec 26; the shapes and pitches Claude's). ct_rod() (catch.inc) draws the rod by code, a spring from nearly straight at 0 % to bent double at 100, trembling from PULL_HIGH on; so the first four frames of
  'jig_hook' (anim.py) have no rod, and they are how far he leans back (hook_pose()). HOOK_HAND in game.c is where the front hand is in them: change it with the picture. A fish that comes up by itself has no meter and goes through all four.
  reel_click() clicks only while the line comes in: 500 Hz every 170 ms at 0 %, 1900 Hz every 70 ms at 100, and from PULL_HIGH on every other click is a low creak. In the last REEL_NEAR (20) % of the way up the clicks come every 70 ms whatever the meter says, the pitch stays the meter's (Silver, Dec 26: when really close, then fastest; the 20 is Claude's). Letting go is silent. It doesn't use sfx(), so it never cuts off another sound.
  The hooked fish (Silver, Dec 26: more realistic while pulling in, then dialled down a bit; the numbers are Claude's): fish_pose() keeps how it lies in R.f_* and draw_hooked() (fish_hooked() in fish.inc) lays it along a bent spine from the mouth, which stays on the line's end. Nose up while
  it is reeled in, steeper near the ice, nose down in a run, turning round in a quarter of a second, the tail beating as hard as it swims, a small shake of the head when it is held in a run. R.swim gathers speed and glides on (R.f_v). The meter and the reel are as before.
  Later that day (Silver: make it better; how is Claude's): the strike jerks the fish up, and it rises in tugs, in step with the rod's pumping (R.f_bob, pump_ms(); only the picture, R.reel is as before). The line goes straight down
  through the hole before it slants, and hangs in a bow when nobody pulls (R.f_sag). Near the ice the fish hangs nearly straight down.
  Every landing, hands-free and the und's too, brings the fish up the line and straight up through the hole, seen in it and over the ice (draw_hooked()'s hole), as high as the rod's tip (LAND_UP), with a splash (draw_splash()). Then it is
  heaved over the edge of the hole while he still sits with the bent rod (ct_landed() in catch.inc, 390 ms) and flops there as big as it was in the water, but not under FLOP_MIN px (flop_pose()).
  While he jigs, the fish that will bite comes to look at the kirp, noses at it and goes round it (ct_visit()); one that is lost shoots off (ct_flee()). The lift after a fight takes 480 ms (was 360) (land_y(), land_pose()).
  No luck after the fight (Silver): the rivers' chance to get away (river_esc_pct, asp_esc_pct, wels_esc_pct) is only for the und.
  At the ice jig_take(hi, 1): a second try at the size as the altar's. When the time runs out only
  self_hook() fish land (perch, roach, ruff; the eel did for a few hours, Silver: not in the black river); others are missed (S.misses, the worm goes). A bottle (R.jig_bottle) comes up by itself too. A legendary fish stays, costs no worm and
  bites again after the next fish (R.leg_rest). When both bit again until pulled, they ended hands-free jigging: only half of the simulated sessions filled a pack of 12.
  UP within 0.9 s after a miss does nothing, or a late pull would move the kirp.
- The free fish within FIGHT_CLEAR px of the line are drawn with every other pixel while one is on the kirp (fish_look()), and the free salmon not at all while it is the one, or you don't see which is yours.
- Und: lake_big(bait, far, night) from the und_* numbers; the pike goes first when they pass 100. und_night() uses the clock on the screen when the line is set. bait_input() chooses the bait when there
  are several kinds, the box over the hole names the fish; bait_item() takes the smallest of the kind, in the black river the biggest. The first river's und gives trout and grayling_line_pct 30 % grayling (Silver, Dec 26; only trout for a while), so its button says LINE, not TROUT. The net has its own small fish, net_small() and the net_* numbers: the odds the kirp had before the depths. Its big ones are as with a perch by day.
- Hands-free (Silver: don't nerf it too much, but no more fish for it): the lake's wait is shorter instead, jig_wait_s 43 and jig_top_s 35 (were 60 and 49; later on Dec 26 52 and 42, and both rivers 288: Silver, jigging 20 % slower, as the points' upgrades help too; not the baited lines), and tapping there speeds it up
  less, jig_spam_lake_pct 140 (200 in the rivers), so a tapped jig is as fast as before. Hands-free loses the least at the bottom, where all but the zander hook themselves; near the ice it loses the ide, half way down the whitefish, at the bottom the bream too since they moved there.
  Any fish landed without UP gives afk_xp 9 (Silver: always the same XP), and a pulled one its own XP but never less than that, or pulling a ruff would pay less than waiting.
- The end game (Silver, later on Dec 26: jigging is too strong, mostly in the end game; numbers Claude's): level 1 is as before, but what multiplies there gives less. The rod's tiers take 10, 6 and 3 % off the kirp's wait, as off the und's (were 10 each; rod_wait_pct() is for both),
  the silver kirp (gone since Dec 27) 15, 20 and 25 % (20, 30, 40) and the level in the lake down to jig_top_s 50 (42). With all of it, a worm on and no forecast, a lake bite takes about 15 s and 11 tapped (9 and 6 before), a river one 31 and 16 (22 and 11).
- Balance (from before the weaker end game, so level 33 gets less now; simulated, 2500 bites each, with the fight, a player 0.35 s late, 1.5 s between jigs, no worms or lures, rod tier 0 at level 1 and 3 at level 33), Fishing XP an hour at levels 1 and 33:
  hands-free near the ice 640 and 1130, at the bottom 720 and 1240 (900 and 1550 before Dec 26, so about 72 % near the ice, and a bit over half of the weight).
  Tapping and pulling in the lake near the ice 1270 and 2200, half way down 1630 and 2770, at the bottom 1380 and 2320 (1520 and 2550 before). Under the far ice half way down 1750 and 2960, at the bottom 1580 and 2650.
  At levels 20 and 33 the first river's bottom 2310 and 4140 (1810 and 3700 before), the black one near its ice 2600 and 4780 (2150 and 4220 before; with 35 % asp it was 2870 and 5380). The rivers give nothing hands-free.
  Each river has one best depth: the bottom of the first from about level 20, near the ice in the black one, where the bottom had only eel then (3430).
  More kinds (Silver, Dec 26: not the same fish all the time, like the eel; which ones and the numbers Claude's), after those rates. No kind is more than two thirds of a depth in the lake or the rivers (without the forecast): half way down roach_mid_pct 20 % roach (35 later that day) and
  bream_pct 16, bream_far_pct 24 (were 0, 8 and 15; perch were 87 % of a tapped jig there; later that day bream went to the bottom), the river near the ice trout_top_pct 35 (was 20), the black river trout, burbot and zander (see there). XP a catch, not simulated again but worked out from the odds with A tapped:
  half way down about 8 % more, the river near the ice 4 % more, the black river the same near the ice and 7 % less at the bottom. Hands-free loses a few more bream half way down.
  In the tasks an eel and a grayling count for more and a bream for less, by the same odds, and fewer eels are asked for.
  The pull was made a bit harder later that day (Silver; fight_pull_str 5 to 6, fight_run_str 4 to 5), the XP stayed the same. A player 0.35 s late lands everything but the salmon with the first rod (69 %).
  Half a second late the salmon comes up 13, 22, 38 and 66 % of the time with rod tiers 0 to 3, the asp 27, 40, 63 and 99 %.
  Tapping UP evenly without looking at the meter (120 ms on, 120 off) also lands nearly all but the salmon (35, 53, 75 and 97 %) and the asp with the first rod (72 %), but takes some seconds longer. Left so until somebody has played it.
- Cost: about 4.3 KB more code (game.c for the Cortex-M7 with clang, before and after) and the fight 2.7 KB more. With the crystal headlamp of the same day counted, by estimate less than 1 KB of the Game & Watch's memory is left, so it may not fit. Not built for the device yet.
- Zander on the kirp was 14 and 20 % of the tapped jigs at the bottom until "Each fish has its place" below. It was 6 and 12 for a few hours, and then the bottom paid the least of all depths.

## Each fish has its place

Dec 26 (Silver: most kinds should have a main depth or bait, with the weather, the tasks and bigger fish near the bottom counted in, and kept simple; the numbers are Claude's). No new save version.
- Depth, by what the fish do in nature where that is known (bream, trout and eel feed at the bottom): bream moved from half way down to the lake's bottom (bream_pct 10, bream_far_pct 15), its legend too, and half way down is the whitefish's
  place (whitefish_pct 40 of the calm jigs, roach_mid_pct 35). In the first river trout keep to the bottom (trout_kirp_pct 60) and grayling near the ice; in the black one trout near the ice (black_trout_pct 55) and eel at the bottom.
  Asp near the ice and eel that bite in winter are the game's own. The free bream swim lower in the picture (NEW_SWIM).
- Weather: kirp_hot() gives the forecast's fish hot_pct of the draws at its own depth, now also the zander (only when A is tapped), trout (the first river's bottom, near the ice in the black one), grayling and burbot. This ended Silver's rule of Dec 23
  that the weather doesn't change how many of the river's fish are trout.
- Size: a kirp fish at the bottom gets deep_tries (1) more roll of its size and keeps the bigger. Not the salmon: it bites only there and is hard enough to land.
- Zander went down to zander_tap_pct 8, zander_tap_far_pct 12 (14 and 20) to pay for it: without that the bottom gave 20 % more XP and 35 % more food than before.
- Balance, by real frames (2500 bites each, tapped or calm, whichever is better, all weathers, levels 1 to 33, against the version before): the lake's bottom 12 to 15 % more XP (8 to 12 % with fat worms or after day 8) and about a fifth more food; half way down
  7 to 11 % less, under the far ice 13 to 16 %; near the ice the same; the first river's bottom 3 to 6 % more; the black river the same within 1 %. Hands-free at the bottom loses about 10 %, for bream don't hook themselves.
- Tasks: a trout pays 4 points and he asks for 2 or 3 (6 points and 1 or 2 before). The bots, 20 winters a style: 28 to 59 points an hour played, 8 % less to 6 % more than before. By kind: bream 105 to 62 an hour, zander 102 to 84, ruff 67 to 58, whitefish 72 to 97, the others within 3.

## The neighbour's fishing tasks

Silver, Dec 26: "make the neighbour give fishing tasks that give points that can be used for all the upgrades he gives", balanced and suited; like Slayer tasks in RuneScape. The kinds, counts and numbers are Claude's.
They took the place of his order of the day (3 perch for 6 spuds, once a day). No new save version: S.task, task_left, task_cm, task_n, task_run, line and points are former pad bytes; order_day is now the day of the last free swap.
- TASK[] in game.c: the kind, its level, the count at that level and at the top one, and `each`, tenths of a point for one fish. The rivers' levels (trout_lv, salmon_lv, black_lv) count too: task_lv().
- Suited: task_ok() leaves out what you can't catch now. Eel and asp need the headlamp, a salmon has to come by within task_salmon_h hours. Wels is never asked for: only a line gets it, and only while one is there. Kinds whose level you reached less than task_new_lvls ago come twice as often.
- He takes only raw fish, the smallest that will do, a few at a time. Raw, or a cellar full of old fish would pay for every task at once. No XP (Silver: leave the XP alone).
- Swaps keep a hands-free player, who can't get whitefish, bream or ide, from being stuck.
- The strong line (S.line) slows the pull meter like a rod tier and helps the river lines; bites come no faster, so XP grows only by the few more salmon and asp that are landed. The neighbour's silver waits for S.bed_fur, so the first still comes from the wolf.
- Balance, by the bots at 20 min every 4 h for a week (5 winters a style): a task takes 5 to 10 min of fishing and walking and pays 9 to 11 points on average, triples and all, about 70 to 130 points an hour on any lake kind.
  All in all 55 to 69 points for each hour played, and the shop is empty but for the silver after 6 to 8 h. Hands-free 37 an hour, the Line setter 28. The bots don't fish the rivers, so those tasks go by the kirp's odds and waits with A held: 40 to 80 points an hour at the levels where they open (walk and triples not counted), the same as perch, roach and ide counted that way.
- Before that, only the depth near the ice was worth anything to them; now every depth and bait has its turn.

## Bone meal and fat worms

Silver, Dec 26: "bones can be made into bone meal for stronger fertilizer for spuds and worms", and of two ways: "fat worms bring bigger fish". The numbers are Claude's. It is there because bones piled up: bots who play 20 min
every 4 h earned some 1,800 in a week and spent 152. Those who now feed a worm room spend 1,170 to 2,010, and their Fishing level at the end is about the same (51, 51 and 49; before 51, 51 and 47). Measured before the bed's worms took an hour each (later on Dec 26); not since.
- A bag is 20 bones at the workbench (UP_MEAL). S.bonemeal counts the bags you carry; the field had been 0 in every save since v19. The wolf and the bear take them.
- A at the empty compost pile or the worm bed takes a bag first if you have one, else bones as before. A bag gives meal_worms 10 fat worms. So a fat worm costs 2 bones and a plain one 1: better, not cheaper, or bones would go even further.
- Fat ones are counted inside the old numbers: S.fat of S.worms, S.heap_fat of S.heap, S.bed_fat of S.wbed + S.wgrow (former pad bytes, no new save version). They grow first and go on the hook first; the aquarium gets the plain ones first.
- In the pile heap_fat also says that the compost has bone meal in it: spread_dig sets Plot.fed 2, potato_meal_yield 8 (plain compost 4), ripe after potato_fed_min 240 as with plain compost (360 without; until Dec 30 only bone meal made it sooner). Plain compost on top doesn't make it worse. White specks on the plant's soil show it.
- On the kirp (R.jig_worm 2) the wait is the plain worm's. roll_size gives fat_tries 2 more tries at the size and fat_trophy_x 2 times the trophies: a perch is 28 to 29 cm on average, not 26, over half are big enough for the neighbour's
  big-fish tasks (a third without), and trophies are 1 in about 40, not 1 in 80 to 100. The altar's luck still counts on top. XP doesn't look at size, so none of this speeds up levels.

## The tags under the holes

Silver, Dec 26: the old box (a thick frame, LINE / JIG / OUT and the time) was ugly. hole_tag draws a round-cornered tag as wide as its text with only the time in it, as the fish and the lure on the line show what it is
(small pictures in the tag were tried and dropped the same day). The lower edge fills up as the kirp's wait, the hole's rest or the net goes on; a line has no such edge, as the save doesn't know when it was set.
A bite and a full net blink red. A tag of 12:34 is 49 px, so on holes hole_gap (48) apart two of them just touch.
A fished-out hole looks frozen over (draw_frozen; Silver): a plug of new ice with snow on it that thaws from below until the hole has rested. A fat worm on the hook is drawn twice as thick.

## Whitefish (siig)

Dec 23 (Silver), save v41: a whitefish bites only on the kirp, in the lake and the far ice, and a lot more often when
the player does not tap A to work faster. F_WHITEFISH / IT_WR, IT_WC, IT_WS. Since Dec 26 it is only half way down: kirp_fish() gives it in
whitefish_pct 40 % of the calm jigs there (30 for some hours; it was 15 % of all). The first A tap of that jig calls jig_scare(), which mostly swaps it for another lake fish, so
whitefish_tap_pct (6) of the tapped jigs get one. If it was already in sight (the last JIG_SEEN_S seconds) the game says
so. A jig that begins while the last tap still counts is a tapped one. (First it was never when tapping; Silver changed
that the same day.) Worms and lures don't matter to it. No weather forecast names it, and it has no legendary one. Its record is at the save's end, like the salmon's: use ever_cm(f) / ever_g(f).
The death screen shows it once one is caught.
Claude's numbers: 15% and 3%, 26 XP, 25-52 cm (GK 90), 110 food minutes, 1 bone, 16 cooking XP.
Art: anim.py 'whitefish'. Its rows were appended to the committed atlas; a full rerun of anim.py redraws the older
hang_ rows differently, so copy only new rows over.
The server's fish_ok must know fish 11 (docs/fish_ok.sql) before whitefish records count online.

## The black river, eel, asp and wels (angerjas, tõugjas, säga), and the ide (säinas)

Dec 26 (Silver: a river in the darkest forest with its own fish, "for example asp"; the rules and all numbers are Claude's), save v50.
The kirp's fish there was the ide for a day. Silver, the same day: the ide belongs in the lake and an eel in the black river, save v51. So lake_small gives an ide
in ide_pct 10 % of the kirp's fish near the ice, on the far ice too, and so may the net (net_ide_pct 4). migrate() turns an ide waiting at a hole in the black river into an eel.
Also Silver, the same day: a bigger river, 370 px of ice instead of 220 (wider than the screen, so you never see both banks) and 12 rows deeper, and the wels (F_WELS), the
biggest fish of all: only on the und, never on the kirp.
Ice from BLACK_ICE0 to BLACK_ICE1 (DARKER_X + 640 to 1010), on_black(x). Three waters now: on_river is the first river only, on_far the far ice
only, on_lake all that is neither river, so don't test x >= FAR_X alone for the far ice. zone() gives Z_ICE there.
Rules: Fishing black_lv 20. Kirp: eel, at the bottom black_burbot_pct 40 % burbot, near the ice black_trout_pct 55 % trout (40 for some hours) of what the asp leaves (only eel for some hours; Silver: not the same fish all the time), and there an asp in asp_pct 10 % of the jigs (was 6), asp_tap_pct 25 % of those where A was tapped, the whitefish's rule turned
round. kirp_key settles it, so stopping and starting the jig can't draw again;
a first tap (jig_scare) may turn the eel or trout into an asp, never the other way. Und: live bait, asp_line_pct 15 % asp (40 until later that day), while a wels is there wels_line_pct 40 % wels, wels_big_pct 80 % with a bait fish over wels_big_cm 25 (10 and 20 at any time until later that day: a quarter of the hours have one, so the average is the same), zander_line_pct 20 % zander, else burbot (the forecast's burbot counts).
Getting away (since Dec 26 later that day only from the und): asp_esc_pct 45 % for the asp, wels_esc_pct 50 % for the wels, river_esc_pct for the others, less rod_hold_pct a rod tier. No net, no legendary fish, and none can be let go there.
The neighbour's tasks ask for eel and asp, never the wels. They are not eaten raw. Ide 28-55 cm (GK 140), 32 XP; eel 45-95 cm (GK 20: thin, 95 cm is 1.7 kg), 36 XP, 150 food minutes; asp 45-85 cm (GK 100), 80 XP;
wels 80-150 cm (GK 70: 150 cm is 24 kg; a trophy up to 219 cm, still a byte in Item.cm; Item.g stops at 65.5 kg, the records don't), 140 XP, 420 food minutes.
Items IT_IR to IT_SD come after the dried ones, so dried_of() has four exceptions. Counts and records are at the save's end (ide and asp in caught_black and so on,
index f - F_IDE; eel and wels in caught_deep and so on, index f - F_EEL).
Drawing: draw_black_river, called from draw_darker_trees after the soil, in NIGHT's colours: ice as thick as the hole's picture (its own dark hole, draw_black_hole: Silver, Dec 26), a bed, streaks and glowing specks
of the current, then its free fish. giant_ok keeps the trees off it. black_light, from draw_darkest, is the headlamp through the ice: a cone under where you
look, where NIGHT's water gets paler and the fish get their colours back. Out of the cone they keep black_fish_pct 62 % of them, a little cold (river_lut; Silver, Dec 26: they were near black), and the lake's
teal tint (water_map) is not used there. The tags under lines there (hole_box) are put aside and drawn after the dark
(hole_boxes), or nobody could read them. The red eyes don't come while you are on the ice (stalk).
Art: anim.py 'ide', 'asp', 'eel' (long, its whole body winds like a snake's: Silver; fish_cells) and 'wels' (eel_pack and wels_pack are their small pictures, like salmon_pack; in the water the wels is wels_big_*, 92 px, water_spr: Silver, bigger than its card), rows appended to the committed atlas like the whitefish's; no new palette colours.
Cost: about 9 KB more code and data (game.c compiled for the Cortex-M7 with clang before and after), so about 10 KB of the Game & Watch's memory should be left;
eel, wels and the bigger river took about 2 KB more of it. Not built for the device yet. A frame on the river takes 5 % longer than elsewhere in the darkest forest (PC).
The server's fish_ok must know fish 12 to 15 (docs/fish_ok.sql) before their records and the week's list count online.

## Salmon and the river neighbour

Dec 22 (Silver), save v38. F_SALMON / IT_AR, IT_AC, IT_AS; art: anim.py 'salmon' (rows appended to the committed atlas).
It bites from Fishing 15 (salmon_lv, Silver); below that you only see it. The salmon is drawn nearly twice a trout's
length (Silver: big; 58 px, salmon_pack is its small picture for the pack grid) and shares the river with one trout and
one grayling. The salmon and the wels take turns (Silver, Dec 26; before that the salmon came in a random hour of 4): every visit_h (2) hours one comes for an hour, visit_hour(), the salmon to this river, the next time the wels to the black one,
where you see it only then (wels_seen(): or while a line there has it and hasn't bitten yet). The salmon bait lets one salmon in 3 stay a second hour. The radio's first page tells which is there or comes next, and which after it (Silver; visitor() looks ahead). salmon_here(): its hour; gone once caught
(S.salmon_p) or while on a line. It swims visibly in the river then, and kirp_fish() gives it salmon_pct (45) of the
time at the bottom (no und since Dec 26; it was 30 % of both). S.ever_cm / ever_g hold 10 kinds and cannot grow, so the salmon's record is at the save's end: always go through
ever_cm(f) / ever_g(f). Roe (S.roe) is a counter, for eating and for the fish cellar's last four tiers (roe_cost); potatoes, puskar and roe show among the pack's stuff and take no places (Silver, Dec 22; PK_, pocket_at).
His boat (Silver, Dec 25): art/scripts/boat.py, a haabjas (an aspen dugout) full of snow at BOAT_X, its bow and an oar sticking out, only scenery so far. Coming within 12 px of it says a line (R.at_boat, once each time), and the radio has a story and a fact about it.
The river neighbour is just an NPC (Silver: no house): art/png/people/river_npc.png (art/scripts/river_npc.py made i_roe.png), RNPC_X; shop_open 2,
RSHOP table priced in puskar (Silver: puskar only), bought goods are S.lures bits 4-7 (all 8 bits are used now); salmon bait makes it one hour in 3 (Silver). Puskar takes no pack place any more
(Silver); its card comes after the fish. What he sells, prices and chances are mine.
River fish can get away (Silver; since Dec 26 only from the und, on the kirp the fight decides): land() rolls R.esc (river_esc_pct 25, minus rod_hold_pct 5 a rod
tier; not legendary fish). ACT_LAND then shows the fish dart off instead of the flop and the pose; no catch is counted
and jigging goes on by itself. River fish can be eaten raw (Silver): food_value(), raw_river_pct 80 of cooked; trout
180 and grayling 140 food minutes (were 90 and 70). Roe too (Silver): a card (after the puskar's)
in the pack, eat_roe(), roe_food_min 60. The river neighbour's shop shows his advice to eat both raw.
The server's fish_ok must know fish 10 (docs/fish_ok.sql) before salmon records count online.

## Room info (Silver, Dec 22)

B in the bunker and on the lower floor opens a small box over the snow (`draw_info`) with what the place is for:
`ROOM_TEXT` in game.c, one row per room plus the stove and the bunker; `info_at` picks the row. At a dig face it is
the room to come, marked NOT DUG YET. Any button closes it; A and B do nothing more, the others also do their own job.
B no longer draws the bow on the lower floor. Lines are at most 32 letters in both languages. When a room's rule
changes in tune.h, change its text too. +3.8 KB wasm.

True sizes (Silver, Dec 26, 28 and 29): in the water every fish is drawn by its length in cm on one scale, fish_px_m 76 px to the metre, five times the angler's own, so that small ones can be seen. True up to fish_big_px 76 px (a metre): a 70 cm pike
is 53 px, a 23 cm perch 17. Of what is over it fish_big_pct 50 % counts, FISH_MAX 110 px at most (hook_len); only the biggest salmon, the wels and trophies are that long. Until Dec 29 only 55 % of what was over 34 px counted (Silver, Dec 26: the big ones were
too big), which made a pike hardly longer than an ide (Silver, Dec 29: "general proportions to actual real world sizes", "pike seems way too small"). The numbers are Claude's. Swimmers have any length their kind is caught at, most of them a middling one (swim_cm: the mean of two),
always the same one for the same fish; one at the bait, on a line or pulled up has its own, so a trophy is seen. Nothing gets under 9 px (FISH_MIN).
The longest pictures (pike 52 and 76 px, zander 66, burbot 60, asp 68, eel 76, salmon 82, wels 100) are made by art/scripts/fish_grow.py from the longest hand-drawn one of the kind: no colours mixed, the outline drawn anew. Redraw the hand-drawn one and run it again.
Cards, the pack and the cellar keep pictures of their own.

How the fish look (Silver, Dec 29: "rework them by hand by looking searching for actual photos of each fish", "make them distinguishable but looking good and accurate"): every kind is drawn from photos and old colour plates, at each of its
lengths, in the palette's own colours; under 18 px each pixel is placed by hand. What tells them apart, keep it when one is redrawn: perch: hump, bars, two grey back fins, the front one with a black spot, red lower fins and tail; ruff: sandy, specks, one
spiny fin; roach: blue-silver, red eye, red tail; ide: brassy, grey tail, red lower fins; bream: high back, small head, dark fins; whitefish: slim, plain silver, dark forked tail; grayling: the big sail with red spots; trout: golden, black and red spots,
square tail; salmon: silver, a few black spots; asp: long, deep fork, big mouth, red lower fins; zander: grey bars, two striped back fins, pale eye; pike: duckbill, rows of pale spots, fins far back; burbot: brown marbled, long fins, a chin barbel; eel: dark
back, yellow belly; wels: dark, wide head, long whiskers. A beat of the tail only leaves out or moves whole columns, so no pixel is mixed. big_KIND.png are drawn the same way, larger.

The fish in the water (Dec 29, src/fish.inc): each kind has strips at 3 to 5 lengths, art/png/fish/fish_KIND_N.png, 19 frames: 8 of a tail beat, gliding, 2 standing still, 6 turning round (from right to left), and
2 straight ones, mouth shut and open. The nearest length is drawn as it is, never scaled, so every pixel stays whole. fish.json has their lengths and the point they turn about. A free fish (sw_*) plans for itself: bursts and
glides, a pike hangs still and shoots off, bream pick at the bottom, a school follows its leader; the weather slows it down, wakes it or sends it deeper (SW_WX), and the big ones keep near the bottom (SW_OVER), which find_bed() reads
off the picture each frame. It leans by whole columns. On the hook, in the net and on the ice the straight picture is laid along a bent spine instead (fish_bend), with a new outline around it. flop.bin is how each kind flops: two takes
of 36 frames, played one after the other (where its middle is, its roll, its mouth, 9 angles along the spine). After a change of the three size numbers the strips no longer have the right lengths (rules_test.c checks that each fish has one within 15 %).

Live bait (Silver, Dec 22): an und shows the small fish that baits it, hooked through the back and swimming on the line (draw_bait_fish), at bait_fish_pct 75 % of its size in the water (Silver, Dec 23: a bit smaller; the number is Claude's).
Hole.bait remembers its kind (a former pad byte, so no new save version; 0 = an older line, drawn as a roach). In the last 30 s it pulls
away from the big fish; once the flag is up it is gone.

Logs at home (Silver, Dec 22: the box shows the wood that is really there): the rack by the stove (python3 art/bunker.py woodbox paints it
empty) holds the logs that burn next, one end per log up to box_cap (30; Silver wanted a bigger box); the woodshed shows the rest, one for one up to 40, then squeezed into
its 53 places. Both by draw_log_stack, burned from the top. The home bucket stands at the stove's left corner, the calendar hangs over the rack.

The daily cold (tables and reasons in WINTER.md, kept ready for a wiki; Silver, Dec 22: every day harder, weeks 3 and 4 the hardest, down to -50C, a few keen players on harsh
should last until spring; spring itself comes later): cold_pm(day) is 0 up to cold_from (3), rises by the same step every day to 1000 on peak_day
(15), stays there to peak_end_day (28) and falls in a line to spring_cold_pct (50 %) of that on spring_day (99), where it stays. day_pct() = 100 + day_cold_pct (180) of
it scales food_rate and stove_pct in every mode; energy is left out. wx_temp sinks day_cold_drop (26) degrees at harshness
3, a third and two thirds of that at 1 and 2, a thaw not at all. All from the clock, no save field, so a change also counts for winters under way. food_idle_min
steps through the coming days, wood_idle_min through every coming hour of weather too (Silver, Dec 23), so it matches what the stove will burn. tools/wiki.py has the same sums (cold_pm).
The midnight message and the radio's tip about today's cold wait until there is some.
History: 250 at first, too much of a grind (Silver: play steadily every day and stock up, no grinding), so 90, rising as a square to day 15 and back to 0 on day 99;
three visits of 12 minutes a day on harsh then. Later on Dec 22 (Silver: a fishing game, not woodcutting) wood_burn_pct went from 85 to 43. By Dec 25 better gear and rules had
brought a keen player down to about 24 minutes a day at the peak, 13 on day 90 (Silver: too easy), so 180, with the shape above (Claude's numbers): about 35 again.
Hunger (Dec 25; Silver: the player must understand the rules, and keep the game simple): with no food a heart empties in starve_heart_min (720), with food it fills again
at the same speed (starve_back 1). S.starve_acc is how empty it is; draw_hud shows it on the last heart, from the top down, and a message says when the food runs out.
Lost hearts grow back (heart_regen_min) only while that one is full, and a knockout (beast_got_you) leaves one full heart. Before, any meal filled it at once: one perch
eaten by hand every 12 h kept all the hearts for good, whatever the cold.
home_upkeep adds the next log before the stove would burn out within a minute: at several minutes of heat per minute the
rest of each log was lost.
