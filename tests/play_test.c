/* A player who presses anything: random buttons all over the world, with the address and undefined behaviour
 * sanitizers on, and after every frame the state must still make sense. Now and then the game is put away and opened again.
 *   play_test [frames per game] [seed] [part parts]     a game from every test save and 12 new winters; seed 0: the usual
 *   ones. part of parts: only every parts-th game, so that tests/run.sh can play them side by side */
#include "../src/game.c"
#include "mock.h"

static uint32_t rs;
static uint32_t r32(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static int r(int n) { return (int)(r32() % (uint32_t)n); }

static const char *game = "";
static int frame_no, deaths, reloads;
#define MUST(x) do { if (!(x)) { printf("%s, frame %d: not true: %s\n", game, frame_no, #x); exit(1); } } while (0)

static void sane(void)
{
    MUST(S.version == SAVE_VERSION && S.size == sizeof S);
    MUST(S.food >= 0 && S.food <= FOOD_MAX);
    MUST(S.fat <= S.worms && S.heap_fat <= S.heap && S.bed_fat <= S.wbed + S.wgrow);
    MUST(S.energy >= 0 && S.energy <= ENERGY_MAX);
    MUST(S.stove >= 0);
    MUST(S.hp <= 5 && (S.hp > 0 || S.dead));
    MUST(S.px >= 0 && S.px < WORLD_W);
    MUST(S.under <= 2);
    MUST(S.npack <= MAX_PACK && S.nsled <= MAX_SLED && S.nholes <= MAX_HOLES && S.ncellar <= MAX_CELLAR);
    MUST(S.ndry <= MAX_DRY && S.nsmoke <= MAX_SMOKE && S.nlying <= NLYING);
    MUST(S.npack <= pack_size());
    MUST(S.sil_arrows <= S.arrows);
    MUST(S.rooms <= NROOMS && (S.mode == 0 || S.mode == 2) && S.core <= CORE_WERE);
    for (int i = 0; i < S.npack; i++) MUST(S.pack[i].k != IT_NONE);
    for (int i = 0; i < S.ncellar; i++) MUST(S.cellar[i].k != IT_NONE);
    for (int k = 0; k < long_fish(); k++) MUST(S.on_hook[k] && S.on_hook[k] < NFISH);
    for (int i = 0; i < S.nsled; i++) MUST(S.sled[i] < NTR);
    for (int i = 0; i < S.nholes; i++) MUST(S.holes[i].fish < NFISH || S.holes[i].fish == F_NET || S.holes[i].fish == F_LONG);
    for (int i = 0; i < NTREES_ALL; i++) MUST(tree(i)->left <= tree_logs(tree(i)->kind));
}

/* Put away and opened again at the same second: nothing may be lost. */
static void reopen(void)
{
    static Save was;
    game_suspend();
    was = S;
    memset(&S, 0xA5, sizeof S);
    MUST(load_save());
    MUST(!memcmp(&S, &was, sizeof S));
    memset(&S, 0, sizeof S);
    game_init();
    reloads++;
}

/* Enough of everything that the player gets somewhere. Only between actions, and only what the game itself could give:
 * a full sled ends the chopping, a new tent moves the hole under it. */
static void gifts(void)
{
    S.food = FOOD_MAX / 2; S.energy = ENERGY_MAX; S.hp = (int8_t)hp_max(); S.stove = 300;
    S.box[0] = S.box[1] = S.box[2] = S.box_maple = 40; S.bones = 200;
    S.fish_xp = S.cook_xp = S.wc_xp = S.craft_xp = S.smith_xp = r(20000);
    S.water = WATER_FULL; S.potatoes = 10; if (S.worms < 5) worms_add(5, r(6)); S.silver = 5; S.points = (uint16_t)r(200); S.bonemeal = (uint16_t)r(3); S.fibres = 6; S.cord = 3;
    S.arrows = 8; S.sil_arrows = 4; S.puskar = 1;
    S.iron = (uint16_t)r(12); S.bars = (uint16_t)r(20); S.ore = (uint8_t)r(3); S.roe = 2; S.thermos = 1; S.tent = 1; S.tier[UP_BOW] = 2;
    if (!S.net_min) S.net_min = 1;
    if (!S.long_min) S.long_min = 1;
    if (!S.dig_until && !r(3)) S.rooms = NROOMS;
    if (!r(3)) S.radio = S.aqua = S.altar = S.sroom = S.wroom = S.smithy = 1;
    if (!r(3)) S.jar[r(NLEG)] = 1;
    for (int i = 0; i < 4; i++) tree(r(NTREES_ALL))->nest = 200;
    /* pack, sled and cellar often full or nearly: that is where one too many would go wrong */
    static const uint8_t K[] = {IT_PR, IT_PC, IT_KR, IT_KC, IT_RR, IT_TR};
    if (r(2)) S.pack_tier = (uint8_t)(r(2) ? 2 : tier_max(UP_PACK)), S.tier[UP_SLED] = 4, S.cellar_tier = (uint8_t)tier_max(UP_CELLAR);
    for (S.npack = 0; S.npack < pack_cap() - r(3); S.npack++) S.pack[S.npack] = (Item){.k = K[r(6)], .cm = 30, .g = {100, 1}, .made = S.t};
    for (S.nsled = 0; S.nsled < sled_cap() - r(3); S.nsled++) S.sled[S.nsled] = (uint8_t)r(NTR);
    for (int left = r(3), x = OFS + 640; x < FAR_X + 400 && S.nholes < MAX_HOLES - left; x += 60) {
        int near = 0;                                 /* holes in the ice, some of them resting */
        for (int i = 0; i < S.nholes; i++) near |= iabs(S.holes[i].x - x) < TUN.hole_gap;
        if (!near && iabs(x - NEIGH_HOLE) >= TUN.hole_gap) S.holes[S.nholes++] = (Hole){.x = (int16_t)x, .made = S.t, .empty = r(2) ? S.t + 600 : 0};
    }
    for (S.ncellar = 0; S.ncellar < cellar_cap() - r(6); S.ncellar++) S.cellar[S.ncellar] = (Stored){.k = K[r(6)], .cm = 30, .g = {100, 1}};
    tent_ice();
}

static int core;
static void play(int frames, int gift)
{
    static const uint32_t KEYS[] = {BTN_LEFT, BTN_RIGHT, BTN_UP, BTN_DOWN, BTN_A, BTN_A, BTN_A, BTN_B, BTN_TIME};
    int left = 0;
    frame_no = 0;
    game_init();
    if (core) { S.core = S.hard_all = 1; S.hp = (int8_t)hp_max(); }
    if (S.npack > pack_size()) S.pack_tier = (uint8_t)tier_max(UP_PACK);   /* the test saves have a full pack whatever its tier */
    sane();
    for (frame_no = 0; frame_no < frames; frame_no++) {
        if (left-- <= 0) {
            /* a tap, a held button, or nothing; the GAME menu seldom, as it can start a new winter */
            int k = r(100);
            m_btn = k < 25 ? 0 : k == 25 ? BTN_GAME : KEYS[r((int)(sizeof KEYS / sizeof *KEYS))];
            left = r(4) ? 1 + r(6) : r(90);
        }
        m_ms += 16;
        if (!r(3)) m_clock += r(4) ? 1 : 30;          /* faster than real, so that lines bite and fish cook */
        if (!r(4000)) m_clock += 60 * r(3000);        /* away for up to two days */
        if (!r(20000)) m_clock -= r(100000);          /* the clock was set back */
        if (gift && !S.dead && !busy() && !R.jig_x && R.chop < 0 && !R.chop_to && !r(300)) gifts();
        if (gift && !S.dead && !busy() && !r(700)) {  /* somewhere else */
            int f = r(10);
            S.under = f < 6 ? 0 : f < 8 ? 1 : 2;
            set_px(f < 6 ? 12 + r(WORLD_W - 24) : f == 9 ? CAVE_L + 24 + r(700) : S.under == 2 ? low_left() + r(low_right() - low_left()) : bunker_left() + 8 + r(CORE_X + 160 - bunker_left()));
            if (f == 9) S.under = 1;
            if (!r(2)) {                              /* or right where something is */
                const int UP[] = {NEIGH_X, TENT_X, TSEAT_X, WILLOW_X, COMPOST_X, RIVER_ICE0 + 60, HATCH_X, CAVE_X, OFS + 640 + r(1000), OFS + 640 + r(1000), OFS + 640 + r(1000)};
                int room = r(NROOMS + 1);
                if (S.under == 0) set_px(r(2) ? UP[r((int)(sizeof UP / sizeof *UP))] : TREE_POS[r(NTREES_ALL)].x);
                else if (f == 9) set_px(ORE_X);
                else if (S.under == 1) set_px(room < S.rooms ? room_x(room) + ROOM_W / 2 : STOVE_X);
            }
            if (!S.under && S.px > walk_end()) S.were = 2;   /* in the darkest forest you have the lamp */
        }
        int was = S.dead;
        game_frame();
        if (S.dead && !was) deaths++;
        sane();
        if (!r(2500)) reopen();
    }
}

int main(int argc, char **argv)
{
    int frames = argc > 1 ? atoi(argv[1]) : 6000, games = 0;
    uint32_t sd = argc > 2 ? (uint32_t)strtoul(argv[2], 0, 0) : 0;
    int part = argc > 4 ? atoi(argv[3]) : 0, parts = argc > 4 ? atoi(argv[4]) : 1;
    char name[64];
    game = name;
    for (int v = 6; v <= SAVE_VERSION + 12; v++) {
        if (v % parts != part) continue;
        rs = 0x9E37u * (uint32_t)v ^ sd * 2654435761u;
        if (!rs) rs = 1;
        m_ms = 1000; m_btn = 0; m_clock = 1797500000; m_len = 0;
        memset(&S, 0, sizeof S);
        if (v <= SAVE_VERSION) {
            snprintf(name, sizeof name, "tests/saves/v%d.sav", v);
            if (!m_file(name)) { printf("no %s\n", name); return 1; }
        } else snprintf(name, sizeof name, "new winter %d", v - SAVE_VERSION);
        core = v > SAVE_VERSION && v % 3 == 0;       /* some of the new winters are hardcore */
        play(frames, v & 1 || v <= SAVE_VERSION);
        games++;
    }
    printf("play: %d games of %d frames, %d deaths, opened again %d times, all fine\n", games, frames, deaths, reloads);
    return 0;
}
