#!/bin/sh
# Download appimagetool and the AppImage runtime from their official GitHub releases into a new folder:
#
#   fetch-tools.sh <folder that does not exist yet>
set -eu
[ $# -eq 1 ] && [ ! -e "$1" ] || { echo "usage: $0 <new folder>" >&2; exit 1; }
arch=$(uname -m)
[ "$arch" = x86_64 ] || { echo "checksums are only known for x86_64" >&2; exit 1; }
mkdir -p "$1"
curl -fsSL -o "$1/appimagetool" https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage
curl -fsSL -o "$1/runtime" https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
(cd "$1" && sha256sum -c - <<'SUMS')
ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0  appimagetool
2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d  runtime
SUMS
chmod +x "$1/appimagetool"
