"""Make backend for the independently installable SourceTV client add-ons."""
import argparse
from pathlib import Path
from shutil import copyfile
from struct import error as StructError
import sys
from tempfile import TemporaryDirectory


ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "scripts"))

from package import vpk
import muzzle_light
import survivor_arms


ADDONS = {"muzzle-light": muzzle_light, "survivor-arms": survivor_arms}


def validate(output, addon, manifest, addoninfo):
    entries = vpk.read_index(output)
    expected = manifest.payload_paths()
    if entries.keys() != expected:
        missing = ", ".join(sorted(expected - entries.keys())) or "none"
        extra = ", ".join(sorted(entries.keys() - expected)) or "none"
        raise ValueError(f"VPK inventory mismatch. Missing: {missing}. Unexpected: {extra}.")
    if vpk.read_entry("addoninfo.txt", entries["addoninfo.txt"]) != addoninfo.read_bytes():
        raise ValueError("VPK addoninfo.txt differs from its source")
    return addon.validate_payload(entries, manifest)


def check_overlaps(output, manifest):
    paths = manifest.payload_paths() - {"addoninfo.txt"}
    for other in sorted(output.parent.glob("*.vpk")):
        if other == output:
            continue
        common = paths & vpk.read_index(other).keys()
        if common:
            raise ValueError(f"{output.name} and {other.name} both replace {', '.join(sorted(common))}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("build", "validate"))
    parser.add_argument("--addon", required=True, choices=ADDONS)
    parser.add_argument("--dist", type=Path, required=True)
    parser.add_argument("--build", type=Path)
    parser.add_argument("--game", type=Path)
    args = parser.parse_args()
    if not __debug__:
        parser.error("Run Python without optimization so the retail model checks stay enabled")
    if args.action == "build" and (args.game is None or args.build is None):
        parser.error("Set L4D2_DIR to the Steam installation of Left 4 Dead 2")

    addon = ADDONS[args.addon]
    directory = ROOT / "client" / "vpks" / args.addon
    addoninfo = directory / "addoninfo.txt"
    try:
        manifest = addon.load_manifest(directory / "manifest.json")
        output = args.dist / manifest.filename
        check_overlaps(output, manifest)
        if args.action == "build":
            stage_root = args.build / args.addon
            stage_root.mkdir(parents=True, exist_ok=True)
            output.parent.mkdir(parents=True, exist_ok=True)
            with TemporaryDirectory(dir=stage_root) as stage, TemporaryDirectory(dir=output.parent) as pending:
                staging = Path(stage)
                addon.stage(args.game, manifest, staging)
                copyfile(addoninfo, staging / "addoninfo.txt")
                candidate = Path(pending) / output.name
                vpk.write_archive(candidate, staging)
                details = validate(candidate, addon, manifest, addoninfo)
                candidate.replace(output)
            print(f"Built {output}")
        else:
            details = validate(output, addon, manifest, addoninfo)
        print(f"Validated {output}: {details}")
    except (OSError, ValueError, KeyError, StructError) as error:
        parser.exit(1, f"{args.addon}: {error}\n")


if __name__ == "__main__":
    main()
