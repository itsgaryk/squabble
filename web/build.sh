#!/usr/bin/env bash
# Builds the whole web version, ready for a web server:
#
#   web/build.sh <output-dir>
#
# It holds no game data: players choose their own copy of Quarrel on the page. Vercel runs this for every
# change to main (web/vercel.json). Needs git, curl, python3, cmake and make; it fetches Emscripten itself when
# emcc is not on the PATH.
set -euo pipefail

EMSCRIPTEN=7.0.5

here=$(cd "$(dirname "$0")" && pwd)
out=$(mkdir -p "$1" && cd "$1" && pwd)
work=${SQUABBLE_WEB_WORK:-$(mktemp -d)}

# Vercel's machines come without some of these.
if ! command -v cmake >/dev/null || ! command -v ninja >/dev/null; then
  if command -v dnf >/dev/null; then dnf install -y -q cmake ninja-build make diffutils xz; fi
fi
if ! command -v emcc >/dev/null; then
  git clone -q --depth 1 https://github.com/emscripten-core/emsdk.git "$work/emsdk"
  "$work/emsdk/emsdk" install "$EMSCRIPTEN"
  "$work/emsdk/emsdk" activate "$EMSCRIPTEN"
  # shellcheck disable=SC1091
  source "$work/emsdk/emsdk_env.sh"
fi

emcmake cmake -S "$here/.." -B "$work/build" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$work/build" --parallel
"$here/sound/build.sh" "$work/sound"
cp "$work"/build/web/site/* "$work"/sound/* "$out/"
ls -l "$out"
