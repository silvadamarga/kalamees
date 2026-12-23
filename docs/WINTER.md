# The winter: how the cold works

Everything about how hard a winter is, in one place, written so it can be turned into wiki pages. The numbers are
the ones in `src/tune.h`; change them there and here together. The player's guide is [GUIDE.md](../GUIDE.md), the
developer's log [NOTES.md](NOTES.md).

## In short

- Every day is colder than the last. Days 15 to 28, the 3rd and 4th week, are the hardest. Then it slowly eases.
- The cold makes you eat more fish and burn more logs. Hard frost reaches -50 °C.
- Play a little every day and fill the woodshed and the cellar in the first two weeks. You do not need to grind.
- A harsh winter is meant to be survived until spring by a few keen players.

## Three things that add up

| What | Food | Stove logs | Energy |
|---|---|---|---|
| The winter you chose (easy, normal, harsh) | 60 / 100 / 150% | 60 / 100 / 150% | 60 / 100 / 150% |
| The day of the winter | 100 to 190% | 100 to 190% | no |
| The weather right now | no | 80 / 100 / 130 / 170% | 80 / 100 / 130 / 160%, outside only |

They multiply. A harsh winter on day 20 in a blizzard: logs burn at 150% x 190% x 170%, times the general 43% of
`wood_burn_pct`, so about 210%. The radio shows this number as WOOD.

Other things that change how fast you get hungry: outside x2, a cold stove x1.5, asleep x0.75, asleep under the wolf
fur x0.5, and a general 130% (`hunger_pct`).

## Day by day

"Daily cold" is how much faster food and logs go than on day 1. The next columns are the winter and the day together,
without the weather. Temperatures are the range each kind of weather can show, in °C.

| Day | Daily cold | Easy | Normal | Harsh | Clear frost | Full moon | Low pressure |
|---|---|---|---|---|---|---|---|
| 1 | +0% | 60% | 100% | 150% | -24 to -14 | -20 to -10 | -8 to -2 |
| 2 | +0% | 60% | 100% | 150% | -24 to -14 | -20 to -10 | -8 to -2 |
| 3 | +1% | 61% | 101% | 152% | -24 to -14 | -20 to -10 | -8 to -2 |
| 4 | +4% | 62% | 104% | 156% | -25 to -15 | -20 to -10 | -8 to -2 |
| 5 | +7% | 64% | 107% | 160% | -26 to -16 | -21 to -11 | -8 to -2 |
| 6 | +11% | 67% | 111% | 166% | -27 to -17 | -22 to -12 | -9 to -3 |
| 7 | +16% | 70% | 116% | 174% | -28 to -18 | -23 to -13 | -9 to -3 |
| 8 | +22% | 73% | 122% | 183% | -30 to -20 | -24 to -14 | -10 to -4 |
| 9 | +29% | 77% | 129% | 194% | -32 to -22 | -25 to -15 | -10 to -4 |
| 10 | +37% | 82% | 137% | 206% | -34 to -24 | -27 to -17 | -11 to -5 |
| 11 | +45% | 87% | 145% | 218% | -37 to -27 | -28 to -18 | -12 to -6 |
| 12 | +55% | 93% | 155% | 232% | -40 to -30 | -30 to -20 | -13 to -7 |
| 13 | +66% | 100% | 166% | 249% | -43 to -33 | -32 to -22 | -14 to -8 |
| 14 | +77% | 106% | 177% | 266% | -46 to -36 | -34 to -24 | -15 to -9 |
| 15 to 28 | +90% | 114% | 190% | 285% | -50 to -40 | -37 to -27 | -16 to -10 |
| 29 | +88% | 113% | 188% | 282% | -49 to -39 | -37 to -27 | -16 to -10 |
| 35 | +81% | 109% | 181% | 272% | -47 to -37 | -35 to -25 | -15 to -9 |
| 45 | +68% | 101% | 168% | 252% | -43 to -33 | -33 to -23 | -14 to -8 |
| 60 | +49% | 89% | 149% | 224% | -38 to -28 | -29 to -19 | -12 to -6 |
| 75 | +30% | 78% | 130% | 195% | -32 to -22 | -25 to -15 | -10 to -4 |
| 90 | +11% | 67% | 111% | 166% | -27 to -17 | -22 to -12 | -9 to -3 |
| 99 | +0% | 60% | 100% | 150% | -24 to -14 | -20 to -10 | -8 to -2 |

- The rise is gentle at first (it follows the square of the day), because the first days are hard enough already.
- After day 28 the daily cold falls evenly and is back at the start on day 99.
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
| Easy | 1 | 7 | 12 | 274 h |
| Easy | 10 | 10 | 19 | 171 h |
| Easy | 15 | 13 | 28 | 150 h |
| Easy | 45 | 11 | 25 | 174 h |
| Normal | 1 | 11 | 19 | 175 h |
| Normal | 10 | 15 | 33 | 108 h |
| Normal | 15 | 21 | 46 | 87 h |
| Normal | 45 | 18 | 40 | 99 h |
| Harsh | 1 | 16 | 33 | 117 h |
| Harsh | 10 | 22 | 49 | 75 h |
| Harsh | 15 | 31 | 69 | 58 h |
| Harsh | 45 | 27 | 61 | 65 h |

## How much play it takes

From a scripted player, not from people: it uses the game's own rates with rough walking times, 30 winters for each
line. It has its gear ready by day 11. Take the minutes as a guess.

| Winter | Lasts through days 15 to 28 | Does not |
|---|---|---|
| Easy | 1 x 10 min a day | 1 x 7 min |
| Normal | 2 x 8 min a day, 1 x 20 mostly | 1 x 15 min |
| Harsh | 2 x 12 min a day | 2 x 10 min |

- Harsh, 3 x 15 min a day: three missed days in a row are fine, four are a coin toss, five never.
- Harsh, 2 x 12 min a day: no room for a missed day.
- Harsh, 2 x 25 min a day: lasts even with empty stores on day 15.
- The first three days of a harsh winter take more play than the peak: 3 x 25 min a day lasts half the time, 4 x 25
  always.

## Where the player sees it

- Top bar: the temperature.
- Bottom bar at midnight: `DAY 7: COLD +16%`; day 15 `THE HARDEST WEEKS OF THE WINTER BEGIN`; day 29 `THE WORST COLD
  IS OVER`.
- Radio: WOOD (everything together), and among the tips today's daily cold and the coldest frost it can bring.
- Pack: FOOD STOCK and WOOD STOCK, how long the stores last at home. They count the coming days' cold and
  the coming weather, hour by hour.

## Numbers to tune

| Name in `src/tune.h` | Now | What it does |
|---|---|---|
| `day_cold_pct` | 90 | Daily cold at the peak, % on top of day 1 |
| `peak_day` | 15 | First day of the peak |
| `peak_end_day` | 28 | Last day of the peak |
| `spring_day` | 99 | Back to day 1's cold by this day |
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

## Not built yet

Spring. Silver's idea: a winter lasts 99 days at most. Then the snow and the ice melt, and you have won the winter.
