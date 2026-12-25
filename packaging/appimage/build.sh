#!/bin/sh
# Build one AppImage with OpenGothic (Gothic2Notr) and the mod starter:
#
#   build.sh [--engine <Gothic2Notr>] [--output <folder>] [--build-dir <folder>]
#
# Without --engine the engine is built too. Needs the packages of packages.txt, or on another system cmake, a C++20
# compiler, glslang, Qt 6, curl and ldd. Vulkan headers newer than those of the system are taken from $CPATH.
# appimagetool and its runtime come from $APPIMAGE_TOOLS (folder made by fetch-tools.sh), else they are downloaded.
# $OG_VERSION names the build, default is the git commit.
#
# The libraries come from this system, so the result needs a glibc at least as new (printed at the end). Use
# in-container.sh to build for older systems. No files of a game or a mod belong in the package.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
src=$(cd "$here/../.." && pwd)
engine=
output=$PWD
build=
while [ $# -gt 0 ]; do
  case $1 in
    --engine)    engine=$(realpath "$2"); shift 2 ;;
    --output)    mkdir -p "$2"; output=$(realpath "$2"); shift 2 ;;
    --build-dir) mkdir -p "$2"; build=$(realpath "$2"); shift 2 ;;
    *) sed -n '2,/^set/s/^# \{0,1\}//p' "$0"; exit 1 ;;
  esac
done
[ -z "$engine" ] || [ -x "$engine" ] || { echo "not a program: $engine" >&2; exit 1; }

version=${OG_VERSION:-}
if [ -z "$version" ]; then
  version=$(git -C "$src" rev-parse --short=8 HEAD)
  git -C "$src" diff --quiet HEAD || version=$version-dirty
fi
arch=$(uname -m)
qmake=${QMAKE:-$(command -v qmake6)}
plugins=$("$qmake" -query QT_INSTALL_PLUGINS)
texts=$("$qmake" -query QT_INSTALL_TRANSLATIONS)
prefix=$("$qmake" -query QT_INSTALL_PREFIX)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
[ -n "$build" ] || build=$work/build
app=$work/AppDir
tools=${APPIMAGE_TOOLS:-}
[ -n "$tools" ] || { tools=$work/tools; "$here/fetch-tools.sh" "$tools"; }

# engine; it takes all its libraries from the system, so a copy of it ("freeze") runs outside of the package too
if [ -z "$engine" ]; then
  cmake -S "$src" -B "$build/engine" -DCMAKE_BUILD_TYPE=RelWithDebInfo
  cmake --build "$build/engine" --target Gothic2Notr --parallel "$(nproc)"
  engine=$build/engine/opengothic/Gothic2Notr
fi

# starter and its tests; DT_RPATH and not DT_RUNPATH: it also counts for the libraries of the libraries
cmake -S "$src/tools/modstarter" -B "$build/starter" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$prefix" \
  -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_INSTALL_RPATH='$ORIGIN/../lib' -DCMAKE_EXE_LINKER_FLAGS=-Wl,--disable-new-dtags
cmake --build "$build/starter" --parallel "$(nproc)"
QT_QPA_PLATFORM=offscreen ctest --test-dir "$build/starter" --output-on-failure
DESTDIR=$app cmake --install "$build/starter" --strip

install -Dm755 "$engine" "$app/usr/bin/Gothic2Notr"
strip "$app/usr/bin/Gothic2Notr"
echo "fork $version" > "$app/usr/bin/VERSION"

# What a window without OpenGL needs, on X11 and Wayland
for i in platforms/libqxcb.so platforms/libqwayland.so platforms/libqwayland-generic.so platforms/libqoffscreen.so \
         wayland-shell-integration/libxdg-shell.so wayland-decoration-client/libbradient.so \
         platformthemes/libqxdgdesktopportal.so platforminputcontexts/libcomposeplatforminputcontextplugin.so \
         platforminputcontexts/libibusplatforminputcontextplugin.so \
         imageformats/libqico.so imageformats/libqsvg.so iconengines/libqsvgicon.so; do
  [ ! -e "$plugins/$i" ] || install -Dm755 "$plugins/$i" "$app/usr/lib/qt6/plugins/$i"
done
install -Dm644 "$texts/qtbase_de.qm" "$app/usr/share/qt6/translations/qtbase_de.qm"
printf '[Paths]\nPrefix = ..\nPlugins = lib/qt6/plugins\nTranslations = share/qt6/translations\n' > "$app/usr/bin/qt.conf"

# Belongs to the system: the C and C++ runtime, the Vulkan loader and drivers, display server, fonts
system='^(ld-linux.*|libc|libm|libdl|librt|libpthread|libresolv|libstdc\+\+|libgcc_s|libGL|libEGL|libGLX|libGLdispatch|libOpenGL|libgbm|libdrm|libvulkan|libX11|libX11-xcb|libXcursor|libxcb|libXau|libXdmcp|libwayland-client|libfontconfig|libfreetype|libharfbuzz|libexpat|libz|libSM|libICE|libuuid|libgpg-error)\.so'
find "$app/usr/bin/opengothic-modstarter" "$app/usr/bin/Gothic2Notr" "$app/usr/lib/qt6/plugins" -type f \
  | while read -r file; do ldd "$file"; done > "$work/ldd"
if grep 'not found' "$work/ldd"; then echo "missing libraries" >&2; exit 1; fi
awk '$2=="=>" && $3 ~ /^\// {print $3}' "$work/ldd" | sort -u | while read -r lib; do
  name=$(basename "$lib")
  echo "$name" | grep -Eq "$system" || case $lib in "$app"/*) ;; *) install -Dm755 "$lib" "$app/usr/lib/$name"; echo "$lib" >> "$work/bundled" ;; esac
done
find "$app/usr/lib" -name '*.so*' -type f -exec strip --strip-unneeded {} + 2>/dev/null || true

"$here/licenses.sh" "$app/usr/share/licenses" "$work/bundled" "$version"

install -m755 "$here/AppRun" "$app/AppRun"
sed -i 's/^Name=.*/Name=OpenGothic Modstarter (Fork)/' "$app/usr/share/applications/opengothic-modstarter.desktop"
cp "$app/usr/share/applications/opengothic-modstarter.desktop" "$app/"
cp "$app/usr/share/icons/hicolor/256x256/apps/opengothic-modstarter.png" "$app/"
ln -s opengothic-modstarter.png "$app/.DirIcon"

image=$output/OpenGothic-huebler-fork-$version-$arch.AppImage
ARCH=$arch "$tools/appimagetool" --appimage-extract-and-run --no-appstream --runtime-file "$tools/runtime" "$app" "$image"

echo "built $image"
find "$app/usr" -type f \( -name '*.so*' -o -path '*/bin/*' \) -exec objdump -T {} + 2>/dev/null \
  | grep -oE '(GLIBC|GLIBCXX)_[0-9.]+' | sort -uV | awk -F_ '{v[$1]=$0} END {for(i in v) print "needs " v[i]}'
