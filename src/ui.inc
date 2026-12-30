/* The interface: oiled wood, iron and bone-white letters (Silver, Dec 28, from a mock). Included in game.c, before draw_pack. The colours are U_
 * (art/export.py). Inside WOODEN(...) gfx_inks turns the palette's named colours of letters and gfx_rect into this look's; draw_box, draw_bar and
 * hole_tag are always of wood. */
static void ui_rect(int x, int y, int w, int h, uint8_t c) { const uint8_t *was = gfx_inks; gfx_inks = 0; gfx_rect(x, y, w, h, c); gfx_inks = was; }      /* in just this colour */
static uint8_t ui_ink(uint8_t c) { return gfx_inks && c < 16 ? gfx_inks[c] : c; }
static int ui_out[4];                      /* the last big frame: what lies inside it gets a plain edge, no planks and iron */
static const uint8_t *ui_look(int on)      /* what it was */
{
    static const uint8_t INK[16] = {[C_K] = U_INK, [C_B2] = U_SEL, [C_B1] = U_WOOD, [C_L] = U_MUT, [C_I] = U_MUT, [C_S] = U_COLD, [C_W] = U_BONE, [C_O] = C_O, [C_Q3] = C_Q3, [C_Q2] = C_Q2, [C_Q1] = C_Q1,
                                    [C_G2] = C_G2, [C_G1] = U_GRN, [C_M] = C_M, [C_R] = U_RED, [C_Y] = U_AMB};
    const uint8_t *was = gfx_inks;
    gfx_inks = on ? INK : 0;
    ui_out[2] = 0;
    return was;
}
static void ui_iron(int x, int y)            /* a corner plate, 7x7 */
{
    ui_rect(x, y, 7, 7, U_INK); ui_rect(x + 1, y + 1, 5, 5, U_PLATE); ui_rect(x + 1, y + 1, 5, 1, U_IRON); ui_rect(x + 1, y + 1, 1, 5, U_IRON); ui_rect(x + 3, y + 3, 1, 1, U_COLD);
}
/* A frame of planks round a dark board. bg, border: what colours the small picture has; wood unless the edge is a signal (yellow, red, white). */
static void ui_box(int x, int y, int w, int h, uint8_t bg, uint8_t border)
{
    int inside = ui_out[2] && x >= ui_out[0] && y >= ui_out[1] && x + w <= ui_out[0] + ui_out[2] && y + h <= ui_out[1] + ui_out[3];
    int big = w > 60 && h > 40 && !inside, loud = border != C_B1 && border != C_B2 && border != C_K;
    uint8_t in = bg == C_K ? U_BG : bg == C_B2 ? loud ? U_SEL : U_SLOT : bg == C_I ? U_COLD : ui_ink(bg);
    uint8_t edge = loud ? ui_ink(border) : U_WOOD;
    if (big) { ui_out[0] = x; ui_out[1] = y; ui_out[2] = w; ui_out[3] = h; }
    if (!big) {
        ui_rect(x + 1, y, w - 2, h, U_INK); ui_rect(x, y + 1, w, h - 2, U_INK);
        ui_rect(x + 1, y + 1, w - 2, h - 2, edge); ui_rect(x + 2, y + 2, w - 4, h - 4, in);
        return;
    }
    ui_rect(x + 1, y, w - 2, h, U_INK); ui_rect(x, y + 1, w, h - 2, U_INK);
    ui_rect(x + 1, y + 1, w - 2, h - 2, U_WOOD); ui_rect(x + 1, y + 1, w - 2, 1, U_LIT); ui_rect(x + 1, y + 1, 1, h - 2, U_LIT);
    ui_rect(x + 1, y + h - 2, w - 2, 1, U_LOW); ui_rect(x + w - 2, y + 1, 1, h - 2, U_LOW);
    for (int i = x + 12; i < x + w - 18; i += 23) { ui_rect(i, y + 2, 7, 1, U_LOW); ui_rect(i + 5, y + h - 3, 9, 1, U_LOW); }      /* the grain */
    ui_rect(x + 3, y + 3, w - 6, h - 6, loud ? edge : U_INK); ui_rect(x + 4, y + 4, w - 8, h - 8, in);
    if (w > 100) for (int k = 0; k < 4; k++) ui_iron(k & 1 ? x + w - 7 : x, k & 2 ? y + h - 7 : y);
}
static void ui_gauge(int x, int y, int w, int h, int fill, uint8_t c)
{
    ui_rect(x, y, w, h, U_INK); ui_rect(x + 1, y + 1, w - 2, h - 2, U_SLOT);
    if (fill <= 0) return;
    ui_rect(x + 1, y + 1, fill, h - 2, c); ui_rect(x + 1, y + 1, fill, 1, SHADE[SHADE_LEVELS + 1][c]); ui_rect(x + 1, y + h - 2, fill, 1, SHADE[SHADE_LEVELS - 1][c]);
}
static void ui_tag(int x, int y, int w, int h, int on, int hot, int pct, uint8_t c)      /* hole_tag's: small and dark, the lower edge fills up */
{
    ui_rect(x + 1, y, w - 2, h, U_INK); ui_rect(x, y + 1, w, h - 2, U_INK);
    ui_rect(x + 1, y + 1, w - 2, h - 2, hot ? U_AMB : U_WOOD); ui_rect(x + 2, y + 2, w - 4, h - 4, on ? U_RED : U_BG);
    if (pct >= 0) ui_rect(x + 1, y + h - 2, (w - 2) * imin(pct, 100) / 100, 1, ui_ink(c));
}
/* The bars at the top and the bottom: each one board from edge to edge (Silver: not split) */
static void ui_nails(int x, int w, int y) { for (int i = 80; i < SCREEN_W; i += 80) if (i >= x && i < x + w) ui_rect(i, y, 1, 1, U_IRON); }
static void ui_top(void)
{
    int h = TUN.hud_h + TUN.hud_line;
    ui_rect(0, 0, SCREEN_W, h - 3, U_BG); ui_rect(0, h - 4, SCREEN_W, 1, U_INK);
    ui_rect(0, h - 3, SCREEN_W, 1, U_LIT); ui_rect(0, h - 2, SCREEN_W, 1, U_WOOD); ui_rect(0, h - 1, SCREEN_W, 1, U_INK); ui_nails(0, SCREEN_W, h - 2);
}
static void ui_foot(int x, int w)            /* a stretch of the lower one: what a long message must not run over is drawn again */
{
    int y = SCREEN_H - TUN.foot_h;
    ui_rect(x, y, w, 1, U_INK); ui_rect(x, y + 1, w, 1, U_LIT); ui_rect(x, y + 2, w, 1, U_WOOD); ui_nails(x, w, y + 2); ui_rect(x, y + 3, w, TUN.foot_h - 3, U_BG);
}
/* A key on an amber cap, its letters at x + 2; as wide as they and a colon are */
static int ui_cap(int x, int y, const char *t)
{
    int w = gfx_text_w(t);
    ui_rect(x + 1, y - 2, w + 2, 12, U_INK); ui_rect(x, y - 1, w + 4, 10, U_INK); ui_rect(x + 1, y - 1, w + 2, 9, U_AMB); ui_rect(x + 1, y + 8, w + 2, 1, U_CAP);
    WOODEN(gfx_text(x + 2, y, t, C_K));
    return w + 8;
}
/* The button hint: what stands before a colon is a key, and the rest are words. */
static int ui_iskey(const char *s, int n) { for (int i = 0; i < n; i++) if ((unsigned char)s[i] < 128 && s[i] != 'A' && s[i] != 'B' && s[i] != '<' && s[i] != '>') return 0; return n > 0; }
static void ui_hint(int xr, int y, const char *h)
{
    const char *(*keep)(const char *) = gfx_tr;
    char t[64];
    h = tr(h); gfx_tr = 0;
    int x = xr - gfx_text_w(h), at = 0, first = 1, plain = 1;
    for (int i = 0; h[i]; i++) if (h[i] == ':') plain = 0;
    while (h[at]) {
        int c = at, k;
        while (h[c] && !(h[c] == ':' && h[c + 1] && h[c + 1] != ' ')) c++;           /* the next key's colon */
        if (h[c]) { for (k = c; k > at && h[k - 1] != ' '; k--) { } if (first && !ui_iskey(h + k, c - k) && c - at <= 14) k = at; } else k = c;
        int n = imin(k - at, (int)sizeof t - 1);
        for (int i = 0; i < n; i++) t[i] = h[at + i];
        t[n] = 0;
        WOODEN(x += gfx_text(x, y, t, plain ? C_Y : C_W));
        if (!h[c]) break;
        n = imin(c - k, (int)sizeof t - 1);
        for (int i = 0; i < n; i++) t[i] = h[k + i];
        t[n] = 0;
        x += ui_cap(x, y, t); at = c + 1; first = 0;
    }
    gfx_tr = keep;
}

/* ------------------------------------------------------------------ the pack: three tabs; the fish on the left, everything else a place with its picture and how many */
enum { ST_LOG, ST_BONES = ST_LOG + NTR, ST_MEAL, ST_WORMS, ST_FAT, ST_ARROWS, ST_TIPS, ST_ORE, ST_SILVER, ST_IRON, ST_BARS, ST_HEADS, ST_FIBRES, ST_CORD, ST_FANGS, ST_BAKED, ST_SPUDS, ST_PUSKAR, ST_ROE, ST_THERMOS, ST_WATER, NST };
enum { ST_COLS = 5, ST_ROWS = 4, UI_CARDS = 255 };       /* R.pack_sel 255: something that is no card of the old pack is picked, R.stuff_k */
static const uint8_t ST_POCKET[NPOCKET] = {ST_SPUDS, ST_PUSKAR, ST_ROE, ST_THERMOS};
static const uint8_t ST_WOOD[NTR] = {TR_SPRUCE, TR_PINE, TR_BIRCH, TR_MAPLE};
static int stuff_n(int k)                    /* how many; only what there is gets a place */
{
    if (k < ST_BONES) { int n = 0; for (int i = 0; i < S.nsled; i++) n += S.sled[i] == ST_WOOD[k]; return n; }
    switch (k) {
    case ST_BONES: return S.bones; case ST_MEAL: return S.bonemeal; case ST_WORMS: return imax(0, S.worms - S.fat); case ST_FAT: return S.fat;
    case ST_ARROWS: return plain_arrows(); case ST_TIPS: return S.sil_arrows; case ST_ORE: return S.ore; case ST_SILVER: return S.silver; case ST_IRON: return S.iron; case ST_BARS: return S.bars; case ST_HEADS: return S.iron_heads;
    case ST_FIBRES: return S.fibres; case ST_CORD: return S.cord; case ST_FANGS: return S.fangs; case ST_BAKED: return S.baked;
    case ST_SPUDS: return S.potatoes; case ST_PUSKAR: return S.puskar; case ST_ROE: return S.roe; case ST_THERMOS: return S.thermos > 0;
    default: return S.water || S.sled_water;
    }
}
static int stuff_list(uint8_t *k) { int m = 0; for (int i = 0; i < NST; i++) if (stuff_n(i)) k[m++] = (uint8_t)i; return m; }
static int stuff_sel(const uint8_t *k, int m)      /* the picked one's place in the list; if it is all gone, the next one's */
{
    int p = pocket_at(R.pack_sel), want = p >= 0 ? ST_POCKET[p] : R.stuff_k, j = 0;
    while (j < m - 1 && k[j] < want) j++;
    return j;
}
static const char *stuff_name(int k)
{
    static const char *const NAME[NST - ST_BONES] = {"BONES", "BONE MEAL", "WORMS", "FAT WORMS", "ARROWS", "SILVER ARROWS", "SILVER ORE", "SILVER", "BOG IRON", "IRON", "IRON ARROWHEADS", "FIBRES", "CORD", "WEREWOLF FANGS", "BAKED SPUDS", "SPUDS", "PUSKAR", "ROE", "THERMOS", "WATER"};
    return k < ST_BONES ? TREE[ST_WOOD[k]].name : NAME[k - ST_BONES];
}
static void stuff_pick(const uint8_t *k, int m, int j)
{
    int i = iclamp(j, 0, m - 1), n = pack_grid();
    R.stuff_k = k[i]; R.pack_card = 1; R.pack_sel = UI_CARDS;
    for (int p = 0; p < NPOCKET; p++) if (pocket_n(p)) { if (ST_POCKET[p] == k[i]) R.pack_sel = (uint8_t)n; n++; }      /* what A does something with keeps its card */
    say(stuff_name(k[i]));
}
static uint32_t ui_pack_input(uint32_t pr)   /* what is left of the buttons for pack_input */
{
    uint8_t k[NST];
    int m = stuff_list(k), n = pack_grid(), i = R.pack_sel;
    if (!R.pack_card) {
        if (pr & BTN_B) return pr;
        if (pr & (BTN_LEFT | BTN_RIGHT)) { R.pack_tab = (uint8_t)((R.pack_tab + (pr & BTN_LEFT ? 2 : 1)) % 3); R.msg[0] = 0; }
        else if ((pr & (BTN_DOWN | BTN_A)) && !R.pack_tab) { if (n) pack_pick(i < n ? i : 0); else if (m) stuff_pick(k, m, 0); else say("THE PACK IS EMPTY"); }
        return 0;
    }
    R.pack_tab = 0;
    if (pr & BTN_B) return pr;
    if (i < n) {
        if (pr & BTN_UP) { if (i < PACK_COLS) { R.pack_card = 0; R.msg[0] = 0; return 0; } pack_pick(i - PACK_COLS); }
        else if (pr & BTN_DOWN) { if (i / PACK_COLS < (n - 1) / PACK_COLS) pack_pick(imin(n - 1, i + PACK_COLS)); }
        else if (pr & BTN_LEFT) { if (i % PACK_COLS) pack_pick(i - 1); }
        else if (pr & BTN_RIGHT) { if (i % PACK_COLS < PACK_COLS - 1 && i < n - 1) pack_pick(i + 1); else if (m) stuff_pick(k, m, imin(i / PACK_COLS, (m - 1) / ST_COLS) * ST_COLS); }
        return pr & BTN_A;
    }
    if (!m) { R.pack_card = 0; R.msg[0] = 0; return 0; }
    int j = stuff_sel(k, m);
    if (pr & BTN_UP) { if (j < ST_COLS) { R.pack_card = 0; R.msg[0] = 0; return 0; } stuff_pick(k, m, j - ST_COLS); }
    else if (pr & BTN_DOWN) { if (j / ST_COLS < (m - 1) / ST_COLS) stuff_pick(k, m, j + ST_COLS); }
    else if (pr & BTN_LEFT) { if (j % ST_COLS) stuff_pick(k, m, j - 1); else if (n) pack_pick(imin(n - 1, j / ST_COLS * PACK_COLS + PACK_COLS - 1)); }
    else if (pr & BTN_RIGHT) { if (j % ST_COLS < ST_COLS - 1 && j < m - 1) stuff_pick(k, m, j + 1); }
    return R.pack_sel == UI_CARDS ? 0 : pr & BTN_A;
}

static void ui_spr(const Sprite *s, int cx, int cy) { gfx_sprite(s, 0, cx - s->fw / 2, cy - s->h / 2, 0); }
static void stuff_icon(int k, int cx, int cy)
{
    static const Sprite *const SPR[NST] = {[ST_BONES] = &SPR_c_bones, [ST_MEAL] = &SPR_i_meal, [ST_WORMS] = &SPR_i_worm, [ST_FAT] = &SPR_i_fat, [ST_ARROWS] = &SPR_i_arrow, [ST_TIPS] = &SPR_i_tip,
        [ST_ORE] = &SPR_i_ore, [ST_SILVER] = &SPR_i_bar, [ST_IRON] = &SPR_bog_iron, [ST_BARS] = &SPR_i_iron, [ST_HEADS] = &SPR_i_head, [ST_FIBRES] = &SPR_i_fibre, [ST_CORD] = &SPR_i_cord, [ST_FANGS] = &SPR_i_fang, [ST_BAKED] = &SPR_i_baked, [ST_SPUDS] = &SPR_i_potato,
        [ST_PUSKAR] = &SPR_i_puskar, [ST_ROE] = &SPR_i_roe, [ST_THERMOS] = &SPR_i_thermos, [ST_WATER] = &SPR_bucket};
    if (k < ST_BONES) draw_log_icon(ST_WOOD[k], cx - 7, cy - 3); else ui_spr(SPR[k], cx, cy);
}
static void ui_slot(int x, int y, int w, int h, int sel)
{
    ui_rect(x, y, w, h, sel ? U_AMB : U_INK); ui_rect(x + 1, y + 1, w - 2, h - 2, sel ? U_SEL : U_SLOT);
    if (!sel) { ui_rect(x + 1, y + h - 1, w - 1, 1, U_WOOD); ui_rect(x + w - 1, y + 1, 1, h - 1, U_WOOD); }
}
static void ui_level(int x, int y, int pct, uint8_t c)      /* how full: a glass 4 px wide, 14 high */
{
    int f = iclamp(pct, 0, 100) * 12 / 100;
    ui_rect(x, y, 4, 14, U_INK); ui_rect(x + 1, y + 1, 2, 12, U_SLOT); ui_rect(x + 1, y + 13 - f, 2, f, c);
}
static int tea_pct(void) { int of = imax(1, TUN.thermos_min); return 100 * imax(0, of - (S.thermos - 1)) / of; }
static void ui_stuff(int x, int y, int w, int h, int k, int sel)
{
    char buf[12];
    int n = stuff_n(k), cx = x + w / 2;
    ui_slot(x, y, w, h, sel);
    if (k == ST_THERMOS || k == ST_WATER) {
        int sled = k == ST_WATER && S.sled_water;
        stuff_icon(k, cx - 3, y + h / 2 - (sled ? 4 : 0));
        ui_level(x + w - 7, y + (sled ? 2 : 5), k == ST_WATER ? S.water * 100 / WATER_FULL : tea_pct(), k == ST_WATER ? C_I : S.thermos > 1 ? C_O : U_GRN);
        if (sled) gfx_sprite(sled_spr(0), 0, cx - SPR_sled_l.fw / 2, y + h - 2 - SPR_sled_l.h, 0);
        return;
    }
    if (k == ST_PUSKAR) stuff_icon(k, x + 7, y + h / 2); else stuff_icon(k, cx, y + 8);      /* the bottle is as tall as its place */
    SB b = sb(buf, sizeof buf); si(&b, n);
    if (n > 999) gfx_text_small(x + w - 2 - gfx_text_small_w(buf), y + h - 8, buf, C_W); else gfx_text_right(x + w - 1, y + h - 10, buf, C_W);
}
/* The words about what is picked, four rows of up to 25 letters; the name of what has its picture on the right is over that */
static void ui_about(int x, int y, const uint8_t *k, int m)
{
    enum { DY = 11 };
    char buf[48];
    SB b = sb(buf, sizeof buf);
    if (!R.pack_card) {
        if (S.food <= 0) ss(&b, "STARVING"); else { ss(&b, "FOOD"); ss(&b, " "); si(&b, S.food / FOOD_ONE); ss(&b, "% "); dur(&b, S.food / food_rate()); }
        gfx_text(x, y, buf, S.food <= 0 ? C_R : C_W);
        b = sb(buf, sizeof buf); ss(&b, "ENERGY"); ss(&b, " "); si(&b, S.energy / ENERGY_ONE); ss(&b, "%"); gfx_text(x, y + DY, buf, S.energy / ENERGY_ONE < TUN.energy_tired ? C_R : C_W);
        return;
    }
    int i = R.pack_sel, j = jar_at(i);
    if (i < S.npack) {
        const Item *it = &S.pack[i];
        int kind = it->k, fv = food_value(kind, it->cm), left = it->made + TUN.spoil_min - S.t;
        if (it->cm) { si(&b, it->cm); ss(&b, "CM "); weight(&b, it->g[0] | it->g[1] << 8); gfx_text(x, y, buf, C_W); y += DY; }
        b = sb(buf, sizeof buf);
        if (wbed_fish() || heap_fish()) { ss(&b, "WORMS"); ss(&b, " +"); si(&b, heap_fish() ? TUN.worm_dig : fish_worms(kind)); }
        else { if (fv) { ss(&b, "FOOD"); ss(&b, " "); dur(&b, fv / DRAIN_WARM); } else ss(&b, "COOK IT"); ss(&b, "  +"); si(&b, fish_bones(kind)); ss(&b, " BONES"); }
        gfx_text(x, y, buf, C_W);
        b = sb(buf, sizeof buf);
        if (is_cooked(kind)) { ss(&b, "GOES BAD IN"); ss(&b, " "); if (left > 0) dur(&b, left); else ss(&b, "NOW"); }
        else if (is_smoked(kind) || is_dried(kind)) ss(&b, "NEVER GOES BAD");
        gfx_text(x, y + DY, buf, C_I);
        return;
    }
    if (j >= 0) {
        gfx_text(x, y, "LEGENDARY FISH", C_Y); y -= DY;
        ss(&b, "FROM"); ss(&b, " "); ss(&b, j < NLEG_LAKE ? "THE LAKE" : "THE RIVER"); gfx_text(x, y + 2 * DY, buf, C_W);
        if (S.jar[j] == 2) gfx_text(x, y + 3 * DY, "FULL-GROWN", C_G1);
        else { b = sb(buf, sizeof buf); ss(&b, "AQUARIUM"); ss(&b, " "); ss(&b, S.aqua == 1 ? "READY" : "NOT DUG"); gfx_text(x, y + 3 * DY, buf, S.aqua == 1 ? C_G1 : C_I); }
        return;
    }
    if (map_at(i)) {
        y -= DY;
        gfx_text(x, y + DY, "FIND THIS PLACE,", C_W); gfx_text(x, y + 2 * DY, "STAND ON THE X", C_W); gfx_text(x, y + 3 * DY, "AND DIG WITH A.", C_W);
        return;
    }
    if (!m) return;
    int s = k[stuff_sel(k, m)];
    ss(&b, stuff_name(s)); if (s != ST_THERMOS && s != ST_WATER) { ss(&b, " "); si(&b, stuff_n(s)); }
    gfx_text(x, y, buf, C_Y);
    b = sb(buf, sizeof buf);
    if (s < ST_BONES) ss(&b, "ON THE SLED");
    else switch (s) {
    case ST_BONES: ss(&b, "FOR THE WORKBENCH"); break;
    case ST_MEAL: ss(&b, "FEEDS SPUDS AND WORMS"); break;
    case ST_WORMS: ss(&b, "BAIT FOR THE JIG"); break;
    case ST_FAT: ss(&b, "BAIT FOR BIGGER FISH"); break;
    case ST_ARROWS: ss(&b, "FOR THE BOW"); break;
    case ST_TIPS: ss(&b, "THEY HURT THE WEREWOLF"); break;
    case ST_ORE: ss(&b, "SMELT IT IN THE SMITHY"); break;
    case ST_IRON: ss(&b, S.smithy == 1 ? "SMELT IT IN THE SMITHY" : "KEEP IT FOR SMELTING"); break;
    case ST_BARS: ss(&b, "AT HOME, FOR THE ANVIL"); break;
    case ST_HEADS: ss(&b, "ON YOUR ARROWS, THEY BREAK LESS"); break;
    case ST_SILVER: case ST_CORD: ss(&b, "AT HOME, FOR THE BENCH"); break;
    case ST_FIBRES: si(&b, TUN.cord_fibres); ss(&b, " MAKE A CORD"); break;
    case ST_FANGS: ss(&b, "SOMEONE MAY WANT IT"); break;
    case ST_BAKED: ss(&b, "FOOD"); break;
    case ST_SPUDS: si(&b, TUN.still_spuds); ss(&b, " MAKE A PUSKAR"); break;
    case ST_PUSKAR: ss(&b, "HEARTS"); ss(&b, " +"); si(&b, TUN.puskar_hearts); break;
    case ST_ROE: ss(&b, "FOOD"); ss(&b, " "); dur(&b, TUN.roe_food_min); break;
    case ST_THERMOS: if (S.thermos > 1) { ss(&b, "FULL IN"); ss(&b, " "); dur(&b, S.thermos - 1); } else { ss(&b, "HOT TEA"); ss(&b, " "); ss(&b, "READY"); } break;
    case ST_WATER: ss(&b, "AT HOME"); ss(&b, " "); si(&b, S.water * 100 / WATER_FULL); ss(&b, "%"); break;
    default: break;
    }
    gfx_text(x, y + DY, buf, C_W);
    b = sb(buf, sizeof buf);
    if (s == ST_PUSKAR || s == ST_ROE) { ss(&b, "ENERGY"); ss(&b, " +"); si(&b, s == ST_ROE ? TUN.energy_eat : TUN.puskar_energy); }
    else if (s == ST_THERMOS) { ss(&b, "ENERGY"); ss(&b, " "); ss(&b, "FULL"); }
    else if (s == ST_WATER && S.sled_water) ss(&b, "MORE ON THE SLED");
    gfx_text(x, y + 2 * DY, buf, C_W);
    if (s == ST_SPUDS || s == ST_PUSKAR || s == ST_ROE) gfx_text(x, y + 3 * DY, "NEVER GOES BAD", C_I);
}
static void ui_scroll(int x, int y, int up, int down) { if (up) gfx_text(x, y, "↑", C_Y); if (down) gfx_text(x + 9, y, "↓", C_Y); }
static void ui_tab_pack(int x, int y, int xr)
{
    enum { FW = 44, SW = 28, SH = 26, GRID = 105 };      /* the pitch of the places; the fish's rows get flatter as the pack grows */
    static uint8_t ftop, stop;                          /* the first row shown */
    char buf[32];
    uint8_t k[NST];
    int m = stuff_list(k), n = pack_grid(), cells = imax(pack_size(), n), rows = (cells + PACK_COLS - 1) / PACK_COLS, show = iclamp(rows, 4, 7), fh = GRID / show, gy = y + 12, sx = xr - ST_COLS * SW + 1;
    int fish = R.pack_card && R.pack_sel < n, sel = R.pack_card && !fish && m ? stuff_sel(k, m) : -1;
    if (!R.pack_card) ftop = stop = 0;
    if (fish) ftop = (uint8_t)iclamp(ftop, R.pack_sel / PACK_COLS - show + 1, R.pack_sel / PACK_COLS);
    ftop = (uint8_t)iclamp(ftop, 0, imax(0, rows - show));
    if (sel >= 0) stop = (uint8_t)iclamp(stop, sel / ST_COLS - ST_ROWS + 1, sel / ST_COLS);
    int srows = (m + ST_COLS - 1) / ST_COLS;
    stop = (uint8_t)iclamp(stop, 0, imax(0, srows - ST_ROWS));
    gfx_text(x, y, "FISH", C_Y); ui_scroll(x + 110, y, ftop > 0, ftop + show < rows);
    for (int i = ftop * PACK_COLS; i < imin(cells, (ftop + show) * PACK_COLS); i++) {
        int cx = x + i % PACK_COLS * FW, cy = gy + (i / PACK_COLS - ftop) * fh, mx = cx + (FW - 2) / 2, my = cy + (fh - 1) / 2, j = jar_at(i);
        ui_slot(cx, cy, FW - 2, fh - 1, fish && i == R.pack_sel);
        if (i < S.npack) draw_fish_item(S.pack[i].k, mx, my);
        else if (j >= 0) UNWOOD(draw_jar(j, S.jar[j] == 2 ? 1 + (fh >= 20) : 0, mx, my, 1));
        else if (map_at(i)) draw_map_icon(mx, my);
    }
    if (fish) {                                         /* the picked one, big, lies over the stuff (Silver) */
        int i = R.pack_sel, j = jar_at(i), px0 = xr - 154, mid = xr - 77;
        gfx_text(px0, y, i < S.npack ? item_name(S.pack[i].k) : j >= 0 ? LEG_NAME[j] : "TREASURE MAP", C_Y);
        if (i < S.npack) draw_fish_big(&S.pack[i], mid, gy); else if (j >= 0) UNWOOD(draw_jar(j, S.jar[j] == 2 ? 2 : 0, mid, gy + 44, S.jar[j] == 2 ? 3 : 4)); else draw_tmap(px0, gy + 14);
    } else {
        gfx_text(sx, y, "STUFF", C_Y);
        SB b = sb(buf, sizeof buf); ss(&b, "SLED"); ss(&b, " "); si(&b, S.nsled); ss(&b, "/"); si(&b, sled_cap()); gfx_text_right(xr, y, buf, S.nsled >= sled_cap() ? C_R : C_I);
        ui_scroll(sx + 44, y, stop > 0, stop + ST_ROWS < srows);
        for (int i = 0; i < ST_ROWS * ST_COLS; i++) {
            int cx = sx + i % ST_COLS * SW, cy = gy + i / ST_COLS * SH, j = i + stop * ST_COLS;
            if (j < m) ui_stuff(cx, cy, SW - 1, SH - 1, k[j], j == sel); else ui_slot(cx, cy, SW - 1, SH - 1, 0);
        }
    }
    int fy = gy + GRID + 9;
    ui_rect(x, fy - 6, xr - x, 1, U_WOOD);
    ui_about(x, fy, k, m);
    gfx_text_right(xr, fy, "STOCK", C_I);                /* how long what you have would last */
    SB b = sb(buf, sizeof buf); dur(&b, food_idle_min()); gfx_text_right(xr, fy + 11, buf, C_W); ui_spr(&SPR_food, xr - gfx_text_w(buf) - 10, fy + 15);
    b = sb(buf, sizeof buf); dur(&b, wood_idle_min()); gfx_text_right(xr, fy + 22, buf, C_W); draw_log_icon(TR_SPRUCE, xr - gfx_text_w(buf) - 17, fy + 23);
}
static void ui_tab_skills(int x, int y, int xr)
{
    static const char *const NAME[5] = {"FISHING", "COOKING", "WOODCUT", "CRAFTING", "SMITHING"};
    const int xp[5] = {S.fish_xp, S.cook_xp, S.wc_xp, S.craft_xp, S.smith_xp};
    char buf[16];
    for (int i = 0; i < 5; i++) {
        int ty = y + 1 + i * 34, pct = lv_pct(xp[i]);
        ui_slot(x, ty, 44, 30, 0);
        if (i == 0) draw_fish_item(IT_PR, x + 22, ty + 15);
        else if (i == 4) ui_spr(&SPR_i_hammer, x + 22, ty + 15);
        else { const Sprite *p = i == 1 ? &SPR_food : i == 2 ? &SPR_a_hatchet : &SPR_bucket; gfx_sprite_parts(p, 0, 0, 0, x + 22 - p->fw, ty + 15 - p->h, 0, 2); }
        gfx_text(x + 54, ty + 1, NAME[i], C_Y);
        SB b = sb(buf, sizeof buf); ss(&b, "LV "); si(&b, lv(xp[i])); gfx_text_right(xr, ty + 1, buf, C_W);
        ui_gauge(x + 54, ty + 12, xr - x - 54, 7, (xr - x - 56) * iclamp(pct, 0, 100) / 100, U_GRN);
        b = sb(buf, sizeof buf); si(&b, pct); ss(&b, "%"); gfx_text_right(xr, ty + 21, buf, C_I);
    }
}
static void ui_tab_winter(int x, int y, int xr)
{
    char buf[32];
    int e = S.energy / ENERGY_ONE, ty = y + 4;
    SB b;
#define UI_ROW(label, c, ...) do { b = sb(buf, sizeof buf); __VA_ARGS__; gfx_text(x, ty, label, C_I); gfx_text_right(xr, ty, buf, c); ui_rect(x, ty + 13, xr - x, 1, U_LOW); ty += 22; } while (0)
    UI_ROW("ALIVE", C_W, dur(&b, S.t - S.born));
    UI_ROW("RECORD", C_Y, if (S.record) dur(&b, S.record); else ss(&b, "-"));
    UI_ROW("FOOD", S.food <= 0 ? C_R : C_W, if (S.food <= 0) ss(&b, "STARVING"); else { si(&b, S.food / FOOD_ONE); ss(&b, "% "); dur(&b, S.food / food_rate()); });
    UI_ROW("ENERGY", e < TUN.energy_tired ? C_R : C_W, si(&b, e); ss(&b, "%"));
    UI_ROW("FOOD STOCK", C_W, dur(&b, food_idle_min()));
    UI_ROW("WOOD STOCK", C_W, dur(&b, wood_idle_min()));
    if (luck_on()) UI_ROW("FISH LUCK", C_G1, si(&b, S.luck_until - S.t); ss(&b, " MIN"));
#undef UI_ROW
}
/* The workbench's stores: a picture and how many, not "7S 7P" */
static void ui_stores(int x, int y)
{
    char buf[12];
    for (int i = 0; i < NTR; i++) {
        draw_log_icon(ST_WOOD[i], x, y + 1);
        SB b = sb(buf, sizeof buf); si(&b, *box_of(ST_WOOD[i])); x += 17 + gfx_text(x + 16, y, buf, C_W) + 8;
    }
    gfx_sprite(&SPR_c_bones, 0, x, y + 2, 0);
    SB b = sb(buf, sizeof buf); si(&b, S.bones); gfx_text(x + 23, y, buf, C_W);
}
static void ui_pack(void)
{
    static const char *const TAB[3] = {"PACK", "SKILLS", "WINTER"};
    enum { X = 6, Y = 37, W = 308, H = 186 };
    int tab = R.pack_card ? 0 : R.pack_tab, x = X + 12, on = 0, onw = 0;
    for (int i = 0; i < 3; i++) {                        /* the tabs stand on the frame */
        int w = gfx_text_w(TAB[i]) + 18, up = i == tab;
        ui_rect(x, Y - 15, w, 16, U_INK); ui_rect(x + 1, Y - 14, w - 2, 15, up ? U_BG : U_SLOT); ui_rect(x + 1, Y - 14, w - 2, 1, up ? R.pack_card ? U_LIT : U_AMB : U_WOOD);
        if (up) { on = x; onw = w; }
        gfx_text(x + 9, Y - 9, TAB[i], up ? C_Y : C_I);
        x += w + 4;
    }
    ui_box(X, Y, W, H, C_K, C_B1);
    ui_rect(on + 1, Y, onw - 2, 5, U_BG);
    if (tab == 0) ui_tab_pack(X + 10, Y + 8, X + W - 10); else if (tab == 1) ui_tab_skills(X + 10, Y + 8, X + W - 10); else ui_tab_winter(X + 10, Y + 8, X + W - 10);
}
