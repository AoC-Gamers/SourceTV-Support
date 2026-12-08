"""Generate the C++ model tables from the same inputs as the VPK."""
import json
from pathlib import Path
import sys


def main():
    manifest = json.loads(Path(sys.argv[1]).read_text(encoding="utf-8"))
    survivors = [entry["player_model"] for entry in manifest["survivors"]]
    viewmodels = [stem + ".mdl" for stem in manifest["viewmodels"]]
    with Path(sys.argv[2]).open("w", encoding="utf-8") as output:
        output.write("// Generated from client/vpks/survivor-arms/manifest.json.\n")
        for name, paths in (("SurvivorModels", survivors), ("WeaponModels", viewmodels)):
            output.write(f"constexpr const char* {name}[] = {{\n")
            for path in paths:
                output.write(f"    {json.dumps(path)},\n")
            output.write("};\n")


if __name__ == "__main__":
    main()
