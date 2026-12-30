/* What the test saves (tests/saves/) have in every field of Save. make_save.c writes these values with an old
 * game.c, save_test.c expects them back from today's. F: one number. A: an array, i is the place in it.
 *
 * Never change a value here: the old saves were made with it. A new field of Save needs a line (tests/run.sh says
 * which one is missing), or a place in SKIP in tests/fields.py if there is nothing to keep.
 * Items, trees, holes, potato plots and arrow bundles are in save_state.h. */
F(t, 9000) F(born, 480) F(record, 20160) F(clock, 1797500000)
F(food, 812345) F(stove, 321) F(fish_xp, 4100) F(cook_xp, 3200) F(wc_xp, 2300) F(craft_xp, 1400)
F(starve_acc, 11) F(regen_acc, 12) F(face, -1) F(hp, 3) F(under, 0) F(dead, 0) F(asleep, 0)
F(caught_perch, 41) F(caught_pike, 17) A(box, 7 + i) F(bones, 33) A(tier, 1) A(sled, i % 3) F(rng, 0xC0FFEE11)
/* v6 */
F(best_perch_cm, 38) F(best_pike_cm, 97) F(best_perch_g, 810) F(best_pike_g, 7400) F(tips, 0xffff)
F(rec_perch_cm, 41) F(rec_pike_cm, 104) F(rec_perch_g, 1010) F(rec_pike_g, 8800)
/* v7, v8 */
A(look, i % 2) F(rooms, 3) F(fibres, 4) F(cord, 2) F(dig_until, 0)
/* v11 to v18 */
F(bonemeal, 7) F(caught_trout, 9) F(best_trout_cm, 55) F(rec_trout_cm, 61) F(willow_wait, 90) F(best_trout_g, 2100) F(rec_trout_g, 2900)
F(potatoes, 14) F(baked, 5) F(lures, 5) F(lang, 1) F(caught_roach, 22) F(caught_burbot, 6) F(best_roach_cm, 27) F(best_burbot_cm, 66)
F(best_roach_g, 310) F(best_burbot_g, 2600) F(energy, 1000123) F(mode, 1)
/* v20 to v23 */
F(cat_fed, 3) F(cat_home, 1) F(cat_missed, 0) F(cat_offer, 5000) F(cat_ate, 8500) F(still_until, 9050) F(puskar, 2) F(still_n, 1)
F(arrows, 6) F(wolf_hits, 1) F(bed_fur, 1) F(fox_hits, 0) A(hare_dead, 8000 + i) F(wolf_dead, 7000) F(fox_dead, 7100)
F(bear_hits, 2) F(bear_suit, 1) F(wolf_head, 1) F(bear_bait, 1) F(bear_dead, 0)
/* v24 to v26 */
F(box_maple, 3) F(skis, 1) F(caught_ruff, 12) F(caught_bream, 8) F(caught_zander, 4) F(best_ruff_cm, 14) F(best_bream_cm, 51) F(best_zander_cm, 72)
F(best_ruff_g, 60) F(best_bream_g, 1900) F(best_zander_g, 3900) F(caught_grayling, 5) F(best_grayling_cm, 43) F(best_grayling_g, 900)
F(radio, 1) F(wx_seed, 77777777) F(t_ofs, 60)
/* v29 to v34 */
F(sled_water, 2) F(water, 3) F(bucket, 1) A(ever_cm, 30 + i) A(ever_g, 5000 + i) F(hard_record, 12000) F(hard_all, 0) F(order_day, 5)
A(name, 'K' + i) F(tmap, 1) F(hatchet, 1) F(notes, 2) F(bear_min, 4000)
F(cellar_tier, 1) F(shed_tier, 1) F(pack_tier, 1) F(still_tier, 1) F(tampered, 1) F(low, 1)
/* v37 to v41 */
F(aqua, 1) F(altar, 1) A(jar, 0) A(tank, i < 2) F(sauna, 1) F(luck_until, 9020) F(caught_salmon, 2) F(best_salmon_cm, 88) F(ever_salmon_cm, 91)
F(roe, 3) F(best_salmon_g, 7000) F(ever_salmon_g, 7700) F(salmon_p, 12) F(ore_out, 6000) F(ore_used, 1) F(ore, 2) F(silver, 4) F(sil_arrows, 2) F(sil_kirp, 1)
F(wbed, 6) F(wgrow, 3) F(wgrow_min, 10) F(worm_out, 6100) F(worms, 5) F(worm_used, 2) F(wroom, 1) F(wfed, 4)
F(caught_whitefish, 7) F(best_whitefish_cm, 49) F(ever_whitefish_cm, 52) F(second, 1) F(tent, 1) F(best_whitefish_g, 1300) F(ever_whitefish_g, 1600)
/* v42 to v48 */
A(stuck, i) A(stuck_sil, 0) F(tent_heat, 20) A(fed_at, 8000 + i) F(freed, 1) F(thermos, 1) F(mittens, 1) F(fangs, 1)
F(were, 1) F(were_hits, 3) F(were_rest, 0) F(smoke_paid, 2) F(net_min, 0) F(shut_at, 8990) F(were_min, 0)
/* v49 */
F(heap, 10)
/* v50 */
A(caught_black, 3 + i) A(best_black_cm, 50 + i) A(ever_black_cm, 53 + i) A(best_black_g, 1700 + i) A(ever_black_g, 2000 + i)
/* v51 */
A(caught_deep, 5 + i) A(best_deep_cm, 71 + i) A(ever_deep_cm, 74 + i) A(best_deep_g, 700 + i) A(ever_deep_g, 800 + i) F(misses, 4) F(axe, 2)
/* the neighbour's fishing task and points, in former pad bytes (Dec 26) */
F(task, 6) F(task_left, 2) F(task_cm, 0) F(task_n, 4) F(task_run, 3) F(line, 1) F(points, 57)
/* bone meal and fat worms, in former pad bytes (Dec 26) */
F(fat, 2) F(heap_fat, 3) F(bed_fat, 5)
/* respect for the undersized fish let go, in former pad bytes (Dec 26) */
F(respect, 6) F(thanks, 3)
/* the longline, in former pad bytes (Dec 27) */
F(long_min, 0) F(hooks, 0)
/* v53 */
A(hook_cm, 10 + i) A(on_hook, 3)
/* v54 */
A(spoon_sil, 2 + i)
/* v55 */
F(sroom, 1)
/* the hardcore winter, in former pad bytes (Dec 30) */
F(core, 0) F(core_best, 0)
/* v57 */
F(iron, 7) A(iron_wait, 20 + i)
/* v58 */
F(smithy, 1) F(sm_iron, 4) F(sm_sil, 0) F(sm_now, 1) F(got_iron, 2) F(got_sil, 1) F(sm_min, 25) F(ore_bin, 8) F(bars, 9) F(iron_heads, 13) F(auger, 1) F(spade, 1) F(runners, 0) F(plate, 1) F(smith_xp, 700)
