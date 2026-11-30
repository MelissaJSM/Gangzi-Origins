"""Fetch the published delta and its small reader from their pinned upstream releases."""

import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
from urllib.request import Request, urlopen
from zipfile import ZipFile

from apply_patch import PATCH_NAME, check_file

MANUAL_ZIP = "Gangzi-Origins-v1.0.0-Windows.zip"
ZIP_URL = (
    "https://github.com/MelissaJSM/Gangzi-Origins/releases/download/v1.0.0/"
    + MANUAL_ZIP
)
ZIP_HASH = "91216bcc3e3816b3bc5b35c2125e0fefd2e5c7b8019562f72dfce12548e5eb41"
PATCH_HASH = "c4d27ee52608ab5c68c897481a8fc55dbb07fe637ed00027f4a30e7a3d510fa6"
READER_ARCHIVE = "RSDKv5Extract.7z"
READER_URL = (
    "https://github.com/Axanery/RSDKv5UExtract/releases/download/v1.4/" + READER_ARCHIVE
)
READER_HASH = "0005e9a7bd540e65583af08fd0b6ba116713cc1f7e74515107050cbccdb17c8f"
READER_FILES = {
    "RSDKv5Extract.exe": "ab19a514b8058442c1689a7b1ba1c483067212a85ccfd92070550b431955b382",
    "RSDKv5.dll": "7fb90c6388c8f55fe61a3b3ad9c9df5f19256cf82bb909c2f55f02b6b1ed8679",
}
LOADER_URL = (
    "https://raw.githubusercontent.com/thesupersonic16/HedgeModManager/"
    "0f7e9aa5f8c84f6a891ec9c2c0b58aae58ec62d3/HedgeModManager/Resources/ModLoader/HiteModLoader.zip"
)
LOADER_ARCHIVE_HASH = "7efb83db140014010d6f7bcaf1c20fe64d0fed6ff82ea56a85ec9487b75a5456"
LOADER_HASH = "d0c4005e0d736ec767db43ee332cdfa808c787200684e88a4a38950f273decef"


def fetch(url, dest, expected, progress):
    h = hashlib.sha256()
    try:
        request = Request(url, headers={"User-Agent": "Gangzi-Origins-Setup/1.0.0"})
        with urlopen(request, timeout=60) as response, dest.open("xb") as out:
            count = 0
            previous_mb = -1
            for block in iter(lambda: response.read(1024 * 1024), b""):
                count += len(block)
                h.update(block)
                out.write(block)
                mib = count // (1024 * 1024)
                if previous_mb == -1 or mib >= previous_mb + 4:
                    progress(f"{dest.name} 다운로드 중  ·  {mib} MB")
                    previous_mb = mib
        if h.hexdigest() != expected:
            raise ValueError(f"다운로드한 파일의 SHA-256이 다릅니다. {dest.name}")
    except OSError as exc:
        # Some Windows TLS or proxy configurations are available only to the OS client.
        import os

        native = Path(os.environ.get("SystemRoot", "C:/Windows")) / "System32/curl.exe"
        if sys.platform == "win32" and native.is_file():
            dest.unlink(missing_ok=True)
            progress(f"Windows로 {dest.name} 다운로드 중입니다.")
            proc = subprocess.run(
                [
                    str(native),
                    "--fail",
                    "--location",
                    "--silent",
                    "--show-error",
                    "--proto",
                    "=https",
                    "--proto-redir",
                    "=https",
                    "--connect-timeout",
                    "30",
                    "--retry",
                    "2",
                    "--output",
                    str(dest),
                    url,
                ],
                capture_output=True,
                creationflags=subprocess.CREATE_NO_WINDOW,
            )
            if proc.returncode == 0:
                check_file(dest, expected)
                return
        raise OSError(
            f"{dest.name} 다운로드를 완료하지 못했습니다. 인터넷 연결을 확인한 뒤 다시 실행하세요.\n{exc}"
        ) from exc


def adjacent_or_download(folder, work, name, url, expected, progress):
    candidate = folder / name
    if candidate.is_file():
        check_file(candidate, expected)
        return candidate
    candidate = work / name
    fetch(url, candidate, expected, progress)
    return candidate


def player_inputs(folder, work, progress):
    import os

    progress("공식 릴리스의 패치 파일을 준비하고 있습니다.")
    patch = folder / PATCH_NAME
    if not patch.is_file():
        archive = adjacent_or_download(
            folder, work, MANUAL_ZIP, ZIP_URL, ZIP_HASH, progress
        )
        patch = work / PATCH_NAME
        with ZipFile(archive) as z, z.open(PATCH_NAME) as src, patch.open("xb") as dst:
            shutil.copyfileobj(src, dst, 1024 * 1024)
    check_file(patch, PATCH_HASH)
    progress("정품 데이터를 읽을 도구를 준비하고 있습니다.")
    if all((folder / name).is_file() for name in READER_FILES):
        reader = folder
    else:
        archive = adjacent_or_download(
            folder, work, READER_ARCHIVE, READER_URL, READER_HASH, progress
        )
        reader = work / "reader"
        reader.mkdir()
        tar = Path(os.environ["SystemRoot"]) / "System32/tar.exe"
        if not tar.is_file():
            raise OSError(
                "Windows 기본 도구 tar.exe를 찾을 수 없습니다. 설치 안내의 오프라인 준비 방법을 확인하세요."
            )
        subprocess.run(
            [str(tar), "-xf", str(archive), "-C", str(reader), *READER_FILES],
            check=True,
            creationflags=subprocess.CREATE_NO_WINDOW,
            capture_output=True,
        )
    for name, sha in READER_FILES.items():
        check_file(reader / name, sha)
    return patch, reader / "RSDKv5Extract.exe"


def bundled_loader():
    loader = (
        Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent))
        / "runtime/HiteModLoader.dll"
    )
    check_file(loader, LOADER_HASH)
    return loader
