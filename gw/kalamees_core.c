/* The Kalamees core (game.c, gfx.c, assets.c) as one compile unit for retro-go.
 * retro-go names objects build/<system>/<file>.o and finds sources through one shared
 * vpath, so a plain gfx.c would collide with pce-go's gfx.c. One unit avoids that.
 * The three files share no static names. */
#include "build/config.h"

#ifdef ENABLE_HOMEBREW_KALAMEES
#include "kalamees/src/gfx.c"
#include "kalamees/src/assets.c"
#include "kalamees/src/game.c"
#endif
