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
IMPORT(js_voice) void js_voice(int32_t ch, uint32_t freq, uint32_t ms, uint32_t vol);
IMPORT(js_send_record) void js_send_record(int32_t fish, const char *name, int32_t cm, uint32_t g);
IMPORT(js_send_winter) void js_send_winter(uint32_t id, const char *name, int32_t mode, int32_t harsh, int32_t minutes, int32_t alive, int32_t dies);
IMPORT(js_top_winter) int32_t js_top_winter(int32_t list, int32_t i, char *name, int32_t *out);   /* out: minutes, mode, flags */
IMPORT(js_top_info) int32_t js_top_info(int32_t list, int32_t i, int32_t *v);   /* v: 5 numbers, see platform.h */
IMPORT(js_send_bear) void js_send_bear(uint32_t id, const char *name, int32_t mode, int32_t minutes);
IMPORT(js_send_catch) void js_send_catch(int32_t fish, const char *name, int32_t cm, uint32_t g);
IMPORT(js_send_respect) void js_send_respect(const char *name, int32_t n);
IMPORT(js_send_were) void js_send_were(uint32_t id, const char *name, int32_t mode, int32_t minutes);
IMPORT(js_backup_code) int32_t js_backup_code(char *code);
IMPORT(js_restore) void js_restore(const char *code);
IMPORT(js_restore_status) int32_t js_restore_status(void);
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
/* The save is signed (Silver, Dec 20: a friend edited the base64 save): 8 bytes of a keyed hash after
 * it. Not real cryptography, the key is in this file, but an edited save no longer passes, and the
 * game then keeps it off the online tables (plat_save_trusted). */
static uint8_t sbuf[4096 + 8];
static int trusted = 1;
static uint64_t save_sig(const uint8_t *p, uint32_t n)
{
    uint64_t h = 0x4e13a7dc46c2cab8ull ^ n;
    for (uint32_t i = 0; i < n; i++) { h ^= p[i]; h *= 0x100000001b3ull; h ^= h >> 29; }
    h ^= 0xf8b318a102e982e4ull;
    h ^= h >> 33; h *= 0xff51afd7ed558ccdull; h ^= h >> 33; h *= 0xc4ceb9fe1a85ec53ull; h ^= h >> 33;
    return h;
}
void plat_save(const void *data, uint32_t len)
{
    if (len > 4096) { js_save(data, len); return; }
    memcpy(sbuf, data, len);
    uint64_t h = save_sig(sbuf, len);
    for (int i = 0; i < 8; i++) sbuf[len + i] = (uint8_t)(h >> (i * 8));
    js_save(sbuf, len + 8);
}
uint32_t plat_load(void *data, uint32_t max)
{
    uint32_t n = js_load(sbuf, sizeof sbuf);
    if (n < 8) return 0;
    uint32_t size = sbuf[6] | (uint32_t)sbuf[7] << 8;   /* Save.size, after magic and version */
    if (n == size + 8) {                                 /* signed */
        uint64_t h = save_sig(sbuf, size), g = 0;
        for (int i = 0; i < 8; i++) g |= (uint64_t)sbuf[size + i] << (i * 8);
        trusted = h == g;
        n = size;
    } else trusted = 0;                                 /* unsigned (from before Dec 20 or edited): off the online tables */
    if (n > max) return 0;
    memcpy(data, sbuf, n);
    return n;
}
int plat_save_trusted(void) { return trusted; }
void plat_tone(uint16_t f, uint16_t ms) { js_tone(f, ms); }
void plat_voice(int ch, uint16_t f, uint16_t ms, uint8_t vol) { js_voice(ch, f, ms, vol); }
void plat_send_record(int fish, const char *name, int cm, uint32_t g) { js_send_record(fish, name, cm, g); }
void plat_send_winter(uint32_t id, const char *name, int mode, int harsh, int32_t minutes, int alive, int32_t dies) { js_send_winter(id, name, mode, harsh, minutes, alive, dies); }
int plat_online(void) { return 1; }
int plat_top_winter(int list, int i, char *name, int32_t *minutes, int *mode, int *flags)
{
    int32_t v[3] = {0, 0, 0};
    int r = js_top_winter(list, i, name, v);
    *minutes = v[0]; *mode = v[1]; *flags = v[2];
    return r;
}
int plat_top_info(int list, int i, int32_t v[5]) { return js_top_info(list, i, v); }
void plat_send_bear(uint32_t id, const char *name, int mode, int32_t minutes) { js_send_bear(id, name, mode, minutes); }
void plat_send_catch(int fish, const char *name, int cm, uint32_t g) { js_send_catch(fish, name, cm, g); }
void plat_send_were(uint32_t id, const char *name, int mode, int32_t minutes) { js_send_were(id, name, mode, minutes); }
void plat_send_respect(const char *name, int n) { js_send_respect(name, n); }
int plat_backup_code(char *code) { return js_backup_code(code); }
void plat_restore(const char *code) { js_restore(code); }
int plat_restore_status(void) { return js_restore_status(); }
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
EXPORT(web_lang) int web_lang(void) { return game_lang(); }
EXPORT(web_set_lang) void web_set_lang(int et) { game_set_lang(et); }
EXPORT(web_suspend) void web_suspend(void) { game_suspend(); }
