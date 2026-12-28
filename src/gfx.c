#include "gfx.h"
#include "assets.h"

uint8_t g_fb[SCREEN_W * SCREEN_H];

void gfx_clear(uint8_t c)
{
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) g_fb[i] = c;
}

const uint8_t *gfx_inks;
static uint8_t ink(uint8_t c) { return gfx_inks && c < 16 ? gfx_inks[c] : c; }

void gfx_rect(int x, int y, int w, int h, uint8_t c)
{
    c = ink(c);
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > SCREEN_W ? SCREEN_W : x + w, y1 = y + h > SCREEN_H ? SCREEN_H : y + h;
    for (int j = y0; j < y1; j++) {
        uint8_t *row = g_fb + j * SCREEN_W;
        for (int i = x0; i < x1; i++) row[i] = c;
    }
}

void gfx_frame_rect(int x, int y, int w, int h, int t, uint8_t c)
{
    gfx_rect(x, y, w, t, c);
    gfx_rect(x, y + h - t, w, t, c);
    gfx_rect(x, y, t, h, c);
    gfx_rect(x + w - t, y, t, h, c);
}

/* Sprite rows: a run of bytes per row, row after row, each frame on its own.
 *   n 0-63:    n + 1 transparent pixels (GFX_KEY)
 *   n 64-127:  n - 63 pixels of the colour in the next byte
 *   n 128-255: n - 127 literal pixels follow, one byte each
 * Runs never cross a row. */
typedef struct { const uint8_t *p; int left, lit; uint8_t c; } Rle;
static inline uint8_t rle_px(Rle *r)
{
    if (!r->left) {
        uint8_t n = *r->p++;
        r->lit = n >= 128;
        if (r->lit) r->left = n - 127;
        else if (n >= 64) { r->left = n - 63; r->c = *r->p++; }
        else { r->left = n + 1; r->c = GFX_KEY; }
    }
    r->left--;
    return r->lit ? *r->p++ : r->c;
}

static const uint8_t *frame_data(const Sprite *s, int f)
{
    if (f < 0) f = 0;
    if (f >= s->frames) f = s->frames - 1;
    return s->data + s->offs[f];
}

/* Skip one sprite row of runs (each row is exactly w pixels, runs never cross a row). */
static const uint8_t *rle_skip_row(const uint8_t *p, int w)
{
    for (int i = 0; i < w;) {
        uint8_t n = *p++;
        if (n >= 128) { i += n - 127; p += n - 127; }
        else if (n >= 64) { i += n - 63; p++; }
        else i += n + 1;
    }
    return p;
}

/* Run by run, not pixel by pixel: transparent runs cost nothing, rows above the target are
 * skipped run by run, rows below it not read at all, and only the visible part of a run is
 * written. The art is read from external flash on the Game & Watch, so every byte not
 * decoded counts (the dark forest drew 2.8 screens of sprite pixels a frame before this). */
int gfx_clip_x0 = 0, gfx_clip_x1 = 0x7fff, gfx_clip_y1 = 0x7fff;
void gfx_sprite_into(uint8_t *dst, int dw, int dh, const Sprite *s, int f, int x, int y, int flip)
{
    int w = s->fw, h = s->h;
    if (x >= dw || x + w <= 0 || y >= dh || y + h <= 0) return;
    const uint8_t *p = frame_data(s, f);
    if (dh > gfx_clip_y1) dh = gfx_clip_y1;
    int j = 0, j1 = dh - y < h ? dh - y : h;
    for (; j < j1 && y + j < 0; j++) p = rle_skip_row(p, w);
    /* the run index range [k0, k1) that lands on screen */
    int cx0 = gfx_clip_x0 > 0 ? gfx_clip_x0 : 0, cx1 = gfx_clip_x1 < dw ? gfx_clip_x1 : dw;
    int k0 = flip ? x + w - cx1 : cx0 - x, k1 = flip ? x + w - cx0 : cx1 - x;
    if (k0 < 0) k0 = 0;
    if (k1 > w) k1 = w;
    for (; j < j1; j++) {
        uint8_t *row = dst + (y + j) * dw;
        for (int i = 0; i < w;) {
            uint8_t n = *p++;
            int len, lit = 0;
            uint8_t c = GFX_KEY;
            if (n >= 128) { len = n - 127; lit = 1; }
            else if (n >= 64) { len = n - 63; c = *p++; }
            else len = n + 1;
            int a = i > k0 ? i : k0, b = i + len < k1 ? i + len : k1;
            if (lit) {
                for (int k = a; k < b; k++) {
                    uint8_t v = p[k - i];
                    if (v != GFX_KEY) row[flip ? x + w - 1 - k : x + k] = v;
                }
                p += len;
            } else if (c != GFX_KEY) {
                for (int k = a; k < b; k++) row[flip ? x + w - 1 - k : x + k] = c;
            }
            i += len;
        }
    }
}

void gfx_sprite(const Sprite *s, int f, int x, int y, int flip) { gfx_sprite_into(g_fb, SCREEN_W, SCREEN_H, s, f, x, y, flip); }

void gfx_sprite_parts(const Sprite *s, const Sprite *parts, const uint8_t (*map)[256], int f, int x, int y, int flip, int scale)
{
    Rle r = {frame_data(s, f), 0, 0, 0};
    Rle q = {parts ? frame_data(parts, f) : 0, 0, 0, 0};
    int w = s->fw;
    for (int j = 0; j < s->h; j++) {
        for (int i = 0; i < w; i++) {
            uint8_t c = rle_px(&r);
            uint8_t part = parts ? rle_px(&q) : GFX_KEY;
            if (c == GFX_KEY) continue;
            int pc = part != GFX_KEY && part ? map[part - 1][c] : !parts && map ? map[0][c] : c;   /* no parts: map[0] recolours all */
            int sx = x + (flip ? w - 1 - i : i) * scale;
            for (int dy = 0; dy < scale; dy++) {
                int sy = y + j * scale + dy;
                if (sy < 0 || sy >= SCREEN_H) continue;
                for (int dx = 0; dx < scale; dx++)
                    if (sx + dx >= 0 && sx + dx < SCREEN_W) g_fb[sy * SCREEN_W + sx + dx] = (uint8_t)pc;
            }
        }
    }
}

/* The top row of part `part` in frame f of a part map, and its leftmost and rightmost columns
 * over rows top + skip .. top + skip + 2 (unflipped). -1 when the frame has none. */
int gfx_part_top(const Sprite *parts, int f, int part, int skip, int *x0, int *x1)
{
    Rle q = {frame_data(parts, f), 0, 0, 0};
    int top = -1, w = parts->fw;
    *x0 = w; *x1 = -1;
    for (int j = 0; j < parts->h; j++) {
        for (int i = 0; i < w; i++) {
            if (rle_px(&q) != part) continue;
            if (top < 0) top = j;
            if (j < top + skip) continue;
            if (i < *x0) *x0 = i;
            if (i > *x1) *x1 = i;
        }
        if (top >= 0 && j >= top + skip + 2) break;
    }
    return top;
}

void gfx_unpack(const Sprite *s, uint8_t *dst)
{
    const uint8_t *p = s->data;
    uint32_t n = (uint32_t)s->w * s->h, o = 0;
    while (o < n) {
        uint8_t ctrl = *p++;
        for (int b = 0; b < 8 && o < n; b++) {
            if (ctrl & (1 << b)) {
                uint32_t off = (uint32_t)(p[0] | (p[1] << 8)) + 1, len = (uint32_t)p[2] + 3;
                p += 3;
                while (len-- && o < n) { dst[o] = dst[o - off]; o++; }
            } else {
                dst[o++] = *p++;
            }
        }
    }
}

void gfx_light(int cx, int cy, int r, int lvl, int x0, int y0, int x1, int y1)
{
    static const uint8_t B[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    if (!lvl || r <= 0) return;
    int r2 = r * r;
    if (y0 < 0) y0 = 0;
    if (y1 > SCREEN_H) y1 = SCREEN_H;
    if (y0 < cy - r) y0 = cy - r;
    if (y1 > cy + r) y1 = cy + r;
    if (x0 < 0) x0 = 0;
    if (x1 > SCREEN_W) x1 = SCREEN_W;
    int xa = cx - r < x0 ? x0 : cx - r, xb = cx + r > x1 ? x1 : cx + r;
    for (int y = y0; y < y1; y++) {
        int dy2 = (y - cy) * (y - cy);
        uint8_t *row = g_fb + y * SCREEN_W;
        for (int x = xa; x < xb; x++) {
            int d2 = (x - cx) * (x - cx) + dy2;
            if (d2 >= r2) continue;
            int fp = lvl * (r2 - d2) / r2;
            int l = fp >> 6;                                   /* floor, also below zero */
            if (((fp & 63) >> 2) > B[y & 3][x & 3]) l++;
            if (l < -SHADE_LEVELS) l = -SHADE_LEVELS;
            if (l > SHADE_LEVELS) l = SHADE_LEVELS;
            if (l) row[x] = SHADE[l + SHADE_LEVELS][row[x]];
        }
    }
}

static uint8_t water[256], lit[256];
static void water_init(void)
{
    static uint8_t ready;
    if (!ready) {             /* bluish-green colours are water; lit[c] = the next brighter one */
        int lum[256];
        for (int c = 0; c < 256; c++) {
            uint32_t v = PALETTE_RGB[c];
            int r = v >> 16 & 255, g = v >> 8 & 255, b = v & 255;
            water[c] = c < PAL_COLOURS && b > r + 16 && g > r + 8;
            lum[c] = r * 3 + g * 6 + b;
        }
        for (int c = 0; c < 256; c++) {
            lit[c] = (uint8_t)c;
            if (!water[c]) continue;
            int best = 1 << 30;
            for (int k = 0; k < 256; k++) {
                uint32_t a = PALETTE_RGB[c], bb = PALETTE_RGB[k];
                int kr = bb >> 16 & 255, kg = bb >> 8 & 255, kb = bb & 255;
                if (!water[k] || lum[k] <= lum[c] + 60 || 2 * (kg - kr) < kb - kr) continue;   /* teal, not lilac */
                int dr = (int)(bb >> 16 & 255) - (int)(a >> 16 & 255), dg = (int)(bb >> 8 & 255) - (int)(a >> 8 & 255), db = (int)(bb & 255) - (int)(a & 255);
                int d = dr * dr + dg * dg + db * db;
                if (d < best) { best = d; lit[c] = (uint8_t)k; }
            }
        }
        ready = 1;
    }
}
/* A dot `steps` shades brighter, only on water: bubbles and drifting specks. */
void gfx_water_dot(int x, int y, int steps)
{
    water_init();
    if (x < 0 || x >= SCREEN_W || y < 0 || y >= SCREEN_H) return;
    uint8_t *p = g_fb + y * SCREEN_W + x;
    if (!water[*p]) return;
    while (steps-- > 0) *p = lit[*p];
}

void gfx_shaft(int cx, int y0, int h, int w0, int w1, int skew, int lvl, unsigned t, int dx)
{
    static const uint8_t B[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    water_init();
    if (h <= 0 || lvl <= 0) return;
    for (int j = 0; j < h; j++) {
        int y = y0 + j;
        if (y < 0 || y >= SCREEN_H) continue;
        int half = (w0 + (w1 - w0) * j / h) / 2 + 1;
        int mid = cx + skew * j / h;
        int streak = (int)((unsigned)(j * 5) + t / 24) & 63;          /* moving bands, 0..63 */
        streak = streak < 32 ? streak : 63 - streak;
        int depth = lvl * (h - j) / h * (40 + streak) / 72;
        uint8_t *row = g_fb + y * SCREEN_W;
        for (int x = mid - half; x <= mid + half; x++) {
            if (x < 0 || x >= SCREEN_W || !water[row[x]]) continue;
            int d = x - mid; if (d < 0) d = -d;
            int fp = depth * (half - d) / half;
            int l = fp >> 6;
            if (((fp & 63) >> 2) > B[y & 3][(x + dx) & 3]) l++;
            if (l > 0) row[x] = l > 1 ? lit[lit[row[x]]] : lit[row[x]];
        }
    }
}

/* Translation hook (game.c sets it): every text drawn goes through it. */
const char *(*gfx_tr)(const char *s);

/* Next glyph of a UTF-8 string: ASCII as is, Õ Ä Ö Ü Š Ž (either case) as 128..133, ↑ ↓ ← → as 134..137, else '?'. */
static int next_glyph(const char **ps)
{
    const unsigned char *s = (const unsigned char *)*ps;
    int ch = *s++;
    if (ch == 0xE2 && s[0] == 0x86 && s[1] >= 0x90 && s[1] <= 0x93) {   /* ← ↑ → ↓ */
        static const uint8_t ARROW[4] = {136, 134, 137, 135};             /* U+2190..2193 -> glyphs */
        ch = ARROW[s[1] - 0x90]; s += 2;
    } else if (ch >= 0xC0 && *s >= 0x80 && *s < 0xC0) {
        int u = (ch & 0x1F) << 6 | (*s++ & 0x3F);
        switch (u) {
        case 0xD5: case 0xF5: ch = 128; break;    /* Õ */
        case 0xC4: case 0xE4: ch = 129; break;    /* Ä */
        case 0xD6: case 0xF6: ch = 130; break;    /* Ö */
        case 0xDC: case 0xFC: ch = 131; break;    /* Ü */
        case 0x160: case 0x161: ch = 132; break;  /* Š */
        case 0x17D: case 0x17E: ch = 133; break;  /* Ž */
        default: ch = '?';
        }
    } else if (ch >= 0x80) {
        while (*s >= 0x80 && *s < 0xC0) s++;
        ch = '?';
    }
    *ps = (const char *)s;
    return ch < 32 ? '?' : ch;
}

int gfx_text(int x, int y, const char *s, uint8_t c)
{
    int x0 = x;
    c = ink(c);
    if (gfx_tr) s = gfx_tr(s);
    while (*s) {
        int ch = next_glyph(&s);
        const uint8_t *g = FONT8_DATA + (ch - 32) * 8;
        for (int r = 0; r < 8; r++) {
            int yy = y + r;
            if (yy < 0 || yy >= SCREEN_H) continue;
            for (int b = 0; b < 8; b++)
                if (g[r] & (0x80 >> b)) {
                    int xx = x + b;
                    if (xx >= 0 && xx < SCREEN_W) g_fb[yy * SCREEN_W + xx] = c;
                }
        }
        x += 8;
    }
    return x - x0;
}

int gfx_text_shadow(int x, int y, const char *s, uint8_t c, uint8_t sh)
{
    gfx_text(x + 1, y + 1, s, sh);
    return gfx_text(x, y, s, c);
}

int gfx_text_w(const char *s)
{
    int n = 0;
    if (gfx_tr) s = gfx_tr(s);
    while (*s) { next_glyph(&s); n++; }
    return n * 8;
}

void gfx_text_right(int xr, int y, const char *s, uint8_t c) { gfx_text(xr - gfx_text_w(s), y, s, c); }
void gfx_text_center(int cx, int y, const char *s, uint8_t c) { gfx_text(cx - gfx_text_w(s) / 2, y, s, c); }

/* Small text (Silver: "smaller text" for the labels drawn in the bunker): 3x5 capitals, digits
 * and a few signs, 4 px a letter; Õ Ä Ö Ü Š Ž get their mark in the row above. 15 bits a glyph,
 * row by row from the top, ASCII 32..90 (small letters drawn as capitals). */
static const uint16_t FONT3[59] = {
    0x0000, 0x2482, 0x6282, 0x6282, 0x6282, 0x6282, 0x6282, 0x2400, 0x1491, 0x4494, 0x6282, 0x05D0, 0x0014, 0x01C0, 0x0002, 0x12A4, 0x7B6F, 0x2C97, 0x62A7, 0x628E, 0x5BC9, 0x798E, 0x39EF, 0x7292, 0x7BEF, 0x7BCE, 0x0410, 0x6282, 0x6282, 0x6282, 0x6282, 0x6282, 0x6282, 0x2BED, 0x6BAE, 0x3923, 0x6B6E, 0x79A7, 0x79A4, 0x396B, 0x5BED, 0x7497, 0x126A, 0x5BAD, 0x4927, 0x5FED, 0x6B6D, 0x2B6A, 0x6BA4, 0x2B73, 0x6BB5, 0x388E, 0x7492, 0x5B6F, 0x5B6A, 0x5BFD, 0x5AAD, 0x5A92, 0x72A7};
static void px3(int x, int y, uint8_t c) { if (x >= 0 && x < SCREEN_W && y >= 0 && y < SCREEN_H) g_fb[y * SCREEN_W + x] = c; }
int gfx_text_small(int x, int y, const char *s, uint8_t c)
{
    int x0 = x;
    c = ink(c);
    if (gfx_tr) s = gfx_tr(s);
    while (*s) {
        int ch = next_glyph(&s), mark = 0;
        static const char BASE[6] = {'O', 'A', 'O', 'U', 'S', 'Z'};
        if (ch >= 128 && ch <= 133) { mark = ch == 128 ? 3 : ch >= 132 ? 2 : 5; ch = BASE[ch - 128]; }   /* 3 tilde, 5 dots, 2 caron */
        if (ch >= 'a' && ch <= 'z') ch -= 32;
        uint16_t g = ch >= 32 && ch <= 90 ? FONT3[ch - 32] : FONT3['?' - 32];
        if (ch >= 134) g = 0;
        for (int r = 0; r < 5; r++)
            for (int b = 0; b < 3; b++)
                if (g >> (14 - r * 3 - b) & 1) px3(x + b, y + r, c);
        if (mark == 5) { px3(x, y - 2, c); px3(x + 2, y - 2, c); }
        else if (mark == 2) px3(x + 1, y - 2, c);
        else if (mark == 3) { px3(x, y - 2, c); px3(x + 1, y - 2, c); px3(x + 2, y - 2, c); }
        x += 4;
    }
    return x - x0;
}
int gfx_text_small_w(const char *s)
{
    int n = 0;
    if (gfx_tr) s = gfx_tr(s);
    while (*s) { next_glyph(&s); n++; }
    return n * 4 - (n > 0);
}
/* Small text with a dark outline all round, so it reads on any picture; centred on cx. */
void gfx_text_small_c(int cx, int y, const char *s, uint8_t c, uint8_t sh)
{
    int x = cx - gfx_text_small_w(s) / 2;
    for (int d = 0; d < 4; d++) gfx_text_small(x + (d == 0) - (d == 1), y + (d == 2) - (d == 3), s, sh);
    gfx_text_small(x, y, s, c);
}
