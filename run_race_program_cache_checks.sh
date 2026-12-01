#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
angle=${1:?usage: bash run_race_program_cache_checks.sh C:/path/to/ANGLE}
export PATH="$(cygpath -u "$angle"):$PATH"
mkdir -p _build/program-cache
export TMPDIR="$(pwd -W)/_build/program-cache" TEMP="$(pwd -W)/_build/program-cache" TMP="$(pwd -W)/_build/program-cache"
"${PYTHON:-python}" tools/embed_race_gpu_shaders.py _build/program-cache
gcc -std=c11 -Wall -Wextra -Werror -O2 -pipe -Ireplay -Isrc/platform/switch -I_build/program-cache \
    -I"${DEVKITPRO:-C:/devkitPro}/portlibs/switch/include" \
    tests/test_race_program_cache.c src/platform/switch/race_gpu_store.c replay/replay.c \
    "$angle/libEGL.dll" "$angle/libGLESv2.dll" -o _build/program-cache/cache.exe
for backend in 0x320D 0x3450; do
    echo "Program cache ANGLE backend=$backend"
    DRACER_ANGLE_BACKEND=$backend ./_build/program-cache/cache.exe
done
