/* Game & Watch platform for Kalamees, as a native app inside game-and-watch-retro-go
 * (sylverb fork, tested against commit 50c6334).
 *
 * gw/patch_retro_go.py copies this file to Core/Src/porting/kalamees/ and the core to
 * kalamees/ in the retro-go tree, then patches retro-go so that "Kalamees" shows up
 * as its own tab once roms/kalamees/kalamees.kal exists. The core is compiled as one
 * unit (gw/kalamees_core.c) next to this file, and both land in a RAM overlay the
 * launcher copies in from external flash, like every retro-go emulator.
 *
 * What retro-go keeps for itself:
 *   PAUSE/SET           retro-go game menu (and PAUSE/SET + d-pad = volume/brightness)
 *   POWER               save to flash, then deep sleep
 * Everything else reaches the game: d-pad, A, B, GAME, TIME.
 *
 * Saves: the game hands us its save struct often (about once a second while something
 * changes). We keep it in RAM and write external flash only when it matters: PAUSE/SET
 * is pressed (so "Quit to menu" never loses anything), power off, the menu's save
 * entries, and every 5 minutes as a safety net. The slot is the 4 KB that
 * parse_roms.py gives the kalamees.kal file.
 *
 * Time: game time follows the RTC (GW_GetUnixTime). Set the clock in retro-go first. */
#include "build/config.h"

#ifdef ENABLE_HOMEBREW_KALAMEES
#include <odroid_system.h>
#include <stdint.h>
#include <string.h>
#include <limits.h>

#include "main.h"
#include "gw_lcd.h"
#include "gw_audio.h"
#include "common.h"
#include "rom_manager.h"
#include "appid.h"
#include "rg_rtc.h"

#include "main_kalamees.h"
#include "kalamees/src/platform.h"
#include "kalamees/src/gfx.h"
#include "kalamees/src/assets.h"

#define KAL_FPS 60
#define KAL_SAMPLE_RATE 32768                       /* the rate tamalib uses on this SAI setup */
#define KAL_SAMPLES_PER_FRAME (KAL_SAMPLE_RATE / KAL_FPS)
#define KAL_FLUSH_MS (5u * 60u * 1000u)

#define SAVE_MAGIC_GW 0x4B4C4D53u                   /* "KLMS": our header in the flash slot */
#define SAVE_MAX 4088                               /* game.c asserts sizeof(Save) fits; the flash slot is 4 KB, FlashSave's header 8 */

/* ---------- display ---------- */

static uint16_t lut565[256];
static const uint8_t *last_fb;

void plat_present(const uint8_t *fb) { last_fb = fb; }

static void blit(void)
{
    uint16_t *dst = lcd_get_active_buffer();
    if (last_fb) {
        /* The LCD buffers are uncached and unbuffered (retro-go's MPU setup), so every store
         * stalls: write two pixels per 32-bit store, half as many. */
        if (((uintptr_t)dst & 3) == 0) {
            uint32_t *d32 = (uint32_t *)dst;
            for (int i = 0; i < SCREEN_W * SCREEN_H / 2; i++)
                d32[i] = lut565[last_fb[2 * i]] | (uint32_t)lut565[last_fb[2 * i + 1]] << 16;
        } else {
            for (int i = 0; i < SCREEN_W * SCREEN_H; i++) dst[i] = lut565[last_fb[i]];
        }
    }
    common_ingame_overlay();
}

/* ---------- buttons and clocks ---------- */

static uint32_t cur_buttons;

uint32_t plat_buttons(void) { return cur_buttons; }
uint32_t plat_millis(void) { return HAL_GetTick(); }
int64_t plat_unix_time(void) { return (int64_t)GW_GetUnixTime(); }
int32_t plat_utc_offset(void) { return 0; }   /* retro-go's clock is set to local time */

static uint32_t map_buttons(const odroid_gamepad_state_t *j)
{
    uint32_t b = 0;
    if (j->values[ODROID_INPUT_LEFT]) b |= BTN_LEFT;
    if (j->values[ODROID_INPUT_RIGHT]) b |= BTN_RIGHT;
    if (j->values[ODROID_INPUT_UP]) b |= BTN_UP;
    if (j->values[ODROID_INPUT_DOWN]) b |= BTN_DOWN;
    if (j->values[ODROID_INPUT_A]) b |= BTN_A;
    if (j->values[ODROID_INPUT_B]) b |= BTN_B;
    if (j->values[ODROID_INPUT_START]) b |= BTN_GAME;    /* GAME button */
    if (j->values[ODROID_INPUT_SELECT]) b |= BTN_TIME;   /* TIME button */
    return b;
}

/* ---------- saves ---------- */

typedef struct {
    uint32_t magic;
    uint32_t len;
    uint8_t data[SAVE_MAX];
} FlashSave;

static FlashSave save_ram __attribute__((aligned(4)));
static uint8_t save_pending;
static uint32_t last_flush_ms;

static const FlashSave *save_slot(void)
{
    if (!ACTIVE_FILE || !ACTIVE_FILE->save_address) return 0;
    return (const FlashSave *)ACTIVE_FILE->save_address;
}

static uint16_t save_version(const uint8_t *d) { return (uint16_t)(d[4] | d[5] << 8); }   /* Save.version, after its magic */

void plat_save(const void *data, uint32_t len)
{
    if (len > SAVE_MAX) return;
    /* An older build can't read a newer save and starts a new winter: never write that over it. */
    const FlashSave *f = save_slot();
    if (f && f->magic == SAVE_MAGIC_GW && save_version(f->data) > save_version(data)) return;
    save_ram.magic = SAVE_MAGIC_GW;
    save_ram.len = len;
    memcpy(save_ram.data, data, len);
    save_pending = 1;
}

uint32_t plat_load(void *data, uint32_t max)
{
    const FlashSave *f = save_slot();
    if (!f || f->magic != SAVE_MAGIC_GW || f->len == 0 || f->len > SAVE_MAX) return 0;
    if (f->len > max) { memcpy(data, f->data, max); return max; }   /* a newer build's, too long for this one: the core sees its version */
    memcpy(data, f->data, f->len);
    memcpy(&save_ram, f, 8 + f->len);           /* so an unchanged save is not rewritten */
    return f->len;
}

static void flush_save(void)
{
    const FlashSave *f = save_slot();
    last_flush_ms = HAL_GetTick();
    if (!f || !save_pending) return;
    save_pending = 0;
    uint32_t size = 8 + save_ram.len;
    if (memcmp(f, &save_ram, size) == 0) return;    /* flash already holds this */
    odroid_audio_mute(true);
    store_save((const uint8_t *)f, (const uint8_t *)&save_ram, (size + 3) & ~3u);
    odroid_audio_mute(false);
}

/* Called by retro-go: power button, "Save & Continue", "Save & Quit", "Power off". */
static bool SaveState(char *pathName)
{
    (void)pathName;
    game_suspend();                             /* hands the latest state to plat_save */
    flush_save();
    return true;
}

/* "Reload": the game always runs from its one save, so there is nothing to swap in. */
static bool LoadState(char *pathName)
{
    (void)pathName;
    return true;
}

/* ---------- sound: one square-wave tone at a time ---------- */

static volatile uint32_t tone_left;             /* samples still to play */
static volatile uint32_t tone_step;             /* phase step per sample: freq * 2^32 / rate, so every pitch is exact */
static uint32_t tone_phase;

void plat_tone(uint16_t freq_hz, uint16_t ms)
{
    if (!freq_hz || !ms) { tone_left = 0; return; }
    tone_step = (uint32_t)freq_hz * (uint32_t)(0x100000000ull / KAL_SAMPLE_RATE);   /* the radio's tunes stay in tune */
    tone_phase = 0;
    tone_left = (uint32_t)KAL_SAMPLE_RATE * ms / 1000u;
}

/* The radio's music (Silver): two more voices beside the tone, 0 a square lead, 1 a triangle bass. */
static volatile uint32_t v_left[2], v_step[2], v_len[2];
static volatile uint8_t v_vol[2];
static uint32_t v_phase[2];
void plat_voice(int ch, uint16_t freq_hz, uint16_t ms, uint8_t vol)
{
    if (ch < 0 || ch > 1) return;
    if (!freq_hz || !ms) { v_left[ch] = 0; return; }
    v_step[ch] = (uint32_t)freq_hz * (uint32_t)(0x100000000ull / KAL_SAMPLE_RATE);
    v_vol[ch] = vol;
    v_len[ch] = v_left[ch] = (uint32_t)KAL_SAMPLE_RATE * ms / 1000u;
}

/* No network on the Game & Watch: the radio shows this player's own records. */
void plat_send_record(int fish, const char *name, int cm, uint32_t g) { (void)fish; (void)name; (void)cm; (void)g; }
int plat_world_record(int fish, char *name, int *cm, uint32_t *g) { (void)fish; (void)name; (void)cm; (void)g; return 0; }

void plat_send_winter(uint32_t id, const char *name, int mode, int harsh, int32_t minutes, int alive, int32_t dies) { (void)dies; (void)id; (void)name; (void)mode; (void)harsh; (void)minutes; (void)alive; }
int plat_top_winter(int list, int i, char *name, int32_t *minutes, int *mode, int *flags) { (void)list; (void)i; (void)name; (void)minutes; (void)mode; (void)flags; return 0; }

int plat_online(void) { return 0; }
int plat_top_info(int list, int i, int32_t v[5]) { (void)list; (void)i; (void)v; return 0; }

void plat_send_bear(uint32_t id, const char *name, int mode, int32_t minutes) { (void)id; (void)name; (void)mode; (void)minutes; }
void plat_send_catch(int fish, const char *name, int cm, uint32_t g) { (void)fish; (void)name; (void)cm; (void)g; }
void plat_send_respect(const char *name, int n) { (void)name; (void)n; }
void plat_send_were(uint32_t id, const char *name, int mode, int32_t minutes) { (void)id; (void)name; (void)mode; (void)minutes; }

int plat_save_trusted(void) { return 1; }
int plat_backup_code(char *code) { (void)code; return 0; }   /* no network on the G&W */
void plat_restore(const char *code) { (void)code; }
int plat_restore_status(void) { return 3; }

static void submit_audio(void)
{
    int16_t *buf = audio_get_active_buffer();
    uint16_t n = audio_get_buffer_length();
    if (common_emu_sound_loop_is_muted() || (!tone_left && !v_left[0] && !v_left[1])) {
        if (!tone_left) tone_phase = 0;
        memset(buf, 0, n * sizeof(int16_t));
        return;
    }
    /* volume at most 1/8 of full scale: a raw square wave is loud on this speaker */
    int32_t hi = (int32_t)common_emu_sound_get_volume() * SHRT_MAX >> 11;
    for (uint16_t i = 0; i < n; i++) {
        int32_t s = 0;
        if (tone_left) {
            s += (tone_phase >> 31) ? -hi : hi;
            tone_phase += tone_step;
            tone_left--;
        }
        for (int c = 0; c < 2; c++) {
            if (!v_left[c]) continue;
            /* each note: a short attack, then down to 70%, and a release over its last 1/8 */
            uint32_t pos = v_len[c] - v_left[c], rel = v_len[c] / 8 + 1;
            int32_t env = pos < 256 ? (int32_t)pos : 256 - (int32_t)(pos * 77 / v_len[c]);
            if (v_left[c] < rel) env = env * (int32_t)v_left[c] / (int32_t)rel;
            int32_t a = hi * v_vol[c] / 255 * env / 256, w;
            if (c == 0) w = (v_phase[c] >> 30) == 0 ? a : -a / 3;                  /* a 25% pulse, centred */
            else { uint32_t t = v_phase[c] >> 16; w = (int32_t)(t < 32768 ? t : 65535 - t) * 2 - 32768; w = w * a * 3 / 2 / 32768; }   /* triangle, louder */
            s += c == 0 ? w * 3 / 5 : w;
            v_phase[c] += v_step[c];
            v_left[c]--;
        }
        buf[i] = (int16_t)(s > SHRT_MAX ? SHRT_MAX : s < -SHRT_MAX ? -SHRT_MAX : s);
    }
}

/* ---------- main loop ---------- */

_Noreturn void app_main_kalamees(uint8_t load_state, uint8_t start_paused, uint8_t save_slot_nr)
{
    (void)load_state; (void)start_paused; (void)save_slot_nr;   /* one save, always loaded */
    odroid_gamepad_state_t joystick;
    uint8_t pause_was = 0;

    odroid_system_init(APPID_KALAMEES, KAL_SAMPLE_RATE);
    odroid_system_emu_init(&LoadState, &SaveState, NULL);

    for (int i = 0; i < 256; i++) {
        uint32_t c = PALETTE_RGB[i];
        lut565[i] = (uint16_t)(((c >> 19) & 0x1F) << 11 | ((c >> 10) & 0x3F) << 5 | ((c >> 3) & 0x1F));
    }

    lcd_clear_buffers();
    lcd_set_refresh_rate(KAL_FPS);
    common_emu_state.frame_time_10us = (uint16_t)(100000 / KAL_FPS);
    common_emu_state.pause_after_frames = 0;

    odroid_input_read_gamepad(&joystick);
    cur_buttons = map_buttons(&joystick);
    game_init();
    last_flush_ms = HAL_GetTick();

    odroid_dialog_choice_t options[] = { ODROID_DIALOG_CHOICE_LAST };

    audio_start_playing(KAL_SAMPLES_PER_FRAME);

    for (;;) {
        wdog_refresh();
        /* Every frame is shown, however late. retro-go's own rule skips pictures until an emulator has caught up; this game
         * goes by the clock and never has to, and where every frame was over 16.7 ms (the darkest forest, Dec 26) the
         * screen stood still while the game went on. The sound's DMA keeps the pace (common_emu_sound_sync). */
        common_emu_frame_loop();
        common_emu_state.skip_frames = 0;
        common_emu_state.pause_frames = 0;
        odroid_input_read_gamepad(&joystick);

        /* PAUSE/SET opens retro-go's menu, whose "Quit to menu" does not save: save first. */
        if (joystick.values[ODROID_INPUT_VOLUME] && !pause_was) SaveState(NULL);
        pause_was = joystick.values[ODROID_INPUT_VOLUME];

        common_emu_input_loop(&joystick, options, &blit);   /* menu, macros, power button */
        cur_buttons = map_buttons(&joystick);

        game_frame();

        lcd_sleep_while_swap_pending();         /* a late frame: the other buffer may still be on the screen */
        blit();
        lcd_swap();

        if (save_pending && HAL_GetTick() - last_flush_ms > KAL_FLUSH_MS) flush_save();

        submit_audio();
        common_emu_sound_sync(false);
    }
}

#endif
