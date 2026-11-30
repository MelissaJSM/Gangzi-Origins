"""Build patches.zip for the portable launcher from verified v1.0.0 edits and retail data."""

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
from patch_format import RELEASE_VERSION, digest, make_patch
from player_downloads import PATCH_HASH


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


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for flag in ("old-patch", "game", "edits", "output"):
        parser.add_argument("--" + flag, type=Path, required=True)
    args = parser.parse_args()
    build(args.old_patch, args.game, args.edits, args.output)
