#!/usr/bin/env python3
"""Start OpenGothic with a mod from a Gothic installation or a Spine mod folder.

  modstarter.py                      window
  modstarter.py list                 show all mods found
  modstarter.py start <key> [args]   start one, extra args go to OpenGothic
  modstarter.py add-game <dir>       add a Gothic installation
  modstarter.py add-spine <dir>      add a Spine "mods" folder

Every mod gets its own working folder for saves, Gothic.ini and log.txt.
"""
import configparser
import json
import os
import re
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

CONFIG = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config")) / "opengothic" / "modstarter.json"


@dataclass
class Mod:
    key: str
    title: str
    version: str
    game: Path
    ini: str = ""
    overlay: Path | None = None


def load_config():
    cfg = {
        "binary": str(Path(__file__).resolve().parent.parent / "build" / "opengothic" / "Gothic2Notr"),
        "workdir": str(Path.home() / "Games" / "opengothic"),
        "games": [],
        "spine": [],
    }
    if CONFIG.exists():
        cfg.update(json.loads(CONFIG.read_text()))
    return cfg


def save_config(cfg):
    CONFIG.parent.mkdir(parents=True, exist_ok=True)
    CONFIG.write_text(json.dumps(cfg, indent=2) + "\n")


def child(folder, *names):
    """Case-insensitive path lookup, the mods come from Windows."""
    path = Path(folder)
    for name in names:
        if not path.is_dir():
            return None
        path = next((p for p in path.iterdir() if p.name.lower() == name.lower()), None)
        if path is None:
            return None
    return path


def read_ini(path):
    ini = configparser.ConfigParser(strict=False, interpolation=None, allow_no_value=True)
    try:
        ini.read_string(path.read_text(encoding="cp1252", errors="replace"))
    except configparser.Error:
        return None
    return ini


def archives(root):
    data = child(root, "Data")
    return {p.name.lower() for p in data.rglob("*") if p.suffix.lower() == ".mod"} if data else set()


def mod_inis(root):
    """Mod descriptions below <root>/System whose archives are present."""
    system = child(root, "System")
    if system is None:
        return
    present = archives(root)
    for path in sorted(system.iterdir()):
        if path.suffix.lower() != ".ini":
            continue
        ini = read_ini(path)
        if ini is None or not ini.has_option("FILES", "VDF"):
            continue
        wanted = (ini.get("FILES", "VDF") or "").lower().split()
        if not wanted or not present.intersection(wanted):
            continue
        yield path, ini


def slug(text):
    return re.sub(r"[^a-z0-9]+", "-", text.lower()).strip("-")


def info(ini, path, option, fallback):
    return (ini.get("INFO", option, fallback=None) or fallback).strip()


def find_mods(cfg):
    mods = {}
    base = None
    for game in map(Path, cfg["games"]):
        if child(game, "Data") is None:
            continue
        own = list(mod_inis(game))
        if child(game, "System", "TheChroniclesOfMyrtana.ini"):
            mods["archolos"] = Mod("archolos", "The Chronicles of Myrtana: Archolos", "", game,
                                   "TheChroniclesOfMyrtana.ini")
            continue
        base = base or game
        key = slug(game.name)
        mods[key] = Mod(key, game.name, "", game)
        for path, ini in own:
            key = slug(path.stem)
            mods[key] = Mod(key, info(ini, path, "Title", path.stem), info(ini, path, "Version", ""), game, path.name)

    if base is None:
        return list(mods.values())
    # Spine may keep two copies of a mod (mods/<id> and mods/mods/<id>), take the newer one
    newest = {}
    for spine in map(Path, cfg["spine"]):
        for folder in [*spine.glob("*"), *spine.glob("mods/*")]:
            if not folder.name.isdigit():
                continue
            for path, ini in mod_inis(folder):
                stamp = max((p.stat().st_mtime for p in folder.rglob("*") if p.suffix.lower() == ".mod"), default=0)
                ident = (folder.name, path.name.lower())
                if ident not in newest or stamp > newest[ident][0]:
                    newest[ident] = (stamp, folder, path, ini)
    for (number, _), (_, folder, path, ini) in sorted(newest.items(), key=lambda i: int(i[0][0])):
        key = slug(path.stem)
        if key in mods:
            key = f"{key}-{number}"
        mods[key] = Mod(key, info(ini, path, "Title", path.stem), info(ini, path, "Version", ""), base,
                        path.name, folder)
    return list(mods.values())


def start(cfg, mod, extra=()):
    binary = Path(cfg["binary"])
    if not binary.is_file():
        raise FileNotFoundError(f"OpenGothic not found: {binary} (set \"binary\" in {CONFIG})")
    work = Path(cfg["workdir"]) / mod.key
    work.mkdir(parents=True, exist_ok=True)
    args = [str(binary), "-g", str(mod.game)]
    if mod.overlay:
        args += ["-overlay", str(mod.overlay)]
    if mod.ini:
        args.append(f"-game:{mod.ini}")
    args += extra
    with open(work / "console.log", "wb") as log:
        return subprocess.Popen(args, cwd=work, stdout=log, stderr=subprocess.STDOUT)


def window(cfg):
    from PySide6 import QtCore, QtWidgets

    app = QtWidgets.QApplication(sys.argv)
    win = QtWidgets.QWidget()
    win.setWindowTitle("OpenGothic Modstarter")
    win.resize(620, 420)
    layout = QtWidgets.QVBoxLayout(win)
    table = QtWidgets.QTreeWidget()
    table.setHeaderLabels(["Mod", "Version", "Quelle"])
    table.setRootIsDecorated(False)
    layout.addWidget(table)
    options = QtWidgets.QHBoxLayout()
    in_window = QtWidgets.QCheckBox("Im Fenster")
    marvin = QtWidgets.QCheckBox("Marvin-Modus (Konsole)")
    options.addWidget(in_window)
    options.addWidget(marvin)
    options.addStretch()
    layout.addLayout(options)
    buttons = QtWidgets.QHBoxLayout()
    layout.addLayout(buttons)

    def button(text, slot):
        b = QtWidgets.QPushButton(text)
        b.clicked.connect(slot)
        buttons.addWidget(b)

    def refresh():
        table.clear()
        for mod in find_mods(cfg):
            source = f"Spine {mod.overlay.name}" if mod.overlay else "Installation"
            item = QtWidgets.QTreeWidgetItem([mod.title, mod.version, source])
            item.setData(0, QtCore.Qt.UserRole, mod)
            table.addTopLevelItem(item)
        for column in range(3):
            table.resizeColumnToContents(column)

    def play():
        item = table.currentItem()
        if item is None:
            return
        extra = (["-window"] if in_window.isChecked() else []) + (["-devmode"] if marvin.isChecked() else [])
        try:
            start(cfg, item.data(0, QtCore.Qt.UserRole), extra)
        except OSError as error:
            QtWidgets.QMessageBox.critical(win, "Start fehlgeschlagen", str(error))

    def add(kind, title):
        folder = QtWidgets.QFileDialog.getExistingDirectory(win, title)
        if folder and folder not in cfg[kind]:
            cfg[kind].append(folder)
            save_config(cfg)
            refresh()

    def open_folder():
        item = table.currentItem()
        if item:
            path = Path(cfg["workdir"]) / item.data(0, QtCore.Qt.UserRole).key
            path.mkdir(parents=True, exist_ok=True)
            subprocess.Popen(["xdg-open", str(path)])

    button("Gothic-Ordner …", lambda: add("games", "Gothic-Installation wählen"))
    button("Spine-Ordner …", lambda: add("spine", "Spine-Ordner \"mods\" wählen"))
    button("Spielstände/Log", open_folder)
    buttons.addStretch()
    button("Starten", play)
    table.itemDoubleClicked.connect(lambda *_: play())
    refresh()
    win.show()
    return app.exec()


def main(argv):
    cfg = load_config()
    if not argv:
        return window(cfg)
    command, *rest = argv
    if command == "list":
        for mod in find_mods(cfg):
            print(f"{mod.key:24} {mod.title} {mod.version}  [{mod.overlay or mod.game}]")
    elif command == "start" and rest:
        mod = next((m for m in find_mods(cfg) if m.key == rest[0]), None)
        if mod is None:
            sys.exit(f"unknown mod: {rest[0]}")
        return start(cfg, mod, rest[1:]).wait()
    elif command in ("add-game", "add-spine") and len(rest) == 1:
        folder = str(Path(rest[0]).expanduser().resolve())
        kind = "games" if command == "add-game" else "spine"
        if folder not in cfg[kind]:
            cfg[kind].append(folder)
            save_config(cfg)
    else:
        sys.exit(__doc__)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
