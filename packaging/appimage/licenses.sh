#!/bin/sh
# Collect the license notices of an AppImage:
#
#   licenses.sh <target folder> <list of the bundled libraries> <version>
set -eu
here=$(cd "$(dirname "$0")" && pwd)
src=$(cd "$here/../.." && pwd)
out=$1
list=$2
mkdir -p "$out/system"

add() { # <name> <file in the sources>
  install -Dm644 "$src/$2" "$out/$1/$(basename "$2")"
  }
add OpenGothic     LICENSE
add Tempest        lib/Tempest/LICENSE
add ZenKit         lib/ZenKit/license.md
add dmusic         lib/dmusic/LICENSE.md
add bullet3        lib/bullet3/LICENSE.txt
add TinySoundFont  lib/TinySoundFont/LICENSE
add rapidjson      lib/rapidjson/license.txt
add miniz          lib/miniz/LICENSE
add smaa           lib/smaa/LICENSE.txt
third=lib/Tempest/Engine/thirdparty
add openal-soft    $third/openal-soft/COPYING
add openal-soft    $third/openal-soft/BSD-3Clause
add openal-soft    $third/openal-soft/LICENSE-pffft
# the others keep their notice under varying names or in the header itself
for i in libpng zlib spirv_cross squish minivorbis ../../../ZenKit/vendor/libsquish; do
  find "$src/$third/$i" -maxdepth 2 -type f \( -iname 'LICENSE*' -o -iname 'COPYING*' -o -iname 'README*' \) | while read -r f; do
    name=$(basename "$i")
    install -Dm644 "$f" "$out/$name/$(basename "$f")"
  done
done
for i in stb_image.h stb_image_write.h stb_truetype.h nanosvg.h nanosvgrast.h; do
  install -Dm644 "$src/$third/$i" "$out/single-header/$i"
done

# libraries of the system which went into the package
[ -e "$list" ] && command -v dpkg-query >/dev/null && while read -r lib; do
  package=$(dpkg-query -S "*/$(basename "$lib")" 2>/dev/null | head -n1 | cut -d: -f1)
  [ -n "$package" ] || continue
  dpkg-query -W -f '${Package} ${Version} (source: ${source:Package})\n' "$package" >> "$out/system/packages.txt"
  [ ! -e "/usr/share/doc/$package/copyright" ] || install -Dm644 "/usr/share/doc/$package/copyright" "$out/system/$package.copyright"
done < "$list"
[ ! -e "$out/system/packages.txt" ] || sort -u -o "$out/system/packages.txt" "$out/system/packages.txt"
for i in LGPL-3 GPL-3 LGPL-2.1 LGPL-2; do
  [ ! -e "/usr/share/common-licenses/$i" ] || install -Dm644 "/usr/share/common-licenses/$i" "$out/system/$i"
done

sed "s/@VERSION@/$3/" "$here/NOTICE.txt" > "$out/NOTICE.txt"
