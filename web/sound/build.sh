#!/usr/bin/env bash
# Builds the web version's sound converter, sound.js and sound.wasm.
#
#   web/sound/build.sh <output-dir>
#
# FFmpeg's XMA decoder with libvorbis, and nothing else of FFmpeg: none of its GPL parts, so it is
# under the LGPL 2.1 (libogg and libvorbis: BSD). It stays a program of its own beside the game.
# Needs Emscripten (emcc on the PATH), cmake, make and curl.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
out=$(mkdir -p "$1" && cd "$1" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

FFMPEG=n7.1.1
OGG=v1.3.5
VORBIS=v1.3.7

fetch() {  # repository tag sha256 folder; the same as in tools/ffmpeg/build.sh
  curl -sSfL --retry 4 "https://codeload.github.com/$1/tar.gz/refs/tags/$2" -o "$work/$4.tgz"
  echo "$3  $work/$4.tgz" | sha256sum -c --quiet
  mkdir "$work/$4"
  tar -xzf "$work/$4.tgz" -C "$work/$4" --strip-components=1
}
fetch FFmpeg/FFmpeg "$FFMPEG" f117507dc501f2a6c11f9241d8d0c3213846cfad91764361af37befd6b6c523d ffmpeg
fetch xiph/ogg "$OGG" f6f1b04cfa4e98b70ffe775d5e302d9c6b98541f05159af6de2d6617817ed7d6 ogg
fetch xiph/vorbis "$VORBIS" 270c76933d0934e42c5ee0a54a36280e2d87af1de3cc3e584806357e237afd13 vorbis

prefix=$work/prefix
for lib in ogg vorbis; do
  emcmake cmake -S "$work/$lib" -B "$work/$lib/build" -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DINSTALL_DOCS=OFF -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
    -DCMAKE_INSTALL_PREFIX="$prefix" -DCMAKE_PREFIX_PATH="$prefix" -DCMAKE_FIND_ROOT_PATH="$prefix" >"$work/$lib.log" \
    || { tail -30 "$work/$lib.log"; exit 1; }
  cmake --build "$work/$lib/build" --parallel "$(nproc)" --target install >"$work/$lib.log" 2>&1 \
    || { tail -30 "$work/$lib.log"; exit 1; }
done

cd "$work/ffmpeg"
options=(
  --disable-everything --disable-autodetect --disable-doc --disable-debug --disable-network
  --disable-programs --disable-avdevice --disable-avfilter --disable-swscale --disable-swresample --disable-postproc
  --disable-asm --disable-pthreads --enable-protocol=file
  --enable-demuxer=wav --enable-decoder=xma1,xma2,adpcm_ms,pcm_s16le
)
./configure --enable-cross-compile --target-os=none --arch=wasm32 --cc=emcc --cxx=em++ --ar=emar --ranlib=emranlib \
  --nm=emnm --extra-cflags=-O3 "${options[@]}" >"$work/configure.log" \
  || { tail -30 "$work/configure.log" ffbuild/config.log; exit 1; }
grep -q '^License: LGPL version 2.1 or later' "$work/configure.log"
make -j"$(nproc)" >/dev/null 2>"$work/make.log" || { tail -30 "$work/make.log"; exit 1; }

emcc -O3 -Wall "$here/xma2ogg.c" -I. -I"$prefix/include" -o "$out/sound.js" \
  -Llibavformat -Llibavcodec -Llibavutil -L"$prefix/lib" -lavformat -lavcodec -lavutil -lvorbisenc -lvorbis -logg \
  -sENVIRONMENT=worker,node -sMODULARIZE -sEXPORT_NAME=SoundModule -sALLOW_MEMORY_GROWTH -sINVOKE_RUN=0 --no-entry \
  -sEXPORTED_RUNTIME_METHODS=ccall,FS -sSTACK_SIZE=1MB

{
  echo "sound.wasm turns the game's sound into Ogg Vorbis. It holds parts of FFmpeg $FFMPEG (https://ffmpeg.org),"
  echo "unmodified, under the GNU LGPL 2.1 (below), and libogg and libvorbis. It is separate from the game: you may"
  echo "build another one from the sources and use it instead."
  echo
  echo "Source code: https://github.com/FFmpeg/FFmpeg/tree/$FFMPEG"
  echo "             https://github.com/xiph/ogg/tree/$OGG"
  echo "             https://github.com/xiph/vorbis/tree/$VORBIS"
  echo "             https://github.com/itsgaryk/squabble/tree/main/web/sound (with the build script)"
  echo "Options:     ${options[*]}"
  for part in "libogg:$work/ogg/COPYING" "libvorbis:$work/vorbis/COPYING" "FFmpeg:COPYING.LGPLv2.1"; do
    echo
    echo "==== ${part%%:*} ===="
    cat "${part#*:}"
  done
} >"$out/sound-LICENSES.txt"
ls -l "$out"
