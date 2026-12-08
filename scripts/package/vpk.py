"""Read stock VPKs and write standalone version 1 add-on VPKs."""
from collections import defaultdict
from dataclasses import dataclass
from io import BytesIO
from pathlib import Path
from shutil import copyfileobj
from struct import Struct
from zlib import crc32


SIGNATURE = 0x55AA1234
EMBEDDED = 0x7FFF
HEADER = Struct("<III")
RECORD = Struct("<IHHIIH")


@dataclass(frozen=True)
class Entry:
    archive: Path
    offset: int
    length: int
    preload: bytes
    checksum: int


def read_string(stream):
    end = stream.getvalue().find(b"\0", stream.tell())
    if end < 0:
        raise ValueError("Unterminated VPK directory string")
    value = stream.read(end - stream.tell()).decode("utf-8", "surrogateescape")
    stream.read(1)
    return value


def read_index(archive):
    with archive.open("rb") as stream:
        signature, version, table_size = HEADER.unpack(stream.read(HEADER.size))
        if signature != SIGNATURE or version not in (1, 2):
            raise ValueError(f"Unsupported VPK header in {archive}")
        header_size = HEADER.size if version == 1 else 28
        payload_offset = header_size + table_size
        if payload_offset > archive.stat().st_size:
            raise ValueError(f"Truncated VPK directory in {archive}")
        stream.seek(header_size)
        table = BytesIO(stream.read(table_size))

    entries = {}
    while extension := read_string(table):
        while directory := read_string(table):
            while filename := read_string(table):
                crc, preload_size, chunk, offset, length, end = RECORD.unpack(table.read(RECORD.size))
                preload = table.read(preload_size)
                if end != 0xFFFF or len(preload) != preload_size:
                    raise ValueError(f"Invalid VPK directory entry in {archive}")
                prefix = "" if directory == " " else directory + "/"
                suffix = "" if extension == " " else "." + extension
                key = (prefix + filename + suffix).lower()
                if key in entries:
                    raise ValueError(f"Duplicate VPK path {key} in {archive}")
                data = archive
                if chunk == EMBEDDED:
                    offset += payload_offset
                elif length:
                    if not archive.stem.endswith("_dir"):
                        raise ValueError(f"External payload for {key} in standalone VPK {archive}")
                    data = archive.with_name(f"{archive.stem[:-4]}_{chunk:03d}.vpk")
                entries[key] = Entry(data, offset, length, preload, crc)
    if table.tell() != table_size:
        raise ValueError(f"Unexpected bytes in VPK directory in {archive}")
    return entries


def read_entry(path, entry):
    content = entry.preload
    if entry.length:
        with entry.archive.open("rb") as stream:
            stream.seek(entry.offset)
            content += stream.read(entry.length)
    if len(content) != len(entry.preload) + entry.length or crc32(content) != entry.checksum:
        raise ValueError(f"Invalid VPK payload or checksum for {path} in {entry.archive}")
    return content


def write_archive(output, root):
    groups = defaultdict(lambda: defaultdict(list))
    for path in sorted(root.rglob("*")):
        if not path.is_file():
            continue
        relative = path.relative_to(root)
        extension = relative.suffix.removeprefix(".") or " "
        directory = relative.parent.as_posix() if relative.parent != Path(".") else " "
        groups[extension][directory].append(path)

    table = bytearray()
    payloads = []
    offset = 0
    for extension, directories in sorted(groups.items()):
        table.extend(extension.encode() + b"\0")
        for directory, paths in sorted(directories.items()):
            table.extend(directory.encode() + b"\0")
            for path in paths:
                content = path.read_bytes()
                table.extend(path.stem.encode() + b"\0")
                table.extend(RECORD.pack(crc32(content), 0, EMBEDDED, offset, len(content), 0xFFFF))
                offset += len(content)
                payloads.append(path)
            table.append(0)
        table.append(0)
    table.append(0)

    with output.open("wb") as stream:
        stream.write(HEADER.pack(SIGNATURE, 1, len(table)))
        stream.write(table)
        for path in payloads:
            with path.open("rb") as file:
                copyfileobj(file, stream)
