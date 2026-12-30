/* Kalamees dev build hooks (-DKALAMEES_DEV only; ./build_dev.sh). Included at the end of
 * game.c so it can reach S, R, TUN and the tables. Never part of a device build.
 *
 * Two lists of "knobs" the dashboard (dev/) reads and writes by index:
 *   list 0 = tuning: every TUN field (tune.h), the tree table and the recipe table
 *   list 1 = state:  live fields of the save (food, hearts, XP, logs, tiers...)
 * plus actions (give items, bite now, teleport...), a per-minute history of food,
 * stove and hearts, and snapshot restore that keeps line timers where they were. */
#define DEV_EXPORT(name) __attribute__((export_name(#name)))

typedef struct {
    const char *name, *group, *help;
    void *p;
    uint8_t size, sign;     /* bytes of the field, signed or not */
    int32_t scale;          /* shown value = raw / scale */
    int32_t lo, hi;         /* allowed shown values */
    uint8_t ro;             /* read-only in the dashboard */
} Knob;

#define DEV_MAX_KNOBS 1024
static Knob dev_k[2][DEV_MAX_KNOBS];
static int dev_n[2];
static char dev_pool[6144];
static int dev_pool_n;

static const char *dev_str2(const char *a, const char *b)
{
    char *d = dev_pool + dev_pool_n;
    SB s = sb(d, (int)sizeof dev_pool - dev_pool_n);
    ss(&s, a); ss(&s, b);
    dev_pool_n += s.n + 1;
    return d;
}
static Knob *dev_add(int list, const char *name, const char *group, const char *help, void *p, int size, int sign,
                     int32_t lo, int32_t hi)
{
    if (dev_n[list] >= DEV_MAX_KNOBS) return 0;
    Knob *k = &dev_k[list][dev_n[list]++];
    k->name = name; k->group = group; k->help = help; k->p = p;
    k->size = (uint8_t)size; k->sign = (uint8_t)sign; k->scale = 1; k->lo = lo; k->hi = hi; k->ro = 0;
    return k;
}
#define DEV_FIELD(list, name, group, help, field, sign, lo, hi) \
    dev_add(list, name, group, help, &(field), (int)sizeof(field), sign, lo, hi)

static int32_t dev_raw_get(const Knob *k)
{
    switch (k->size) {
    case 1: return k->sign ? *(int8_t *)k->p : *(uint8_t *)k->p;
    case 2: return k->sign ? *(int16_t *)k->p : *(uint16_t *)k->p;
    default: return *(int32_t *)k->p;
    }
}
static void dev_raw_set(const Knob *k, int32_t v)
{
    switch (k->size) {
    case 1: if (k->sign) *(int8_t *)k->p = (int8_t)v; else *(uint8_t *)k->p = (uint8_t)v; break;
    case 2: if (k->sign) *(int16_t *)k->p = (int16_t)v; else *(uint16_t *)k->p = (uint16_t)v; break;
    default: *(int32_t *)k->p = v; break;
    }
}

static void dev_build(void)
{
    if (dev_n[0]) return;
    /* tuning: tune.h */
#define DEV_TUNE(n, d, g, h) dev_add(0, #n, g, h, &TUN.n, 4, 1, 0, 1000000);
    TUNE_LIST(DEV_TUNE)
#undef DEV_TUNE
    /* tuning: trees (TREE_SPRUCE, TR_BIRCH, TR_PINE order in the table) */
    static const char *const tn[3] = {"spruce", "birch", "pine"};
    for (int i = 0; i < 3; i++) {
        TreeInfo *t = (TreeInfo *)&TREE[i];
        DEV_FIELD(0, dev_str2(tn[i], ".req"), "Trees", "Woodcutting level needed", t->req, 0, 1, 99);
        DEV_FIELD(0, dev_str2(tn[i], ".xp"), "Trees", "Woodcutting XP per log", t->xp, 0, 0, 255);
        DEV_FIELD(0, dev_str2(tn[i], ".heat"), "Trees", "Stove minutes per log", t->heat, 0, 0, 1440);
        DEV_FIELD(0, dev_str2(tn[i], ".lo_ms"), "Trees", "Whole-tree chop time, fastest (ms at the required level)", t->lo_ms, 0, 0, 65535);
        DEV_FIELD(0, dev_str2(tn[i], ".hi_ms"), "Trees", "Whole-tree chop time, slowest (ms at the required level)", t->hi_ms, 0, 0, 65535);
    }
    /* tuning: recipes, item.tier.field */
    static const char *const un[NUP] = {"rod", "sled", "bow", "arrows", "skis", "bucket", [UP_TENT] = "tent", [UP_CORD] = "cord", [UP_LONG] = "longline", [UP_NET] = "net"};
    static const char *const tiers[3] = {".1.", ".2.", ".3."};
    for (int u = 0; u < NUP; u++)
        for (int t = 0; t < 3; t++) {
            Recipe *r = (Recipe *)&RECIPE[u][t];
            const char *base = dev_str2(un[u], tiers[t]);
            DEV_FIELD(0, dev_str2(base, "lv"), "Recipes", "Crafting level needed", r->lv, 0, 1, 99);
            DEV_FIELD(0, dev_str2(base, "spruce"), "Recipes", "Spruce logs", r->spruce, 0, 0, 255);
            DEV_FIELD(0, dev_str2(base, "pine"), "Recipes", "Pine logs", r->pine, 0, 0, 255);
            DEV_FIELD(0, dev_str2(base, "birch"), "Recipes", "Birch logs", r->birch, 0, 0, 255);
            DEV_FIELD(0, dev_str2(base, "bones"), "Recipes", "Bones", r->bones, 0, 0, 255);
            DEV_FIELD(0, dev_str2(base, "xp"), "Recipes", "Crafting XP for making it", r->xp, 0, 0, 255);
        }
    static const char *const an[NAXE] = {"axe.1.", "axe.2.", "axe.3.", "axe.4.", "axe.5."};
    for (int t = 0; t < NAXE; t++) {
        Recipe *r = (Recipe *)&AXE[t];
        DEV_FIELD(0, dev_str2(an[t], "spruce"), "Recipes", "Spruce logs", r->spruce, 0, 0, 255);
        DEV_FIELD(0, dev_str2(an[t], "pine"), "Recipes", "Pine logs", r->pine, 0, 0, 255);
        DEV_FIELD(0, dev_str2(an[t], "birch"), "Recipes", "Birch logs", r->birch, 0, 0, 255);
        DEV_FIELD(0, dev_str2(an[t], "maple"), "Recipes", "Maple logs", r->maple, 0, 0, 255);
        DEV_FIELD(0, dev_str2(an[t], "bones"), "Recipes", "Bones", r->bones, 0, 0, 255);
        DEV_FIELD(0, dev_str2(an[t], "xp"), "Recipes", "Crafting XP for making it", r->xp, 0, 0, 255);
    }

    /* state */
    Knob *k;
    k = DEV_FIELD(1, "food", "Player", "Food, points of 100", S.food, 1, 0, 100); k->scale = FOOD_ONE;
    k = DEV_FIELD(1, "energy", "Player", "Energy, points of 100", S.energy, 1, 0, 100); k->scale = ENERGY_ONE;
    DEV_FIELD(1, "hearts", "Player", "Hearts, 0 = dead at the next minute", S.hp, 1, 0, 5);
    DEV_FIELD(1, "stove", "Player", "Stove heat left (game min)", S.stove, 1, 0, 1000000);
    DEV_FIELD(1, "tmap", "Stuff", "The treasure map carried, 0 = none", S.tmap, 0, 0, NTMAPS);
    DEV_FIELD(1, "axe", "Stuff", "The best axe made, 0..5", S.axe, 0, 0, NAXE);
    DEV_FIELD(1, "hatchet", "Stuff", "Kalev's hatchet: 0 none, 1 got it, 2 in use", S.hatchet, 0, 0, 2);
    DEV_FIELD(1, "mittens", "Stuff", "1 = Kalev's mittens found", S.mittens, 0, 0, 1);
    DEV_FIELD(1, "thermos", "Stuff", "Kalev's thermos: 0 none, 1 full, else 1 + minutes till full", S.thermos, 0, 0, 255);
    DEV_FIELD(1, "tent", "Stuff", "1 = the ice fishing tent is made", S.tent, 0, 0, 1);
    DEV_FIELD(1, "tent_heat", "Player", "Heat left in the far ice tent's stove (min of log heat)", S.tent_heat, 0, 0, 255);
    DEV_FIELD(1, "asleep", "Player", "1 = asleep in bed", S.asleep, 0, 0, 1);
    DEV_FIELD(1, "under", "Player", "1 = in the bunker (use the teleport actions)", S.under, 0, 0, 1)->ro = 1;
    DEV_FIELD(1, "x", "Player", "World x (0..4236)", S.px, 1, 0, WORLD_W)->ro = 1;
    DEV_FIELD(1, "fish_xp", "Skills", "Fishing XP", S.fish_xp, 1, 0, 1000000);
    DEV_FIELD(1, "cook_xp", "Skills", "Cooking XP", S.cook_xp, 1, 0, 1000000);
    DEV_FIELD(1, "wc_xp", "Skills", "Woodcutting XP", S.wc_xp, 1, 0, 1000000);
    DEV_FIELD(1, "craft_xp", "Skills", "Crafting XP", S.craft_xp, 1, 0, 1000000);
    DEV_FIELD(1, "smith_xp", "Skills", "Smithing XP", S.smith_xp, 1, 0, 1000000);
    DEV_FIELD(1, "box_spruce", "Stuff", "Spruce logs in the box", S.box[TR_SPRUCE], 0, 0, 999);
    DEV_FIELD(1, "box_pine", "Stuff", "Pine logs in the box", S.box[TR_PINE], 0, 0, 999);
    DEV_FIELD(1, "box_birch", "Stuff", "Birch logs in the box", S.box[TR_BIRCH], 0, 0, 999);
    DEV_FIELD(1, "box_maple", "Stuff", "Maple logs in the box", S.box_maple, 0, 0, 999);
    DEV_FIELD(1, "water", "Stuff", "Water in the bucket at home (quarters)", S.water, 0, 0, 12);
    DEV_FIELD(1, "bones", "Stuff", "Bones", S.bones, 0, 0, 9999);
    DEV_FIELD(1, "werewolf", "Stuff", "The werewolf: 0 in its burrow, 1 lured out, 2 dead, 3 back again", S.were, 0, 0, 3);
    DEV_FIELD(1, "wolf_head", "Stuff", "The werewolf's head: 0 none, 1 got it, 2 wearing it", S.wolf_head, 0, 0, 2);
    DEV_FIELD(1, "were_hits", "Stuff", "Silver arrows in the werewolf", S.were_hits, 0, 0, 99);
    DEV_FIELD(1, "net_min", "Stuff", "Net: 0 not made, else 1 + minutes it has fished between its two holes", S.net_min, 0, 0, 65535);
    DEV_FIELD(1, "long_min", "Stuff", "Longline: 0 not made, else 1 + minutes it has fished between its two holes", S.long_min, 0, 0, 65535);
    DEV_FIELD(1, "fibres", "Stuff", "Fibres for cord", S.fibres, 0, 0, 99);
    DEV_FIELD(1, "cord", "Stuff", "Cord at home", S.cord, 0, 0, 99);
    DEV_FIELD(1, "worms", "Stuff", "Worms for the kirp", S.worms, 0, 0, 99);
    DEV_FIELD(1, "fat", "Stuff", "Fat ones among them", S.fat, 0, 0, 999);
    DEV_FIELD(1, "bonemeal", "Stuff", "Bags of bone meal carried", S.bonemeal, 0, 0, 99);
    DEV_FIELD(1, "cat_fed", "Stuff", "Fish given to the wild cat", S.cat_fed, 0, 0, 9);
    DEV_FIELD(1, "cat_home", "Stuff", "Cat lives in the bunker (0/1)", S.cat_home, 0, 0, 1);
    DEV_FIELD(1, "rooms", "Stuff", "Bunker rooms dug: 0 none, 1 workshop, 2 +woodshed, 3 +fish cellar, 4 +puskar room", S.rooms, 0, 0, NROOMS);
    DEV_FIELD(1, "dig_until", "Stuff", "Game minute the room being dug is ready (0 = not digging)", S.dig_until, 1, 0, 1000000000);
    DEV_FIELD(1, "cellar", "Stuff", "Items in the fish cellar", S.ncellar, 0, 0, MAX_CELLAR)->ro = 1;
    DEV_FIELD(1, "drying", "Stuff", "Fish on the lines over the stove", S.ndry, 0, 0, MAX_DRY)->ro = 1;
    DEV_FIELD(1, "smoking", "Stuff", "Fish on the smoke sauna's lines", S.nsmoke, 0, 0, MAX_SMOKE)->ro = 1;
    DEV_FIELD(1, "sled", "Stuff", "Logs on the sled (use the sled action to fill)", S.nsled, 0, 0, MAX_SLED)->ro = 1;
    DEV_FIELD(1, "pack", "Stuff", "Items in the pack", S.npack, 0, 0, MAX_PACK)->ro = 1;
    DEV_FIELD(1, "tier_rod", "Gear", "Rod tier 0..3", S.tier[UP_ROD], 0, 0, 3);
    DEV_FIELD(1, "tier_sled", "Gear", "Sled tier 0..4", S.tier[UP_SLED], 0, 0, 4);
    DEV_FIELD(1, "bow", "Gear", "Bow: 1 spruce, 2 maple", S.tier[UP_BOW], 0, 0, 2);
    DEV_FIELD(1, "arrows", "Gear", "Arrows carried", S.arrows, 0, 0, 99);
    DEV_FIELD(1, "silver_arrows", "Gear", "How many of the arrows have silver tips", S.sil_arrows, 0, 0, 99);
    DEV_FIELD(1, "arrow_bundles", "Gear", "Places where arrows lie to be picked up", S.nlying, 0, 0, 24);
    DEV_FIELD(1, "bear_bait", "Gear", "Raw fish laid before the cave bear's den; 3 = it is out", S.bear_bait, 0, 0, 9);
    DEV_FIELD(1, "stuck_bear", "Gear", "Arrows stuck in the bear", S.stuck[0], 0, 0, 99);
    DEV_FIELD(1, "stuck_wolf", "Gear", "Arrows stuck in the wolf", S.stuck[1], 0, 0, 99);
    DEV_FIELD(1, "stuck_fox", "Gear", "Arrows stuck in the fox", S.stuck[2], 0, 0, 99);
    DEV_FIELD(1, "lures", "Gear", "Neighbours' goods, add up: 1 red spoon, 2 bloodworm jig, 4 silver minnow, 8 gold spinner, 16 salmon fly, 32 salmon bait, 64 ski wax, 128 wool socks", S.lures, 0, 0, 255);
    DEV_FIELD(1, "points", "Gear", "The neighbour's points", S.points, 0, 0, 9999);
    DEV_FIELD(1, "line", "Gear", "Strong line tier 0..3", S.line, 0, 0, 3);
    DEV_FIELD(1, "task", "Gear", "The neighbour's task: the kind of fish (F_), 0 = none yet", S.task, 0, 0, NFISH - 1)->ro = 1;
    DEV_FIELD(1, "task_left", "Gear", "...how many still to bring", S.task_left, 0, 0, 99)->ro = 1;
    DEV_FIELD(1, "skis", "Gear", "Skis made (0/1)", S.skis, 0, 0, 1);
    DEV_FIELD(1, "ore", "Stuff", "Silver ore carried", S.ore, 0, 0, 99);
    DEV_FIELD(1, "iron", "Stuff", "Bog iron carried", S.iron, 0, 0, 999);
    DEV_FIELD(1, "ore_bin", "Stuff", "Bog iron in the smithy's basket", S.ore_bin, 0, 0, 999);
    DEV_FIELD(1, "bars", "Stuff", "Iron, smelted", S.bars, 0, 0, 999);
    DEV_FIELD(1, "iron_heads", "Stuff", "Iron arrowheads", S.iron_heads, 0, 0, 99);
    DEV_FIELD(1, "forged.auger", "Gear", "Ice auger (1 = forged)", S.auger, 0, 0, 1);
    DEV_FIELD(1, "forged.spade", "Gear", "Iron spade (1 = forged)", S.spade, 0, 0, 1);
    DEV_FIELD(1, "forged.plate", "Gear", "Stove plate (1 = forged)", S.plate, 0, 0, 1);
    DEV_FIELD(1, "silver", "Stuff", "Smelted silver at home", S.silver, 0, 0, 99);
    DEV_FIELD(1, "game_min", "Winter", "Game minutes since the epoch (DAY = t/1440 + 1)", S.t, 1, 0, 0x7fffffff)->ro = 1;
    DEV_FIELD(1, "born", "Winter", "Game minute this winter started", S.born, 1, 0, 0x7fffffff)->ro = 1;
    DEV_FIELD(1, "record", "Winter", "Best winter (game min)", S.record, 1, 0, 0x7fffffff);
    DEV_FIELD(1, "caught_perch", "Winter", "Perch caught this winter", S.caught_perch, 0, 0, 65535);
    DEV_FIELD(1, "caught_pike", "Winter", "Pike caught this winter", S.caught_pike, 0, 0, 65535);
    DEV_FIELD(1, "caught_trout", "Winter", "Trout caught this winter", S.caught_trout, 0, 0, 65535);
    DEV_FIELD(1, "caught_roach", "Winter", "Roach caught this winter", S.caught_roach, 0, 0, 65535);
    DEV_FIELD(1, "caught_burbot", "Winter", "Burbot caught this winter", S.caught_burbot, 0, 0, 65535);
    DEV_FIELD(1, "caught_ruff", "Winter", "Ruff (kiisk) caught this winter", S.caught_ruff, 0, 0, 65535);
    DEV_FIELD(1, "caught_bream", "Winter", "Bream (latikas) caught this winter", S.caught_bream, 0, 0, 65535);
    DEV_FIELD(1, "caught_zander", "Winter", "Zander (koha) caught this winter", S.caught_zander, 0, 0, 65535);
    DEV_FIELD(1, "caught_grayling", "Winter", "Grayling (harjus) caught this winter", S.caught_grayling, 0, 0, 65535);
    DEV_FIELD(1, "caught_ide", "Winter", "Ide (säinas) caught this winter", S.caught_black[0], 0, 0, 65535);
    DEV_FIELD(1, "caught_asp", "Winter", "Asp (tõugjas) caught this winter", S.caught_black[1], 0, 0, 65535);
    DEV_FIELD(1, "caught_eel", "Winter", "Eel (angerjas) caught this winter", S.caught_deep[0], 0, 0, 65535);
    DEV_FIELD(1, "caught_wels", "Winter", "Wels (säga) caught this winter", S.caught_deep[1], 0, 0, 65535);
    DEV_FIELD(1, "caught_whitefish", "Winter", "Whitefish (siig) caught this winter", S.caught_whitefish, 0, 0, 65535);
    DEV_FIELD(1, "respect", "Winter", "Undersized fish let go (kept across winters, in the hiscores)", S.respect, 0, 0, 65535);
    DEV_FIELD(1, "thanks", "Winter", "Fish still to come with nature's thanks (bigger)", S.thanks, 0, 0, 255);
    DEV_FIELD(1, "second", "Winter", "Second chance used this winter", S.second, 0, 0, 1);
    DEV_FIELD(1, "potatoes", "Winter", "Raw (seed) potatoes", S.potatoes, 0, 0, 999);
    DEV_FIELD(1, "baked", "Winter", "Baked potatoes", S.baked, 0, 0, 999);
    DEV_FIELD(1, "puskar", "Winter", "Bottles of puskar carried (A on its card in the pack drinks one)", S.puskar, 0, 0, 99);
    DEV_FIELD(1, "fangs", "Winter", "Werewolf's fangs", S.fangs, 0, 0, 99);
    DEV_FIELD(1, "bunker.aquarium", "Winter", "Aquarium room (1 = dug)", S.aqua, 0, 0, 1);
    DEV_FIELD(1, "bunker.altar", "Winter", "Bone altar (1 = dug)", S.altar, 0, 0, 1);
    DEV_FIELD(1, "bunker.sauna_room", "Winter", "Smoke sauna (1 = dug, needs the altar)", S.sroom, 0, 0, 1);
    DEV_FIELD(1, "bunker.sauna", "Winter", "Smoke sauna hot (min left)", S.sauna, 0, 0, 255);
    DEV_FIELD(1, "bunker.worms", "Winter", "Worm room (1 = dug, needs the sauna)", S.wroom, 0, 0, 1);
    DEV_FIELD(1, "bunker.smithy", "Winter", "Smithy (1 = dug, needs the worm room)", S.smithy, 0, 0, 1);
    DEV_FIELD(1, "worm_bed", "Winter", "Worms grown in the worm bed", S.wbed, 0, 0, 99);
    DEV_FIELD(1, "worm_feed", "Winter", "Worms still to grow from the bones in the bed", S.wgrow, 0, 0, 99);
    for (int i = 0; i < NLEG; i++) DEV_FIELD(1, dev_str2("tank.", LEG_NAME[i]), "Winter", "Legendary fish in the aquarium: 0 none, 1 just let in, +1 for every worm, 11 full-grown", S.tank[i], 0, 0, 100);
    DEV_FIELD(1, "legends_free", "Winter", "Legendary fish let go, add up: 1 perch, 2 roach, 4 ruff, 8 bream, 16 trout, 32 grayling", S.freed, 0, 0, 63);
    DEV_FIELD(1, "holes", "Winter", "Holes in the ice", S.nholes, 0, 0, MAX_HOLES)->ro = 1;
    DEV_FIELD(1, "tips", "Winter", "First-run hints seen (bits; 0 = show all again)", S.tips, 0, 0, 65535);
}

DEV_EXPORT(dev_count) int dev_count(int list) { dev_build(); return dev_n[list & 1]; }
DEV_EXPORT(dev_name) const char *dev_name(int list, int i) { return dev_k[list & 1][i].name; }
DEV_EXPORT(dev_group) const char *dev_group(int list, int i) { return dev_k[list & 1][i].group; }
DEV_EXPORT(dev_help) const char *dev_help(int list, int i) { return dev_k[list & 1][i].help; }
DEV_EXPORT(dev_lo) int32_t dev_lo(int list, int i) { return dev_k[list & 1][i].lo; }
DEV_EXPORT(dev_hi) int32_t dev_hi(int list, int i) { return dev_k[list & 1][i].hi; }
DEV_EXPORT(dev_ro) int dev_ro(int list, int i) { return dev_k[list & 1][i].ro; }
DEV_EXPORT(dev_get) int32_t dev_get(int list, int i)
{
    const Knob *k = &dev_k[list & 1][i];
    return dev_raw_get(k) / k->scale;
}
DEV_EXPORT(dev_set) void dev_set(int list, int i, int32_t v)
{
    const Knob *k = &dev_k[list & 1][i];
    if (k->ro) return;
    dev_raw_set(k, iclamp(v, k->lo, k->hi) * k->scale);
    if (list == 1) { S.dead = S.hp <= 0 && S.dead; R.dirty = 1; }
}

/* Current message line (R.msg) and a few live readouts that are not save fields. */
DEV_EXPORT(dev_msg) const char *dev_msg(void) { return R.msg; }
DEV_EXPORT(dev_info) int32_t dev_info(int what)
{
    switch (what) {
    case 0: return S.dead;
    case 1: return zone();
    case 2: return lv(S.fish_xp);
    case 3: return lv(S.cook_xp);
    case 4: return lv(S.wc_xp);
    case 5: return lv(S.craft_xp);
    case 6: return max_lines();
    case 7: return lines_out();
    case 8: return wait_pct();
    case 9: return burn_pct();
    case 10: return sled_cap();
    case 11: return food_rate();
    case 12: return S.t - S.born;
    case 13: return R.jig_x ? (int32_t)(R.jig_end - R.now) / 1000 : -1;
    case 14: return px();
    case 15: return lv(S.smith_xp);
    default: return 0;
    }
}
/* Holes: x, kind on the line (0 none, 1 perch, 2 pike), flag, seconds to the bite, catches. */
DEV_EXPORT(dev_hole) int32_t dev_hole(int i, int what)
{
    if (i < 0 || i >= S.nholes) return 0;
    Hole *h = &S.holes[i];
    switch (what) {
    case 0: return h->x;
    case 1: return h->fish;
    case 2: return h->flag;
    case 3: return h->fish ? (int32_t)(h->ready_s - R.now_s) : 0;
    case 4: return h->catches;
    case 5: return h->empty && S.t < h->empty ? h->empty - S.t : 0;
    case 6: return h->kfish;            /* the F_ kind waiting for the kirp, 0 none */
    case 7: return h->kleg;
    default: return 0;
    }
}
/* Pack contents: item kind (IT_PR 1, IT_PC 2, IT_KR 3, IT_KC 4, IT_B 5, IT_PS 6, IT_KS 7, IT_TR 8, IT_TC 9, IT_TS 10, IT_RR 11, IT_RC 12, IT_RS 13, IT_LR 14, IT_LC 15, IT_LS 16, IT_UR 17.. ruff, IT_ER 20.. bream, IT_ZR 23.. zander, IT_GR 26.. grayling, IT_AR 29.. salmon, IT_WR 32.. whitefish) and age (game min). */
DEV_EXPORT(dev_item) int32_t dev_item(int i, int what)
{
    if (i < 0 || i >= S.npack) return 0;
    return what ? S.t - S.pack[i].made : S.pack[i].k;
}

static void dev_teleport(int x, int under)
{
    R.act = ACT_NONE; R.chop = -1; R.jig_x = 0; R.walking = 0; R.craft_open = 0; R.show_pack = 0;
    S.asleep = 0;
    S.under = (uint8_t)under;
    set_px(under ? iclamp(x, bunker_left() + 8, OFS + 505) : iclamp(x, 12, WORLD_W - 12));
}

/* Actions. Return 1 if done. */
enum {
    DA_GIVE, DA_BITE_NOW, DA_TREES_BACK, DA_NEW_WINTER, DA_KILL, DA_REVIVE, DA_FILL_STOVE, DA_GOTO, DA_GOTO_BUNKER,
    DA_MAX_SKILLS, DA_CLEAR_PACK, DA_RESET_TIPS, DA_FILL_SLED, DA_JIG_NOW, DA_ALL_GEAR, DA_STARVE, DA_CLEAR_HOLES,
    DA_UNFISH_HOLES, DA_SET_LEVEL, DA_PLACE, DA_GAME_BACK, DA_MAP, DA_MAP_NEST, DA_BOTTLE,
    DA_MAX_ROOMS, DA_MAX_GEAR, DA_STOCK, DA_FULL
};
DEV_EXPORT(dev_action) int dev_action(int a, int arg, int arg2)
{
    R.dirty = 1;
    switch (a) {
    case DA_GIVE:
        if (arg < IT_PR || arg >= NITEMS || S.npack >= pack_cap()) return 0;
        add_item((uint8_t)arg);
        return 1;
    case DA_BITE_NOW:
        for (int i = 0; i < S.nholes; i++) if (S.holes[i].fish && S.holes[i].fish < F_NET && !S.holes[i].flag) S.holes[i].ready_s = R.now_s;   /* the net never bites */
        return 1;
    case DA_TREES_BACK:
        for (int i = 0; i < NTREES_ALL; i++) tree(i)->left = (int8_t)tree_logs(tree(i)->kind);
        return 1;
    case DA_NEW_WINTER: new_winter(plat_unix_time()); return 1;
    case DA_KILL: S.hp = 0; S.dead = 1; S.record = imax(S.record, S.t - S.born); R.act = ACT_NONE; R.chop = -1; return 1;
    case DA_REVIVE: S.dead = 0; S.hp = 5; S.food = imax(S.food, 50 * FOOD_ONE); S.starve_acc = 0; return 1;
    case DA_FILL_STOVE: S.stove = STOVE_MAX; return 1;
    case DA_GOTO: dev_teleport(arg, 0); return 1;
    case DA_GOTO_BUNKER: dev_teleport(arg ? arg : HATCH_X, 1); return 1;
    case DA_MAX_SKILLS: {
        int32_t xp = LVL_XP * (TUN.max_lvl - 1) * (TUN.max_lvl - 1);
        S.fish_xp = S.cook_xp = S.wc_xp = S.craft_xp = S.smith_xp = xp;
        return 1;
    }
    case DA_SET_LEVEL: {               /* arg: 0 fishing, 1 cooking, 2 woodcut, 3 crafting, 4 smithing; arg2: level */
        int32_t l = iclamp(arg2, 1, TUN.max_lvl), xp = LVL_XP * (l - 1) * (l - 1);
        int32_t *f[5] = {&S.fish_xp, &S.cook_xp, &S.wc_xp, &S.craft_xp, &S.smith_xp};
        if (arg < 0 || arg > 4) return 0;
        *f[arg] = xp;
        return 1;
    }
    case DA_CLEAR_PACK: S.npack = 0; return 1;
    case DA_RESET_TIPS: S.tips = 0; return 1;
    case DA_FILL_SLED:
        while (S.nsled < sled_cap()) S.sled[S.nsled++] = (uint8_t)iclamp(arg, 0, 2);
        return 1;
    case DA_JIG_NOW: if (!R.jig_x) return 0; R.jig_end = R.now; return 1;
    case DA_ALL_GEAR: S.tier[UP_ROD] = S.tier[UP_SLED] = 3; S.tier[UP_BOW] = 1; S.arrows = 20; return 1;
    case DA_STARVE: S.food = 0; return 1;
    case DA_CLEAR_HOLES: S.nholes = 0; R.act_hole = -1; R.jig_x = 0; return 1;
    case DA_UNFISH_HOLES: for (int i = 0; i < S.nholes; i++) { S.holes[i].empty = 0; S.holes[i].catches = 0; } return 1;
    case DA_PLACE: {                   /* the staging page's teleports, in the order of its PLACES list */
        static const struct { int16_t x; uint8_t under; } P[] = {
            {HATCH_X, 1}, {OFS + 700, 0}, {FAR_X + 120, 0}, {RIVER_X + 160, 0}, {WOLF_HOME - 170, 0}, {CAVE_X, 1}, {SAUNA_SEAT - 16, 2}, {PLOT_X[0] - 20, 0}, {WBED_X + 59, 2}, {TANK_X0 - 6, 2}, {BLACK_ICE0 + 100, 0}, {SMITH_X + 48, 2}};
        if (arg < 0 || arg >= (int)(sizeof P / sizeof P[0]) || (P[arg].under == 2 && (P[arg].x > LOW_X ? S.aqua != 1 : P[arg].x < WORMS_X ? !at_smith(P[arg].x) : P[arg].x < SAUNA_X ? !at_worms() : S.altar != 1 || S.sroom != 1))) return 0;
        dev_teleport(P[arg].x, 0);
        S.under = P[arg].under; set_px(P[arg].x);
        return 1;
    }
    case DA_GAME_BACK:                 /* hares, fox, wolf, bear, the silver veins and the bog iron are back */
        for (int i = 0; i < NHARES; i++) S.hare_dead[i] = imin(S.hare_dead[i], S.t - 100000);
        S.fox_dead = S.wolf_dead = S.bear_dead = S.t - 100000;
        S.were = S.were_hits = 0;
        S.willow_wait = 0; mset(S.iron_wait, 0, sizeof S.iron_wait); S.ore_out = 0; S.ore_used = 0; S.worm_out = 0; S.worm_used = 0;
        return 1;
    case DA_MAP:                       /* a treasure map in the pack; again: the next place's */
        if (!S.tmap && S.npack >= pack_cap()) return 0;
        S.tmap = (uint8_t)(S.tmap % NTMAPS + 1);
        return 1;
    case DA_MAP_NEST: {                /* a bird's nest with a treasure map in it by the nearest tree, and you there */
        int n = 0;
        for (int i = 1; i < NTREES_ALL; i++) if (iabs(TREE_POS[i].x - px()) < iabs(TREE_POS[n].x - px())) n = i;
        S.tmap = 0;                    /* a nest has none while you carry one */
        tree(n)->nest = (uint8_t)iclamp(TUN.nest_min + 1, 1, 255); R.nest_map = (uint8_t)(n + 1);
        dev_teleport(TREE_POS[n].x, 0);
        return 1;
    }
    case DA_BOTTLE:                    /* the next bite on the kirp is a bottle: arg 1 with a message, 2 with a treasure map */
        if (arg == 2) S.tmap = 0;
        R.bottle_next = (uint8_t)iclamp(arg, 1, 2);
        if (R.jig_x) R.jig_end = R.now;
        return 1;
    case DA_MAX_ROOMS:                 /* both floors all dug */
        S.rooms = NROOMS; S.dig_until = 0;
        S.radio = S.aqua = S.altar = S.sroom = S.wroom = S.smithy = 1;
        return 1;
    case DA_MAX_GEAR:                  /* everything the workbench and the two neighbours have, at its last tier */
        S.tier[UP_ROD] = (uint8_t)tier_max(UP_ROD); S.tier[UP_SLED] = NSLED; S.tier[UP_BOW] = (uint8_t)tier_max(UP_BOW);
        S.bucket = (uint8_t)tier_max(UP_BUCKET); S.pack_tier = (uint8_t)tier_max(UP_PACK); S.still_tier = (uint8_t)tier_max(UP_STILL);
        S.cellar_tier = (uint8_t)tier_max(UP_CELLAR); S.shed_tier = (uint8_t)tier_max(UP_SHED);
        S.skis = S.tent = S.auger = S.spade = S.plate = 1; tent_ice(); S.axe = NAXE;
        S.arrows = (uint8_t)imax(S.arrows, 40); S.sil_arrows = (uint8_t)imax(S.sil_arrows, 20); S.iron_heads = (uint8_t)imax(S.iron_heads, 40);
        S.lures = 255;
        return 1;
    case DA_STOCK: {                   /* the box full, a quarter of each wood, and plenty of the rest */
        int n = box_cap() / NTR;
        for (int i = 0; i < NTR; i++) *box_of(i) = (uint16_t)imax(*box_of(i), n);
        S.bones = (uint16_t)imax(S.bones, 200); S.potatoes = (uint16_t)imax(S.potatoes, 30); S.baked = (uint16_t)imax(S.baked, 10);
        S.silver = (uint8_t)imax(S.silver, 30); S.bars = (uint16_t)imax(S.bars, 30); S.ore_bin = (uint16_t)imax(S.ore_bin, 30); S.worms = (uint8_t)imax(S.worms, 20); S.puskar = (uint8_t)imax(S.puskar, 5);
        S.water = (uint8_t)water_cap();
        return 1;
    }
    case DA_FULL:                      /* fed, rested, whole and warm */
        S.dead = 0; S.hp = (int8_t)hp_max(); S.food = FOOD_MAX; S.energy = ENERGY_MAX; S.starve_acc = 0; S.stove = STOVE_MAX;
        return 1;
    default: return 0;
    }
}

/* History: one sample per simulated game minute (also during catch-up after a skip).
 * Ring of DEV_HIST samples, 3 words each: game minute, food (hundredths of a point),
 * stove minutes << 8 | hearts. */
#define DEV_HIST 16384
static int32_t dev_hist[DEV_HIST * 3];
static uint32_t dev_hist_n;
static void dev_sample(void)
{
    int32_t *p = &dev_hist[(dev_hist_n % DEV_HIST) * 3];
    p[0] = S.t;
    p[1] = S.food / (FOOD_ONE / 100);
    p[2] = (imin(S.stove, 0x7fffff) << 8) | (uint8_t)imax(0, S.hp);
    dev_hist_n++;
}
DEV_EXPORT(dev_hist_ptr) int32_t *dev_hist_ptr(void) { return dev_hist; }
DEV_EXPORT(dev_hist_count) uint32_t dev_hist_count(void) { return dev_hist_n; }
DEV_EXPORT(dev_hist_cap) uint32_t dev_hist_cap(void) { return DEV_HIST; }
DEV_EXPORT(dev_hist_clear) void dev_hist_clear(void) { dev_hist_n = 0; }

/* Snapshot restore: load the save blob the page put back in storage, then move the
 * device clock and every line timer forward by the time since the snapshot, so the
 * winter continues as it was instead of catching up on the gap. */
DEV_EXPORT(dev_restore) int dev_restore(void)
{
    if (!load_save()) return 0;
    int64_t d = plat_unix_time() - S.clock;
    S.clock += d;
    for (int i = 0; i < S.nholes; i++) if (S.holes[i].fish < F_NET) S.holes[i].ready_s += d;
    R.pxf = S.px << 8;                  /* save_now() writes the position from R */
    save_now();
    game_init();
    return 1;
}
DEV_EXPORT(dev_save_now) void dev_save_now(void) { save_now(); }

#include "bot.inc"      /* a bot that plays the early game (dev/bot.html, tools/bot.mjs) */
