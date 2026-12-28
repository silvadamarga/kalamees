/* Catching a fish (Dec 29; Silver: "fish and fishing animations... really good", the ways are Claude's): the rod and the line, the kirp's hops, the fish that comes to look at it, bites,
 * tears loose, is heaved out over the edge of the hole, flops and hangs from his hand. Included in game.c. It only draws, and the timing it shows is the game's own (R.jig_end, R.phase_ms).
 * Angles 4096 = once round, as in fish.inc. */

static int ct_keys(const int16_t (*k)[2], int n, int t)    /* a value between key frames {ms, value}, eased */
{
    for (int i = 1; i < n; i++) if (t < k[i][0]) return k[i - 1][1] + (k[i][1] - k[i - 1][1]) * f_ease(t - k[i - 1][0], k[i][0] - k[i - 1][0]) / 256;
    return k[n - 1][1];
}
static void ct_line(int x0, int y0, int x1, int y1, uint8_t c)
{
    int dx = x1 - x0, dy = y1 - y0, n = imax(1, imax(iabs(dx), iabs(dy)));
    for (int i = 0; i <= n; i++) gfx_rect(x0 + (2 * dx * i + (dx < 0 ? -n : n)) / (2 * n), y0 + (2 * dy * i + (dy < 0 ? -n : n)) / (2 * n), 1, 1, c);
}
/* The line, hanging in a bow of sag px to the side when nobody pulls on it */
static void ct_string(int x0, int y0, int x1, int y1, int sag, uint8_t c)
{
    int x = x0, y = y0, n = sag ? 8 : 1;
    for (int i = 1; i <= n; i++) {
        int u = x0 + (x1 - x0) * i / n + sag * 4 * i * (n - i) / (n * n), v = y0 + (y1 - y0) * i / n;
        ct_line(x, y, u, v, c); x = u; y = v;
    }
}
/* A picture, its rows pushed over by lean (px * 256 a row): the kirp swings on its line */
static void ct_sprite(const Sprite *s, int f, int x, int y, int lean, int flip)
{
    if (s->fw > PW || s->h > PH) return;
    mset(px_, GFX_KEY, PW * PH);
    gfx_sprite_into(px_, PW, PH, s, f, 0, 0, flip);
    for (int j = 0; j < s->h; j++) for (int i = 0; i < s->fw; i++) if (px_[j * PW + i] != GFX_KEY) gfx_rect(x + i + ((j * lean + 128) >> 8), y + j, 1, 1, px_[j * PW + i]);
}

/* ------------------------------------------------------------------ the rod */
static struct { uint32_t last; int bend, v; } ct_r;        /* bend: degrees * 64 its tip is turned over, springing */
static void ct_rod(int sx, int boots, int dir, int pose, int up, int bend, int lx, int ly)      /* up: how steep it stands, degrees; the line goes to lx, ly */
{
    int dt = (int)(R.now - ct_r.last), x = (dir > 0 ? sx + HOOK_HAND[pose][0] : sx - 1 - HOOK_HAND[pose][0]) * 16 + 8, y = (boots - HOOK_HAND[pose][1]) * 16 + 8;
    if (dt < 0 || dt > 200) { ct_r.bend = bend * 64; ct_r.v = 0; dt = 0; }
    ct_r.last = R.now;
    for (; dt > 0; dt -= 8) { int h = imin(dt, 8); ct_r.v += ((bend * 64 - ct_r.bend) * 9 / 20 - ct_r.v * 22 / 100) * h / 8; ct_r.bend += ct_r.v * h / 8 * 2 / 5; }      /* it whips and settles */
    ct_r.bend = iclamp(ct_r.bend, -30 * 64, 210 * 64);
    for (int i = 0; i < 17; i++) {
        int q = (-up * 64 + ct_r.bend * (i + 1) * (i + 1) / 289) * 4096 / (360 * 64), nx = x + dir * (fcos(q) >> 10), ny = y + (fsin(q) >> 10);
        if (i < 11) ct_line(x >> 4, (y >> 4) + 1, nx >> 4, (ny >> 4) + 1, C_M);      /* its dark side, or it is lost on an evening sky */
        ct_line(x >> 4, y >> 4, nx >> 4, ny >> 4, i < 3 ? C_M : C_O);
        x = nx; y = ny;
    }
    if (ly > (y >> 4) - 30) ct_line(x >> 4, y >> 4, lx, ly, R.jig_bite == 2 && !R.act && pull_high() ? C_Y : C_W);
}

/* ------------------------------------------------------------------ jigging */
#define JIG_MS 1400                                        /* one round: up, up again, and it flutters down and waits */
static int ct_jig_at(void) { return (int)((R.now - R.jig_start) % JIG_MS); }
static const int16_t JIG_ROD[][2] = {{0, 0}, {110, 256}, {250, 90}, {360, 235}, {560, 150}, {1000, 10}, {1160, 0}}, JIG_LURE[][2] = {{0, 0}, {40, 0}, {170, 235}, {290, 170}, {420, 256}, {520, 250}, {1240, 0}};
static int ct_rod_lift(void) { return ct_keys(JIG_ROD, 7, ct_jig_at()); }
/* How hard the one that has just taken it pulls down, 0..256: a yank, then one tug after the other */
static int ct_tug(void)
{
    int t = (int)TUN.strike_ms - jig_left_ms(), u = t % 640;
    if (R.jig_bite != 1) return 0;
    return t < 420 ? 256 * (420 - imax(0, t)) / 420 : u < 90 ? 170 * u / 90 : u < 330 ? 170 * (330 - u) / 240 : 0;
}

/* The fish that has seen the kirp: it comes out of the dark, stops, looks, noses at it, goes round it, and in the end draws back and takes it when the game says so.
 * Its lengths are half px, as a free fish's. */
enum { CV_LOOK, CV_COME, CV_NOSE, CV_BACK, CV_ROUND, CV_END };
static struct { Swimmer b; uint8_t on, st; int8_t face; int kind, len, ms, left, X, Y; uint32_t last, born, tug; } ct_v;      /* b.x, b.y: from the kirp's place X, Y (px: the world's, the screen's) */
static struct { uint8_t kind; int8_t side; int len, x, y, pit; uint32_t t; } ct_g;      /* one that got away */
static struct { uint32_t t; int kind, len, x, y, pit; int8_t side; } ct_h;      /* the last one seen on the hook */
#define CT_GONE_MS 1300
static void ct_seen(int wx, int y)                         /* the one that fights has its mouth there */
{
    ct_h.t = R.now; ct_h.kind = fish_ok(R.jig_fish); ct_h.len = hook_len(ct_h.kind, R.sized ? R.fish_cm : 0); ct_h.x = wx; ct_h.y = y; ct_h.pit = -R.f_ang * 1024 / 5760; ct_h.side = (int8_t)(R.f_turn < 0 ? -1 : 1);
}
static void ct_flee(int kind, int len, int x, int y, int side, int pit)      /* px; x: where in the world its mouth is */
{
    ct_g.kind = (uint8_t)kind; ct_g.len = len; ct_g.x = x - side * len * 45 / 100; ct_g.y = y; ct_g.side = (int8_t)side; ct_g.pit = pit; ct_g.t = R.now;
}
static void ct_flee_draw(void)
{
    static const int16_t GO[][2] = {{0, 0}, {120, 6}, {420, 190}, {CT_GONE_MS, 640}};
    int t = (int)(R.now - ct_g.t);
    if (!ct_g.kind || t < 0 || t >= CT_GONE_MS) { ct_g.kind = 0; return; }
    int x = ct_g.x + ct_g.side * ct_g.len * ct_keys(GO, 4, t) / 100, low = vy(bed_row(x)) - fish_half(ct_g.kind, ct_g.len) - 2, y = imin(ct_g.y + 23 * f_ease(t, CT_GONE_MS) / 256, imax(low, ct_g.y));
    FishLook k = fish_look(x, vy_row(y), 1);
    k.thin = t > CT_GONE_MS - 400;
    fish_free(ct_g.kind, ct_g.len, x - cam, y, ct_g.side > 0 ? 0 : 2048, 0, ct_g.pit + ((y < low ? 150 : 0) - ct_g.pit) * f_ease(t, 260) / 256, t * 22, 2, &k);
    if (t < 500) for (int i = 0; i < 4; i++) { int u = t - i * 50; if (u > 0) gfx_rect(ct_g.x + ct_g.side * i * 5 - cam, ct_g.y - 2 - u / 28 + (i & 1) * 3, 1, 1, i & 1 ? C_S : C_W); }
}
static void ct_visit_step(int dt, int T)
{
    Swimmer *f = &ct_v.b;
    int len = ct_v.len, n = len * 115 / 256, x = f->x / 256, y = f->y / 256, s = ct_v.face, gx, gy = 0, vmax = len, half = 2 * fish_half(ct_v.kind, len / 2);
    int under = imin(half + 14, 2 * (vy(bed_row(R.jig_x)) + 5) - 2 * ct_v.Y - half);
    ct_v.ms -= dt;
    if (T < 4300) ct_v.st = CV_END;
    switch (ct_v.st) {
    case CV_COME: gx = -s * (n + 18); vmax = len * 3 / 2; if (iabs(gx - x) < 6 || ct_v.ms <= 0) { ct_v.st = CV_LOOK; ct_v.ms = sw_dice(f, 900, 2000); } break;
    case CV_NOSE: gx = -s * (n - 1); vmax = len * 2; if (iabs(gx - x) < 3 || ct_v.ms <= 0) { ct_v.tug = R.now; ct_v.st = CV_BACK; ct_v.ms = 520; } break;
    case CV_BACK: gx = -s * (n + 24); if (ct_v.ms <= 0) { ct_v.st = CV_LOOK; ct_v.ms = sw_dice(f, 700, 1900); } break;
    case CV_ROUND: gx = s * (n + 34); gy = under; if (x * s > n + 14 || ct_v.ms <= 0) { ct_v.face = (int8_t)-s; ct_v.st = CV_LOOK; ct_v.ms = sw_dice(f, 1300, 2200); } break;
    case CV_END:                                           /* from the left, looking right, as the hooked one hangs there */
        if (s < 0) { gx = -(n + 34); gy = under; vmax = len * 2; if (x < -n - 14 || T < 900) ct_v.face = 1; }
        else if (T > 750) gx = -(n + 20);
        else if (T > 190) gx = -(n + 26);
        else { gx = -n; vmax = len * 9; }
        break;
    default: gx = -s * (n + 16) + (fsin((int)(R.now & 4095u)) >> 12); gy = fsin((int)(R.now * 3 / 2 & 4095u)) >> 12;
        if (ct_v.ms <= 0) { int d = sw_dice(f, 0, 9); ct_v.st = d < 5 ? CV_NOSE : d < 8 ? CV_ROUND : CV_LOOK; ct_v.ms = ct_v.st == CV_NOSE ? 900 : ct_v.st == CV_ROUND ? 4000 : 1200; }
    }
    s = ct_v.face;
    f->to = s > 0 ? 0 : 2048;
    int d = f->to - f->psi, along = (gx - x) * s, fast = ct_v.st == CV_END && T <= 190;
    int vt = iabs(d) > 700 ? len / 4 : along > 0 ? imin(vmax, along * (fast ? 30 : 4)) : imax(-len * 2 / 3, along * 3), v = f->v / 256;
    f->v += (vt * 256 - f->v) * imin(1000, dt * (fast ? 40 : 7)) / 1000; v = f->v / 256;
    f->psi += iclamp(d, -dt * 4, dt * 4);
    f->x += (int)((int64_t)(f->v / 16 * dt / 63) * fcos(f->psi) >> 14);
    f->y += (gy * 256 - f->y) / 16 * dt * 2 / 63;
    if (T < 90 && s > 0) f->x += (gx * 256 - f->x) * imin(90, 90 - imax(0, T) + dt) / 90;
    f->pto = v > 0 ? iclamp((gy - y) * 9, -190, 190) : 0;
    f->fc = 800 + imin(4200, iabs(v) * 1500 / len);
    SW_TO(f->f, f->fc, 9); SW_TO(f->pit, f->pto, 5);
    f->ph = (f->ph + f->f * dt * 262 / 250) & 0xfffff;
}
/* y: the row of the screen where the kirp rests; T: ms until it bites */
static void ct_visit(int kind, int len, int hx, int y, int T)
{
    int dt = (int)(R.now - ct_v.last);
    if (ct_v.on && (ct_v.kind != kind || ct_v.X != hx || dt > 400 || iabs(ct_v.Y - y) > 4 || T > ct_v.left + 1500)) ct_v.on = 0;
    if (!ct_v.on) {
        mset(&ct_v, 0, sizeof ct_v);
        int l = fight_room(hx, vy_row(y), -1), r = fight_room(hx, vy_row(y), 1);
        ct_v.b.dice = hash32(R.jig_end ^ (uint32_t)hx * 77u);
        ct_v.face = (int8_t)(r > l + 8 || (iabs(r - l) <= 8 && (ct_v.b.dice & 1)) ? -1 : 1);
        ct_v.on = 1; ct_v.st = CV_COME; ct_v.kind = kind; ct_v.len = 2 * len; ct_v.X = hx; ct_v.Y = y; ct_v.born = R.now; ct_v.ms = 6000;
        ct_v.b.x = -ct_v.face * (len + 2 * (ct_v.face > 0 ? l : r) + 30) * 256; ct_v.b.y = 16 * 256;
        ct_v.b.psi = ct_v.b.to = ct_v.face > 0 ? 0 : 2048; ct_v.b.f = 2000; ct_v.b.v = 2 * len * 256;
        ct_v.tug = R.now - 10000u;
        dt = 16;
    }
    ct_v.last = R.now; ct_v.left = T; ct_v.Y = y;
    for (dt = iclamp(dt, 0, 100); dt > 0; dt -= 20) ct_visit_step(imin(dt, 20), T);
    int wx = hx + ct_v.b.x / 512, sy = y + ct_v.b.y / 512, v = iabs(ct_v.b.v / 256);
    FishLook k = fish_look(wx, vy_row(y), R.now - ct_v.born >= 600u);
    k.thin |= R.now - ct_v.born < 600u;                    /* out of the dark */
    if (ct_v.st == CV_END && T < 190 && ct_v.face > 0) {   /* its mouth opens */
        FishPose p;
        pose_still(&p, ct_v.b.psi, ct_v.b.pit); p.gasp = 1;
        fish_bend(kind, len, &p, 141, wx - cam, sy, &k);
    } else fish_free(kind, len, wx - cam, sy, ct_v.b.psi, ct_v.b.to > ct_v.b.psi, ct_v.b.pit, ct_v.b.ph >> 8, v * 4 > ct_v.len ? 2 : 0, &k);
}
/* It has the kirp: it yanks at it and shakes its head */
static void ct_bitten(int kind, int len, int x, int y, int wx, int tug)
{
    FishPose p; FishLook k = fish_look(wx, vy_row(y), 1);
    uint32_t t = R.now;
    pose_still(&p, 0, 40 + tug * 170 / 256);
    for (int i = 0; i < FK; i++) p.pit[i] = (int16_t)(p.pit[i] - (FK - 1 - i) * (60 + tug / 2) / 16);
    fish_wave(&p, kind, 220 + tug * 2, (int)(t * (tug > 60 ? 19u : 9u) & 4095u), tug * fsin((int)(t * 21u & 4095u)) / 256 * 420 >> 14);
    p.gasp = 1;
    fish_bend(kind, len, &p, 256, x, y, &k);
    ct_h.t = R.now; ct_h.kind = kind; ct_h.len = len; ct_h.x = x + cam; ct_h.y = y; ct_h.pit = 100; ct_h.side = 1;
}
/* All of it under the hole while he jigs: end is the kirp's row on the screen, left the ms to the bite (or to its end); fish: draw it; 0 for a legend or a bottle, which game.c
 * draws. Gives the row the kirp is in. */
static int ct_jig(int hx, int end, int left, int fish)
{
    int x = hx - cam, t = ct_jig_at(), tug = ct_tug(), nose = (int)(R.now - ct_v.tug), nosed = !R.jig_bite && ct_v.on && nose < 360;
    int up = R.jig_bite ? 0 : ct_keys(JIG_LURE, 7, t), y = end - 12 * up / 256 + 8 * tug / 256;
    int fall = t > 520 && t < 1240 && !R.jig_bite, lean = fall ? fsin((t - 520) * 4096 / 300) * 110 >> 14 : R.jig_bite ? 0 : fsin(t * 3) * 14 >> 14;      /* it flutters from side to side as it sinks */
    if (nosed) { y -= fsin(nose * 2048 / 180) * (360 - nose) / 360 * 3 >> 14; lean += fsin(nose * 4096 / 150) * (360 - nose) / 360 * 120 >> 14; }      /* nosed at */
    int lx = x + (lean * 3 >> 8), slack = fall ? 3 * f_ease(t - 520, 200) / 256 * (1240 - t) / 720 : 0;
    y = imax(y, vy(64));
    ct_string(x, vy(52), x, vy(62), 0, C_S);
    ct_string(x, vy(62), lx, y, slack, C_I);
    if (R.jig_bite && R.jig_bottle && !R.jig_leg) return y;
    int carved = lure_best(), look = kirp_look(!on_lake(hx)), alone = carved >= 0 && !look && !R.jig_worm;      /* the carved lure is there instead of the willow leaf */
    int turn = fall ? (t - 520) / 90 & 3 : 0;              /* it spins as it sinks, and shows its face at rest */
    if (carved >= 0) ct_sprite(&SPR_a_lure_line, 3 * carved + (turn & 1 ? 1 : turn / 2), lx - 4, alone ? y : imax(vy(52), y - LURE_H), alone ? lean : lean / 4, turn == 3);      /* else it hangs on the line over the worm or the neighbour's lure */
    if (R.jig_worm) for (int k = R.jig_worm == 2; k >= 0; k--) ct_sprite(&SPR_a_bait, anim_frame(&SPR_a_bait, 0), lx - 2 + k, y + k, lean, 0);      /* a fat one: twice as thick */
    else if (!alone) ct_sprite(&SPR_a_kirp, look, lx - SPR_a_kirp.ax, y, lean, 0);
    if (!fish) return y;
    int f = fish_ok(R.jig_fish), len = hook_len(f, seen_cm(0, f, hx));      /* as long as it will be when you have it */
    if (R.jig_bite) ct_bitten(f, len, x + 1, y + 2, hx, tug); else ct_visit(f, len, hx, end + 2, left - TUN.strike_ms);
    return y;
}
/* Every frame: whatever was at the hook a moment ago and is no more shoots off */
static void ct_gone(void)
{
    static uint32_t miss;
    if (R.miss_ms != miss) {
        if (R.miss_ms && R.now - R.miss_ms < 200u && R.now - ct_h.t < 200u) ct_flee(ct_h.kind, ct_h.len, ct_h.x, ct_h.y, ct_h.side, ct_h.pit);
        miss = R.miss_ms; ct_v.on = 0;
    }
    if (ct_v.on && ct_v.last != R.now && !(R.jig_x && R.jig_bite)) {      /* the kirp was moved, or it was chased off */
        if (R.now - ct_v.last < 200u && !R.act) ct_flee(ct_v.kind, ct_v.len / 2, ct_v.X + ct_v.b.x / 512 - ct_v.face * ct_v.len * 22 / 100, ct_v.Y + ct_v.b.y / 512, -ct_v.face, 0);
        ct_v.on = 0;
    }
    ct_flee_draw();
}

/* ------------------------------------------------------------------ on the ice and in his hand */
#define CT_OUT 200                                         /* the rest of it is pulled out over the edge, */
#define CT_FALL 190                                        /* and it falls on the ice */
#define CT_UP 230                                          /* from the ice to his hand */
static struct { FishPose p; int x, y; } ct_was, ct_from;   /* how it lay last: its middle, px of the world and of the screen; and when this phase began */
static uint32_t ct_from_of;
static void ct_since(void) { if (ct_from_of != R.phase_start) { ct_from_of = R.phase_start; ct_from = ct_was; } }
static int ct_len(void) { return imax(hook_len(R.flop_kind & 0x7f, R.fish_cm), FLOP_MIN); }
static void ct_middle(const FishPose *p, int len, int *dx, int *dy)      /* from its mouth to its middle, px */
{
    int x = 0, y = 0;
    for (int i = FK - 1; i > 8; i--) { x -= (int)((int64_t)fcos(p->yaw[i]) * fcos(p->pit[i]) >> 18); y -= fsin(p->pit[i]) >> 4; }
    *dx = x * len / (1024 * (FK - 1)); *dy = y * len / (1024 * (FK - 1));
}
static void ct_mix(FishPose *p, const FishPose *a, int e)  /* e 0: as a, 256: as p */
{
    for (int i = 0; i < FK; i++) { p->yaw[i] = (int16_t)(a->yaw[i] + (p->yaw[i] - a->yaw[i]) * e / 256); p->pit[i] = (int16_t)(a->pit[i] + (p->pit[i] - a->pit[i]) * e / 256); }
    p->roll = (int16_t)(a->roll + (p->roll - a->roll) * e / 256);
}
static void ct_put(int kind, int len, const FishPose *p, int x, int y, int hole)      /* x, y: its middle; hole: it still hangs down through the one there (0: no) */
{
    FishLook k = {0, 0, 17, 0, 0, 0, 0};
    if (hole) { k.ice0 = vy(52); k.ice1 = vy(62); k.hole0 = hole - 5 - cam; k.hole1 = hole + 6 - cam; }
    fish_bend(kind, len, p, 141, x - cam, y, &k);
    ct_was.p = *p; ct_was.x = x; ct_was.y = y;
}
/* Lying and flopping, ms after it came down: its middle lies clear of the hole, its tail towards it */
static void ct_flop(int kind, int len, int hx, int d, int ms, FishPose *p, int *x, int *y)
{
    int dx, up;
    flop_pose(kind, len, d < 0, ms, p, &dx, &up);
    *x = hx + d * (9 + len * 56 / 100 + dx); *y = vy(53) - up;
}
static int ct_mouth[2];                                    /* where the line ends while it is heaved out, px of the screen */
static int ct_heave(void) { return R.act == ACT_LAND && R.phase == 1 && !R.esc && !R.bottle && !R.leg && R.now - R.phase_start < CT_OUT + CT_FALL; }
static void ct_landed(int hx)                              /* phase 1: out over the edge, down on the ice, and it flops */
{
    int f = fish_ok(R.flop_kind & 0x7f), len = ct_len(), d = S.face < 0 ? -1 : 1, t = (int)(R.now - R.phase_start), X, Y;
    FishPose p;
    if (t >= CT_OUT + CT_FALL) { ct_flop(f, len, hx, d, (t - CT_OUT - CT_FALL) * TUN.flop_speed_pct / 100, &p, &X, &Y); ct_put(f, len, &p, X, Y, 0); return; }
    /* its mouth goes on up from where phase 0 left it, and leans over; every part of it goes the same way */
    int from = imin(hook_len(f, R.fish_cm), LAND_UP), s = from + imax(0, len - from) * imin(256, t * 256 / CT_OUT) / 256, bend = len * 9 / 10, x = 0, y = 0;
    pose_still(&p, d < 0 ? 2048 : 0, 0);
    for (int i = 0; i < FK; i++) p.pit[i] = (int16_t)(-1024 + 1000 * f_ease(s - (FK - 1 - i) * len / (FK - 1) - from, bend) / 256);
    int mid = s - len * 115 / 256;                         /* how far its middle has come over the ice */
    for (int q = from; q < mid; q++) { int a = -1024 + 1000 * f_ease(q - from, bend) / 256; x += fcos(a) >> 4; y += fsin(a) >> 4; }
    X = hx + d * x / 1024; Y = vy(52) - imin(mid, from) + y / 1024;
    if (t > CT_OUT) {
        FishPose q; int X1, Y1, u = t - CT_OUT, g = u * 256 / CT_FALL;
        ct_flop(f, len, hx, d, 0, &q, &X1, &Y1);
        X += (X1 - X) * g / 256; Y += (Y1 - Y) * (g * g / 256) / 256 - 4 * g / 256 * (256 - g) / 64;
        ct_mix(&q, &p, f_ease(u, CT_FALL)); p = q;
    }
    fish_wave(&p, f, 150 + t / 3, t * 16, 0);
    p.gasp = 1;
    ct_put(f, len, &p, X, Y, t <= CT_OUT ? hx : 0);
    ct_middle(&p, len, &x, &y);
    ct_mouth[0] = X - x - cam; ct_mouth[1] = Y - y;
}
/* Phase 2, and 3 for the picture: up it goes to his hand, at hx in the world and row hy of the screen. It hangs from its jaw, as long as it is; the tail of a long one lies on
 * the ice. Now and then it struggles */
static void ct_hold(int hx, int hy, int d)
{
    int f = fish_ok(R.flop_kind & 0x7f), len = ct_len(), t = (int)(R.now - R.phase_start) + (R.phase == 3 ? 5000 : 0), room = vy(52) - hy, X, Y;
    int in = (t + 900) % 1500, wild = in < 420 ? 256 - f_ease(in - 180, 240) : 0;
    FishPose p;
    pose_still(&p, d < 0 ? 2048 : 0, 0);
    for (int i = 0; i < FK; i++) {
        int q = (FK - 1 - i) * len / (FK - 1);
        p.pit[i] = (int16_t)(-1024 - 930 * f_ease(q - room + 4, 11) / 256 + (fsin(t * 2 - q * 18) * 50 >> 14) + (fsin(t * 13 - q * 48) * (wild * 260 / 256) >> 14) * q / len);
    }
    p.roll = (int16_t)(fsin(t) * 150 >> 14);
    fish_wave(&p, f, 30 + wild, t * 14, 0);
    p.gasp = (uint8_t)(wild || fish_breath((uint32_t)t, 620));
    ct_middle(&p, len, &X, &Y);
    X += hx; Y += hy;
    if (R.phase == 2 && t < CT_UP) {
        int e = f_ease(t, CT_UP);
        ct_since();
        ct_mix(&p, &ct_from.p, e); X = ct_from.x + (X - ct_from.x) * e / 256; Y = ct_from.y + (Y - ct_from.y) * e / 256 - 5 * e / 256 * (256 - e) / 64;
    }
    ct_put(f, len, &p, X, Y, 0);
}
/* Phase 4: out of his hand, over and head first into the hole */
static void ct_drop(int hole, int t)
{
    int f = fish_ok(R.flop_kind & 0x7f), len = ct_len(), e = f_ease(t, 170);
    if (t >= 330) return;
    ct_since();
    FishPose p;
    pose_still(&p, S.face < 0 ? 2048 : 0, 1024);
    ct_mix(&p, &ct_from.p, e);
    int x = ct_from.x + (hole - ct_from.x) * e / 256, y = ct_from.y + (vy(52) - len / 2 - 3 - ct_from.y) * e / 256 - 7 * e / 256 * (256 - e) / 64;
    if (t > 170) y += (len + 6) * (t - 170) / 160;
    fish_wave(&p, f, 260, t * 17, 0);
    ct_put(f, len, &p, x, y, t > 150 ? hole : 0);
}
/* His rod, whatever he does with it; to: the row where the line ends. The poses are 'jig_hook''s first four, which have no rod */
static int ct_pose(void) { return R.jig_bite ? 1 + (ct_tug() < 60) : ct_rod_lift() > 150; }
static void ct_angler_rod(int sx, int boots, int dir, int pose, int bend, int hx, int to)
{
    int x = hx - cam, ice = vy(52);
    if (ct_heave()) ct_rod(sx, boots, dir, pose, 74, 74, ct_mouth[0], ct_mouth[1]);
    else if (R.act) ct_rod(sx, boots, dir, pose, 66, R.strike ? 130 : 20 + bend * 8 / 10, x, to);
    else if (R.jig_bite == 2) ct_rod(sx, boots, dir, pose, 62, 14 + bend * 145 / 100, x, ice);
    else if (R.jig_bite == 1) ct_rod(sx, boots, dir, pose, 58, 30 + ct_tug() * 90 / 256, x, ice);
    else { int l = ct_rod_lift(), n = (int)(R.now - ct_v.tug); ct_rod(sx, boots, dir, pose, 40 + l * 30 / 256, 34 - l * 14 / 256 + (ct_v.on && n < 260 ? 14 * (260 - n) / 260 : 0), x, ice); }
}
