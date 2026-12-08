"""Generate a black VTF for the client-side projected muzzle light."""
from dataclasses import dataclass
import json
import struct

from package.vpk import read_entry, read_index


TEXTURE = "materials/effects/muzzleflash_light.vtf"


@dataclass(frozen=True)
class Manifest:
    filename: str

    def payload_paths(self):
        return {"addoninfo.txt", TEXTURE}


def load_manifest(path):
    data = json.loads(path.read_text(encoding="utf-8"))
    if data != {"filename": "sourcetv_muzzle_light.vpk"}:
        raise ValueError("Unexpected muzzle light manifest")
    return Manifest(data["filename"])


def black_texture():
    header = bytearray(80)
    size = 16
    clamp_s_and_t, no_mip, no_lod = 0x0C, 0x100, 0x200
    bgr888, no_thumbnail = 3, 0xFFFFFFFF
    struct.pack_into("<4sIIIHHIHH", header, 0, b"VTF\0", 7, 2, len(header),
                     size, size, clamp_s_and_t | no_mip | no_lod, 1, 0)
    struct.pack_into("<fIBIBBH", header, 48, 1.0, bgr888, 1, no_thumbnail, 0, 0, 1)
    return bytes(header) + bytes(size * size * 3)


def stage(game, _manifest, staging):
    base_pack = game / "left4dead2/pak01_dir.vpk"
    if TEXTURE not in read_index(base_pack):
        raise ValueError(f"The Steam installation lacks {TEXTURE}")
    output = staging / TEXTURE
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(black_texture())


def validate_payload(entries, _manifest):
    if read_entry(TEXTURE, entries[TEXTURE]) != black_texture():
        raise ValueError("Muzzle light texture differs from the expected black VTF")
    return "one black VTF for the projected light"
