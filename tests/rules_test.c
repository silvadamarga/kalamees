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

int main(void)
{
    newer_save_stays_offline();
    harsh_and_back_is_harsh();
    easier_is_not_harsh();
    clock_set_back();
    printf("rules: %d checks, %d wrong\n", checks, bad);
    return bad > 0;
}
