/* Old saves: every save in tests/saves/ was written by that version's own game.c (tests/make_save.sh), and today's
 * must load it with everything still there. Also: saving and loading again changes nothing, and what is no save is refused. */
#include "../src/game.c"
#include "mock.h"
#include HAVE_H

static int bad, checks, from;
static char have[8192];   /* this version's line of fields.txt */

/* How many places of a field the save has, 0 = the field came later. */
static int count(const char *name)
{
    size_t n = strlen(name);
    for (const char *p = have; (p = strstr(p, name)); p += n)
        if (p[-1] == ' ') {
            if (p[n] == ' ' || p[n] == '\n') return 1;
            if (p[n] == '[') return atoi(p + n + 1);
        }
    return 0;
}
static void check(const char *name, int i, long long is, long long want)
{
    checks++;
    if (is == want) return;
    bad++;
    printf("v%d: %s[%d] is %lld, should be %lld\n", from, name, i, is, want);
}
/* What migrate() changes on purpose. */
static long long moved(const char *name, int i, long long v)
{
    if (!strcmp(name, "bones") && from < 19 && count("bonemeal")) return v + 7;   /* bone meal became bones */
    if (!strcmp(name, "bonemeal") && from < 19) return 0;
    if (!strcmp(name, "tier") && from < 22 && (i == UP_BOW || i == UP_ARROWS)) return 0;   /* were other upgrades */
    if (!strcmp(name, "mode") && v == 1) return 0;            /* the easy winter is gone (Dec 30) */
    if (!strcmp(name, "tampered") && from < 36) return 0;
    if (!strcmp(name, "sil_kirp")) return 0;                  /* the silver kirp is gone, its silver came back */
    if (!strcmp(name, "silver") && count("sil_kirp")) return v + 3;
    if (!strcmp(name, "worm_used") && from < 49) return 0;   /* became heap */
    return v;
}
#define PUT(name, n, at, v) check(name, n, (long long)(at), (long long)(v))
#define HAS(name) count(name)
#include "save_state.h"

static int load(int v)
{
    char path[64];
    snprintf(path, sizeof path, "tests/saves/v%d.sav", v);
    memset(&S, 0, sizeof S); memset(&R, 0, sizeof R);
    from = v;
    return m_file(path) && load_save();
}

static void test_version(int v)
{
    if (!load(v)) { printf("v%d: does not load\n", v); bad++; return; }
#define F(f, val) if (count(#f)) check(#f, 0, (long long)S.f, moved(#f, 0, (long long)(val)));
#define A(f, val) for (int i = 0; i < count(#f); i++) check(#f, i, (long long)S.f[i], moved(#f, i, (long long)(val)));
    FIELDS
    check("version", 0, S.version, SAVE_VERSION); check("size", 0, S.size, sizeof S);
    check("px", 0, S.px, HATCH_X);
    check("nsled", 0, S.nsled, count("sled"));
    check("npack", 0, S.npack, count("pack"));
    for (int i = 0; i < S.npack; i++) put_item("pack", i, &S.pack[i], 8900);
    check("nholes", 0, S.nholes, 3);
    for (int i = 0; i < S.nholes; i++) put_hole(i, &S.holes[i]);
    check("ncellar", 0, S.ncellar, count("cellar"));
    for (int i = 0; i < S.ncellar; i++) put_item("cellar", i, &S.cellar[i], 100);
    for (int i = 0; i < count("plots"); i++) check("plots", i, S.plots[i].planted, 7000 + i);
    for (int i = 0; i < count("trees"); i++) put_tree("trees", i, &S.trees[i]);
    for (int i = 1; i < count("trees_w"); i++) if (from >= 27 || i < 2 || i > 3) put_tree("trees_w", i, &S.trees_w[i]);   /* 0: unused now, 2 and 3 were moved in v27 */
    for (int i = 0; i < count("trees_w2"); i++) put_tree("trees_w2", i, &S.trees_w2[i]);
    for (int i = 1; i < count("trees_m"); i++) put_tree("trees_m", i, &S.trees_m[i]);
    check("nlying", 0, S.nlying, count("lying"));
    for (int i = 0; i < S.nlying; i++) { check("lying.at", i, S.lying[i].at, HATCH_X - 100 + i); check("lying.n", i, S.lying[i].n, 2); check("lying.sil", i, S.lying[i].sil, 1); }
    for (int i = 0; i < count("spoon"); i++) check("spoon", i, S.spoon[i / 4][i % 4], i + 1);
    check("ndry", 0, S.ndry, count("dry"));
    for (int i = 0; i < S.ndry; i++) put_item("dry", i, &S.dry[i], 200);
    check("nsmoke", 0, S.nsmoke, count("smoke"));
    for (int i = 0; i < S.nsmoke; i++) put_item("smoke", i, &S.smoke[i], 200);

    /* what the save didn't have yet */
    for (int i = 0; i < NTREES_ALL; i++) {
        check("tree kind", i, tree(i)->kind, TREE_POS[i].kind);
        if (tree(i)->left <= 0 && tree(i)->back <= 0) check("tree has logs", i, tree(i)->left, tree_logs(tree(i)->kind));
    }
    if (from < 8) check("rooms", 0, S.rooms, 1);
    if (from < 17) check("energy", 0, S.energy, ENERGY_MAX);
    if (from < 29) check("water", 0, S.water, WATER_FULL);
    if (from < 30) { check("ever perch", 0, S.ever_g[F_PERCH], 1010); check("ever pike", 0, S.ever_g[F_PIKE], 8800); }
    if (from < 47) check("shut_at", 0, S.shut_at, S.t);
    if (from < 49) check("heap", 0, S.heap, count("worm_used") ? 3 : 5);   /* 2 of the pile's 5 worms were dug out */

    /* and it stays that way: save, load */
    static Save was;
    was = S;
    R.pxf = S.px << 8;
    save_now();
    memset(&S, 0xA5, sizeof S);
    checks++;
    if (!load_save() || memcmp(&S, &was, sizeof S)) { printf("v%d: saved and loaded again it is not the same\n", from); bad++; }
}

/* What must not load, and must not crash either. */
static void refuse(const char *what)
{
    checks++;
    if (load_save()) { printf("v%d: %s was loaded\n", from, what); bad++; }
}
static void test_broken(void)
{
    load(SAVE_VERSION); m_len = 0; refuse("no save");
    load(SAVE_VERSION); m_len = 7; refuse("a save of 7 bytes");
    load(SAVE_VERSION); m_len -= 8; refuse("a cut off save");
    load(SAVE_VERSION); m_save[0] ^= 1; refuse("a save of another game");
    load(SAVE_VERSION); m_save[4] = SAVE_OLDEST - 1; refuse("a save that is too old");
    load(SAVE_VERSION); m_save[4] = SAVE_VERSION + 1; refuse("a newer save");
    check("save_newer", 0, R.save_newer, 1);          /* so that the platform keeps it */
}

/* Bits gone wrong inside a save of the right length: whatever it says, the game starts, plays on and never reads past a list
 * (the sanitizers stop the test if it does). First every count at its highest, then bytes at random. */
static void test_damaged(void)
{
    for (int n = 0; n < 120; n++) {
        load(SAVE_VERSION);
        if (n == 0) {
            Save *d = (Save *)(void *)m_save;
            d->npack = d->nsled = d->nholes = d->ncellar = d->nlying = d->ndry = d->nsmoke = d->rooms = 255;
            memset(d->tier, 255, sizeof d->tier); memset(d->sled, 255, sizeof d->sled);
            for (int i = 0; i < MAX_HOLES; i++) d->holes[i].fish = d->holes[i].bait = d->holes[i].kfish = d->holes[i].kleg = 255;
        } else {
            srand((unsigned)n);
            for (int i = n % 4 ? 12 : 300; i; i--) m_save[8 + rand() % (m_len - 8)] = (uint8_t)rand();
        }
        m_btn = 0; game_init();
        for (int f = 0; f < 60; f++) { m_ms += 16; m_btn = f % 5 ? 0 : 1u << rand() % 8; game_frame(); }
        checks++;
        if (S.npack > MAX_PACK || S.nholes > MAX_HOLES || S.ncellar > MAX_CELLAR || S.rooms > NROOMS) { printf("damaged save %d: counts too high\n", n); bad++; }
    }
    m_btn = 0;
}

/* v5 is older than the git history: a v6 save without v6's fields. */
static void test_v5(void)
{
    load(6);
    m_len = V5_SIZE;
    memset(m_save + V6_START, 0, V5_SIZE - V6_START);
    m_save[4] = 5; m_save[6] = V5_SIZE & 255; m_save[7] = V5_SIZE >> 8;
    memset(&S, 0, sizeof S);
    from = 5;
    check("loads", 0, load_save(), 1);
    check("t", 0, S.t, 9000); check("food", 0, S.food, 812345); check("px", 0, S.px, HATCH_X); check("tips", 0, S.tips, 0xffff);
    check("npack", 0, S.npack, OLD_PACK); check("best_perch_g", 0, (long long)S.best_perch_g, 0);
}

int main(void)
{
    FILE *f = fopen("tests/saves/fields.txt", "r");
    int v, last = 0, n = 0;
    if (!f) { printf("no tests/saves/fields.txt\n"); return 1; }
    while (fgets(have, sizeof have, f)) {
        if (sscanf(have, "v%d ", &v) != 1) continue;
        if (last && v != last + 1) { printf("v%d: no test save\n", last + 1); bad++; }
        test_version(v); last = v; n++;
    }
    fclose(f);
    if (last != SAVE_VERSION) { printf("no test save for v%d: run tests/make_save.sh\n", SAVE_VERSION); bad++; }
    else { test_v5(); test_broken(); test_damaged(); }
    printf("saves: %d versions, %d checks, %d wrong\n", n, checks, bad);
    return bad > 0;
}
