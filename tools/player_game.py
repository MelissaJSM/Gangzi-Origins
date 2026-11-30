"""Locate Steam and prepare changes to the game's existing Hedge Mod Manager profile."""

import configparser
import csv
import io
import os
from pathlib import Path
import re
import subprocess
import uuid
import winreg

from apply_patch import ARCHIVES, check_file
from patch_format import digest
from player_downloads import LOADER_HASH

EXEC = Path("build/main/projects/exec")
CARTS = Path("image/x64/raw/bindata")
CART_IDS = (
    "001",
    "002",
    "003",
    "004",
    "005",
    "006",
    "007",
    "008",
    "009",
    "010",
    "011",
    "013",
    "014",
)
STATE = "GangziOrigins-Setup"
EXE_HASH = "22ef3382bb47add9c628acc6939f1c377c828dcd7159527903c54d2f159b3e72"
PACKS = {g: "GangziOrigins-1.0.0-" + g for g in ARCHIVES}


def steam_libraries(roots):
    for steam in roots:
        yield steam
        vdf = steam / "steamapps/libraryfolders.vdf"
        if vdf.is_file():
            try:
                data = vdf.read_text(encoding="utf-8-sig", errors="replace")
            except OSError:
                continue
            for match in re.finditer(
                r'"(?:path|\d+)"\s*"((?:\\.|[^"\\])*)"', data, re.I
            ):
                path = Path(match[1].replace("\\\\", "\\"))
                if path.is_absolute():
                    yield path


def discover():
    locations = []
    for hive, key, value in [
        (winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam", "SteamPath"),
        (winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\WOW6432Node\Valve\Steam", "InstallPath"),
    ]:
        try:
            with winreg.OpenKey(hive, key) as entry:
                locations.append(Path(winreg.QueryValueEx(entry, value)[0]))
        except OSError:
            pass
    locations.append(
        Path(os.environ.get("ProgramFiles(x86)", "C:/Program Files (x86)")) / "Steam"
    )
    for library in dict.fromkeys(steam_libraries(locations)):
        apps = library / "steamapps"
        acf = apps / "appmanifest_1794960.acf"
        name = "SonicOrigins"
        if acf.is_file():
            m = re.search(
                r'"installdir"\s*"([^"]+)"',
                acf.read_text(encoding="utf-8-sig", errors="replace"),
                re.I,
            )
            if m and Path(m[1]).name == m[1]:
                name = m[1]
        game = apps / "common" / name
        if (game / EXEC / "SonicOrigins.exe").is_file() and (game / CARTS).is_dir():
            return game.resolve()
    return None


def checked_root(path):
    if not path or not str(path).strip():
        raise ValueError("Steam의 SonicOrigins 폴더를 선택하세요.")
    root = Path(path).resolve(strict=True)
    if not (root / EXEC / "SonicOrigins.exe").is_file() or not (root / CARTS).is_dir():
        raise ValueError(
            "SonicOrigins 게임 폴더를 선택하세요. Steam의 관리 → 로컬 파일 보기에서 찾을 수 있습니다."
        )
    return root


def inside(root, path):
    path = Path(os.path.abspath(path))
    resolved = path.resolve()
    if not resolved.is_relative_to(root) or resolved == root:
        raise ValueError(f"게임 폴더 안의 일반 경로가 필요합니다. {path}")
    for entry in (path, *path.parents):
        if entry.is_symlink() or entry.is_junction():
            raise ValueError(f"연결된 경로에는 설치할 수 없습니다. {entry}")
        if entry == root:
            break
    return resolved


def require_closed():
    cmd = Path(os.environ["SystemRoot"]) / "System32/tasklist.exe"
    result = subprocess.run(
        [str(cmd), "/FO", "CSV", "/NH"],
        check=True,
        capture_output=True,
        creationflags=subprocess.CREATE_NO_WINDOW,
    )
    names = {
        row[0].casefold()
        for row in csv.reader(
            result.stdout.decode("mbcs", errors="replace").splitlines()
        )
        if row
    }
    if any(
        name in names
        for name in (
            "sonicorigins.exe",
            "hedgemodmanager.exe",
            "hedgemodmanager.ui.exe",
        )
    ):
        raise ValueError("Sonic Origins와 Hedge Mod Manager를 닫은 뒤 다시 시도하세요.")


def read_ini(path):
    parser = configparser.RawConfigParser(delimiters=("=",), strict=False)
    parser.optionxform = str
    encoding = "utf-8"
    if path.is_file():
        raw = path.read_bytes()
        if raw.startswith((b"\xff\xfe", b"\xfe\xff")):
            encoding = "utf-16"
        elif raw.startswith(b"\xef\xbb\xbf"):
            encoding = "utf-8-sig"
        try:
            data = raw.decode(encoding)
        except UnicodeDecodeError:
            encoding = "mbcs"
            data = raw.decode(encoding)
        parser.read_string(data)
    return parser, encoding


def section(ini, name):
    key = next((s for s in ini.sections() if s.casefold() == name.casefold()), None)
    if key is None:
        ini.add_section(name)
        key = name
    return ini[key]


def key_in(row, name):
    return next((k for k in row if k.casefold() == name.casefold()), name)


def get(row, key, default=""):
    return row.get(key_in(row, key), default).strip().strip('"')


def ini_bytes(ini, encoding):
    io_buf = io.StringIO()
    ini.write(io_buf, space_around_delimiters=False)
    return io_buf.getvalue().replace("\n", "\r\n").encode(encoding)


def loader_path(path, exe):
    if path.as_posix().isascii():
        return path.as_posix()
    import ctypes

    parent = path
    while not parent.exists():
        parent = parent.parent
    buf = ctypes.create_unicode_buffer(32768)
    if ctypes.windll.kernel32.GetShortPathNameW(str(parent), buf, len(buf)):
        short = (Path(buf.value) / path.relative_to(parent)).as_posix()
        if short.isascii():
            return short
    relative = Path(os.path.relpath(path, exe)).as_posix()
    return relative if relative.isascii() else path.as_posix()


def profile(root):
    exe = root / EXEC
    cfg = inside(root, exe / "cpkredir.ini")
    ini, enc = read_ini(cfg)
    flags = section(ini, "CPKREDIR")
    pointer = get(flags, "ModsDbIni")
    db = inside(root, exe / (pointer or "mods/ModsDB.ini"))
    if (
        db.suffix.casefold() != ".ini"
        or db == cfg
        or (root / STATE) in db.parents
        or db.parent == exe
        and db.name.casefold() != "modsdb.ini"
    ):
        raise ValueError(f"기존 모드 관리자 프로필을 확인하세요. {db}")
    active_loader = False
    for name in ("dinput8.dll", "d3d11.dll"):
        file = inside(root, exe / name)
        if file.exists() and digest(file) == LOADER_HASH:
            active_loader = True
    loader = inside(root, exe / "dinput8.dll")
    if not active_loader and (loader.exists() or (exe / "d3d11.dll").exists()):
        raise ValueError(
            "기존 로더가 설치되어 있습니다. 기존 설정을 보존하려면 이 설치에서는 릴리스의 수동판을 사용하세요."
        )
    new_cfg = None
    if not pointer or get(flags, "Enabled", "true").casefold() not in (
        "true",
        "1",
        "yes",
    ):
        if not pointer:
            flags[key_in(flags, "ModsDbIni")] = '"' + loader_path(db, exe) + '"'
        flags[key_in(flags, "Enabled")] = "true"
        if not cfg.exists():
            flags["EnableSaveFileRedirection"] = "false"
        new_cfg = ini_bytes(ini, enc)
    db_ini, db_enc = read_ini(db)
    main = section(db_ini, "Main")
    mapping = section(db_ini, "Mods")
    count = int(get(main, "ActiveModCount", "0"))
    if count < 0 or count > 10000:
        raise ValueError("기존 모드 목록의 항목 수를 확인하세요.")
    previous = [get(main, "ActiveMod" + str(i)) for i in range(count)]
    known = {s.casefold() for s in PACKS.values()} | {
        ("GangZi&Everys_Origins_" + g + "_Preview").casefold() for g in ARCHIVES
    }
    retained = [
        k
        for k in previous
        if k and Path(get(mapping, k)).parent.name.casefold() not in known
    ]
    ours = []
    for g, folder in PACKS.items():
        stable = str(
            uuid.uuid5(
                uuid.NAMESPACE_URL, "https://github.com/MelissaJSM/Gangzi-Origins/" + g
            )
        )
        mod = inside(root, db.parent / folder / "mod.ini")
        if (
            get(mapping, stable)
            and Path(get(mapping, stable)).parent.name.casefold() != folder.casefold()
        ):
            raise ValueError(f"기존 모드 식별자가 겹칩니다. {folder}")
        ours.append(stable)
        mapping[key_in(mapping, stable)] = '"' + loader_path(mod, exe) + '"'
    for key in list(main):
        if re.fullmatch(r"ActiveMod\d+", key, re.I):
            del main[key]
    enabled = ours + retained
    main[key_in(main, "ActiveModCount")] = str(len(enabled))
    for i, k in enumerate(enabled):
        main["ActiveMod" + str(i)] = '"' + k + '"'
    return (
        cfg,
        new_cfg,
        db,
        ini_bytes(db_ini, db_enc),
        None if active_loader else loader,
    )


def gamegear_sources(root, manifest):
    overrides = {}
    already = {}
    for rel, key in manifest["files"]["GameGear"].items():
        obj = manifest["objects"][key]
        if obj.get("base") != "raw":
            continue
        source = obj["source"]
        file = inside(root, root / "image/x64/raw" / source)
        if Path(source).parent.as_posix() != "bindata" or file.stem not in CART_IDS:
            raise ValueError("게임기어 패치 목록을 확인하세요.")
        now = digest(file)
        if now == obj["sha256"]:
            already[key] = file
        elif now != obj["source_sha256"]:
            legacy = (
                "GameGear_Drift_v372"
                if file.stem in ("004", "007")
                else "GameGear_Catalog"
            )
            backup = inside(root, root / "EverysBackup" / legacy / file.name)
            check_file(backup, obj["source_sha256"])
            overrides[source] = backup
    return overrides, already
