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
/* Persist / restore the save blob. load returns bytes read, 0 if none. save must not write an older
 * version (uint16 at byte 4) over a newer one: the core starts a new winter when it can't read a save. */
void plat_save(const void *data, uint32_t len);
uint32_t plat_load(void *data, uint32_t max);
/* A short square-wave tone; freq 0 = silence. Fire-and-forget. */
void plat_tone(uint16_t freq_hz, uint16_t ms);
/* The radio's music (Silver): voice 0 the lead, 1 the bass, beside plat_tone (the sound effects).
 * vol 0..255; freq 0 = fade the voice out. Fire-and-forget like plat_tone. */
void plat_voice(int ch, uint16_t freq_hz, uint16_t ms, uint8_t vol);
/* Online records (Silver, Dec 20): send this player's biggest fish of a kind (fire-and-forget,
 * the server keeps the heavier one), and read the biggest anyone has caught: fills name (5 letters
 * + 0), cm and g, returns 1 when known, 2 when it is this player's own. No network: send does
 * nothing and world returns 0 (the G&W). */
void plat_send_record(int fish, const char *name, int cm, uint32_t g);
int plat_world_record(int fish, char *name, int *cm, uint32_t *g);
/* This week's biggest fish (Silver, Dec 26): every fish landed goes to the platform, which sends on the ones heavier than
 * the player's best of the week (Monday to Sunday, UTC). Read it as list 5 of plat_top_winter, the fish itself with plat_top_info. */
void plat_send_catch(int fish, const char *name, int cm, uint32_t g);
/* Longest winters (Silver): send this winter (id = its weather seed) now and then while it lasts and
 * when it ends; harsh = 1 played harsh all the way, 2 a hardcore one (one life); dies = the minutes it will last if the player stays away
 * (0 = unknown), so the lists know a death before the game is opened again (Dec 22). Read row i of list 1 (harsh; list 0, those not harsh all the way,
 * is not shown since Dec 26): returns its place (1..), 0 = no row; flags 1 = still going, 2 = this player's.
 * List 7: the longest hardcore winters; mode 3 = a hardcore one, in list 1 too.
 * The first rows are the best 50, a row past them is this player's own place. No network: 0. */
#define TOP_MAX 51
void plat_send_winter(uint32_t id, const char *name, int mode, int harsh, int32_t minutes, int alive, int32_t dies);
int plat_online(void);                /* 0: no network on this device, don't work out what to send (the G&W) */
int plat_top_winter(int list, int i, char *name, int32_t *minutes, int *mode, int *flags);
/* Bear speedrun (Silver): minutes from a winter's start to its first bear. Read it as list 2 of
 * plat_top_winter (fastest first). */
void plat_send_bear(uint32_t id, const char *name, int mode, int32_t minutes);
/* The same to the winter's werewolf: list 4 of plat_top_winter. */
void plat_send_were(uint32_t id, const char *name, int mode, int32_t minutes);
/* Respect (Silver, Dec 26): how many undersized fish this player ever let go. Read it as list 6 of plat_top_winter, the number in minutes. */
void plat_send_respect(const char *name, int n);
/* More about row i of those lists, or list 3 row = fish kind for the record fish (Silver, Dec 22).
 * v: hours since the winter began, hours since the player was last seen (bear, werewolf: killed, fish: caught, respect: earned),
 * the player's biggest fish: kind, cm, g; -1 = unknown. Returns 0 when nothing is known. */
int plat_top_info(int list, int i, int32_t v[5]);
/* Online save backup (Silver, Dec 21: iOS wiped the home screen app). The web uploads every save
 * itself; backup_code fills this player's 6-letter restore code (+ 0) once the server has it and
 * returns 1, else 0 (the G&W: always 0). restore asks the server for the winter with that code:
 * on success the page reloads with it; restore_status: 0 idle, 1 asking, 2 no such code / offline,
 * 3 no backups on this device. */
int plat_backup_code(char *code);
void plat_restore(const char *code);
int plat_restore_status(void);
/* 0 when the save plat_load gave back was edited outside the game (the web signs its saves). */
int plat_save_trusted(void);

/* Provided by the core. */
void game_init(void);
void game_frame(void);
int game_lang(void);                  /* 0 English, 1 Estonian: the page around the game follows it */
void game_set_lang(int et);           /* the page can change it too */
void game_suspend(void);              /* about to power off / tab hidden: save now */

#endif
