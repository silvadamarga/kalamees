/* A bot that plays the start of a winter, to see how the early game goes (dev build only, included by dev.inc).
 * It reads the state but only ever presses buttons: bot_buttons() is the player's hands, called once a frame by the
 * page in place of the real buttons. So whatever it does, a player could have done, in the same time.
 * How it plays is a row of STYLE: a newcomer, a lumberjack, one who never touches the buttons... The page sets them side by side.
 * It knows the lake at every depth, the neighbour's fishing tasks in it and his shop, spruce, pine and birch, the stove, the workbench and the first floor's rooms. It does
 * not hunt, grow potatoes, fish the rivers (it swaps those tasks when it may). Some dig on down to the worm room and feed it bone meal. Watched on dev/bot.html,
 * played by the dozen by tools/bot.mjs. */

enum { BC_WALK, BC_CHOP, BC_FISH, BC_HOME, BC_REST, BC_WAIT, BC_THINK, NBC };
static const char *const BC_NAME[NBC] = {"Walking", "Chopping", "Fishing", "Cooking and crafting", "Resting", "Nothing to do", "Reading and menus"};

/* What happened first when: the name, and the test that says it has happened. */
#define BOT_FIRSTS(X) \
    X("First log", S.wc_xp > 0) \
    X("First sled of logs home", bt.logs_home) \
    X("First hole", S.nholes > 0) \
    X("First fish", S.fish_xp > 0) \
    X("First fish cooked", S.cook_xp > 0) \
    X("First fish burnt", find_item(IT_B) >= 0) \
    X("First meal", R.act == ACT_EAT) \
    X("First baited line out", R.act == ACT_SETLINE) \
    X("First big fish off a line", S.caught_pike || S.caught_burbot || S.caught_zander) \
    X("First fish torn loose or missed", S.misses > 0) \
    X("Workshop dug", S.rooms > RM_SHOP) \
    X("Bucket", S.bucket > 0) \
    X("Spoon lure", spoon_total() > 0) \
    X("Rod 1", S.tier[UP_ROD] > 0) \
    X("Sled 1", S.tier[UP_SLED] > 0) \
    X("Woodshed dug", S.rooms > RM_SHED) \
    X("Fishing 5 (one more line)", lv(S.fish_xp) >= TUN.line2_lv) \
    X("Woodcutting 10 (pine)", lv(S.wc_xp) >= TREE[TR_PINE].req) \
    X("Fishing 10 (the river)", lv(S.fish_xp) >= 10) \
    X("Fish cellar dug", S.rooms > RM_CELLAR) \
    X("Rod 2", S.tier[UP_ROD] > 1) \
    X("Sled 2", S.tier[UP_SLED] > 1) \
    X("Woodcutting 15 (birch)", lv(S.wc_xp) >= TREE[TR_BIRCH].req) \
    X("Smoke sauna dug", S.sroom == 1) \
    X("Spruce axe", S.axe > 0) \
    X("Pine axe", S.axe > 1) \
    X("Birch axe", S.axe > 2) \
    X("Woodcutting 20 (maple)", lv(S.wc_xp) >= TREE[TR_MAPLE].req) \
    X("Fishing 20 (one more line)", lv(S.fish_xp) >= TUN.line3_lv) \
    X("Cooking 25 (nothing burns)", lv(S.cook_xp) >= TUN.burn_zero_lv) \
    X("First fishing task done", bt.tasks > 0) \
    X("5 tasks", bt.tasks >= 5) \
    X("20 tasks", bt.tasks >= 20) \
    X("Bloodworm jig", S.lures & 1 << LU_JIG) \
    X("All four lures", (S.lures & 15) == 15) \
    X("Strong line 1", S.line > 0) \
    X("Strong line 3 (the shop is empty)", S.line >= LINE_MAX && (S.lures & 15) == 15) \
    X("Worm room dug", S.wroom == 1) \
    X("First bone meal", S.bonemeal > 0) \
    X("First fat worm on the kirp", R.jig_worm == 2 && R.jig_x) \
    X("Too tired", S.energy < TUN.energy_tired * ENERGY_ONE) \
    X("Stove went out", S.stove <= 0) \
    X("Food ran out", S.food <= 0) \
    X("First heart lost", S.hp < hp_max()) \
    X("Died", S.dead)
#define BOT_ONE(name, test) + 1
enum { NBF = 0 BOT_FIRSTS(BOT_ONE) };

enum { BT_NONE, BT_WOOD, BT_FISH };

/* The order it builds in: BR + n digs the first floor's next room, else a workbench thing and its tier.
 * What needs a level it doesn't have yet is passed over till it does. */
#define BR 100
#define BL 110                             /* + 0 the bone altar, then the smoke sauna, and for those who farm, after the rest, the worm room */
#define NBL 3
#define FARM_BAGS 3                       /* bags of bone meal at a time */
#define FARM_KEEP 60                      /* bones it keeps back from the worms */
#define NWANT 19
static const uint8_t WANT_NEW[NWANT][2] = {{BR, 0}, {UP_ROD, 1}, {UP_BUCKET, 1}, {UP_SLED, 1}, {BR + 1, 0}, {UP_AXE, 1}, {UP_SPOON, 1}, {UP_ROD, 2}, {BR + 2, 0}, {UP_SLED, 2}, {UP_AXE, 2}, {UP_PACK, 1}, {BL, 0}, {BL + 1, 0}, {UP_SHED, 1}, {BR + 3, 0}, {UP_AXE, 3}, {UP_ROD, 3}, {UP_SLED, 3}};
static const uint8_t WANT_OLD[NWANT][2] = {{BR, 0}, {UP_SPOON, 1}, {UP_SLED, 1}, {UP_ROD, 1}, {UP_BUCKET, 1}, {BR + 1, 0}, {UP_AXE, 1}, {UP_SLED, 2}, {UP_ROD, 2}, {UP_AXE, 2}, {BR + 2, 0}, {UP_PACK, 1}, {BL, 0}, {BL + 1, 0}, {UP_SHED, 1}, {BR + 3, 0}, {UP_AXE, 3}, {UP_ROD, 3}, {UP_SLED, 3}};
static const uint8_t WANT_ROOMS[NWANT][2] = {{BR, 0}, {BR + 1, 0}, {BR + 2, 0}, {BL, 0}, {BL + 1, 0}, {BR + 3, 0}, {UP_SLED, 1}, {UP_SPOON, 1}, {UP_ROD, 1}, {UP_BUCKET, 1}, {UP_AXE, 1}, {UP_SHED, 1}, {UP_SLED, 2}, {UP_ROD, 2}, {UP_AXE, 2}, {UP_PACK, 1}, {UP_SLED, 3}, {UP_AXE, 3}, {UP_ROD, 3}};
static const uint8_t WANT_FISH[NWANT][2] = {{BR, 0}, {UP_ROD, 1}, {UP_SPOON, 1}, {UP_BUCKET, 1}, {UP_ROD, 2}, {UP_PACK, 1}, {UP_ROD, 3}, {UP_SLED, 1}, {UP_AXE, 1}, {BR + 1, 0}, {BR + 2, 0}, {BL, 0}, {BL + 1, 0}, {UP_SLED, 2}, {UP_AXE, 2}, {BR + 3, 0}, {UP_SHED, 1}, {UP_SLED, 3}, {UP_AXE, 3}};

/* The play styles. A new one is one line here; the page and the tool find it by themselves. */
enum { BF_NEED, BF_WOOD, BF_FISH, BF_LINES };   /* what it goes out for: what is short, wood first, fish first, only its baited lines */
enum { TAP_NEVER, TAP_HINT, TAP_ALWAYS };       /* taps A along to work faster: never, once the hint has said so, always */
typedef struct {
    const char *name, *note;
    uint8_t slow, tap, pull;             /* slow to read and react; TAP_; holds UP to pull a fish out */
    uint8_t first, raw, bait;            /* BF_; raw fish to go home with; raw fish it has before one goes on a line, 0 = sets none */
    uint8_t eat_at, eat_fit, eat_to;     /* eats under this much food; ...or under this when a whole meal fits; and stops at this */
    uint8_t tired, rested, stove;        /* goes to rest under this much energy; up again at this; adds logs under this many minutes of fire */
    const uint8_t (*want)[2];
    uint8_t tasks, farm;                 /* does the neighbour's fishing tasks; digs a worm room and feeds it bone meal */
} Style;
static const Style STYLE[] = {
    {"Newcomer", "Reads everything, reacts late, taps along once a hint says so", 1, TAP_HINT, 1, BF_NEED, 5, 3, 45, 0, 75, 18, 90, 120, WANT_NEW, 1, 0},
    {"All-rounder", "Knows the game: taps, pulls, keeps lines out, does what is short", 0, TAP_ALWAYS, 1, BF_NEED, 8, 1, 45, 75, 90, 25, 80, 120, WANT_OLD, 1, 1},
    {"Lumberjack", "Chops as long as a tree stands, fishes when hungry", 0, TAP_ALWAYS, 1, BF_WOOD, 5, 2, 40, 0, 80, 20, 80, 240, WANT_OLD, 0, 0},
    {"Angler", "Lives on the ice, chops only for the fire", 0, TAP_ALWAYS, 1, BF_FISH, 10, 1, 45, 75, 90, 20, 80, 120, WANT_FISH, 1, 1},
    {"Digger", "Every room first, gear later", 0, TAP_ALWAYS, 1, BF_WOOD, 6, 1, 45, 70, 90, 25, 80, 120, WANT_ROOMS, 0, 1},
    {"Line setter", "Jigs only for bait, lives off the baited lines", 0, TAP_ALWAYS, 1, BF_LINES, 3, 1, 45, 0, 85, 25, 80, 120, WANT_FISH, 1, 0},
    {"Hands-free", "Never taps along and never pulls: what hooks itself is dinner", 1, TAP_NEVER, 0, BF_NEED, 8, 3, 45, 0, 80, 18, 90, 120, WANT_NEW, 1, 0},
    {"Careless", "Eats when starving, lets the fire go out, rests when it drops", 1, TAP_HINT, 1, BF_FISH, 8, 0, 1, 0, 40, 3, 50, 0, WANT_NEW, 0, 0},
};
#define NSTYLE ((int)(sizeof STYLE / sizeof STYLE[0]))
static struct {
    const Style *st;
    uint8_t on, task, rest, leave, logs_home, eating, stuffing, homeward;   /* homeward: nothing more to do out here */
    int session, away;            /* s of play before a break, and how long the break is; 0 = no breaks */
    int tasks, pts, earned, was_task; int32_t shop_at;   /* tasks done, points earned; the game minute it may go to the shop again */
    uint32_t task_ms, task_t[NFISH]; uint16_t task_c[NFISH]; uint32_t task_p[NFISH];   /* played ms on this task; and on all done of each kind, how many, and their points */
    uint32_t rng;
    uint32_t mask, down_until, next;   /* the button being tapped, until when, and when the next one may come */
    uint32_t last, seen, pull_at;      /* R.now of the last frame; when the thing to react to showed; when the hands last changed on the reel */
    uint8_t reel;                      /* holding UP on a hooked fish */
    uint32_t played, sess;             /* ms played, and in this session */
    uint32_t cat_ms[NBC];
    int32_t first_t[NBF], first_p[NBF];   /* game minutes into the winter and seconds played, -1 = not yet */
    int32_t skip;                      /* s the page should let pass: the player has put the game away */
    int breaks;
    uint32_t sig, sig_at; int stuck; char stuck_at[64];
    char goal[64];
} bt;

static int brnd(int n) { uint32_t x = bt.rng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; bt.rng = x; return (int)(x % (uint32_t)n); }
static void goal2(const char *a, const char *b) { SB s = sb(bt.goal, sizeof bt.goal); ss(&s, a); ss(&s, b); }
static void goal(const char *a) { goal2(a, ""); }

/* A tap: down for a moment, then a pause, longer for a new player. */
static uint32_t tap(uint32_t mask)
{
    bt.mask = mask;
    bt.down_until = R.now + 80;
    bt.next = bt.down_until + (bt.st->slow ? 450 + brnd(700) : 120 + brnd(120));
    return mask;
}

/* ------------------------------------------------------------------ what there is */
static int hole_free(const Hole *h) { return !h->fish && !hole_resting(h) && on_lake(h->x) && !on_far(h->x); }
/* The neighbour's task: what it is to it, and where the kirp goes for it. */
static int line_fish(int f) { return f == F_PIKE || f == F_BURBOT; }
static int task_can(void)              /* a fish this one knows how to get */
{
    int f = S.task;
    if (!bt.st->tasks || !f || f == F_TROUT || f == F_GRAYLING || f == F_SALMON || f == F_EEL || f == F_ASP) return 0;
    if (line_fish(f)) return bt.st->bait > 0;
    return self_hook(f) || (bt.st->pull && (f != F_ZANDER || bt.st->tap));
}
static int task_todo(void) { return task_can() && task_have() < S.task_left; }
static int bot_dep(void)
{
    if (!task_todo()) return DEP_TOP;
    return S.task == F_WHITEFISH || (S.task == F_PERCH && !bt.st->slow) ? DEP_MID : S.task == F_RUFF || S.task == F_BREAM || S.task == F_ZANDER ? DEP_BOT : DEP_TOP;
}
static int bot_hole(void)              /* the nearest hole to jig in, -1 none */
{
    int b = -1, deep = bot_dep() == DEP_MID;
    for (int i = 0; i < S.nholes; i++) if (hole_free(&S.holes[i]) && (!deep || has_mid(S.holes[i].x)) && (b < 0 || iabs(S.holes[i].x - px()) < iabs(S.holes[b].x - px()))) b = i;
    return b;
}
static int bot_flag(void)
{
    for (int i = 0; i < S.nholes; i++) if (S.holes[i].flag) return i;
    return -1;
}
static int bot_drill_x(void)           /* where a new hole fits, 0 nowhere */
{
    if (drill_room(0) == -1) return 0;
    for (int x = OFS + 700; x < FAR_X - 20; x += 12) {
        int ok = iabs(x - NEIGH_HOLE) >= TUN.hole_gap && (bot_dep() != DEP_MID || has_mid(x));
        for (int i = 0; i < S.nholes; i++) ok &= iabs(S.holes[i].x - x) >= TUN.hole_gap + 6;
        if (ok) return x;
    }
    return 0;
}
static int bot_tree(int kind)          /* the nearest standing tree of a kind (-1 any) you may chop, -1 none */
{
    int b = -1, from = S.under ? HATCH_X : px();
    for (int i = 0; i < NTREES_ALL; i++) {
        int k = tree(i)->kind;
        if (TREE_POS[i].x < OLD_X || TREE_POS[i].x > WOODS_X || tree(i)->left <= 0) continue;
        if ((kind >= 0 && k != kind) || lv(S.wc_xp) < TREE[k].req) continue;
        if (b < 0 || iabs(TREE_POS[i].x - from) < iabs(TREE_POS[b].x - from)) b = i;
    }
    return b;
}
static int points(int units) { return units / FOOD_ONE; }
static int bot_stock(void)             /* the food bar and the fish carried, in points of 100 */
{
    int n = points(S.food);
    for (int i = 0; i < S.npack; i++) n += points(stored_food(S.pack[i].k, S.pack[i].cm));
    return n;
}
static int bot_meal(void)              /* the biggest thing in the pack that can be eaten now, -1 none */
{
    int b = -1;
    for (int i = 0; i < S.npack; i++) {
        int v = food_value(S.pack[i].k, S.pack[i].cm);
        if (v && (b < 0 || v > food_value(S.pack[b].k, S.pack[b].cm))) b = i;
    }
    return b;
}

/* ------------------------------------------------------------------ what it wants next */
static int low_dug(int k) { return *lroom(LR_ALTAR + k) == 1; }
static RoomInfo low_info(int k) { return lroom_info(LR_ALTAR + k); }
static int have_want(int u, int t) { return u >= BL ? low_dug(u - BL) : u >= BR ? S.rooms > u - BR : u == UP_SPOON ? spoon_total() > 0 : tier_of(u) >= t; }
static void want_cost(int u, int need[3], int *bones)
{
    *bones = 0;
    if (u >= BL) { RoomInfo r = low_info(u - BL); need[TR_SPRUCE] = r.spruce; need[TR_PINE] = r.pine; need[TR_BIRCH] = r.birch; return; }
    if (u >= BR) { const RoomInfo *r = &ROOM[u - BR]; need[TR_SPRUCE] = r->spruce; need[TR_PINE] = r->pine; need[TR_BIRCH] = r->birch; return; }
    const Recipe *r = recipe(u);
    need[TR_SPRUCE] = r->spruce + (u == UP_SPOON); need[TR_PINE] = r->pine; need[TR_BIRCH] = r->birch; *bones = r->bones;
}
static int bot_want(void)              /* UP_ or BR + room, -1 nothing left it could have */
{
    for (int i = 0; i < NWANT; i++) {
        const uint8_t *w = bt.st->want[i];
        int need[3], bones, ok = 1;
        if (have_want(w[0], w[1]) || (w[0] < BR && !S.rooms) || (w[0] < BR && !store_dug(w[0]))) continue;
        if (w[0] >= BL ? w[0] > BL && !low_dug(w[0] - BL - 1) : w[0] >= BR && S.rooms != w[0] - BR) continue;
        if (w[0] < BR && w[0] != UP_SPOON && (lv(S.craft_xp) < recipe(w[0])->lv || lv(S.wc_xp) < wood_need(w[0]))) continue;
        want_cost(w[0], need, &bones);
        if (w[0] == UP_AXE && S.bones < bones) continue;   /* so many bones come with the meals: it doesn't eat its winter store for them */
        for (int k = 0; k < 3; k++) if (need[k] && lv(S.wc_xp) < TREE[k].req && room_logs(k) < need[k]) ok = 0;
        if (ok) return w[0];
    }
    for (int k = 0; bt.st->farm && S.rooms >= NROOMS && k < NBL; k++) if (!low_dug(k)) {
        int need[3], bones;
        want_cost(BL + k, need, &bones);
        return lv(S.wc_xp) >= TREE[TR_BIRCH].req || !need[TR_BIRCH] ? BL + k : -1;
    }
    return -1;
}
/* The worm room: worms to take, or bone meal for it; a bag is made when the bones allow */
static int farm_make(void) { return bt.st->farm && S.wroom == 1 && S.bonemeal < FARM_BAGS && !S.wgrow && !S.wbed && S.worms < 2 * TUN.meal_worms && S.bones >= FARM_KEEP + recipe(UP_MEAL)->bones; }
static int farm_go(void) { return bt.st->farm && S.wroom == 1 && (S.wbed > 0 || (S.bonemeal > 0 && S.wgrow < FARM_BAGS * TUN.meal_worms)); }
static int want_kind(int u)            /* the wood it still needs, -1 none */
{
    int need[3], bones;
    if (u < 0) return -1;
    want_cost(u, need, &bones);
    static const uint8_t O[3] = {TR_SPRUCE, TR_PINE, TR_BIRCH};
    for (int i = 0; i < 3; i++) if (room_logs(O[i]) < need[O[i]]) return O[i];
    return -1;
}
static int want_bones(int u) { int need[3], b = 0; if (u >= 0) want_cost(u, need, &b); return S.bones < b; }
static const char *want_name(int u) { return u >= BL ? low_info(u - BL).name : u >= BR ? ROOM[u - BR].name : UP_NAME[u]; }

/* ------------------------------------------------------------------ getting about */
static int want_line(int raw) { return bt.st->bait && raw >= bt.st->bait && bait_kinds() && lines_out() < max_lines(); }

/* The buttons that bring you to x, up (0) or in the bunker (1); 0 once you are there. */
static uint32_t go(int under, int x, int tol)
{
    if (S.under != under) {
        if (iabs(px() - HATCH_X) > 5) return px() < HATCH_X ? BTN_RIGHT : BTN_LEFT;
        return tap(under > S.under ? BTN_DOWN : BTN_UP);
    }
    if (iabs(px() - x) <= tol) return 0;
    return px() < x ? BTN_RIGHT : BTN_LEFT;
}

/* At the neighbour's: give the fish, buy what the points allow, swap what it can't catch. */
static int shop_want(void)             /* the row of what it buys next, -1 nothing now */
{
    static const uint8_t O[] = {LU_JIG, LU_SPOON, SR_LINE, LU_SPINNER, LU_MINNOW};
    if (S.task && !task_can() && S.points >= shop_price(SR_SWAP)) return SR_SWAP;
    for (int i = 0; i < (int)sizeof O; i++) { int p = shop_price(O[i]); if (p >= 0) return S.points >= p + 2 * TUN.task_swap_pts ? O[i] : -1; }   /* it keeps enough for two swaps */
    return -1;
}
static int shop_go(void)               /* worth the walk? */
{
    if (!bt.st->tasks || S.fish_xp <= 0 || S.t < bt.shop_at) return 0;
    return !S.task || task_have() > 0 || (!task_can() && S.points >= shop_price(SR_SWAP));
}
static uint32_t bot_shop(void)
{
    int w = task_have() ? -1 : shop_want(), row = w + 1;
    if (R.shop_open == 2 || (w < 0 && !task_have())) { bt.shop_at = S.t + 2; return tap(BTN_B); }
    goal(w < 0 ? "Giving the neighbour his fish" : w == SR_SWAP ? "Asking for another task" : "Buying from the neighbour");
    if (R.shop_sel != row) return tap(BTN_DOWN);
    return tap(BTN_A);
}

/* ------------------------------------------------------------------ one thing after another */
/* The next button, with the hands free: nothing going on, no tap under way. */
static uint32_t bot_think(void)
{
    uint32_t b;
    /* whatever is open is in the way */
    if (R.code_pop || R.intro || R.char_open || R.menu_open) { goal("Closing the menu"); return tap(BTN_B); }
    if (R.name_open) return tap(BTN_B);
    if (R.info) return tap(BTN_B);
    if (R.nest_pop) { goal("Looking at what it found"); return R.now - R.nest_pop_t < (bt.st->slow ? 2500u : 1100u) ? 0 : tap(BTN_B); }
    if (R.away) { goal("Back again: reading what happened"); return tap(BTN_A); }
    if (S.asleep && (S.energy < 80 * ENERGY_ONE && S.food > 0)) { goal("Sleeping"); return 0; }
    if (S.asleep) return tap(BTN_A);
    if (R.shop_open) return bot_shop();
    if (R.radio_open || R.craft_open == 2) return tap(BTN_B);
    if (R.bait_open) { goal("Choosing the bait"); return tap(BTN_UP); }

    const Style *st = bt.st;
    int food = points(S.food), meal = bot_meal(), raw = raw_count(), en = S.energy / ENERGY_ONE;
    int home = S.under == 1, want = bot_want(), kind = want_kind(want);

    if (meal >= 0 && (food < st->eat_at || (food < st->eat_fit && S.food + food_value(S.pack[meal].k, S.pack[meal].cm) <= FOOD_MAX))) bt.eating = 1;
    if (bt.eating && (meal < 0 || food >= st->eat_to || S.food + food_value(S.pack[meal].k, S.pack[meal].cm) > FOOD_MAX + 5 * FOOD_ONE)) bt.eating = 0;
    /* a full pack, or bones wanted: eat the small ones on a full belly, it always works */
    int room = pack_cap() - S.npack;
    if (!bt.stuffing && meal >= 0 && !raw && (room <= 1 || (home && want_bones(want)))) bt.stuffing = 1;
    if (bt.stuffing && (meal < 0 || (room >= 5 && !want_bones(want)))) bt.stuffing = 0;
    if (!bt.eating && bt.stuffing) for (int i = 0; i < S.npack; i++) {
        int v = food_value(S.pack[i].k, S.pack[i].cm);
        if (v && v < food_value(S.pack[meal].k, S.pack[meal].cm)) meal = i;
    }
    if (bt.eating || bt.stuffing) {
        goal(bt.eating ? "Eating" : want_bones(want) ? "Eating for the bones" : "Eating to make room");
        if (R.craft_open) return tap(BTN_B);
        if (!R.show_pack) return tap(BTN_TIME);
        if (!R.pack_card) return tap(BTN_A);
        if (R.pack_sel != meal) return tap(R.pack_sel < meal ? BTN_RIGHT : BTN_LEFT);
        return tap(BTN_A);
    }
    if (R.show_pack) return tap(BTN_TIME);

    /* tired: sit by the fire, or sleep when it is out */
    if (en < st->tired || (home && en < st->rested - 25)) bt.rest = 1;
    if (en >= st->rested) bt.rest = 0;

    int flag = bot_flag(), full = S.nsled >= sled_cap(), rawgoal = imax(1, imin(st->raw, raw + room));

    if (S.under == 2) {                 /* the lower floor: dig on, take the worms, feed them, and up again */
        if (bt.rest && S.stove <= 0 && !box_total()) { goal("Going to bed, the stove is out"); b = go(2, BED_SPOT, 4); return b ? b : tap(BTN_A); }
        if (want >= BL && kind < 0) {
            goal2("Digging: ", want_name(want));
            b = go(2, low_left(), 3); return b ? b : tap(BTN_A);
        }
        if (farm_go()) { goal(S.wbed ? "Taking the worms" : "Feeding the worms bone meal"); b = go(2, WBED_X + 40, 8); return b ? b : tap(BTN_A); }
        goal("Climbing up"); return go(1, HATCH_X, 5);
    }
    if (home) {
        bt.task = BT_NONE; bt.homeward = 0;
        if (!R.craft_open && box_total() > 0 && (S.stove < st->stove || (S.stove <= 0 && raw) || (box_total() > box_cap() - 10 && S.stove < 1200))) { goal("Feeding the stove"); b = go(1, OFS + 402, 4); return b ? b : tap(BTN_DOWN); }
        if (!R.craft_open && raw && S.stove > 0) { goal("Cooking"); b = go(1, OFS + 402, 4); return b ? b : tap(BTN_A); }
        if (!R.craft_open && !(farm_make() && can_craft(UP_MEAL, 0)) && (farm_go() || (want >= BL && kind < 0))) { goal("Down to the lower floor"); return go(2, HATCH_X, 5); }
        if (want < 0 || want >= BL) {
            if (farm_make() && can_craft(UP_MEAL, 0)) want = UP_MEAL, kind = -1;
        }
        if (want >= 0 && want < BL && !R.craft_open && kind < 0 && !want_bones(want) && (want >= BR || can_craft(want, 0))) {
            goal2(want >= BR ? "Digging: " : "Making: ", want_name(want));
            b = go(1, want >= BR ? bunker_left() + 10 : room_x(RM_SHOP) + 30, 3);
            return b ? b : tap(BTN_A);
        }
        if (R.craft_open) {
            if (want < 0 || want >= BR || !can_craft(want, 0)) return tap(BTN_B);
            int at = 0;
            while (CRAFT_ORDER[at] != want) at++;
            goal2("Making: ", want_name(want));
            if (R.craft_sel != at) return tap(R.craft_sel < at ? BTN_DOWN : BTN_UP);
            return tap(BTN_A);
        }
        if (bt.leave) {                 /* the angler is home: put the game away */
            goal("Putting the game away for a while");
            if ((b = go(1, BENCH_X + 6, 6))) return b;
            bt.skip = bt.away; bt.leave = 0; bt.sess = 0; bt.breaks++;
            bt.next = R.now + 1500;
            return 0;
        }
        if (bt.rest) {
            if (S.stove > 0) { goal("Resting by the stove"); return go(1, BENCH_X + 6, 10); }
            goal("Going to bed, the stove is out"); return go(2, BED_SPOT, 4);
        }
    } else {
        /* a nest by the way */
        for (int i = 0; i < NTREES_ALL && !bt.rest; i++) if (tree(i)->nest && room > 0 && iabs(TREE_POS[i].x - px()) < 60 && zone() == Z_WOODS) {
            goal("Picking up a bird's nest"); b = go(0, TREE_POS[i].x, 6); return b ? b : tap(BTN_A);
        }
        if (flag >= 0 && room > 0 && !bt.rest && !bt.leave && zone() == Z_ICE) {
            goal("A flag is up: pulling the line"); b = go(0, S.holes[flag].x, 6); return b ? b : tap(BTN_A);
        }
        if (zone() == Z_ICE && !bt.rest && shop_go() && (!S.task || !task_can() || task_have() >= S.task_left || bt.leave || bt.homeward || room <= 1)) {
            goal("Going to the neighbour"); b = go(0, NEIGH_X, 6); return b ? b : tap(BTN_A);
        }
        if (bt.rest || full || bt.leave || bt.homeward || (raw >= rawgoal && bt.task == BT_FISH && !(task_todo() && room > 1))) {
            goal(bt.rest ? "Going home, tired" : full ? "Taking the logs home" : bt.leave ? "Going home before a break" : bt.homeward ? "Going home with what there is" : "Taking the fish home");
            return go(1, HATCH_X, 5);
        }
    }

    /* out: wood or fish? */
    int fishable = room > 0 && (flag >= 0 || bot_hole() >= 0 || bot_drill_x()), stock = bot_stock(), t = kind >= 0 ? bot_tree(kind) : -1;
    if (t < 0) t = bot_tree(-1);
    int woody = t >= 0 && !full && (box_total() + S.nsled < box_cap() || (want >= BL && kind >= 0 && tree(t)->kind == kind));   /* a full box: a room takes its logs off the sled, but only what it lacks is worth a place there */
    int heat = S.stove;
    for (int k = 0; k < NTR; k++) heat += *box_of(k) * log_heat(k);
    if (bt.task == BT_NONE || (bt.task == BT_WOOD && !woody) || (bt.task == BT_FISH && !fishable)) {
        int was = bt.task;
        int cold = woody && heat < (st->stove ? 180 : 1), hungry = fishable && stock < (st->first == BF_WOOD ? 40 : 60);
        if (st->first == BF_LINES && flag < 0 && lines_out() >= max_lines() && stock > 25) fishable = 0;
        if (woody && S.stove <= 0 && !box_total()) bt.task = BT_WOOD;      /* no fire and nothing to light it with: raw fish feeds nobody */
        else if (fishable && (hungry || flag >= 0)) bt.task = BT_FISH;
        else if (cold || (woody && (st->first == BF_WOOD || (kind >= 0 && st->first != BF_FISH)))) bt.task = BT_WOOD;
        else if (fishable) bt.task = BT_FISH;
        else bt.task = woody ? BT_WOOD : BT_NONE;
        if (was && !home && (S.nsled || raw)) { bt.homeward = 1; goal("Going home with what there is"); return go(1, HATCH_X, 5); }
    }
    if (bt.task == BT_WOOD) {
        goal2("Off to chop: ", TREE[tree(t)->kind].name);
        b = go(0, TREE_POS[t].x + 10 * chop_side(t), 3);   /* right by it: with a treasure map in the pack A digs any further off */
        return b ? b : tap(BTN_A);
    }
    if (bt.task == BT_FISH) {
        if (flag >= 0) { goal("A flag is up: pulling the line"); b = go(0, S.holes[flag].x, 6); return b ? b : tap(BTN_A); }
        int h = bot_hole();
        if (h < 0) { goal("Drilling a hole"); b = go(0, bot_drill_x(), 3); return b ? b : tap(BTN_A); }
        int line = want_line(raw);
        goal(line ? "Setting a baited line" : "Off to jig");
        b = go(0, S.holes[h].x, 6);
        if (b) return b;
        if (!line && S.bucket && !S.water && !S.sled_water) { goal("Fetching water"); return tap(BTN_A); }
        return tap(line ? BTN_UP : BTN_DOWN);
    }
    goal("Nothing to do: waiting at home");
    return S.stove > 0 ? go(1, BENCH_X + 6, 10) : go(1, HATCH_X, 5);
}

static int tap_along(int tip) { return bt.st->tap == TAP_ALWAYS || (bt.st->tap == TAP_HINT && (S.tips & tip)); }
/* The hands while something goes on: tapping along, reeling in, stopping. */
static uint32_t bot_jig(void)
{
    uint32_t react = bt.st->slow ? 450 : 180;
    if (R.jig_bite == 1) {
        goal(bt.st->pull ? "BITE!" : "BITE! Watching");
        if (!bt.st->pull) return 0;
        if (!bt.seen) bt.seen = R.now;
        bt.reel = 1; bt.pull_at = R.now;
        return R.now - bt.seen < react * 2 ? 0 : BTN_UP;
    }
    bt.seen = 0;
    if (R.jig_bite == 2) {                    /* let go when the meter is high, hold again when it has dropped; a moment late each time */
        int pct = R.pull / (FULL_PULL / 100), hold = bt.reel ? pct < (bt.st->slow ? PULL_HIGH : R.run_dir ? 45 : 62) : pct < 25;
        goal(bt.reel ? "Reeling in" : "Letting it run");
        if (hold == bt.reel) bt.pull_at = R.now;
        else if (R.now - bt.pull_at >= react) { bt.reel = (uint8_t)hold; bt.pull_at = R.now; }
        return bt.reel ? BTN_UP : 0;
    }
    goal("Jigging");
    if (R.now < bt.next) return 0;
    int raw = raw_count(), goalraw = imax(1, imin(bt.st->raw, raw + pack_cap() - S.npack));
    int line = want_line(raw), dep = bot_dep(), full = task_have() && task_have() >= S.task_left && task_can();
    if (dep == DEP_MID && !has_mid(R.jig_x)) return tap(BTN_B);       /* too shallow here for what he wants */
    if (dep != R.jig_dep && (!jig_seen() || R.jig_end - R.jig_start <= JIG_SEEN_S * 1000)) return tap(dep > R.jig_dep ? BTN_DOWN : BTN_UP);
    if (full || (raw >= goalraw && !(task_todo() && pack_cap() - S.npack > 1)) || bt.leave || bot_flag() >= 0 || line || S.energy < bt.st->tired * ENERGY_ONE || (points(S.food) < bt.st->eat_at && bot_meal() >= 0)) return tap(BTN_B);
    if (tap_along(TIP_JIG2) && dep == DEP_MID && S.task == F_WHITEFISH) return 0;      /* it is shy */
    if (tap_along(TIP_JIG2)) { tap(BTN_A); bt.next = R.now + (bt.st->slow ? 520 : 220); return BTN_A; }
    return 0;
}
static uint32_t bot_chop(void)
{
    goal(R.chop >= 0 ? "Chopping" : "Walking on to the next tree");
    if (R.now < bt.next) return 0;
    if (S.energy < bt.st->tired * ENERGY_ONE || bt.leave) return tap(BTN_B);
    if (R.chop >= 0 && tap_along(TIP_CHOP2)) { tap(BTN_A); bt.next = R.now + (bt.st->slow ? 520 : 220); return BTN_A; }
    return 0;
}

/* ------------------------------------------------------------------ keeping count */
static int bot_cat(void)
{
    if (R.sitting || S.asleep) return !bt.rest && bt.task == BT_NONE && !busy() ? BC_WAIT : BC_REST;
    if (R.jig_x || R.act == ACT_LAND || R.act == ACT_DRILL || R.act == ACT_SETLINE || R.act == ACT_WATER) return BC_FISH;
    if (R.chop >= 0) return BC_CHOP;
    if (R.walking || R.chop_to || R.act == ACT_CLIMB_DOWN || R.act == ACT_CLIMB_UP) return BC_WALK;
    if (busy()) return BC_HOME;
    return bt.rest ? BC_REST : BC_THINK;
}
static void bot_count(void)
{
    uint32_t dt = R.now - bt.last;
    bt.last = R.now;
    if (dt > 1000) dt = 0;
    bt.played += dt; bt.sess += dt;
    int cat = bot_cat(), i = 0;
    bt.cat_ms[cat] += dt;
    if (S.task != bt.was_task || S.points > bt.pts) {   /* a new task: the last one was done if it paid */
        int f = bt.was_task;
        if (S.points > bt.pts && f) { bt.tasks++; bt.earned += S.points - bt.pts; bt.task_t[f] += bt.task_ms; bt.task_c[f]++; bt.task_p[f] += (uint32_t)(S.points - bt.pts); }
        bt.was_task = S.task; bt.task_ms = 0;
    }
    bt.pts = S.points;
    if (cat == BC_FISH || cat == BC_WALK) bt.task_ms += dt;
    if (S.under && box_total() > TUN.start_logs) bt.logs_home = 1;
#define BOT_TEST(name, test) if (bt.first_t[i] < 0 && (test)) { bt.first_t[i] = S.t - S.born; bt.first_p[i] = (int32_t)(bt.played / 1000); } i++;
    BOT_FIRSTS(BOT_TEST)
    if (bt.session && !bt.leave && bt.sess >= (uint32_t)bt.session * 1000) bt.leave = 1;
    /* nothing has moved for 5 minutes, and it isn't resting: the bot, or the game, is stuck */
    uint32_t sig = (uint32_t)(px() / 64 + 7919 * S.npack + 104729 * S.nsled + 1299709 * box_total() + 31 * S.bones + 17 * S.nholes + 13 * (S.fish_xp + S.cook_xp + S.wc_xp + S.craft_xp) + 11 * S.misses);
    if (sig != bt.sig || cat == BC_REST || cat == BC_WAIT) { bt.sig = sig; bt.sig_at = R.now; }
    else if (R.now - bt.sig_at > 300000) {
        SB s = sb(bt.stuck_at, sizeof bt.stuck_at); ss(&s, bt.goal);
        bt.stuck++; bt.sig_at = R.now; bt.task = BT_NONE;
    }
}

/* The buttons for this frame. */
DEV_EXPORT(bot_buttons) uint32_t bot_buttons(void)
{
    if (!bt.on) return 0;
    bot_count();
    if (S.dead) { goal("Dead"); bt.on = 0; return 0; }
    if (R.now < bt.down_until) return bt.mask;
    if (R.jig_x && !busy() && !R.show_pack && !R.menu_open) return bot_jig();
    bt.seen = 0;
    if (R.act == ACT_CRAFT && R.act_flag == UP_SPOON && !R.spoon_stop && R.now >= bt.next) return tap(BTN_B);   /* one is enough */
    if (keep_ask()) return tap(BTN_A);          /* a fish in the hand: kept */
    if (busy()) { bt.next = imax((int)bt.next, (int)R.now + (bt.st->slow ? 350 : 60)); return 0; }
    if ((R.chop >= 0 || R.chop_to) && !R.show_pack && !R.nest_pop) return bot_chop();
    if (R.now < bt.next) return 0;
    uint32_t mask = bot_think();
    if (!mask) bt.next = imax((int)bt.next, (int)R.now + 60);     /* nothing to press: no need to think again at once */
    return mask;
}
/* It only sits or sleeps: the page may then play in long frames (the idea is from Carl's werewolf_sim.mjs). */
DEV_EXPORT(bot_idle) int bot_idle(void) { return bt.on && (R.sitting || S.asleep) && !busy() && R.now >= bt.down_until && !R.show_pack && !R.menu_open; }

/* A new winter for the bot. The same numbers and the same clock give the same winter. */
DEV_EXPORT(bot_start) void bot_start(uint32_t seed, int mode, int style, int session_min, int away_min)
{
    mset(&bt, 0, sizeof bt);
    bt.rng = seed * 2654435761u | 1; bt.st = &STYLE[iclamp(style, 0, NSTYLE - 1)]; bt.session = session_min * 60; bt.away = away_min * 60;
    S.rng = bt.rng; S.mode = mode ? 2 : 0; S.second = 0; S.hard_all = S.core = mode == 3; S.tips = 0;   /* 3: hardcore, new_winter keeps it */
    new_winter(plat_unix_time());
    S.hp = (int8_t)hp_max(); R.menu_open = 1; dev_hist_n = 0;
    for (int i = 0; i < NBF; i++) bt.first_t[i] = bt.first_p[i] = -1;
    bt.last = bt.sig_at = R.now; bt.next = R.now + (bt.st->slow ? 2500 : 400);
    bt.on = 1;
    goal("Looking at the menu");
}
DEV_EXPORT(bot_styles) int bot_styles(void) { return NSTYLE; }
DEV_EXPORT(bot_style) const char *bot_style(int i, int note) { const Style *st = &STYLE[iclamp(i, 0, NSTYLE - 1)]; return note ? st->note : st->name; }
DEV_EXPORT(bot_go_on) void bot_go_on(int on) { bt.on = (uint8_t)(on && !S.dead); bt.last = bt.sig_at = R.now; bt.next = R.now + 300; bt.down_until = 0; bt.task = BT_NONE; }
DEV_EXPORT(bot_goal) const char *bot_goal(void) { return bt.goal; }
DEV_EXPORT(bot_skip) int32_t bot_skip(void) { int32_t s = bt.skip; bt.skip = 0; return s; }
DEV_EXPORT(bot_firsts) int bot_firsts(void) { return NBF; }
DEV_EXPORT(bot_first_name) const char *bot_first_name(int i)
{
#define BOT_NAME(name, test) name,
    static const char *const N[NBF] = {BOT_FIRSTS(BOT_NAME)};
    return N[iclamp(i, 0, NBF - 1)];
}
DEV_EXPORT(bot_first) int32_t bot_first(int i, int played) { i = iclamp(i, 0, NBF - 1); return played ? bt.first_p[i] : bt.first_t[i]; }
DEV_EXPORT(bot_cats) int bot_cats(void) { return NBC; }
DEV_EXPORT(bot_cat_name) const char *bot_cat_name(int i) { return BC_NAME[iclamp(i, 0, NBC - 1)]; }
DEV_EXPORT(bot_cat_s) int32_t bot_cat_s(int i) { return (int32_t)(bt.cat_ms[iclamp(i, 0, NBC - 1)] / 1000); }
DEV_EXPORT(bot_info) int32_t bot_info(int what)
{
    switch (what) {
    case 0: return S.dead;
    case 1: return (int32_t)(bt.played / 1000);
    case 2: return bt.stuck;
    case 3: return bt.breaks;
    case 4: return S.t - S.born;
    case 5: return bt.tasks;
    case 6: return bt.earned;
    default: return 0;
    }
}
/* The tasks of kind f done: how many (0), the seconds of fishing and walking they took (1) and what they paid (2) */
DEV_EXPORT(bot_task) int32_t bot_task(int f, int what) { f = iclamp(f, 0, NFISH - 1); return what == 0 ? bt.task_c[f] : what == 1 ? (int32_t)(bt.task_t[f] / 1000) : (int32_t)bt.task_p[f]; }
DEV_EXPORT(bot_stuck_at) const char *bot_stuck_at(void) { return bt.stuck_at; }
/* 0: the frames are not drawn, for playing many winters fast */
DEV_EXPORT(dev_draw) void dev_draw(int on) { dev_nodraw = !on; }
