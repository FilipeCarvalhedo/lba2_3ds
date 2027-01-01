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

sdk_root=/opt/devkitpro
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export DEVKITPRO=$work/devkitpro
mkdir -p "$DEVKITPRO/libctru/lib"
for sdk_item in "$sdk_root"/*; do
    name=${sdk_item##*/}
    [ "$name" = libctru ] && continue
    ln -s "$sdk_item" "$DEVKITPRO/$name"
done
ln -s "$sdk_root/libctru/include" "$DEVKITPRO/libctru/include"
ln -s "$sdk_root/libctru/default_icon.png" "$DEVKITPRO/libctru/default_icon.png"
export DEVKITARM=$DEVKITPRO/devkitARM
makerom_zip=$work/makerom.zip
makerom_dir=$work/makerom
makerom_url=https://github.com/3DSGuy/Project_CTR/releases/download/makerom-v0.18.3/makerom-v0.18.3-ubuntu_x86_64.zip
makerom_sha256=6f36f77946742d2b8286a92d887e845e06d430998ed4a9c4856d8ea2d4eebd6f
wget --quiet --output-document="$makerom_zip" "$makerom_url"
printf '%s  %s\n' "$makerom_sha256" "$makerom_zip" | sha256sum --check --status
mkdir -p "$makerom_dir"
unzip -q "$makerom_zip" -d "$makerom_dir"
makerom=$makerom_dir/makerom
chmod +x "$makerom"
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
version=$(tr -d '[:space:]' < /src/VERSION)
semver=${version%%-*}
IFS=. read -r major minor patch extra <<EOF
$semver
EOF
case "$major$minor$patch" in
    *[!0-9]*|'') printf 'Invalid VERSION for CIA: %s\n' "$version" >&2; exit 1 ;;
esac
if [ -n "${extra:-}" ] || [ "$minor" -gt 99 ] || [ "$patch" -gt 99 ]; then
    printf 'VERSION cannot be represented by the CIA title version: %s\n' "$version" >&2
    exit 1
fi
base_version=$((major * 10000 + minor * 100 + patch))
if [ -n "${GITHUB_RUN_NUMBER:-}" ]; then
    case "$GITHUB_RUN_NUMBER" in *[!0-9]*|'') printf 'Invalid GITHUB_RUN_NUMBER: %s\n' "$GITHUB_RUN_NUMBER" >&2; exit 1 ;; esac
    cia_version=$((base_version + GITHUB_RUN_NUMBER))
else
    cia_version=$base_version
fi
if [ "$cia_version" -gt 65535 ]; then
    printf 'VERSION exceeds the CIA title-version field: %s\n' "$version" >&2
    exit 1
fi
mkdir -p /src/out
"$makerom" -f cia -o /src/out/lba2cc-3ds.cia \
    -rsf /src/packaging/3ds/lba2cc.rsf -target t \
    -elf "$build/SOURCES/lba2cc.elf" -icon "$build/SOURCES/lba2cc.smdh" \
    -desc app:4 -ver "$cia_version"
test -s /src/out/lba2cc-3ds.cia
printf 'CIA: /src/out/lba2cc-3ds.cia (VERSION %s, title version %s)\n' \
    "$version" "$cia_version"
printf 'Package: %s/SOURCES/lba2cc.3dsx\n' "$build"