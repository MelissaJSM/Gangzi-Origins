"""Install and restore version 1.0.0 on a purchased Steam copy, using a reversible journal."""

from contextlib import contextmanager
import ctypes
from ctypes import wintypes
import hashlib
import json
import os
from pathlib import Path
import shutil
from tempfile import NamedTemporaryFile, TemporaryDirectory
from zipfile import ZipFile

from apply_patch import check_file, materialize
from patch_format import digest
from player_downloads import bundled_loader, player_inputs
from player_portable import HINA_S3K_RESOURCES, STEAM_PATCH_HASH, local_patch, verify_player_files
from player_game import (
    CART_IDS,
    CARTS,
    EXEC,
    EXE_HASH,
    PACKS,
    STATE,
    checked_root,
    discover,
    gamegear_sources,
    inside,
    profile,
    require_closed,
)


def file_or_tree(path):
    if not path.exists():
        return None
    if path.is_symlink() or path.is_junction():
        raise ValueError(f"연결된 경로를 확인하세요. {path}")
    if path.is_file():
        return digest(path)
    sha = hashlib.sha256()
    for p in sorted(path.rglob("*")):
        inside(path, p)
        if p.is_symlink() or p.is_junction():
            raise ValueError(f"연결된 경로를 확인하세요. {p}")
        if (
            p.parent == path
            and p.is_file()
            and p.name
            in {"EverysOrigins.log", "EverysOriginsS1.log", "EverysOriginsS2.log"}
        ):
            continue
        rel = p.relative_to(path).as_posix().encode("utf8")
        kind = b"D" if p.is_dir() else bytes.fromhex(digest(p))
        sha.update(len(rel).to_bytes(4, "big") + rel + kind)
    return sha.hexdigest()


@contextmanager
def install_lock():
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.CreateMutexW.argtypes = (wintypes.LPVOID, wintypes.BOOL, wintypes.LPCWSTR)
    k.CreateMutexW.restype = wintypes.HANDLE
    k.WaitForSingleObject.argtypes = (wintypes.HANDLE, wintypes.DWORD)
    k.ReleaseMutex.argtypes = (wintypes.HANDLE,)
    k.CloseHandle.argtypes = (wintypes.HANDLE,)
    h = k.CreateMutexW(None, False, r"Local\GangZi_Everys_GameGear_Drift_372")
    if not h:
        raise ctypes.WinError(ctypes.get_last_error())
    acquired = k.WaitForSingleObject(h, 0) in (0, 0x80)
    try:
        if not acquired:
            raise ValueError("다른 설치 또는 복원이 진행 중입니다.")
        yield
    finally:
        if acquired:
            k.ReleaseMutex(h)
        k.CloseHandle(h)


def write_receipt(state, receipt):
    temp = state / "receipt.next"
    with temp.open("w", encoding="utf8") as f:
        json.dump(receipt, f, ensure_ascii=False, indent=2)
        f.flush()
        os.fsync(f.fileno())
    os.replace(temp, state / "receipt.json")


def load_receipt(root):
    state = inside(root, root / STATE)
    receipt = json.loads((inside(state, state / "receipt.json")).read_bytes())
    if receipt.get("format") != 1 or receipt.get("phase") not in (
        "installing",
        "installed",
        "restoring",
    ):
        raise ValueError("설치 기록을 읽을 수 없습니다. 설치 기록과 백업을 보관하세요.")
    db = inside(root, root / receipt["database"])
    if (
        db.suffix.lower() != ".ini"
        or db == root / EXEC / "cpkredir.ini"
        or state in db.parents
    ):
        raise ValueError("잘못된 모드 프로필 경로입니다.")
    files = {root / EXEC / "dinput8.dll", root / EXEC / "cpkredir.ini", db} | {
        root / CARTS / (n + ".bin") for n in CART_IDS
    }
    folders = {db.parent / v for v in PACKS.values()}
    used = set()
    for row in receipt["rows"]:
        dst = inside(root, root / row["target"])
        if dst in used or dst not in (folders if row["directory"] else files):
            raise ValueError("설치 기록의 대상이 올바르지 않습니다.")
        if row["directory"] and row["before"] is not None:
            raise ValueError("모드 폴더 기록을 확인하세요.")
        used.add(dst)
    return state, receipt


def build_stage(root, temp, restored, cfg, new_cfg, db, new_db, loader):
    state = temp / "install"
    state.mkdir()
    (state / "before").mkdir()
    (state / "after").mkdir()
    receipt = {
        "format": 1,
        "version": "1.0.0",
        "phase": "installing",
        "database": db.relative_to(root).as_posix(),
        "created_db_dir": not db.parent.exists(),
        "rows": [],
    }

    def add(dest, src=None, data=None, directory=False):
        dest = inside(root, dest)
        if directory and dest.exists():
            raise ValueError(
                f"같은 이름의 모드 폴더가 있습니다. 기존 폴더를 먼저 보관하세요.\n{dest}"
            )
        before = file_or_tree(dest)
        if not directory and dest.exists() and not dest.is_file():
            raise ValueError(f"파일 경로를 확인하세요. {dest}")
        i = str(len(receipt["rows"]))
        after = state / "after" / i
        if directory:
            shutil.move(str(src), str(after))
        elif data is not None:
            after.write_bytes(data)
        else:
            shutil.copyfile(src, after)
        target = file_or_tree(after)
        if before == target:
            if not directory:
                after.unlink()
            return
        if before is not None:
            backup = state / "before" / i
            shutil.copyfile(dest, backup)
            check_file(backup, before)
        receipt["rows"].append(
            {
                "target": dest.relative_to(root).as_posix(),
                "before": before,
                "after": target,
                "directory": directory,
            }
        )

    for g, folder in PACKS.items():
        source = restored / "Origins" / ("GangZi&Everys_Origins_" + g + "_Preview")
        add(db.parent / folder, src=source, directory=True)
    gg = restored / "GameGear"
    records = json.loads((gg / "manifest.json").read_bytes())
    if set(records) != set(CART_IDS):
        raise ValueError("게임기어 목록이 일치하지 않습니다.")
    for n, rec in sorted(records.items()):
        dest = inside(root, root / CARTS / (n + ".bin"))
        known = [
            rec["stock_container_sha256"],
            rec["edited_container_sha256"],
            rec.get("previous_container_sha256"),
            *rec.get("additional_previous_container_sha256", []),
        ]
        if digest(dest) not in known:
            raise ValueError(
                f"다른 게임기어 패치가 적용되어 있습니다. {dest.name}의 원본을 확인하세요."
            )
        source = gg / "bindata" / dest.name
        check_file(source, rec["edited_container_sha256"])
        add(dest, src=source)
    add(db, data=new_db)
    if new_cfg is not None:
        add(cfg, data=new_cfg)
    if loader is not None:
        add(loader, src=bundled_loader())
    write_receipt(state, receipt)
    return state, receipt


def replace_file(src, dest, expected_before, expected_after):
    with NamedTemporaryFile(
        dir=dest.parent, prefix=".gangzi-", suffix=".tmp", delete=False
    ) as f:
        stage = Path(f.name)
    try:
        shutil.copyfile(src, stage)
        if digest(stage) != expected_after or file_or_tree(dest) != expected_before:
            raise ValueError(f"작업 중 파일이 변경되었습니다. {dest}")
        os.replace(stage, dest)
    finally:
        stage.unlink(missing_ok=True)


def verify_install(root, receipt):
    for row in receipt["rows"]:
        dest = inside(root, root / row["target"])
        if file_or_tree(dest) != row["after"]:
            raise ValueError(f"설치 후 변경된 파일이 있습니다. {dest}")


def undo(root, progress):
    state, receipt = load_receipt(root)
    items = []
    for i, row in enumerate(receipt["rows"]):
        dst = inside(root, root / row["target"])
        actual = file_or_tree(dst)
        if actual not in (row["before"], row["after"], None):
            raise ValueError(
                f"설치 후 변경된 파일을 발견했습니다. 아래 파일을 별도로 보관하고 설치 당시 상태로 되돌린 뒤 다시 복원하세요.\n{dst}"
            )
        backup = inside(state, state / "before" / str(i))
        if row["before"] is not None:
            check_file(backup, row["before"])
        items.append((i, row, dst, actual, backup))
    receipt["phase"] = "restoring"
    write_receipt(state, receipt)
    for i, row, dst, _, backup in reversed(items):
        actual = file_or_tree(dst)
        if actual == row["before"]:
            continue
        if actual not in (None, row["after"]):
            raise ValueError(f"작업 중 파일이 변경되었습니다. {dst}")
        progress(f"설치 전 상태로 복원 중  ·  {dst.name}")
        if row["before"] is None:
            if row["directory"]:
                hold = inside(state, state / "after" / str(i))
                if hold.exists():
                    raise ValueError(f"모드 보관 경로가 사용 중입니다. {hold}")
                dst.rename(hold)
            else:
                dst.unlink()
        else:
            replace_file(backup, dst, actual, row["before"])
    for _, row, dst, _, _ in items:
        if file_or_tree(dst) != row["before"]:
            raise OSError(f"복원 결과를 확인하세요. {dst}")
    if receipt["created_db_dir"]:
        parent = inside(root, (root / receipt["database"]).parent)
        if parent.is_dir() and not any(parent.iterdir()):
            parent.rmdir()
    with TemporaryDirectory(prefix=".gangzi-finished-", dir=root) as cleanup:
        target = inside(root, Path(cleanup) / "restored")
        state.rename(target)


def apply(root, supplies, progress, portable=False):
    state = inside(root, root / STATE)
    if state.exists():
        _, receipt = load_receipt(root)
        if receipt["phase"] == "installed":
            verify_install(root, receipt)
            if portable:
                if receipt.get("payload") != STEAM_PATCH_HASH:
                    raise ValueError("기존 판이 설치되어 있습니다. 원본 복원 후 패치 설치를 눌러 주세요.")
                folder = (root / receipt["database"]).parent / PACKS["S3K"]
                if any(digest(folder / name) != sha for name, sha in HINA_S3K_RESOURCES.items()):
                    raise ValueError("기존 판이 설치되어 있습니다. 원본 복원 후 패치 설치를 눌러 주세요.")
            return "이미 설치되어 있습니다. Steam에서 Sonic Origins를 실행하세요."
        undo(root, progress)
    check_file(root / EXEC / "SonicOrigins.exe", EXE_HASH)
    cfg, _, db, _, _ = profile(root)
    for parent in {root, cfg.parent, db.parent, root / CARTS}:
        while not parent.exists():
            parent = parent.parent
        with NamedTemporaryFile(dir=parent, prefix=".gangzi-write-"):
            pass
    with TemporaryDirectory(prefix="gangzi-player-") as workspace:
        work = Path(workspace)
        if portable:
            progress("동봉한 patches.zip을 확인하고 있습니다.")
            patch, reader = local_patch(supplies), None
        else:
            patch, reader = player_inputs(supplies, work, progress)
        with ZipFile(patch) as archive:
            manifest = json.loads(archive.read("manifest.json"))
        overrides, installed = gamegear_sources(root, manifest)
        result = work / "mod"
        materialize(
            patch,
            root,
            reader,
            result,
            None,
            progress=progress,
            retail_overrides=overrides,
            installed_outputs=installed,
        )
        require_closed()
        cfg, new_cfg, db, new_db, loader = profile(root)
        with TemporaryDirectory(prefix=".gangzi-prepare-", dir=root) as staging:
            progress("설치 전 파일을 백업하고 모드 폴더를 준비하고 있습니다.")
            prepared, receipt = build_stage(
                root, Path(staging), result, cfg, new_cfg, db, new_db, loader
            )
            require_closed()
            if state.exists():
                raise FileExistsError(state)
            if portable:
                receipt["payload"] = STEAM_PATCH_HASH
                write_receipt(prepared, receipt)
            prepared.rename(state)
        try:
            for i, row in enumerate(receipt["rows"]):
                dst = inside(root, root / row["target"])
                progress(f"적용 중  ·  {dst.name}")
                if file_or_tree(dst) != row["before"]:
                    raise ValueError(f"작업 중 파일이 변경되었습니다. {dst}")
                dst.parent.mkdir(parents=True, exist_ok=True)
                payload = inside(state, state / "after" / str(i))
                if row["directory"]:
                    payload.rename(dst)
                else:
                    replace_file(payload, dst, row["before"], row["after"])
            verify_install(root, receipt)
            receipt["phase"] = "installed"
            write_receipt(state, receipt)
        except Exception:
            undo(root, progress)
            raise
    return "설치가 끝났습니다. Steam에서 Sonic Origins를 실행하세요."


def perform(action, game, supplies, progress, *, portable=False):
    root = checked_root(game)
    with install_lock():
        require_closed()
        if portable and action in ("verify", "launch"):
            receipt = load_receipt(root)[1] if (root / STATE).exists() else None
            if receipt and receipt["phase"] != "installed":
                raise ValueError(
                    "이전 작업이 중단되었습니다. 원본 복원을 마친 뒤 다시 설치하세요."
                )
            if action == "verify":
                _, _, db, _, missing_loader = profile(root)
                if receipt and (missing_loader or db != root / receipt["database"]):
                    raise ValueError(
                        "설치 후 모드 로더나 프로필 경로가 바뀌었습니다. Steam 게임 폴더의 기존 설정을 확인하세요."
                    )
                if receipt and receipt.get("payload") != STEAM_PATCH_HASH:
                    raise ValueError("기존 판이 설치되어 있습니다. 원본 복원 후 패치 설치를 눌러 주세요.")
                verify_player_files(root, supplies, progress, installed=bool(receipt))
                if receipt:
                    verify_install(root, receipt)
                    return "게임 파일과 설치된 v391 패치가 정상입니다."
                return "게임 파일과 patches.zip이 정상입니다. 패치 설치를 누르세요."
            if not receipt:
                raise ValueError("패치 설치를 먼저 마쳐 주세요.")
            steam_game = discover()
            if not steam_game or not root.samefile(steam_game):
                raise ValueError(
                    "Steam 실행 대상과 선택한 폴더가 다릅니다. Steam에서 관리 → 로컬 파일 보기로 게임 폴더를 확인하세요."
                )
            os.startfile("steam://rungameid/1794960")
            return "Steam에 Sonic Origins 실행을 요청했습니다."
        if action == "install":
            return apply(root, supplies, progress, portable=portable)
        if action != "restore":
            raise ValueError(action)
        if not (root / STATE).exists():
            return "이 설치기로 적용한 모드가 없습니다."
        undo(root, progress)
        return "본편 네 작품과 게임기어를 설치 전 상태로 복원했습니다."
