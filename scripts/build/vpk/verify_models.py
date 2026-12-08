"""Compare generated arms, skins, and animation data with the retail models."""
from struct import unpack_from as unpack

from studio_models import MODEL_SIZE, TANGENT_SIZE, VERTEX_SIZE


def verify_model(original, survivor_arms, mdl, vvd, vtx):
    count, table = unpack("<2i", mdl, 232)
    assert count == unpack("<i", vtx, 28)[0] == 3
    for index, source_model in enumerate(original.models):
        body_part = table + 16 * index
        assert unpack("<3i", mdl, body_part + 4) == (1, 1, source_model - body_part)
    reserved = unpack("<3i", mdl, table + 20)
    arms = unpack("<3i", mdl, table + 36)
    assert reserved[:2] == (1, 1)
    assert arms[:2] == (len(survivor_arms) + 1, 1)
    models = table + 32 + arms[2]
    assert unpack("<i", mdl, models + 72)[0] == 0
    assert unpack("<I", mdl, 8) == unpack("<I", vvd, 8) == unpack("<I", vtx, 16)

    start, end = unpack("<i", original.mdl, 184)[0], unpack("<i", original.mdl, 236)[0]
    assert mdl[start:end] == original.mdl[start:end]
    width, skins, skin_table = unpack("<3i", mdl, 220)
    assert width == original.skin_width + len(survivor_arms)
    assert skins == original.skin_count

    vtx_body = unpack("<i", vtx, 32)[0]
    for index, source_model in enumerate(original.vtx_models):
        entry = vtx_body + 8 * index
        assert unpack("<2i", vtx, entry) == (1, source_model - entry)
    assert unpack("<i", vtx, vtx_body + 16)[0] == len(survivor_arms) + 1
    vtx_models = vtx_body + 16 + unpack("<i", vtx, vtx_body + 20)[0]

    vertex_base = original.count
    tex_count, tex_table = unpack("<2i", mdl, 204)
    for skin_index, skin in enumerate(original.skins):
        row = unpack(f"<{width}h", mdl, skin_table + skin_index * width * 2)
        assert row[:original.skin_width] == skin
        assert all(0 <= slot < tex_count for slot in row)

    for value, source in enumerate(survivor_arms, 1):
        model = models + value * MODEL_SIZE
        mesh_count, mesh_offset, vertices, vertex_offset, tangent_offset = unpack("<5i", mdl, model + 72)
        assert (mesh_count, vertices, vertex_offset, tangent_offset) == (
            1, source.count, vertex_base * VERTEX_SIZE, vertex_base * TANGENT_SIZE
        )
        mesh = model + mesh_offset
        slot, back, mesh_vertices, mesh_vertex_offset = unpack("<4i", mdl, mesh)
        assert (slot, back, mesh_vertices, mesh_vertex_offset) == (original.skin_width + value - 1, -mesh_offset, vertices, 0)
        material = unpack(f"<{width}h", mdl, skin_table)[slot]
        name = tex_table + 64 * material
        name += unpack("<i", mdl, name)[0]
        assert mdl[name:mdl.index(0, name)] == next(source.textures())[0]

        vmodel = vtx_models + value * 8
        lod = vmodel + unpack("<i", vtx, vmodel + 4)[0]
        vmesh = lod + unpack("<i", vtx, lod + 4)[0]
        groups, first = unpack("<2i", vtx, vmesh)
        for index in range(groups):
            group = vmesh + first + index * 25
            nv, vo, ni, io = unpack("<4i", vtx, group)
            assert all(unpack("<H", vtx, group + vo + j * 9 + 4)[0] < vertices for j in range(nv))
            assert all(unpack("<H", vtx, group + io + j * 2)[0] < nv for j in range(ni))
        vertex_base += vertices
    assert vertex_base == unpack("<i", vvd, 16)[0]
    assert len(vvd) == unpack("<i", vvd, 60)[0] + vertex_base * TANGENT_SIZE
