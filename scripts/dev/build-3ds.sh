#!/bin/sh
# Build Nintendo 3DS homebrew and its FBI-installable CIA with the pinned SDK.
# Usage: bash scripts/dev/build-3ds.sh
# Output: out/lba2cc-3ds.cia and out/build/3ds-sfx/SOURCES/lba2cc.3dsx
set -eu

if [ "$#" -ne 0 ]; then
    if [ "$#" -eq 1 ] && { [ "$1" = "--help" ] || [ "$1" = "-h" ]; }; then
        sed -n '2,4s/^# //p' "$0"
        exit 0
    fi
    echo "Usage: bash scripts/dev/build-3ds.sh" >&2
    exit 2
fi

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
REPO_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/../.." && pwd)
IMAGE="$(tr -d '[:space:]' < "$REPO_DIR/docker/3ds-image.txt")"
if ! printf '%s\n' "$IMAGE" | grep -Eq '^devkitpro/devkitarm@sha256:[0-9a-f]{64}$'; then
    echo "Invalid image pin in docker/3ds-image.txt" >&2
    exit 1
fi

if [ -z "${DOCKER_HOST:-}" ] && [ -S /mnt/wsl/rancher-desktop/run/docker.sock ]; then
    DOCKER_HOST=unix:///mnt/wsl/rancher-desktop/run/docker.sock
    export DOCKER_HOST
fi
if ! command -v docker >/dev/null 2>&1 || ! docker info >/dev/null 2>&1; then
    echo "Docker is required and its daemon must be running." >&2
    exit 1
fi

SOURCE_DATE_EPOCH="$(git -c safe.directory="$REPO_DIR" -C "$REPO_DIR" show -s --format=%ct HEAD)"
mkdir -p "$REPO_DIR/build_logs" "$REPO_DIR/out"
LOG="$REPO_DIR/build_logs/3ds-build-$(date +%Y%m%d_%H%M%S).log"
echo "3DS SDK: $IMAGE"
echo "Build log: $LOG"

docker run --rm \
    --user "$(id -u):$(id -g)" \
    --env LBA2_3DS_EPHEMERAL_SDK=1 \
    --env GITHUB_RUN_NUMBER \
    --env SOURCE_DATE_EPOCH="$SOURCE_DATE_EPOCH" \
    --env TZ=UTC --env LC_ALL=C \
    --env GIT_CONFIG_COUNT=2 \
    --env GIT_CONFIG_KEY_0=core.trustctime --env GIT_CONFIG_VALUE_0=false \
    --env GIT_CONFIG_KEY_1=core.checkstat --env GIT_CONFIG_VALUE_1=minimal \
    --env HOME=/src/out/3ds-home \
    --volume "$REPO_DIR:/src" --workdir /src \
    "$IMAGE" sh /src/scripts/dev/build-3ds-container.sh 3ds off >"$LOG" 2>&1 || {
        cat "$LOG"
        exit 1
    }
cat "$LOG"

test -s "$REPO_DIR/out/lba2cc-3ds.cia"
test -s "$REPO_DIR/out/build/3ds-sfx/SOURCES/lba2cc.3dsx"
echo "FBI package: $REPO_DIR/out/lba2cc-3ds.cia"
echo "Homebrew Launcher package: $REPO_DIR/out/build/3ds-sfx/SOURCES/lba2cc.3dsx"