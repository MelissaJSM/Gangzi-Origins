"""Build the self-contained Windows x64 player UI. Run with CPython 3.12 and PyInstaller 6.17.0."""

import argparse
import importlib.metadata
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from zipfile import ZipFile

from apply_patch import check_file
from player_downloads import LOADER_ARCHIVE_HASH, LOADER_HASH, LOADER_URL, fetch

ROOT = Path(__file__).resolve().parents[1]
NAME = "Gangzi-Origins-v1.0.0-Setup"


def build(output, archive):
    if (
        sys.platform != "win32"
        or sys.version_info[:2] != (3, 12)
        or sys.maxsize <= 2**32
    ):
        raise SystemExit("Windows x64 CPython 3.12 is required for the build.")
    if importlib.metadata.version("pyinstaller") != "6.17.0":
        raise ValueError("Use PyInstaller 6.17.0.")
    output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="gangzi-setup-build-") as t:
        work = Path(t)
        if archive is None:
            archive = work / "HiteModLoader.zip"
            fetch(LOADER_URL, archive, LOADER_ARCHIVE_HASH, print)
        check_file(archive, LOADER_ARCHIVE_HASH)
        loader = work / "HiteModLoader.dll"
        with (
            ZipFile(archive) as pack,
            pack.open(loader.name) as src,
            loader.open("xb") as dest,
        ):
            shutil.copyfileobj(src, dest)
        check_file(loader, LOADER_HASH)
        notice = work / "NOTICE.txt"
        base = Path(sys.base_prefix)
        pi = importlib.metadata.distribution("pyinstaller")
        license_file = next(
            pi.locate_file(f)
            for f in pi.files
            if str(f).endswith("licenses/COPYING.txt")
        )
        items = [
            ("Gangzi Origins", ROOT / "NOTICE.md"),
            ("HiteModLoader", ROOT / "third_party/HiteModLoader-MIT.txt"),
            ("Microsoft Detours", ROOT / "third_party/Microsoft-Detours-MIT.txt"),
            ("Python", base / "LICENSE.txt"),
            ("Tcl", ROOT / "third_party/Tcl-license.terms"),
            ("Tk", base / "tcl/tk8.6/license.terms"),
            ("PyInstaller", license_file),
        ]
        notice.write_text(
            "\n\n".join(
                name + "\n\n" + file.read_text(encoding="utf-8-sig", errors="replace")
                for name, file in items
            ),
            encoding="utf8",
        )
        # Preserve trust settings from distributions that ship a PEM next to ssl.py.
        tls_data = []
        for pem in sorted((base / "Lib").glob("*.pem")):
            tls_data.extend(["--add-data", str(pem) + ":."])
        version = work / "version.txt"
        version.write_text(
            """VSVersionInfo(ffi=FixedFileInfo(filevers=(1,0,0,0),prodvers=(1,0,0,0),fileType=1),
kids=[StringFileInfo([StringTable('041204b0',[StringStruct('ProductName','Gangzi Origins'),
StringStruct('FileDescription','강지 오리진스 설치 및 복원'),StringStruct('FileVersion','1.0.0'),
StringStruct('ProductVersion','1.0.0')])]),VarFileInfo([VarStruct('Translation',[1042,1200])])])""",
            encoding="utf8",
        )
        subprocess.run(
            [
                sys.executable,
                "-m",
                "PyInstaller",
                "--noconfirm",
                "--clean",
                "--onefile",
                "--windowed",
                "--noupx",
                "--name",
                NAME,
                "--version-file",
                str(version),
                "--distpath",
                str(work / "dist"),
                "--workpath",
                str(work / "build"),
                "--specpath",
                str(work),
                "--add-data",
                str(loader) + ":runtime",
                "--add-data",
                str(notice) + ":runtime",
                *tls_data,
                str(ROOT / "tools/player_setup.py"),
            ],
            check=True,
        )
        shutil.copyfile(work / "dist" / (NAME + ".exe"), output / (NAME + ".exe"))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--output", type=Path, required=True)
    p.add_argument("--loader-archive", type=Path)
    args = p.parse_args()
    build(args.output.resolve(), args.loader_archive)
