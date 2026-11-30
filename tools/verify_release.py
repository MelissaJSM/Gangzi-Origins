"""Verify a public patch against local purchase and edit files, in a disposable directory."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZipFile

from apply_patch import ARCHIVES, materialize
from patch_format import RELEASE_VERSION, digest


def checked(condition, message):
    if not condition:
        raise ValueError(message)


def validate(patch, game, extractor, edits):
    with ZipFile(patch) as archive:
        manifest = json.loads(archive.read("manifest.json"))
        checked(manifest["version"] == RELEASE_VERSION, "릴리스 버전")
        checked(archive.testzip() is None, "ZIP CRC")
    with TemporaryDirectory(prefix="gangzi-validation-") as temp:
        work = Path(temp)
        result = work / "restored"
        n = materialize(patch, game, extractor, result, None)
        counts = {}
        for group in ARCHIVES:
            folder = f"GangZi&Everys_Origins_{group}_Preview"
            source = edits / "Origins" / folder
            restored = result / "Origins" / folder
            # Expected set comes from the edit tree, independently of the patch manifest.
            expected = {f.relative_to(source) for f in source.rglob("*") if f.is_file()
                        and (f.parts[len(source.parts)] in {"resources", "licenses", "tools", "art"}
                             or f.name == "mod.ini" or f.suffix.lower() == ".dll")}
            actual = {f.relative_to(restored) for f in restored.rglob("*") if f.is_file()}
            checked(expected == actual, f"{group} 경로 목록")
            for path in expected:
                reference = source / path
                if path == Path("mod.ini"):
                    reference = Path(__file__).resolve().parents[1] / "development/mods" / group / path
                checked(digest(reference) == digest(restored / path), f"{group} {path}")
            counts[group] = len(actual)
        gg = result / "GameGear"
        reference = edits / "GameGear/GameGear_KO_Local"
        for f in gg.rglob("*"):
            if f.is_file():
                checked(digest(f) == digest(reference / f.relative_to(gg)), f.name)
        target = work / "test-install"
        bindata = Path("image/x64/raw/bindata")
        shutil.copytree(game / bindata, target / bindata)
        originals = {f.name: digest(f) for f in (target / bindata).glob("*.bin")}
        for mode in ("Apply", "Restore"):
            subprocess.run(["powershell.exe", "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "RemoteSigned", "-File",
                            str(gg / "Install-GameGearCatalog.ps1"), "-Action", mode, "-GameRoot", str(target)],
                           check=True, stdout=subprocess.DEVNULL)
            for name, original in originals.items():
                desired = gg / "bindata" / name
                expected = digest(desired) if mode == "Apply" and desired.exists() else original
                checked(digest(target / bindata / name) == expected, f"{mode} {name}")
        # A single corrupt retail input must leave no partially installed output.
        bad = target / bindata / "004.bin"
        with bad.open("r+b") as f:
            value = f.read(1)
            f.seek(0)
            f.write(bytes([value[0] ^ 1]))
        try:
            materialize(patch, target, None, work / "bad", ["GameGear"])
        except ValueError:
            checked(not (work / "bad").exists(), "부분 결과가 남았습니다.")
        else:
            raise ValueError("손상된 원본을 허용했습니다.")
    return {"version": RELEASE_VERSION, "patch_sha256": digest(patch), "patch_bytes": patch.stat().st_size,
            "restored_files": n, "origins_files": counts, "gamegear_patched_containers": 13,
            "gamegear_apply_restore_verified_containers": len(originals),
            "corrupt_source_rejected": True, "archives_sha256": manifest["archives"]}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("patch", "game", "extractor", "edits", "report"):
        parser.add_argument("--" + name, type=Path, required=True)
    args = parser.parse_args()
    data = validate(args.patch.resolve(), args.game.resolve(), args.extractor.resolve(), args.edits.resolve())
    args.report.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(data))
