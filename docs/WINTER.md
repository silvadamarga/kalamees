# The winter: how the cold works

Everything about how hard a winter is, in one place, written so it can be turned into wiki pages. The numbers are
the ones in `src/tune.h`; change them there and here together. The player's guide is [GUIDE.md](../GUIDE.md), the
developer's log [NOTES.md](NOTES.md).

## In short

- From day 4 every day is colder than the last. Days 15 to 28, the 3rd and 4th week, are the hardest. Then it slowly eases,
  but on day 99 half of it is left.
- The cold makes you eat more fish and burn more logs. Hard frost reaches -50 °C.
- Play a little every day and fill the woodshed and the cellar in the first two weeks. You do not need to grind.
- A harsh winter is meant to be survived until spring by a few keen players.

## Three things that add up

| What | Food | Stove logs | Energy |
|---|---|---|---|
| The winter you chose (easy, normal, harsh) | 60 / 100 / 150% | 60 / 100 / 150% | 60 / 100 / 150% |
| The day of the winter | 100 to 280% | 100 to 280% | no |
| The weather right now | no | 80 / 100 / 130 / 170% | 80 / 100 / 130 / 160%, outside only |

They multiply. A harsh winter on day 20 in a blizzard: logs burn at 150% x 280% x 170%, times the general 43% of
`wood_burn_pct`, so about 307%. The radio shows this number as WOOD.

Other things that change how fast you get hungry: outside x2, a cold stove x1.5, asleep x0.75, asleep under the wolf
fur x0.5, and a general 130% (`hunger_pct`).

## Day by day

"Daily cold" is how much faster food and logs go than on day 1. The next columns are the winter and the day together,
without the weather. Temperatures are the range each kind of weather can show, in °C.

| Day | Daily cold | Easy | Normal | Harsh | Clear frost | Full moon | Low pressure |
|---|---|---|---|---|---|---|---|
| 1 | +0% | 60% | 100% | 150% | -24 to -14 | -20 to -10 | -8 to -2 |
| 2 | +0% | 60% | 100% | 150% | -24 to -14 | -20 to -10 | -8 to -2 |
| 3 | +0% | 60% | 100% | 150% | -24 to -14 | -20 to -10 | -8 to -2 |
| 4 | +15% | 69% | 115% | 173% | -26 to -16 | -21 to -11 | -8 to -2 |
| 5 | +30% | 78% | 130% | 195% | -28 to -18 | -22 to -12 | -9 to -3 |
| 6 | +45% | 87% | 145% | 218% | -30 to -20 | -24 to -14 | -10 to -4 |
| 7 | +60% | 96% | 160% | 240% | -32 to -22 | -25 to -15 | -10 to -4 |
| 8 | +75% | 105% | 175% | 263% | -34 to -24 | -27 to -17 | -11 to -5 |
| 9 | +90% | 114% | 190% | 285% | -37 to -27 | -28 to -18 | -12 to -6 |
| 10 | +105% | 123% | 205% | 308% | -39 to -29 | -30 to -20 | -13 to -7 |
| 11 | +120% | 132% | 220% | 330% | -41 to -31 | -31 to -21 | -13 to -7 |
| 12 | +135% | 141% | 235% | 353% | -43 to -33 | -33 to -23 | -14 to -8 |
| 13 | +150% | 150% | 250% | 375% | -45 to -35 | -34 to -24 | -15 to -9 |
| 14 | +165% | 159% | 265% | 398% | -47 to -37 | -35 to -25 | -15 to -9 |
| 15 to 28 | +180% | 168% | 280% | 420% | -50 to -40 | -37 to -27 | -16 to -10 |
| 29 | +178% | 167% | 278% | 417% | -49 to -39 | -37 to -27 | -16 to -10 |
| 35 | +171% | 163% | 271% | 407% | -48 to -38 | -36 to -26 | -16 to -10 |
| 45 | +158% | 155% | 258% | 387% | -46 to -36 | -35 to -25 | -15 to -9 |
| 60 | +139% | 143% | 239% | 359% | -44 to -34 | -33 to -23 | -14 to -8 |
| 75 | +120% | 132% | 220% | 330% | -41 to -31 | -31 to -21 | -13 to -7 |
| 90 | +101% | 121% | 201% | 302% | -38 to -28 | -29 to -19 | -12 to -6 |
| 99 | +90% | 114% | 190% | 285% | -37 to -27 | -28 to -18 | -12 to -6 |

- The first three days have no daily cold, because they are hard enough already. Then it rises by 15 points a day.
- After day 28 the daily cold falls evenly to half of the peak on day 99, and stays there.
- Thaw does not get colder with the days, and neither does fog.
- The day is the number on the bunker's calendar. It changes at midnight by the device's clock, also while the game
  is off: every day away is counted at its own cold.

## Weather

The weather changes every hour and comes in 12 hour waves: calm, colder, a peak, easing off.

| Weather | Kind | Logs | Energy outside | On day 1 (°C) | On days 15 to 28 (°C) | Bites well |
|---|---|---|---|---|---|---|
| Thaw | Mild | 80% | 80% | -1 to 3 | -1 to 3 | Bream |
| Fog | Mild | 80% | 80% | -4 to 0 | -4 to 0 | Grayling |
| Snowfall | Normal | 100% | 100% | -7 to -2 | -15 to -10 | Zander |
| Low pressure | Normal | 100% | 100% | -8 to -2 | -16 to -10 | Pike |
| Bright sun | Normal | 100% | 100% | -10 to -4 | -18 to -12 | Trout |
| North wind | Cold | 130% | 130% | -15 to -8 | -32 to -25 | Roach |
| Full moon | Cold | 130% | 130% | -20 to -10 | -37 to -27 | Burbot |
| Clear and frosty | Harsh | 170% | 160% | -24 to -14 | -50 to -40 | Perch |
| Blizzard | Harsh | 170% | 160% | -12 to -6 | -38 to -32 | Ruff |

When each kind can first come:

| | Easy | Normal | Harsh |
|---|---|---|---|
| Cold weather | day 5 | day 3 | day 1 |
| Harsh weather, in every other wave | day 7 | day 5 | day 3 |
| Harsh weather in every wave, no mild weather any more | day 10 | day 8 | day 6 |

## The three winters

| | Easy | Normal | Harsh |
|---|---|---|---|
| Food, energy, logs | 60% | 100% | 150% |
| Hearts | 5 | 5 | 3 |
| Twist | Every morning at 6 the neighbour leaves 2 spruce logs or a smoked perch | None | Red calendar number, its own best time |

The daily cold is the same in all three.

## What a day costs

At home for 24 hours with the stove lit, weather included. Pike of average size at Cooking 1 (at Cooking 30 about a
third fewer) and birch logs. "Fire lasts" is a full stove and a woodshed with the first two upgrades, full of birch (120).

| Winter | Day | Pike | Birch logs | Fire lasts |
|---|---|---|---|---|
| Easy | 1 | 7 | 11 | 223 h |
| Easy | 10 | 13 | 29 | 120 h |
| Easy | 15 | 18 | 40 | 99 h |
| Easy | 45 | 17 | 37 | 110 h |
| Normal | 1 | 11 | 20 | 153 h |
| Normal | 10 | 22 | 50 | 74 h |
| Normal | 15 | 30 | 68 | 59 h |
| Normal | 45 | 27 | 63 | 64 h |
| Harsh | 1 | 16 | 33 | 110 h |
| Harsh | 10 | 32 | 75 | 51 h |
| Harsh | 15 | 44 | 102 | 39 h |
| Harsh | 45 | 41 | 94 | 42 h |

## How much play it takes

From a scripted player, not from people: it runs the game's own code (hunger, stove, weather, bites, catches) with
guessed walking times and choices, 60 winters for each line. In the first three days it plays twice as long. Take the
minutes as a guess. "Lasts" is at least 90% of the winters through day 28.

- **Casual**: never taps A to go faster, does not sleep in the bed.
- **Keen**: taps A most of the time and sleeps in the bed. Both have the neighbour's lures from day 5.
- **All gear**: keen, and from day 10 the silver kirp, skis and the biggest stores, with 10 worms for every visit
  and the wolf's fur on the bed from day 8.

| Winter | Casual, 2 visits a day | Keen, 2 visits a day | Casual, 1 visit | Keen, 1 visit |
|---|---|---|---|---|
| Easy | 2 x 15 min | 2 x 10 min | 25 min | 15 min |
| Normal | 2 x 18 min | 2 x 12 min | 38 min | 18 min |
| Harsh | 2 x 25 min | 2 x 15 min | over 38 min | 21 min |

All gear on harsh: 2 x 10 min.

Minutes a day it takes to keep the stores full on harsh, with 2 visits of up to 22 min (with the curve before Dec 25
in brackets):

| Player | Day 7 | Day 10 | Day 15 | Day 28 | Day 60 | Day 90 |
|---|---|---|---|---|---|---|
| Keen | 30 (21) | 30 (21) | 35 (24) | 33 (24) | 30 (18) | 24 (13) |
| All gear | 19 (13) | 17 (11) | 17 (10) | 16 (11) | 13 (8) | 11 (7) |

A casual player uses all 44 minutes on harsh and never fills the stores.

- Missed days at the peak on harsh, with full stores: a keen player survives four in a row, never five. With all the
  gear five are fine too.

## Hunger and hearts

With no food a heart slowly empties, in 12 hours (`starve_heart_min`). With food it fills again, just as slowly
(`starve_back`). The top bar shows it. Lost hearts grow back only while that heart is full. Until Dec 25 any meal filled it
at once: one perch every 12 hours kept all the hearts, on any day of any winter, with the stove out.

## Where the player sees it

- Top bar: the temperature.
- Bottom bar at midnight: `DAY 7: COLD +60%`, from day 4 on; day 15 `THE HARDEST WEEKS OF THE WINTER BEGIN`; day 29 `THE WORST COLD
  IS OVER`.
- Radio: WOOD (everything together), and among the tips today's daily cold and the coldest frost it can bring.
- Pack: FOOD STOCK and WOOD STOCK, how long the stores last at home. They count the coming days' cold and
  the coming weather, hour by hour.

## Numbers to tune

| Name in `src/tune.h` | Now | What it does |
|---|---|---|
| `day_cold_pct` | 180 | Daily cold at the peak, % on top of day 1 |
| `cold_from` | 3 | Last day without daily cold |
| `peak_day` | 15 | First day of the peak |
| `peak_end_day` | 28 | Last day of the peak |
| `spring_day` | 99 | The daily cold has fallen to `spring_cold_pct` by this day |
| `spring_cold_pct` | 50 | What is left of the peak then, % |
| `starve_heart_min` | 720 | Minutes with no food until a heart is empty |
| `starve_back` | 1 | How much faster than that it fills again with food (1 = the same) |
| `day_cold_drop` | 26 | Degrees that harsh weather sinks at the peak (cold weather two thirds, normal a third) |
| `easy_pct`, `hard_pct` | 60, 150 | The easy and the harsh winter |
| `wood_burn_pct` | 43 | Logs in every winter and weather, % |
| `wx_wood0` to `wx_wood3` | 80, 100, 130, 170 | Logs in mild, normal, cold and harsh weather |
| `wx_out0` to `wx_out3` | 80, 100, 130, 160 | Energy outside in the same |

In `src/game.c`: `cold_pm`, `day_pct`, `stove_pct`, `food_rate`, `wx_temp`, `wx_harsh`. Nothing about the daily cold is
saved; it comes from the clock.

## Why it is so

- 2026-12-22, Silver: the winter gets harder every day, with more fish and wood used each day. The 3rd and 4th week are
  the hardest, down to -50 °C. A few keen players should last a harsh winter until spring.
- The first version peaked at +250%. That took about 75 minutes a day on harsh, a grind. Silver: be steady every day
  and stock up ahead instead. So it became +90%.
- 2026-12-22, Silver: this is a fishing game, not a woodcutting one, so the stove burns half as many logs as before in
  every winter (`wood_burn_pct` 85 to 43). Food stays the same.

- 2026-12-25, Silver: +90% had become too easy. Better gear and rules since Dec 22 had cut a keen player's day at the peak
  from about 36 minutes to 24, the stores were full after a week, and after day 28 there was ever less to do. So the
  peak is +180%, the rise is even and starts on day 4 (it used to follow the square of the day), and half of it is left on
  day 99. The numbers are Claude's.
- 2026-12-25: a meal no longer fills the emptying heart at once (see Hunger and hearts), or no curve would matter. Silver: the
  player must understand the rules, and the game stays simple. So it is one rule, and you see it on the heart.

## Not built yet

Spring. Silver's idea: a winter lasts 99 days at most. Then the snow and the ice melt, and you have won the winter.
