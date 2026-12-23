#!/bin/sh
# Bundle the mod starter as an AppImage:
#
#   build-appimage.sh [--engine <Gothic2Notr>] [--output <folder>]
#
# With --engine the OpenGothic binary goes along and is used until another one is chosen in the window.
# Needs cmake, Qt 6, ldd and appimagetool (from the PATH or in $APPIMAGETOOL), no linuxdeploy and no network.
#
# The libraries come from this machine, so the result needs a glibc at least as new (printed at the end). For a
# package that runs on older systems, run this script in a container of the oldest one, with Qt from the Qt installer
# (QMAKE=/path/to/6.x/gcc_64/bin/qmake).
# No files of a game or a mod belong in the package.
set -eu

here=$(cd "$(dirname "$0")/.." && pwd)
engine=
output=$PWD
while [ $# -gt 0 ]; do
  case $1 in
    --engine) engine=$(realpath "$2"); shift 2 ;;
    --output) mkdir -p "$2"; output=$(realpath "$2"); shift 2 ;;
    *) sed -n '2,/^set/s/^# \{0,1\}//p' "$0"; exit 1 ;;
  esac
done
[ -z "$engine" ] || [ -x "$engine" ] || { echo "not a program: $engine" >&2; exit 1; }

qmake=${QMAKE:-$(command -v qmake6)}
tool=${APPIMAGETOOL:-$(command -v appimagetool)}
plugins=$("$qmake" -query QT_INSTALL_PLUGINS)
texts=$("$qmake" -query QT_INSTALL_TRANSLATIONS)
prefix=$("$qmake" -query QT_INSTALL_PREFIX)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
app=$work/AppDir

# DT_RPATH and not DT_RUNPATH: it also counts for the libraries of the libraries
cmake -S "$here" -B "$work/build" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DCMAKE_PREFIX_PATH="$prefix" \
  -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_INSTALL_RPATH='$ORIGIN/../lib' -DCMAKE_EXE_LINKER_FLAGS=-Wl,--disable-new-dtags
cmake --build "$work/build" --parallel
DESTDIR=$app cmake --install "$work/build" --strip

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

# Belongs to the system: the C and C++ runtime, drivers, display server, fonts
system='^(ld-linux.*|libc|libm|libdl|librt|libpthread|libresolv|libstdc\+\+|libgcc_s|libGL|libEGL|libGLX|libGLdispatch|libOpenGL|libgbm|libdrm|libvulkan|libX11|libX11-xcb|libxcb|libXau|libXdmcp|libwayland-client|libfontconfig|libfreetype|libharfbuzz|libexpat|libz|libSM|libICE|libuuid|libgpg-error)\.so'
find "$app/usr/bin/opengothic-modstarter" "$app/usr/lib/qt6/plugins" -type f | while read -r file; do ldd "$file"; done \
  | awk '$2=="=>" && $3 ~ /^\// {print $3}' | sort -u | while read -r lib; do
    name=$(basename "$lib")
    echo "$name" | grep -Eq "$system" || case $lib in "$app"/*) ;; *) install -Dm755 "$lib" "$app/usr/lib/$name" ;; esac
  done
find "$app/usr/lib" -name '*.so*' -type f -exec strip --strip-unneeded {} + 2>/dev/null || true

if [ -n "$engine" ]; then
  install -Dm755 "$engine" "$app/usr/bin/Gothic2Notr"
  strip "$app/usr/bin/Gothic2Notr"
  version=$(cat "$(dirname "$engine")/VERSION" 2>/dev/null || git -C "$(dirname "$engine")" log -1 --format='%h %s' 2>/dev/null || true)
  [ -z "$version" ] || echo "$version" > "$app/usr/bin/VERSION"
  install -Dm644 "$here/../../LICENSE" "$app/usr/share/licenses/opengothic/LICENSE"
fi

ln -s usr/bin/opengothic-modstarter "$app/AppRun"
cp "$app/usr/share/applications/opengothic-modstarter.desktop" "$app/"
cp "$app/usr/share/icons/hicolor/256x256/apps/opengothic-modstarter.png" "$app/"
ln -s opengothic-modstarter.png "$app/.DirIcon"

ARCH=$(uname -m) "$tool" --no-appstream "$app" "$output/OpenGothic-Modstarter-$(uname -m).AppImage"

find "$app/usr" -type f \( -name '*.so*' -o -path '*/bin/*' \) -exec objdump -T {} + 2>/dev/null \
  | grep -oE '(GLIBC|GLIBCXX)_[0-9.]+' | sort -uV | awk -F_ '{v[$1]=$0} END {for(i in v) print "needs " v[i]}'
