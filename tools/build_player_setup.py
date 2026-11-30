"""Build the self-contained Windows x64 player UI. Run with CPython 3.12 and PyInstaller 6.17.0."""

import argparse
import importlib.metadata
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile

from apply_patch import check_file
from player_downloads import LOADER_ARCHIVE_HASH, LOADER_HASH, LOADER_URL, fetch
from player_portable import PATCH_FILENAME, STEAM_PATCH_HASH

ROOT = Path(__file__).resolve().parents[1]
NAME = "Gangzi-Origins-v1.0.0-Setup"


BUNDLE_NAME = "GangziOrigins_Steam_v1.0.0_GitHub"


def package_steam(folder, patch, output):
    destination = output / (BUNDLE_NAME + ".zip")
    if destination.exists():
        raise FileExistsError(destination)
    with TemporaryDirectory(prefix=".zip-", dir=output) as temp:
        staged = Path(temp) / destination.name
        with ZipFile(staged, "x", ZIP_DEFLATED, compresslevel=6) as archive:
            for file in sorted(folder.rglob("*")):
                if file.is_file():
                    archive.write(
                        file, BUNDLE_NAME + "/" + file.relative_to(folder).as_posix()
                    )
            archive.write(
                patch, BUNDLE_NAME + "/" + PATCH_FILENAME, compress_type=ZIP_STORED
            )
            archive.write(
                ROOT / "docs/STEAM_README_KO.txt", BUNDLE_NAME + "/README_KO.txt"
            )
            archive.write(ROOT / "NOTICE.md", BUNDLE_NAME + "/NOTICE.md")
        staged.rename(destination)
    return destination


def build(output, archive, steam_patch=None):
    if (
        sys.platform != "win32"
        or sys.version_info[:2] != (3, 12)
        or sys.maxsize <= 2**32
    ):
        raise SystemExit("Windows x64 CPython 3.12 is required for the build.")
    if importlib.metadata.version("pyinstaller") != "6.17.0":
        raise ValueError("Use PyInstaller 6.17.0.")
    name = "GangziOrigins" if steam_patch else NAME
    if steam_patch:
        check_file(steam_patch, STEAM_PATCH_HASH)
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
                "--onedir" if steam_patch else "--onefile",
                "--windowed",
                "--noupx",
                "--name",
                name,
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
                str(
                    ROOT
                    / "tools"
                    / ("steam_launcher.py" if steam_patch else "player_setup.py")
                ),
            ],
            check=True,
        )
        if steam_patch:
            return package_steam(work / "dist" / name, steam_patch, output)
        return shutil.copyfile(
            work / "dist" / (name + ".exe"), output / (name + ".exe")
        )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--output", type=Path, required=True)
    p.add_argument("--loader-archive", type=Path)
    p.add_argument(
        "--steam-patch",
        type=Path,
        help="Build the offline Steam player ZIP with these version 2 patch data.",
    )
    args = p.parse_args()
    print(build(args.output.resolve(), args.loader_archive, args.steam_patch))
