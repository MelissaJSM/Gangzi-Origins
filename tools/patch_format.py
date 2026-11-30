"""Read and write BSDIFF40 patches with byte differences relative to the retail file."""
import bz2
import hashlib
from pathlib import Path


RELEASE_VERSION = "1.0.0"


def digest(path: Path) -> str:
    with path.open("rb") as source:
        return hashlib.file_digest(source, "sha256").hexdigest()


def integer(value):
    packed = bytearray(abs(value).to_bytes(8, "little"))
    if value < 0:
        packed[7] |= 128
    return bytes(packed)


def read_integer(data):
    unsigned = int.from_bytes(data, "little")
    magnitude = unsigned & ((1 << 63) - 1)
    return -magnitude if unsigned >> 63 else magnitude


BLOCK = 256 * 1024


def make_patch(original, edited):
    """One BSDIFF control record. Store aligned differences and any appended tail."""
    common = min(original.stat().st_size, edited.stat().st_size)
    target_size = edited.stat().st_size
    control = bz2.compress(integer(common) + integer(target_size - common) + integer(0))
    diff_zip = bz2.BZ2Compressor(1)
    segments = []
    with original.open("rb") as old, edited.open("rb") as new:
        todo = common
        while todo:
            n = min(todo, BLOCK)
            before, after = old.read(n), new.read(n)
            if before == after:
                differences = bytes(n)
            else:
                differences = bytes((a - b) & 255 for a, b in zip(after, before))
            segments.append(diff_zip.compress(differences))
            todo -= n
        segments.append(diff_zip.flush())
        extra = bz2.compress(new.read(), compresslevel=1)
    body = b"".join(segments)
    return b"BSDIFF40" + integer(len(control)) + integer(len(body)) + integer(target_size) + control + body + extra


def restore_patch(original, patch, output, target_size):
    """Apply this release's single-record BSDIFF40 profile; leave the source open read-only."""
    if len(patch) < 32 or patch[:8] != b"BSDIFF40":
        raise ValueError("BSDIFF40 헤더가 잘못되었습니다.")
    c_len, d_len, size = [read_integer(patch[i:i + 8]) for i in (8, 16, 24)]
    if min(c_len, d_len) < 0 or size != target_size or 32 + c_len + d_len > len(patch):
        raise ValueError("패치 길이가 일치하지 않습니다.")
    split = 32 + c_len
    commands = bz2.decompress(patch[32:split])
    if len(commands) != 24:
        raise ValueError("지원하지 않는 패치 명령입니다.")
    common, appended, seek = [read_integer(commands[i:i + 8]) for i in (0, 8, 16)]
    if min(common, appended) < 0 or seek or common + appended != size or original.stat().st_size < common:
        raise ValueError("패치의 입력 및 출력 범위가 잘못되었습니다.")
    from io import BytesIO
    with original.open("rb") as src, output.open("xb") as dst, \
            bz2.BZ2File(BytesIO(patch[split:split + d_len])) as differences, \
            bz2.BZ2File(BytesIO(patch[split + d_len:])) as tail:
        todo = common
        while todo:
            n = min(todo, BLOCK)
            old, diff = src.read(n), differences.read(n)
            if len(old) != n or len(diff) != n:
                raise ValueError("패치가 중간에 끝났습니다.")
            dst.write(bytes((a + b) & 255 for a, b in zip(old, diff)) if any(diff) else old)
            todo -= n
        for start in range(0, appended, BLOCK):
            n = min(appended - start, BLOCK)
            chunk = tail.read(n)
            if len(chunk) != n:
                raise ValueError("추가 데이터가 중간에 끝났습니다.")
            dst.write(chunk)
        if differences.read(1) or tail.read(1):
            raise ValueError("패치 뒤에 예상하지 않은 데이터가 있습니다.")
