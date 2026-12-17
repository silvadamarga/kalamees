#include "gfx.h"
#include "assets.h"

uint8_t g_fb[SCREEN_W * SCREEN_H];

void gfx_clear(uint8_t c)
{
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) g_fb[i] = c;
}

void gfx_rect(int x, int y, int w, int h, uint8_t c)
{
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

void gfx_sprite(const Sprite *s, int f, int x, int y, int flip)
{
    if (f < 0) f = 0;
    if (f >= s->frames) f = s->frames - 1;
    const uint8_t *p = s->data + s->offs[f];
    int w = s->fw;
    for (int j = 0; j < s->h; j++) {
        int sy = y + j, i = 0;
        uint8_t *row = (sy >= 0 && sy < SCREEN_H) ? g_fb + sy * SCREEN_W : 0;
        while (i < w) {
            uint8_t b = *p++;
            int n = b >> 4, c = b & 15;
            int len = n < 15 ? n + 1 : 16 + *p++;
            if (row && c != s->key) {
                for (int k = i; k < i + len; k++) {
                    int sx = x + (flip ? w - 1 - k : k);
                    if (sx >= 0 && sx < SCREEN_W) row[sx] = (uint8_t)c;
                }
            }
            i += len;
        }
    }
}

void gfx_sprite_parts(const Sprite *s, const Sprite *parts, const uint8_t (*map)[16], int f, int x, int y, int flip, int scale)
{
    uint8_t part[256];
    if (f < 0) f = 0;
    if (f >= s->frames) f = s->frames - 1;
    const uint8_t *p = s->data + s->offs[f];
    const uint8_t *q = parts ? parts->data + parts->offs[f < parts->frames ? f : parts->frames - 1] : 0;
    int w = s->fw < 256 ? s->fw : 256;
    for (int j = 0; j < s->h; j++) {
        for (int i = 0; i < w && !q; i++) part[i] = 0;
        for (int i = 0; q && i < w;) {       /* this row's part numbers */
            uint8_t b = *q++;
            int n = b >> 4, c = b & 15;
            int len = n < 15 ? n + 1 : 16 + *q++;
            while (len-- && i < w) part[i++] = (uint8_t)(c == parts->key ? 0 : c);
        }
        for (int i = 0; i < w;) {
            uint8_t b = *p++;
            int n = b >> 4, c = b & 15;
            int len = n < 15 ? n + 1 : 16 + *p++;
            if (c != s->key) {
                for (int k = i; k < i + len && k < w; k++) {
                    int pc = part[k] ? map[part[k] - 1][c] : c;
                    int sx = x + (flip ? w - 1 - k : k) * scale;
                    for (int dy = 0; dy < scale; dy++) {
                        int sy = y + j * scale + dy;
                        if (sy < 0 || sy >= SCREEN_H) continue;
                        for (int dx = 0; dx < scale; dx++)
                            if (sx + dx >= 0 && sx + dx < SCREEN_W) g_fb[sy * SCREEN_W + sx + dx] = (uint8_t)pc;
                    }
                }
            }
            i += len;
        }
    }
}

void gfx_unpack(const Sprite *s, uint8_t *dst)
{
    const uint8_t *p = s->data;
    uint32_t n = (uint32_t)((s->w + 1) >> 1) * s->h, o = 0;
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

void gfx_scroll(const uint8_t *pix, int w, int h, int sx, int dy)
{
    int stride = (w + 1) >> 1;
    for (int j = 0; j < h; j++) {
        int y = j + dy;
        if (y < 0 || y >= SCREEN_H) continue;
        uint8_t *row = g_fb + y * SCREEN_W;
        const uint8_t *src = pix + j * stride;
        for (int i = 0; i < SCREEN_W; i++) {
            int x = sx + i;
            if (x >= 0 && x < w) { uint8_t b = src[x >> 1]; row[i] = (x & 1) ? (b & 15) : (b >> 4); }
        }
    }
}

int gfx_text(int x, int y, const char *s, uint8_t c)
{
    int x0 = x;
    for (; *s; s++) {
        int ch = (unsigned char)*s;
        if (ch < 32 || ch > 127) ch = '?';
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
    while (*s++) n++;
    return n * 8;
}

void gfx_text_right(int xr, int y, const char *s, uint8_t c) { gfx_text(xr - gfx_text_w(s), y, s, c); }
void gfx_text_center(int cx, int y, const char *s, uint8_t c) { gfx_text(cx - gfx_text_w(s) / 2, y, s, c); }
