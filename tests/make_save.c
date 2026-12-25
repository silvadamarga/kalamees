/* Writes a test save with the game.c it is built with (tests/make_save.sh), old or new. Only new_winter() of the
 * game runs, so whatever else that game.c needs is left unlinked. */
#include GAME_C
#include HAVE_H
#include <stdio.h>

uint32_t plat_millis(void) { return 1000; }
int64_t plat_unix_time(void) { return 1797500000; }
int32_t plat_utc_offset(void) { return 7200; }

#define HAS(name) 1
#define PUT(name, n, at, v) ((at) = (v))
#include "save_state.h"
#define SAY(name, n) printf(" %s[%d]", name, n)

int main(int argc, char **argv)
{
    (void)argc;
    new_winter(1797500000);
#define F(f, v) S.f = (v); printf(" %s", #f);
#define A(f, v) for (int i = 0; i < LEN(S.f); i++) S.f[i] = (v); SAY(#f, LEN(S.f));
    FIELDS
    S.px = HATCH_X;
    S.nsled = LEN(S.sled); S.npack = LEN(S.pack); S.nholes = 3;
    for (int i = 0; i < S.npack; i++) put_item("pack", i, &S.pack[i], 8900);
    SAY("pack", S.npack);
    for (int i = 0; i < S.nholes; i++) put_hole(i, &S.holes[i]);
#define TREES(f) for (int i = 0; i < LEN(S.f); i++) put_tree(#f, i, &S.f[i]); SAY(#f, LEN(S.f));
    TREES(trees)
#ifdef WITH_trees_w
    TREES(trees_w)
#endif
#ifdef WITH_trees_w2
    TREES(trees_w2)
#endif
#ifdef WITH_trees_m
    TREES(trees_m)
#endif
#ifdef WITH_ncellar
#if SAVE_VERSION >= 28 && SAVE_VERSION < 34
#define CELLAR S.cellar60
#else
#define CELLAR S.cellar
#endif
    S.ncellar = LEN(CELLAR);
    for (int i = 0; i < S.ncellar; i++) put_item("cellar", i, &CELLAR[i], 100);
    SAY("cellar", S.ncellar);
#endif
#ifdef WITH_plots
    for (int i = 0; i < NPLOTS; i++) S.plots[i].planted = 7000 + i;
    SAY("plots", NPLOTS);
#endif
#ifdef WITH_lying
    S.nlying = 2;
    for (int i = 0; i < S.nlying; i++) { S.lying[i].at = (uint16_t)(HATCH_X - 100 + i); S.lying[i].n = 2; S.lying[i].sil = 1; }
    SAY("lying", S.nlying);
#endif
#ifdef WITH_spoon
    for (int i = 0; i < NTR * NSPOON; i++) S.spoon[i / NSPOON][i % NSPOON] = (uint16_t)(i + 1);
    SAY("spoon", NTR * NSPOON);
#endif
#ifdef WITH_dry
    S.ndry = 3; for (int i = 0; i < S.ndry; i++) put_item("dry", i, &S.dry[i], 200);
    SAY("dry", S.ndry);
#endif
#ifdef WITH_smoke
    S.nsmoke = 3; for (int i = 0; i < S.nsmoke; i++) put_item("smoke", i, &S.smoke[i], 200);
    SAY("smoke", S.nsmoke);
#endif
#ifdef WITH_cm
    printf(" +cm");
#endif
#ifdef WITH_nest
    printf(" +nest");
#endif
#ifdef WITH_nest_l
    printf(" +nest_l");
#endif
#ifdef WITH_bait
    printf(" +bait");
#endif
#ifdef WITH_kfish
    printf(" +kfish");
#endif
    printf("\n");
    FILE *f = fopen(argv[1], "wb");
    return !f || fwrite(&S, sizeof S, 1, f) != 1 || fclose(f);
}
