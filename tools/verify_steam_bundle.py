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
from player_game import CARTS, CART_IDS, EXEC, PACKS, STATE, gamegear_sources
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


V391_BUNDLE_HASH = "dc2e64bf4854af83ad5b25589a7076ac2559cd3524fa2559192b581e42bbb8d5"


RESULT_RENDERER = "15889004d7195c4feb0765e6daffb6edd3dc830ee04ddfd6c889881dd2e1e500"

YUNI_FACE = {
    "CD/resources/SonicCDu/Data/Sprites/Players/YuniIdle.gif": "e02d25843fbf9d91e395006d916dd1f0d1fceb7bb909b711f36d1d78926b752b",
    "S1/resources/Sonic1u/Data/Sprites/Everys/Yuni0.gif": "f169536c7b9c3eb0adc52294f7efc0a64df5c5a5986a45c7c412b8608277d440",
    "S1/resources/Sonic1u/Data/Sprites/Everys/Yuni1.gif": "1abfa2087fa107d266a15445ae9f6d56cc250e404c886f27e0bc749e055424f7",
    "S1/resources/Sonic1u/Data/Sprites/Everys/Yuni2.gif": "c728f7fedfafaf05559f07384a220a517ed4298d150ccb27b1e28f3263a7e004",
    "S1/resources/Sonic1u/Data/Sprites/Everys/YuniWing0.gif": "60aa34fefd1e893e59abb835679f1265dd0c5d4bc367d15224f3631206acdbd3",
    "S2/resources/Sonic2u/Data/Sprites/Everys/S2Yuni0.gif": "f169536c7b9c3eb0adc52294f7efc0a64df5c5a5986a45c7c412b8608277d440",
    "S2/resources/Sonic2u/Data/Sprites/Everys/S2Yuni1.gif": "1abfa2087fa107d266a15445ae9f6d56cc250e404c886f27e0bc749e055424f7",
    "S2/resources/Sonic2u/Data/Sprites/Everys/S2Yuni2.gif": "c728f7fedfafaf05559f07384a220a517ed4298d150ccb27b1e28f3263a7e004",
    "S2/resources/Sonic2u/Data/Sprites/Everys/S2YuniWing0.gif": "60aa34fefd1e893e59abb835679f1265dd0c5d4bc367d15224f3631206acdbd3",
    "S3K/resources/Sonic3ku/Data/Sprites/Everys_Research/YuniNormal.gif": "5cd3199c10c94ceb2e96bf8685d9b78814e610e038e573253ea7968cc6fe9cd3"
}

YUNI_FLIGHT = {
    "CD/resources/SonicCDu/Data/Animations/Tails.ani": "b59e636d125f1d54476694f3df06b74ca9f54a6461bc06a5079bf65af4409024",
    "CD/resources/SonicCDu/Data/Sprites/Players/YuniIdle.gif": "e02d25843fbf9d91e395006d916dd1f0d1fceb7bb909b711f36d1d78926b752b",
    "S1/EverysOriginsS1.dll": "733864503d81081dd348c75fa39ee0d14d9103b1f7c5beb52fe2197a1324ac3c",
    "S1/resources/Sonic1u/Data/Sprites/Everys/Yuni1.gif": "1abfa2087fa107d266a15445ae9f6d56cc250e404c886f27e0bc749e055424f7",
    "S1/resources/Sonic1u/Data/Sprites/Everys/YuniWing0.gif": "60aa34fefd1e893e59abb835679f1265dd0c5d4bc367d15224f3631206acdbd3",
    "S2/EverysOriginsS2.dll": "feb28e68857c2675313f86793f3880540b0151b66ba69a357c49b8e82e80f9c7",
    "S2/resources/Sonic2u/Data/Sprites/Everys/S2Yuni1.gif": "1abfa2087fa107d266a15445ae9f6d56cc250e404c886f27e0bc749e055424f7",
    "S2/resources/Sonic2u/Data/Sprites/Everys/S2YuniWing0.gif": "60aa34fefd1e893e59abb835679f1265dd0c5d4bc367d15224f3631206acdbd3",
    "S3K/resources/Sonic3ku/Data/Sprites/Everys_Research/YuniNormal.gif": "5cd3199c10c94ceb2e96bf8685d9b78814e610e038e573253ea7968cc6fe9cd3"
}


def verify(bundle, retail, original_patch=None, legacy_exe=None, legacy_reader=None, previous_bundle=None):
    if original_patch:
        check_file(original_patch, PATCH_HASH)
        with ZipFile(original_patch) as original:
            original_reference = json.loads(original.read("manifest.json"))
    if legacy_exe and (not original_patch or not legacy_reader):
        raise ValueError("Legacy checks also need the legacy reader and original patch")
    with TemporaryDirectory(prefix="gangzi-steam-qa-") as temp:
        work = Path(temp).resolve()
        with ZipFile(bundle) as distribution:
            names = distribution.namelist()
            if len(names) != len(set(names)) or any(
                not key.startswith(BUNDLE_NAME + "/") or ".." in Path(key).parts for key in names
            ):
                raise ValueError("Unexpected ZIP layout")
            # Full extraction also verifies CRCs.
            distribution.extractall(work)
        app = work / BUNDLE_NAME
        exe = app / "GangziOrigins.exe"
        payload = app / "patches.zip"
        check_file(payload, STEAM_PATCH_HASH)
        with ZipFile(payload) as revised:
            reference = json.loads(revised.read("manifest.json"))
        expected_counts = {"S1": 151, "CD": 174, "S2": 162, "S3K": 181, "GameGear": 17}
        if {g: len(f) for g, f in reference["files"].items()} != expected_counts:
            raise AssertionError("Unexpected v392 files")
        if reference["format"] != 2 or reference["version"] != "1.0.0":
            raise AssertionError("Unexpected patch format")
        for name, sha in HINA_S3K_RESOURCES.items():
            key = reference["files"]["S3K"]["Origins/GangZi&Everys_Origins_S3K_Preview/" + name]
            if reference["objects"][key]["sha256"] != sha:
                raise AssertionError(name)
        renderer = reference["files"]["S3K"]["Origins/GangZi&Everys_Origins_S3K_Preview/EverysOrigins.dll"]
        if reference["objects"][renderer]["sha256"] != RESULT_RENDERER:
            raise AssertionError("Incorrect S3K result renderer")
        for path, expected in {**YUNI_FLIGHT, **YUNI_FACE}.items():
            group, relative = path.split("/", 1)
            name = f"Origins/GangZi&Everys_Origins_{group}_Preview/{relative}"
            key = reference["files"][group][name]
            if reference["objects"][key]["sha256"] != expected:
                raise AssertionError(path)
        if "v392" not in (app / "README_KO.txt").read_text(encoding="utf-8-sig"):
            raise AssertionError("Missing v392 guide")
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
        overrides, installed = gamegear_sources(retail, reference)
        if installed:
            raise ValueError("This test requires the original cartridge files or backed-up inputs")
        for rel in sources:
            dst = game / rel
            dst.parent.mkdir(exist_ok=True, parents=True)
            src = retail / rel
            if rel.is_relative_to(raw):
                src = overrides.get(rel.relative_to(raw).as_posix(), src)
            shutil.copyfile(src, dst)
        before = snapshot(game)
        private = work / "appdata"
        if previous_bundle:
            check_file(previous_bundle, V391_BUNDLE_HASH)
            old_folder = work / "v391"
            with ZipFile(previous_bundle) as old:
                old.extractall(old_folder)
            last, = old_folder.glob("*/GangziOrigins.exe")
            with ZipFile(last.parent / "patches.zip") as archive:
                previous = json.loads(archive.read("manifest.json"))
            run(last, "install", game, private)
            check_installed(game, previous)
            legacy_snapshot = snapshot(game)
            for task in ("verify", "install"):
                run(exe, task, game, private, expect_error="원본 복원 후")
                if snapshot(game) != legacy_snapshot:
                    raise AssertionError("Previous installation changed")
            run(exe, "restore", game, private)
            if snapshot(game) != before or (game / STATE).exists():
                raise AssertionError("v391 restoration differs from retail")
        run(exe, "verify", game, private)
        run(exe, "install", game, private)
        counts = check_installed(game, reference)
        if load_receipt(game)[1].get("payload") != STEAM_PATCH_HASH:
            raise AssertionError("v392 payload missing from receipt")
        run(exe, "verify", game, private)
        run(exe, "install", game, private)
        if check_installed(game, reference) != counts:
            raise AssertionError("Repeat install differs")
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
            run(exe, "verify", game, private, expect_error="원본 복원 후")
            check_installed(game, original_reference)
            run(exe, "install", game, private, expect_error="원본 복원 후")
            run(exe, "restore", game, private)
            if snapshot(game) != before or (game / STATE).exists():
                raise AssertionError("Legacy restoration differs from retail")
        return {
            "steam_build": "12197262",
            "revision": "v392",
            "bundle": bundle.name,
            "exe_sha256": digest(exe),
            "package_check": {
                "tested_installer_bundle_sha256": digest(bundle),
                "zip_crc_verified": True,
                "zip_entries": len(names),
            },
            "revised_s3k_resources_sha256": HINA_S3K_RESOURCES,
            "revised_cd_resources_sha256": {
                name.split("_Preview/", 1)[1]: reference["objects"][key]["sha256"]
                for name, key in reference["files"]["CD"].items() if name.endswith("/Players/Amy3.gif")
            },
            "result_renderer_sha256": RESULT_RENDERER,
            "yuni_face_sha256": YUNI_FACE,
            "yuni_flight_sha256": YUNI_FLIGHT,
            "repeat_install": True,
            "v391_safe_refusal_and_restore": bool(previous_bundle),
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
    for flag in ("bundle", "retail", "report"):
        p.add_argument("--" + flag, type=Path, required=True)
    p.add_argument("--previous-bundle", type=Path, help="Also install and restore the published v391 ZIP")
    p.add_argument("--original-patch", type=Path)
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
        args.previous_bundle,
    )
    args.report.write_text(
        json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf8"
    )
    print(json.dumps(report), flush=True)
