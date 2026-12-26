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
/* A first winter with its first menu already shut. */
static void winter(void) { first_start(); press(BTN_B); CHECK(!R.menu_open && S.hard_all && S.mode == 2); }
static void menu_to(int what)
{
    uint8_t it[NMI];
    int n = menu_items(it);
    CHECK(R.menu_open);
    for (int i = 0; i < n && it[R.menu_sel] != what; i++) press(BTN_DOWN);
    CHECK(it[R.menu_sel] == what);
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

/* Stepping through the winters in the menu and back to harsh is still a harsh winter, in the first menu and later. */
static void harsh_and_back_is_harsh(void)
{
    first_start();
    menu_to(MI_MODE); press(BTN_A); press(BTN_A); press(BTN_A);
    CHECK(S.mode == 2);
    press(BTN_B);
    CHECK(S.hard_all);

    first_start();                        /* taking your time over it in the first menu */
    menu_to(MI_MODE); press(BTN_A); minutes(5); press(BTN_A); press(BTN_A); press(BTN_B);
    CHECK(S.mode == 2 && S.hard_all);

    winter(); minutes(90);
    press(BTN_GAME); menu_to(MI_MODE); press(BTN_A); minutes(1); press(BTN_A); press(BTN_A); press(BTN_B);
    CHECK(S.mode == 2 && S.hard_all);
}
static void easier_is_not_harsh(void)
{
    first_start();
    menu_to(MI_MODE); press(BTN_A); press(BTN_B);
    CHECK(S.mode != 2 && !S.hard_all);

    winter(); minutes(90);
    press(BTN_GAME); menu_to(MI_MODE); press(BTN_A); press(BTN_B);
    CHECK(!S.hard_all);
    press(BTN_GAME); menu_to(MI_MODE); press(BTN_A); press(BTN_A); press(BTN_B);
    CHECK(S.mode == 2 && !S.hard_all);    /* no way back */

    winter(); minutes(90);                /* the menu left open on an easier winter */
    press(BTN_GAME); menu_to(MI_MODE); press(BTN_A); minutes(3); press(BTN_A); press(BTN_A); press(BTN_B);
    CHECK(S.mode == 2 && !S.hard_all);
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
    S.low = S.altar = S.sauna = S.wroom = 1; S.under = 2; set_px(WBED_X + 40); S.bones = 100;
    CHECK(at_wbed(px()));
    for (int i = 0; i < 20; i++) { press(BTN_A); frames(60); }
    CHECK(S.bones == 0 && S.wgrow + S.wbed == 100);
    S.food = FOOD_MAX; minutes(TUN.wroom_min + 1);
    CHECK(S.wbed == 100 && !S.wgrow);
    press(BTN_A); frames(60);
    CHECK(S.worms == 100 && !S.wbed);
    worms_add(890); S.wbed = 50; press(BTN_A); frames(60);      /* 999 is all you can carry, the rest stay in the bed */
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
    winter();
    int x = black_hole(), asp[2] = {0, 0}, line = 0, wels = 0, n = 2000;
    CHECK(on_black(x) && !on_river(x) && !on_far(x) && !on_lake(x) && zone() == Z_ICE);
    CHECK(on_far(FAR_X + 10) && !on_far(x) && on_lake(FAR_X + 10) && !on_lake(RIVER_X + 100));
    S.fish_xp = 0;
    jig_start(0); CHECK(!R.jig_x);
    S.pack[0].k = IT_RR; S.pack[0].cm = 15; S.npack = 1;
    set_line(0, F_PIKE); CHECK(!S.holes[0].fish && S.npack == 1);
    S.fish_xp = 1000000;
    CHECK(!net_hole(&S.holes[0]) && leg_out(x) < 0);
    set_line(0, F_PIKE); CHECK(S.holes[0].fish == F_ASP || S.holes[0].fish == F_BURBOT || S.holes[0].fish == F_WELS); CHECK(S.npack == 0);
    for (int i = 0; i < n; i++) {
        S.fish_xp = 1000000 + i;
        int calm = black_small(x, 0), fast = black_small(x, 1);
        CHECK(calm == black_small(x, 0) && (calm == F_ASP || calm == F_EEL) && (calm != F_ASP || fast == F_ASP));
        asp[0] += calm == F_ASP; asp[1] += fast == F_ASP;
        int b = black_big(); CHECK(b == F_ASP || b == F_BURBOT || b == F_WELS); line += b == F_ASP; wels += b == F_WELS;
    }
    CHECK(iabs(asp[0] * 100 / n - TUN.asp_pct) <= 3 && iabs(asp[1] * 100 / n - TUN.asp_tap_pct) <= 5);
    CHECK(line > n / 8 && line < n / 2 && wels > n / 40 && wels < n / 6);
}
/* The kirp there: the first tap may bring the asp, and starting again changes nothing. */
static void black_river_kirp(void)
{
    winter();
    int turned = 0, stayed = 0;
    for (int i = 0; i < 200; i++) {
        int x = black_hole();
        S.fish_xp = 1000000 + i; S.npack = 0;
        jig_start(0);
        CHECK(R.jig_x);
        int f = R.jig_fish;
        if (R.bottle || S.holes[0].kleg) continue;
        CHECK(f == black_small(x, R.jig_tapped) && S.holes[0].kfish == f);
        R.jig_tapped = 0; jig_scare();
        CHECK(R.jig_fish == black_small(x, 1) || R.jig_fish == f);
        if (f == F_EEL && R.jig_fish == F_ASP) turned++; else stayed++;
        f = R.jig_fish; R.jig_x = 0;
        jig_start(0); CHECK(R.jig_fish == f);
        R.jig_x = 0;
    }
    CHECK(turned > 0 && stayed > 0);
}
/* Its fish through the pack, the stove, the smoker and the drying lines, and in the records, also of the next winter. */
static void new_fish_are_fish(void)
{
    winter();
    for (int f = 1; f < NFISH; f++) CHECK(swim_spr(f)->fw <= 64 && swim_spr(f)->h <= 32);   /* a bigger picture comes in one size only (draw_sized_fish), and is too wide for the cards */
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
        for (int i = 0; i < n; i++) { int f = lake_small(far); CHECK(f != F_EEL && f != F_ASP); ide += f == F_IDE; }
        CHECK(ide > n * TUN.ide_pct / 300 && ide < n * TUN.ide_pct / 60);
    }
    for (int i = 0; i < 300 && !S.caught_black[0]; i++) {
        S.npack = 0; S.net_min = (uint16_t)(1 + TUN.net_hold * net_every());
        int perch = S.caught_perch, ide = 0, p = 0;
        net_lift_finish();
        for (int k = 0; k < S.npack; k++) { ide += S.pack[k].k == IT_IR; p += S.pack[k].k == IT_PR; }
        CHECK(S.caught_black[0] == ide && S.caught_perch == perch + p);
    }
    CHECK(S.caught_black[0] > 0);
    black_hole();
    S.nholes = 2; S.holes[1] = S.holes[0]; S.holes[1].x = OFS + 700;
    S.holes[0].kfish = S.holes[1].kfish = F_IDE;
    migrate(50);
    CHECK(S.holes[0].kfish == F_EEL && S.holes[1].kfish == F_IDE);
}

int main(void)
{
    newer_save_stays_offline();
    harsh_and_back_is_harsh();
    easier_is_not_harsh();
    clock_set_back();
    too_dark_without_lamp();
    wolf_gives_fur_and_head();
    headlamp_lights_itself();
    bats_wake_and_come_back();
    worms_without_limit();
    catches_go_to_the_week();
    black_river_fish();
    black_river_kirp();
    new_fish_are_fish();
    ide_lives_in_the_lake();
    printf("rules: %d checks, %d wrong\n", checks, bad);
    return bad > 0;
}
