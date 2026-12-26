#!/usr/bin/env python3
"""interop.py <opengothic-modstarter>: the same steps with scripts/modstarter.py and the application on two equal
sets of made-up games, afterwards every file must be the same."""
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

PYTHON = Path(__file__).resolve().parents[3] / "scripts" / "modstarter.py"

ENGINE = """#!/bin/sh
printf '%s\\n' "$@" > arguments.txt
echo running
exit 3
"""


def mod(root, name, archive, text, stamp):
    (root / "System").mkdir(parents=True, exist_ok=True)
    (root / "Data" / "modvdf").mkdir(parents=True, exist_ok=True)
    (root / "System" / name).write_bytes(text.replace("\n", "\r\n").encode("cp1252"))
    (root / "Data" / "modvdf" / archive).write_bytes(b"")
    os.utime(root / "Data" / "modvdf" / archive, (stamp, stamp))


def build(root):
    game, km, spine, work = root / "Gothic 2 Gold!", root / "Archolos", root / "mods", root / "work"
    mod(game, "GothicGame.ini", "GothicGame.mod", "[INFO]\nTitle=Die Nacht des Raben\n[FILES]\nVDF=GothicGame.mod\n", 1000)
    mod(km, "TheChroniclesOfMyrtana.ini", "KM.mod", "[FILES]\nVDF=KM.mod\n", 1000)
    mod(spine / "26", "Velaya.ini", "Velaya.MOD", "; x\n[INFO]\nTitle= Größe – Test \nVersion=1.1\n[FILES]\nVDF=Velaya.mod  Other.mod\n", 1000)
    mod(spine / "600", "NA.ini", "NA.mod", "[INFO]\nTitle=Old\n[FILES]\nVDF=NA.mod\n", 1000)
    mod(spine / "mods" / "600", "NA.ini", "NA.mod", "[INFO]\nTitle=New\n[FILES]\nVDF=NA.mod\n", 2000)
    # an update brings only what it changed
    mod(spine / "538", "Ren.INI", "Ren.mod", "[INFO]\nTitle=Partly\n[FILES]\nVDF=Ren.mod Ren_DE.mod fonts.mod\n", 1000)
    mod(spine / "538", "Ren.INI", "fonts.mod", "[INFO]\nTitle=Partly\n[FILES]\nVDF=Ren.mod Ren_DE.mod fonts.mod\n", 1000)
    (spine / "mods" / "538" / "Data" / "ModVDF").mkdir(parents=True)
    (spine / "mods" / "538" / "Data" / "ModVDF" / "REN.mod").write_bytes(b"")
    mod(spine / "7", "GothicGame.ini", "X.mod", "[INFO]\nTitle=Same key\n[FILES]\nVDF=X.mod\n", 1000)
    mod(spine / "8", "Gone.ini", "Y.mod", "[FILES]\nVDF=NotThere.mod\n", 1000)
    for number in ("330", "625", "357"):
        (spine / number / "Data").mkdir(parents=True)
    # a mod of one's own, a folder without _work beside it and one whose ini has the name of another mod
    for name, ini, text in (("ship", "Ship.ini", "[INFO]\nTitle=Das Schiff ä\nVersion=0.1\n[SETTINGS]\nPLAYER=PC_X\n"
                                              "[OPENGOTHIC_FORCE]\nfireDamage=1 ; hot\nsprint=0\n"),
                            ("other", "NA.ini", "[FILES]\nOUTPUTUNITSADD=OU_X\n")):
        (work / "mods" / name / "_work" / "Data").mkdir(parents=True)
        (work / "mods" / name / "System").mkdir()
        (work / "mods" / name / "System" / ini).write_bytes(text.encode("cp1252"))
        (work / "mods" / name / "System" / "Gothic.ini").write_text("[GAME]\n")
    (work / "mods" / "half" / "System").mkdir(parents=True)
    (work / "mods" / "half" / "System" / "Half.ini").write_text("[FILES]\n")
    velaya = work / "velaya"
    velaya.mkdir(parents=True)
    (velaya / "Gothic.ini").write_text("[GAME]\n\nfoo=1\n\n[PATCHES]\n\nxpBar=0\n\nmine=7\n\n[ENGINE]\n\nzFar=2.5\n")
    (velaya / "gaps.tsv").write_text("extern\tB\t2\tx\nextern\tA\t10\t\nscript error\tC\t2\t\nbroken\n")
    for name, stamp in (("save_slot_1.sav", 1700000000), ("save_quick_2.sav", 1700000100)):
        (velaya / name).write_text(name)
        os.utime(velaya / name, (stamp, stamp))
    (velaya / "backups").mkdir()
    for i in range(30):
        (velaya / "backups" / f"20200101-0000{i:02}_save_slot_1.sav").write_text("old")
    engine = root / "engine"
    engine.write_text(ENGINE)
    engine.chmod(0o755)
    config = root / "opengothic" / "modstarter.json"
    config.parent.mkdir()
    config.write_text(json.dumps({"binary": str(engine), "workdir": str(work), "games": [str(game), str(km)], "spine": [],
                                  "patches": {"xpBar": True, "splash": True}, "values": {"seaStrength": 200, "later": 2.5},
                                  "light": {"velaya": 4, "na": None}, "unknown": {"b": ["ä"]}}))


def change_in_game(work):
    """What the menu of the game leaves behind."""
    ini = work / "Gothic.ini"
    text = ini.read_text()
    for old, new in (("bloom=0", "bloom=1.000000"), ("autosaveMinutes=5", "autosaveMinutes=20.000000"), ("logColor=FFC040", "logColor=off"),
                     ("waterFoam=1", "waterFoam=0"), ("giMethod=4", "giMethod=-1"), ("dofStrength=50", "dofStrength=50.000000"),
                     ("sharpenStrength=50", "sharpenStrength=12.5")):
        assert old in text, old
        text = text.replace(old, new)
    ini.write_text("\n\n".join(text.splitlines()) + "\n")


def content(root):
    files = {}
    for path in sorted(root.rglob("*")):
        if path.is_file():
            data = path.read_bytes().replace(str(root).encode(), b"<root>")
            # the order of keys neither starter knows is up to it
            files[str(path.relative_to(root))] = json.loads(data) if path.suffix == ".json" else data
    return files


def main(binary):
    results = []
    with tempfile.TemporaryDirectory() as folder:
        for name, command in (("a", [sys.executable, "-B", str(PYTHON)]), ("b", [binary])):
            root = Path(folder) / name
            root.mkdir()
            build(root)
            env = dict(os.environ, XDG_CONFIG_HOME=str(root), HOME=str(root))
            output = []

            def run(*args):
                done = subprocess.run([*command, *args], env=env, capture_output=True, text=True, timeout=60)
                output.append((args[0], done.returncode, done.stdout.replace(str(root), "<root>")))

            run("add-spine", str(root / "mods"))
            run("list")
            run("start", "velaya", "-window")
            change_in_game(root / "work" / "velaya")
            run("start", "na")
            run("start", "ren")
            run("start", "archolos")
            run("start", "gothicgame-7")
            run("start", "velaya")
            for level in ("low", "high", "medium"):
                run("preset", level)
                run("start", "na", "-window")
                run("preset")
            # a strength set by hand stays, the light of one mod can differ
            ini = root / "work" / "na" / "Gothic.ini"
            ini.write_text(ini.read_text().replace("sunRays=100", "sunRays=150").replace("giMethod=0", "giMethod=1")
                           .replace("[ENGINE]", "[ENGINE]\nzCloudShadowScale=0", 1))
            run("start", "ren")
            run("preset")
            run("preset", "high")
            run("start", "na")
            run("start", "ship")
            run("start", "na-other")
            run("start", "half")
            run("gaps")
            run("gaps", "velaya")
            results.append((output, content(root)))
    (text_a, files_a), (text_b, files_b) = results
    failed = 0
    for a, b in [*zip(text_a, text_b), *(((n, files_a.get(n)), (n, files_b.get(n))) for n in sorted(files_a | files_b))]:
        if a != b:
            failed += 1
            print("python: ", a, "\nqt:     ", b, "\n")
    assert b"autosaveMinutes=20" in files_b["work/na/Gothic.ini"]
    levels = [out.strip() for command, _, out in text_b if command == "preset"]
    assert levels == ["low", "low", "high", "high", "medium", "medium", "custom", "high"], levels
    assert b"sunRays=150" in files_b["work/na/Gothic.ini"] and b"giMethod=3" in files_b["work/na/Gothic.ini"]
    assert files_b["work/ren/arguments.txt"].decode().split("-overlay\n")[-2:] == \
        ["<root>/mods/538\n", "<root>/mods/mods/538\n-game:Ren.INI\n"]
    assert files_b["work/na/arguments.txt"].decode().count("mods/600") == 1
    assert files_b["work/ship/arguments.txt"].decode().split("\n")[-4:] == \
        ["-overlay", "<root>/work/mods/ship", "-game:Ship.ini", ""]
    assert "work/na-other/arguments.txt" in files_b and not any(n.startswith("work/half/") for n in files_b)
    assert len([n for n in files_b if n.startswith("work/velaya/backups/")]) == 30
    print(f"{len(text_a)} commands and {len(files_a)} files compared, {failed} differ")
    return failed != 0


if __name__ == "__main__":
    sys.exit(main(os.path.abspath(sys.argv[1])))
