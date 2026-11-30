"""Prepare an offline Sonic 1 hanbok script tree from the user's upstream copy."""
import argparse
from hashlib import sha256
import os
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile, BadZipFile


REVISION = "90756b71106c7200e96c2e007b88254fa20f2fae"
ZIP_SHA = "00fe6f71ebad60bd84599eb8abd1ef6efc658f3f5f0328f9a36e8aadd77b450e"
TREE_SHA = "f496fe6f1ed249c6b1551924eef984055d86205a41ac69a3655574db7187482e"
PLAYER = "Players/PlayerObject.txt"
PLAYER_SHA = "3dcb7c2542c38bb1d000f3d22d732d45fbb3ec617f9a273fe5c93f593f156bf2"
PATCHED_SHA = "ddd4bd80254657dfd7999489b636a0046f4e73a0604b14c930d34eb2890f5f31"
TRIGGERS = {
    "Title/Logo.txt": "76e628e1c5ff583883e9a37b1ea885d407a89e5d1ab9b77b4630a2c5af230f23",
    "Global/SmokePuff.txt": "558c6e3d4eb2952cf15d639105ebd0e7ec27c6bddcb1ecb5518e6ea6baeb9d36",
}


def crlf(data):
    return data.replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")


def checked_sources(source):
    if source.is_dir():
        files = {p.relative_to(source).as_posix(): p.read_bytes()
                 for p in source.rglob("*.txt") if p.is_file()}
    else:
        with source.open("rb") as handle:
            digest = sha256()
            for chunk in iter(lambda: handle.read(256 * 1024), b""):
                digest.update(chunk)
            if digest.hexdigest() != ZIP_SHA:
                raise ValueError(f"이 ZIP의 SHA-256이 고정 리비전 {REVISION}와 다릅니다.")
            handle.seek(0)
            with ZipFile(handle) as archive:
                root = f"RSDKv4-Script-Decompilation-{REVISION}/Sonic 1/Scripts/"
                files = {n[len(root):]: archive.read(n) for n in archive.namelist()
                         if n.startswith(root) and n.endswith(".txt")}
    if len(files) != 288 or PLAYER not in files:
        raise ValueError("고정 버전의 Sonic 1/Scripts 폴더 또는 ZIP을 지정하세요. 원본 TXT 288개가 필요합니다.")
    # Git checkouts can use LF. Restore the archive's CRLF before validating
    # the tree so the 287 unmodified outputs exactly match the original ZIP.
    files = {name: crlf(data) for name, data in files.items()}
    if sha256(files[PLAYER]).hexdigest() != PLAYER_SHA:
        raise ValueError("Players/PlayerObject.txt가 지정된 원본 버전과 다릅니다.")
    digest = sha256()
    for name, data in sorted(files.items()):
        digest.update(name.encode("utf-8") + b"\0" + sha256(data).digest())
    if digest.hexdigest() != TREE_SHA:
        raise ValueError("원본 스크립트 트리의 경로 또는 파일 내용이 고정 버전과 다릅니다.")
    return files


def patched_player(raw):
    def guard(body):
        return "#platform: USE_ORIGINS\n" + body + "\n#endplatform\n"

    # Match the four source insertions used in the S2 costume switch. S1
    # normalizes the Amy/Tails pair to Amy before the initial ANI load.
    edits = [
        ("// All these below are declared but unused\n", guard("private value HinaHanbokActive = 0"), False),
        ('\t\t\tLoadAnimation("Amy.ani")\n',
         '\t\t\tHinaHanbokActive = false\n\t\t\tLoadAnimation("SuperAmy.ani")\n', False),
        ("\t\tplayer[currentPlayer].state = Player_State_Transform\n",
         guard("\t\tif currentPlayer == SLOT_PLAYER1\n"
               "\t\t\tif stage.playerListPos == PLAYER_AMY_A\n"
               '\t\t\t\tLoadAnimation("SuperAmy.ani")\n'
               "\t\t\t\tHinaHanbokActive = true\n\t\t\tend if\n\t\tend if"), False),
        ("\tCallFunction(Player_HandleSuperForm)\n",
         guard("\tif HinaHanbokActive == true\n"
               "\t\tif player.entityPos == SLOT_PLAYER1\n"
               "\t\t\tif Player_superState != SUPERSTATE_SUPER\n"
               '\t\t\t\tLoadAnimation("Amy.ani")\n'
               "\t\t\t\tHinaHanbokActive = false\n\t\t\tend if\n\t\tend if\n\tend if"), True),
    ]
    original = raw.replace(b"\r\n", b"\n").decode("utf-8")
    text = original
    for anchor, addition, after in edits:
        if text.count(anchor) != 1:
            raise ValueError("원본 PlayerObject의 변경 위치가 일치하지 않습니다.")
        text = text.replace(anchor, anchor + addition if after else addition + anchor)
    restored = text
    for _, addition, _ in edits:
        if restored.count(addition) != 1:
            raise ValueError("한복 전환 변경 내용을 검증하지 못했습니다.")
        restored = restored.replace(addition, "")
    result = crlf(text.encode("utf-8"))
    if restored != original or sha256(result).hexdigest() != PATCHED_SHA:
        raise ValueError("수정한 PlayerObject의 검증 해시가 일치하지 않습니다.")
    return result


def write_checked(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("xb") as dest:
        dest.write(content)
    if path.read_bytes() != content:
        raise OSError(f"생성된 파일이 검증된 내용과 다릅니다. {path}")


def prepare(source, output):
    source = Path(source).resolve(strict=True)
    output = Path(output).absolute()
    if os.path.lexists(output):
        raise FileExistsError(f"출력 경로가 이미 있습니다. 새 폴더 이름을 지정하세요. {output}")
    if source.is_dir() and output.resolve().is_relative_to(source):
        raise ValueError("원본 Scripts 폴더 바깥의 새 출력 경로를 지정하세요.")
    files = checked_sources(source)
    files[PLAYER] = patched_player(files[PLAYER])
    output.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=output.parent) as tmp:
        tree = Path(tmp) / "complete"
        for name, data in files.items():
            write_checked(tree / "Game/Sonic1u/Scripts" / name, data)
        for name, expected in TRIGGERS.items():
            content = files[name]
            if sha256(content).hexdigest() != expected:
                raise ValueError(f"모드 트리거가 원본과 다릅니다. {name}")
            write_checked(tree / "Mod/resources/Sonic1u/Data/Scripts" / name, content)
        # Game and Mod become visible together. Windows rename already
        # rejects every existing destination. POSIX replace requires an
        # empty directory that this invocation exclusively reserved.
        if os.name == "nt":
            tree.rename(output)
        else:
            output.mkdir()
            try:
                os.replace(tree, output)
            except OSError:
                if not any(output.iterdir()):
                    output.rmdir()
                raise
    return output


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="고정 버전의 소닉 1 원본에서 히나 한복 스크립트를 새 폴더에 준비합니다.")
    parser.add_argument("--source", type=Path, required=True, help="원본 ZIP 또는 Sonic 1/Scripts 폴더")
    parser.add_argument("--output", type=Path, required=True, help="새로 만들 출력 폴더")
    args = parser.parse_args()
    try:
        path = prepare(args.source, args.output)
    except (OSError, ValueError, BadZipFile) as error:
        parser.exit(1, f"{error}\n")
    print(f"{path}\nGame · 기본 스크립트 288개\nMod · 원본 트리거 2개\nPlayerObject SHA-256 {PATCHED_SHA}")
