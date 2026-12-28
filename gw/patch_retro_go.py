#!/usr/bin/env python3
"""Add Kalamees to a game-and-watch-retro-go tree (sylverb fork) as its own launcher tab.

Usage: python3 gw/patch_retro_go.py /path/to/game-and-watch-retro-go

It copies the sources in, then edits retro-go's build and launcher files. Every edit
is anchored on text from commit 50c6334; if an anchor is missing the script stops
and names it, so a newer retro-go fails loudly instead of half-patched. Running it
again is safe: edits already made are skipped, sources are copied again.

Kalamees follows the Tamagotchi app's wiring: roms/kalamees/kalamees.kal switches it
on (parse_roms.py only builds systems that have a file) and gets a 4 KB save slot.
The code runs from a RAM overlay copied in from external flash at launch.
"""
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent          # kalamees/gw
KAL = HERE.parent                               # kalamees/


def copy_sources(rg: Path):
    dst = rg / "kalamees" / "src"
    dst.mkdir(parents=True, exist_ok=True)
    for f in ("game.c", "gfx.c", "gfx.h", "assets.c", "assets.h", "platform.h", "tune.h", "lang_et.inc", "fish.inc", "catch.inc", "ui.inc"):
        shutil.copy2(KAL / "src" / f, dst / f)
    port = rg / "Core" / "Src" / "porting" / "kalamees"
    port.mkdir(parents=True, exist_ok=True)
    shutil.copy2(HERE / "main_kalamees.c", port / "main_kalamees.c")
    shutil.copy2(HERE / "kalamees_core.c", port / "kalamees_core.c")
    inc = rg / "Core" / "Inc" / "porting" / "kalamees"
    inc.mkdir(parents=True, exist_ok=True)
    shutil.copy2(HERE / "main_kalamees.h", inc / "main_kalamees.h")
    shutil.copy2(HERE / "logos_kalamees.c", rg / "Core" / "Src" / "retro-go" / "rg_logos_kalamees.c")
    roms = rg / "roms" / "kalamees"
    roms.mkdir(parents=True, exist_ok=True)
    rom = roms / "kalamees.kal"
    if not rom.exists():
        # parse_roms.py needs a file to enable the system; the game reads nothing from it.
        rom.write_bytes(b"KALAMEES\n")


# (file, anchor, new text, mode) where mode is "after", "before" or "replace".
# "check" is text that proves the edit is already there.
EDITS = [
    # ---- Makefile: sources, includes, extflash image ----
    ("Makefile", "Core/Src/porting/tama/main_tama.c\n",
     "\nKALAMEES_C_SOURCES = \\\n"
     "Core/Src/porting/kalamees/kalamees_core.c \\\n"
     "Core/Src/porting/kalamees/main_kalamees.c\n",
     "after", "KALAMEES_C_SOURCES ="),
    ("Makefile", "-Itamalib \\\n-I.\n",
     "\nKALAMEES_C_INCLUDES +=  \\\n"
     "-ICore/Inc \\\n"
     "-ICore/Src/porting/lib \\\n"
     "-Iretro-go-stm32/components/odroid \\\n"
     "-I.\n",
     "after", "KALAMEES_C_INCLUDES +="),
    ("Makefile", "-j .overlay_tama $<", "-j .overlay_tama -j .overlay_kalamees $<",
     "replace", "-j .overlay_kalamees"),

    # ---- Makefile.common: objects, rules, build dir, rom tracking, launcher logos ----
    ("Makefile.common", "Core/Src/retro-go/rg_logos.c\n",
     "Core/Src/retro-go/rg_logos.c \\\nCore/Src/retro-go/rg_logos_kalamees.c\n",
     "replace", "rg_logos_kalamees.c"),
    ("Makefile.common", "-ICore/Inc/porting/tama \\\n",
     "-ICore/Inc/porting/kalamees \\\n", "after", "-ICore/Inc/porting/kalamees"),
    ("Makefile.common",
     "TAMA_OBJECTS = $(addprefix $(BUILD_DIR)/tama/,$(notdir $(TAMA_C_SOURCES:.c=.o)))\n",
     "KALAMEES_OBJECTS = $(addprefix $(BUILD_DIR)/kalamees/,$(notdir $(KALAMEES_C_SOURCES:.c=.o)))\n",
     "after", "KALAMEES_OBJECTS ="),
    ("Makefile.common", "$(TAMA_C_SOURCES) $(SDK_C_SOURCES)",
     "$(TAMA_C_SOURCES) $(KALAMEES_C_SOURCES) $(SDK_C_SOURCES)", "replace", "$(KALAMEES_C_SOURCES) $(SDK"),
    ("Makefile.common", "$(TAMA_OBJECTS) Makefile.common Makefile $(LDSCRIPT)",
     "$(TAMA_OBJECTS) $(KALAMEES_OBJECTS) Makefile.common Makefile $(LDSCRIPT)",
     "replace", "$(KALAMEES_OBJECTS) Makefile.common"),
    ("Makefile.common", "$(TAMA_OBJECTS) $(LDFLAGS) -o $@",
     "$(TAMA_OBJECTS) $(KALAMEES_OBJECTS) $(LDFLAGS) -o $@",
     "replace", "$(KALAMEES_OBJECTS) $(LDFLAGS)"),
    ("Makefile.common",
     "\t$(V)$(CC) -c $(CFLAGS) $(TAMA_C_INCLUDES) -Wa,-a,-ad,-alms=$(BUILD_DIR)/tama/$(notdir $(<:.c=.lst)) $< -o $@\n",
     "\n$(BUILD_DIR)/kalamees/%.o: %.c Makefile.common Makefile $(SDK_HEADERS) $(BUILD_DIR)/config.h | $(BUILD_DIR)\n"
     "\t$(V)$(ECHO) [ CC kalamees ] $(notdir $<)\n"
     "\t$(V)$(CC) -c $(CFLAGS) -O2 $(KALAMEES_C_INCLUDES) -Wa,-a,-ad,-alms=$(BUILD_DIR)/kalamees/$(notdir $(<:.c=.lst)) $< -o $@\n",
     "after", "$(BUILD_DIR)/kalamees/%.o:"),
    ("Makefile.common", "\t$(V)mkdir $@/tama\n", "\t$(V)mkdir $@/kalamees\n",
     "after", "mkdir $@/kalamees"),
    ("Makefile.common", "roms/amstrad roms/tama\n", "roms/amstrad roms/tama roms/kalamees\n",
     "replace", "roms/tama roms/kalamees"),

    # ---- linker script: the game's texts stay in external flash, beside its art ----
    ("STM32H7B0VBTx_FLASH.ld", "    *(.extflash_emu_data)\n",
     "    build/kalamees/kalamees_core.o (.rodata*.str1.* .rodata.LANG_ET)\n", "after", "kalamees_core.o (.rodata*.str1.*"),

    # ---- linker script: the overlay ----
    ("STM32H7B0VBTx_FLASH.ld", "  _OVERLAY_TAMA_BSS_SIZE = SIZEOF(.overlay_tama_bss);\n",
     "\n"
     "  .overlay_kalamees __RAM_EMU_START__ : {\n"
     "    . = ALIGN(4);\n"
     "    __ram_emu_kalamees_start__ = .;\n"
     "    build/kalamees/*.o (.data .data* .text .text* .rodata .rodata*)\n"
     "    . = ALIGN(4);\n"
     "    _OVERLAY_KALAMEES_LOAD_END = .;\n"
     "  } AT> EXTFLASH\n"
     "  _OVERLAY_KALAMEES_LOAD_START = LOADADDR(.overlay_kalamees);\n"
     "  _OVERLAY_KALAMEES_SIZE = SIZEOF(.overlay_kalamees);\n"
     "\n"
     "  .overlay_kalamees_bss _OVERLAY_KALAMEES_LOAD_END : {\n"
     "    . = ALIGN(4);\n"
     "    _OVERLAY_KALAMEES_BSS_START = .;\n"
     "    build/kalamees/*.o (.bss .bss*)\n"
     "    . = ALIGN(4);\n"
     "    build/kalamees/*.o (COMMON)\n"
     "    . = ALIGN(4);\n"
     "    __ram_emu_kalamees_end__ = .;\n"
     "    _OVERLAY_KALAMEES_BSS_END = .;\n"
     "    ASSERT(ABSOLUTE(_OVERLAY_KALAMEES_BSS_END) < __RAM_EMU_END__, \"Error: KALAMEES BSS overflow\");\n"
     "  }\n"
     "  _OVERLAY_KALAMEES_BSS_SIZE = SIZEOF(.overlay_kalamees_bss);\n",
     "after", ".overlay_kalamees "),
    ("Core/Inc/gw_linker.h", "extern uint8_t _OVERLAY_TAMA_BSS_SIZE;\n",
     "extern void * _OVERLAY_KALAMEES_LOAD_START[];\n"
     "extern uint8_t _OVERLAY_KALAMEES_SIZE;\n"
     "extern void * _OVERLAY_KALAMEES_BSS_START[];\n"
     "extern uint8_t _OVERLAY_KALAMEES_BSS_SIZE;\n",
     "after", "_OVERLAY_KALAMEES_SIZE"),

    # ---- app id, logos ----
    ("Core/Inc/retro-go/appid.h", "    APPID_COUNT,\n", "    APPID_KALAMEES = 14,\n",
     "before", "APPID_KALAMEES"),
    ("Core/Inc/retro-go/bitmaps.h", "extern const retro_logo_image header_tama;\n",
     "extern const retro_logo_image header_kalamees;\n", "after", "header_kalamees"),
    ("Core/Inc/retro-go/bitmaps.h", "extern const retro_logo_image pad_tama;\n",
     "extern const retro_logo_image pad_kalamees;\n", "after", "pad_kalamees"),

    # ---- parse_roms.py: save slot size, system, ENABLE define ----
    ("parse_roms.py", '    "tama": 8 * 1024,\n', '    "kalamees": 4 * 1024,\n',
     "after", '"kalamees": 4 * 1024'),
    ("parse_roms.py", "        romdef.setdefault('tama', {})\n",
     "        romdef.setdefault('kalamees', {})\n", "after", "romdef.setdefault('kalamees'"),
    ("parse_roms.py", '        build_config += "#define ENABLE_EMULATOR_TAMA\\n" if rom_size > 0 else ""\n'
                      "        if system_save_size > larger_save_size : larger_save_size = system_save_size\n",
     "\n"
     "        system_save_size, save_size, rom_size, img_size, current_id, larger_rom_size = self.generate_system(\n"
     '            "Core/Src/retro-go/kalamees_roms.c",\n'
     '            "Kalamees",\n'
     '            "kalamees_system",\n'
     '            "kalamees",\n'
     '            ["kal"],\n'
     '            "SAVE_KALAMEES_",\n'
     '            romdef["kalamees"],\n'
     "            None,\n"
     "            current_id,\n"
     "        )\n"
     "        total_save_size += save_size\n"
     "        total_rom_size += rom_size\n"
     "        total_img_size += img_size\n"
     '        build_config += "#define ENABLE_HOMEBREW_KALAMEES\\n" if rom_size > 0 else ""\n'
     "        if system_save_size > larger_save_size : larger_save_size = system_save_size\n",
     "after", '"Core/Src/retro-go/kalamees_roms.c"'),

    # ---- launcher: system list, tab, start ----
    ("Core/Src/retro-go/rom_manager.c", '#include "tama_roms.c"\n', '#include "kalamees_roms.c"\n',
     "after", '#include "kalamees_roms.c"'),
    ("Core/Src/retro-go/rom_manager.c", "    &tama_system,\n", "    &kalamees_system,\n",
     "after", "&kalamees_system"),
    ("Core/Src/retro-go/rg_emulators.c", '#include "main_tama.h"\n', '#include "main_kalamees.h"\n',
     "after", '#include "main_kalamees.h"'),
    ("Core/Src/retro-go/rg_emulators.c",
     "      app_main_tama(load_state, start_paused, save_slot);\n  #endif\n",
     "    } else if(strcmp(emu->system_name, \"Kalamees\") == 0)  {\n"
     " #ifdef ENABLE_HOMEBREW_KALAMEES\n"
     "      memcpy(&__RAM_EMU_START__, &_OVERLAY_KALAMEES_LOAD_START, (size_t)&_OVERLAY_KALAMEES_SIZE);\n"
     "      memset(&_OVERLAY_KALAMEES_BSS_START, 0x0, (size_t)&_OVERLAY_KALAMEES_BSS_SIZE);\n"
     "      SCB_CleanDCache_by_Addr((uint32_t *)&__RAM_EMU_START__, (size_t)&_OVERLAY_KALAMEES_SIZE);\n"
     "      app_main_kalamees(load_state, start_paused, save_slot);\n"
     "  #endif\n",
     "after", "app_main_kalamees(load_state"),
    ("Core/Src/retro-go/rg_emulators.c", "|| defined(ENABLE_EMULATOR_TAMA))",
     "|| defined(ENABLE_EMULATOR_TAMA) || defined(ENABLE_HOMEBREW_KALAMEES))",
     "replace", "defined(ENABLE_HOMEBREW_KALAMEES))"),
    ("Core/Src/retro-go/rg_emulators.c",
     '    add_emulator("Tamagotchi", "tama", "b", "tamalib", 0, &pad_tama, &header_tama);\n#endif\n',
     "#ifdef ENABLE_HOMEBREW_KALAMEES\n"
     '    add_emulator("Kalamees", "kalamees", "kal", "kalamees", 0, &pad_kalamees, &header_kalamees);\n'
     "#endif\n",
     "after", 'add_emulator("Kalamees"'),
]


def apply(rg: Path):
    texts = {}
    for path, anchor, new, mode, check in EDITS:
        f = rg / path
        s = texts.get(path) or f.read_text(newline="")   # keep CRLF files CRLF
        if "\r\n" in s:
            anchor, new = anchor.replace("\n", "\r\n"), new.replace("\n", "\r\n")
        if check in s:
            print(f"  skip  {path}: already has {check!r}")
            texts[path] = s
            continue
        n = s.count(anchor)
        if n != 1:
            sys.exit(f"anchor found {n} times in {path} (need 1): {anchor!r}")
        if mode == "after":
            s = s.replace(anchor, anchor + new)
        elif mode == "before":
            s = s.replace(anchor, new + anchor)
        else:
            s = s.replace(anchor, new)
        texts[path] = s
        print(f"  edit  {path}: {check!r}")
    for path, s in texts.items():
        (rg / path).write_text(s, newline="")


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    rg = Path(sys.argv[1]).resolve()
    if not (rg / "parse_roms.py").exists():
        sys.exit(f"{rg} does not look like game-and-watch-retro-go")
    copy_sources(rg)
    apply(rg)
    print("done: build with make as usual; Kalamees gets its own tab")


if __name__ == "__main__":
    main()
