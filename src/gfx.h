/* Kalamees drawing: a 320x240 frame of 8-bit palette indices (PALETTE_RGB, up to 255
 * colours), one byte per pixel. Sprites are stored run-length encoded (decoded straight
 * from flash while drawing); index GFX_KEY (255) is transparent. The big opaque pictures
 * (world, starved) are LZSS-packed and unpacked into RAM, one byte per pixel.
 * Integer maths only, no allocation. */
#ifndef KALAMEES_GFX_H
#define KALAMEES_GFX_H
#include <stdint.h>

#define SCREEN_W 320
#define SCREEN_H 240
#define GFX_KEY 255   /* transparent pixel in sprite data; never a palette colour */

typedef struct {
    uint16_t w, h;     /* whole image (a strip of frames for animations) */
    uint16_t fw;       /* one frame's width */
    uint8_t frames;
    uint16_t ms;       /* per frame */
    uint8_t loop;
    int8_t ax, ay;     /* anchor inside a frame */
    const uint8_t *data;      /* RLE rows (see gfx.c), or an LZSS stream for the opaque pictures */
    const uint32_t *offs;     /* byte offset of each frame in data */
} Sprite;

extern uint8_t g_fb[SCREEN_W * SCREEN_H];

void gfx_clear(uint8_t c);
void gfx_rect(int x, int y, int w, int h, uint8_t c);
void gfx_frame_rect(int x, int y, int w, int h, int t, uint8_t c);
/* Draw frame `f` of sprite with its top-left at x,y. flip mirrors horizontally. */
void gfx_sprite(const Sprite *s, int f, int x, int y, int flip);
/* Same into any dw x dh picture of indices (e.g. the unpacked world). */
void gfx_sprite_into(uint8_t *dst, int dw, int dh, const Sprite *s, int f, int x, int y, int flip);
/* gfx_sprite_into draws only into dst columns clip_x0 .. clip_x1 - 1 (reset them to 0, 0x7fff after) */
extern int gfx_clip_x0, gfx_clip_x1;
extern int gfx_clip_y1;   /* ...and only into rows above this one (0x7fff after) */
/* Same, with recoloured parts: `parts` is a sprite of the same size whose pixels name a part
 * (0 = none, 1..; NULL = no parts); a pixel of part p and colour c is drawn as map[p - 1][c]. scale 1 or more. */
/* parts 0 and map given: every colour c drawn as map[0][c] */
void gfx_sprite_parts(const Sprite *s, const Sprite *parts, const uint8_t (*map)[256], int f, int x, int y, int flip, int scale);
/* Light on the screen: inside radius r around cx, cy, pixels get `lvl` steps brighter
 * (lvl > 0) or darker (< 0) at the centre, fading to none at r; lvl is in 1/64 steps and
 * the fractions are ordered-dithered. Only inside the box x0..x1-1, y0..y1-1. Uses SHADE (assets.h). */
/* A soft light shaft going down into water: top centre cx,y0, h rows, width w0 -> w1, the
 * bottom shifted skew px, brightness lvl (64 = one step) fading with depth and to the
 * sides, with streaks that move down as t (ms) runs. Only water colours get lit. */
void gfx_water_dot(int x, int y, int steps);   /* brighten one water pixel (bubbles, specks) */
void gfx_shaft(int cx, int y0, int h, int w0, int w1, int skew, int lvl, unsigned t, int dx);   /* dx: camera x, keeps the dither still */
void gfx_light(int cx, int cy, int r, int lvl, int x0, int y0, int x1, int y1);
int gfx_part_top(const Sprite *parts, int f, int part, int skip, int *x0, int *x1);   /* top row of a part in a part map, -1 none */
/* Unpack an LZSS picture into dst (w x h bytes, one per pixel). */
void gfx_unpack(const Sprite *s, uint8_t *dst);
/* Bitmap text, 8 px cells. Returns the width drawn. */
int gfx_text(int x, int y, const char *s, uint8_t c);
int gfx_text_shadow(int x, int y, const char *s, uint8_t c, uint8_t sh);
int gfx_text_w(const char *s);
int next_glyph(const char **ps);
extern const char *(*gfx_tr)(const char *s);   /* set by the game: translates a text before it is drawn */
void gfx_text_right(int xr, int y, const char *s, uint8_t c);
void gfx_text_center(int cx, int y, const char *s, uint8_t c);
/* 3x5 small text, 4 px a letter; _c: centred on cx with a dark outline */
extern const uint8_t *gfx_inks;      /* what the 16 named colours of letters and gfx_rect are in the wooden interface (ui.inc), 0: themselves */
int gfx_text_small(int x, int y, const char *s, uint8_t c);
int gfx_text_small_w(const char *s);
void gfx_text_small_c(int cx, int y, const char *s, uint8_t c, uint8_t sh);

#endif
