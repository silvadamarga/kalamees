/* Browser platform for Kalamees: the core compiled to WebAssembly with plain clang
 * (no libc, no Emscripten). JavaScript (web/shell.html) supplies the imports below
 * and calls web_init() / web_frame() / web_suspend(). */
#include "../src/platform.h"
#include "../src/gfx.h"
#include "../src/assets.h"

#define IMPORT(name) __attribute__((import_module("env"), import_name(#name)))
#define EXPORT(name) __attribute__((export_name(#name)))

IMPORT(js_buttons) uint32_t js_buttons(void);
IMPORT(js_millis) uint32_t js_millis(void);
IMPORT(js_time) double js_time(void);          /* seconds, includes debug skip/speed */
IMPORT(js_tz) int32_t js_tz(void);             /* the browser's offset from UTC, seconds */
IMPORT(js_present) void js_present(const uint32_t *rgba);
IMPORT(js_save) void js_save(const void *data, uint32_t len);
IMPORT(js_load) uint32_t js_load(void *data, uint32_t max);
IMPORT(js_tone) void js_tone(uint32_t freq, uint32_t ms);
IMPORT(js_send_record) void js_send_record(int32_t fish, const char *name, int32_t cm, uint32_t g);
IMPORT(js_send_winter) void js_send_winter(uint32_t id, const char *name, int32_t mode, int32_t harsh, int32_t minutes, int32_t alive);
IMPORT(js_top_winter) int32_t js_top_winter(int32_t list, int32_t i, char *name, int32_t *out);   /* out: minutes, mode, flags */
IMPORT(js_send_bear) void js_send_bear(uint32_t id, const char *name, int32_t mode, int32_t minutes);
IMPORT(js_world_record) int32_t js_world_record(int32_t fish, char *name, int32_t *cm_g);   /* writes name, cm, g */

/* clang may emit calls to these for struct copies. */
void *memset(void *d, int v, unsigned long n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)v; return d; }
void *memcpy(void *d, const void *s, unsigned long n) { unsigned char *a = d; const unsigned char *b = s; while (n--) *a++ = *b++; return d; }

static uint32_t rgba[SCREEN_W * SCREEN_H];
static uint32_t lut[256];

uint32_t plat_buttons(void) { return js_buttons(); }
uint32_t plat_millis(void) { return js_millis(); }
int64_t plat_unix_time(void) { return (int64_t)js_time(); }
int32_t plat_utc_offset(void) { return js_tz(); }
void plat_save(const void *data, uint32_t len) { js_save(data, len); }
uint32_t plat_load(void *data, uint32_t max) { return js_load(data, max); }
void plat_tone(uint16_t f, uint16_t ms) { js_tone(f, ms); }
void plat_send_record(int fish, const char *name, int cm, uint32_t g) { js_send_record(fish, name, cm, g); }
void plat_send_winter(uint32_t id, const char *name, int mode, int harsh, int32_t minutes, int alive) { js_send_winter(id, name, mode, harsh, minutes, alive); }
int plat_top_winter(int list, int i, char *name, int32_t *minutes, int *mode, int *flags)
{
    int32_t v[3] = {0, 0, 0};
    int r = js_top_winter(list, i, name, v);
    *minutes = v[0]; *mode = v[1]; *flags = v[2];
    return r;
}
void plat_send_bear(uint32_t id, const char *name, int mode, int32_t minutes) { js_send_bear(id, name, mode, minutes); }
int plat_world_record(int fish, char *name, int *cm, uint32_t *g)
{
    int32_t v[2] = {0, 0};
    int r = js_world_record(fish, name, v);
    *cm = v[0]; *g = (uint32_t)v[1];
    return r;
}

void plat_present(const uint8_t *fb)
{
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) rgba[i] = lut[fb[i]];
    js_present(rgba);
}

EXPORT(web_init) void web_init(void)
{
    for (int i = 0; i < 256; i++) {
        uint32_t c = PALETTE_RGB[i];   /* 0xRRGGBB -> little-endian RGBA bytes */
        lut[i] = 0xFF000000u | ((c & 0xFF) << 16) | (c & 0xFF00) | ((c >> 16) & 0xFF);
    }
    game_init();
}
EXPORT(web_frame) void web_frame(void) { game_frame(); }
EXPORT(web_suspend) void web_suspend(void) { game_suspend(); }
