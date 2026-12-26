# Harsh winter bear bot: plan

Goal: the first bear as fast as on easy (1h22), on a winter played harsh from start to end, without losing the fight.
Built on Dec 25, see "Result" at the end. Numbers are from src/game.c and src/tune.h (PR #89) and from headless runs.

## What harsh changes in the first 82 minutes

| | Easy | Harsh | Matters? |
|---|---|---|---|
| Hearts | 5 | 3 (`hard_hearts`) | Yes, the only real risk |
| Food, energy and stove drain | 60% | 150% (`hard_pct`) | Little: food never under 74, stove never under 475 |
| Weather | mild | mild for the first 2 hours in both (`wx_harsh`) | No |
| Daily cold | none | none before day 4 (`cold_from`) | No |
| Trees, XP, fish, recipes, the bear | same | same | No |

So the route stays the same. A heart takes 120 min of rest to come back: hearts lost in the fight are not regained in a run.

## What today's bot does on harsh

A scratch copy that only picks harsh instead of easy, 12 seeds: 12 wins, all 1h22. Hearts left: 2 in 10 runs, 1 in 2 runs.
Lowest energy seen (sampled every 5 min): 26. Below 20 the walk slows.

The bear hits once in nearly every fight and twice in some. A third hit is a loss: `beast_got_you` takes all arrows and bones.
12 wins do not rule out a loss now and then.

## Steps

1. **Choose the mode.** `start(fresh, mode)`, with `mode` 'easy' (default) or 'harsh'. `newWinter` picks the row by its food rate
   (highest = harsh) before NEW WINTER, so `hard_all` is set. Check 3 hearts after the start. Never touch the mode row again:
   leaving harsh clears `hard_all`. Pass the mode through `spawn` and show it in `status`.
2. **A fight without hits.** The main work. Limits from the code: the bear notices at 120 px, charges at 70 px/s, stops 34 px away
   and swipes 500 ms later, then every 1400 ms. An arrow makes it flinch 250 ms. A maple arrow reaches about 215 px. The bot runs at
   108 px/s, walks at 90. It gives up over 300 px away, so it can't be shot from safety.
   - Log time, distance and what the bot was doing at each hit, over 50 fights, to see why the first hit lands.
     Suspects: the last shot before the east wall (5316), and turning round too late.
   - Open from the full reach (about 200 px, now 186) with a full draw, and enter with the most room to the east.
   - Raise the retreat margin (now 0.15 s) and compare hits against seconds. A slower fight is fine up to about 10 s, but it can cost a minute on the clock.
3. **A way out at 1 heart.** Climb out at the mouth (5224) while the bear is far enough that the climb ends first. Outside it calms down
   and `bear_hits` stays, so go back in and finish. Check in the sim that a swipe can't land during the climb.
   With 5 spare arrows out of 15, also stop to craft if fewer than the hits still needed are left.
4. **Energy.** Harsh drains it 2.5 times as fast. Sleep to 100 before each wave (there is time), and keep over 45 for the fight, since running stops at 20.
   In `sleep`-less stretches (0h30-0h37, 1h00-1h11) stop running at 45 as now.
5. **Food and stove.** No change for the bear. Only log a warning at food under 30 or stove under 60.
6. **Bog birches.** Same rule as easy: all 10 birches, with 40, 96 and 442, before the second pines.

## Tests

- A fight-only mode in `tools/bear_sim.mjs`: save the game at the cave once, then replay that save with 200 seeds. Takes seconds a fight, not a minute.
- Pass: 200 of 200 won, 2 or more hearts left in 95%, no run at 0.
- Then 8 whole harsh winters: all 1h22 or 1h23, `hard_all` still set, 3 of 3 bog birches cut.
- Last, one run in the browser on staging.

## Order

1, then the fight-only sim, then 2, 3, 4. Steps 5 and 6 are checks.

## Result (Dec 25)

`__bot.start(true, 'harsh')`, `__bot.spawn(n, true, 'harsh')`, and `BEAR_SIM_MODE=harsh` in the sim.

| | Old fight | New fight |
|---|---|---|
| Fights on harsh, headless | 200 won of 200 | 400 won of 400 (two sets of 200, one started with 2 hearts) |
| Hearts lost | 0 in 18, 1 in 167, 2 in 15 | 0 in all |
| Whole harsh winters | 12 at 1h22 (another set of seeds) | 8 won with 3 hearts: 1 at 1h22, 7 at 1h23 |

- The old hits land at the east wall: ten arrows mostly do not fit in before it.
- Running through the bear does not help: it stops within its reach, so a pass takes 0.63 s and the swipe comes after 0.5.
- What works is the rope (step 3), used early and not only at 1 heart. As the bot comes past the mouth, `canFinish` works out if
  the hits still needed fit in before the wall. If not, it climbs out. From the press on it counts as outside, so no swipe can
  land; the bear calms down and walks off, and `bear_hits` stays. The bot goes back in for the last hits.
- This costs about 7 s at the median, and the winter ends 5 s before the minute turns: so mostly 1h23 instead of 1h22.
  With 5 hearts (easy) the bot does not leave, it stands at the wall and shoots: still 1h22.
- The first shot is from 192 px. 198 missed when the calm bear walked away from the bot.
- In all 8 winters: harsh to the end (`hard_all`), 3 of 3 bog birches cut, food never under 74, stove never under 475, energy never under 25.
- Not changed: the sleep before each wave (step 4), since energy never got to 20.
- Out of arrows, the bot climbs out, makes more and goes on (200 of 200 won from 4 arrows).
- One real-time run in Chrome on the staging page (slot 31): won at 1h24, 3 hearts, no hits, 5 arrows left, fight 21 s, harsh to the end.
  That is a minute more than most headless runs. The tab was hidden for much of it (302,162 worker frames); whether that
  is the reason was not checked.
- Decided: keep the fight without hits, also where it costs the minute.
