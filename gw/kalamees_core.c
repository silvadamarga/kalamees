/* The Kalamees core (game.c, gfx.c, assets.c) as one compile unit for retro-go.
 * retro-go names objects build/<system>/<file>.o and finds sources through one shared
 * vpath, so a plain gfx.c would collide with pce-go's gfx.c. One unit avoids that.
 * The three files share no static names. */
#include "build/config.h"

#ifdef ENABLE_HOMEBREW_KALAMEES
#include "gw_malloc.h"

/* The overlay (RAM_EMU, 724 KB) is the tight resource. Three things live outside it:
 * - the packed art and font (ART_DATA in assets.c) stay in memory-mapped external flash,
 *   in the section retro-go keeps for emulator data, and are read from there;
 * - so do the texts and the Estonian table (string literals; the linker script line that patch_retro_go.py adds);
 * - woods_keep and the fish's buffers (game.c, about 41 and 18 KB) go in ITCM (64 KB), which nothing else uses.
 *   emulator_start() calls itc_init() before every launch. The first ITCM block is at
 *   address 0, which C treats as NULL, so a small block is taken first. */
#define ART_DATA __attribute__((section(".extflash_emu_data")))
static void *kalamees_itc_alloc(size_t n)
{
    itc_malloc(16);
    return itc_malloc(n);
}
#define KALAMEES_KEEP_ALLOC(n) ((uint8_t *)kalamees_itc_alloc(n))

/* Rules and panels are compiled small, what draws the world every frame fast. Saves about 40 KB of the overlay. */
#define SMALL_CODE _Pragma("GCC optimize (\"Os\")")
#define FAST_CODE _Pragma("GCC optimize (\"O2\")")

#include "kalamees/src/gfx.c"
#include "kalamees/src/assets.c"
#include "kalamees/src/game.c"
#endif
