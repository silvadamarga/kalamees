/* Single rules that broke once: one function each, played with buttons and a clock like the real game. */
#include "../src/game.c"
#include "mock.h"

static int bad, checks;
#define CHECK(x) do { checks++; if (!(x)) { bad++; printf("%s: not true: %s\n", __func__, #x); } } while (0)

static void frames(int n) { while (n--) { m_ms += 16; game_frame(); } }
static void press(uint32_t b) { m_btn = b; frames(2); m_btn = 0; frames(2); }
static void minutes(int n) { while (n--) { m_clock += 60; frames(1); } }
static void start(void) { m_btn = 0; m_sent = 0; memset(&S, 0, sizeof S); game_init(); frames(2); }
static void first_start(void) { m_len = 0; start(); }
static void menu_to(int what)
{
    uint8_t it[NMI];
    int n = menu_items(it);
    CHECK(R.menu_open);
    for (int i = 0; i < n && it[R.menu_sel] != what; i++) press(BTN_DOWN);
    CHECK(it[R.menu_sel] == what);
}

/* A in the menu until it is this winter: 0 normal, 2 harsh, 3 hardcore. How many presses it took, 0: never. */
static int step_to(int mode)
{
    for (int i = 1; i <= 4; i++) { press(BTN_A); if ((hardcore() ? 3 : S.mode) == mode) return i; }
    return 0;
}
/* A first winter, harsh, with its first menu already shut. */
static void winter(void) { first_start(); menu_to(MI_MODE); CHECK(step_to(2) == 2); press(BTN_B); CHECK(!R.menu_open && S.hard_all && S.mode == 2 && !hardcore()); }

/* The spruces wear their stars and lights from December 20 to 30, by the local date, and not on a Game & Watch whose clock was just reset. */
static void christmas_has_its_dates(void)
{
    winter();
    static const struct { int64_t t; int on; } DAY_[] = {      /* local time is 2 h ahead (mock.h) */
        {1797717599, 0}, {1797717600, 1}, {1798632000, 1}, {1798667999, 1}, {1798668000, 0},      /* 2026: Dec 19 23:59:59, Dec 20 0:00, Dec 30 14:00, Dec 30 23:59:59, Dec 31 0:00 */
        {1829728800, 1}, {946684860, 0}};                                                         /* Dec 25, 2027; Jan 1, 2000 */
    for (int i = 0; i < (int)(sizeof DAY_ / sizeof DAY_[0]); i++) { R.now_s = DAY_[i].t; CHECK(xmas() == DAY_[i].on); }
}

/* An old cached page can't read a newer save. The winter it plays instead is nobody's: not a word online. */
static void newer_save_stays_offline(void)
{
    winter();
    minutes(20);
    CHECK(m_sent > 0);                    /* the real one is sent */
    game_suspend();
    m_save[4] = SAVE_VERSION + 1;
    start();
    CHECK(R.save_newer);
    S.ever_g[F_PIKE] = 5000; S.ever_cm[F_PIKE] = 80; S.bear_min = S.were_min = 100;
    online_sync(); press(BTN_B); minutes(20); game_suspend();
    R.menu_open = 1; R.menu_sel = 0; menu_to(MI_NEW); press(BTN_A); press(BTN_A);
    minutes(20);
    CHECK(m_sent == 0);
}

static void menu_mode(void) { press(BTN_GAME); menu_to(MI_MODE); }
/* Stepping through the winters in the menu and back to harsh is still a harsh winter, in the first menu and later. */
static void harsh_and_back_is_harsh(void)
{
    first_start();
    menu_to(MI_MODE); CHECK(step_to(0) == 1 && step_to(2) == 1 && step_to(3) == 1 && step_to(2) == 2);
    press(BTN_B);
    CHECK(S.mode == 2 && S.hard_all && !hardcore());

    first_start();                        /* taking your time over it in the first menu */
    menu_to(MI_MODE); step_to(0); minutes(5); step_to(2); press(BTN_B);
    CHECK(S.mode == 2 && S.hard_all);

    winter(); minutes(90);
    menu_mode(); CHECK(step_to(0) == 1); minutes(1); CHECK(step_to(2) == 1); press(BTN_B);
    CHECK(S.mode == 2 && S.hard_all);
}
static void easier_is_not_harsh(void)
{
    first_start();
    menu_to(MI_MODE); step_to(0); press(BTN_B);
    CHECK(S.mode == 0 && !S.hard_all);

    winter(); minutes(90);
    menu_mode(); step_to(0); press(BTN_B);
    CHECK(!S.hard_all);
    menu_mode(); step_to(2); press(BTN_B);
    CHECK(S.mode == 2 && !S.hard_all);    /* no way back */

    winter(); minutes(90);                /* the menu left open on an easier winter */
    menu_mode(); step_to(0); minutes(3); step_to(2); press(BTN_B);
    CHECK(S.mode == 2 && !S.hard_all);
}

/* The hardcore winter (Dec 30): every winter starts so, it can be picked again in the first hour, is left for good, and has one life. */
static void hardcore_winter(void)
{
    first_start(); press(BTN_B);
    CHECK(hardcore() && S.hard_all && S.hp == TUN.hard_hearts && mode_pct() == TUN.core_pct);
    S.food = FOOD_MAX; S.stove = 500;
}
static void hardcore_pick(void)
{
    hardcore_winter();
    game_suspend(); start(); CHECK(hardcore());                 /* kept in the save */

    winter(); minutes(CORE_PICK_MIN);                           /* too late */
    menu_mode(); CHECK(!step_to(3)); press(BTN_B); CHECK(!hardcore());

    first_start(); menu_to(MI_MODE); step_to(0); press(BTN_B);  /* begun as a normal one, but still the first hour */
    minutes(30); menu_mode(); CHECK(step_to(3)); press(BTN_B);
    CHECK(hardcore() && S.hard_all && S.hp == TUN.hard_hearts);

    hardcore_winter(); minutes(90);                             /* looking through the others and back */
    menu_mode(); CHECK(step_to(0) == 1 && mode_pct() == TUN.normal_pct && step_to(2) == 1 && mode_pct() == TUN.hard_pct && step_to(3) == 1); press(BTN_B);
    CHECK(hardcore());
    for (int to = 0; to <= 2; to += 2) {
        hardcore_winter(); minutes(90);                         /* the menu shut on another: no way back */
        menu_mode(); step_to(to); press(BTN_B); CHECK(!hardcore() && S.hard_all == (to == 2));
        menu_mode(); CHECK(!step_to(3)); press(BTN_B);
        hardcore_winter(); minutes(90);                         /* nor after a while on another with the menu open */
        menu_mode(); step_to(to); minutes(3); CHECK(!step_to(3)); press(BTN_B); CHECK(!hardcore());
    }
    hardcore_winter(); minutes(90);                             /* an old page gave it a second chance, or a softer winter */
    S.second = 1; CHECK(!hardcore()); game_suspend(); start(); CHECK(!S.core);
    hardcore_winter(); S.hard_all = 0; CHECK(!hardcore()); game_suspend(); start(); CHECK(!S.core);
}
static void hardcore_one_life(void)
{
    static const char *const MSG = "GOT YOU";
    for (int who = 0; who <= CORE_WERE; who += who ? 1 : CORE_WOLF) {          /* 0: starved; the same winter goes on, harsh or normal as you say on the last screen */
        hardcore_winter(); minutes(150); S.food = FOOD_MAX; S.npack = 2; S.wc_xp = 500;
        int32_t born = S.born; uint32_t id = winter_id();
        frames(2); m_sent = 0; m_harsh = m_alive = -1;
        if (who) {
            S.hp = 0; S.nsled = 3; beast_got_you(MSG, who);
            CHECK(m_harsh == 2 && m_alive == 0);                /* the hardcore one is in its list as ended */
        } else { S.food = 0; S.hp = 1; S.npack = S.ncellar = 0; S.starve_acc = TUN.starve_heart_min - 1; minutes(1); }
        frames(2);
        CHECK(!S.dead && S.second && !hardcore() && !S.core && S.mode == 0 && !S.hard_all && S.hp == 1 && !S.npack && S.asleep && S.under == 2);
        CHECK(S.born == born && S.t - S.born >= 150 && S.wc_xp == 500 && S.core_best == 2 && S.hard_record >= 150 && mode_pct() == TUN.normal_pct);
        CHECK(winter_id() != id && m_harsh == 0 && m_alive == 1);
        CHECK(R.core_pop && R.core_who == who && R.lost[0] == (who ? 2 : 0) && R.lost[1] == (who ? 3 : 0));
        press(BTN_A); CHECK(R.core_pop && S.mode == 0);         /* too soon: a tap that was meant for the wolf */
        if (who == CORE_BEAR) { memset(&S, 0, sizeof S); game_init(); frames(2); CHECK(!R.core_pop && S.mode == 0 && S.second && S.hp == 1 && !hardcore()); }   /* the game closed there: no way back, and a normal one */
        else { frames(101); press(who == CORE_WOLF ? BTN_A : BTN_B); CHECK(!R.core_pop && S.mode == (who == CORE_WOLF ? 2 : 0) && !S.hard_all && S.asleep); }
        press(BTN_B);                                           /* awake */
        menu_mode(); CHECK(!step_to(3)); step_to(0); press(BTN_B);
        S.dead = 1; S.hp = 0; CHECK(!second_ok());              /* once */
        frames(101); press(BTN_A);                              /* and the winter after it is hardcore again */
        CHECK(!S.dead && !S.second && S.t == S.born && hardcore() && S.core == 1 && S.hp == TUN.hard_hearts && S.core_best == 2);
        press(BTN_B); menu_mode(); step_to(0); press(BTN_B); CHECK(S.mode == 0 && S.hp == 5);   /* a normal one picked as it begins has all its hearts */
    }
    hardcore_winter(); S.food = 0; S.hp = 1; S.npack = S.ncellar = 0; S.starve_acc = TUN.starve_heart_min - 1;   /* starved with the game off: the days after it don't count */
    int32_t t = S.t; m_clock += 5 * 24 * 3600; frames(3);
    CHECK(!S.dead && S.second && S.hp == 1 && S.mode == 0 && S.t - t < 60);
    hardcore_winter(); winter_over(); S.core = CORE_BEAR; save_now(); start(); CHECK(!S.dead && S.second && S.mode == 0 && S.hp == 1);   /* a save on the last screen of before */

    winter(); minutes(5); S.hp = 0; beast_got_you(MSG, CORE_WOLF);     /* any other winter goes on, as before */
    CHECK(!S.dead && S.hp == 1 && !S.npack && S.mode == 2 && !S.second && S.asleep);
    winter(); S.dead = 1; S.hp = 0; CHECK(second_ok());
}
/* Owls' eyes are in a spruce that stands, no eyes are over a river or the lake. */
static void eyes_are_in_the_woods(void)
{
    winter();
    for (int i = 0; i < (int)(sizeof EYES / sizeof EYES[0]); i++) {
        int x = EYES[i][0], on = -1, dark = 0;
        CHECK((x >= BOG_OLD && x < RIVER_X) || (x >= OLD_X && x < OFS) || x > DARK_X + 41);
        if (EYES[i][2] != 2) { CHECK(EYES[i][1] < 16); continue; }
        for (int j = 0; j < NTREES_ALL; j++) if (TREE_POS[j].x - 3 == x) on = j;
        for (int j = 0; j < (int)(sizeof DARK_TREES / sizeof DARK_TREES[0]); j++) dark |= DARK_X + DARK_TREES[j] - 3 == x && j % 3 != 1;
        CHECK(dark || (on >= 0 && TREE_POS[on].kind == TR_SPRUCE));
        if (on >= 0) { CHECK(!owl_gone(x)); tree(on)->left = 0; CHECK(owl_gone(x)); }
    }
}
/* A winter being played on easy goes on as a normal one (Dec 30). */
static void easy_becomes_normal(void)
{
    winter(); S.mode = 1; S.hard_all = 0; game_suspend(); start();
    CHECK(S.mode == 0 && mode_pct() == TUN.normal_pct && hp_max() == 5);
}

/* The device's clock set back a year: a line in the water waits as long as it would have, the net has no time to move. */
static void clock_set_back(void)
{
    winter();
    S.nholes = 3;
    S.holes[0] = (Hole){.x = OFS + 700, .fish = F_PIKE, .made = S.t, .ready_s = m_clock + 1800};
    S.holes[1] = (Hole){.x = OFS + 800, .fish = F_NET, .made = S.t, .ready_s = 0x7fffffffffffffffLL};
    S.holes[2] = (Hole){.x = OFS + 900, .made = S.t};
    m_clock -= 365 * 86400;
    frames(2);
    CHECK(S.holes[0].ready_s >= m_clock + 1800 && S.holes[0].ready_s <= m_clock + 1800 + 60);
    CHECK(S.holes[1].ready_s == 0x7fffffffffffffffLL);
    CHECK(!S.holes[0].flag);
    minutes(32);
    CHECK(S.holes[0].fish == F_PIKE && S.holes[0].flag);
}

/* Away with the game closed: a hooked fish waits escape_s, the net's fish stay for good and it stops when it is full. */
static void lines_and_net_wait(void)
{
    winter();
    S.food = FOOD_MAX; S.nholes = 3;
    S.holes[0] = (Hole){.x = OFS + 700, .fish = F_PIKE, .made = S.t, .ready_s = m_clock};
    S.holes[1] = (Hole){.x = OFS + 800, .fish = F_NET, .made = S.t, .ready_s = 0x7fffffffffffffffLL};
    S.holes[2] = (Hole){.x = OFS + 850, .fish = F_NET, .made = S.t, .ready_s = 0x7fffffffffffffffLL};
    S.net_min = 1;
    m_clock += TUN.escape_s - 300; frames(2);
    CHECK(S.nholes == 3 && S.holes[0].fish == F_PIKE && S.holes[0].flag);
    CHECK(gear_out(F_NET) && net_fish() == imin(net_cap(), (TUN.escape_s - 300) / 60 / net_every()));
    m_clock += 600; frames(2);
    int pike = 0;                         /* its hole may have frozen over by now */
    for (int i = 0; i < S.nholes; i++) pike += S.holes[i].fish == F_PIKE;
    CHECK(!pike);
    m_clock += 26 * 3600; frames(2);
    CHECK(gear_out(F_NET) && net_fish() == net_cap());
}

/* The net takes one line: with all of them out it stays with you, with one to spare it goes in, and its holes are not counted. */
static void net_takes_one_line(void)
{
    winter(); S.fish_xp = 1000000; S.net_min = 1; S.nholes = 0;
    int n = max_lines(), x = OFS + 700, a, b;
    for (int i = 0; i < n; i++) S.holes[S.nholes++] = (Hole){.x = x + 60 * i, .fish = F_PIKE, .made = S.t, .ready_s = m_clock + 90000};
    x += 60 * n;
    CHECK(lines_out() == n && drill_room(x) == -2);
    S.holes[S.nholes++] = (Hole){.x = x, .made = S.t}; S.holes[S.nholes++] = (Hole){.x = x + TUN.hole_gap, .made = S.t};
    CHECK(!net_fits(n) && !net_fits(n + 1) && !net_drill(x + 2 * TUN.hole_gap));
    S.nholes = --n; x -= 60;
    S.holes[S.nholes++] = (Hole){.x = x, .made = S.t};
    CHECK(drill_room(x + TUN.hole_gap) == -2 && drill_room(x + 200) == -2);
    S.holes[S.nholes++] = (Hole){.x = x + TUN.hole_gap, .made = S.t};
    CHECK(net_fits(n)); net_set(n); CHECK(net_fits(n + 1)); net_set(n + 1);
    CHECK(gear_ends(F_NET, &a, &b) == 2 && lines_out() == n + 1 && drill_room(x + 200) == -2);   /* and one to jig in */
    S.holes[0].fish = F_NONE; CHECK(lines_out() == n);
}

/* The longline: long_hooks hooks, a small fish from the pack on each, a fish every long_every() until those are gone; A lifts them and
 * baits again, UP takes it out with the bait left on it. It takes one line, and goes in beside the net. */
static void longline(void)
{
    winter(); S.fish_xp = 1000000; S.under = 0; S.food = FOOD_MAX; S.pack_tier = 3; S.npack = S.nholes = 0; S.long_min = 1;
    int x = OFS + 700, a, b;
    for (int i = 0; i < 2; i++) S.holes[S.nholes++] = (Hole){.x = x + 50 * i, .made = S.t};
    for (int i = 0; i < 4; i++) { add_item(i ? IT_PR : IT_RR); S.pack[i].cm = 15; }
    CHECK(net_fits(0) == F_LONG); net_set(0); CHECK(S.npack == 4 && !gear_out(F_LONG));
    CHECK(net_fits(1) == F_LONG); net_set(1); CHECK(gear_out(F_LONG) && hooks_baited() == 4 && !S.npack && lines_out() == 1);
    set_px(x + 25); CHECK(gear_at(px()) == F_LONG && !gear_fish(F_LONG));
    m_clock += 60 * (2 * long_every() + 5); frames(2);
    CHECK(long_fish() == 2);
    m_clock += 60 * 3 * long_every(); frames(2);
    CHECK(long_fish() == 4 && S.long_min == 1 + 4 * long_every());                    /* no more bait, no more fish */
    int big = S.caught_pike + S.caught_burbot + S.caught_zander;
    S.npack = 0; gear_lift_finish();
    CHECK(S.npack == 4 && S.caught_pike + S.caught_burbot + S.caught_zander == big + 4 && !S.hooks && S.long_min == 1);
    S.npack = 0; for (int i = 0; i < 8; i++) { add_item(IT_UR); S.pack[i].cm = 10; }
    S.food = FOOD_MAX; R.act = ACT_NONE; gear_a(F_LONG); CHECK(hooks_baited() == TUN.long_hooks && S.npack == 8 - TUN.long_hooks);
    m_clock += 60 * (long_every() + 5); frames(2);
    S.npack = 0; gear_lift_finish(); CHECK(S.npack == 1 && hooks_baited() == TUN.long_hooks - 1);
    S.npack = pack_cap(); gear_take(F_LONG); CHECK(gear_out(F_LONG));                 /* no room for the bait */
    S.npack = 0; gear_take(F_LONG); CHECK(!gear_out(F_LONG) && S.npack == TUN.long_hooks - 1 && S.pack[0].k == IT_UR && S.long_min == 1 && !S.hooks);
    /* a line's hole between the net's two is still that line's */
    S.nholes = 3; S.holes[1].x = (int16_t)(x + TUN.net_span); S.holes[2] = (Hole){.x = x + 50, .made = S.t, .fish = F_PIKE, .flag = 1, .ready_s = m_clock};
    CHECK(net_fits(0) == F_LONG); net_set(0); net_set(1); CHECK(gear_out(F_LONG) && !gear_at(x + 50) && gear_at(x + 80) == F_LONG && gear_at(x) == F_LONG);
    gear_free(F_LONG); S.holes[1].x++; CHECK(!net_fits(0)); S.nholes = 2; S.holes[1].x = (int16_t)(x + 50);
    /* both of them, and every line */
    S.net_min = 1; CHECK(net_fits(0) == F_NET); net_set(0); CHECK(net_fits(1) == F_NET); net_set(1);
    x += 100;
    for (int i = 0; i < 2; i++) { CHECK(drill_room(x + 50 * i) == -2); S.holes[S.nholes++] = (Hole){.x = x + 50 * i, .made = S.t}; }
    CHECK(net_fits(2) == F_LONG); net_set(2); net_set(3);
    CHECK(gear_ends(F_NET, &a, &b) == 2 && gear_ends(F_LONG, &a, &b) == 2 && lines_out() == 2);
    for (int i = 0; i < max_lines() - 1; i++) { CHECK(drill_room(x + 150 + 50 * i) == -2); S.holes[S.nholes++] = (Hole){.x = x + 150 + 50 * i, .made = S.t, .fish = i < max_lines() - 2 ? F_PIKE : F_NONE, .ready_s = m_clock + 90000}; }
}

/* The longline is an und wherever one goes: the rivers from their levels on, the first with no bait, the bait's size for the wels, the fish's real
 * size with its records and all its XP; and it says when the first one bites. */
static void longline_as_und(void)
{
    int at[3] = {FAR_X + 200, (RIVER_ICE0 + RIVER_ICE1) / 2 - 25, (BLACK_ICE0 + BLACK_ICE1) / 2 - 25}, seen[NFISH] = {0}, off = 0;
    for (int w = 0; w < 3; w++) for (int go = 0; go < 25; go++) {
        winter(); S.fish_xp = 1000000; S.under = 0; S.food = FOOD_MAX; S.pack_tier = 5; S.npack = 0; S.long_min = 1; S.wx_seed = (uint32_t)go * 77u + 1u;
        S.nholes = 2; S.holes[0] = (Hole){.x = (int16_t)at[w], .made = S.t}; S.holes[1] = (Hole){.x = (int16_t)(at[w] + 50), .made = S.t};
        S.were = 2; set_px(at[w] + 25);
        for (int i = 0; w != 1 && i < 8; i++) { add_item(IT_RR); S.pack[i].cm = (uint8_t)(20 + i); }
        CHECK(net_fits(0) == F_LONG); net_set(0); CHECK(long_wants(1) == (w != 1)); net_set(1);
        CHECK(hooks_baited() == TUN.long_hooks && S.npack == (w == 1 ? 0 : 8 - TUN.long_hooks) && S.hook_cm[0] == (w == 0 ? 20 : w == 1 ? 0 : 27));
        SimOut o = {0};
        for (int i = 0; i < TUN.long_hooks * long_every(); i++) { S.food = FOOD_MAX; sim_minute(&o); }
        CHECK(o.flags == 1 && long_fish() == TUN.long_hooks);
        int xp = 0, n = 0, xp0 = S.fish_xp;
        S.npack = 0; gear_lift_finish(); n = S.npack; off += TUN.long_hooks - n;
        if (w == 0) CHECK(n == TUN.long_hooks);
        for (int i = 0; i < n; i++) { int f = item_fish(S.pack[i].k); seen[f] |= 1 << w; xp += fish_xp_of(f); CHECK(S.pack[i].cm && (S.pack[i].g[0] | S.pack[i].g[1]) && *ever_g(f)); }
        CHECK(S.fish_xp == xp0 + xp && !S.on_hook[0] && hooks_baited() == (w == 1 ? TUN.long_hooks : 0));
        if (w == 1) { gear_take(F_LONG); CHECK(S.npack == n && !gear_out(F_LONG)); }      /* no bait to give back */
    }
    CHECK(seen[F_TROUT] == 2 && seen[F_GRAYLING] == 2 && seen[F_PIKE] == 1 && seen[F_WELS] == 4 && seen[F_ASP] == 4 && (seen[F_BURBOT] & 5) == 5 && off > 0);
    /* too low a level for the river, and not from one water to another or with the net */
    winter(); S.long_min = 1; S.nholes = 2; S.holes[0] = (Hole){.x = (int16_t)at[1], .made = S.t}; S.holes[1] = (Hole){.x = (int16_t)(at[1] + 50), .made = S.t};
    S.fish_xp = 0; CHECK(!net_fits(0)); S.fish_xp = 1000000; CHECK(net_fits(0) == F_LONG); S.long_min = 0; S.net_min = 1; CHECK(!net_fits(0));
}
/* The cellar: logs, bones and silver up to 150, then 3 roe for 25 more, four times, and all of it holds and comes out again. */
static void cellar_to_250(void)
{
    winter(); S.craft_xp = 1000000; S.rooms = NROOMS; S.cellar_tier = 3; S.roe = 2; S.ncellar = 0;
    CHECK(cellar_cap() == 150 && !can_craft(UP_CELLAR, 0)); S.roe = 13;
    for (int cap = 175; cap <= 250; cap += 25) { craft_finish(UP_CELLAR); CHECK(cellar_cap() == cap); }
    CHECK(S.roe == 1 && S.cellar_tier == tier_max(UP_CELLAR) && !can_craft(UP_CELLAR, 0));
    for (int i = 0; i < 260; i++) { S.npack = 1; S.pack[0] = (Item){.k = IT_KC, .cm = (uint8_t)(i % 90 + 1), .g = {(uint8_t)i, 3}, .made = S.t - i}; cellar_store(); }
    CHECK(S.ncellar == 250 && S.npack == 1);
    save_now(); memset(&S, 0, sizeof S); CHECK(load_save() && S.ncellar == 250);
    S.npack = 0; cellar_take(IT_KC); cellar_remove(100); cellar_take(IT_KC);
    CHECK(S.ncellar == 247 && S.pack[0].made == S.t && S.pack[1].made == S.t - 1 && S.pack[1].cm == 2 && S.pack[1].g[0] == 1 && S.pack[1].g[1] == 3);
    CHECK(food_idle_min() > 0);
}

/* The darkest forest: its headlamp (the first werewolf's crystal) lights by itself and is out again elsewhere.
 * You see a little without it and a little more in its beam ahead of you: the snow is darker behind you, but not black. */
static int bright_of(uint32_t q) { return (int)((q >> 16 & 255) + (q >> 8 & 255) + (q & 255)); }
static int snow_ahead(int at)               /* how bright the ground is 45 to 75 px east of there, on average */
{
    int sum = 0;
    for (int x = at + 45; x < at + 75; x++) for (int y = -4; y <= 1; y++) sum += bright_of(PALETTE_RGB[g_fb[vy(GROUND_Y + y) * SCREEN_W + x - cam]]);
    return sum / 180;
}
/* Without it the forest is shut: on foot, for arrows and for a save left in there. The crystal's popup follows the fang's, the first time only. */
static void too_dark_without_lamp(void)
{
    winter();
    S.food = FOOD_MAX;
    set_px(DARK_STOP - 60); m_btn = BTN_RIGHT; frames(200); m_btn = 0; frames(2);
    CHECK(px() == DARK_STOP && !lamp_on() && R.at_end && CAVE_X < DARK_STOP - 12);
    S.nlying = 0; arrow_lie(DARK_STOP + 90, 0, 0, 1, 0);
    CHECK(S.nlying == 1 && (S.lying[0].at & LIE_X) == DARK_STOP);
    set_px(DARKER_X + 700); game_suspend(); game_init(); frames(2);
    CHECK(px() == DARK_STOP);
    for (int kill = 0; kill < 2; kill++) {
        S.were = kill ? 3 : 1; S.were_hits = (uint8_t)(TUN.were_arrows - 1); S.under = 1; set_px(LAIR_CX + 60); R.were.xf = (LAIR_CX + 20) << 8;
        R.arr_ug = 1; R.arr_sil = 1;
        CHECK(arrow_hits(LAIR_CX + 20) == AH_GONE && has_lamp());
        frames(400);
        CHECK(R.nest_pop == NP_FANG);
        press(BTN_B);
        CHECK(R.nest_pop == (kill ? NP_NONE : NP_CRYSTAL));
        frames(60); press(BTN_B);
        CHECK(R.nest_pop == NP_NONE);
    }
    S.under = 0; set_px(DARK_STOP - 20); m_btn = BTN_RIGHT; frames(120); m_btn = 0; frames(2);
    CHECK(px() > DARKER_X && lamp_on());
    int at = px(); game_suspend(); game_init(); frames(2);
    CHECK(px() == at);
}
/* The first wolf gives silver, its fur and its head, a later one only bones, unless you still have no head; the werewolf gives none. */
static void wolf_gives_fur_and_head(void)
{
    winter();
    for (int kill = 0; kill < 3; kill++) {
        if (kill == 2) S.wolf_head = 0;       /* the first one fell while the head was the werewolf's */
        S.wolf_dead = 0; S.wolf_hits = 0; R.beasts_ok = 1; R.wolf.xf = WOLF_HOME << 8; R.arr_ug = 0; R.arr_sil = 1;
        CHECK(wolf_alive() && arrow_hits(WOLF_HOME) == AH_STUCK + ST_WOLF && S.wolf_dead);
        CHECK(S.bed_fur == 1 && S.silver == TUN.wolf_silver && S.wolf_head == (kill == 1 ? 1 : 2));
        S.wolf_head = 1;                      /* taken off: it stays off */
    }
    winter();
    S.were = 1; S.were_hits = (uint8_t)(TUN.were_arrows - 1); S.under = 1; set_px(LAIR_CX + 60); R.were.xf = LAIR_CX << 8; R.arr_ug = 1; R.arr_sil = 1;
    CHECK(arrow_hits(LAIR_CX) == AH_GONE && S.were == 2 && !S.wolf_head);
}
/* With you in the cave the werewolf keeps to the den's end until silver has hit it or it has been killed; then it walks the whole cave, and so it does
 * whenever you are not down there. It lets you be while you are on the rope, and stays where it is when you climb out: you see it from above. */
static void werewolf_roams(void)
{
    for (int k = 0; k < 4; k++) {                 /* only lured out, hit once, back from the dead, only lured out and you are in the forest above */
        winter();
        S.bear_suit = 1; S.bear_dead = S.t | 1; S.were = k == 2 ? 3 : 1; S.were_hits = k == 1; frames(2);
        S.under = k < 3; S.px = CAVE_X;
        int lo = 1 << 30, hi = 0;
        for (int i = 0; i < 20 * 60 * 50; i++) { were_update(20, 0); R.now += 20; lo = imin(lo, R.were.xf >> 8); hi = imax(hi, R.were.xf >> 8); }
        CHECK(lo >= CAVE_L + 36 && lo < CAVE_L + 60);
        CHECK(k ? hi > CAVE_X && hi < CAVE_R - 36 : hi <= BEAR_HOME + BEAR_RANGE + 2);
    }
    S.under = 1; set_px(CAVE_X); R.were.xf = CAVE_X << 8; R.were_mad = 0; R.were.moving = 0; R.were.until = R.now + 3000;      /* standing still, whatever the dice said before */
    R.act = ACT_CLIMB_DOWN; were_update(20, CAVE_X); CHECK(!R.were_mad);
    R.act = ACT_NONE; were_update(20, CAVE_X); CHECK(R.were_mad);
    S.under = 0; S.were = 1; S.were_hits = 0; were_update(20, CAVE_X); CHECK(!R.were_mad && R.were.xf >> 8 == CAVE_X && R.were.dir < 0);
    R.now += 16;                                  /* were_stop may be 1 ms ahead: the frame after */
    int f; CHECK(were_sprite(&f) == &SPR_a_were_sniff);
    for (int i = 0; i < 50 * 60 && !R.were.moving; i++) { R.now += 20; were_update(20, CAVE_X); }
    CHECK(were_sprite(&f) == &SPR_a_were_prowl || were_sprite(&f) == &SPR_a_were_turn);
}
static void headlamp_lights_itself(void)
{
    winter();
    S.were = 2;
    S.food = FOOD_MAX;
    set_px(DARK_X + 500); frames(2);
    CHECK(!lamp_on());
    set_px(DARKER_X + 600); m_btn = BTN_RIGHT; frames(20); m_btn = 0; frames(2);
    CHECK(R.area == 8 && lamp_on());
    while (gutter_t() < 700) frames(1);   /* the flame is all but out, and then burns again */
    CHECK(lamp_r() < 20);
    while (gutter_t() >= 0) frames(1);
    frames(2);
    CHECK(lamp_r() > 35);
    int black = bright_of(NIGHT_RGB[0]), at = px(), lit = snow_ahead(at);
    S.face = -1; frames(2);                 /* turned round: the same snow is behind you now */
    int dark = snow_ahead(at);
    CHECK(px() == at && lit > dark * 6 / 5 && dark > black * 3 / 2);
    S.face = 1; frames(2);
    CHECK(S.hp == hp_max());
    /* the thing comes nearer while you stand, is gone when you walk, and never touches you */
    int in; frames(60 * 20);
    CHECK(stalk(&in) == STALK_N && S.hp == hp_max());
    m_btn = BTN_RIGHT; frames(3); m_btn = 0; frames(1);
    CHECK(stalk(&in) == 0);
    set_px(WORLD_W - 60); m_btn = BTN_RIGHT; frames(120); m_btn = 0;
    CHECK(px() == WORLD_W - 12 && R.at_end);
}

/* Bats sleep till you walk under them, do no harm, and are back when you have been away. */
static void bats_wake_and_come_back(void)
{
    winter();
    S.were = 2;                             /* the lamp */
    S.food = FOOD_MAX;
    _Static_assert(sizeof R.bat_ms / sizeof R.bat_ms[0] == NROOST, "one time for each roost");
    for (int i = 0; i < NROOST; i++) CHECK(roost_x(i) > DARKER_X && roost_x(i) < WORLD_W - 30);
    set_px(roost_x(3) - 60); frames(5);
    CHECK(!R.bat_ms[3]);
    m_btn = BTN_RIGHT; frames(60); m_btn = 0; frames(1);
    CHECK(R.bat_ms[3] && !R.bat_ms[4]);
    frames(200);
    CHECK(S.hp == hp_max());
    set_px(DARK_X + 300); frames(60 * 22);
    CHECK(!R.bat_ms[3]);
}

/* The pile and the worm bed take fish after fish, and the bed keeps what you can't carry. */
static void worms_without_limit(void)
{
    winter();
    S.under = 0; set_px(COMPOST_X); frames(2);
    CHECK(S.heap == TUN.worm_dig && S.worms == 0);
    press(BTN_A); frames(400);
    CHECK(S.worms == TUN.worm_dig && compost_empty());
    S.npack = 4;
    for (int i = 0; i < 4; i++) S.pack[i] = (Item){.k = IT_PR, .made = S.t};
    press(BTN_UP); CHECK(R.show_pack);
    for (int i = 0; i < 4; i++) { CHECK(R.show_pack); press(BTN_A); frames(60); }
    CHECK(S.npack == 0 && !R.show_pack && S.heap == 4 * TUN.worm_dig && !worms_left());
    S.food = FOOD_MAX; minutes(TUN.worm_back_min + 1);
    CHECK(worms_left() == 4 * TUN.worm_dig);
    set_px(COMPOST_X); press(BTN_A); frames(400);
    CHECK(S.worms == 5 * TUN.worm_dig && compost_empty());
    for (int i = 0; i < NPLOTS; i++) CHECK(S.plots[i].fed);

    winter();
    S.altar = S.sroom = S.wroom = 1; S.under = 2; set_px(WBED_X + 40); S.bones = 100;
    CHECK(at_wbed(px()));
    for (int i = 0; i < 20; i++) { press(BTN_A); frames(60); }
    CHECK(S.bones == 0 && S.wgrow + S.wbed == 100);
    int grown = S.wbed;                                            /* one after another, wroom_min each */
    S.wgrow_min = 0; minutes(TUN.wroom_min - 1); CHECK(S.wbed == grown);
    minutes(1); CHECK(S.wbed == grown + 1 && S.wgrow == 99 - grown);
    minutes(TUN.wroom_min / 2); S.bones = TUN.wroom_bones;          /* more food doesn't start the one that is growing over */
    wbed_feed(TUN.wroom_worms, 0, 0); frames(60); CHECK(S.wgrow_min >= TUN.wroom_min / 2);
    S.bones = 0; S.wbed = 97; S.wgrow = 3;                         /* the last three, to be quick */
    while (S.wgrow && S.hp > 0) { S.food = FOOD_MAX; minutes(1); }
    CHECK(S.wbed == 100 && !S.wgrow);
    press(BTN_A); frames(60);
    CHECK(S.worms == 100 && !S.wbed);
    worms_add(890, 0); S.wbed = 50; press(BTN_A); frames(60);      /* 999 is all you can carry, the rest stay in the bed */
    CHECK(S.worms == 999 && S.wbed == 41);
    S.bones = 50; press(BTN_A); frames(60);
    CHECK(S.worms == 999 && S.wbed == 41 && S.bones == 50);
}

/* Every fish landed goes to the week's list, also one that is no record; not from an edited save. */
static void catches_go_to_the_week(void)
{
    winter();
    S.ever_g[F_PIKE] = 9000; S.ever_cm[F_PIKE] = 100;
    m_catch_g = 0; R.leg = 0; R.flop_kind = F_PIKE; R.fish_cm = 60; R.fish_g = 2500;
    land_finish();
    CHECK(m_catch_g == 2500 && S.ever_g[F_PIKE] == 9000);
    S.tampered = 1; R.fish_g = 2600;
    land_finish();
    CHECK(m_catch_g == 2500);
}

/* The best fish of an edited save don't live on in the next winter; an honest one's do. */
static void edited_records_end_with_the_winter(void)
{
    for (int t = 0; t < 2; t++) {
        winter();
        S.tampered = (uint8_t)t; S.record = 9000; S.respect = 7;
        for (int f = 1; f < NFISH; f++) { *ever_g(f) = 5000; *ever_cm(f) = 80; }
        new_winter(m_clock);
        CHECK(!S.tampered && (S.record == 0) == t && (S.respect == 0) == t);
        for (int f = 1; f < NFISH; f++) CHECK((*ever_g(f) == 0) == t && (*ever_cm(f) == 0) == t);
    }
}

/* Walking past the boat: its hint stays a while before the area's name takes its place. */
static void boat_hint_stays(void)
{
    winter();
    S.under = 0; S.stove = 600; set_px(BOAT_X + 20); R.area = 3; R.at_boat = 0; R.boat_ms = 0;
    m_btn = BTN_LEFT;
    for (int i = 0; i < 200 && !R.at_boat; i++) frames(1);
    CHECK(R.at_boat);
    char hint[sizeof R.msg]; memcpy(hint, R.msg, sizeof hint);
    R.area = 99;                          /* a new area right there */
    frames(60);
    CHECK(!R.at_boat && !strcmp(R.msg, hint));
    frames(200);
    CHECK(strcmp(R.msg, hint) != 0);
    m_btn = 0;
}

/* Frames of 90 ms: a maple bow's arrow doesn't jump over a hare, wherever it sits. */
static void slow_frames_hit_the_hare(void)
{
    for (int d = 30; d < 90; d++) {
        winter();
        S.under = 0; S.tier[UP_BOW] = 2; S.arrows = 5; S.born = S.t - 3 * DAY;
        set_px(200); S.face = 1; frames(2);
        S.wolf_dead = S.fox_dead = S.t;
        for (int i = 0; i < NHARES; i++) S.hare_dead[i] = i ? S.t : 0;
        R.hare[0].xf = (px() + 14 + d) << 8; R.now = m_ms;
        R.arr_state = 1; R.arr_dir = 1; R.arr_ug = 0; R.arr_sil = 0; R.arr_d = 0;
        R.arr_x0 = (int16_t)(px() + 14); R.arr_t0 = R.now; R.arr_fly = (uint16_t)TUN.arrow_ms;
        for (int i = 0; i < 20 && R.arr_state; i++) { R.now += 90; arrow_update(); }
        CHECK(S.hare_dead[0]);
    }
}

/* The food forecast is only worked out again when something changed, and is right then. */
static void forecast_keeps_up(void)
{
    winter();
    CHECK(food_idle_min() == food_idle_work());
    int was = food_idle_min();
    S.cellar[0] = S.cellar[1] = (Stored){IT_KR, 80, {0, 0}, 0}; S.ncellar = 2;
    CHECK(food_idle_min() == food_idle_work() && food_idle_min() > was);
    S.cellar[1].k = IT_PR; CHECK(food_idle_min() == food_idle_work());
    S.box[TR_BIRCH] += 9; CHECK(food_idle_min() == food_idle_work());
    S.food /= 2; CHECK(food_idle_min() == food_idle_work());
    S.mode = 0; CHECK(food_idle_min() == food_idle_work());
    S.npack = 0; CHECK(food_idle_min() == food_idle_work());
    for (int i = 0; i < 300; i++) { minutes(7); CHECK(food_idle_min() == food_idle_work()); }
}

/* The winter moved on to an hour whose weather has this fish. A pike never takes the kirp, so its weather is an ordinary one there. */
static void weather_of(int f)
{
    for (S.t = S.born; hot_fish() != f && S.t < S.born + 40 * DAY; S.t += 60) { }
    CHECK(hot_fish() == f);
}
/* The black river: its own fish on the kirp and the und, from its level; no net, no legendary fish let go there. */
static int black_hole(void)
{
    S.under = 0; set_px(BLACK_ICE0 + 100); S.nholes = 1;
    memset(&S.holes[0], 0, sizeof S.holes[0]);
    S.holes[0].x = S.px; S.holes[0].made = S.t;
    R.act = ACT_NONE; R.jig_x = 0;
    return S.px;
}
static void black_river_fish(void)
{
    winter(); weather_of(F_PIKE);
    int x = black_hole(), asp[2] = {0, 0}, line = 0, wels = 0, big = 0, zander = 0, trout = 0, burbot = 0, n = 2000;
    CHECK(on_black(x) && !on_river(x) && !on_far(x) && !on_lake(x) && zone() == Z_ICE);
    CHECK(on_far(FAR_X + 10) && !on_far(x) && on_lake(FAR_X + 10) && !on_lake(RIVER_X + 100));
    S.fish_xp = 0;
    jig_start(0); CHECK(!R.jig_x);
    S.pack[0].k = IT_RR; S.pack[0].cm = 15; S.npack = 1;
    set_line(0, F_PIKE); CHECK(!S.holes[0].fish && S.npack == 1);
    S.fish_xp = 1000000;
    CHECK(!gear_water(F_NET, x) && leg_out(x) < 0);
    set_line(0, F_PIKE); CHECK(S.holes[0].fish == F_ASP || S.holes[0].fish == F_BURBOT || S.holes[0].fish == F_ZANDER || S.holes[0].fish == F_WELS); CHECK(S.npack == 0);
    int32_t t = 0, tw = 0;                    /* an hour of the pike's weather without a wels, and one with it (in any weather: it goes before the forecast's fish) */
    for (int32_t h = S.born; h < S.born + 60 * DAY && (!t || !tw); h += 60) { S.t = h; if (wels_hour(wx_now())) tw = h; else if (hot_fish() == F_PIKE) t = h; }
    CHECK(t && tw);
    for (int i = 0; i < n; i++) {
        S.t = t; S.fish_xp = 1000000 + i;
        uint32_t key = kirp_key(x, DEP_TOP);
        int calm = kirp_fish(x, DEP_TOP, 0, key), fast = kirp_fish(x, DEP_TOP, 1, key);
        int low = kirp_fish(x, DEP_BOT, 1, kirp_key(x, DEP_BOT)); CHECK(low == F_EEL || low == F_BURBOT); burbot += low == F_BURBOT; trout += fast == F_TROUT;
        CHECK(calm == kirp_fish(x, DEP_TOP, 0, kirp_key(x, DEP_TOP)) && (calm == F_ASP || calm == F_EEL || calm == F_TROUT) && (calm != F_ASP || fast == F_ASP));
        asp[0] += calm == F_ASP; asp[1] += fast == F_ASP;
        S.t = t; int b = black_big(15); CHECK(b == F_ASP || b == F_BURBOT || b == F_ZANDER); zander += b == F_ZANDER; line += b == F_ASP;
        S.t = tw; b = black_big(15); wels += b == F_WELS; big += black_big(TUN.wels_big_cm + 1) == F_WELS;
    }
    CHECK(iabs(asp[0] * 100 / n - TUN.asp_pct) <= 3 && iabs(asp[1] * 100 / n - TUN.asp_tap_pct) <= 5);
    CHECK(iabs(burbot * 100 / n - TUN.black_burbot_pct) <= 4 && iabs(trout * 100 / n - TUN.black_trout_pct * (100 - TUN.asp_tap_pct) / 100) <= 4 && zander > n / 10 && zander < n / 4);
    CHECK(line > n / 20 && line < n / 4 && iabs(wels * 100 / n - TUN.wels_line_pct) <= 4 && iabs(big * 100 / n - TUN.wels_big_pct) <= 4);
    S.t = tw; S.nholes = 2; S.holes[1] = S.holes[0]; S.holes[1].x = S.px + 60;     /* one at a time: the line that gets it has it, and it is seen until it bites */
    for (int i = 0; i < 200 && S.holes[0].fish != F_WELS; i++) { S.holes[0].fish = F_NONE; R.act = ACT_NONE; S.npack = 1; S.pack[0].k = IT_RR; S.pack[0].cm = 30; CHECK(wels_seen()); set_line(0, F_PIKE); }
    CHECK(S.holes[0].fish == F_WELS && !wels_hour(wx_now()) && wels_seen());
    S.holes[0].flag = 1; CHECK(!wels_seen());
    int here[2] = {0, 0}, h = 6000, last = 0; S.salmon_p = 0;     /* the salmon and the wels take turns, and the bait only adds salmon */
    for (int i = 0; i < h; i++) {
        int v = visitor(i); if (!v) continue;
        CHECK(v != last && !(salmon_hour(i) && wels_hour(i))); last = v; here[v == F_WELS]++;
    }
    CHECK(here[0] == h / (2 * TUN.visit_h) && here[1] == here[0] && salmon_hour(0) && wels_hour(TUN.visit_h));
    S.lures |= 1 << (NLURES + RG_BAIT); int more = 0;
    for (int i = 0; i < h; i++) { more += salmon_hour(i); CHECK(visitor(i) == F_WELS ? i % (2 * TUN.visit_h) == TUN.visit_h : 1); }
    CHECK(iabs(more - h / 3) < h / 50);
}
/* The kirp there: the first tap may bring the asp, and starting again changes nothing. */
static void black_river_kirp(void)
{
    winter();
    int turned = 0, stayed = 0;
    for (int i = 0; i < 200; i++) {
        int x = black_hole();
        S.fish_xp = 1000000 + i; S.npack = 0; R.jig_dep = DEP_TOP; R.boost_ms = 0;
        jig_start(0);
        CHECK(R.jig_x && !R.jig_tapped);
        int f = R.jig_fish;
        CHECK(f == kirp_fish(x, DEP_TOP, 0, kirp_key(x, DEP_TOP)));
        jig_scare();
        CHECK(R.jig_fish == kirp_fish(x, DEP_TOP, 1, R.jig_key));
        if (f != F_ASP && R.jig_fish == F_ASP) turned++; else stayed++;
        f = R.jig_fish; R.jig_x = 0;
        jig_start(0); CHECK(R.jig_fish == f && R.jig_tapped);
        R.jig_x = 0;
    }
    CHECK(turned > 0 && stayed > 0);
}
/* An open hole at x with you at it, enough Fishing for every water, and the kirp at that depth. */
static void kirp_at(int x, int dep, int xp)
{
    S.under = 0; set_px(x); S.nholes = 1; S.npack = 0; S.worms = 0;
    memset(&S.holes[0], 0, sizeof S.holes[0]);
    S.holes[0].x = S.px; S.holes[0].made = S.t; S.fish_xp = xp;
    R.act = ACT_NONE; R.jig_x = 0; R.jig_bottle = 0; R.boost_ms = 0; R.jig_dep = (uint8_t)dep; R.miss_ms = 0;
    jig_start(0);
    CHECK(R.jig_x && R.jig_dep == dep);
}
#define LANDED (4000 + TUN.keep_ms)       /* ms: a catch is out and he has held it up */
static void ms_go(int ms) { frames(ms / 16 + 1); }
static void hold_up(int ms) { m_btn = BTN_UP; ms_go(ms); m_btn = 0; frames(1); }
/* The fight as a player does it: UP held, let go at two thirds of the meter, held again when it is down to a third. */
static void reel_in(void)
{
    int up = 1;
    for (int i = 0; i < 2500 && !R.act && R.jig_x && R.jig_bite; i++) {
        if (R.jig_bite == 2 && R.pull > FULL_PULL * 2 / 3) up = 0;   /* before the hook the meter still has the last fight's */
        else if (R.pull < FULL_PULL / 3) up = 1;
        m_btn = up ? BTN_UP : 0; frames(1);
    }
    m_btn = 0;
}
/* Each depth has its own fish. */
static void depths_have_their_fish(void)
{
    winter();
    static const struct { int x, dep; uint16_t may; } D[] = {
        {OFS + 950, DEP_TOP, 1 << F_ROACH | 1 << F_PERCH | 1 << F_IDE}, {OFS + 950, DEP_MID, 1 << F_WHITEFISH | 1 << F_ROACH | 1 << F_PERCH},
        {OFS + 950, DEP_BOT, 1 << F_RUFF | 1 << F_PERCH | 1 << F_BREAM | 1 << F_ZANDER}, {FAR_X + 200, DEP_BOT, 1 << F_RUFF | 1 << F_PERCH | 1 << F_BREAM | 1 << F_ZANDER},
        {RIVER_X + 130, DEP_TOP, 1 << F_TROUT | 1 << F_GRAYLING}, {RIVER_X + 130, DEP_BOT, 1 << F_TROUT | 1 << F_GRAYLING | 1 << F_SALMON}};
    for (int d = 0; d < (int)(sizeof D / sizeof *D); d++) {
        int seen = 0, n = 3000;
        for (int i = 0; i < n; i++) {
            S.fish_xp = 1000000 + i; S.t_ofs = i % 97 * 60;
            uint32_t key = kirp_key(D[d].x, D[d].dep);
            int calm = kirp_fish(D[d].x, D[d].dep, 0, key), fast = kirp_fish(D[d].x, D[d].dep, 1, key);
            seen |= 1 << calm | 1 << fast; CHECK(calm != F_ZANDER);
        }
        CHECK(seen == D[d].may);
    }
    CHECK(has_mid(OFS + 950) && has_mid(FAR_X + 200) && !has_mid(OFS + 640) && !has_mid(RIVER_X + 130) && !has_mid(BLACK_ICE0 + 150));
    for (int x = OFS + 610; x < FAR_X + 500; x += 7) CHECK(jig_row(x, DEP_TOP) < jig_row(x, DEP_BOT) && (!has_mid(x) || jig_row(x, DEP_MID) < jig_row(x, DEP_BOT)));
}
/* How many in 100 of the kirp's fish there are f, in the weather it is now and with no salmon about. */
static int share(int x, int dep, int fast, int f)
{
    int n = 6000, got = 0;
    S.salmon_p = (uint32_t)wx_now() + 1u;
    for (int i = 0; i < n; i++) { S.fish_xp = 1000000 + i; got += kirp_fish(x, dep, fast, kirp_key(x, dep)) == f; }
    return (got * 100 + n / 2) / n;
}
#define NEAR(a, b) CHECK(iabs((a) - (b)) <= 2)
/* Each fish has its own depth (Dec 26), its weather brings more of it just there, and the bigger ones keep to the bottom. */
static void fish_have_their_place(void)
{
    winter();
    enum { LAKE = OFS + 950, FAR = FAR_X + 200, RIVER = RIVER_X + 130, BLACK = BLACK_ICE0 + 150 };
    static const int W[] = {F_PIKE, F_PERCH, F_ROACH, F_RUFF, F_BREAM, F_ZANDER, F_TROUT, F_GRAYLING, F_BURBOT};
    int hot = TUN.hot_pct;
    weather_of(F_PIKE);
    NEAR(share(LAKE, DEP_MID, 0, F_WHITEFISH), TUN.whitefish_pct); NEAR(share(LAKE, DEP_MID, 1, F_WHITEFISH), TUN.whitefish_tap_pct);
    NEAR(share(LAKE, DEP_BOT, 1, F_ZANDER), TUN.zander_tap_pct); NEAR(share(FAR, DEP_BOT, 1, F_ZANDER), TUN.zander_tap_far_pct);
    NEAR(share(LAKE, DEP_BOT, 0, F_BREAM), TUN.bream_pct); NEAR(share(FAR, DEP_BOT, 0, F_BREAM), TUN.bream_far_pct);
    NEAR(share(LAKE, DEP_BOT, 0, F_RUFF), TUN.ruff_pct * (100 - TUN.bream_pct) / 100);
    NEAR(share(RIVER, DEP_BOT, 0, F_TROUT), TUN.trout_kirp_pct); NEAR(share(RIVER, DEP_TOP, 0, F_TROUT), TUN.trout_top_pct);
    NEAR(share(BLACK, DEP_TOP, 0, F_TROUT), TUN.black_trout_pct * (100 - TUN.asp_pct) / 100); NEAR(share(BLACK, DEP_BOT, 0, F_BURBOT), TUN.black_burbot_pct);
    static const int X[] = {LAKE, FAR, RIVER, BLACK};
    for (int x = 0; x < 4; x++) for (int d = 0; d < NDEP; d++) for (int fast = 0; fast < 2; fast++)   /* never nearly all the same */
        for (int f = F_PERCH; f < NFISH && (d != DEP_MID || x < 2); f++) CHECK(share(X[x], d, fast, f) <= 67);
    weather_of(F_ZANDER); NEAR(share(LAKE, DEP_BOT, 1, F_ZANDER), hot + (100 - hot) * TUN.zander_tap_pct / 100); CHECK(!share(LAKE, DEP_BOT, 0, F_ZANDER));
    weather_of(F_TROUT); NEAR(share(RIVER, DEP_BOT, 0, F_TROUT), hot + (100 - hot) * TUN.trout_kirp_pct / 100); NEAR(share(RIVER, DEP_TOP, 0, F_TROUT), TUN.trout_top_pct);
    NEAR(share(BLACK, DEP_TOP, 1, F_TROUT), (hot + (100 - hot) * TUN.black_trout_pct / 100) * (100 - TUN.asp_tap_pct) / 100);
    weather_of(F_GRAYLING); NEAR(share(RIVER, DEP_TOP, 0, F_GRAYLING), 100 - (100 - hot) * TUN.trout_top_pct / 100); NEAR(share(RIVER, DEP_BOT, 0, F_GRAYLING), 100 - TUN.trout_kirp_pct);
    weather_of(F_BURBOT); NEAR(share(BLACK, DEP_BOT, 0, F_BURBOT), hot + (100 - hot) * TUN.black_burbot_pct / 100);
    weather_of(F_BREAM); NEAR(share(FAR, DEP_BOT, 0, F_BREAM), hot + (100 - hot) * TUN.bream_far_pct / 100);
    for (int w = 0; w < 9; w++) {             /* in any weather each is likelier at its own depth */
        weather_of(W[w]);
        for (int fast = 0; fast < 2; fast++) {
            CHECK(share(RIVER, DEP_BOT, fast, F_TROUT) > share(RIVER, DEP_TOP, fast, F_TROUT) * 5 / 4 && share(RIVER, DEP_TOP, fast, F_GRAYLING) > share(RIVER, DEP_BOT, fast, F_GRAYLING) * 5 / 4);
            CHECK(W[w] == F_BURBOT || share(BLACK, DEP_BOT, fast, F_EEL) > share(BLACK, DEP_TOP, fast, F_EEL) * 5 / 4);
            CHECK(share(LAKE, DEP_TOP, fast, F_ROACH) > share(LAKE, DEP_MID, fast, F_ROACH) * 5 / 4 && share(LAKE, DEP_BOT, fast, F_BREAM) > 0 && !share(LAKE, DEP_MID, fast, F_BREAM));
        }
    }
    static const uint8_t F[] = {F_PERCH, F_TROUT, F_SALMON};
    for (int k = 0; k < 4; k++) {             /* 3: a perch off a line */
        long cm[2] = {0, 0};
        for (int i = 0; i < 16000; i++) {
            R.jig_x = k == 3 ? 0 : LAKE; R.land_jig = 0; R.jig_worm = 0; R.jig_dep = i & 1 ? DEP_BOT : DEP_TOP;
            roll_size(F[k % 3], LAKE, 1); cm[i & 1] += R.fish_cm;
        }
        if (k < 2) CHECK(cm[1] > cm[0] * 103 / 100); else CHECK(iabs((int)(cm[1] - cm[0])) < cm[0] / 80);
    }
    R.jig_x = 0; R.jig_dep = DEP_TOP;
}
/* Moving the kirp is no new draw, keeps the wait's progress, and scares a fish that is already in sight. */
static void moving_is_no_new_draw(void)
{
    winter();
    for (int i = 0; i < 100; i++) {
        kirp_at(OFS + 950, DEP_MID, 100 + i);
        int f = R.jig_fish, all = (int)(R.jig_end - R.jig_start);
        m_ms += 2000; R.now = m_ms;   /* not in sight yet in any weather */
        CHECK(!jig_seen());
        int left = jig_left_ms();
        jig_move(1); CHECK(R.jig_dep == DEP_BOT); jig_move(1); CHECK(R.jig_dep == DEP_BOT);
        jig_move(-1); CHECK(R.jig_dep == DEP_MID && R.jig_fish == f && iabs(jig_left_ms() - left) < all / 50);
        R.jig_end = R.now + 10000; R.jig_start = R.jig_end - (uint32_t)all;   /* in sight */
        jig_move(-1); CHECK(R.jig_dep == DEP_TOP && jig_left_ms() > 20000);
        jig_move(-1); CHECK(R.jig_dep == DEP_TOP);
        jig_move(1); CHECK(R.jig_fish == f);
        if (f == F_WHITEFISH) {               /* scared off stays scared off, also after moving away and back */
            jig_scare(); f = R.jig_fish;
            jig_move(1); jig_move(-1); CHECK(R.jig_fish == f);
            R.jig_x = 0; jig_start(0); CHECK(R.jig_fish == f);
        }
    }
    kirp_at(OFS + 640, DEP_TOP, 100);         /* two depths only by the shore */
    jig_move(1); CHECK(R.jig_dep == DEP_BOT); jig_move(-1); CHECK(R.jig_dep == DEP_TOP);
}
/* UP in time pulls any fish out. Without it only the kinds that hook themselves come up; the others are gone, a legendary fish and a bottle are not. */
static void pull_or_lose(void)
{
    winter();
    int lost = 0, self = 0, pulled = 0;
    S.food = FOOD_MAX; S.energy = ENERGY_MAX;
    for (int i = 0; i < 60; i++) {
        kirp_at(OFS + 950, i % 3, 200 + i);
        S.worms = 5; R.jig_worm = 1; S.holes[0].kleg = 0; R.jig_leg = 0;
        int f = R.jig_fish, up = i % 2, m = S.misses;
        R.jig_end = R.now + (uint32_t)TUN.strike_ms + 40; m_btn = 0;
        ms_go(100); CHECK(R.jig_bite && R.jig_x);
        jig_scare(); CHECK(R.jig_fish == f);  /* it is on: too late to scare it */
        R.jig_bottle = 0;
        if (up) { reel_in(); CHECK(R.act == ACT_LAND && !R.jig_x); }
        else ms_go(TUN.strike_ms + 50);
        if (up || self_hook(f)) { CHECK(R.act == ACT_LAND && S.holes[0].fish == f && S.misses == m && S.worms == 4); *(up ? &pulled : &self) += 1; }
        else { CHECK(!R.act && R.jig_x && !S.holes[0].fish && S.misses == m + 1 && S.worms == 4 && !S.npack); lost++;
               int d = R.jig_dep; press(BTN_UP); CHECK(R.jig_x && R.jig_dep == d); }   /* a pull just too late moves nothing */
    }
    CHECK(lost > 0 && self > 0 && pulled > 0);
    static const uint8_t SMALL[] = {F_PERCH, F_ROACH, F_RUFF};      /* hands-free XP is the same for every fish, a pull never gives less */
    for (int k = 0; k < 6; k++) {
        kirp_at(OFS + 950, DEP_BOT, 300);
        R.jig_leg = 0; R.jig_bottle = 0; R.jig_fish = SMALL[k / 2];
        jig_take(0, k & 1); CHECK(R.act == ACT_LAND);
        for (int i = 0; i < 1000 && R.phase < 2; i++) frames(1);
        CHECK(S.npack == 1 && S.fish_xp - 300 == (k & 1 ? imax(TUN.afk_xp, fish_xp_of(SMALL[k / 2])) : TUN.afk_xp));
    }
    static const int WATER[] = {OFS + 950, FAR_X + 200, RIVER_X + 130, BLACK_ICE0 + 150};   /* near the lake's ice nearly all come up hands-free, in the rivers none */
    int32_t t = S.t; weather_of(F_PIKE);
    for (int w = 0; w < 4; w++) for (int d = 0; d < NDEP; d += 2) {
        int free = 0, n = 1000;
        for (int i = 0; i < n; i++) { S.fish_xp = 1000000 + i; free += self_hook(kirp_fish(WATER[w], d, 0, kirp_key(WATER[w], d))); }
        CHECK(w < 2 ? free > n * 3 / 4 : !free);
    }
    S.t = t;
    for (int k = 0; k < 2; k++) {             /* 0: a legendary fish, 1: a bottle */
        kirp_at(OFS + 950, DEP_TOP, 5000);
        if (!k) { S.holes[0].kleg = 1; S.holes[0].kfish = F_PERCH; R.jig_x = 0; jig_start(0); CHECK(R.jig_leg == 1 && R.jig_fish == F_PERCH); }
        else { R.jig_bottle = 1; R.jig_leg = 0; }   /* a legendary fish that happens to be here would go first */
        for (int n = 0; n < 2 && !k; n++) {   /* missed: it stays, but another fish bites first */
            R.jig_end = R.now + (uint32_t)TUN.strike_ms + 40;
            ms_go(TUN.strike_ms + 200);
            CHECK(R.jig_x && !R.jig_bite && !R.act && !R.jig_leg && S.holes[0].kleg == 1);
            R.jig_fish = F_ROACH; R.jig_end = R.now + (uint32_t)TUN.strike_ms + 40; ms_go(100); R.jig_bottle = 0; ms_go(TUN.strike_ms + 200);
            CHECK(R.act == ACT_LAND && !R.leg && S.holes[0].kleg == 1);
            for (int i = 0; i < 1000 && (R.act || !R.jig_x); i++) frames(1);
            CHECK(R.jig_leg == 1);
        }
        if (!k) { jig_move(1); CHECK(!R.jig_leg && S.holes[0].kleg == 1); jig_move(-1); CHECK(R.jig_leg == 1); }
        R.jig_end = R.now + (uint32_t)TUN.strike_ms + 40; ms_go(100); reel_in();
        CHECK(R.act == ACT_LAND && (k ? R.bottle && !R.jig_bottle : R.leg == 1 && !S.holes[0].kleg));
        ms_go(LANDED);
    }
    kirp_at(OFS + 950, DEP_TOP, 5000); R.jig_leg = 0; S.holes[0].kleg = 0; R.jig_fish = F_IDE; R.jig_bottle = 1;   /* a bottle comes up hands-free, whatever fish is there */
    int notes = S.notes, miss = S.misses; S.tmap = 1;
    R.jig_end = R.now + (uint32_t)TUN.strike_ms + 40; ms_go(TUN.strike_ms + 200);
    CHECK(R.act == ACT_LAND && R.bottle && !R.jig_bottle); ms_go(LANDED); CHECK(S.notes != notes && S.misses == miss); S.tmap = 0; R.nest_pop = 0;
    S.holes[0].kfish = F_WHITEFISH; S.holes[0].kleg = 0;   /* saved before the depths: means nothing now */
    R.act = 0; R.jig_x = 0; S.npack = 0; jig_start(0); CHECK(!S.holes[0].kfish || S.holes[0].kleg);
}
/* The fish comes up while UP is held, sinks when it isn't, and is off after a while of slack line. */
static void reel_by_holding(void)
{
    winter();
    for (int k = 0; k < 3; k++) {
        kirp_at(OFS + 950, DEP_BOT, 400);
        R.jig_leg = 0; R.jig_fish = k == 2 ? F_PERCH : F_ZANDER;
        int m = S.misses, row = jig_row(R.jig_x, DEP_BOT), all = reel_all(R.jig_x);
        CHECK(all > 1000 && all < 4000 && reel_row(R.jig_x, 0, all) == row && reel_row(R.jig_x, all, all) == REEL_TOP);
        m_btn = BTN_UP; R.jig_end = R.now + (uint32_t)(TUN.strike_ms + TUN.strike_early_ms) + 500;
        frames(1); CHECK(R.jig_dep != DEP_BOT); R.jig_dep = DEP_BOT; R.jig_fish = k == 2 ? F_PERCH : F_ZANDER; R.jig_leg = 0; R.jig_end = R.now + (uint32_t)TUN.strike_ms + 200;
        ms_go(400); CHECK(R.jig_bite == 1);   /* held since before the bite: not hooked */
        R.jig_bottle = 0; m_btn = 0; frames(2);
        frames(0); m_btn = BTN_UP; frames(1); R.run_dir = 0; R.fight_ms = 2000;   /* it rests for a while */
        hold_up(500); CHECK(R.jig_bite == 2 && !R.act && R.reel > 400);
        int up = R.reel; ms_go(300); CHECK(R.reel < up && R.reel > 0 && R.jig_bite == 2);
        press(BTN_DOWN); CHECK(R.jig_dep == DEP_BOT && R.jig_bite == 2);
        if (k == 0) { reel_in(); CHECK(R.act == ACT_LAND && S.holes[0].fish == F_ZANDER && R.strike); }
        else {
            ms_go(TUN.strike_ms + 100);
            if (k == 1) CHECK(!R.act && R.jig_x && S.misses == m + 1);
            else CHECK(R.act == ACT_LAND && !R.strike && S.holes[0].fish == F_PERCH);
        }
        m_btn = 0; ms_go(LANDED);
    }
}
/* UP a moment before the bite moves nothing. Still held when the fish bites, it hooks it; let go before, it doesn't. */
static void early_pull(void)
{
    winter();
    for (int k = 0; k < 2; k++) {
        kirp_at(OFS + 950, DEP_BOT, 400); R.jig_leg = 0; R.jig_fish = F_ZANDER;
        R.jig_end = R.now + (uint32_t)TUN.strike_ms + 1000; int left = jig_left_ms();
        m_btn = BTN_UP; ms_go(200); CHECK(R.jig_dep == DEP_BOT && !R.jig_bite && jig_left_ms() < left && R.jig_fish == F_ZANDER);
        if (k) m_btn = 0;
        ms_go(900); CHECK(R.jig_bite == (k ? 1 : 2));
        m_btn = 0; frames(2); press(BTN_B); CHECK(!R.jig_x);
        kirp_at(OFS + 950, DEP_BOT, 400); R.jig_end = R.now + (uint32_t)TUN.strike_ms + 1000;
        press(BTN_DOWN); CHECK(R.jig_dep == DEP_BOT);
    }
}
/* A fish lost is lost: opening the game again doesn't bring it back. And a legendary one is one roll at every depth. */
static void no_second_chance(void)
{
    winter();
    kirp_at(RIVER_X + 130, DEP_BOT, 1000000); R.jig_leg = R.jig_bottle = 0;
    uint32_t key = R.jig_key; R.jig_fish = F_SALMON; jig_take(0, -1);
    CHECK(S.misses == 1 && R.jig_key != key);
    game_suspend(); game_init(); CHECK(S.misses == 1 && kirp_key(S.holes[0].x, DEP_BOT) != key);
    int one = 0, all = 0, n = 30000;
    for (int i = 0; i < n; i++) {
        Hole h = {.x = OFS + 950};
        S.fish_xp = 1000000 + i;
        one += kirp_leg(&h, DEP_TOP) > 0; for (int d = 1; d < NDEP; d++) kirp_leg(&h, d);
        all += h.kleg > 0;
    }
    CHECK(one > n / TUN.leg_one_in / 2 && all == one);
}
/* The fight: the fish swims about in the water and never through the bed, too much pull tears it loose, and the small ones come up by only holding. A test for each k: they are the slowest. */
static void fight_one(int k)
{
    winter();
    static const struct { int x; uint8_t dep, f; } T[] = {{OFS + 950, DEP_TOP, F_PERCH}, {OFS + 950, DEP_BOT, F_RUFF}, {OFS + 950, DEP_TOP, F_ROACH}, {OFS + 950, DEP_BOT, F_ZANDER},
        {RIVER_X + 130, DEP_BOT, F_SALMON}, {RIVER_X + 130, DEP_TOP, F_TROUT}, {BLACK_ICE0 + 150, DEP_BOT, F_EEL}, {BLACK_ICE0 + 150, DEP_TOP, F_ASP}};
    {
        int held = 0, won = 0, side = 0, n = 40, ms = 0;
        for (int i = 0; i < 2 * n; i++) {
            kirp_at(T[k].x, T[k].dep, 1000000 + i);
            int m = S.misses;
            R.jig_leg = 0; R.jig_fish = T[k].f; R.jig_end = R.now + (uint32_t)TUN.strike_ms; m_btn = 0; frames(2); R.jig_bottle = 0;
            CHECK(R.jig_bite == 1); m_btn = BTN_UP; frames(1); CHECK(R.jig_bite == 2);
            uint32_t t0 = R.now;
            for (int j = 0, up = 1; j < 2500 && R.jig_x && R.jig_bite == 2; j++) {
                if (i >= n) { if (R.pull > FULL_PULL * 2 / 3) up = 0; else if (R.pull < FULL_PULL / 3) up = 1; }
                m_btn = up ? BTN_UP : 0; frames(1);
                if (R.jig_bite != 2) break;
                int dx = R.swim / 1000, row = reel_row(R.jig_x, R.reel, reel_all(R.jig_x));
                side = imax(side, iabs(dx)); CHECK(iabs(dx) <= FIGHT_ROOM && bed_row(R.jig_x + dx) >= row - 3);
            }
            m_btn = 0;
            CHECK(R.act == ACT_LAND ? R.strike && !R.esc && S.misses == m : S.misses == m + 1);
            if (i < n) held += R.act == ACT_LAND; else { won += R.act == ACT_LAND; ms += (int)(R.now - t0); }
        }
        if (getenv("FIGHT")) printf("%s only holding %d/%d, letting go %d/%d in %d ms, %d px aside\n", FISH_NAME[T[k].f], held, n, won, n, ms / n, side);
        CHECK(won == n && side > 3 && ms / n < 12000);
        CHECK(self_hook(T[k].f) ? held == n : held < n);
    }
}
static void fight_perch(void) { fight_one(0); }
static void fight_ruff(void) { fight_one(1); }
static void fight_roach(void) { fight_one(2); }
static void fight_zander(void) { fight_one(3); }
static void fight_salmon(void) { fight_one(4); }
static void fight_trout(void) { fight_one(5); }
static void fight_eel(void) { fight_one(6); }
static void fight_asp(void) { fight_one(7); }
static void fight_the_fish(void)
{
    winter();
    for (int f = F_PERCH; f < NFISH; f++) {     /* the heavier, the stronger; the size it fought with is the size you land */
        int lo, hi, was = 0; fish_cm_range(f, &lo, &hi);
        R.jig_leg = R.jig_bottle = 0; R.jig_fish = (uint8_t)f;
        for (R.fish_cm = lo; R.fish_cm <= hi * 3 / 2; R.fish_cm++) { int st = fight_str(); CHECK(st >= was && st > 0 && st <= TUN.fight_max * 10); was = st; }
        R.fish_cm = lo; was = fight_str(); R.fish_cm = hi; CHECK(fight_str() > was);
    }
    for (int i = 0; i < 20; i++) {
        kirp_at(RIVER_X + 130, DEP_BOT, 1000000 + i); R.jig_leg = 0; R.jig_fish = F_TROUT; R.jig_end = R.now + (uint32_t)TUN.strike_ms; frames(2); R.jig_bottle = 0;
        m_btn = BTN_UP; frames(1); int cm = R.fish_cm, g = R.fish_g; CHECK(R.jig_bite == 2 && cm > 0);
        reel_in(); CHECK(R.act == ACT_LAND && R.fish_cm == cm && R.fish_g == g && !R.sized);
    }
    for (int k = 0; k < 2; k++) {             /* left and right don't leave a fish that is on, also held from then on; B does, and so do they before the bite */
        int d = k ? BTN_RIGHT : BTN_LEFT;
        kirp_at(OFS + 950, DEP_BOT, 400); R.jig_leg = 0; R.jig_fish = F_ZANDER; R.jig_end = R.now + (uint32_t)TUN.strike_ms; frames(2); R.jig_bottle = 0;
        int x = S.px; press(d); CHECK(R.jig_bite == 1 && S.px == x);
        m_btn = BTN_UP | d; frames(1); CHECK(R.jig_bite == 2);   /* a slanted press hooks it */
        ms_go(300); CHECK(R.jig_bite == 2 && R.reel > 200 && S.px == x);
        R.pull = FULL_PULL; frames(1); CHECK(R.jig_x && !R.jig_bite);
        ms_go(300); CHECK(R.jig_x && S.px == x && !R.walking); m_btn = 0; frames(2);
        press(d); CHECK(!R.jig_x);
        kirp_at(OFS + 950, DEP_BOT, 400); R.jig_leg = 0; R.jig_fish = F_ZANDER; R.jig_end = R.now + (uint32_t)TUN.strike_ms; frames(2); R.jig_bottle = 0;
        hold_up(200); CHECK(R.jig_bite == 2); press(BTN_B); CHECK(!R.jig_x && !R.act);
    }
    kirp_at(OFS + 950, DEP_TOP, 5000);        /* a legendary fish that tears loose is still there, and bites again after the next fish */
    S.holes[0].kleg = 1; S.holes[0].kfish = F_PERCH; R.jig_x = 0; jig_start(0); int m = S.misses;
    jig_take(0, -1); CHECK(R.jig_x && !R.jig_leg && S.misses == m && S.holes[0].kleg == 1);
    R.jig_fish = F_ROACH; jig_take(0, 0); CHECK(R.act == ACT_LAND && !R.leg); ms_go(LANDED); CHECK(R.jig_x && R.jig_leg == 1);
}
/* The size of a fish at the kirp or on an und is settled before it is landed, so it can be shown. Looking again is no new draw, and it takes nothing from the game's dice. */
static void seen_size_is_the_size(void)
{
    int differ = 0, was = 0;
    for (int i = 0; i < 40; i++) {
        kirp_at(OFS + 950, DEP_BOT, 400 + 50 * i); R.jig_leg = 0; R.jig_bottle = 0;
        uint32_t dice = S.rng;
        catch_size(0, R.jig_fish, R.jig_x, 1); int cm = R.fish_cm, g = R.fish_g;
        CHECK(S.rng == dice && R.jig_x == OFS + 950);
        catch_size(0, R.jig_fish, R.jig_x, 0); CHECK(R.fish_cm <= cm);      /* hands-free: the same one, or smaller */
        R.fish_cm = 0; fight_start(); CHECK(R.fish_cm == cm && R.fish_g == g);
        differ += cm != was; was = cm;
        winter(); S.nholes = 1; S.holes[0] = (Hole){.x = OFS + 950, .fish = F_PIKE, .flag = 1, .bait = F_ROACH, .made = S.t, .ready_s = R.now_s - i};
        catch_size(&S.holes[0], F_PIKE, OFS + 950, 0); cm = R.fish_cm;
        R.jig_x = OFS + 700; R.jig_worm = 2; catch_size(&S.holes[0], F_PIKE, OFS + 950, 0); CHECK(R.fish_cm == cm && R.jig_x == OFS + 700);      /* a fat worm elsewhere has no part in it */
        R.jig_x = 0; R.land_jig = 0; land(0); CHECK(R.act == ACT_LAND && R.fish_cm == cm);
    }
    CHECK(differ > 20);
}
/* In the water a longer fish is never drawn smaller, all up to a metre are on one true scale, and only the longest are held back. */
static void big_fish_fit_the_picture(void)
{
    for (int f = F_PERCH; f < NFISH; f++) {
        int lo, hi, was = 0; fish_cm_range(f, &lo, &hi);
        for (int cm = lo; cm <= hi * 3 / 2; cm++) { int len = hook_len(f, cm); CHECK(len >= was && len <= 110); was = len; }
        for (int z = 0; z < FISH_SIZES; z++) { const Sprite *s = FISH_SPR[f - 1][z]; CHECK(!s || (s->fw <= PW && s->h <= PH && FISH_LEN[f - 1][z] < BW)); }      /* or fish_bend() draws nothing */
    }
    for (int f = F_PERCH; f < NFISH; f++) {                /* true to the px, and a picture near that length for every fish that isn't a trophy */
        int lo, hi; fish_cm_range(f, &lo, &hi);
        for (int cm = lo; cm <= hi; cm++) {
            int len = hook_len(f, cm), off = 999;
            if (cm > 11 && cm <= 100) CHECK(iabs(len - cm * TUN.fish_px_m / 100) <= 1);
            for (int z = 0; z < FISH_SIZES; z++) if (FISH_LEN[f - 1][z]) off = imin(off, iabs(len - FISH_LEN[f - 1][z]));
            CHECK(off * 100 <= len * 15 + 100);
        }
    }
    CHECK(hook_len(F_WELS, 150) > hook_len(F_SALMON, 110) && hook_len(F_WELS, 150) < 150 * TUN.fish_px_m / 100);
}
/* All the kirp's upgrades together make bites come sooner, but not at once. */
static int kirp_wait(int x) { kirp_at(x, DEP_TOP, S.fish_xp); return (int)(R.jig_end - R.jig_start); }
static void end_game_kirp_is_no_machine_gun(void)
{
    winter(); weather_of(F_BURBOT);           /* not near the ice there */
    int first = kirp_wait(OFS + 950);
    CHECK(first >= TUN.jig_wait_s * 850 && first <= TUN.jig_wait_s * 1150);
    for (int t = 1, was = first; t <= 3; t++) { S.tier[UP_ROD] = (uint8_t)t; int w = kirp_wait(OFS + 950); CHECK(w < was); was = w; }
    S.spoon_sil[TR_MAPLE] = 1; S.fish_xp = 1000000;
    for (int k = 0; k < 2; k++) {
        S.worms = 0; int bare = kirp_wait(k ? RIVER_X + 130 : OFS + 950);
        CHECK(bare * (100 - TUN.worm_pct) / 100 >= (k ? 25000 : 13000) && bare < 80000);
    }
}
/* The und: the bait matters, the first river gives trout and some grayling, and with several kinds you choose. */
static void bait_matters(void)
{
    winter();
    int n = 6000, c[3][NFISH] = {{0}}, night[NFISH] = {0}, farz = 0;
    for (int i = 0; i < n; i++) {
        S.t_ofs = i % 97 * 60;
        for (int b = 0; b < 3; b++) c[b][lake_big(BAITS[b], 0, 0)]++;
        night[lake_big(F_RUFF, 0, 1)]++; farz += lake_big(F_RUFF, 1, 0) == F_ZANDER;
    }
    CHECK(c[0][F_PIKE] > c[1][F_PIKE] * 2 && c[1][F_BURBOT] > c[0][F_BURBOT] * 2 && c[1][F_ZANDER] > c[0][F_ZANDER]);
    CHECK(night[F_BURBOT] > c[1][F_BURBOT] && farz > c[1][F_ZANDER]);
    S.t_ofs = 0; S.t = 23 * 60; CHECK(und_night()); S.t = 5 * 60; CHECK(und_night()); S.t = 6 * 60; CHECK(!und_night()); S.t = 12 * 60; CHECK(!und_night());
    kirp_at(OFS + 950, DEP_MID, 1000); R.jig_x = 0;
    S.npack = 3; S.pack[0] = (Item){.k = IT_RR, .cm = 20}; S.pack[1] = (Item){.k = IT_RR, .cm = 15}; S.pack[2] = (Item){.k = IT_UR, .cm = 12};
    press(BTN_UP); CHECK(R.bait_open && R.bait_k == F_ROACH && !S.holes[0].fish);
    int x = S.px;
    press(BTN_RIGHT); CHECK(R.bait_open && R.bait_k == F_RUFF && S.px == x);
    press(BTN_RIGHT); CHECK(R.bait_k == F_ROACH);          /* no perch: skipped */
    press(BTN_B); CHECK(!R.bait_open && !S.holes[0].fish && S.npack == 3);
    press(BTN_UP); press(BTN_UP);
    CHECK(!R.bait_open && S.holes[0].bait == F_ROACH && S.npack == 2 && S.pack[0].cm == 20);   /* the smallest one */
    ms_go(1000);
    S.holes[0].fish = 0; S.npack = 1; S.pack[0] = (Item){.k = IT_UR, .cm = 12};
    press(BTN_UP); CHECK(!R.bait_open && S.holes[0].bait == F_RUFF && !S.npack);     /* one kind: no question */
    ms_go(1000);
    black_hole(); S.fish_xp = 1000000; S.npack = 2; S.pack[0] = (Item){.k = IT_RR, .cm = 15}; S.pack[1] = (Item){.k = IT_PR, .cm = 30};
    CHECK(bait_auto(1) == F_PERCH);
    int gray = 0;
    for (int i = 0; i < 1000; i++) { kirp_at(RIVER_X + 130, DEP_TOP, 1000000 + i); R.jig_x = 0; set_line(0, F_TROUT); int f = S.holes[0].fish; CHECK(f == F_TROUT || f == F_GRAYLING); gray += f == F_GRAYLING; }
    CHECK(iabs(gray / 10 - TUN.grayling_line_pct) <= 6);
}
/* Its fish through the pack, the stove, the smoker and the drying lines, and in the records, also of the next winter. */
static void new_fish_are_fish(void)
{
    winter();
    for (int f = 1; f < NFISH; f++) CHECK(fish_little(f)->fw <= 40 && fish_little(f)->h <= 15 && FISH_BIG[f - 1]->fw <= 116 && FISH_BIG[f - 1]->h <= 48);   /* the pack's places, and its large picture */
    for (int f = F_IDE; f < NFISH; f++) {
        CHECK(item_fish(RAW_OF[f]) == f && item_fish(COOKED_OF[f]) == f && item_fish(SMOKED_OF[f]) == f && item_fish(dried_of(f)) == f);
        CHECK(is_raw(RAW_OF[f]) && !is_raw(COOKED_OF[f]) && !is_raw(dried_of(f)));
        S.npack = 0; R.leg = 0; R.flop_kind = (uint8_t)f; R.fish_cm = 50; R.fish_g = 1600;
        land_finish();
        CHECK(S.npack == 1 && S.pack[0].k == RAW_OF[f] && *ever_g(f) == 1600);
        int cm; uint32_t g; fish_best(f, &cm, &g); CHECK(cm == 50 && g == 1600);
    }
    CHECK(S.caught_black[0] == 1 && S.caught_black[1] == 1 && S.caught_deep[0] == 1 && S.caught_deep[1] == 1);
    CHECK(!strcmp(item_name(IT_QS), "SMOKED ASP") && !strcmp(item_name(IT_ID), "DRIED IDE") && !strcmp(item_name(IT_NR), "RAW EEL") && !strcmp(item_name(IT_SD), "DRIED WELS"));
    new_winter(m_clock);
    CHECK(!S.caught_black[0] && !S.best_black_cm[1] && *ever_cm(F_IDE) == 50 && *ever_g(F_ASP) == 1600);
    CHECK(!S.caught_deep[0] && !S.best_deep_cm[1] && *ever_cm(F_EEL) == 50 && *ever_g(F_WELS) == 1600);
}
/* The ide lives in the lake since v51, and the net counts it as one; an ide waiting at a hole in the black river is an eel. */
static void ide_lives_in_the_lake(void)
{
    winter();
    for (int far = 0; far < 2; far++) {
        int ide = 0, n = 20000;
        for (int i = 0; i < n; i++) { int f = net_small(far); CHECK(f != F_EEL && f != F_ASP); ide += f == F_IDE; }
        CHECK(ide > n * TUN.net_ide_pct / 200 && ide < n * TUN.net_ide_pct / 50);
    }
    for (int i = 0; i < 300 && !S.caught_black[0]; i++) {
        S.npack = 0; S.net_min = (uint16_t)(1 + TUN.net_hold * net_every());
        int perch = S.caught_perch, ide = 0, p = 0;
        gear_lift_finish();
        for (int k = 0; k < S.npack; k++) { ide += S.pack[k].k == IT_IR; p += S.pack[k].k == IT_PR; }
        CHECK(S.caught_black[0] == ide && S.caught_perch == perch + p);
    }
    CHECK(S.caught_black[0] > 0);
    black_hole();
    S.nholes = 2; S.holes[1] = S.holes[0]; S.holes[1].x = OFS + 700;
    S.holes[0].kfish = S.holes[1].kfish = F_IDE;
    for (int i = 0; i < 2; i++) S.holes[i].x = (int16_t)(S.holes[i].x - BOG_OLD);      /* where they were before the open raba (v56) */
    static const Item none[V51_PACK];
    migrate(50, none);
    CHECK(S.holes[0].kfish == F_EEL && S.holes[1].kfish == F_IDE);
}

/* Carved spoon lures: one ladder, the bare ones by their wood and the fancy ones over them, of any wood; the best counts, and the waits get that much shorter; soup needs only water. */
static void spoon_lures(void)
{
    winter();
    memset(S.spoon, 0, sizeof S.spoon); memset(S.spoon_sil, 0, sizeof S.spoon_sil); S.water = 0;
    CHECK(lure_bonus() == 0 && lure_best() == -1 && !can_soup()); S.water = 1; CHECK(can_soup());
    for (int t = 1; t < NLT; t++) CHECK(lure_pct(t) > lure_pct(t - 1));
    CHECK(lure_pct(0) == TUN.lure_wood_pct && lure_pct(LT_SILVER) == TUN.lure_silver_pct);
    for (int t = 0; t < NTR; t++) { S.spoon[WOOD_ORDER[t]][SPN_PLAIN] = 50; CHECK(lure_best() == t && spoon_kinds() == t + 1); }
    S.spoon[TR_SPRUCE][SPN_RED] = 1; CHECK(lure_best() == LT_RED && lure_bonus() == TUN.lure_red_pct);      /* over maple, whatever its wood */
    S.spoon[TR_PINE][SPN_RED] = 2; CHECK(lure_have(LT_RED) == 3 && spoon_kinds() == NTR + 1);
    S.spoon[TR_MAPLE][SPN_PERCH] = 1; CHECK(lure_best() == LT_PERCH);
    S.spoon[TR_SPRUCE][SPN_GOLD] = 1; CHECK(lure_best() == LT_GOLD);
    S.spoon_sil[TR_BIRCH] = 1; CHECK(lure_best() == LT_SILVER && lure_bonus() == TUN.lure_silver_pct && spoon_kinds() == NLT);
    memset(S.spoon_sil, 0, sizeof S.spoon_sil);
    S.nholes = 1; S.holes[0].x = OFS + 900; R.jig_dep = DEP_TOP; R.jig_worm = 0;
    memset(S.spoon, 0, sizeof S.spoon); jig_draw(&S.holes[0], 1000); int bare = (int)(R.jig_end - R.jig_start);
    S.spoon[TR_MAPLE][SPN_GOLD] = 1; jig_draw(&S.holes[0], 1000); int best = (int)(R.jig_end - R.jig_start), pct = lure_bonus();
    CHECK(pct == TUN.lure_gold_pct && best < bare && best >= bare * (100 - pct) / 100 - 3000);
    S.silver = 0; int n[NSPOON] = {0};
    R.spoon_wood = NTR - 1;                   /* maple has all the luck, */
    for (int i = 0; i < 4000; i++) { *box_of(TR_MAPLE) = 20; memset(S.spoon, 0, sizeof S.spoon); spoon_finish(); for (int d = 0; d < NSPOON; d++) n[d] += *lure_n(TR_MAPLE, d); }
    CHECK(n[SPN_PLAIN] > n[SPN_RED] && n[SPN_RED] > n[SPN_PERCH] && n[SPN_PERCH] > n[SPN_GOLD] && n[SPN_GOLD] > 0 && n[0] + n[1] + n[2] + n[3] == 4000 && !n[SPN_SILVER]);
    int poor = 0; R.spoon_wood = 0;           /* spruce a quarter of it */
    for (int i = 0; i < 4000; i++) { S.box[TR_SPRUCE] = 20; memset(S.spoon, 0, sizeof S.spoon); spoon_finish(); poor += !*lure_n(TR_SPRUCE, SPN_PLAIN); }
    CHECK(poor > 0 && poor * 2 < 4000 - n[SPN_PLAIN]);
    int made = 0;                             /* with silver in hand the top one comes too, and takes some */
    for (int i = 0; i < 4000; i++) { S.box[TR_SPRUCE] = 20; S.silver = 5; S.spoon_sil[TR_SPRUCE] = 0; spoon_finish(); made += S.spoon_sil[TR_SPRUCE]; CHECK(S.silver == 5 - S.spoon_sil[TR_SPRUCE] * TUN.silver_per_lure); }
    CHECK(made > 0 && made < 4000 * TUN.spoon_silver_pct / 100 * 3);
    memset(S.spoon, 0, sizeof S.spoon); S.spoon[TR_PINE][SPN_PLAIN] = 1; S.under = 1; R.craft_open = 2; R.rack_sel = 1;      /* the arrows walk round the rack, B closes it, the one in use stays */
    static const uint32_t KEYS[] = {BTN_DOWN, BTN_RIGHT, BTN_RIGHT, BTN_RIGHT, BTN_LEFT, BTN_UP}; static const uint8_t AT[] = {5, 6, 7, 0, 7, 3};
    for (int i = 0; i < 6; i++) { m_btn = KEYS[i]; frames(2); m_btn = 0; frames(2); CHECK(R.craft_open == 2 && R.rack_sel == AT[i] && lure_best() == 1); }
    m_btn = BTN_B; frames(2); m_btn = 0; frames(2); CHECK(!R.craft_open);
    memset(S.spoon, 0, sizeof S.spoon); memset(S.spoon_sil, 0, sizeof S.spoon_sil); S.silver = 0;      /* the card names what came out, and a painted one is new only once, whatever the wood */
    S.spoon[TR_MAPLE][SPN_RED] = S.spoon[TR_MAPLE][SPN_PERCH] = S.spoon[TR_MAPLE][SPN_GOLD] = 1;
    for (int i = 0; i < 400; i++) { S.box[TR_PINE] = 20; R.spoon_wood = 1; int had = lure_have(1); spoon_finish(); CHECK(R.spoon_card == 1 || R.spoon_card >= LT_RED); CHECK(R.spoon_first == (R.spoon_card == 1 && !had)); }
}

/* The tent's stove fries what is in the pack, never soup, and only while it burns; without a hole A still drills one. */
static void tent_stove_fries(void)
{
    winter();
    S.under = 0; S.tent = 1; S.tent_heat = 60; S.stove = 0; S.water = WATER_FULL;
    memset(S.holes, 0, sizeof S.holes); S.nholes = 1; S.holes[0].x = TENT_X;
    memset(S.pack, 0, sizeof S.pack); S.npack = 2; S.pack[0].k = S.pack[1].k = IT_PR;
    set_px(TENT_X - 20); frames(2);
    press(BTN_A);
    CHECK(R.act == ACT_COOK && S.nholes == 1);
    for (int i = 0; i < 3000 && R.act; i++) frames(1);
    CHECK(!R.act && raw_count() == 0 && S.npack == 2 && S.cook_xp > 0 && S.water == WATER_FULL);

    S.pack[0].k = IT_PR; S.tent_heat = 0;            /* a cold stove cooks nothing */
    press(BTN_A);
    CHECK(!R.act && raw_count() == 1);

    S.tent_heat = 60; S.nholes = 0; set_px(TENT_X + 20); frames(2);
    press(BTN_A);
    CHECK(R.act == ACT_DRILL && S.nholes == 1 && S.holes[0].x == TENT_X);
}

/* The axes: each from its Woodcutting level on, for its wood and bones, the last for silver too. */
static void axes_one_by_one(void)
{
    winter();
    S.rooms = 1; S.box[TR_SPRUCE] = S.box[TR_PINE] = S.box[TR_BIRCH] = S.box_maple = 60; S.bones = 1000; S.silver = 0; S.bars = 20; S.craft_xp = 1000000;
    CHECK(S.axe == 0 && tier_max(UP_AXE) == NAXE && swing_pct() == 100);
    for (int t = 1; t <= NAXE; t++) {
        const Recipe *q = recipe(UP_AXE);
        int l = axe_lv(t), bones = S.bones, logs = box_total(), bars = S.bars, iron = iron_cost(UP_AXE), xp = LVL_XP * (q->lv - 1) * (q->lv - 1);
        CHECK(l > (t > 1 ? axe_lv(t - 1) : 1) && l <= TUN.max_lvl);
        S.wc_xp = LVL_XP * (l - 1) * (l - 1) - 1;
        CHECK(!can_craft(UP_AXE, 0));
        S.wc_xp++;
        if (t == NAXE) { CHECK(!can_craft(UP_AXE, 0)); S.silver = (uint8_t)TUN.silver_per_axe; }
        CHECK((iron > 0) == (t < NAXE));
        if (q->lv > 1) { S.smith_xp = xp - 1; CHECK(!can_craft(UP_AXE, 0)); }
        S.smith_xp = xp; CHECK(can_craft(UP_AXE, 0));      /* Smithing, not Crafting */
        if (iron) { S.bars = (uint16_t)(iron - 1); CHECK(!can_craft(UP_AXE, 0)); S.bars = (uint16_t)bars; }
        S.bones = (uint16_t)(q->bones - 1); CHECK(!can_craft(UP_AXE, 0)); S.bones = (uint16_t)bones;
        craft_finish(UP_AXE);
        CHECK(S.bars == bars - iron && S.smith_xp == xp + q->xp && S.craft_xp == 1000000);
        CHECK(S.axe == t && S.bones == bones - q->bones && box_total() == logs - q->spruce - q->pine - q->birch - q->maple);
        CHECK(swing_pct() == 100 + t * TUN.axe_fast_pct);
    }
    CHECK(S.silver == 0 && !can_craft(UP_AXE, 0));
}
/* A log may come with another one, which counts as much: about axe_log_pct a tier, never past the sled's room, and never without an axe. */
static void axes_give_more_logs(void)
{
    for (int axe = 0; axe <= NAXE; axe += NAXE) {
        int cuts = 0, logs = 0;
        winter();
        S.axe = (uint8_t)axe; S.under = 0;
        for (int i = 0; i < 4000; i++) {
            Tree *tr = tree(17);
            tr->left = 3; R.chop = 17; R.need = 1; R.swings = 0; R.chop_start = R.now - (uint32_t)SWING_MS - 1;
            S.nsled = i & 1 ? 0 : (uint8_t)(sled_cap() - 1);
            int n = S.nsled, xp = S.wc_xp;
            swing_update();
            CHECK(S.nsled > n && S.nsled <= sled_cap() && tr->left == 2);
            CHECK(S.wc_xp - xp == (S.nsled - n) * TREE[tr->kind].xp);
            if (i & 1) { cuts++; logs += S.nsled - n; }
        }
        int pct = 100 * (logs - cuts) / cuts;
        CHECK(iabs(pct - axe * TUN.axe_log_pct) <= 4);
        if (!axe) CHECK(logs == cuts);
    }
}
/* Burning: less and less, and nothing from burn_zero_lv on. */
static void good_cooks_burn_nothing(void)
{
    winter();
    int was = 100;
    for (int l = 1; l <= TUN.max_lvl; l++) {
        S.cook_xp = LVL_XP * (l - 1) * (l - 1);
        int p = burn_pct();
        CHECK(p <= was && (p == 0) == (l >= TUN.burn_zero_lv));
        was = p;
    }
}

/* The neighbour asks only for what you can catch, never the same kind twice running, and pays for it. */
static void tasks_suit_you(void)
{
    winter();
    int seen[NFISH] = {0}, big = 0;
    for (int l = 1; l <= TUN.max_lvl; l++) for (int lamp = 0; lamp < 2; lamp++) {
        S.fish_xp = LVL_XP * (l - 1) * (l - 1); S.were = lamp ? 2 : 0;
        for (int i = 0; i < 300; i++) {
            int was = S.task, lo, hi;
            S.t_ofs = i * 60; S.task_run = 0;
            task_new();
            const TaskKind *k = task_kind(S.task);
            CHECK(S.task && S.task != was && k->fish == S.task && l >= task_lv(k) && S.task_left == S.task_n);
            CHECK(S.task_n >= 1 && S.task_n <= k->n1 && S.task_n <= pack_size() && task_pay() > 0);
            if (S.task == F_EEL || S.task == F_ASP) CHECK(lamp && l >= TUN.black_lv);
            if (S.task == F_TROUT || S.task == F_GRAYLING) CHECK(l >= TUN.trout_lv);
            if (S.task == F_SALMON) CHECK(l >= TUN.salmon_lv && (salmon_hour(wx_now()) || salmon_hour(wx_now() + 1) || salmon_hour(wx_now() + 2)));
            CHECK(S.task != F_WELS);
            fish_cm_range(S.task, &lo, &hi);
            if (S.task_cm) { big++; CHECK(S.task_n == 1 && S.task_cm > lo && S.task_cm < hi); }
            seen[S.task]++;
        }
    }
    for (int i = 0; i < NTASKS; i++) CHECK(seen[TASK[i].fish] > 0);
    CHECK(big > 0);
}
static void at_neighbour(void)
{
    winter();
    S.under = 0; S.nholes = 0; S.npack = 0; set_px(NEIGH_X); frames(2);
}
static void raw_fish(int f, int cm) { S.pack[S.npack++] = (Item){.k = RAW_OF[f], .cm = (uint8_t)cm, .g = {100, 1}}; }
/* A at his place opens the tasks; he takes the raw fish he wants, no more, a few at a time, and pays for the last one. */
static void task_is_paid(void)
{
    at_neighbour();
    CHECK(!S.task);
    press(BTN_A); CHECK(R.shop_open == 1 && S.task && !R.shop_sel);
    int xp = S.fish_xp;
    S.task = F_RUFF; S.task_cm = 0; S.task_n = S.task_left = 3; S.task_run = 0;
    raw_fish(F_PERCH, 20); S.pack[S.npack++] = (Item){.k = IT_UC, .cm = 12};      /* another kind, and a fried one */
    press(BTN_A); CHECK(S.npack == 2 && S.task_left == 3 && !S.points);
    raw_fish(F_RUFF, 12);
    press(BTN_A); CHECK(S.npack == 2 && S.task_left == 2 && !S.points && S.task == F_RUFF);
    raw_fish(F_RUFF, 17); raw_fish(F_RUFF, 10); raw_fish(F_RUFF, 11);
    int pay = task_pay();
    press(BTN_A); CHECK(S.npack == 3 && S.pack[2].cm == 17 && S.points == pay && S.task != F_RUFF && S.task_run == 1);   /* he takes the small ones */
    S.npack = 0; S.task = F_PERCH; S.task_n = S.task_left = 1; S.task_cm = 29;     /* a big one */
    raw_fish(F_PERCH, 28); press(BTN_A); CHECK(S.npack == 1 && S.task_left == 1);
    raw_fish(F_PERCH, 29); press(BTN_A); CHECK(S.npack == 1 && S.pack[0].cm == 28 && S.points > pay);
    int sum = 0, best = 0;
    for (int i = 0; i < TUN.task_bonus_every; i++) {      /* one in so many pays more */
        S.task = F_ROACH; S.task_n = S.task_left = 4; S.task_cm = 0; S.npack = 0;
        for (int k = 0; k < 4; k++) raw_fish(F_ROACH, 20);
        int p = S.points; press(BTN_A); p = S.points - p; sum += p; best = imax(best, p);
    }
    CHECK(sum == best + best / TUN.task_bonus_x * (TUN.task_bonus_every - 1));
    CHECK(S.fish_xp == xp);                               /* points only: tasks give no XP */
    press(BTN_B); CHECK(!R.shop_open);
}
/* A catch he wants says how far you are. */
static void catch_tells_the_task(void)
{
    winter();
    S.task = F_BREAM; S.task_n = 3; S.task_left = 2; S.npack = 0; R.leg = 0;
    R.flop_kind = F_BREAM; R.fish_cm = 40; R.fish_g = 900; land_finish();
    CHECK(strstr(R.msg, " TASK 2/3"));
    R.flop_kind = F_PERCH; land_finish(); CHECK(!strstr(R.msg, "TASK"));
}
/* What the points buy: once each, silver only after the wolf, one swap a day for nothing. */
static void points_buy(void)
{
    at_neighbour(); press(BTN_A);
    for (int u = 0; u <= SR_LINE; u++) for (int step = 0; step < (u == SR_LINE ? LINE_MAX : 1); step++) {
        int p = shop_price(u);
        CHECK(p > 0);
        S.points = (uint16_t)(p - 1); shop_buy(u); CHECK(S.points == p - 1);
        S.points = (uint16_t)p; shop_buy(u); CHECK(S.points == 0);
    }
    CHECK((S.lures & 15) == 15 && S.line == LINE_MAX);
    S.points = 1000;
    for (int u = 0; u <= SR_LINE; u++) shop_buy(u);
    CHECK(S.points == 1000 && S.line == LINE_MAX);
    S.bed_fur = 0; shop_buy(SR_SILVER); CHECK(!S.silver && S.points == 1000);
    S.bed_fur = 1; shop_buy(SR_SILVER); CHECK(S.silver == 1 && S.points == 1000 - TUN.silver_pts);
    int was = S.task, p = S.points;
    shop_buy(SR_SWAP); CHECK(S.task != was && S.points == p);
    was = S.task; shop_buy(SR_SWAP); CHECK(S.task != was && S.points == p - TUN.task_swap_pts);
    minutes(DAY); CHECK(shop_price(SR_SWAP) == 0);
    int row = 0;                                          /* and with the buttons: down to the last row and round */
    for (int i = 0; i <= NSROWS; i++) { R.shop_open = 1; row = R.shop_sel; press(BTN_DOWN); CHECK(R.shop_sel == (row + 1) % (NSROWS + 1)); }
}
/* The strong line: the same pull fills the meter slower. */
static void strong_line_holds(void)
{
    int pull[2];
    for (int k = 0; k < 2; k++) {
        winter(); kirp_at(OFS + 950, DEP_BOT, 100000);
        S.line = k ? LINE_MAX : 0; R.jig_fish = F_PIKE; R.jig_leg = 0;
        R.jig_end = R.now; frames(1); m_btn = BTN_UP; frames(2);
        R.fight = 60; R.run_dir = 0; R.fight_ms = 100000; R.pull = 0; frames(20); pull[k] = R.pull; m_btn = 0;
    }
    CHECK(pull[0] > 0 && pull[1] > 0 && iabs(pull[1] * 100 / pull[0] - (100 - LINE_MAX * TUN.line_pull_pct)) <= 2);
}
/* A held works as fast as A tapped, for the kirp and the axe, scares the whitefish the same, and starts nothing else. */
static void held_is_tapped(void)
{
    int left[3];
    for (int k = 0; k < 3; k++) {                         /* nothing, tapped, held */
        winter(); kirp_at(OFS + 950, DEP_TOP, 0); R.jig_leg = 0;
        uint32_t end = R.jig_end; int t0 = (int)m_ms;
        for (int i = 0; i < 300; i++) { m_btn = k == 2 || (k == 1 && i % 12 < 4) ? BTN_A : 0; frames(1); }
        left[k] = (int)(end - R.jig_end); CHECK(R.jig_x && (int)m_ms - t0 == 300 * 16); m_btn = 0;
    }
    CHECK(left[0] == 0 && left[1] > 1000 && iabs(left[2] - left[1]) < left[1] / 5);
    int calm = 0;
    for (int i = 0; i < 400 && !calm; i++) {
        winter(); S.misses = (uint16_t)i; kirp_at(OFS + 950, DEP_MID, 100000);
        if (R.jig_fish != F_WHITEFISH || R.jig_leg) continue;
        calm = 1;
        m_btn = BTN_A; frames(4); m_btn = 0; frames(2); CHECK(R.jig_tapped);
    }
    CHECK(calm);
    int ms[2];
    for (int k = 0; k < 2; k++) {                         /* one log with the axe */
        winter(); S.under = 0; S.nsled = 0; set_px(chop_spot(17)); frames(2);
        tree(17)->left = 3; tree(17)->nest = 0; chop_start(17);
        uint32_t t = m_ms;
        for (int i = 0; i < 4000 && !S.nsled; i++) { m_btn = k ? BTN_A : 0; frames(1); }
        ms[k] = (int)(m_ms - t); m_btn = 0; CHECK(S.nsled > 0);
    }
    CHECK(ms[1] < ms[0] * 3 / 4);
    winter(); kirp_at(OFS + 950, DEP_TOP, 0); m_btn = BTN_A; frames(60);
    R.jig_x = 0; S.npack = pack_size(); int holes = S.nholes, water = S.sled_water;
    frames(60); CHECK(!R.act && !R.jig_x && S.nholes == holes && S.sled_water == water); m_btn = 0;
}

/* Bone meal: 20 bones a bag at the bench. In the compost pile: more potatoes, sooner, and fat worms; in the worm bed only the worms. */
static void bone_meal_feeds(void)
{
    winter();
    S.rooms = 1; S.under = 1; int bones = recipe(UP_MEAL)->bones;
    S.bones = (uint16_t)(bones - 1); CHECK(!can_craft(UP_MEAL, 0));
    S.bones = (uint16_t)(bones + 7); craft_finish(UP_MEAL); CHECK(S.bonemeal == 1 && S.bones == 7);
    S.under = 0; set_px(COMPOST_X); S.heap = 0; frames(2);
    int bags = S.bonemeal;
    press(BTN_A); frames(60); CHECK(S.bonemeal == bags - 1 && S.bones == 7 && S.heap == TUN.meal_worms && S.heap_fat == S.heap && !worms_left());
    press(BTN_A); frames(60); CHECK(S.bones == 7 && S.heap == TUN.meal_worms);          /* A again while it works takes nothing */
    S.food = FOOD_MAX; minutes(TUN.worm_back_min + 1);
    for (int i = 0; i < NPLOTS; i++) { S.plots[i].fed = 0; S.plots[i].planted = S.t; }
    S.worms = 3; S.fat = 0;
    set_px(COMPOST_X); press(BTN_A); frames(400);
    CHECK(S.worms == 3 + TUN.meal_worms && S.fat == TUN.meal_worms && compost_empty() && !S.heap_fat);
    for (int i = 0; i < NPLOTS; i++) CHECK(S.plots[i].fed == 2 && plot_stage(i) < 4);
    spread_dig(0); CHECK(S.plots[NPLOTS - 1].fed == 2);                                /* plain compost on top doesn't make it worse */
    S.food = FOOD_MAX; minutes(TUN.potato_fed_min);
    for (int i = 0; i < NPLOTS; i++) CHECK(plot_stage(i) == 4);
    int spuds = S.potatoes; plot_act(0); CHECK(S.potatoes == spuds + TUN.potato_meal_yield && !S.plots[0].fed);
    S.plots[0].planted = S.t - TUN.potato_fed_min; CHECK(plot_stage(0) < 4);            /* a plain one takes its time */
    CHECK(TUN.potato_fed_min == TUN.iron_back_min);                                     /* with plain compost too it is ripe as fast as bog iron is back, with fewer in it */
    S.plots[0].fed = 1; CHECK(plot_stage(0) == 4); spuds = S.potatoes; plot_act(0); CHECK(S.potatoes == spuds + TUN.potato_fed_yield && TUN.potato_fed_yield > TUN.potato_yield);

    winter();
    S.altar = S.sroom = S.wroom = 1; S.under = 2; set_px(WBED_X + 40); S.bones = 5; S.bonemeal = 1;
    press(BTN_A); frames(60); CHECK(!S.bonemeal && S.bones == 5 && S.wgrow == TUN.meal_worms && S.bed_fat == TUN.meal_worms);
    press(BTN_A); frames(60); CHECK(!S.bones && S.wgrow + S.wbed == TUN.meal_worms + TUN.wroom_worms && S.bed_fat == TUN.meal_worms);
    while (S.wgrow && S.hp > 0) { S.food = FOOD_MAX; minutes(1); }
    press(BTN_A); frames(60); CHECK(S.worms == TUN.meal_worms + TUN.wroom_worms && S.fat == TUN.meal_worms && !S.bed_fat);
}
/* Fat worms: first on the hook, one for a fish, the bites come as with a plain one, the fish are bigger. */
static void fat_worms_big_fish(void)
{
    winter(); kirp_at(OFS + 950, DEP_TOP, 5000); S.worms = 4; S.fat = 2; jig_go(0);
    CHECK(R.jig_worm == 2); int fat_ms = (int)(R.jig_end - R.jig_start);
    S.fat = 0; jig_go(0); CHECK(R.jig_worm == 1 && (int)(R.jig_end - R.jig_start) == fat_ms);
    S.fat = 2; jig_go(0); R.jig_leg = 0; R.jig_bottle = 0; R.jig_fish = F_PERCH;
    jig_take(0, 1); CHECK(S.worms == 3 && S.fat == 1);
    frames(200); R.jig_x = 0; set_px(S.holes[0].x); S.holes[0].fish = F_NONE; S.holes[0].flag = 0;
    jig_go(0); R.jig_leg = 0; jig_take(0, -1); CHECK(S.worms == 2 && !S.fat && R.jig_worm == 1);
    long cm[3] = {0}; int lo, hi, big[3] = {0};
    fish_cm_range(F_PERCH, &lo, &hi);
    for (int k = 0; k < 3; k++) for (int i = 0; i < 4000; i++) {
        R.jig_x = OFS + 950; R.jig_worm = (uint8_t)k; roll_size(F_PERCH, OFS + 950, 1);
        cm[k] += R.fish_cm; big[k] += R.fish_cm > hi;
    }
    CHECK(iabs((int)(cm[0] - cm[1])) < cm[0] / 50 && cm[2] > cm[1] * 105 / 100 && big[2] > big[1] * 3 / 2);
    R.jig_x = 0; R.land_jig = 0; long und = 0;                    /* a fish off a line knows nothing of it */
    for (int i = 0; i < 4000; i++) { roll_size(F_PERCH, OFS + 950, 1); und += R.fish_cm; }
    CHECK(iabs((int)(und - cm[1])) < cm[1] / 50);
    S.worms = 1; S.fat = 1; R.jig_worm = 2; worm_used(); CHECK(!S.worms && !S.fat);
}

/* A pulls as UP does (Dec 26): pressed when the fish bites or a moment before, and held. Held since long before, to jig fast, it hooks nothing. */
static void a_pulls_too(void)
{
    winter();
    kirp_at(OFS + 950, DEP_MID, 400); R.jig_leg = 0; R.jig_fish = F_ZANDER; R.jig_end = R.now + (uint32_t)TUN.strike_ms; frames(2); R.jig_bottle = 0;
    CHECK(R.jig_bite == 1); m_btn = BTN_A; frames(1); CHECK(R.jig_bite == 2); R.run_dir = 0; R.fight_ms = 2000;
    ms_go(500); CHECK(R.reel > 400); m_btn = 0; frames(1); int up = R.reel; ms_go(300); CHECK(R.reel < up && R.jig_bite == 2);
    for (int i = 0, on = 1; i < 2500 && !R.act && R.jig_x && R.jig_bite; i++) {
        if (R.pull > FULL_PULL * 2 / 3) on = 0; else if (R.pull < FULL_PULL / 3) on = 1;
        m_btn = on ? BTN_A : 0; frames(1);
    }
    CHECK(R.act == ACT_LAND && S.holes[0].fish == F_ZANDER && R.strike);
    m_btn = BTN_A; frames(1); m_btn = 0;
    for (int k = 0; k < 2; k++) {                     /* a moment too soon: no tap, so the whitefish stays, and still held it is hooked */
        winter(); kirp_at(OFS + 950, DEP_MID, 400); R.jig_leg = 0; R.jig_fish = F_WHITEFISH; R.jig_tapped = 0;
        R.jig_end = R.now + (uint32_t)TUN.strike_ms + 1000;
        m_btn = BTN_A; ms_go(600); CHECK(!R.jig_bite && R.jig_fish == F_WHITEFISH && !R.jig_tapped && !working_fast());
        if (k) m_btn = 0;
        ms_go(500); CHECK(R.jig_bite == (k ? 1 : 2)); m_btn = 0; frames(1);
    }
    winter(); kirp_at(OFS + 950, DEP_BOT, 400); R.jig_leg = 0;      /* held to jig fast: press it again */
    m_btn = BTN_A; ms_go(600); CHECK(working_fast()); R.jig_leg = 0; R.jig_fish = F_ZANDER; R.jig_end = R.now + (uint32_t)TUN.strike_ms + 200;
    ms_go(400); R.jig_bottle = 0; CHECK(R.jig_bite == 1 && !strcmp(hint(), "PRESS A AGAIN"));
    m_btn = 0; frames(1); m_btn = BTN_A; frames(1); CHECK(R.jig_bite == 2);
    R.boost_ms = 0; R.pull = FULL_PULL; frames(1); m_btn = 0; frames(1); CHECK(!R.jig_bite && R.jig_x && !R.jig_tapped);      /* torn loose: a press too late is no tap */
    m_btn = BTN_A; ms_go(600); CHECK(!R.jig_tapped && !working_fast()); m_btn = 0; frames(1);
}
/* The tips and the bottles' messages are one set: each bottle has the next one, the radio has them all, and every one fits its box. */
static void one_set_of_tips(void)
{
    winter();
    uint8_t seen[NPOST] = {0}, heard[NPOST] = {0};
    S.tmap = 1;
    for (int i = 0; i < NPOST; i++) { bottle_finish(); CHECK(R.nest_pop == NP_NOTE && !seen[R.note]); seen[R.note] = 1; CHECK(note_ms() >= TUN.note_pop_ms); }
    CHECK(S.notes == 0); R.nest_pop = 0; S.tmap = 0;
    for (S.lang = 0; S.lang < 2; S.lang++) {
        for (int i = 0; i < NPOST; i++) CHECK(draw_wrapped(0, 0, 30, 99, tr(post(i)), -1) <= 7 && draw_wrapped(0, 0, 36, 99, tr(post(i)), -1) <= 4);
        int kind, n = 1;
        for (int k = 0; k < n; k++) {
            char buf[200]; SB b = sb(buf, sizeof buf); n = news_text(&b, k, &kind);
            for (int i = 0; i < NPOST; i++) if (str_eq(buf, tr(post(i)))) { heard[i] |= (uint8_t)(1 << S.lang); CHECK(kind == (post_note(i) ? NK_NOTE : NK_TIP)); }
        }
    }
    S.lang = 0;
    for (int i = 0; i < NPOST; i++) CHECK(heard[i] == 3);
    int first = 0, tunes = 0, kind;                                /* the radio's texts and its music go in random order */
    char was[200] = "", buf[200];
    for (int i = 0; i < 20; i++) { R.news_seed = rnd(); SB b = sb(buf, sizeof buf); news_text(&b, 0, &kind); first += !str_eq(buf, was); memcpy(was, buf, sizeof was); }
    CHECK(first > 10);
    R.radio_open = 1; music_update();
    for (int i = 0; i < 60; i++) {
        int t = R.mus_tune; tunes |= 1 << t;
        R.mus_i = TUNES[t].len; R.bas_i = TUNES[t].blen; music_update(); CHECK(R.mus_tune != t && R.mus_tune < NTUNES);
    }
    CHECK(tunes == (1 << NTUNES) - 1); R.radio_open = 0; music_update();
}
/* The bucket: the last one is of maple and bones, and holds three of the first. */
static void bucket_in_three_steps(void)
{
    winter(); S.craft_xp = 1000000;
    for (int t = 0; t < tier_max(UP_BUCKET); t++) {
        S.box[TR_SPRUCE] = S.box[TR_PINE] = S.box_maple = 9; S.bones = 99;
        craft_finish(UP_BUCKET); CHECK(S.bucket == t + 1 && water_cap() == WATER_FULL * (t + 1));
    }
    CHECK(S.bucket == 3 && S.box_maple == 5 && S.bones == 69 && !can_craft(UP_BUCKET, 0));
    S.water = 0; S.sled_water = (uint8_t)water_cap(); unload_sled(); CHECK(S.water == 12 && !S.sled_water);
}
/* The pack grows in five steps, and holds and shows as many. */
static void pack_in_five_steps(void)
{
    winter(); S.craft_xp = 1000000;
    for (int t = 0; t < NPACK; t++) {
        S.box[TR_BIRCH] = 20; S.box_maple = 20; S.bones = 200; S.cord = 5; S.silver = 9;
        int cord = cord_cost(UP_PACK), sil = silver_cost(UP_PACK);
        CHECK((cord > 0) == (t == 2 || t == 3) && (sil > 0) == (t == 4) && can_craft(UP_PACK, 0));
        craft_finish(UP_PACK); CHECK(S.pack_tier == t + 1 && pack_size() == OLD_PACK + 3 * (t + 1) && S.cord == 5 - cord && S.silver == 9 - sil);
    }
    CHECK(!can_craft(UP_PACK, 0) && pack_size() == MAX_PACK);
    S.npack = 0; for (int i = 0; i < 40; i++) add_item(IT_PC);
    CHECK(S.npack == MAX_PACK);
    press(BTN_TIME); press(BTN_A); for (int i = 0; i < 20; i++) press(BTN_DOWN);
    CHECK(R.pack_sel == MAX_PACK - 3); press(BTN_B); press(BTN_B);
}
/* He holds the catch up for 5 s, a usual one for less: A or nothing keeps it, B lets it go. The catch and its XP count either way, a salmon takes its roe along. */
static void keep_or_let_go(void)
{
    for (int k = 0; k < 3; k++) {
        winter(); kirp_at(RIVER_X + 130, DEP_BOT, 1000000); R.jig_leg = R.jig_bottle = 0; R.jig_fish = F_SALMON; S.roe = 1;
        jig_take(0, 1); CHECK(R.act == ACT_LAND);
        for (int i = 0; i < 1000 && R.phase < 2; i++) frames(1);
        CHECK(keep_ask() && !strcmp(hint(), "A:KEEP FISHING B:RELEASE") && S.npack == 1 && S.roe > 1 && S.caught_salmon == 1);
        int xp = S.fish_xp; uint32_t t0 = R.phase_start;
        if (k) press(k == 1 ? BTN_A : BTN_B);
        CHECK(!k || !keep_ask());
        for (int i = 0; i < 1000 && R.act; i++) frames(1);
        int ms = (int)(R.now - t0);
        CHECK(R.jig_x && S.fish_xp == xp && S.caught_salmon == 1 && S.npack == (k < 2) && (S.roe > 1) == (k < 2));
        if (k < 2) CHECK(iabs(ms - (k ? KEEP_MIN_MS : hold_ms())) < 40);
    }
    for (int k = -1; k < 3; k++) { R.catch_size = (int8_t)(k < 2 ? k : 0); R.catch_rec = k == 2; CHECK(hold_ms() == (k ? TUN.keep_ms : TUN.keep_mid_ms)); }
    CHECK(TUN.keep_mid_ms < TUN.keep_ms);
    int lo, hi; fish_cm_range(F_PERCH, &lo, &hi);                /* the card tells the size, and an undersized one let go is respected, also next winter */
    CHECK(size_class(F_PERCH, lo) == -1 && !size_class(F_PERCH, (lo + hi) / 2) && !size_class(F_PERCH, hi) && size_class(F_PERCH, hi + 1) == 1);
    winter(); kirp_at(OFS + 950, DEP_TOP, 400); R.jig_leg = R.jig_bottle = 0; R.jig_fish = F_PERCH; fight_start();      /* an oversized one takes longer to bring up */
    R.fish_cm = hi; int usual = reel_all(R.jig_x); R.fish_cm = hi + 1; CHECK(iabs(reel_all(R.jig_x) - usual * (100 + TUN.fight_over_pct) / 100) <= 1);
    R.jig_leg = 1; CHECK(reel_all(R.jig_x) == usual);
    winter(); int had = S.respect;
    for (int k = 0; k < 4; k++) {
        kirp_at(OFS + 950, DEP_TOP, 400); R.jig_leg = R.jig_bottle = 0; R.jig_fish = F_PERCH;
        jig_take(0, 1); R.fish_cm = k & 1 ? hi : lo;
        for (int i = 0; i < 1000 && R.phase < 2; i++) frames(1);
        CHECK(R.catch_size == (k & 1 ? 0 : -1)); press(k < 2 ? BTN_B : BTN_A);
        CHECK(S.respect == had + 1);
        if (!k) CHECK(m_respect == S.respect);      /* sent to the hiscores */
        for (int i = 0; i < 1000 && R.act; i++) frames(1);
    }
    new_winter(m_clock); CHECK(S.respect == had + 1);
    S.respect = (uint16_t)(TUN.respect_every - 2); S.thanks = 0;      /* nature thanks for every third with bigger fish, the next five */
    for (int k = 0; k < 3; k++) {
        kirp_at(OFS + 950, DEP_TOP, 400); R.jig_leg = R.jig_bottle = 0; R.jig_fish = F_PERCH;
        jig_take(0, 1); R.fish_cm = lo;
        for (int i = 0; i < 1000 && R.phase < 2; i++) frames(1);
        press(BTN_B); CHECK(S.thanks == (k ? TUN.thanks_fish + 1 - k : 0) && (k != 1 || strstr(R.banner, "MOTHER NATURE")));
        for (int i = 0; i < 1000 && R.act; i++) frames(1);
    }
    int small = 0, large = 0;                                    /* sizes differ more than the usual range, for every kind */
    S.thanks = 0;
    for (int f = F_PERCH; f < NFISH; f++) for (int i = 0; i < 2000; i++) {
        int a, b; fish_cm_range(f, &a, &b); roll_size(f, OFS + 950, i & 1);
        CHECK(R.fish_cm >= a * (100 - TUN.small_by_pct) / 100 && R.fish_cm <= b * 147 / 100 && R.fish_g > 0);
        small += R.fish_cm < a; large += R.fish_cm > b;
    }
    CHECK(small > 2000 && small < 5000 && large > 1200 && large < 3600);
    long sum[2] = {0};
    for (int i = 0; i < 8000; i++) { S.thanks = i & 1; roll_size(F_PERCH, OFS + 950, 1); sum[i & 1] += R.fish_cm; }
    CHECK(sum[1] > sum[0] * 103 / 100); S.thanks = 0;
    winter(); kirp_at(OFS + 950, DEP_TOP, 400); R.jig_leg = 1; R.jig_fish = F_PERCH; jig_take(0, 1);      /* a legendary one is not asked about */
    for (int i = 0; i < 1000 && R.act; i++) { frames(1); CHECK(!keep_ask()); }
}

/* A on the X is one dig, played once to its end, and there is the chest. */
static void chest_in_one_dig(void)
{
    winter(); S.tmap = 1; set_px(TMAP[0].x); m_btn = BTN_A; frames(1); m_btn = 0;
    CHECK(R.act == ACT_TREASURE && R.act_anim == &SPR_a_dig);
    uint32_t t = R.now, from = R.phase_start, ms = SPR_a_dig.frames * SPR_a_dig.ms;
    for (int i = 0; i < 1000 && R.act; i++) { CHECK(R.phase_start == from); frames(1); }
    CHECK(!S.tmap && R.chest_t && S.hatchet && R.now - t >= ms - 32 && R.now - t < ms * 3 / 2);
}
/* B stops what he does: nothing is used up and nothing comes of it. */
static void b_stops(void)
{
    static const uint8_t ACT[] = {ACT_FIBRE, ACT_LIFT, ACT_CRAFT, ACT_SMOKE, ACT_HANG, ACT_WATER, ACT_MINE, ACT_TREASURE, ACT_FEED, ACT_BAIT, ACT_IRON};
    winter(); S.fibres = 0; S.sled_water = 0; S.worms = 3; S.npack = 1; S.pack[0] = (Item){.k = IT_PR, .cm = 15};
    for (int i = 0; i < (int)sizeof ACT; i++) {
        Save was = S;
        R.act_flag = UP_ROD; start_act(ACT[i], &SPR_a_chop, 3000); frames(5);
        CHECK(R.act == ACT[i] && strstr(hint(), "B:STOP"));
        press(BTN_B); CHECK(!R.act && !R.info && !strcmp(R.msg, "STOPPED"));
        CHECK(S.fibres == was.fibres && S.sled_water == was.sled_water && S.worms == was.worms && S.npack == was.npack && S.ore == was.ore);
    }
    winter(); set_px(OFS + 950); S.nholes = 0; press(BTN_A); CHECK(R.act == ACT_DRILL && S.nholes == 1);      /* a hole half drilled is none */
    press(BTN_B); CHECK(!R.act && !S.nholes);
    for (int k = 0; k < 2; k++) {                                /* B while a fish is landed: it is caught, but no new jig follows. B at the question lets it go, B again stops */
        winter(); kirp_at(OFS + 950, DEP_TOP, 400); R.jig_leg = R.jig_bottle = 0; R.jig_fish = F_PERCH; jig_take(0, 1);
        if (k) { for (int i = 0; i < 1000 && R.phase < 2; i++) frames(1); press(BTN_B); CHECK(R.phase >= 3); }
        CHECK(!strcmp(hint(), "B:STOP")); press(BTN_B); CHECK(R.act == ACT_LAND && R.jig_quit);
        for (int i = 0; i < 1000 && R.act; i++) frames(1);
        CHECK(!R.act && !R.jig_x && S.npack == !k && !S.holes[0].fish);
    }
    winter(); S.under = 1; set_px(OFS + 440); press(BTN_RIGHT); press(BTN_RIGHT); CHECK(R.auto_dir == 1);      /* walking on by himself: B stops, no room info */
    press(BTN_B); CHECK(!R.auto_dir && !R.info); int x = S.px; frames(30); CHECK(S.px == x);
    press(BTN_B); CHECK(R.info);
}
/* The reel's pitch and pace tell how full the pull meter is; really close to the ice it clicks at its fastest. */
static void reel_tells_the_pull(void)
{
    winter(); kirp_at(RIVER_X + 130, DEP_BOT, 1000000); R.jig_leg = R.jig_bottle = 0; R.jig_fish = F_SALMON; fight_start();
    int all = reel_all(R.jig_x), was = 0;
    for (int p = 0; p <= 100; p += 5) {
        int first = 0, gap = 0;
        for (int near = 0; near <= 10; near++) {
            R.pull = FULL_PULL / 100 * p; R.reel = imin(all, all * near / 10 + 1); R.sfx_n = R.sfx_i = 0; R.sfx_next = R.now; R.reel_odd = 1; R.reel_snd = R.now;   /* reel_odd: a click, not the creak */
            int ms = 0; m_tone = 0;
            while (!m_tone && ms < 1000) { R.now++; ms++; reel_click(); }
            if (!near) { first = m_tone; gap = ms; }
            CHECK(m_tone == first && ms == (near < 8 ? gap : 70));
        }
        CHECK(first > was && gap == 170 - p); was = first;
    }
}
/* A fish he eats by himself at home fills less than one eaten by hand, from the cellar and the pack alike, and FOOD STOCK knows it. */
static void home_meals_fill_less(void)
{
    int by_hand = 0;
    for (int k = 0; k < 3; k++) {
        winter(); S.under = 1; set_px(OFS + 440); S.stove = 600; S.food = 0; S.npack = S.ncellar = 0;
        Item it = {.k = IT_KC, .cm = 60};
        if (k == 2) cellar_add(&it, 0); else S.pack[S.npack++] = it;
        if (!k) { eat_item(0); by_hand = S.food; CHECK(by_hand > 0); continue; }
        SimOut o = {0}; int stock = food_idle_min(); home_upkeep(&o);
        CHECK(o.ate == 1 && !S.npack && !S.ncellar && iabs(S.food - by_hand / 100 * TUN.home_eat_pct) <= 100 && S.food < by_hand);
        CHECK(stock > 0 && iabs(stock - food_idle_min()) <= 1);
    }
}
/* Small fish dry over the stove, big ones are smoked, and one of unknown weight goes by its kind. */
static void put_raw(int f, int g) { memset(&S.pack[S.npack], 0, sizeof *S.pack); S.pack[S.npack].k = (uint8_t)RAW_OF[f]; S.pack[S.npack].g[0] = (uint8_t)g; S.pack[S.npack++].g[1] = (uint8_t)(g >> 8); }
static void small_dry_big_smoke(void)
{
    winter();
    S.npack = 0; S.ndry = S.nsmoke = 0; S.stove = STOVE_MAX; S.box[TR_SPRUCE] = 5;
    put_raw(F_PIKE, 3000);
    CHECK(!dry_can_hang() && smoke_can_hang());
    dry_up(); CHECK(!R.act && S.npack == 1);
    put_raw(F_PERCH, 150); put_raw(F_ROACH, 80); put_raw(F_BREAM, TUN.dry_max_g + 1);
    dry_up(); CHECK(R.act == ACT_HANG); ms_go(3000);
    CHECK(S.ndry == 1 && item_fish(S.dry[0].k) == F_PERCH && S.npack == 3);
    dry_up(); ms_go(3000); CHECK(S.ndry == 2 && !dry_can_hang());
    smoke_a(); CHECK(R.act == ACT_SMOKE); ms_go(3000);
    CHECK(S.nsmoke == 1 && item_fish(S.smoke[0].k) == F_PIKE && S.npack == 1);
    S.npack = 0; put_raw(F_ROACH, 0); CHECK(raw_for(RAW_DRY) == 0 && raw_for(RAW_SMOKE) < 0);
    smoke_a(); CHECK(!R.act && S.nsmoke == 1);
    S.npack = 0; put_raw(F_PIKE, 0); CHECK(raw_for(RAW_DRY) < 0 && raw_for(RAW_SMOKE) == 0);
}
/* The sleeping room is there from the start, the changing room is upstairs (Silver, Dec 27). */
static void bed_and_clothes(void)
{
    winter();
    S.altar = S.aqua = 0; S.under = 1; set_px(HATCH_X); CHECK(S.low == 1);
    int logs = box_total();
    press(BTN_DOWN); ms_go(1500); CHECK(S.under == 2 && !R.act && box_total() == logs);
    set_px(BED_SPOT); CHECK(at_bed(BED_SPOT) && lroom_dig_at(BED_SPOT) < 0);
    press(BTN_A); CHECK(S.asleep && S.under == 2);
    press(BTN_A); CHECK(!S.asleep); frames(2);
    set_px(HATCH_X); press(BTN_UP); ms_go(1500); CHECK(S.under == 1 && !R.act);
    /* out: the lid and its snow wait until your head is there (Silver, Dec 27) */
    static const int LAYER[] = {0, 10, 30, 70, 150, 310};      /* game minutes to each layer of snow on the lid; between them it grows evenly */
    for (int i = 0; i < 6; i++) { S.shut_at = S.t - LAYER[i]; CHECK(hatch_snow() == i && hatch_deep() == 16 * i); if (i) { S.shut_at++; CHECK(hatch_snow() == i - 1 && hatch_deep() < 16 * i); } }
    S.shut_at = S.t - 400; int snow = hatch_snow(); CHECK(snow == 5);
    set_px(HATCH_X); press(BTN_UP); CHECK(R.act == ACT_CLIMB_UP && !S.under && R.lid_snow == snow);
    CHECK(R.lid_t - R.act_start > R.phase_ms / 2 && R.lid_t - R.act_start < R.phase_ms);
    ms_go(1500); CHECK(!R.act && !S.under); S.under = 1;
    set_px(CLOTHES_X + 20); press(BTN_A); CHECK(R.char_open && !S.asleep); R.char_open = 0;
    S.low = 0; S.asleep = 1; S.px = OFS + 484; bed_below(); CHECK(S.low == 1 && S.under == 2 && S.px == BED_SPOT && S.asleep);   /* asleep in the old bed */
    S.asleep = 0; S.under = 1; S.px = OFS + 484; bed_below(); CHECK(S.under == 1 && S.px == OFS + 484);
    beast_got_you("X", CORE_WOLF); CHECK(S.asleep && S.under == 2 && S.px == BED_SPOT && at_bed(px()));
}
/* How much energy a minute of rest gives: the stove 2x, the bed 5x, the sauna 10x (Silver, Dec 27). */
static int rested(int from)
{
    S.energy = from; R.rest_at = 0; frames(1);
    m_clock += 6; frames(1);
    return S.energy - from;
}
static void smoke_sauna(void)
{
    winter();
    S.under = 1; S.altar = S.sroom = 1; S.stove = STOVE_MAX; S.box[TR_BIRCH] = 5; S.water = WATER_FULL; S.nsmoke = 0; S.npack = 0;
    set_px(BENCH_X); R.sitting = 1; int stove = rested(0), slow = rested(85 * ENERGY_ONE);
    R.sitting = 0; S.asleep = 1; int bed = rested(0), bed_slow = rested(85 * ENERGY_ONE);
    S.bed_fur = 1; int fur = rested(0); CHECK(fur > bed); S.asleep = 0; S.bed_fur = 0;
    S.under = 2; set_px(SAUNA_X + 40); S.energy = 0;
    press(BTN_DOWN);
    CHECK(R.act == ACT_SAUNA && S.box[TR_BIRCH] == 5 - TUN.sauna_logs && S.water == WATER_FULL - TUN.sauna_water && S.sauna == TUN.sauna_min && S.energy < ENERGY_ONE);
    int hot = rested(0), hot_slow = rested(85 * ENERGY_ONE);
    CHECK(stove > 0 && iabs(bed * 2 - stove * 5) <= 60 && iabs(hot - stove * 5) <= 60);
    CHECK(slow > 0 && iabs(bed_slow * 2 - slow * 5) <= 60 && iabs(hot_slow - slow * 5) <= 60);
    press(BTN_B); frames(2); CHECK(!R.act && S.sauna);                         /* up before he is rested: it stays hot, */
    int logs = S.box[TR_BIRCH]; press(BTN_DOWN); CHECK(R.act == ACT_SAUNA && S.box[TR_BIRCH] == logs);   /* so back in costs nothing */
    S.energy = ENERGY_MAX - 1; ms_go(SAUNA_MS); m_clock += 2; frames(3); CHECK(!R.act && S.energy == ENERGY_MAX);
    press(BTN_DOWN); CHECK(!R.act);                                             /* not weary */
    S.ore = 3; press(BTN_DOWN); CHECK(!R.act && S.ore == 3); S.ore = 0;         /* the ore is smelted in the smithy (Dec 30) */
    minutes(TUN.sauna_min); CHECK(!S.sauna);
    put_raw(F_PIKE, 3000); S.box[TR_BIRCH] = 0; S.box[TR_SPRUCE] = 2;            /* the same room smokes */
    press(BTN_A); CHECK(R.act == ACT_SMOKE); ms_go(3000); CHECK(S.nsmoke == 1 && sauna_fire());
    S.energy = 0; press(BTN_DOWN); CHECK(!R.act);                               /* no birch */
    /* a save from before it was on the lower floor (sauna_below): rooms, the sauna, the altar and the worm room then, and what is there now */
    static const uint8_t OLD[][4] = {{0, 0, 0, 0}, {3, 0, 0, 0}, {4, 0, 0, 0}, {5, 0, 1, 0}, {5, 7, 1, 1}, {3, 1, 1, 0}, {3, 0, 1, 1}, {2, 0, 1, 0}};
    static const uint8_t NOW[][4] = {{0, 0, 0, 0}, {3, 0, 0, 0}, {3, 1, 1, 0}, {4, 1, 1, 0}, {4, 1, 1, 1}, {3, 1, 1, 0}, {3, 1, 1, 1}, {2, 0, 1, 0}};
    for (int i = 0; i < (int)(sizeof OLD / sizeof *OLD); i++) {
        S.rooms = OLD[i][0]; S.sauna = OLD[i][1]; S.altar = OLD[i][2]; S.wroom = OLD[i][3]; S.sroom = 0; S.dig_until = 0; sauna_below();
        CHECK(S.rooms == NOW[i][0] && S.sroom == NOW[i][1] && S.altar == NOW[i][2] && S.wroom == NOW[i][3]);
    }
    S.rooms = 3; S.altar = S.sroom = S.wroom = 0; S.dig_until = S.t + 1; sauna_below(); CHECK(S.rooms == 3 && S.sroom == 1 && !S.dig_until);   /* it was being dug: not a puskar room now */
    S.rooms = 4; S.altar = S.sroom = S.wroom = 0; S.dig_until = S.t + 1; sauna_below(); CHECK(S.rooms == 3 && S.sroom == 1 && S.dig_until);    /* and this one still is a puskar room */
    /* dug on the lower floor: after the altar, before the worm room */
    winter(); S.under = 2; S.altar = 1; S.box[TR_PINE] = 20; S.box[TR_BIRCH] = 20; set_px(ALTAR_X + 10); CHECK(lroom_dig_at(px()) == LR_SAUNA);
    press(BTN_A); press(BTN_A); CHECK(R.act == ACT_DIG && S.sroom == 2); ms_go(4000); CHECK(S.sroom == 1 && S.box[TR_PINE] == 20 - TUN.sauna_pine && S.box[TR_BIRCH] == 20 - TUN.sauna_birch);
    set_px(SAUNA_X + 40); CHECK(at_sauna(px()) && lroom_dig_at(px()) < 0); set_px(SAUNA_X + 10); CHECK(lroom_dig_at(px()) == LR_WORMS);
}
/* One press at the stove goes on till it is hand_fill_pct full, each log a bit warmer than one it takes by itself; B stops it. */
static void stove_by_hand(void)
{
    int fill = STOVE_MAX * TUN.hand_fill_pct / 100, h = hand_heat(TR_SPRUCE);
    CHECK(h > log_heat(TR_SPRUCE));
    winter(); S.under = 1; S.stove = fill - 3 * h; memset(S.box, 0, sizeof S.box); S.box[TR_SPRUCE] = 20; S.box_maple = 2;
    stove_log(); CHECK(R.act == ACT_ADDLOG && S.box[TR_SPRUCE] == 19); ms_go(10000);
    CHECK(!R.act && S.stove >= fill - 1 && S.stove < fill + h && S.box[TR_SPRUCE] >= 16 && S.box[TR_SPRUCE] <= 17);
    int left = S.box[TR_SPRUCE]; S.stove = fill;
    stove_log(); ms_go(3000); CHECK(S.box[TR_SPRUCE] == left - 1);                      /* above that one log a press */
    S.stove = STOVE_MAX; stove_log(); CHECK(!R.act && S.box[TR_SPRUCE] == left - 1);
    S.stove = 100; set_px(OFS + 404); press(BTN_DOWN); CHECK(R.act == ACT_ADDLOG && S.box[TR_SPRUCE] == left - 2);
    press(BTN_DOWN); CHECK(stove_more());                                               /* a tap too many stops nothing */
    press(BTN_B); CHECK(!stove_more() && R.act == ACT_ADDLOG); ms_go(3000); CHECK(!R.act && S.box[TR_SPRUCE] == left - 2);
    S.stove = 100; S.box[TR_SPRUCE] = 2; stove_log(); ms_go(1500);                     /* the spruce runs out: the maple waits for another press */
    CHECK(!R.act && !S.box[TR_SPRUCE] && S.box_maple == 2 && !strcmp(R.msg, "SPRUCE IS USED UP. ↓:ADD MORE"));
    stove_log(); ms_go(10000); CHECK(!box_total());
    S.stove = 0; S.box[TR_SPRUCE] = 1; SimOut o = {0}; home_upkeep(&o); CHECK(S.stove == log_heat(TR_SPRUCE));
}
/* The tent's stove is filled with DOWN too, off the sled: the best wood first, and one press takes one kind. */
static void tent_by_hand(void)
{
    winter();
    S.under = 0; S.tent = 1; S.nholes = 0; S.energy = ENERGY_MAX; S.tent_heat = 0;
    set_px(TENT_X - 10);
    S.nsled = 6; memset(S.sled, TR_SPRUCE, 6);
    press(BTN_UP); CHECK(!R.act && S.nsled == 6);
    press(BTN_DOWN); CHECK(R.act == ACT_ADDLOG && S.nsled == 5); ms_go(10000);
    CHECK(!R.act && S.tent_heat * 100 >= (tent_heat_max() - 2) * TUN.hand_fill_pct && S.tent_heat <= tent_heat_max() && S.nsled >= 1 && S.nsled <= 2);
    S.tent_heat = 0; S.nsled = 4; memset(S.sled, TR_SPRUCE, 4); S.sled[2] = TR_BIRCH;
    press(BTN_DOWN); ms_go(5000); CHECK(!R.act && S.nsled == 3 && sled_log(TR_BIRCH) < 0);
    press(BTN_DOWN); press(BTN_B); ms_go(5000); CHECK(!R.act && S.nsled == 2);
}

static void bog_iron_is_dug(void)
{
    winter(); set_px(IRON_X[1] - 5);
    press(BTN_A); ms_go(1500); CHECK(R.act == ACT_IRON && px() == IRON_X[1] - IRON_SIDE && S.face == 1);
    press(BTN_B); CHECK(!R.act && !S.iron && !S.iron_wait[1]);                                   /* stopped: nothing dug */
    press(BTN_A); ms_go(TUN.iron_ms + 1500); CHECK(!R.act && S.iron == 1 && S.iron_wait[1] > TUN.iron_back_min - 5 && !S.iron_wait[0]);
    press(BTN_A); ms_go(500); CHECK(!R.act && S.iron == 1);                                      /* none there now */
    S.iron_wait[1] = 1; minutes(2); CHECK(!S.iron_wait[1]);
    set_px(IRON_X[5] + 3); press(BTN_A); ms_go(TUN.iron_ms + 1500); CHECK(S.iron == 2 && S.iron_wait[5] && S.face == -1);
    S.ore_bin = 4; S.bars = 5; beast_got_you("X", 0); CHECK(!S.iron && S.ore_bin == 4 && S.bars == 5);       /* what is at home stays */
}
static void smithy_smelts(void)
{
    winter(); S.under = 2; S.altar = S.sroom = S.wroom = 1; S.box[TR_PINE] = 40; S.box[TR_BIRCH] = 40; set_px(WORMS_X + 40);
    CHECK(at_wbed(px()) && lroom_dig_at(px()) < 0); set_px(WORMS_X + 10); CHECK(lroom_dig_at(px()) == LR_SMITH);
    press(BTN_A); press(BTN_A); CHECK(R.act == ACT_DIG && S.smithy == 2); ms_go(4000);
    CHECK(S.smithy == 1 && S.box[TR_PINE] == 40 - TUN.smith_pine && S.box[TR_BIRCH] == 40 - TUN.smith_birch && low_left() < WORMS_X);
    set_px(WORMS_X + 10); CHECK(lroom_dig_at(px()) < 0 && at_wbed(px())); set_px(SMITH_X + 40); CHECK(at_smith(px()) && !at_anvil(px()) && !at_wbed(px()));
    S.box[TR_PINE] = S.box[TR_BIRCH] = S.box_maple = 0; S.box[TR_SPRUCE] = 5; S.iron = 11; S.ore = 0;
    press(BTN_A); CHECK(R.act == ACT_SMELT && !S.iron && S.ore_bin == 11 - 2 * TUN.smelt_ore && S.sm_iron == 2 && S.box[TR_SPRUCE] == 5 - 2 * TUN.smelt_logs); ms_go(1500);
    minutes(TUN.smelt_min - 1); CHECK(S.sm_iron == 2 && !S.got_iron); minutes(1); CHECK(S.sm_iron == 1 && S.got_iron == 1);
    S.box[TR_SPRUCE] = 30; S.ore = 2; S.ore_bin = (uint16_t)TUN.smelt_ore; int silver = S.silver;
    minutes(1); press(BTN_A); CHECK(!R.act && S.bars == 1 && !S.got_iron && S.smith_xp == TUN.smelt_xp && !S.craft_xp);             /* the ready one first */
    press(BTN_A); CHECK(R.act == ACT_SMELT && !S.ore && S.sm_sil == 2 && S.sm_iron == 2 && S.sm_now == 1); ms_go(1500);           /* the iron in the fire is finished, then the silver */
    int wait = smelt_wait(); minutes(TUN.smelt_min - 1); CHECK(S.got_iron == 1 && !S.got_sil); minutes(2 * TUN.smelt_sil_min); CHECK(S.got_sil == 2 && S.sm_iron == 1);
    minutes(wait - TUN.smelt_min + 1 - 2 * TUN.smelt_sil_min); CHECK(!smelt_on() && S.got_iron == 2);
    press(BTN_A); CHECK(S.bars == 3 && S.silver == silver + 2);
    S.ore_bin = 100; S.box[TR_SPRUCE] = 60; press(BTN_A); CHECK(S.sm_iron == TUN.smelt_max); ms_go(1500); int bin = S.ore_bin; press(BTN_A); CHECK(!R.act && S.ore_bin == bin);   /* full */
    S.sm_iron = 0; S.sm_now = 0; S.box[TR_SPRUCE] = 1; press(BTN_A); CHECK(!R.act && !S.sm_iron && S.box[TR_SPRUCE] == 1);        /* too few logs */
}
static void smithy_forges(void)
{
    winter(); S.under = 2; S.altar = S.sroom = S.wroom = S.smithy = 1; S.bars = 30; set_px(ANVIL_X); CHECK(at_anvil(px()));
    press(BTN_A); CHECK(R.craft_open == 3); R.forge_sel = 3; press(BTN_A); CHECK(!R.act && S.bars == 30);                         /* the auger wants Smithing 5, */
    S.craft_xp = 1000000; press(BTN_A); CHECK(!R.act); S.craft_xp = 0; S.smith_xp = 1000000; int left = 30;                       /* Crafting is no help */
    S.arrows = 12; S.sil_arrows = 0; S.silver = 1; R.forge_sel = 2; press(BTN_A); CHECK(R.act == ACT_FORGE); ms_go(TUN.forge_ms + 1500);
    CHECK(S.sil_arrows == TUN.silver_tips && !S.silver && !S.craft_xp && S.smith_xp > 1000000);                                    /* silver arrowheads here, */
    for (int i = 0; i < NBENCH; i++) CHECK(!forged(CRAFT_ORDER[i]));                                                               /* not at the bench */
    for (int i = 0; i < NFORGE; i++) { int u = FORGE_ORDER[i]; if (u == UP_TIPS || u == UP_AXE) continue;
        int cost = iron_cost(u); if (u == UP_SLED2) S.tier[UP_SLED] = SLED_BENCH, S.box[TR_BIRCH] = 6;
        R.craft_open = 0; press(BTN_A); R.forge_sel = (uint8_t)i; press(BTN_A); CHECK(R.act == ACT_FORGE && S.bars == left);
        if (u == UP_AUGER) { press(BTN_B); CHECK(!R.act && S.bars == left && !S.auger); press(BTN_A); press(BTN_A); }             /* stopped: no iron used */
        ms_go(TUN.forge_ms + 1500); left -= cost; CHECK(!R.act && S.bars == left);
    }
    CHECK(S.iron_heads == TUN.heads_made && S.auger && S.spade && S.plate);
    press(BTN_A); R.forge_sel = NFORGE - 1; press(BTN_A); CHECK(!R.act && S.bars == left); press(BTN_B); CHECK(!R.craft_open);   /* once */
    S.energy = 0; CHECK(tired_pct() == 50); S.energy = ENERGY_MAX;
    int day = 0, plain = 0; for (int i = 0; i < 10000; i++) { S.t++; day += burn_min(home_pct(100)); plain += burn_min(100); }
    CHECK(iabs(day * (100 + TUN.plate_pct) - plain * 100) < plain * 2);
    int broke = 0; S.iron_heads = 99; for (int i = 0; i < 600; i++) { S.nlying = 0; arrow_end(OFS + 700, 0); } broke = 99 - S.iron_heads; CHECK(broke > 30 && broke < 95);
    R.arr_sil = 1; int heads = S.iron_heads; for (int i = 0; i < 40; i++) { R.arr_sil = 1; S.nlying = 0; arrow_end(OFS + 700, 0); } CHECK(S.iron_heads == heads);   /* silver tips are no iron */
    winter(); S.tier[UP_BOW] = 2; S.bear_bait = (uint8_t)TUN.bear_bait; R.arr_ug = 1; R.bear.xf = BEAR_HOME << 8; CHECK(!bear_asleep());   /* the bear: a bone arrow bounces off, iron and silver go in */
    S.iron_heads = 0; R.arr_sil = 0; CHECK(arrow_hits(BEAR_HOME) == AH_FALLS && !S.bear_hits && strstr(R.msg, "IRON ARROWHEADS"));
    S.iron_heads = 1; CHECK(arrow_hits(BEAR_HOME) == AH_STUCK + ST_BEAR && S.bear_hits == 1);
    S.iron_heads = 0; R.arr_sil = 1; CHECK(arrow_hits(BEAR_HOME) == AH_STUCK + ST_BEAR && S.bear_hits == 1 + TUN.bear_silver_pts);
    S.iron_heads = 9; S.tier[UP_BOW] = 1; CHECK(arrow_hits(BEAR_HOME) == AH_FALLS && strstr(R.msg, "MAPLE BOW")); R.arr_ug = 0;
    for (int k = 0; k < 2; k++) {                                                                                                 /* a hole: slower by hand, with the auger as fast as before */
        winter(); S.auger = (uint8_t)k; S.nholes = 0; set_px(OFS + 950); press(BTN_A);
        CHECK(R.act == ACT_DRILL && iabs((int)R.phase_ms - (k ? 676 : 3076)) <= 1);
    }
    winter(); S.spade = 1;
    S.under = 0; S.iron = 0; set_px(IRON_X[1] - 5); press(BTN_A); ms_go(TUN.iron_ms + 2500); CHECK(S.iron == 1 + TUN.spade_ore);
}

/* The sled's first two tiers are the workbench's, the last two the anvil's, in that order and each paid its own way; a save with all four keeps them. */
static void sled_is_forged_on(void)
{
    winter(); S.under = 1; S.rooms = NROOMS; S.box[TR_SPRUCE] = 6; S.box[TR_PINE] = 6; S.box[TR_BIRCH] = 14; S.bars = 8; S.silver = 6; S.smith_xp = 1000000;
    CHECK(!can_craft(UP_SLED2, 0)); S.craft_xp = 1000000; int c = S.craft_xp;
    for (int t = 1; t <= SLED_BENCH; t++) { craft_finish(UP_SLED); CHECK(S.tier[UP_SLED] == t && S.craft_xp > c && S.smith_xp == 1000000); c = S.craft_xp; }
    CHECK(!can_craft(UP_SLED, 0) && S.bars == 8 && S.box[TR_BIRCH] == 14); craft_finish(UP_SLED); CHECK(S.tier[UP_SLED] == SLED_BENCH);
    craft_finish(UP_SLED2); CHECK(S.tier[UP_SLED] == 3 && S.bars == 8 - TUN.sled3_iron && S.silver == 6 && S.box[TR_BIRCH] == 8 && S.craft_xp == c && S.smith_xp > 1000000);
    craft_finish(UP_SLED2); CHECK(S.tier[UP_SLED] == NSLED && !S.bars && S.silver == 6 && !S.box[TR_BIRCH] && sled_cap() == MAX_SLED && !can_craft(UP_SLED2, 0));
}
/* Into the bog he goes without the sled: it stays at SLED_STOP, never jumps on the way there or back, and follows again once he is past it. */
static void sled_waits_by_the_bog(void)
{
    winter(); S.under = 0;
    S.face = -1;
    for (int x = MIX_X + 100, was = sled_x(x); x > 20; x--) {
        int at = sled_left(x) ? SLED_STOP : sled_x(x);
        CHECK(at >= SLED_STOP && iabs(at - was) <= 1); was = at;
        if (x < BOG_W) CHECK(sled_left(x));
    }
    S.face = 1;
    for (int x = 20, was = SLED_STOP; x < MIX_X + 100; x++) {
        int at = sled_left(x) ? SLED_STOP : sled_x(x);
        CHECK(at >= SLED_STOP && iabs(at - was) <= 1); was = at;
    }
    CHECK(!sled_left(MIX_X + 100));
    S.under = 1; CHECK(!sled_left(BOG_W - 50));
}

/* The fox trots, listens, sniffs, leaps and sometimes has a hare then, none of yours; near you it runs, and out of sight the hare is gone. */
static void fox_has_its_ways(void)
{
    winter();
    S.under = 0; S.fox_dead = 0; set_px(FOX_HOME - FOX_RANGE - 100); frames(2);
    int did = 0, caught = 0;
    cam = FOX_HOME - SCREEN_W / 2;
    for (int i = 0; i < 40000; i++) {                       /* ten minutes, you out of its way */
        int x = R.fox.xf, had = R.fox_hare, was = R.fox_does;
        R.now += 16; beasts_update(16);
        did |= 1 << R.fox_does;
        if (R.fox_hare && !had) { caught++; CHECK(was == FOX_LEAPS); }
        if (R.fox_does == FOX_LISTENS || R.fox_does == FOX_SNIFFS) CHECK(R.fox.xf == x);
        CHECK(iabs((R.fox.xf >> 8) - FOX_HOME) <= FOX_RANGE + 30);
        CHECK(fox_sprite()->frames > 0);
        if (i % 6000 == 5999) { cam = FOX_HOME + 2000; R.fox_next = R.now; R.now += 16; if (R.fox_does == FOX_TROTS) { beasts_update(16); CHECK(!R.fox_hare); } cam = FOX_HOME - SCREEN_W / 2; }
    }
    CHECK(did == (1 << FOX_TROTS | 1 << FOX_LISTENS | 1 << FOX_SNIFFS | 1 << FOX_LEAPS) && caught > 1);
    for (int i = 0; i < NHARES; i++) CHECK(!S.hare_dead[i]);
    R.fox.xf = FOX_HOME << 8; R.fox_hare = 1; set_px(FOX_HOME - 30);
    R.now += 16; beasts_update(16);
    CHECK(R.fox_does == FOX_RUNS && R.fox.dir == 1 && R.fox_hare && fox_sprite() == &SPR_a_fox_hare_run);
    set_px(FOX_HOME - FOX_RANGE - 100);
    for (int i = 0; i < 100; i++) { R.now += 16; beasts_update(16); }
    CHECK(R.fox_does == FOX_TROTS && (R.fox.xf >> 8) > FOX_HOME + 100);
    for (int way = -1; way <= 1; way += 2) {                /* you at its heels all the way: it never gallops in place, and at the end it doubles back past you */
        int x = FOX_HOME - way * 30, past = 0;
        R.fox.xf = FOX_HOME << 8; R.fox.until = R.now; R.fox.seen = 0;
        for (int i = 0; i < 2000 && !past; i++) {
            int was = R.fox.xf;
            set_px(x); R.now += 16; beasts_update(16);
            CHECK(R.fox_does == FOX_RUNS && iabs(R.fox.xf - was) > 256 && ((R.fox.xf - was > 0) == (R.fox.dir > 0) || R.fox.seen));
            CHECK(R.fox.xf >> 8 >= FOX_FAR_W - 3 && R.fox.xf >> 8 <= FOX_FAR_E + 3);
            past = ((R.fox.xf >> 8) - x) * way < -100;
            if (((R.fox.xf >> 8) - x) * way > 40) x += way * 2;
        }
        CHECK(past);
    }
    set_px(FOX_HOME + 3000);
    for (int i = 0; i < 3000; i++) { R.now += 16; beasts_update(16); }
    CHECK(iabs((R.fox.xf >> 8) - FOX_HOME) <= FOX_RANGE + 30);          /* and goes home when you are gone */
}
/* Each test runs in a process of its own, so none sees what another left behind, and as many side by side as there are cores (12 at most).
 *   rules_test [name]      only the tests with that in their name, and how long each took */
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#define T(f) {f, #f}
static const struct { void (*run)(void); const char *name; } TEST[] = {
    /* the slowest first, so that none runs on alone at the end */
    T(fight_perch), T(fight_ruff), T(fight_roach), T(fight_zander), T(fight_salmon), T(fight_trout), T(fight_eel), T(fight_asp), T(pull_or_lose),
    T(bog_iron_is_dug), T(christmas_has_its_dates), T(newer_save_stays_offline), T(harsh_and_back_is_harsh), T(easier_is_not_harsh), T(clock_set_back), T(lines_and_net_wait),
    T(net_takes_one_line), T(longline), T(longline_as_und), T(cellar_to_250), T(too_dark_without_lamp), T(wolf_gives_fur_and_head), T(werewolf_roams),
    T(headlamp_lights_itself), T(bats_wake_and_come_back), T(worms_without_limit), T(edited_records_end_with_the_winter), T(boat_hint_stays),
    T(slow_frames_hit_the_hare), T(forecast_keeps_up), T(catches_go_to_the_week), T(black_river_fish), T(black_river_kirp), T(depths_have_their_fish),
    T(fish_have_their_place), T(moving_is_no_new_draw), T(reel_by_holding), T(early_pull), T(no_second_chance), T(fight_the_fish),
    T(big_fish_fit_the_picture), T(seen_size_is_the_size), T(end_game_kirp_is_no_machine_gun), T(bait_matters), T(new_fish_are_fish),
    T(ide_lives_in_the_lake), T(tent_stove_fries), T(spoon_lures), T(axes_one_by_one), T(axes_give_more_logs), T(good_cooks_burn_nothing),
    T(tasks_suit_you), T(task_is_paid), T(catch_tells_the_task), T(points_buy), T(strong_line_holds), T(held_is_tapped), T(bone_meal_feeds),
    T(fat_worms_big_fish), T(a_pulls_too), T(small_dry_big_smoke), T(smoke_sauna), T(bed_and_clothes), T(stove_by_hand), T(tent_by_hand),
    T(one_set_of_tips), T(bucket_in_three_steps), T(pack_in_five_steps), T(keep_or_let_go), T(b_stops), T(reel_tells_the_pull),
    T(home_meals_fill_less), T(hardcore_pick), T(hardcore_one_life), T(easy_becomes_normal), T(chest_in_one_dig), T(eyes_are_in_the_woods), T(smithy_smelts), T(smithy_forges), T(sled_is_forged_on),
    T(sled_waits_by_the_bog), T(fox_has_its_ways),
};
int main(int argc, char **argv)
{
    enum { N = sizeof TEST / sizeof TEST[0] };
    int sum[2], jobs = 0, most = (int)sysconf(_SC_NPROCESSORS_ONLN), broke = 0, done = 0, ran = 0;
    if (most > 12) most = 12;
    if (pipe(sum)) { perror("pipe"); return 1; }
    setvbuf(stdout, 0, _IOLBF, 0);
    for (int i = 0; i < N || jobs; ) {
        if (i < N && argc > 1 && !strstr(TEST[i].name, argv[1])) { i++; continue; }
        if (i < N && jobs < most) {
            pid_t p = fork();
            if (p < 0) { perror("fork"); return 1; }
            if (!p) {
                time_t t = time(0);
                checks = bad = 0;                         /* not what the others came to so far */
                TEST[i].run();
                if (argc > 1) printf("%s: %d checks, %d s\n", TEST[i].name, checks, (int)(time(0) - t));
                int r[2] = {checks, bad};
                fflush(stdout);
                _exit(write(sum[1], r, sizeof r) == sizeof r ? 0 : 1);
            }
            i++; jobs++; ran++;
            continue;
        }
        int st, r[2];
        if (wait(&st) < 0) { perror("wait"); return 1; }
        jobs--;
        if (st) { broke++; continue; }                    /* a crash has said what it was already */
        if (read(sum[0], r, sizeof r) == sizeof r) { checks += r[0]; bad += r[1]; done++; }
    }
    if (broke || done != ran || !ran) { printf("rules: %d of %d tests did not end\n", ran - done, ran); bad++; }
    printf("rules: %d checks, %d wrong\n", checks, bad);
    return bad > 0;
}
