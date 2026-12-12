"""Build the initial Steam payload or revise it with the four v387 Hina resources."""

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile, ZipInfo

from apply_patch import ARCHIVES, check_file, member_path
from build_release import json_bytes
from patch_format import RELEASE_VERSION, digest, make_patch, restore_patch
from player_downloads import PATCH_HASH


# This optional builder targets the archived v387 data, not the current launcher.
STEAM_PATCH_HASH = "60a60490a46cb677ace072817c5d6c1753935e190670d3010804736cb24b71a1"
HINA_S3K_RESOURCES = {
    "resources/Sonic3ku/Data/Sprites/Everys_Research/HinaFileMenu.gif": "f0c82d486df1c0ca0e6afccf48ef73fbbd2334e0bd0431fcbb5dd0ef4347fb24",
    "resources/Sonic3ku/Data/Sprites/3K_Menu/SaveMenu.bin": "6ff0620a1a860d1f1a31fd0bc33cae6da2e6e46156c75e81298db9480128be10",
    "resources/Sonic3ku/Data/Sprites/Everys_Research/HinaSpheres.gif": "cdfe9ebb64e6da9be9d762b6b9d531f6578dd46cbc0f105ec50f2f9ffb6e3e95",
    "resources/Sonic3ku/Data/Sprites/3K_Special/Amy.bin": "22d557bfa3f153024016d44158a3800dd4692a27217a5c160677be72ccbb263f",
}
BASE_STEAM_PATCH_HASH = "7cfbdb4ff55bf2062648ea26b9af7c4ef9f25c3d248d0371a9476abc7eac2f4d"


def archive_index(source):
    # The supported retail archives have a directory of 24-byte records.
    source.seek(0)
    signature, count = struct.unpack("<6sH", source.read(8))
    if signature not in {b"RSDKv3", b"RSDKv4", b"RSDKv5"}:
        raise ValueError("지원하지 않는 게임 데이터입니다.")
    entries = {}
    header_end = 8 + 24 * count
    total = source.seek(0, 2)
    source.seek(8)
    for _ in range(count):
        key, offset, tagged_size = struct.unpack("<16sII", source.read(24))
        size = tagged_size & 0x7FFFFFFF
        if key in entries or offset < header_end or offset + size > total:
            raise ValueError("게임 데이터의 파일 목록을 확인하세요.")
        entries[key] = offset, size
    return entries


def name_key(name):
    # The directory stores the lowercase path MD5 in four reversed words.
    result = hashlib.md5(name.lower().encode("utf-8"), usedforsecurity=False).digest()
    return b"".join(result[i : i + 4][::-1] for i in range(0, 16, 4))


def entry(name, compression=ZIP_STORED):
    info = ZipInfo(name, date_time=(2026, 11, 30, 0, 0, 0))
    info.compress_type = compression
    return info


def build(old_patch, game, edits, output):
    check_file(old_patch, PATCH_HASH)
    output = output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    if output.exists():
        raise FileExistsError(output)
    with TemporaryDirectory(dir=output.parent, prefix=".steam-patch-") as tmp:
        work = Path(tmp)
        staged = work / "patches.zip"
        with ZipFile(old_patch) as old, ZipFile(staged, "x") as new:
            manifest = json.loads(old.read("manifest.json"))
            if manifest["format"] != 1 or manifest["version"] != RELEASE_VERSION:
                raise ValueError("기존 정식 1.0.0 패치가 필요합니다.")
            slices = {}
            replaced = set()
            for group, engine in ARCHIVES.items():
                retail = game / "image/x64/raw/retro" / (engine + ".rsdk")
                check_file(retail, manifest["archives"][group])
                slices[group] = {}
                with retail.open("rb") as source:
                    index = archive_index(source)
                    for path, key in sorted(manifest["files"][group].items()):
                        obj = manifest["objects"][key]
                        if obj.get("base") != group or key in replaced:
                            continue
                        target = edits / member_path(path)
                        check_file(target, obj["sha256"])
                        basis = obj["source"]
                        offset, length = index[name_key(basis)]
                        slices[group][basis] = [offset, length]
                        source.seek(offset)
                        segment = source.read(length)
                        if len(segment) != length:
                            raise ValueError(basis)
                        sample = work / "retail-input"
                        sample.write_bytes(segment)
                        patch = make_patch(sample, target)
                        new.writestr(entry("delta/" + key + ".bsdiff"), patch)
                        obj.update(
                            kind="bsdiff",
                            source_sha256=hashlib.sha256(segment).hexdigest(),
                            patch_sha256=hashlib.sha256(patch).hexdigest(),
                        )
                        replaced.add(key)
                print(group, len(slices[group]), "retail ranges", flush=True)
            old_deltas = {"delta/" + key + ".bsdiff" for key in replaced}
            for info in old.infolist():
                if info.filename == "manifest.json" or info.filename in old_deltas:
                    continue
                with (
                    old.open(info) as src,
                    new.open(entry(info.filename, info.compress_type), "w") as dst,
                ):
                    shutil.copyfileobj(src, dst, 1024 * 1024)
            manifest.update(format=2, slices=slices)
            new.writestr(entry("manifest.json", ZIP_DEFLATED), json_bytes(manifest))
        staged.rename(output)
    print(output.name, output.stat().st_size, digest(output), flush=True)


def update_hina(base_payload, game, edits, output):
    """Rebuild from the S3K edit tree or installed mod and the paid game's retail archive."""
    check_file(base_payload, BASE_STEAM_PATCH_HASH)
    output = output.resolve()
    if output.exists():
        raise FileExistsError(output)
    output.parent.mkdir(parents=True, exist_ok=True)
    prefix = "Origins/GangZi&Everys_Origins_S3K_Preview/"
    source_folder = edits if (edits / "resources").is_dir() else edits / member_path(prefix)
    with TemporaryDirectory(dir=output.parent) as temp, ZipFile(base_payload) as old:
        work = Path(temp)
        manifest = json.loads(old.read("manifest.json"))
        retail = game / "image/x64/raw/retro/Sonic3ku.rsdk"
        check_file(retail, manifest["archives"]["S3K"])
        staged = work / "patches.zip"
        files = manifest["files"]["S3K"]
        objects = manifest["objects"]
        previous = set()
        deltas = {}
        with retail.open("rb") as raw:
            for name, expected in HINA_S3K_RESOURCES.items():
                path = prefix + name
                target = source_folder / member_path(name)
                check_file(target, expected)
                old_key = files[path]
                obj = objects[old_key]
                basis = obj["source"]
                offset, size = manifest["slices"]["S3K"][basis]
                raw.seek(offset)
                original = work / "source"
                original.write_bytes(raw.read(size))
                check_file(original, obj["source_sha256"])
                delta = make_patch(original, target)
                recovered = work / "reconstructed"
                if recovered.exists():
                    recovered.unlink()
                restore_patch(original, delta, recovered, target.stat().st_size)
                check_file(recovered, expected)
                key = hashlib.sha256(f"S3K\n{basis}\n{expected}".encode()).hexdigest()
                files[path] = key
                objects[key] = dict(
                    obj, sha256=expected, size=target.stat().st_size,
                    patch_sha256=hashlib.sha256(delta).hexdigest(),
                )
                deltas[key] = delta
                previous.add(old_key)
        used = {k for paths in manifest["files"].values() for k in paths.values()}
        redundant = previous - used
        skip = {"manifest.json", *("delta/" + key + ".bsdiff" for key in redundant)}
        for key in redundant:
            del objects[key]
        with ZipFile(staged, "x") as new:
            for info in old.infolist():
                if info.filename in skip:
                    continue
                with old.open(info) as src, new.open(entry(info.filename, info.compress_type), "w") as dst:
                    shutil.copyfileobj(src, dst, 1024 * 1024)
            for key, delta in deltas.items():
                new.writestr(entry("delta/" + key + ".bsdiff"), delta)
            new.writestr(entry("manifest.json", ZIP_DEFLATED), json_bytes(manifest))
        check_file(staged, STEAM_PATCH_HASH)
        staged.rename(output)
    print(output, STEAM_PATCH_HASH, flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--old-patch", type=Path, help="Build the original v1.0.0 Steam payload from its .gopatch and edits.")
    source.add_argument("--base-payload", type=Path, help="Update the original v1.0.0 patches.zip using the v387 edits.")
    for flag in ("game", "edits", "output"):
        parser.add_argument("--" + flag, type=Path, required=True)
    args = parser.parse_args()
    if args.base_payload:
        update_hina(args.base_payload, args.game, args.edits, args.output)
    else:
        build(args.old_patch, args.game, args.edits, args.output)
