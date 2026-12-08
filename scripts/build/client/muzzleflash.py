"""Build a patched Linux x86 client from one verified Steam binary."""
import argparse
from hashlib import sha256
from pathlib import Path
from struct import pack, pack_into, unpack_from
import subprocess
from tempfile import TemporaryDirectory


STOCK_SHA256 = "6d129e8335a2957747e92c63a28faa72f657bfdf12f2586a6a977ce0336126d6"
PATCH_SITE = 0x502EEA
ORIGINAL = bytes.fromhex("c7 04 24 ff ff ff ff")
GUARD_ADDRESS = 0xE35320
HLTV_FLAG = 0xEA90C0
SHOULD_DRAW_VIEWMODEL = 0x6303C0
GET_WEAPON_OWNER = 0x52B3B0
FINISH_FIRE_EVENT = 0x502DB0
ROOT = Path(__file__).resolve().parents[3]
GUARD = ROOT / "client/linux/muzzleflash/guard.S"


def build_guard(directory):
    obj = directory / "guard.o"
    raw = directory / "guard.bin"
    subprocess.run(["as", "--32", "-o", obj, GUARD], check=True)
    definitions = {
        "hltv_flag_from_pc": HLTV_FLAG - (GUARD_ADDRESS + 5),
        "should_draw_viewmodel": SHOULD_DRAW_VIEWMODEL,
        "get_weapon_owner": GET_WEAPON_OWNER,
        "continue_muzzleflash": PATCH_SITE + len(ORIGINAL),
        "finish_fire_event": FINISH_FIRE_EVENT,
    }
    command = ["ld", "-m", "elf_i386", "-e", "muzzleflash_guard", "--oformat=binary",
               f"-Ttext={GUARD_ADDRESS:#x}", "-o", raw, obj]
    for key, value in definitions.items():
        command.extend(("--defsym", f"{key}={value:#x}"))
    subprocess.run(command, check=True)
    return raw.read_bytes()


def patch_client(binary, guard):
    if sha256(binary).hexdigest() != STOCK_SHA256:
        raise ValueError("The Steam client does not match the supported Linux x86 build")
    if binary[PATCH_SITE:PATCH_SITE + len(ORIGINAL)] != ORIGINAL:
        raise ValueError("The muzzle flash instruction does not match")

    program_headers = unpack_from("<I", binary, 28)[0]
    kind, offset, address, _, file_size, memory_size, flags, alignment = unpack_from(
        "<8I", binary, program_headers
    )
    guard_end = GUARD_ADDRESS + len(guard)
    # Extend only the first executable load segment, within its final page.
    # The next load segment begins on a different page.
    if ((kind, offset, address, file_size, memory_size, flags, alignment)
            != (1, 0, 0, 0xE3531F, 0xE3531F, 5, 0x1000)
            or not guard or guard_end > 0xE36000 or any(binary[file_size:guard_end])):
        raise ValueError("There is no executable segment padding for the guard")

    result = bytearray(binary)
    pack_into("<2I", result, program_headers + 16, guard_end, guard_end)
    result[GUARD_ADDRESS:guard_end] = guard
    jump = b"\xe9" + pack("<i", GUARD_ADDRESS - (PATCH_SITE + 5))
    result[PATCH_SITE:PATCH_SITE + len(ORIGINAL)] = jump + b"\x90\x90"
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    stock = args.game / "left4dead2/bin/client.so"
    try:
        if args.output.resolve().is_relative_to(args.game.resolve()):
            raise ValueError("The output must be outside the Steam game directory")
        binary = stock.read_bytes()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with TemporaryDirectory(dir=args.output.parent) as work:
            directory = Path(work)
            result = patch_client(binary, build_guard(directory))
            candidate = directory / "client.so"
            candidate.write_bytes(result)
            candidate.chmod(stock.stat().st_mode & 0o777)
            candidate.replace(args.output)
        print(f"Built {args.output} (SHA-256 {sha256(result).hexdigest()})")
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"SourceTV muzzle flash: {error}\n")


if __name__ == "__main__":
    main()
