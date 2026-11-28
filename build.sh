#!/usr/bin/env bash
# Compila o proxy dinput.dll (i686, MinGW-w64) -> build/dinput.dll
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
# testes das contas puras (gcc do Linux) antes da DLL
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_hud_math tests/test_hud_math.c src/hud_math.c -lm
build/test_hud_math
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_pad_cursor tests/test_pad_cursor.c src/pad_cursor.c
build/test_pad_cursor
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_pad_icons tests/test_pad_icons.c src/pad_icons.c
build/test_pad_icons
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_glyph_adv tests/test_glyph_adv.c src/glyph_adv.c
build/test_glyph_adv
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_menu_center tests/test_menu_center.c src/menu_center.c
build/test_menu_center
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_glrec tests/test_glrec.c src/glrec.c
build/test_glrec
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_pacer tests/test_pacer.c src/pacer.c
build/test_pacer
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_interp tests/test_interp.c src/interp.c -lm
build/test_interp
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_coloradj tests/test_coloradj.c src/coloradj.c -lm
build/test_coloradj
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_toon tests/test_toon.c src/toon.c src/interp.c -lm
build/test_toon
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_menu16 tests/test_menu16.c src/menu16.c -lm
build/test_menu16
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_vastate tests/test_vastate.c src/vastate.c
build/test_vastate
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_load16 tests/test_load16.c src/load16.c src/menu16.c -lm
build/test_load16
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_som16 tests/test_som16.c src/som16.c src/menu16.c -lm
build/test_som16
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_vid16 tests/test_vid16.c src/vid16.c src/menu16.c -lm
build/test_vid16
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_logkeep tests/test_logkeep.c src/logkeep.c
build/test_logkeep
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_ctl16 tests/test_ctl16.c src/ctl16.c src/load16.c src/menu16.c -lm
build/test_ctl16
gcc -std=c11 -O1 -g -Wall -Wextra -Wredundant-decls -fsanitize=address,undefined -fno-omit-frame-pointer -o build/test_gamelog tests/test_gamelog.c src/gamelog.c
build/test_gamelog
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_fx tests/test_fx.c src/fx.c -lm
build/test_fx
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_cena tests/test_cena.c src/cena.c
build/test_cena
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_diag tests/test_diag.c src/diag.c
build/test_diag
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_nodepool tests/test_nodepool.c src/nodepool.c src/diag.c
build/test_nodepool
gcc -std=c11 -O2 -Wall -Wextra -Wredundant-decls -o build/test_matfix tests/test_matfix.c src/matfix.c -lm
build/test_matfix
i686-w64-mingw32-gcc -std=c11 -O2 -msse2 -mfpmath=sse -Wall -Wextra -Wredundant-decls -Wno-unused-parameter -Wno-cast-function-type -Wno-misleading-indentation \
    -shared -static-libgcc -Wl,--enable-stdcall-fixup \
    -o build/dinput.dll src/bbfix.c src/hud_math.c src/pad_cursor.c src/pad_icons.c src/glyph_adv.c src/menu_center.c src/glrec.c src/pacer.c src/interp.c src/coloradj.c src/toon.c src/menu16.c src/fx.c src/vastate.c src/load16.c src/som16.c src/vid16.c src/ctl16.c src/gamelog.c src/logkeep.c src/cena.c src/diag.c src/nodepool.c src/matfix.c src/dinput.def -lopengl32 -lgdi32 -luser32 -ladvapi32
i686-w64-mingw32-strip build/dinput.dll
cp dist/bblit2fix.ini build/
ls -la build/
