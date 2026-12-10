#!/bin/sh
set -eu

if [ "${LBA2_3DS_EPHEMERAL_SDK:-}" != 1 ]; then
    printf '%s\n' 'Run this script in the disposable container described in README.md.' >&2
    exit 1
fi

sound=${1:-3ds}
case "$sound" in
    3ds) build=/src/out/build/3ds-sfx ;;
    null) build=/src/out/build/3ds-silent ;;
    *) printf '%s\n' 'Sound backend must be 3ds or null.' >&2; exit 1 ;;
esac

mode=${2:-off}
speedup=OFF
diagnostics=OFF
case "$mode" in
    off) ;;
    standard) build=/src/out/build/3ds-perf-standard; diagnostics=ON ;;
    fast) build=/src/out/build/3ds-perf-fast; speedup=ON; diagnostics=ON ;;
    *) printf '%s\n' 'CPU mode must be off, standard or fast.' >&2; exit 1 ;;
esac

export DEVKITPRO=/opt/devkitpro
export DEVKITARM=$DEVKITPRO/devkitARM
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
git clone --quiet --depth 1 --branch v2.7.0 https://github.com/devkitPro/libctru.git "$work/libctru"
test "$(git -C "$work/libctru" rev-parse HEAD)" = 36fe1ada5b7ebe53ba4decda36d764a55f8fefb6
source_file=$work/libctru/libctru/source/services/gspgpu.c
grep -q '^#define GSP_EVENT_STACK_SIZE 0x1000$' "$source_file"
sed -i 's/^#define GSP_EVENT_STACK_SIZE 0x1000$/#define GSP_EVENT_STACK_SIZE 0x4000/' "$source_file"
sed -i 's/-Wall -Werror/-Wall -Werror -Wno-error=unused-but-set-variable/' "$work/libctru/libctru/Makefile"
make -C "$work/libctru/libctru" lib/libctru.a
cp "$work/libctru/libctru/lib/libctru.a" "$DEVKITPRO/libctru/lib/libctru.a"

cmake -S /src -B "$build" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/3DS.cmake" \
    -DPLATFORM_BACKEND=3ds -DSOUND_BACKEND="$sound" -DMVIDEO_BACKEND=null \
    -DENABLE_ASM=OFF -DLBA2_NATIVE_ARCH=OFF -DLBA2_BUILD_TESTS=OFF \
    -DLBA2_BUILD_ASM_EQUIV_TESTS=OFF -DGPURENDERER=OFF \
    -DLBA2_3DS_SPEEDUP="$speedup" -DLBA2_3DS_PERF_DIAGNOSTICS="$diagnostics"
cmake --build "$build" --parallel 2
printf 'Package: %s/SOURCES/lba2cc.3dsx\n' "$build"