# Bear bot runs: notes on the early game

Run of Dec 25, 2026: 5 bots, staging slots 1-5, build of PR #89, easy winter. One game minute is one real minute.
The bots play a fixed speedrun route with near-perfect tapping, so a person is slower and wanders more. What the
bots show well is where the game gives nothing to do. The five runs are nearly the same, so they count as about one sample.

## Summary

All 5 killed the bear on day 1 with 4 hearts left: slots 2-5 at 1h25, slot 1 at 1h34. No errors, nobody was ever hungry.
Asleep waiting for trees: about 49 of 85 minutes in slots 2-4, about 57 of 85 in slot 5.

What to improve in the early game, most important first (suggestions, from one scripted route on easy):

1. Fill the waits at 0h10-0h31 and 0h44-1h01, with something that needs no trees.
2. Spread the unlocks: they come in bursts of 4-6 minutes, each followed by a wait of 10-20.
3. Slow down the rooms: all 5 and the radio room are dug by 1h10. Cost bones, a level or a day, not only wood.
4. Give spruce a lasting use: 77-103 lie in the box from 1h06 on.
5. Decide if a day 1 bear is fine. Woodcutting 20 is the only real gate, and faster regrowth has loosened it.

Worth checking with normal and harsh mode, and with a slower, more human bot, before changing numbers.

## Timeline of the first hour (all 5 slots)

| Game time | What happens |
|---|---|
| 0h00-0h04 | All 17 spruces cut, 51 logs. Woodcutting 1 to 7. Workshop, sled, woodshed, bow, bucket and woodshed upgrade all made |
| 0h04-0h10 | Jigging, 10-12 fish, bones for arrows |
| 0h10-0h31 | Nothing left on the route: asleep about 20 min (slot 4 fished again, slept 0h18-0h31) |
| 0h31-0h37 | Spruce wave 2, then all 11 pines. Woodcutting 7 to 13. Sled 2, bucket 2, woodshed 2 |
| 0h37-0h44 | Slots 1-3 jig again; slots 4-5 have enough bones and sleep from 0h37 |
| 0h44-1h01 | Asleep, waiting for spruce |

## Findings

1. **Long waits.** Slots 1-3 sleep about 37 of the first 61 minutes, slot 5 about 45. (Observed.)
2. **Early progress comes in one burst.** Two rooms, 4 crafts and 6 Woodcutting levels in the first 4 minutes, then no
   new unlock until 0h34 (pine, level 10). (Observed.)
3. **No pressure.** At 0h51 every slot has 5 hearts, 100 energy, food 95-99 and stove 470. From 0h51 to 0h56, asleep,
   food did not move and the stove fell by 1. Easy mode, day 1. (Observed.)
4. **Spruce piles up.** 66 spruce in the box at 0h51 and 103 at 1h06, even after the cellar and the radio room were dug at
   1h04. The bot digs those two only to make room, not because it needs them. (Observed; whether players run out of
   uses for spruce is unknown.)
5. **Running is the only thing that costs much.** One trip from bed to the far west trees (about 2300 px) took energy from
   100 to 44; the bot stops running at 45 by its own rule and walks on. (Observed.)
6. **The second hour opens with another burst.** Cellar, radio room and birch (Woodcutting 15) all come within
   1h01-1h05, right after the long sleep. Same shape as 0h00-0h04 and 0h31-0h37. (Observed.)
7. **The whole first floor is dug on day 1.** All 5 rooms and the radio room are done by 1h08-1h10, with 97 spruce left
   over. The bot only wanted the space, but wood clearly does not hold a player back. The lower floor was not dug. (Observed.)
8. **The bear falls at 1h25 on day 1.** Slots 2-5 all won with 4 hearts left; the Dec 24 runs took 2h13. The faster spruce and
   pine regrowth probably explains most of the difference. The maple bow and the fight took about 2 minutes together. (Times observed.)

## Ideas (not decided)

- Game: something to do at 0h10-0h30 that needs no wood, or an unlock between Woodcutting 7 and 10.
- Game: spread the first burst out, for example a first tree wave that does not fall in 4 minutes.
- Bot: spend waits on useful work (carve spoons for Crafting, fish ahead for the 6 bow bones) instead of sleeping.
- Game: make later rooms cost something slower than wood (bones, a level, a day), so they are not all bought in one go.

## Bot bugs

- Slot 1, 0h38: moving on from a fished-out hole, `could not drill at 3092 TOO CLOSE`. It recovered at 3140.
  Probably the first hole is a few px off 3044, so the 48 px spacing falls short.
- Slot 1, 1h22: asleep with `waiting 0 min for trees` while 8 pine logs stand ready (2350, 2440, 2606), about 150 XP short of level 20.
  From the code, `main` makes a trip of under 9 logs only if no other tree is due within 10 min, and spruces are. It woke
  when the first spruce was back at 1h31; this cost 9 min. Slots 2-5 had 9 logs left and went at once.

Both fixed on Dec 25, after this run (see "After the fixes").

## After the fixes (Dec 25, headless, not yet run in the browser)

Same staging build, `tools/bear_sim.mjs`, easy winter:

| Bot | Seeds | Finish |
|---|---|---|
| as in this run | 8 | 1h33 in 7, 1h24 in 1 |
| fixed route | 6 | 1h22 in all, 4 hearts left |

- The stall: a short trip that reaches level 20 now goes at once.
- Holes are spaced from where the real ones are, not from fixed spots.
- A brand-new save opens in the menu; the bot closed it and failed with `menu did not open`.
- The order of trees comes from a search. The last tree sends the bot straight to the maples, not home first.

## Check log

- **0h51**: all 5 running, no errors, asleep. Woodcutting 13 (1845 XP), Crafting 6, 15 arrows, bones 12/15/14/12/8.
- **0h56**: no change, all 5 still asleep waiting for spruce (about 1h01). No errors.
- **1h01**: all 5 awake and on spruce wave 3 at the far west trees. Woodcutting 13 (1905-1925 XP), food 95-98, 5 hearts. No errors.
- **1h06**: slots 1, 3, 4, 5 at Woodcutting 15-16 and cutting birch. Slot 2 is 27 XP short of level 15: it cut the spruce at 2690 later in wave 2, so that tree is not back yet; asleep about 2 min. No errors.
- **1h11**: slots 1, 3, 4, 5 at Woodcutting 18 (3555 XP), asleep since 1h09 for about 10 min. Slot 2 is about 2 min behind, cutting its last birches. Feeding the stove with DOWN works. No errors.
- **1h15**: all 5 asleep at Woodcutting 18 until about 1h20 (pine). Slot 2 has caught up: the others were waiting anyway. Energy 91-97 after 4-6 min of sleep. No errors.
- **1h20**: all 5 awake on pine wave 2 (3680-3705 XP). All 11 pines bring them to 4380 XP, over the 4332 for Woodcutting 20, so the maple bow and the bear should follow within about 10 min (expected). No errors.
- **1h25**: slots 2-5 finished, BEAR SPEEDRUN 1H 25M each, 4 hearts, 5 arrows left. Slot 1 still running, asleep at 4180 XP (see Bot bugs). No errors.
- **1h30**: slot 1 still asleep at 4180 XP; the ready trees are 2350, 2440 and 2606, as thought. First spruce due about 1h31. Slots 2-5 finished. No errors.
- **1h34**: slot 1 went at 1h31 and finished, BEAR SPEEDRUN 1H 34M, 4 hearts. All 5 done.
