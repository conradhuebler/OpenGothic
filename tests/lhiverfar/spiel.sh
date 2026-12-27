#!/bin/sh
# spiel.sh [seconds per world]: L'Hiver Edition as installed by Spine, one window per world after the other, pictures of
# the distant lands from high viewpoints into build/lhiverfar-shots. Starts nothing while a game runs and stops only the
# game it started (by its own timeout).
HERE=$(cd "$(dirname "$0")/../.." && pwd)
LIMIT=${1:-120}
GAME="${GOTHIC2_DIR:-$HOME/Games/gog/gothic-ii/drive_c/GOG Games/Gothic 2 Gold}"
MOD="${LHIVER_DIR:-$HOME/Games/gog/gothic-ii/drive_c/users/conrad/ApplicationData/Clockwork Origins/Spine/mods/mods/201}"
D=$HERE/build/lhiverfar-shots; mkdir -p "$D"; cd "$D" || exit 1
[ -f Gothic.ini ] || cp "$HOME/Games/opengothic/stream-shots/run/Gothic.ini" Gothic.ini
for run in "khorinis NewWorld\\NewWorld.zen" "minental OldWorld\\OldWorld.zen" "jharkendar Addon\\AddonWorld.zen"; do
  set -- $run
  if pgrep -af "Gothic2Not[r]" >/dev/null; then echo "a game is running: $1 not started"; exit 3; fi
  OG_TEST_WINDOW=1 ALSOFT_DRIVERS=null OG_PHOTO=$HERE/tests/lhiverfar/$1.txt OG_PHOTO_OUT=$D \
    timeout --signal=TERM --kill-after=15 "$LIMIT" "$HERE/build/opengothic/Gothic2Notr" -g "$GAME" -overlay "$MOD" \
    -game:LHiverEdition.ini -w "$2" -window -devmode -nomenu > "out_$1.txt" 2>&1
  echo "exit $?" >> "out_$1.txt"
  cp log.txt "log_$1.txt" 2>/dev/null
done
grep -h "distant lands" out_*.txt
