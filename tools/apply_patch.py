"""Materialize Sonic Origins mod folders from purchased files and a Gangzi Origins patch."""
import argparse
import hashlib
import json
import re
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from zipfile import BadZipFile, ZipFile

from patch_format import RELEASE_VERSION, digest, restore_patch


ARCHIVES = {"S1": "Sonic1u", "CD": "SonicCDu", "S2": "Sonic2u", "S3K": "Sonic3ku"}
HERE = Path(__file__).resolve().parent
RELEASE_FOLDER = f"Gangzi-Origins-v{RELEASE_VERSION}"
PATCH_NAME = f"{RELEASE_FOLDER}.gopatch"


def member_path(name):
    parts = PurePosixPath(name).parts
    if not parts or any(part in (".", "..", "/") or ":" in part or "\\" in part for part in parts):
        raise ValueError(f"잘못된 패치 경로 {name!r}")
    return Path(*parts)


def extract(exe, archive, names, target):
    target.mkdir()
    listing = target.parent / (target.name + "-files.txt")
    listing.write_text("\n".join(sorted(set(names))) + "\n", encoding="utf-8")
    subprocess.run([str(exe), str(archive), str(listing), str(target)], check=True,
                   creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))


def read_retail_ranges(archive, ranges, names, target):
    total = archive.stat().st_size
    with archive.open("rb") as source:
        for name in sorted(set(names)):
            offset, length = ranges[name]
            if not isinstance(offset, int) or not isinstance(length, int) or min(offset, length) < 0 or offset + length > total:
                raise ValueError(f"원본 파일 범위를 확인하세요. {name}")
            dest = target / member_path(name)
            dest.parent.mkdir(parents=True, exist_ok=True)
            source.seek(offset)
            with dest.open("xb") as dst:
                remaining = length
                while remaining:
                    block = source.read(min(remaining, 1024 * 1024))
                    if not block:
                        raise ValueError(f"원본 파일이 중간에 끝났습니다. {name}")
                    dst.write(block)
                    remaining -= len(block)


def check_file(path, expected):
    if not path.is_file() or digest(path) != expected:
        raise ValueError(f"파일 판본 또는 SHA-256이 일치하지 않습니다. {path}")


def materialize(patch_path, game, extractor, output, selection, *, progress=None,
                retail_overrides=None, installed_outputs=None):
    game, output = game.resolve(), output.resolve()
    raw = game / "image/x64/raw"
    if not raw.is_dir():
        raise ValueError("SonicOrigins의 image 폴더가 들어 있는 Steam 게임 폴더를 선택하세요.")
    if output == game or game in output.parents or output.exists():
        raise ValueError("게임 폴더 밖에 아직 존재하지 않는 출력 폴더를 지정하세요.")
    output.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(patch_path) as pack, TemporaryDirectory(prefix=".gangzi-", dir=output.parent) as temp:
        manifest = json.loads(pack.read("manifest.json"))
        if manifest["format"] not in (1, 2) or manifest["version"] not in {RELEASE_VERSION, "v385"}:
            raise ValueError(f"지원하는 패치 버전은 {RELEASE_VERSION}과 v385입니다.")
        work = Path(temp)
        result = work / "result"
        result.mkdir()
        selected = selection or list(manifest["files"])
        if not set(selected) <= manifest["files"].keys():
            raise ValueError("지원하지 않는 작품입니다.")
        files = [(name, obj) for group in selected for name, obj in manifest["files"][group].items()]
        ids = set(obj for _, obj in files)
        if any(not re.fullmatch(r"[0-9a-f]{64}", key) for key in ids):
            raise ValueError("패치의 파일 식별자가 잘못되었습니다.")
        bases = {"raw": raw}
        needed = {g for g in selected if g in ARCHIVES}
        if needed and manifest["format"] == 1 and (not extractor or not extractor.is_file()):
            raise ValueError("RSDKv5UExtract v1.4의 RSDKv5Extract.exe를 지정하세요.")
        for g in sorted(needed):
            if progress:
                progress(f"{g} 정품 데이터를 확인하고 있습니다.")
            arc = raw / "retro" / (ARCHIVES[g] + ".rsdk")
            check_file(arc, manifest["archives"][g])
            names = [ob["source"] for key in ids for ob in [manifest["objects"][key]] if ob.get("base") == g]
            bases[g] = work / g
            if manifest["format"] == 2:
                read_retail_ranges(arc, manifest["slices"][g], names, bases[g])
            else:
                extract(extractor.resolve(), arc, names, bases[g])
        cache = work / "cache"
        cache.mkdir()
        checked = set()
        for index, (name, key) in enumerate(files, 1):
            if progress and (index == 1 or index % 10 == 0 or index == len(files)):
                progress(f"모드 파일을 준비하고 있습니다. {index} / {len(files)}")
            obj = manifest["objects"][key]
            dest = result / member_path(name)
            dest.parent.mkdir(parents=True, exist_ok=True)
            if key not in checked:
                saved = cache / key
                existing = (installed_outputs or {}).get(key)
                if existing is not None:
                    check_file(existing, obj["sha256"])
                    shutil.copyfile(existing, saved)
                elif "source" in obj:
                    base = bases[obj["base"]] / member_path(obj["source"])
                    if obj["base"] == "raw":
                        base = (retail_overrides or {}).get(obj["source"], base)
                    check_file(base, obj["source_sha256"])
                    if obj["kind"] == "copy":
                        shutil.copyfile(base, saved)
                    else:
                        data = pack.read("delta/" + key + ".bsdiff")
                        if hashlib.sha256(data).hexdigest() != obj["patch_sha256"]:
                            raise ValueError("패치 데이터가 손상되었습니다.")
                        restore_patch(base, data, saved, obj["size"])
                else:
                    with pack.open("new/" + key) as src, saved.open("xb") as out:
                        shutil.copyfileobj(src, out)
                if saved.stat().st_size != obj["size"]:
                    raise ValueError(f"복원한 크기가 다릅니다. {name}")
                check_file(saved, obj["sha256"])
                checked.add(key)
            shutil.copyfile(cache / key, dest)
        # On Windows rename fails if another run has already created this destination.
        if output.exists():
            raise FileExistsError(output)
        result.rename(output)
    print(f"{len(files)}개 파일을 확인했습니다. {output}")
    return len(files)


def main():
    parser = argparse.ArgumentParser(description=f"정품 Steam 데이터로 {RELEASE_VERSION} 모드 폴더를 만듭니다.")
    parser.add_argument("--patch", type=Path, default=HERE / PATCH_NAME)
    parser.add_argument("--game", type=Path, help="Steam의 SonicOrigins 폴더")
    parser.add_argument("--extractor", type=Path, help="RSDKv5UExtract v1.4의 RSDKv5Extract.exe")
    parser.add_argument("--output", type=Path, help="게임 폴더 밖의 새 출력 경로")
    parser.add_argument("--only", nargs="+", choices=[*ARCHIVES, "GameGear"])
    args = parser.parse_args()
    if not any([args.game, args.output, args.extractor, args.only]) and sys.platform == "win32":
        import tkinter as tk
        from tkinter import filedialog
        window = tk.Tk()
        window.withdraw()
        try:
            game = filedialog.askdirectory(title="Steam의 SonicOrigins 폴더 선택")
            exe = game and filedialog.askopenfilename(title="RSDKv5Extract.exe 선택", filetypes=[("RSDKv5Extract", "*.exe")])
            parent = exe and filedialog.askdirectory(title=f"{RELEASE_FOLDER} 폴더를 새로 만들 위치")
        finally:
            window.destroy()
        if not parent:
            return
        args.game, args.extractor, args.output = Path(game), Path(exe), Path(parent) / RELEASE_FOLDER
    if not args.game or not args.output:
        parser.error("--game과 --output을 함께 지정하세요.")
    materialize(args.patch, args.game, args.extractor, args.output, args.only)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, BadZipFile, subprocess.SubprocessError) as error:
        sys.exit(str(error))
