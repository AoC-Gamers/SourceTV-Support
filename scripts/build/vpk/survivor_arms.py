"""Build and validate the survivor arms add-on."""
from dataclasses import dataclass
from functools import cache
import json
import re
from struct import unpack_from

from package.vpk import read_entry, read_index
from studio_models import MODEL_SIZE, MODEL_SUFFIXES, Model, zstring
from survivor_models import build_model
from verify_models import verify_model


GAME_DIRS = ("update", "left4dead2_dlc3", "left4dead2_dlc2", "left4dead2_dlc1", "left4dead2")
WEAPON_SCRIPT = re.compile(r"scripts/weapon_(?!manifest|.*_claw)[a-z\d_]+\.txt")
VIEWMODEL = re.compile(r'(?im)^\s*"?ViewModel(?:_Dual)?"?\s+"(models/[^"]+)\.mdl"')
ARMS = re.compile(r'(?is)"CharacterViewmodelAddon"\s*\{([^}]+)\}')
MELEE_FILE = re.compile(r'"(scripts/melee/[^"]+\.txt)"', re.IGNORECASE)
MODEL_PATH = re.compile(r"models/[a-z0-9_/-]+")


@dataclass(frozen=True)
class Survivor:
    weapon_key: str
    player_model: str


@dataclass(frozen=True)
class Manifest:
    filename: str
    survivors: tuple[Survivor, ...]
    viewmodels: tuple[str, ...]

    def payload_paths(self):
        return {"addoninfo.txt"} | {stem + suffix for stem in self.viewmodels for suffix in MODEL_SUFFIXES}


def load_manifest(path):
    with path.open(encoding="utf-8") as stream:
        data = json.load(stream)
    survivors = tuple(Survivor(**entry) for entry in data["survivors"])
    viewmodels = tuple(data["viewmodels"])
    filename = data["filename"]
    if not re.fullmatch(r"[a-z0-9_-]+\.vpk", filename):
        raise ValueError(f"Invalid VPK filename in {path}")
    if len(survivors) != 8 or len({entry.weapon_key for entry in survivors}) != 8:
        raise ValueError(f"Expected eight distinct survivor weapon keys in {path}")
    player_models = {entry.player_model for entry in survivors}
    if len(player_models) != 8 or any(not path.endswith(".mdl") or not MODEL_PATH.fullmatch(path[:-4])
                                     for path in player_models):
        raise ValueError(f"Invalid or duplicate survivor player model in {path}")
    if not viewmodels or len(viewmodels) != len(set(viewmodels)) or any(
        not MODEL_PATH.fullmatch(model) or "//" in model for model in viewmodels
    ):
        raise ValueError(f"Invalid or duplicate weapon viewmodel in {path}")
    return Manifest(filename, survivors, viewmodels)


def retail_index(game):
    entries = {}
    for folder in GAME_DIRS:
        for path, entry in read_index(game / folder / "pak01_dir.vpk").items():
            entries.setdefault(path, entry)
    return entries


def resolve_viewmodels(entries, read_asset, manifest):
    models = {}

    def definition(path):
        return re.sub(r"//[^\n]*", "", read_asset(path).decode("utf-8-sig", "replace"))

    def arm_paths(text):
        block = ARMS.search(text)
        if not block:
            return None
        paths = dict(re.findall(r'"([^"]+)"\s+"([^"]+)"', block[1]))
        return tuple(paths[entry.weapon_key].lower().removesuffix(".mdl") for entry in manifest.survivors)

    def add(path, text, arms):
        stems = VIEWMODEL.findall(text)
        if not stems:
            raise ValueError(f"No first-person model declared in {path}")
        for stem in stems:
            if models.setdefault(stem.lower(), arms) != arms:
                raise ValueError(f"Conflicting survivor arm definitions for {stem} in {path}")

    melee_arms = arm_paths(definition("scripts/weapon_melee.txt"))
    melee = {path.lower() for path in MELEE_FILE.findall(definition("scripts/melee/melee_manifest.txt"))}
    if not melee or not melee_arms:
        raise ValueError("No retail melee models or arms were found")
    for path in sorted(melee):
        add(path, definition(path), melee_arms)
    for path in entries:
        if path != "scripts/weapon_melee.txt" and WEAPON_SCRIPT.fullmatch(path):
            text = definition(path)
            if arms := arm_paths(text):
                add(path, text, arms)

    expected = set(manifest.viewmodels)
    if models.keys() != expected:
        missing = ", ".join(sorted(expected - models.keys())) or "none"
        added = ", ".join(sorted(models.keys() - expected)) or "none"
        raise ValueError(f"Retail viewmodel inventory differs from the manifest. Missing: {missing}. New: {added}.")
    return models


def stage(game, manifest, destination):
    entries = retail_index(game)

    def read_asset(path):
        return read_entry(path, entries[path])

    @cache
    def arm_model(stem):
        return Model(stem, read_asset)

    models = resolve_viewmodels(entries, read_asset, manifest)
    for stem in manifest.viewmodels:
        try:
            weapon = Model(stem, read_asset)
            arms = tuple(arm_model(path) for path in models[stem])
            payloads = build_model(weapon, arms)
            verify_model(weapon, arms, *payloads)
        except (AssertionError, ValueError, KeyError) as error:
            raise ValueError(f"Cannot generate or verify {stem}: {error or 'unsupported retail model layout'}") from error
        target = destination / stem
        target.parent.mkdir(parents=True, exist_ok=True)
        for suffix, content in zip(MODEL_SUFFIXES, payloads, strict=True):
            target.with_suffix(suffix).write_bytes(content)


def validate_payload(entries, manifest):
    variant_count = len(manifest.survivors) + 1
    for stem in manifest.viewmodels:
        paths = [stem + suffix for suffix in MODEL_SUFFIXES]
        mdl, vvd, vtx = (read_entry(path, entries[path]) for path in paths)
        if mdl[:4] != b"IDST" or vvd[:4] != b"IDSV":
            raise ValueError(f"Invalid model header for {stem}")
        checksum = unpack_from("<I", mdl, 8)
        if checksum != unpack_from("<I", vvd, 8) or checksum != unpack_from("<I", vtx, 16):
            raise ValueError(f"Model checksum does not match its geometry for {stem}")
        count, body_table = unpack_from("<2i", mdl, 232)
        vtx_count, vtx_table = unpack_from("<2i", vtx, 28)
        body = body_table + 32
        name, variants, base, models = unpack_from("<4i", mdl, body)
        gun_count, gun_base = unpack_from("<2i", mdl, body_table + 4)
        if (gun_count, gun_base) != (1, 1) or (
            unpack_from("<i", vtx, vtx_table)[0] != 1
        ):
            raise ValueError(f"Invalid weapon bodygroup for {stem}")
        if (count, vtx_count, variants, base) != (3, 3, variant_count, 1) or (
            zstring(mdl, body + name) != b"survivor_arms"
            or unpack_from("<i", vtx, vtx_table + 16)[0] != variant_count
            or unpack_from("<i", mdl, body + models + 72)[0] != 0
            or any(unpack_from("<i", mdl, body + models + index * MODEL_SIZE + 72)[0] != 1
                   for index in range(1, variant_count))
        ):
            raise ValueError(f"Invalid or missing survivor arm bodygroups for {stem}")
    return f"{len(manifest.viewmodels)} viewmodels, {len(manifest.survivors)} survivor variants per model."
