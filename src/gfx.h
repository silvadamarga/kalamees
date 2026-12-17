/* Kalamees drawing: a 320x240 frame of palette indices (0..15), one byte per pixel.
 * Sprites are stored run-length encoded (decoded straight from flash while drawing).
 * The big opaque pictures (key 255) are LZSS-packed and unpacked once into RAM as
 * 4-bit pixels. Integer maths only, no allocation. */
#ifndef KALAMEES_GFX_H
#define KALAMEES_GFX_H
#include <stdint.h>

#define SCREEN_W 320
#define SCREEN_H 240

typedef struct {
    uint16_t w, h;     /* whole image (a strip of frames for animations) */
    uint16_t fw;       /* one frame's width */
    uint8_t frames;
    uint8_t key;       /* transparent index, 255 = opaque */
    uint16_t ms;       /* per frame */
    uint8_t loop;
    int8_t ax, ay;     /* anchor inside a frame */
    const uint8_t *data;      /* RLE rows, or LZSS stream when key == 255 */
    const uint32_t *offs;     /* byte offset of each frame in data */
} Sprite;

extern uint8_t g_fb[SCREEN_W * SCREEN_H];

void gfx_clear(uint8_t c);
void gfx_rect(int x, int y, int w, int h, uint8_t c);
void gfx_frame_rect(int x, int y, int w, int h, int t, uint8_t c);
/* Draw frame `f` of sprite with its top-left at x,y. flip mirrors horizontally. */
void gfx_sprite(const Sprite *s, int f, int x, int y, int flip);
/* Same, with recoloured parts: `parts` is a sprite of the same size whose pixels name a part
 * (0 = none, 1..; NULL = no parts); a pixel of part p and colour c is drawn as map[p - 1][c]. scale 1 or more. */
void gfx_sprite_parts(const Sprite *s, const Sprite *parts, const uint8_t (*map)[16], int f, int x, int y, int flip, int scale);
/* Unpack an LZSS picture into dst (packed 4-bit, (w+1)/2 bytes per row). */
void gfx_unpack(const Sprite *s, uint8_t *dst);
/* Copy an unpacked picture (w x h, packed 4-bit) to the screen starting at column sx. */
void gfx_scroll(const uint8_t *pix, int w, int h, int sx, int dy);
/* Bitmap text, 8 px cells. Returns the width drawn. */
int gfx_text(int x, int y, const char *s, uint8_t c);
int gfx_text_shadow(int x, int y, const char *s, uint8_t c, uint8_t sh);
int gfx_text_w(const char *s);
void gfx_text_right(int xr, int y, const char *s, uint8_t c);
void gfx_text_center(int cx, int y, const char *s, uint8_t c);

#endif
