"""Package tested edit folders as retail-relative BSDIFF40 patches for Windows."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED

from apply_patch import ARCHIVES, check_file, extract
from patch_format import RELEASE_VERSION, digest, make_patch


def json_bytes(value):
    return (json.dumps(value, ensure_ascii=False, indent=2, sort_keys=True) + "\n").encode("utf-8")


def template(group, name):
    """A related retail sheet for a new atlas or alternate costume animation."""
    stem = Path(name).stem.lower()
    if name.endswith(".ani"):
        return "Data/Animations/Amy.ani"
    if not name.endswith(".gif"):
        raise ValueError(f"검토가 필요한 새 리소스 {group}/{name}")
    if group != "S3K":
        actor = "Amy" if "hina" in stem else "KTE" if "huya" in stem else "Tails" if "yuni" in stem else "Sonic"
        index = 2 if stem.endswith("2") else 1
        return f"Data/Sprites/Players/{actor}{index}.gif"
    if stem.startswith("everys"):
        if "title" in stem:
            return "Data/Sprites/3K_Title/Objects.gif"
        if "end" in stem:
            return "Data/Sprites/3K_Ending/Objects.gif"
        if "fans" in stem:
            return "Data/Sprites/3K_Global/Animals.gif"
        return "Data/Sprites/3K_Menu/Objects.gif"
    actor = "Amy" if "hina" in stem else "Knuckles" if "huya" in stem else "Tails" if "yuni" in stem else "Sonic"
    return "Data/Sprites/3K_Players/" + actor + ".gif"


class Pack:
    def __init__(self, archive):
        self.archive = archive
        self.objects = {}
        self.files = {}
        self.sums = {}

    def sha(self, path):
        if path not in self.sums:
            self.sums[path] = digest(path)
        return self.sums[path]

    def add(self, group, name, target, base_group=None, base_path=None, source=None):
        target_sha = self.sha(target)
        identity = "\n".join((base_group or "", base_path or "", target_sha))
        key = hashlib.sha256(identity.encode()).hexdigest()
        self.files.setdefault(group, {})[name] = key
        if key in self.objects:
            return
        obj = {"size": target.stat().st_size, "sha256": target_sha}
        if source is None:
            if not self.archive:
                raise ValueError(name)
            self.archive.write(target, "new/" + key, compress_type=ZIP_DEFLATED)
            obj["kind"] = "new"
        else:
            source_sha = self.sha(source)
            obj.update(base=base_group, source=base_path, source_sha256=source_sha)
            if source_sha == target_sha:
                obj["kind"] = "copy"
            else:
                patch = make_patch(source, target)
                self.archive.writestr("delta/" + key + ".bsdiff", patch)
                obj.update(kind="bsdiff", patch_sha256=hashlib.sha256(patch).hexdigest())
        self.objects[key] = obj


def make_release(game, edits, extractor, output):
    raw = game.resolve() / "image/x64/raw"
    output = output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    if output.exists():
        raise FileExistsError(output)
    with TemporaryDirectory(prefix=".package-", dir=output.parent) as temp:
        work = Path(temp)
        finished = work / output.name
        archive_sums = {}
        with ZipFile(finished, "x", ZIP_STORED, allowZip64=True) as archive:
            pack = Pack(archive)
            for group, engine in ARCHIVES.items():
                folder = edits / "Origins" / f"GangZi&Everys_Origins_{group}_Preview"
                data = folder / "resources" / engine
                loose = [f.relative_to(data).as_posix() for f in data.rglob("*") if f.is_file()]
                aliases = {template(group, n) for n in loose if n.endswith((".gif", ".ani"))}
                retail = raw / "retro" / (engine + ".rsdk")
                archive_sums[group] = digest(retail)
                decoded = work / group
                extract(extractor.resolve(), retail, sorted(set(loose) | aliases), decoded)
                prefix = "Origins/" + folder.name + "/"
                for name in sorted(loose):
                    basis = name if (decoded / name).is_file() else template(group, name)
                    pack.add(group, prefix + f"resources/{engine}/" + name, data / name, group, basis, decoded / basis)
                shared = folder / "resources/raw"
                for f in sorted(shared.rglob("*")):
                    if f.is_file():
                        name = f.relative_to(shared).as_posix()
                        pack.add(group, prefix + "resources/raw/" + name, f, "raw", name, raw / name)
                # Only runtime and project-written offline costume tools enter this list.
                descriptor = Path(__file__).resolve().parents[1] / "development/mods" / group / "mod.ini"
                pack.add(group, prefix + "mod.ini", descriptor)
                project_files = [*sorted(folder.glob("Everys*.dll")),
                                 *sorted((folder / "licenses").glob("*.txt")), *sorted((folder / "tools").glob("prepare_*_hina_costume_text.py"))]
                if group == "CD":
                    project_files.append(folder / "art/ZoneFans.bmp")
                for f in project_files:
                    pack.add(group, prefix + f.relative_to(folder).as_posix(), f)
                print(f"{group} {len(pack.files[group])} files", flush=True)
            gg = edits / "GameGear/GameGear_KO_Local"
            records = json.loads((gg / "manifest.json").read_bytes())
            for tag, row in sorted(records.items()):
                rel = "bindata/" + tag + ".bin"
                check_file(raw / rel, row["stock_container_sha256"])
                check_file(gg / rel, row["edited_container_sha256"])
                pack.add("GameGear", "GameGear/" + rel, gg / rel, "raw", rel, raw / rel)
            for name in ("Apply.cmd", "Restore.cmd", "Install-GameGearCatalog.ps1", "manifest.json"):
                pack.add("GameGear", "GameGear/" + name, gg / name)
            manifest = {"format": 1, "version": RELEASE_VERSION, "steam_app": "1794960", "archives": archive_sums,
                        "objects": pack.objects, "files": pack.files}
            archive.writestr("manifest.json", json_bytes(manifest), compress_type=ZIP_DEFLATED)
        finished.rename(output)
    print(output.name, output.stat().st_size, dict(Counter(o["kind"] for o in pack.objects.values())), flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for label in ("game", "edits", "extractor", "output"):
        parser.add_argument("--" + label, type=Path, required=True)
    args = parser.parse_args()
    make_release(args.game, args.edits, args.extractor, args.output)
