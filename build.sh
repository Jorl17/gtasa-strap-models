#!/bin/sh
# Builds AppRecipes.StrapModels.asi and its test. The compilers of llvm-mingw must be in PATH.
set -e
cd "$(dirname "$0")"
i686-w64-mingw32-clang -O2 -Wall -Wextra -Werror -shared -static -s -o AppRecipes.StrapModels.asi strap_models.c
i686-w64-mingw32-clang -O1 -Wall -Wextra -static -Wl,--image-base,0x400000 -Wl,--disable-dynamicbase -o test_strap_models.exe test_strap_models.c
