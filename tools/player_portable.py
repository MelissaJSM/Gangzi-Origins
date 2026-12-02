"""Read the local Steam ZIP's payload. This installer path only uses files on disk."""

import json
from zipfile import ZipFile

from apply_patch import ARCHIVES, check_file, member_path
from player_game import EXEC, EXE_HASH, gamegear_sources

PATCH_FILENAME = "patches.zip"
STEAM_PATCH_HASH = "60a60490a46cb677ace072817c5d6c1753935e190670d3010804736cb24b71a1"
HINA_S3K_RESOURCES = {
    "resources/Sonic3ku/Data/Sprites/Everys_Research/HinaFileMenu.gif": "f0c82d486df1c0ca0e6afccf48ef73fbbd2334e0bd0431fcbb5dd0ef4347fb24",
    "resources/Sonic3ku/Data/Sprites/3K_Menu/SaveMenu.bin": "6ff0620a1a860d1f1a31fd0bc33cae6da2e6e46156c75e81298db9480128be10",
    "resources/Sonic3ku/Data/Sprites/Everys_Research/HinaSpheres.gif": "cdfe9ebb64e6da9be9d762b6b9d531f6578dd46cbc0f105ec50f2f9ffb6e3e95",
    "resources/Sonic3ku/Data/Sprites/3K_Special/Amy.bin": "22d557bfa3f153024016d44158a3800dd4692a27217a5c160677be72ccbb263f",
}


def local_patch(folder):
    patch = folder / PATCH_FILENAME
    if not patch.is_file():
        raise ValueError(
            "patches.zip을 찾을 수 없습니다. 받은 ZIP 전체를 새 폴더에 압축 해제한 다음 GangziOrigins.exe를 실행하세요."
        )
    check_file(patch, STEAM_PATCH_HASH)
    return patch


def verify_player_files(root, folder, progress, installed=False):
    progress("동봉한 patches.zip을 확인하고 있습니다.")
    with ZipFile(local_patch(folder)) as pack:
        manifest = json.loads(pack.read("manifest.json"))
    check_file(root / EXEC / "SonicOrigins.exe", EXE_HASH)
    raw = root / "image/x64/raw"
    for group, engine in ARCHIVES.items():
        progress(f"{group} 정품 데이터를 확인하고 있습니다.")
        check_file(raw / "retro" / (engine + ".rsdk"), manifest["archives"][group])
    overrides, ready = gamegear_sources(root, manifest)
    checked = set()
    for key, obj in manifest["objects"].items():
        if obj.get("base") != "raw":
            continue
        name = obj["source"]
        sha = obj["source_sha256"]
        path = overrides.get(name, raw / member_path(name))
        if name.startswith("bindata/") and (installed or key in ready):
            path, sha = raw / member_path(name), obj["sha256"]
        if (path, sha) not in checked:
            check_file(path, sha)
            checked.add((path, sha))
