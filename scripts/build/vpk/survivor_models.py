"""Place the retail L4D2 survivor arm meshes in a selectable viewmodel bodygroup."""
from struct import pack, pack_into, unpack_from
from zlib import crc32

from studio_models import (
    BONE_SIZE, BONE_USED_BY_VERTEX_LOD0, MESH_SIZE, MODEL_SIZE, TANGENT_SIZE, VERTEX_SIZE,
    append, ints, retarget_vertices, set_ints, zstring,
)

VTX_LOD_SIZE = 12


def remap_arms(arms, weapon):
    bone_map = {}
    for index, name in enumerate(arms.names):
        parent = index
        while name not in weapon.bones:
            parent = ints(arms.mdl, arms.bone_offset + parent * BONE_SIZE + 4)[0]
            assert parent >= 0, name
            name = arms.names[parent]
        bone_map[index] = weapon.bones[name]
    vertices, tangents, used, _ = retarget_vertices(arms, weapon, bone_map)
    return vertices, tangents, set(used), bone_map


def remap_vtx(arms, bone_map):
    output = bytearray(arms.vtx)
    for mesh in arms.vtx_meshes:
        groups, group_offset = ints(output, mesh, 2)
        for group_index in range(groups):
            group = mesh + group_offset + group_index * 25
            vertices, vert_offset, _, _, strips, strip_offset, flags = unpack_from("<6iB", output, group)
            if not flags & 2:
                for vertex_index in range(vertices):
                    vertex = group + vert_offset + vertex_index * 9
                    for slot in range(output[vertex + 3]):
                        field = vertex + 6 + slot
                        output[field] = bone_map[output[field]]
            for index in range(strips):
                strip = group + strip_offset + index * 27
                count, offset = ints(output, strip + 19, 2)
                for change in range(count):
                    field = strip + offset + change * 8 + 4
                    old = ints(output, field)[0]
                    if old >= 0:
                        set_ints(output, field, bone_map[old])
    return output


def build_vtx(weapon, variants, checksum):
    output = bytearray(weapon.vtx)
    parts = append(output, bytes(24))
    models = append(output, bytes(8 * (len(variants) + 1)))
    blank_lod = append(output, pack("<iif", 0, VTX_LOD_SIZE, 0.0))
    set_ints(output, 28, 3, parts)
    for index, source_model in enumerate(weapon.vtx_models):
        entry = parts + index * 8
        set_ints(output, entry, 1, source_model - entry)
    if len(weapon.vtx_models) == 1:
        set_ints(output, parts + 8, 1, models - (parts + 8))
    set_ints(output, parts + 16, len(variants) + 1, models - (parts + 16))
    set_ints(output, models, 1, blank_lod - models)
    for index, (arms, mesh_data) in enumerate(variants, 1):
        header = models + 8 * index
        stored = append(output, mesh_data)
        set_ints(output, header, 1, stored + arms.vtx_lod - header)
    pack_into("<I", output, 16, checksum)
    return output


def build_mdl(weapon, variants, checksum):
    output = bytearray(weapon.mdl)
    parts = append(output, bytes(48))
    models = append(output, bytes(MODEL_SIZE * (len(variants) + 1)))
    set_ints(output, 232, 3, parts)
    for index, (original, source_model) in enumerate(zip(weapon.bodyparts, weapon.models)):
        entry = parts + index * 16
        name = zstring(output, original + ints(output, original)[0])
        set_ints(output, entry, append(output, name + b"\0") - entry, 1, 1, source_model - entry)

    # The retail client writes into bodygroup 1 during pose setup. Existing
    # group 1 models already have a single option. Reserve it for other models.
    if len(weapon.bodyparts) == 1:
        engine_arms = parts + 16
        set_ints(output, engine_arms, append(output, b"engine_arms\0") - engine_arms, 1, 1, models - engine_arms)
    added = parts + 32
    set_ints(output, added, append(output, b"survivor_arms\0") - added, len(variants) + 1, 1, models - added)
    output[models:models + 6] = b"blank\0"
    while len(output) % 4:
        output.append(0)

    texture_records = list(weapon.textures())
    base_materials = len(texture_records)
    vertex_base = weapon.count
    used_bones = set()
    for index, (arms, bones) in enumerate(variants, 1):
        assert len(arms.meshes) == arms.skin_count == arms.skin_width == 1
        assert arms.skins == [(0,)] and ints(arms.mdl, 204)[0] == 1
        assert ints(arms.mdl, arms.model + 92)[0] == ints(arms.mdl, arms.model + 100)[0] == 0
        assert ints(arms.mdl, arms.meshes[0] + 8, 2) == (arms.count, 0)
        model = models + MODEL_SIZE * index
        output[model:model + MODEL_SIZE] = arms.mdl[arms.model:arms.model + MODEL_SIZE]
        mesh = append(output, arms.mdl[arms.meshes[0]:arms.meshes[0] + MESH_SIZE])
        set_ints(output, model + 72, 1, mesh - model, arms.count,
                 vertex_base * VERTEX_SIZE, vertex_base * TANGENT_SIZE)
        set_ints(output, model + 92, 0, 0, 0, 0, 0, 0)
        set_ints(output, mesh, weapon.skin_width + index - 1, model - mesh)
        set_ints(output, mesh + 32, len(weapon.meshes) + index - 1)
        vertex_base += arms.count
        used_bones.update(bones)
        texture_records.extend(arms.textures())

    texture_table = len(output)
    for _, record in texture_records:
        append(output, record)
    for i, (name, _) in enumerate(texture_records):
        at = texture_table + i * 64
        set_ints(output, at, append(output, name + b"\0") - at)
    set_ints(output, 204, len(texture_records), texture_table)

    directories = list(dict.fromkeys(
        path for model in (weapon, *(arms for arms, _ in variants))
        for path in model.material_directories() if path
    )) + [b""]
    while len(output) % 4:
        output.append(0)
    directory_table = append(output, bytes(len(directories) * 4))
    for i, path in enumerate(directories):
        set_ints(output, directory_table + i * 4, append(output, path + b"\0"))
    set_ints(output, 212, len(directories), directory_table)
    if len(output) % 2:
        output.append(0)
    skin_width = weapon.skin_width + len(variants)
    material_slots = tuple(range(base_materials, len(texture_records)))
    skins = len(output)
    for skin in weapon.skins:
        append(output, pack(f"<{skin_width}h", *skin, *material_slots))
    set_ints(output, 220, skin_width, weapon.skin_count, skins)

    header2 = ints(output, 400)[0]
    linear = header2 + ints(output, header2 + 16)[0]
    assert ints(output, linear)[0] == weapon.bone_count
    linear_flags = linear + ints(output, linear + 4)[0]
    for bone in used_bones:
        while bone >= 0:
            bone_header = weapon.bone_offset + bone * BONE_SIZE
            at = bone_header + 160
            flags = ints(output, at)[0] | BONE_USED_BY_VERTEX_LOD0
            set_ints(output, at, flags)
            set_ints(output, linear_flags + bone * 4, flags)
            bone = ints(output, bone_header + 4)[0]

    pack_into("<I", output, 8, checksum)
    set_ints(output, 76, len(output))
    return output


def build_model(weapon, survivor_arms):
    meshes, strips = [], []
    vertices = bytearray(weapon.vvd[weapon.vertex_start:weapon.tangent_start])
    tangents = bytearray(weapon.vvd[weapon.tangent_start:])
    total = weapon.count
    for arms in survivor_arms:
        vdata, tdata, bones, bone_map = remap_arms(arms, weapon)
        meshes.append((arms, bones))
        strips.append((arms, remap_vtx(arms, bone_map)))
        vertices.extend(vdata)
        tangents.extend(tdata)
        total += arms.count
    checksum = crc32(weapon.mdl + vertices)
    model = build_mdl(weapon, meshes, checksum)
    vtx = build_vtx(weapon, strips, checksum)
    vvd = bytearray(weapon.vvd[:weapon.vertex_start])
    vvd.extend(vertices)
    set_ints(vvd, 60, len(vvd))
    vvd.extend(tangents)
    set_ints(vvd, 16, *([total] * 8))
    pack_into("<I", vvd, 8, checksum)
    start, end = ints(weapon.mdl, 184)[0], ints(weapon.mdl, 236)[0]
    assert model[start:end] == weapon.mdl[start:end]
    return model, vvd, vtx
