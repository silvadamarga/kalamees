/* Kalamees platform API: everything the game core needs from a device.
 * The core (game.c, gfx.c, assets.c) never touches hardware; each platform implements
 * these functions and calls game_init() once and game_frame() about 60 times a second.
 *
 * Implementations: web/platform_web.c (browser, WebAssembly) and gw/main_kalamees.c
 * (Game & Watch, retro-go). */
#ifndef KALAMEES_PLATFORM_H
#define KALAMEES_PLATFORM_H
#include <stdint.h>

/* Buttons, as a bitmask. */
enum {
    BTN_LEFT = 1 << 0, BTN_RIGHT = 1 << 1, BTN_UP = 1 << 2, BTN_DOWN = 1 << 3,
    BTN_A = 1 << 4, BTN_B = 1 << 5, BTN_GAME = 1 << 6, BTN_TIME = 1 << 7,
};

uint32_t plat_buttons(void);          /* currently held buttons */
uint32_t plat_millis(void);           /* monotonic ms, for animation only */
int64_t plat_unix_time(void);         /* wall clock in seconds; G&W: GW_GetUnixTime() */
int32_t plat_utc_offset(void);        /* seconds to add to it for the local time of day (G&W: its RTC is local, 0) */
/* Show g_fb (320x240 palette indices) using PALETTE_RGB from assets.h. */
void plat_present(const uint8_t *fb);
/* Persist / restore the save blob. load returns bytes read, 0 if none. */
void plat_save(const void *data, uint32_t len);
uint32_t plat_load(void *data, uint32_t max);
/* A short square-wave tone; freq 0 = silence. Fire-and-forget. */
void plat_tone(uint16_t freq_hz, uint16_t ms);
/* Online records (Silver, Dec 20): send this player's biggest fish of a kind (fire-and-forget,
 * the server keeps the heavier one), and read the biggest anyone has caught: fills name (5 letters
 * + 0), cm and g, returns 1 when known, 2 when it is this player's own. No network: send does
 * nothing and world returns 0 (the G&W). */
void plat_send_record(int fish, const char *name, int cm, uint32_t g);
int plat_world_record(int fish, char *name, int *cm, uint32_t *g);

/* Provided by the core. */
void game_init(void);
void game_frame(void);
void game_suspend(void);              /* about to power off / tab hidden: save now */

#endif
