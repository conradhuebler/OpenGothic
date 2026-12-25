#!/bin/sh
# Run build.sh inside an Ubuntu 24.04 userland, so that the package also runs on systems older than the build host.
# No root and no docker or podman: a user namespace and the official Ubuntu base archive are enough.
#
#   in-container.sh [--cache <folder>] [--vulkan-headers <include folder>] [-- arguments of build.sh]
#
# The userland is kept in the cache folder (default ~/.cache/opengothic-appimage, about 2 GB) and reused. Its files
# belong to subordinate user ids; to delete it: unshare --map-auto --map-root-user rm -rf <folder>
# Needs unshare from util-linux >= 2.38, newuidmap and an entry in /etc/subuid. The package is written to
# <cache>/out.
set -eu

src=$(cd "$(dirname "$0")/../.." && pwd)
cache=${XDG_CACHE_HOME:-$HOME/.cache}/opengothic-appimage
headers=
base=ubuntu-base-24.04.5-base-amd64.tar.gz
url=https://cdimage.ubuntu.com/ubuntu-base/releases/24.04/release
while [ $# -gt 0 ]; do
  case $1 in
    --cache)          cache=$(realpath -m "$2"); shift 2 ;;
    --vulkan-headers) headers=$(realpath "$2"); shift 2 ;;
    --)               shift; break ;;
    *) sed -n '2,/^set/s/^# \{0,1\}//p' "$0"; exit 1 ;;
  esac
done

root=$cache/rootfs
mkdir -p "$cache/out" "$cache/build"
if [ ! -e "$cache/rootfs.ready" ]; then
  [ ! -e "$root" ] || { echo "half made userland, delete it first: $root" >&2; exit 1; }
  dl=$(mktemp -d "$cache/download.XXXXXX")
  curl -fL -o "$dl/$base" "$url/$base"
  curl -fL -o "$dl/SHA256SUMS" "$url/SHA256SUMS"
  (cd "$dl" && grep "[ *]$base\$" SHA256SUMS | sha256sum -c -)
  mkdir "$root"
  unshare --map-auto --map-root-user tar -xpzf "$dl/$base" -C "$root"
  rm -r "$dl"
fi

# $1: the userland, the rest: a command to run in it
enter() {
  unshare --map-auto --map-root-user --mount --pid --fork --kill-child sh -euc '
    root=$1; src=$2; cache=$3; headers=$4; shift 4
    mount --rbind /dev "$root/dev"
    mount -t proc proc "$root/proc"
    mount -t tmpfs tmpfs "$root/tmp"
    mkdir -p "$root/src" "$root/work" "$root/vulkan-headers"
    mount --rbind "$src" "$root/src"
    mount -o remount,bind,ro "$root/src"
    mount --rbind "$cache" "$root/work"
    [ -z "$headers" ] || mount --rbind "$headers" "$root/vulkan-headers"
    cat /etc/resolv.conf > "$root/etc/resolv.conf"
    exec chroot "$root" /usr/bin/env -i HOME=/root LANG=C.UTF-8 PATH=/usr/sbin:/usr/bin:/sbin:/bin "$@"
    ' sh "$root" "$src" "$cache" "$headers" "$@"
  }

if [ ! -e "$cache/rootfs.ready" ]; then
  enter sh -euc '
    export DEBIAN_FRONTEND=noninteractive
    apt-get update
    apt-get install -y --no-install-recommends $(sed "s/#.*//" /src/packaging/appimage/packages.txt)
    '
  touch "$cache/rootfs.ready"
fi

extra=
[ -z "$headers" ] || extra=CPATH=/vulkan-headers
version=${OG_VERSION:-}
if [ -z "$version" ]; then
  version=$(git -C "$src" rev-parse --short=8 HEAD)
  git -C "$src" diff --quiet HEAD || version=$version-dirty
fi
# the userland sees only the sources, read-only, and the cache folder
enter env $extra "OG_VERSION=$version" /src/packaging/appimage/build.sh --build-dir /work/build --output /work/out "$@"
echo "package: $cache/out"
