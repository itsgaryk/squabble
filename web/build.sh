#!/usr/bin/env bash
# Builds the whole web version, ready for a web server:
#
#   web/build.sh <output-dir>
#
# It holds no game data: players choose their own copy of Quarrel on the page. Vercel runs this for every
# change to main (web/vercel.json). Needs git, curl, python3 and make; it fetches CMake when there is none
# or it is too old (Linux on x86-64 only), and Emscripten when emcc is not on the PATH.
set -euo pipefail

EMSCRIPTEN=7.0.5
CMAKE=3.31.6
CMAKE_SHA256=5a1133ff103c71eb5120e2cc3de922733e7d8a26a98ae716397e8676adb367bf
CMAKE_NEEDED=3.24

here=$(cd "$(dirname "$0")" && pwd)
out=$(mkdir -p "$1" && cd "$1" && pwd)
work=${SQUABBLE_WEB_WORK:-$(mktemp -d)}

# Vercel's machines come without some of these.
if ! command -v ninja >/dev/null && command -v dnf >/dev/null; then
  dnf install -y -q ninja-build make diffutils xz
fi
have=$(cmake --version 2>/dev/null | sed -n '1s/[^0-9]*//p' || true)
if [ "$(printf '%s\n' "$CMAKE_NEEDED" "${have:-0}" | sort -V | head -n 1)" != "$CMAKE_NEEDED" ]; then
  name=cmake-$CMAKE-linux-x86_64
  curl -fsSL -o "$work/cmake.tar.gz" "https://github.com/Kitware/CMake/releases/download/v$CMAKE/$name.tar.gz"
  echo "$CMAKE_SHA256  $work/cmake.tar.gz" | sha256sum -c -
  tar -xzf "$work/cmake.tar.gz" -C "$work"
  export PATH="$work/$name/bin:$PATH"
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
