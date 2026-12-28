"""Add the XL strings to a staged French GNU MO catalogue. Requires only Python 3."""
import gettext
import io
import json
from pathlib import Path
import struct
import sys

HEADER = struct.Struct("<7I")
ENTRY = struct.Struct("<2I")
MAGIC = 0x950412DE


def merge(blob, additions):
    magic, revision, count, ids, translations, _, _ = HEADER.unpack_from(blob)
    if magic != MAGIC or revision != 0:
        raise ValueError("Unsupported PrusaSlicer MO format")

    # Work with the raw records, including embedded NULs in plurals and
    # context prefixes. Regenerating the upstream PO would lose some of them.
    def record(start, i):
        size, offset = ENTRY.unpack_from(blob, start + i * ENTRY.size)
        if offset + size >= len(blob) or blob[offset + size] != 0:
            raise ValueError("Truncated MO record")
        return blob[offset:offset + size]

    strings = {record(ids, i): record(translations, i) for i in range(count)}
    if len(strings) != count or b"" not in strings:
        raise ValueError("Invalid upstream catalogue")
    for key, translation in additions.items():
        if not key or not translation or "\0" in key + translation:
            raise ValueError("Invalid XL translation")
        strings.setdefault(key.encode(), translation.encode())

    # Version 0, sorted keys, no optional hash table.
    keys = sorted(strings)
    table_size = len(keys) * ENTRY.size
    out = bytearray(HEADER.pack(MAGIC, 0, len(keys), HEADER.size, HEADER.size + table_size, 0, 0))
    data = bytearray()
    for values in (keys, (strings[key] for key in keys)):
        for value in values:
            out.extend(ENTRY.pack(len(value), HEADER.size + 2 * table_size + len(data)))
            data.extend(value + b"\0")
    result = bytes(out + data)
    check = gettext.GNUTranslations(io.BytesIO(result))
    for key in additions:
        if check.gettext(key) != strings[key.encode()].decode():
            raise ValueError("Unreadable XL translation: " + key)
    return result


if __name__ == "__main__":
    path = Path(sys.argv[1])
    extras = json.loads(Path(__file__).with_name("fr.json").read_text(encoding="utf-8"))
    path.write_bytes(merge(path.read_bytes(), extras))
