"""Graphics of one installed mod in another: the chosen models and textures go into an archive of its own in the
working folder of the target, which is laid over it with -overlay. Nothing of the originals is changed.

The Qt starter does the same in tools/modstarter/src/gfxpack.cpp, both must write the same bytes.

The archive is dated 2037, so OpenGothic prefers it to every other one (common/resources.cpp: the newer file wins).
Whether the target keeps its own replacements is therefore decided here, by leaving them out."""
import re
import struct
import zlib
from pathlib import Path

CATEGORIES = {"plants": "Bäume und Pflanzen", "meshes": "Alle Modelle", "textures": "Alle Texturen"}
UNITS = {"plants": "Modelle", "meshes": "Modelle", "textures": "Texturen"}

# A tree or plant by the name of its mesh or texture; STREET and SPINE are none, items (IT..) stay what they are
PLANT = re.compile(rb"(?<!S)TREE|BUSH|BAUM|BUSCH|(?<!S)PINE|TANNE|FARN|FERN|PLANT|GRASS|GRAS_|PALM|WEED|LIANA|CACTUS"
                   rb"|WATERLIL|BLAETTER")
PLANT_TEXTURE = re.compile(PLANT.pattern + rb"|BRANCH|BARK|LEAF|LEAVES|NEEDLE")
TGA = re.compile(rb"[A-Za-z0-9_\-]+\.[Tt][Gg][Aa]")
FRAME = re.compile(rb"_([AVC])[0-9]+")
MODELS = (b".MDM", b".MDL", b".MMB")

STAMP = 0x72210000  # 2037-01-01 as DOS time
SIGNATURE = b"PSVDSC_V2.00\n\r\n\r"


def is_plant(name):
    return not name.startswith(b"IT") and PLANT.search(name) is not None


def child(folder, name):
    path = Path(folder)
    if not path.is_dir():
        return None
    return next((p for p in sorted(path.iterdir()) if p.name.lower() == name.lower()), None)


def files_below(folder, suffix=None):
    if folder is None or not Path(folder).is_dir():
        return []
    found = [p for p in Path(folder).rglob("*") if p.is_file() and (suffix is None or p.suffix.lower() == suffix)]
    return sorted(found, key=lambda p: str(p).encode())


_catalogs = {}


def catalog(path):
    """Header time and files of a VDF archive: (path inside as a tuple of names, offset, size, compressed)."""
    stat = path.stat()
    key = (str(path), stat.st_size, stat.st_mtime_ns)
    if key in _catalogs:
        return _catalogs[key]
    stamp, entries = 0, []
    with open(path, "rb") as f:
        head = f.read(296)
        if len(head) == 296 and head[256:268] == b"PSVDSC_V2.00":
            count, _, stamp, _, offset, flags = struct.unpack("<6I", head[272:296])
            f.seek(offset or 296)
            table = f.read(min(count * 80, stat.st_size))
            todo, seen = [(0, ())], set()
            while todo:
                index, inside = todo.pop()
                while (index + 1) * 80 <= len(table) and index not in seen:
                    seen.add(index)
                    entry = table[index * 80:(index + 1) * 80]
                    name = entry[:64].rstrip().upper()
                    start, size, kind, _ = struct.unpack("<4I", entry[64:])
                    if kind & 0x80000000:
                        todo.append((start, inside + (name,)))
                    else:
                        entries.append((inside + (name,), start, size, flags == 0xA0))
                    if kind & 0x40000000:
                        break
                    index += 1
    _catalogs[key] = stamp, entries
    return stamp, entries


class Layer:
    """Archives and loose _work folders that belong together, by file name in capitals."""

    def __init__(self, archives, loose):
        self.archives, self.loose = archives, loose
        self.files = {}  # name -> (file, offset, size, compressed) of the one the engine would take
        self.paths = {}  # name -> places it has in the virtual file system
        self._variants = None
        for root in loose:
            for path in files_below(root):
                size = path.stat().st_size
                if size:
                    inside = (b"_WORK", *(part.encode().upper() for part in path.relative_to(root).parts))
                    self.add(inside, (path, 0, size, False))
        # the newer archive wins, of two equally old ones the later
        for _, order, path in sorted((catalog(p)[0], i, p) for i, p in enumerate(archives)):
            for inside, offset, size, compressed in catalog(path)[1]:
                self.add(inside, (path, offset, size, compressed))

    def add(self, inside, where):
        self.files[inside[-1]] = where
        self.paths.setdefault(inside[-1], set()).add(inside)

    def variants(self):
        """The pictures of animations and variants, by the name without the numbers."""
        if self._variants is None:
            self._variants = {}
            for name in self.files:
                if FRAME.search(name):
                    self._variants.setdefault(FRAME.sub(rb"_\1", name), []).append(name)
        return self._variants


def read(where):
    path, offset, size, compressed = where
    with open(path, "rb") as f:
        f.seek(offset)
        if not compressed:
            return f.read(size)
        # Union: length, block size, number of blocks, then each block with its own head
        length, _, blocks = struct.unpack("<3I", f.read(12))
        if length == size:
            data = b""
            for _ in range(blocks):
                _, packed, _ = struct.unpack("<3I", f.read(12))
                data += zlib.decompress(f.read(packed))
            return data
        f.seek(offset)
        return f.read(size)


def ini_archives(mod):
    """Names in the VDF line of the ini of the mod, None without one."""
    if not mod.ini:
        return None
    folders = [*([mod.overlay] if mod.overlay else []), *reversed(mod.under), mod.game]
    for folder in folders:
        system = child(folder, "System")
        path = child(system, mod.ini) if system else None
        if path:
            text = path.read_text(encoding="cp1252", errors="replace")
            section = ""
            for line in text.splitlines():
                line = line.strip()
                if line.startswith("["):
                    section = line[1:].split("]")[0].strip().lower()
                elif section == "files" and line.split("=")[0].strip().lower() == "vdf" and "=" in line:
                    return set(line.split("=", 1)[1].lower().split())
    return None


def own_layer(mod):
    """What the mod itself brings, without the Gothic installation below it."""
    wanted = ini_archives(mod)
    listed = lambda p: wanted is None or p.name.lower() in wanted
    if mod.overlay:
        mods, vdfs, loose = {}, [], []
        for folder in [*mod.under, mod.overlay]:  # lowest first
            data = child(folder, "Data")
            for path in files_below(data, ".mod"):
                if listed(path):
                    mods[path.name.lower()] = path
            vdfs += files_below(data, ".vdf")
            work = child(folder, "_work")
            if work:
                loose.append(work)
        return Layer([*mods.values(), *vdfs], loose)
    data = child(mod.game, "Data")
    packed = bool(data and child(data, "KM_Worlds.mod")) and not mod.ini
    if not mod.ini and not packed:
        return Layer([], [])
    return Layer([p for p in files_below(data, ".mod") if packed or listed(p)], [])


def base_layer(mod):
    """The Gothic installation: its archives and the loose files in _work."""
    work = child(mod.game, "_work")
    return Layer(files_below(child(mod.game, "Data"), ".vdf"), [work] if work else [])


class Target:
    def __init__(self, mod):
        self.base, self.own = base_layer(mod), own_layer(mod)

    def has(self, name):
        return name in self.base.files or name in self.own.files

    def winner(self, name):
        return self.own.files.get(name) or self.base.files.get(name)


def candidates(target, source, category, override):
    """Names a category can take from the source, by the catalogs alone."""
    def free(name):
        return target.has(name) and (override or name not in target.own.files)
    if category == "textures":
        return sorted(n for n in source.files if n.endswith(b".TEX") and free(n))
    return sorted(n for n in source.files if n.endswith(b".MRM") and free(n) and (category == "meshes" or is_plant(n)))


def offers(target_mod, mods, target=None):
    """What the other mods have for this one: (mod, {category: count with override}, {category: count without})."""
    target = target or Target(target_mod)
    ret = []
    for mod in mods:
        if mod.key == target_mod.key:
            continue
        source = own_layer(mod)
        if not source.files or source.archives == target.own.archives and source.loose == target.own.loose:
            continue
        full = {c: len(candidates(target, source, c, True)) for c in CATEGORIES}
        if any(full.values()):
            ret.append((mod, full, {c: len(candidates(target, source, c, False)) for c in CATEGORIES}))
    return ret


def frames(name, layer):
    """A texture and the other pictures of its animation or variants."""
    if not FRAME.search(name):
        return [name] if name in layer.files else []
    return sorted(layer.variants().get(FRAME.sub(rb"_\1", name), []))


def references(files, name, layers, cache):
    """Textures a mesh or model names, as compiled files. In the binary materials a number stands right before the
    name, and its last bytes may look like letters: the longest ending there is a texture for is the name."""
    if name not in cache:
        found = set()
        for match in TGA.findall(read(files[name])):
            texture = match.upper()[:-4] + b"-C.TEX"
            ends = (texture[i:] for i in range(min(5, len(texture) - 6)))
            found.add(next((t for t in ends if any(frames(t, layer) for layer in layers)), texture))
        cache[name] = sorted(found)
    return cache[name]


def select(target, source, categories, override):
    """Names of the source to take, meshes only with all their textures at hand."""
    textures, meshes, cache, theirs = set(), set(), {}, {}
    layers = (source, target.own, target.base)

    def usable(texture):
        return any(frames(texture, layer) for layer in layers)

    def replaced(name):
        return references({name: target.winner(name)}, name, layers, theirs)

    for category in ("plants", "meshes"):
        if category not in categories:
            continue
        for name in candidates(target, source, category, override):
            refs = references(source.files, name, layers, cache)
            # what the replaced mesh misses as well is no loss
            if not all(usable(t) or t in replaced(name) for t in refs):
                continue
            meshes.add(name)
            for texture in refs:
                textures.update(frames(texture, source))
            # a new skin for the model the target keeps
            for texture in replaced(name) if category == "plants" else []:
                textures.update(frames(texture, source))
    if "plants" in categories:
        textures.update(n for n in source.files
                        if n.endswith(b".TEX") and target.has(n) and not n.startswith(b"IT") and PLANT_TEXTURE.search(n))
    if "textures" in categories:
        # textures made for another model than the one the target shows would sit wrong
        changed = set()
        for name in sorted(source.files):
            if name[-4:] in MODELS and (not target.has(name) or read(source.files[name]) != read(target.winner(name))):
                for texture in references(source.files, name, layers, cache):
                    changed.update(frames(texture, source))
        textures.update(n for n in candidates(target, source, "textures", override) if n not in changed)
    if not override:
        textures = {n for n in textures if n not in target.own.files}
    # what is the same anyway needs no copy
    return sorted(n for n in meshes | textures
                  if not target.has(n) or read(source.files[n]) != read(target.winner(n)))


def write_vdf(path, files):
    """files: place (tuple of names) -> (file, offset, size, compressed)."""
    tree = {}
    for place, where in files.items():
        folder = tree
        for name in place[:-1]:
            folder = folder.setdefault(name, {})
        folder[place[-1]] = where
    table, data = [], []

    def add(folder):
        start = len(table)
        names = sorted(folder)
        table.extend(None for _ in names)
        for i, name in enumerate(names):
            last = 0x40000000 if i + 1 == len(names) else 0
            if isinstance(folder[name], dict):
                table[start + i] = [name, add(folder[name]), 0, 0x80000000 | last]
            else:
                table[start + i] = [name, None, folder[name][2], last]
                data.append((start + i, folder[name]))
        return start

    add(tree)
    offset = 296 + len(table) * 80
    for index, where in data:
        table[index][1] = offset
        offset += where[2]
    part = path.with_name(path.name + ".part")
    with open(part, "wb") as f:
        f.write(b"OpenGothic graphics pack".ljust(256, b"\x1a") + SIGNATURE)
        f.write(struct.pack("<6I", len(table), len(data), STAMP, offset, 296, 0x50))
        for name, start, size, kind in table:
            f.write(name[:64].ljust(64) + struct.pack("<4I", start, size, kind, 0))
        for _, where in data:
            f.write(read(where))
    part.replace(path)


def stamp_of(layers):
    """What the pack was built from, to see whether it is still right."""
    lines = []
    for layer in layers:
        for path in layer.archives:
            stat = path.stat()
            lines.append(f"archive {path} {stat.st_size} {int(stat.st_mtime)}")
        for root in layer.loose:
            stats = [p.stat() for p in files_below(root)]
            lines.append(f"loose {root} {len(stats)} {sum(s.st_size for s in stats)} "
                         f"{max((int(s.st_mtime) for s in stats), default=0)}")
    return lines


def prepare(folder, target_mod, mods, choice):
    """Bring the pack in <folder> up to date with the choice {"from": {key: [categories]}, "override": bool}.
    Returns whether there is one to lay over the target."""
    archive = folder / "Data" / "graphics.vdf"
    stamp = folder / "stamp.txt"
    wanted = (choice or {}).get("from", {})
    sources = [(m, [c for c in CATEGORIES if c in wanted.get(m.key, [])]) for m in mods if m.key != target_mod.key]
    sources = sorted(((m, c) for m, c in sources if c), key=lambda i: i[0].key.encode())
    if not sources:
        for old in (archive, stamp):
            old.unlink(missing_ok=True)
        return False
    override = bool(choice.get("override"))
    target = Target(target_mod)
    layers = [own_layer(m) for m, _ in sources]
    lines = ["opengothic graphics pack 1", f"override {int(override)}"]
    lines += [f"from {m.key} {','.join(c)}" for m, c in sources]
    text = "\n".join(lines + stamp_of([target.base, target.own, *layers])) + "\n"
    if stamp.is_file() and stamp.read_text(errors="surrogateescape") == text:
        return archive.is_file()
    stamp.unlink(missing_ok=True)
    archive.parent.mkdir(parents=True, exist_ok=True)
    files, taken = {}, set()
    # of two sources with the same file the first one counts
    for (_, categories), layer in zip(sources, layers):
        for name in select(target, layer, categories, override):
            if name in taken:
                continue
            taken.add(name)
            # where the target has the file, or the engine might go on finding that one
            places = target.base.paths.get(name, set()) | target.own.paths.get(name, set()) or layer.paths[name]
            for place in places:
                files[place] = layer.files[name]
    if files:
        write_vdf(archive, files)
    else:
        archive.unlink(missing_ok=True)
    stamp.write_text(text, errors="surrogateescape")
    return bool(files)
