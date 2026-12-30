#!/bin/sh
# Does the game still fit the Game & Watch? Compiles the core for its processor (Cortex-M7) without retro-go and adds up
# what goes where, as gw/patch_retro_go.py's linker lines do. Fails when a limit is passed. Needs gcc-arm-none-eabi.
# It is a few KB off from the real build: gw/main_kalamees.c isn't in it, and retro-go has its own compiler version.
set -e
cd "$(dirname "$0")/.."
RAM_MAX=$((724 - 12))      # KB: RAM_EMU, less about 6 for main_kalamees.c and 6 to spare
FLASH_MAX=1380             # KB of the 4 MB beside retro-go; about 1430 by the free space seen on Dec 26, not yet by a full build
CC=arm-none-eabi-gcc
command -v $CC >/dev/null || { echo "no $CC: install gcc-arm-none-eabi" >&2; exit 1; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir "$T/build"; ln -s "$PWD" "$T/kalamees"
echo '#define ENABLE_HOMEBREW_KALAMEES' > "$T/build/config.h"
printf '#include <stddef.h>\nvoid *itc_malloc(size_t n);\n' > "$T/gw_malloc.h"
cat > "$T/link.ld" <<'LD'
MEMORY
{
  EXT (rx) : ORIGIN = 0x90000000, LENGTH = 16M
  RAM (rwx) : ORIGIN = 0x24000000, LENGTH = 16M
}
SECTIONS
{
  .ext : { *(.extflash_emu_data) *(.rodata*.str1.* .rodata.LANG_ET) } > EXT
  .overlay : { *(.data .data* .text .text* .rodata .rodata*) } > RAM AT> EXT
  .zero (NOLOAD) : { *(.bss .bss* COMMON) } > RAM
  .stubs : { *(.stubs) } > RAM
  /DISCARD/ : { *(.ARM.exidx*) }
}
LD
M7="-mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard"
$CC $M7 -O2 -Wall -ffreestanding -ffunction-sections -fdata-sections -I"$T" -c gw/kalamees_core.c -o "$T/core.o"
# what retro-go and main_kalamees.c have (plat_*, memcpy, ...): empty, not counted. __aeabi_* come from libgcc
{ echo '.syntax unified'; arm-none-eabi-nm -u "$T/core.o" | awk '$2 !~ /^__/ {print ".section .stubs,\"ax\"\n.global " $2 "\n.thumb_func\n" $2 ": bx lr"}'; } > "$T/stubs.s"
$CC $M7 -c "$T/stubs.s" -o "$T/stubs.o"
$CC $M7 -nostdlib -Wl,--gc-sections -Wl,--no-warn-rwx-segments \
  -Wl,-u,game_frame,-u,game_init,-u,game_suspend,-e,game_frame -T "$T/link.ld" "$T/core.o" "$T/stubs.o" -lgcc -o "$T/core.elf"
set -- $(arm-none-eabi-size -A "$T/core.elf" | awk '$1==".ext"{e=$2} $1==".overlay"{o=$2} $1==".zero"{z=$2} END{print int(e/1024), int((o+1023)/1024), int((z+1023)/1024)}')
RAM=$(($2 + $3)); FLASH=$(($1 + $2))
echo "Game & Watch: RAM $RAM KB of $RAM_MAX (code and tables $2, the rest $3), flash $FLASH KB of $FLASH_MAX (art and texts $1, code $2)"
[ $2 -gt 0 ] && [ $3 -gt 0 ] && [ $RAM -le $RAM_MAX ] && [ $FLASH -le $FLASH_MAX ] || { echo "TOO BIG FOR THE GAME & WATCH" >&2; exit 1; }
