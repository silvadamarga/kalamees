/* Game & Watch platform for Kalamees (retro-go). SKETCH, NOT BUILT OR TESTED YET.
 *
 * The idea: add Kalamees as a native app in game-and-watch-retro-go, compile
 * src/game.c, src/gfx.c, src/assets.c and this file, and call kalamees_main().
 * Function names below follow sylverb/game-and-watch-retro-go as we understand it
 * (GW_GetUnixTime in Core/Src/retro-go/rg_rtc.c is confirmed); check every other name
 * against the tree when porting.
 *
 * Memory: g_fb 76.8 KB + world 153.6 KB + starved 38.4 KB of RAM, about 92 KB of flash
 * for all art (compressed). */
#include "../src/platform.h"
#include "../src/gfx.h"
#include "../src/assets.h"
/* #include "gw_lcd.h"  #include "gw_buttons.h"  #include "rg_rtc.h"  #include "main.h" */

static uint16_t lut565[16];

uint32_t plat_buttons(void)
{
    uint32_t hw = buttons_get(), b = 0;          /* retro-go button bits */
    if (hw & B_Left) b |= BTN_LEFT;
    if (hw & B_Right) b |= BTN_RIGHT;
    if (hw & B_Up) b |= BTN_UP;
    if (hw & B_Down) b |= BTN_DOWN;
    if (hw & B_A) b |= BTN_A;
    if (hw & B_B) b |= BTN_B;
    if (hw & B_GAME) b |= BTN_GAME;
    if (hw & B_TIME) b |= BTN_TIME;
    return b;
}

uint32_t plat_millis(void) { return HAL_GetTick(); }
int64_t plat_unix_time(void) { return (int64_t)GW_GetUnixTime(); }

void plat_present(const uint8_t *fb)
{
    uint16_t *dst = lcd_get_active_buffer();     /* 320x240 RGB565 */
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) dst[i] = lut565[fb[i]];
    lcd_swap();
}

/* Saves: keep it in RAM and write flash only on suspend (power button / exit),
 * the way the retro-go emulators save state. */
static uint8_t save_ram[512];
static uint32_t save_len;
void plat_save(const void *data, uint32_t len)
{
    const uint8_t *s = data;
    for (uint32_t i = 0; i < len && i < sizeof save_ram; i++) save_ram[i] = s[i];
    save_len = len;
}
uint32_t plat_load(void *data, uint32_t max)
{
    /* read the save file/sector into data (e.g. via retro-go's save-state storage) */
    return 0;
}
void plat_tone(uint16_t f, uint16_t ms) { /* fill the audio DMA buffer with a square wave */ }

void kalamees_main(void)
{
    for (int i = 0; i < 16; i++) {
        uint32_t c = PALETTE_RGB[i];
        lut565[i] = (uint16_t)(((c >> 19) & 0x1F) << 11 | ((c >> 10) & 0x3F) << 5 | ((c >> 3) & 0x1F));
    }
    game_init();
    for (;;) {
        game_frame();
        /* on power button: game_suspend(); write save_ram to flash; enter standby */
        /* wait for vsync / ~16 ms */
    }
}
