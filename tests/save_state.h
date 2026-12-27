/* The parts of a test save that are not single numbers, see fields.h. Include after game.c. WITH_x: this game.c has x;
 * HAS("x"): the save has it too.
 * PUT(name, thing, value) writes it (make_save.c) or checks it (save_test.c). As in fields.h: never change a value. */
#define LEN(a) ((int)(sizeof(a) / sizeof *(a)))
#define BIG_FISH(i) ((i) % 5 == 0 ? IT_KR : (i) % 5 == 1 ? IT_KC : (i) % 5 == 2 ? IT_PR : IT_PC)

#ifdef WITH_cm
#define PUT_SIZE(name, n, it) if (HAS("+cm")) { PUT(name, n, (it)->cm, 20 + (n) % 60); PUT(name, n, (it)->g[0], n); PUT(name, n, (it)->g[1], 2); }
#else
#define PUT_SIZE(name, n, it)
#endif
/* a macro: it is an Item, or since v53 a Stored in the cellar */
#define put_item(name, n, it, age) do { PUT(name, n, (it)->k, BIG_FISH(n)); PUT(name, n, (it)->made, (age) + (n)); PUT_SIZE(name, n, it) } while (0)
/* A tree every third of which is chopped down. Its kind comes from new_winter(). */
static void put_tree(const char *name, int n, Tree *t)
{
    PUT(name, n, t->left, n % 3 == 1 ? 0 : 2); PUT(name, n, t->back, n % 3 == 1 ? 9500 + n : 0);
#ifdef WITH_nest
    if (HAS("+nest")) PUT(name, n, t->nest, n % 4 == 2 ? 30 : 0);
#endif
#ifdef WITH_nest_l
    if (HAS("+nest_l")) PUT(name, n, t->nest_l, n % 4 == 2);
#endif
}
/* Holes on the home lake, by their distance from the bunker's hatch: that is what stays when the world grows. */
static void put_hole(int n, Hole *h)
{
    PUT("holes.x", n, h->x, HATCH_X + 300 + n * 40);
    PUT("holes.fish", n, h->fish, n == 1 ? F_PIKE : F_NONE); PUT("holes.flag", n, h->flag, 0);
    PUT("holes.made", n, h->made, 8800 + n); PUT("holes.empty", n, h->empty, 0); PUT("holes.catches", n, h->catches, n);
    PUT("holes.ready_s", n, h->ready_s, n == 1 ? 1797500000 + 3000 : 0);
#ifdef WITH_bait
    if (HAS("+bait")) PUT("holes.bait", n, h->bait, n == 1 ? F_PERCH : F_NONE);
#endif
#ifdef WITH_kfish
    if (HAS("+kfish")) { PUT("holes.kfish", n, h->kfish, n == 2 ? F_PERCH : F_NONE); PUT("holes.kleg", n, h->kleg, 0); }
#endif
}
