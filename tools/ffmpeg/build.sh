#!/usr/bin/env bash
# Builds the small ffmpeg.exe that ships beside the Windows launcher.
#
#   tools/ffmpeg/build.sh <output-dir>
#
# The importer runs it as a separate program to turn the game's XMA sound into
# Ogg Vorbis. Only what that needs is switched on, and none of FFmpeg's GPL
# parts, so the program is under the LGPL 2.1 (libogg and libvorbis: BSD).
# Runs on Linux with mingw-w64, cmake, make, nasm, pkg-config and curl.
set -euo pipefail

out=$(mkdir -p "$1" && cd "$1" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
host=x86_64-w64-mingw32

FFMPEG=n7.1.1
OGG=v1.3.5
VORBIS=v1.3.7

fetch() {  # repository tag sha256 folder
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
  cmake -S "$work/$lib" -B "$work/$lib/build" -DCMAKE_SYSTEM_NAME=Windows \
    -DCMAKE_C_COMPILER=$host-gcc -DCMAKE_CXX_COMPILER=$host-g++ -DCMAKE_RC_COMPILER=$host-windres -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DINSTALL_DOCS=OFF -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
    -DCMAKE_INSTALL_PREFIX="$prefix" -DCMAKE_PREFIX_PATH="$prefix" -DCMAKE_FIND_ROOT_PATH="$prefix" >/dev/null
  cmake --build "$work/$lib/build" --parallel --target install >/dev/null
done

cd "$work/ffmpeg"
options=(
  --disable-everything --disable-autodetect --disable-doc --disable-debug --disable-network
  --disable-avdevice --disable-swscale --disable-postproc --disable-ffplay --disable-ffprobe
  --enable-small --enable-libvorbis --enable-protocol=file
  --enable-demuxer=wav --enable-decoder=xma1,xma2,adpcm_ms,pcm_s16le
  --enable-muxer=ogg,wav --enable-encoder=libvorbis,pcm_s16le
  --enable-filter=apad,atrim,aresample,aformat,anull
)
PKG_CONFIG_LIBDIR="$prefix/lib/pkgconfig" ./configure --arch=x86_64 --target-os=mingw32 \
  --cross-prefix=$host- --pkg-config=pkg-config --pkg-config-flags=--static \
  --extra-cflags="-I$prefix/include" --extra-ldflags="-L$prefix/lib -static" \
  "${options[@]}" >"$work/configure.log" || { tail -30 "$work/configure.log" ffbuild/config.log; exit 1; }
grep -q '^License: LGPL version 2.1 or later' "$work/configure.log"
make -j"$(nproc)" ffmpeg.exe >/dev/null 2>"$work/make.log" || { tail -30 "$work/make.log"; exit 1; }
$host-strip ffmpeg.exe

cp ffmpeg.exe "$out/ffmpeg.exe"
cp COPYING.LGPLv2.1 "$out/ffmpeg-LICENSE.txt"
{
  echo "ffmpeg.exe is FFmpeg $FFMPEG (https://ffmpeg.org), unmodified, under the GNU LGPL 2.1"
  echo "(ffmpeg-LICENSE.txt). Squabble's importer runs it as a separate program to convert sound."
  echo "You may replace it with any other ffmpeg.exe that has the xma2 decoder and libvorbis."
  echo
  echo "Source code: https://github.com/FFmpeg/FFmpeg/tree/$FFMPEG"
  echo "             https://github.com/xiph/ogg/tree/$OGG"
  echo "             https://github.com/xiph/vorbis/tree/$VORBIS"
  echo "Built by:    https://github.com/itsgaryk/squabble/blob/main/tools/ffmpeg/build.sh"
  echo "Options:     ${options[*]}"
  echo
  echo "==== libogg ===="
  cat "$work/ogg/COPYING"
  echo
  echo "==== libvorbis ===="
  cat "$work/vorbis/COPYING"
} | sed 's/$/\r/' >"$out/ffmpeg-README.txt"
ls -l "$out"
