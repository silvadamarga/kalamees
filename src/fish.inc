/* Fish that move by themselves (Dec 29; Silver: "even more realistic movements", the ways of each kind are Claude's). Each kind has pictures at a few lengths
 * (art/png/fish: a beat of the tail, gliding, standing, turning round), never scaled, so the pixels stay whole; one on the hook, in a net or on the ice is bent
 * along its spine here. Included in game.c. It only draws: the rules, the meter and the save know nothing of it, and it has dice of its own.
 * Lengths of free fish are half px, times ms, angles 4096 = once round (652 = a radian): psi 0 looks right, 2048 left; pit: nose down. */

enum { FK = 17 };                                          /* points of a spine: 0 the tail's tip .. FK - 1 the snout */
typedef struct { int16_t yaw[FK], pit[FK], roll; uint8_t gasp; } FishPose;
typedef struct { const uint8_t *map; int thin, top, ice0, ice1, hole0, hole1; } FishLook;   /* thin: half there; nothing over row top; of rows ice0 .. ice1 - 1 only the columns hole0 .. hole1 - 1 */
enum { FR_BEAT = 0, FR_GLIDE = 8, FR_STAND = 9, FR_TURN = 11, FR_LONG = 17 };             /* frames of its strip; the last two are straight, mouth shut and open */

static int fsin(int a)                                     /* sine * 16384 (Bhaskara) */
{
    int d = a & 2047, q = d * (2048 - d) >> 4;
    q = (int)(16384 * (int64_t)(16 * q) / (5 * (2048 * 2048 >> 4) - 4 * q));
    return a & 2048 ? -q : q;
}
static int fcos(int a) { return fsin(a + 1024); }
static int f_atan(int x)                                   /* x * 4096 */
{
    int s = x < 0 ? -1 : 1, v = iabs(x), in = v > 4096 ? 16777216 / v : v, r = in * 652 / (4096 + (in * in >> 12) * 1147 / 4096);
    return s * (v > 4096 ? 1024 - r : r);
}
static int f_ease(int t, int ms) { int v = iclamp(t * 256 / imax(1, ms), 0, 256); return v * v / 256 * (768 - 2 * v) / 256; }      /* 0..256 */

/* ------------------------------------------------------------------ drawing */
static FishLook fish_look(int wx, int row, int mine)       /* wx, row: the world's; as water_map() has it */
{
    FishLook k = {on_black(wx) ? 0 : water_map(row), !mine && R.jig_x && R.jig_bite && !R.act && iabs(wx - R.jig_x) < FIGHT_CLEAR, vy(62), 0, 0, 0, 0};
    return k;
}
static const Sprite *fish_spr(int kind, int len)           /* the picture nearest to that length, px */
{
    const Sprite *const *s = FISH_SPR[kind - 1];
    const uint8_t *l = FISH_LEN[kind - 1];
    int z = 0;
    while (z < FISH_SIZES - 1 && l[z + 1] && l[z] + l[z + 1] < 2 * len) z++;
    return s[z];
}
static int fish_half(int kind, int len) { return imax(1, len * FISH_HALF[kind - 1] / 256); }      /* half its height */
/* In a place of the pack, on a card, on the radio: the longest strip that fits, or a still (little_frame) */
static const Sprite *fish_little(int kind)
{
    static const uint8_t LONGEST[15] = {17, 34, 28, 17, 33, 15, 0, 27, 26, 0, 27, 21, 34, 34, 0};
    int k = fish_ok(kind) - 1, z = 0;
    if (!LONGEST[k]) return k == F_BREAM - 1 ? &SPR_small_bream : k == F_SALMON - 1 ? &SPR_small_salmon : &SPR_small_wels;
    while (z < FISH_SIZES - 1 && FISH_SPR[k][z + 1] && FISH_LEN[k][z + 1] <= LONGEST[k]) z++;
    return FISH_SPR[k][z];
}
static int little_frame(const Sprite *s) { return s->frames > 1 ? FR_BEAT + (int)(R.now / 110 & 7) : 0; }
static void fish_dot(int x, int y, uint8_t c, const FishLook *k)
{
    if (x < 0 || x >= SCREEN_W || y < k->top || y < 0 || y >= SCREEN_H || (k->thin && ((x ^ y) & 1)) || (y >= k->ice0 && y < k->ice1 && (x < k->hole0 || x >= k->hole1))) return;
    g_fb[y * SCREEN_W + x] = k->map ? k->map[c] : c;
}
/* Frame f with its middle (the point it turns about) at screen x, y; tilt: nose down, by whole columns */
static void fish_frame(const Sprite *s, int f, int x, int y, int flip, int tilt, const FishLook *k)
{
    if (x + s->ax < 0 || x - s->ax > SCREEN_W || s->fw > PW || s->h > PH) return;
    mset(px_, GFX_KEY, PW * PH);
    gfx_sprite_into(px_, PW, PH, s, f, 0, 0, 0);
    for (int i = 0; i < s->fw; i++) {
        int d = flip ? s->ax - i : i - s->ax, down = (d * tilt + (1 << 13)) >> 14;
        for (int j = 0; j < s->h; j++) if (px_[j * PW + i] != GFX_KEY) fish_dot(x + d, y + j - s->ay + down, px_[j * PW + i], k);
    }
}
/* A swimming fish: where it looks (psi), to which side it turns, nose down (pit), where in the beat (ph) */
static void fish_free(int kind, int len, int x, int y, int psi, int left, int pit, int ph, int go, const FishLook *k)      /* go: 0 stands, 1 glides, 2 swims */
{
    int a = psi & 4095, f, flip;
    if (a > 2048) a = 4096 - a;                            /* 0 right .. 2048 left */
    if (a < 170 || a > 1878) {
        flip = a > 1024;
        f = go == 2 ? FR_BEAT + (ph >> 9 & 7) : go ? FR_GLIDE : FR_STAND + (int)(R.now / 380 & 1);
    } else {                                               /* the strip turns from right to left */
        flip = !left; if (flip) a = 2048 - a;
        f = FR_TURN + iclamp((a - 170) * 6 / 1708, 0, 5);
    }
    fish_frame(fish_spr(kind, len), f, x, y, flip, fsin(pit) * fcos(psi) / 16384, k);
}
/* Its straight picture laid along a spine: hold is the point of it (0 the tail's tip, 256 the snout) that lies at screen x, y. The outline is drawn anew, so it stays whole. */
static void fish_bend(int kind, int len, const FishPose *p, int hold, int x, int y, const FishLook *k)
{
    const Sprite *s = fish_spr(kind, len);
    static struct { int x, y; int16_t dx, dy; } st[2 * PW];
    int n = 2 * s->fw, sx = 0, sy = 0, at = 0, near_ = 1 << 30, x0 = 1 << 30, x1 = -x0, y0 = x0, y1 = -x0, cr = fcos(p->roll) >> 4, sr = fsin(p->roll) >> 4;
    if (s->fw > PW || s->h > PH) return;
    len = 0;
    for (int z = 0; z < FISH_SIZES; z++) if (FISH_SPR[kind - 1][z] == s) { len = FISH_LEN[kind - 1][z]; break; }
    mset(px_, GFX_KEY, PW * PH);
    gfx_sprite_into(px_, PW, PH, s, FR_LONG + (p->gasp != 0), 0, 0, 0);
    for (int i = 0; i < n; i++) {
        int q = ((i - 2 * s->ax) * 128 + 64) / imax(1, len) + 141, e = iclamp(q, 0, 255) * (FK - 1), w = e & 255;      /* 141: the point the pictures turn about */
        e >>= 8;
        int yaw = p->yaw[e] + (p->yaw[e + 1] - p->yaw[e]) * w / 256, pit = p->pit[e] + (p->pit[e + 1] - p->pit[e]) * w / 256;
        int cy = fcos(yaw) >> 4, ny = fsin(yaw) >> 4, cp = fcos(pit) >> 4, np = fsin(pit) >> 4;      /* * 1024 */
        sx += cy * cp >> 10; sy += np;                     /* 1024: half a px */
        st[i].x = sx; st[i].y = sy;
        st[i].dx = (int16_t)(((-np * cy >> 10) * cr - ny * sr) >> 10); st[i].dy = (int16_t)(cp * cr >> 10);
        if (iabs(q - hold) < near_) { near_ = iabs(q - hold); at = i; }
    }
    int hx = st[at].x, hy = st[at].y;
    for (int i = 0; i < n; i++) {                          /* px * 256, from the held point */
        st[i].x = (st[i].x - hx) / 8; st[i].y = (st[i].y - hy) / 8;
        x0 = imin(x0, st[i].x); x1 = imax(x1, st[i].x); y0 = imin(y0, st[i].y); y1 = imax(y1, st[i].y);
    }
    int ox = BW / 2 - ((x0 + x1) >> 9), oy = BW / 2 - ((y0 + y1) >> 9);
    mset(bent_, GFX_KEY, BW * BW);
#define KEYED(i, j) ((i) < 0 || (j) < 0 || (i) >= s->fw || (j) >= s->h || px_[(j) * PW + (i)] == GFX_KEY)
    for (int pass = 0; pass < 2; pass++)                   /* what falls near a pixel's middle goes over the rest */
        for (int i = 0; i < n; i++) for (int j = 0; j < 2 * s->h; j++) {
            int c = i >> 1, r = j >> 1;
            uint8_t v = px_[r * PW + c];
            if (v == GFX_KEY || (v == C_K && (KEYED(c - 1, r) || KEYED(c + 1, r) || KEYED(c, r - 1) || KEYED(c, r + 1)))) continue;
            int d = (2 * (j - 2 * s->ay) + 1) * 64, X = st[i].x + (st[i].dx * d >> 10) + 128, Y = st[i].y + (st[i].dy * d >> 10) + 128, off = iabs((X & 255) - 128) + iabs((Y & 255) - 128);
            if (off > (pass ? 90 : 190)) continue;
            X = (X >> 8) + ox; Y = (Y >> 8) + oy;
            if (X > 0 && X < BW - 1 && Y > 0 && Y < BW - 1) bent_[Y * BW + X] = v;
        }
    for (int j = 1; j < BW - 1; j++) for (int i = 1; i < BW - 1; i++) {
        const uint8_t *b = bent_ + j * BW + i;
        if (*b != GFX_KEY) fish_dot(x - ox + i, y - oy + j, *b, k);
        else if (b[-1] != GFX_KEY || b[1] != GFX_KEY || b[-BW] != GFX_KEY || b[BW] != GFX_KEY) fish_dot(x - ox + i, y - oy + j, C_K, k);
    }
}
/* The tail's beat laid on a spine that already points somewhere: a how far it goes (of its length * 4096), ph where in the beat, shake its head's swing just now.
 * The wave runs back and grows; the tail's blade comes a little after its root. */
static void fish_wave(FishPose *p, int kind, int a, int ph, int shake)
{
    static const uint16_t W[NFISH - 1] = {3482, 3686, 3891, 3482, 4710, 3482, 2867, 3891, 3891, 3482, 3686, 3482, 3482, 6144, 4506};      /* how many waves lie on its body, 4096 = one */
    int w = W[kind - 1], k = w * 6434 >> 10, eel = kind == F_EEL, amp = imin(1178, a * 10), full = imin(256, a * 256 / 492);
    for (int i = 0; i < FK; i++) {
        int q = i * 4096 / (FK - 1), b = 4096 - q;         /* * 4096: from the tail's tip, from the snout */
        if (eel) {
            int g = (5120 - q * 95 / 100) * amp >> 12;
            p->yaw[i] = (int16_t)(p->yaw[i] + ((fcos(ph + (w * q >> 12)) * 391 >> 14) * g >> 12));
            p->pit[i] = (int16_t)(p->pit[i] + ((fsin(ph + (w * q >> 12) + 1350) * 326 >> 14) * g >> 12));
            continue;
        }
        int f = ph - (w * b >> 12), A = a * (655 - (1720 * b >> 12) + (5161 * (b * b >> 12) >> 12)) >> 12, d = a * (-1720 + (10322 * b >> 12)) >> 12;
        int y = f_atan((-d * fsin(f) + (A * k >> 12) * fcos(f)) >> 14);
        y += (iclamp((b - 3277) * 5, 0, 4096) * 358 >> 12) * (fsin(f + 665) * full >> 14) >> 8;
        y += shake * (iclamp((q - 2253) * 24 / 10, 0, 4096) - 55 * iclamp((2867 - q) * 16 / 10, 0, 4096) / 100) >> 12;
        p->pit[i] = (int16_t)(p->pit[i] - (fcos(p->yaw[i]) < 0 ? -y : y) / 5);      /* seen a little from above */
        p->yaw[i] = (int16_t)(p->yaw[i] + y);
    }
}
static int fish_breath(uint32_t t, uint32_t ms) { return t % ms * 100 / ms < 35; }

/* ------------------------------------------------------------------ free fish */
typedef struct {
    uint8_t kind, st; int8_t dir, way; int16_t kx, ky;     /* kind, kx, ky: which one it is in swim() */
    int x, y, v;                                           /* px * 256: in the world, over or under its row; along its nose, a second */
    int psi, to, pit, pto;                                 /* where it looks and wants to: 0 right, 2048 left, more or less by whole turns */
    int f, fc, a, ac, ph;                                  /* the tail: beats * 1000 a second, how far (sw_wave), and what is asked; ph * 256 */
    int coil, cto, brake, wait;                            /* 0..256; wait: ms to the next thing it does */
    int home, floor, room;                                       /* where it keeps, px over or under its row; the lowest its middle gets; % of its pace, less with little room */
    uint32_t last, dice, turned;
} Swimmer;
#define SW_NEW 99999
static Swimmer sw_fish[44];
static int sw_n;
static int sw_dice(Swimmer *f, int lo, int hi) { f->dice = hash32(f->dice + 0x9e3779b9u); return lo + (int)(f->dice % (uint32_t)(hi - lo + 1)); }
enum { SWP_FLICK, SWP_PIKE, SWP_BREAM, SWP_CRUISE, SWP_HUNT };
static const struct { uint8_t plan, hover; int16_t f, a, go, glide; } SW_WAY[NFISH] = {      /* hover: how often it stops, %; beats * 1000 a second, how far the tail goes * 4096, ms it swims and glides */
    {SWP_FLICK, 50, 3000, 512, 800, 850}, {SWP_FLICK, 50, 3000, 512, 800, 850}, {SWP_PIKE, 0, 0, 0, 0, 0}, {SWP_CRUISE, 40, 2200, 450, 900, 700}, {SWP_FLICK, 10, 3300, 480, 450, 750},
    {SWP_CRUISE, 30, 900, 450, 1700, 1100}, {SWP_FLICK, 60, 3400, 500, 450, 500}, {SWP_BREAM, 0, 0, 0, 0, 0}, {SWP_CRUISE, 0, 1700, 430, 1500, 1000}, {SWP_CRUISE, 35, 2400, 450, 700, 900},
    {SWP_CRUISE, 0, 1100, 420, 1500, 900}, {SWP_CRUISE, 10, 2000, 430, 1000, 800}, {SWP_FLICK, 25, 2300, 470, 800, 1000}, {SWP_HUNT, 0, 2100, 440, 1100, 900}, {SWP_CRUISE, 0, 1350, 410, 1900, 500},
    {SWP_CRUISE, 0, 650, 460, 2300, 1300}};
/* The weather (Silver, Dec 27: "take into account the weather as well and big fish near bottom"; the numbers are Claude's). The kind the forecast says bites well is the liveliest. Of the
 * others some like it and some don't: clear frost and blizzards slow them down and send them deeper, a thaw and low pressure wake them, under a full moon the night's hunters are about. */
static const struct { int8_t pace, night, deep; } SW_WX[NWEATHER] = {      /* % quicker or slower; the same for burbot, eel, wels and zander; half px deeper */
    {-15, -10, 10}, {-8, -5, 6}, {-35, -20, 22}, {14, 8, -8}, {12, 14, -4}, {-18, 22, 4}, {-4, 4, 2}, {8, -12, -6}, {-6, 6, 0}};
static int sw_wx(void)
{
    static uint32_t t; static int k;
    if (t != R.now || !t) { t = R.now; k = wx_kind(wx_now()); }
    return k;
}
static int sw_pace(int kind)                               /* % */
{
    int k = sw_wx();
    if (WEATHER[k].fish == kind) return 130;
    return 100 + (kind == F_BURBOT || kind == F_EEL || kind == F_WELS || kind == F_ZANDER ? SW_WX[k].night : SW_WX[k].pace);
}
/* How far over the bottom it keeps, half px; 0: at the row swim() has for it. The big ones are down there, and those that feed there. The asp hunts near the ice, where the kirp gets it. */
static const uint8_t SW_OVER[NFISH] = {[F_TROUT] = 8, [F_PIKE] = 42, [F_BURBOT] = 5, [F_RUFF] = 6, [F_BREAM] = 12, [F_ZANDER] = 62, [F_SALMON] = 16, [F_WELS] = 10};
static int sw_bottom(int wx)                               /* the bottom's row under world column wx, half px */
{
    int low = 2 * (SCREEN_H - TUN.foot_h) - 4;
    if (on_black(wx)) {
        int e = imin(wx - BLACK_ICE0, BLACK_ICE1 - wx), d = BLACK_D - 13;
        while (d > 20 && black_in(d) >= e) d -= 2;
        return imin(low, 2 * (vy(GROUND_Y) + d));
    }
    return imin(low, 2 * bed_y[iclamp(wx - cam, 0, SCREEN_W - 1)]);
}
static void sw_beat(Swimmer *f, int hz, int a) { f->fc = hz; f->ac = a; f->brake = 0; }
static void sw_glide(Swimmer *f) { f->fc = imin(f->f, 1000); f->ac = 50; }
static void sw_turn(Swimmer *f, int way) { f->dir = (int8_t)-f->dir; f->way = (int8_t)way; f->to += 2048 * way; f->turned = R.now; }
static void sw_depth(Swimmer *f, int y0, int y1, int most) { f->pto = iclamp((sw_dice(f, y0, y1) - f->y / 256) * 13, -most, most); }
/* What it does next, and for how long. wall: it nears the end of its water */
static int sw_next(Swimmer *f, int wall, int y0, int y1)
{
    int st = f->st, plan = SW_WAY[f->kind].plan, pace = sw_pace(f->kind), hz = SW_WAY[f->kind].f * pace / 100 * f->room / 100, a = SW_WAY[f->kind].a, rest = 200 - pace;      /* rest: slow weather, long stops */
    f->cto = 0;
    if (wall && st < 10) {                                 /* brakes, comes round and swims on */
        if (plan == SWP_PIKE) { f->st = 11; sw_turn(f, sw_dice(f, 0, 1) ? 1 : -1); sw_beat(f, 1000, 290); f->pto = 0; return 1200; }
        f->st = 10; f->brake = 170; f->pto = 0; return 160;
    }
    if (st == 10) { f->st = 0; sw_turn(f, sw_dice(f, 0, 1) ? 1 : -1); sw_beat(f, imax(1000, hz * 7 / 10), 390); return plan == SWP_BREAM || hz < 1500 ? 1100 : 550; }
    if (st == 11) { f->st = 0; sw_beat(f, 700, 115); f->brake = 130; return 600; }
    switch (plan) {
    case SWP_PIKE:                                          /* hangs there with its fins at work, draws itself into an S, shoots off and glides */
        f->st = (uint8_t)((st + 1) % 5);
        if (st == 0) { sw_beat(f, 700, 115); f->brake = 150; f->pto = 0; return sw_dice(f, 1500, 3200) * rest / 100; }
        if (st == 1) { f->cto = 256; return 300; }
        if (st == 2) { sw_depth(f, y0, y1, 78); sw_beat(f, 5200, 655); return 420; }
        if (st == 3) { sw_beat(f, 2600, 410); return 350; }
        sw_glide(f); f->pto = 0; return 1500;
    case SWP_BREAM:                                         /* slow; now and then nose down, it picks at the bottom */
        f->st = (uint8_t)(st == 1 && sw_dice(f, 0, 9) < 4 ? 0 : (st + 1) % 5);
        if (st == 0) { sw_beat(f, 1350, 410); sw_depth(f, y0, y1, 50); return 1500; }
        if (st == 1) { sw_glide(f); f->pto = 0; return 800; }
        if (st == 2) { sw_beat(f, 900, 145); f->brake = 256; f->pto = 270; return 1000; }
        if (st == 3) { f->pto = 330; return 900; }
        sw_beat(f, 1300, 370); f->pto = -90; return 700;
    default:
        if (st == 0) { f->st = 1; sw_depth(f, y0, y1, 90); sw_beat(f, hz * sw_dice(f, 88, 112) / 100, a); return SW_WAY[f->kind].go * sw_dice(f, 75, 130) / 100; }
        if (st == 1) { f->st = sw_dice(f, 0, 99) < SW_WAY[f->kind].hover * rest / 100 ? 2 : plan == SWP_HUNT && sw_dice(f, 0, 4) == 0 ? 4 : 0; sw_glide(f); return SW_WAY[f->kind].glide * sw_dice(f, 70, 130) / 100 * rest / 100; }
        if (st == 2) { f->st = 3; f->brake = 256; f->pto = 0; return 500; }      /* stops and looks about */
        if (st == 4) { f->st = 5; f->cto = 150; return 180; }
        if (st == 5) { f->st = 1; sw_beat(f, 4300, 600); return 380; }           /* after something */
        f->st = 0; sw_beat(f, 800, 125); f->brake = 80; return sw_dice(f, 600, 1500) * rest / 100;
    }
}
/* One that belongs to the school of l: turns a moment after it, and keeps its place beside it */
static int sw_follow(Swimmer *f, const Swimmer *l)
{
    int late = 90 + (int)(hash32((uint32_t)f->kx) % 130u), gap = ((l->x - 512 * l->kx) - (f->x - 512 * f->kx)) / 256 * f->dir;      /* px it is behind its place */
    f->cto = 0;
    f->pto = iclamp((l->y - f->y) / 256 * 16, -130, 130);      /* each its own row, so the same height over it */
    if (f->dir != l->dir && (int32_t)(R.now - l->turned) >= late) { sw_turn(f, l->way ? l->way : 1); sw_beat(f, 3300, 490); return 420; }
    if (f->dir != l->dir) { sw_glide(f); return 30; }
    if (gap > 5) { sw_beat(f, 2500 + imin(1500, gap * 60), 450); return 200; }
    sw_glide(f); f->brake = gap < -4 ? 90 : 0; return 110;
}
#define SW_TO(v, to, rate) ((v) += ((to) - (v)) * imin(1000, dt * (rate)) / 1000)
static void sw_step(Swimmer *f, int len, int dt, int x0, int x1, int y0, int y1, const Swimmer *lead)      /* x0..x1, y0..y1: its water, px */
{
    int x = f->x / 256, m = imin(20 + len * 6 / 10, (x1 - x0) / 4), wall = f->dir > 0 ? x > x1 - m : x < x0 + m;
    if (f->st == 1 && SW_WAY[f->kind].plan == SWP_PIKE && (f->dir > 0 ? x > x1 - 110 : x < x0 + 110)) wall = 1;      /* no room for a dash */
    f->wait -= dt;
    if (wall && !lead && f->st < 10 && f->wait > 0 && iabs(f->to - f->psi) < 200) f->wait = 0;
    for (int i = 0; i < 4 && f->wait <= 0; i++) f->wait += lead ? sw_follow(f, lead) : sw_next(f, wall, y0, y1);
    SW_TO(f->f, f->fc, 9); SW_TO(f->a, f->ac, f->ac > f->a ? 9 : 5);
    f->ph = (f->ph + f->f * dt * 262 / 250) & 0xfffff;     /* 4096 * 256 / 1000000; one beat, so that it never runs over */
    int want = 174 * len / 100 * (f->f / 10) / 41 * imin(369, f->a) / 9, v = f->v / 256;      /* a beat takes it two thirds of its length on */
    if (want > f->v) f->v += (want - f->v) / 16 * (fcos(f->ph >> 7) * 35 / 16384 + 100) * dt / 1488;      /* it surges twice a beat */
    else f->v -= f->v / 16 * dt / 100 * (55 + v + f->brake) / 63;
    int d = f->to - f->psi;
    int rate = (1434 + 2086 * imin(256, v * 256 / len) / 256 + 10 * f->coil) * dt / 1000 * imin(256, 90 + iabs(d) * 14 / 25) / 256;
    f->psi += iclamp(d, -imax(1, rate), imax(1, rate));
    int lost = f->y / 256 < y0 - 3 ? f->y / 256 - y0 : f->y / 256 > y1 + 3 ? f->y / 256 - y1 : 0;      /* over or under where it keeps: it swims back there */
    if (lost) f->pto = iclamp(-lost * 14, -190, 190);
    SW_TO(f->pit, f->pto, lost ? 6 : 3); SW_TO(f->coil, f->cto, 14);
    int cp = fcos(f->pit), go = f->v / 16 * dt / 63;      /* px * 256 */
    f->x += (int)((int64_t)(go * fcos(f->psi) >> 14) * cp >> 14); f->y += go * fsin(f->pit) >> 14;
    f->x = iclamp(f->x, (x0 - 6) * 256, (x1 + 6) * 256); if (f->y > f->floor * 256) SW_TO(f->y, f->floor * 256, 14);
    if (iabs(f->psi) > 12000 && iabs(d) < 20) {            /* whole turns off again */
        int by = f->psi > 0 ? -8192 : 8192;
        f->psi += by; f->to += by;
    }
}
static Swimmer *sw_find(int kind, int x, int y)
{
    for (int i = 0; i < sw_n; i++) if (sw_fish[i].kind == kind && sw_fish[i].kx == x && sw_fish[i].ky == y) return sw_fish + i;
    return 0;
}
/* swim()'s fish. x, y: where its middle starts, it has d px of room (the world's); seed: a school shares it; len: px */
static void sw_swim(int kind, int x, int y, int d, uint32_t seed, int len)
{
    static struct { uint32_t seed; int16_t x, y; uint8_t kind; } head;      /* the last one that was no follower */
    int same = head.kind == kind && head.seed == seed && (head.x != x || head.y != y);
    if (!same) { head.kind = (uint8_t)kind; head.seed = seed; head.x = (int16_t)x; head.y = (int16_t)y; }
    if (x + d + len < cam || x - len > cam + SCREEN_W) return;
    Swimmer *f = sw_find(kind, x, y), *lead = same ? sw_find(kind, head.x, head.y) : 0;
    len *= 2;
    int x0 = 2 * x, x1 = 2 * (x + d), dt = 0;
    if (!f) {
        if (sw_n >= (int)(sizeof sw_fish / sizeof sw_fish[0])) return;
        f = sw_fish + sw_n++;
        mset(f, 0, sizeof *f);
        f->kind = (uint8_t)kind; f->kx = (int16_t)x; f->ky = (int16_t)y; f->dice = hash32(seed + (uint32_t)x * 31u);
        f->x = lead ? lead->x + 512 * (x - head.x) : 256 * sw_dice(f, x0 + (x1 - x0) / 4, x1 - (x1 - x0) / 4);
        f->dir = (int8_t)(lead ? lead->dir : sw_dice(f, 0, 1) ? 1 : -1); f->psi = f->to = f->dir > 0 ? 0 : 2048;
        f->home = SW_NEW; f->last = R.now;
        dt = 16;
    }
    dt = imax(dt, (int)imin(50, (int)(R.now - f->last)));
    f->last = R.now;
    /* how deep: over the bottom or at its own row, deeper in bad weather, the bigger of a kind lower than the small ones, and never in the ground */
    int row = 2 * vy(y) + 1, half = 2 * fish_half(kind, len / 2), low = 1 << 20;
    for (int i = -1; i < 5; i++) low = imin(low, sw_bottom((f->x / 256 + f->dir * i * imin(len / 2, kind == F_TROUT || kind == F_SALMON ? 13 : 22)) / 2));      /* it sees it come; in the first river's V later, or all three there swim in one row */
    low -= half * 11 / 10 + 2;
    int pct = len * 50 / imax(1, hook_len(kind, 0)), deep = SW_WX[sw_wx()].deep * (WEATHER[sw_wx()].fish != kind), over = kind == F_EEL ? 60 + (148 - y) * 5 / 2 : SW_OVER[kind];      /* the eels one over the other */
    int home = (over ? low - over * imax(20, 100 - 2 * deep - 3 * (pct - 100) / 2) / 100 : (kind == F_GRAYLING ? 2 * vy(80) : row) + deep + (pct - 100)) - row;      /* grayling near the ice, trout under them, as the kirp finds them */
    home = imax(imin(home, low - row), 2 * vy(62) + half + 8 - row);
    if (f->home == SW_NEW) { f->floor = low - row; f->home = home; f->y = 256 * (lead ? lead->y / 256 : home); }
    f->room = iclamp((x1 - x0) * 100 / (5 * len), 60, 100);
    f->floor += iclamp(low - row - f->floor, -imax(1, dt / 8), imax(1, dt / 8));      /* the bottom has steps, it goes over them smoothly */
    f->home += iclamp(home - f->home, -imax(1, dt / 10), imax(1, dt / 10));
    if (dt > 0) sw_step(f, len, dt, x0, x1, f->home - 8, f->home + 5, lead && lead != f ? lead : 0);
    FishLook k = fish_look(f->x / 512, y, 0);
    fish_free(kind, len / 2, f->x / 512 - cam, (row + f->y / 256) / 2, f->psi, f->to > f->psi, f->pit, f->ph >> 8, f->a > 200 ? 2 : f->v / 256 * 6 > len, &k);
}

/* ------------------------------------------------------------------ fish that do as they are told */
static void pose_still(FishPose *p, int psi, int pit) { for (int i = 0; i < FK; i++) { p->yaw[i] = (int16_t)psi; p->pit[i] = (int16_t)pit; } p->roll = 0; p->gasp = 0; }
/* fish_at()'s: its mouth at mx. on: it hangs on the hook and pulls at it; else it comes up to the bait, slowly */
static void fish_hang(int kind, int len, int mx, int y, int flip, int mine, int on)
{
    FishPose p; FishLook k = fish_look(mx, y, mine);
    uint32_t t = R.now + (uint32_t)kind * 377u + (uint32_t)(mx & 63) * 91u;
    if (!on) { fish_free(kind, len, mx - cam + (flip ? 1 : -1) * len * 115 / 256, vy(y), flip ? 2048 : 0, 0, 0, (int)(t * 4u), 2, &k); return; }
    int fit = (int)(t % 2600u), wild = fit < 900 ? 256 - f_ease(fit - 500, 400) : f_ease(fit - 2350, 250);      /* it pulls, then hangs and gets its breath */
    int beat = (int)(t * 6u) + (fsin(fit * 4096 / 2600) * wild >> 10);      /* faster as it pulls */
    pose_still(&p, flip ? 2048 : 0, -60 - 80 * (256 - wild) / 256 + (wild * fsin((int)t * 9) >> 17));
    fish_wave(&p, kind, 170 + wild * 13 / 10, beat * 2, (int)((int64_t)wild * fsin((int)(t * 17u)) * 9 >> 17) / 8);
    p.roll = (int16_t)((256 - wild) * (180 + (fsin((int)t * 2) >> 8)) / 256);
    p.gasp = (uint8_t)(wild > 100 || fish_breath(t, 900));
    fish_bend(kind, len, &p, 256, mx - cam, vy(y), &k);
}
/* The live bait: hooked through the back, it swims round to the other side when its leg of the way is over */
static void fish_bait(int kind, int len, int x, int y, int back, int in, int wild, uint32_t seed)
{
    FishLook k = fish_look(x, y, 0);
    uint32_t t = R.now + seed * 137u;
    int e = f_ease(in - 60, 420);
    fish_free(kind, len, x - cam, vy(y), wild == 2 ? 2048 * back : 2048 * (back ? e : 256 + e) / 256, 1, 0, (int)(t * (wild ? 19u : 8u)), 2, &k);
}
/* In the net: it hangs in the meshes and jerks now and then */
static void fish_net(int kind, int len, int x, int y, int flip, uint32_t seed)
{
    FishPose p; FishLook k = fish_look(x, y, 1);
    uint32_t t = R.now + seed * 1871u;
    int in = (int)(t % 5200u), wild = in < 700 ? 256 - f_ease(in - 300, 400) : 0;
    pose_still(&p, flip ? 2048 : 0, (int)(hash32(seed) % 260u) - 130);
    fish_wave(&p, kind, 45 + 2 * wild, (int)(t * (wild ? 16u : 3u)), 0);
    p.gasp = (uint8_t)fish_breath(t, 1300);
    fish_bend(kind, len, &p, 141, x - cam, vy(y), &k);
}
/* Off under the ice, seen t ms after it is free: it looks back from look0 to look1 */
static void fish_off(int kind, int len, int x, int y, int side, int t, int look0, int look1, int beat)
{
    FishLook k = fish_look(x, y, 1);
    int e = look1 > look0 ? f_ease(t - 80 - look0, 420) - f_ease(t - 80 - look1, 300) : 0;
    fish_free(kind, len, x - cam, vy(y), (side > 0 ? 0 : 2048) + 2048 * e / 256, t < look1, imax(0, 260 - t * 260 / 700), beat, t < look1 && t >= look0 ? 0 : 2, &k);      /* down from the hole at first */
}
/* On the line, as fish_pose() has it: the mouth is held at screen x, y, and the body comes after, where the mouth pointed a moment ago */
static void fish_hooked(int kind, int len, int x, int y, int shake, int hole)
{
    static struct { uint32_t last; int acc, kind; int16_t was[24][2]; } h;      /* every 16 ms */
    FishPose p; FishLook k = fish_look(x + cam, vy_row(y), 1);
    int psi = (256 - R.f_turn) * 4, pit = -R.f_ang * 1024 / 5760, dt = (int)(R.now - h.last);
    if (dt < 0 || dt > 250 || h.kind != kind) { for (int i = 0; i < 24; i++) { h.was[i][0] = (int16_t)psi; h.was[i][1] = (int16_t)pit; } h.kind = kind; dt = 0; h.acc = 0; }
    h.last = R.now;
    for (h.acc += dt; h.acc >= 16; h.acc -= 16) {
        for (int i = 23; i > 0; i--) { h.was[i][0] = h.was[i - 1][0]; h.was[i][1] = h.was[i - 1][1]; }
        h.was[0][0] = (int16_t)psi; h.was[0][1] = (int16_t)pit;
    }
    int lag = imin(330, 170 + len * 4);
    for (int i = 0; i < FK; i++) {
        int b = (FK - 1 - i) * lag, n = iclamp(b >> 8, 0, 22), w = b & 255;
        p.yaw[i] = (int16_t)(h.was[n][0] + (h.was[n + 1][0] - h.was[n][0]) * w / 256);
        p.pit[i] = (int16_t)(h.was[n][1] + (h.was[n + 1][1] - h.was[n][1]) * w / 256);
    }
    p.roll = (int16_t)(R.f_beat < 50 ? imin(256, iabs(pit) / 3) * (170 + (fsin((int)R.now * 2) >> 7)) / 256 : 0);      /* drawn up it tires and rolls on its side a little */
    p.gasp = 1;
    fish_wave(&p, kind, imin(720, R.f_beat * 41 / 4), (int)(R.f_tail % 1024u) * 4, shake ? fsin((int)(R.now * 19u)) * 360 >> 14 : 0);
    if (hole) { k.top = 17; k.ice0 = vy(52); k.ice1 = vy(62); k.hole0 = hole - 5 - cam; k.hole1 = hole + 6 - cam; }
    if (y < vy(52)) k.map = 0;
    fish_bend(kind, len, &p, 256, x, y, &k);
}
/* On the ice, ms after it came down: FISH_FLOP, 30 a second: where its middle is (1/256 of its length), how it is rolled, its mouth, then which way 9 points of its spine
 * look, tail to snout. dx, up: how far on its middle is and how far over the ice, px */
static void flop_pose(int kind, int len, int flip, int ms, FishPose *p, int *dx, int *up)
{
    enum { LAST = FLOP_FRAMES - 1, FALL = 5 };             /* after a take it falls down and starts on the other one */
    int at = imax(0, ms) * 30, lap = (LAST + FALL) * 1000, take = (int)(R.phase_start / 7 + (uint32_t)(at / lap)) & 1;
    at %= lap;
    int n = imin(at / 1000, LAST), w = n < LAST ? at % 1000 * 256 / 1000 : (at - LAST * 1000) / FALL * 256 / 1000;
    const int16_t *a = FISH_FLOP[kind - 1][take][n], *b = n < LAST ? a + FLOP_NUMS : FISH_FLOP[kind - 1][!take][0];
    int v[FLOP_NUMS];
    for (int i = 0; i < FLOP_NUMS; i++) v[i] = a[i] + (b[i] - a[i]) * w / 256;
    for (int i = 0; i < FK; i++) {
        int q = i * (FLOP_NUMS - 5) * 256 / (FK - 1), j = imin(FLOP_NUMS - 6, q >> 8);
        p->pit[i] = (int16_t)(v[4 + j] + (v[5 + j] - v[4 + j]) * (q - 256 * j) / 256);
        p->yaw[i] = (int16_t)((flip ? 2048 : 0) + (fsin(ms * 5 - i * 120) * (FK - i) >> 14) * 4);
    }
    p->roll = (int16_t)v[2]; p->gasp = a[3] != 0;
    *dx = v[0] * len / 256; *up = (fish_half(kind, len) * (55 + 25 * iabs(fcos(v[2])) / 16384) + 50) / 100 + v[1] * len / 256;
}
static void fish_flop(int kind, int len, int x, int base, int flip, int ms)      /* base: the row under it */
{
    FishPose p; FishLook k = {0, 0, 17, 0, 0, 0, 0};
    int dx, up;
    flop_pose(kind, len, flip, ms, &p, &dx, &up);
    fish_bend(kind, len, &p, 141, x - cam + (flip ? -dx : dx), base - up, &k);
}
