#!/usr/bin/env python3
"""Starts the level editor (Spacer) for a game or mod known to the mod starter, and the game with the edited levels.

  welteditor.py list                       the games and mods, with their keys
  welteditor.py edit <key> [LEVEL.ZEN]     open a level in the editor (default: the level the mod starts in)
  welteditor.py play <key> [options]       start the mod with the edited levels on top
  welteditor.py play-original <key> [options]  start it as the mod has it; the edits stay
  welteditor.py folder <key>               print the folder the editor writes into
  welteditor.py args <key>                 print the options that mount the mod, one per line

The editor writes into <work folder>/welteditor/<key>/overlay only, never into the game or the mod.
Environment: OPENGOTHIC_SPACER names the editor binary (default: the one beside the engine of the mod starter, else
build/opengothic/Spacer of this repository).
"""
import os
import shutil
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import modstarter  # noqa: E402


def game_running():
    # the editor and the game together overload the graphics card
    out = subprocess.run(["pgrep", "-af", "[G]othic2Notr[^ /]* -g"], capture_output=True, text=True).stdout
    return bool(out.strip())


def editor_running():
    out = subprocess.run(["pgrep", "-af", "[S]pacer[^ /]* -g"], capture_output=True, text=True).stdout
    return bool(out.strip())


def work_folder(cfg, mod):
    return modstarter.edit_folder(cfg, mod).parent


def game_args(cfg, mod):
    """What the mod starter passes to the game, without the graphics pack."""
    args = ["-g", str(mod.game)]
    for folder in modstarter.patch_folders(cfg, mod):
        args += ["-overlay", str(folder)]
    for folder in [*mod.under, *([mod.overlay] if mod.overlay else [])]:
        args += ["-overlay", str(folder)]
    return args


def edit(cfg, mod, level=None, extra=()):
    binary = modstarter.editor_binary(cfg)
    if not binary.is_file():
        sys.exit(f"editor not found: {binary} (build the target Spacer or set OPENGOTHIC_SPACER)")
    if game_running() or editor_running():
        sys.exit("the game or an editor is running: two windows of the engine overload the graphics card")
    work = work_folder(cfg, mod)
    out = work / "overlay"
    out.mkdir(parents=True, exist_ok=True)
    # the editor shows the level with the settings the mod is played with: a copy, the game's own file stays as it is
    played = Path(cfg["workdir"]) / mod.key / "Gothic.ini"
    if played.is_file():
        shutil.copyfile(played, work / "Gothic.ini")
    args = [str(binary), *game_args(cfg, mod)]
    # the last overlay wins: levels edited earlier open as they were saved
    args += ["-overlay", str(out)]
    if mod.ini:
        args.append(f"-game:{mod.ini}")
    if level:
        args += ["-w", level]
    args += ["-out", str(out), *extra]
    with open(work / "console.log", "wb") as log:
        return subprocess.Popen(args, cwd=work, stdout=log, stderr=subprocess.STDOUT, env=modstarter.shader_cache(cfg))


def play(cfg, mod, extra=(), edits=True):
    out = work_folder(cfg, mod) / "overlay"
    if edits and not modstarter.has_edits(cfg, mod):
        sys.exit(f"nothing saved yet in {out}")
    # the mod starter puts the folder on top itself while the switch is on
    modstarter.set_edits(cfg, mod, edits)
    return modstarter.start(cfg, mod, list(extra))


def main(argv):
    cfg = modstarter.load_config()
    mods = modstarter.find_mods(cfg)
    if not argv or argv[0] in ("-h", "--help"):
        sys.exit(__doc__)
    command, *rest = argv
    if command == "list":
        for mod in mods:
            saved = (work_folder(cfg, mod) / "overlay" / "_work" / "Data" / "Worlds")
            levels = sorted(p.name for p in saved.glob("*.ZEN")) if saved.is_dir() else []
            print(f"{mod.key:24} {mod.title} {mod.version}" + (f"  [edited: {', '.join(levels)}]" if levels else ""))
        return 0
    if not rest:
        sys.exit(__doc__)
    mod = next((m for m in mods if m.key == rest[0]), None)
    if mod is None:
        sys.exit(f"unknown mod: {rest[0]} (see: welteditor.py list)")
    if command == "edit":
        level = rest[1] if len(rest) > 1 and not rest[1].startswith("-") else None
        return edit(cfg, mod, level, rest[2:] if level else rest[1:]).wait()
    if command == "play":
        return play(cfg, mod, rest[1:]).wait()
    if command == "play-original":
        return play(cfg, mod, rest[1:], edits=False).wait()
    if command == "args":
        ini = [f"-game:{mod.ini}"] if mod.ini else []
        print("\n".join([*game_args(cfg, mod), *ini]))
        return 0
    if command == "folder":
        print(work_folder(cfg, mod) / "overlay")
        return 0
    sys.exit(__doc__)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
