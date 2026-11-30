"""Create the Windows release ZIP and a SHA-256 file for its GitHub Release."""
import argparse
import json
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZipInfo, ZIP_STORED, ZIP_DEFLATED

from apply_patch import PATCH_NAME, RELEASE_FOLDER
from patch_format import RELEASE_VERSION, digest


ROOT = Path(__file__).resolve().parents[1]
FILE = f"{RELEASE_FOLDER}-Windows.zip"
REPORT = f"verification-v{RELEASE_VERSION}.json"
GUIDE = f"""강지 오리진스 {RELEASE_VERSION} · 비공식 비영리 팬 모드

Windows Steam판 Sonic Origins Plus와 Python 3.11 이상을 준비하세요.
본편은 RSDKv5UExtract v1.4를 먼저 내려받아 압축을 풉니다.
이 ZIP을 모두 푼 뒤 Apply.cmd를 실행하세요. 정품 파일을 읽어 새 모드 폴더를 만듭니다.
작품별 적용, 게임기어 복원, 히나 한복과 오류 안내는 docs/INSTALL.md에 있습니다.
AI 활용과 권리 안내는 NOTICE.md, 소스와 스프라이트는 아래 저장소에서 확인할 수 있습니다.

https://github.com/MelissaJSM/Gangzi-Origins
"""


def put(archive, name, source=None, data=None):
    info = ZipInfo(name, (2026, 11, 30, 0, 0, 0))
    info.compress_type = ZIP_STORED if name.endswith(".gopatch") else ZIP_DEFLATED
    info.external_attr = 0o100644 << 16
    with archive.open(info, "w") as dest:
        if source:
            with source.open("rb") as f:
                shutil.copyfileobj(f, dest, length=1024*1024)
        else:
            dest.write(data)


def package(patch, output):
    report = json.loads((ROOT / REPORT).read_bytes())
    if report["version"] != RELEASE_VERSION or digest(patch) != report["patch_sha256"]:
        raise ValueError("검증 기록과 패치의 해시가 다릅니다.")
    output.mkdir(parents=True, exist_ok=True)
    target, checksum = output / FILE, output / "SHA256SUMS.txt"
    if target.exists() or checksum.exists():
        raise FileExistsError("릴리스 출력 위치에 같은 이름의 파일이 있습니다.")
    with TemporaryDirectory(dir=output) as temp:
        tmp = Path(temp)
        with ZipFile(tmp / FILE, "w") as archive:
            put(archive, PATCH_NAME, patch)
            for name in ("apply_patch.py", "patch_format.py", "Apply.cmd"):
                data = (ROOT / "tools" / name).read_bytes()
                if name.endswith(".cmd"):
                    data = data.replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
                put(archive, name, data=data)
            put(archive, "START-HERE.txt", data=GUIDE.replace("\n", "\r\n").encode("utf-8-sig"))
            for name in ("docs/INSTALL.md", "NOTICE.md", "LICENSE.md", "third_party/README.md",
                         "third_party/HiteModLoader-MIT.txt", "third_party/Microsoft-Detours-MIT.txt",
                         REPORT):
                put(archive, name, ROOT / name)
        sha = digest(tmp / FILE)
        (tmp / checksum.name).write_text(f"{sha}  {FILE}\n", encoding="ascii")
        (tmp / FILE).rename(target)
        (tmp / checksum.name).rename(checksum)
    print(f"{sha}  {FILE}  {target.stat().st_size} bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--patch", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    package(args.patch, args.output)
