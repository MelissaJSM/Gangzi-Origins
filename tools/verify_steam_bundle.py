"""Test the shipped Steam ZIP against a private copy of the published release's retail inputs."""

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
from unittest.mock import patch
from zipfile import ZipFile

from apply_patch import ARCHIVES, PATCH_NAME, check_file, member_path
from build_player_setup import BUNDLE_NAME
from patch_format import digest
from player_downloads import PATCH_HASH, READER_ARCHIVE, READER_HASH
from player_game import CARTS, CART_IDS, EXEC, PACKS, STATE
from player_install import load_receipt, perform
from player_portable import HINA_S3K_RESOURCES, STEAM_PATCH_HASH


def snapshot(folder):
    return {
        p.relative_to(folder).as_posix(): digest(p)
        for p in folder.rglob("*")
        if p.is_file()
    }


def run(exe, action, game, private, *, expect_error=None):
    env = dict(
        os.environ,
        PATH=str(Path(os.environ["SystemRoot"]) / "System32"),
        LOCALAPPDATA=str(private),
        HTTP_PROXY="http://127.0.0.1:9",
        HTTPS_PROXY="http://127.0.0.1:9",
        NO_PROXY="",
    )
    child = subprocess.run(
        [str(exe), "--" + action, "--game", str(game)],
        env=env,
        check=False,
        timeout=1200,
    )
    log = (private / "GangziOrigins/last-install.log").read_text(encoding="utf8")
    if expect_error:
        if not child.returncode or expect_error not in log:
            raise AssertionError(log[-1500:])
    elif child.returncode:
        raise RuntimeError(log[-1500:])
    print(action, log.strip().splitlines()[-1], flush=True)


def check_installed(game, reference):
    _, receipt = load_receipt(game)
    if receipt["phase"] != "installed":
        raise AssertionError("Incomplete install")
    mods = (game / receipt["database"]).parent
    counts = {}
    for group, subdir in PACKS.items():
        prefix = "Origins/GangZi&Everys_Origins_" + group + "_Preview/"
        expected = {
            name.removeprefix(prefix): reference["objects"][key]["sha256"]
            for name, key in reference["files"][group].items()
        }
        if snapshot(mods / subdir) != expected:
            raise AssertionError(group)
        counts[group] = len(expected)
    for tag in CART_IDS:
        name = tag + ".bin"
        key = reference["files"]["GameGear"]["GameGear/bindata/" + name]
        check_file(game / CARTS / name, reference["objects"][key]["sha256"])
    return counts


def verify(bundle, retail, original_patch, legacy_exe=None, legacy_reader=None):
    check_file(original_patch, PATCH_HASH)
    with ZipFile(original_patch) as original:
        original_reference = json.loads(original.read("manifest.json"))
    with TemporaryDirectory(prefix="gangzi-steam-qa-") as temp:
        work = Path(temp).resolve()
        with ZipFile(bundle) as distribution:
            distribution.extractall(work)
        app = work / BUNDLE_NAME
        exe = app / "GangziOrigins.exe"
        payload = app / "patches.zip"
        check_file(payload, STEAM_PATCH_HASH)
        with ZipFile(payload) as revised:
            reference = json.loads(revised.read("manifest.json"))
        changed = {
            "Origins/GangZi&Everys_Origins_S3K_Preview/" + name: sha
            for name, sha in HINA_S3K_RESOURCES.items()
        }
        if original_reference["files"].keys() != reference["files"].keys():
            raise AssertionError("Unexpected series list")
        for group, old_files in original_reference["files"].items():
            revised_files = reference["files"][group]
            if old_files.keys() != revised_files.keys():
                raise AssertionError(group)
            for name, key in old_files.items():
                expected = changed.get(name, original_reference["objects"][key]["sha256"])
                if reference["objects"][revised_files[name]]["sha256"] != expected:
                    raise AssertionError(name)
        if not (
            exe.is_file()
            and (app / "_internal").is_dir()
            and (app / "README_KO.txt").is_file()
        ):
            raise AssertionError("Incomplete ZIP")
        game = work / "별도 Steam 라이브러리/steamapps/common/SonicOrigins"
        raw = Path("image/x64/raw")
        sources = {
            EXEC / "SonicOrigins.exe",
            *(raw / "retro" / (n + ".rsdk") for n in ARCHIVES.values()),
        }
        for obj in reference["objects"].values():
            if obj.get("base") == "raw":
                sources.add(raw / member_path(obj["source"]))
        sources.update(
            cart.relative_to(retail) for cart in (retail / CARTS).glob("*.bin")
        )
        for rel in sources:
            dst = game / rel
            dst.parent.mkdir(exist_ok=True, parents=True)
            shutil.copyfile(retail / rel, dst)
        before = snapshot(game)
        private = work / "appdata"
        run(exe, "verify", game, private)
        run(exe, "install", game, private)
        counts = check_installed(game, reference)
        run(exe, "verify", game, private)
        run(exe, "install", game, private)
        # The Steam client owns the real library. Capture the launch request without starting a personal game.
        with (
            patch("player_install.discover", return_value=game),
            patch("player_install.os.startfile") as launch,
        ):
            perform("launch", game, app, lambda _: None, portable=True)
            launch.assert_called_once_with("steam://rungameid/1794960")
        aside = app / "qa-held.zip"
        payload.rename(aside)
        run(exe, "restore", game, private)
        run(exe, "install", game, private, expect_error="ZIP 전체")
        if snapshot(game) != before or (game / STATE).exists():
            raise AssertionError("Restore differs from retail")
        aside.rename(payload)
        if legacy_exe:
            check_file(legacy_reader, READER_HASH)
            old = work / "old"
            old.mkdir()
            shutil.copyfile(legacy_exe, old / legacy_exe.name)
            shutil.copyfile(original_patch, old / PATCH_NAME)
            shutil.copyfile(legacy_reader, old / READER_ARCHIVE)
            run(old / legacy_exe.name, "install", game, private)
            run(exe, "verify", game, private)
            check_installed(game, original_reference)
            run(exe, "install", game, private, expect_error="원본 복원 후")
            run(exe, "restore", game, private)
            if snapshot(game) != before or (game / STATE).exists():
                raise AssertionError("Legacy restoration differs from retail")
        return {
            "steam_build": "12197262",
            "bundle": bundle.name,
            "bytes": bundle.stat().st_size,
            "sha256": digest(bundle),
            "patch_sha256": STEAM_PATCH_HASH,
            "offline_install": True,
            "external_python_on_path": False,
            "mod_files_checked": counts,
            "cartridges_checked": len(CART_IDS),
            "retail_files_restored": len(before),
            "offline_restore_without_payload": True,
            "missing_payload_stopped_install": True,
            "steam_launch_uri_checked": True,
            "legacy_receipt_verify_and_restore": bool(legacy_exe),
        }


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for flag in ("bundle", "retail", "original-patch", "report"):
        p.add_argument("--" + flag, type=Path, required=True)
    p.add_argument("--legacy-exe", type=Path)
    p.add_argument("--legacy-reader", type=Path)
    args = p.parse_args()
    if bool(args.legacy_exe) != bool(args.legacy_reader):
        p.error("Provide both --legacy-exe and --legacy-reader")
    report = verify(
        args.bundle,
        args.retail,
        args.original_patch,
        args.legacy_exe,
        args.legacy_reader,
    )
    args.report.write_text(
        json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf8"
    )
    print(json.dumps(report), flush=True)
