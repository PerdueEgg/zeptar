"""Members of the archives on the player's disc, for tests that need a map: member(cue, "COM/FDAT.T", 171)"""
import re
import struct
from pathlib import Path

RAW_SECTOR, DATA_AT, SECTOR = 2352, 24, 2048


def _sectors(image: Path, first: int, count: int) -> bytes:
    with image.open("rb") as file:
        file.seek(first * RAW_SECTOR)
        raw = file.read(count * RAW_SECTOR)
    return b"".join(raw[at + DATA_AT:at + DATA_AT + SECTOR] for at in range(0, len(raw), RAW_SECTOR))


def _folder(image: Path, first: int, size: int) -> dict[str, tuple[int, int, bool]]:
    data, at, out = _sectors(image, first, -(-size // SECTOR)), 0, {}
    while at < len(data):
        length = data[at]
        if length == 0:  # (an entry does not go on into the next sector)
            at = (at // SECTOR + 1) * SECTOR
            continue
        name = data[at + 33:at + 33 + data[at + 32]].decode("latin1").split(";")[0]
        out[name] = (struct.unpack_from("<I", data, at + 2)[0], struct.unpack_from("<I", data, at + 10)[0], bool(data[at + 25] & 2))
        at += length
    return out


def member(cue: str, archive: str, number: int) -> bytes:
    image = Path(cue).parent / re.search(r'FILE "(.+?)"', Path(cue).read_text(errors="replace"))[1]
    volume = _sectors(image, 16, 1)
    first, size = struct.unpack_from("<I", volume, 158)[0], struct.unpack_from("<I", volume, 166)[0]
    for part in ["ST", *archive.split("/")]:
        first, size, _ = _folder(image, first, size)[part]
    start, end = struct.unpack_from("<2H", _sectors(image, first, 1), 2 + number * 2)
    return _sectors(image, first + start, end - start)
