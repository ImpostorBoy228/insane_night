#!/usr/bin/env sh
set -eu

if ! command -v apt-get >/dev/null 2>&1; then
    echo "error: only apt-based distributions are supported by this script" >&2
    exit 1
fi

if [ "$(id -u)" -eq 0 ]; then
    SUDO=
else
    SUDO=${SUDO:-sudo}
fi

$SUDO apt-get update
$SUDO apt-get install -y --no-install-recommends \
    build-essential cmake ninja-build pkg-config \
    curl unzip \
    libx11-dev libxext-dev libxrandr-dev libxrender-dev libxinerama-dev \
    libxcursor-dev libxi-dev libxfixes-dev libxss-dev libxtst-dev \
    libxcb1-dev libxkbcommon-dev \
    libwayland-dev \
    libegl-dev libgl1-mesa-dev

if ! $SUDO apt-get install -y --no-install-recommends libfreetype-dev >/dev/null 2>&1; then
    $SUDO apt-get install -y --no-install-recommends libfreetype6-dev
fi
