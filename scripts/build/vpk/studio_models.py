"""Read and retarget the retail L4D2 Studio model meshes."""
from collections import Counter
from math import isfinite, sqrt
from struct import pack_into, unpack_from

VERTEX_SIZE = 48
TANGENT_SIZE = 16
MODEL_SUFFIXES = (".mdl", ".vvd", ".dx90.vtx")
BONE_SIZE = 216
MODEL_SIZE = 148
MESH_SIZE = 116
BONE_USED_BY_VERTEX_LOD0 = 0x400


def ints(data, offset, count=1):
    return unpack_from(f"<{count}i", data, offset)


def set_ints(data, offset, *values):
    pack_into(f"<{len(values)}i", data, offset, *values)


def zstring(data, offset):
    return bytes(data[offset:data.index(0, offset)])


def append(data, value):
    offset = len(data)
    data.extend(value)
    return offset


def xyz(value):
    return sqrt(sum(component * component for component in value))


def normalized(vector):
    length = xyz(vector)
    return tuple(c / length for c in vector) if length else tuple(vector)


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


class Model:
    def __init__(self, stem, read_asset):
        self.mdl, self.vvd, self.vtx = (read_asset(stem + suffix) for suffix in MODEL_SUFFIXES)
        self.bone_count, self.bone_offset = ints(self.mdl, 156, 2)
        self.bones = {}
        for index in range(self.bone_count):
            offset = self.bone_offset + index * BONE_SIZE
            name = zstring(self.mdl, offset + ints(self.mdl, offset)[0])
            self.bones[name] = index
        self.names = list(self.bones)
        self.count = ints(self.vvd, 16)[0]
        assert self.mdl[:4] == b"IDST" and ints(self.mdl, 4)[0] == 49
        assert self.vvd[:8] == b"IDSV\x04\x00\x00\x00"
        assert ints(self.mdl, 8) == ints(self.vvd, 8) == ints(self.vtx, 16)
        assert ints(self.vvd, 12)[0] == ints(self.vtx, 20)[0] == 1
        assert ints(self.vvd, 48)[0] == 0
        assert ints(self.vvd, 16, 8) == (self.count,) * 8
        _, self.vertex_start, self.tangent_start = ints(self.vvd, 52, 3)
        assert self.tangent_start == self.vertex_start + VERTEX_SIZE * self.count
        assert len(self.vvd) == self.tangent_start + TANGENT_SIZE * self.count
        body_count, first_body = ints(self.mdl, 232, 2)
        assert body_count in (1, 2), stem
        self.bodyparts = [first_body + 16 * i for i in range(body_count)]
        self.models = []
        model_meshes = []
        vertex_count = 0
        for body in self.bodyparts:
            count, base, model_offset = ints(self.mdl, body + 4, 3)
            assert count == base == 1, stem
            model = body + model_offset
            self.models.append(model)
            mesh_count, mesh_offset = ints(self.mdl, model + 72, 2)
            vertices, vertex_offset, tangent_offset = ints(self.mdl, model + 80, 3)
            assert vertex_offset == vertex_count * VERTEX_SIZE, stem
            assert tangent_offset == vertex_count * TANGENT_SIZE, stem
            vertex_count += vertices
            model_meshes.append([model + mesh_offset + i * MESH_SIZE for i in range(mesh_count)])
        assert vertex_count == self.count, stem
        self.model = self.models[0]
        self.meshes = [mesh for meshes in model_meshes for mesh in meshes]
        self.skin_width, self.skin_count, skin_offset = ints(self.mdl, 220, 3)
        assert self.skin_width > 0 and self.skin_count > 0
        self.skins = [
            unpack_from(f"<{self.skin_width}h", self.mdl, skin_offset + i * self.skin_width * 2)
            for i in range(self.skin_count)
        ]
        assert ints(self.vtx, 28)[0] == body_count, stem
        first_vtx_body = ints(self.vtx, 32)[0]
        self.vtx_models = []
        self.vtx_meshes = []
        lods = []
        for i, mdl_meshes in enumerate(model_meshes):
            vtx_body = first_vtx_body + 8 * i
            count, model_offset = ints(self.vtx, vtx_body, 2)
            assert count == 1, stem
            vtx_model = vtx_body + model_offset
            self.vtx_models.append(vtx_model)
            assert ints(self.vtx, vtx_model)[0] == 1, stem
            vtx_lod = vtx_model + ints(self.vtx, vtx_model + 4)[0]
            lods.append(vtx_lod)
            count, mesh_offset = ints(self.vtx, vtx_lod, 2)
            assert count == len(mdl_meshes), stem
            self.vtx_meshes.extend(vtx_lod + mesh_offset + i * 9 for i in range(count))
        self.vtx_lod = lods[0]
        assert ints(self.vtx, ints(self.vtx, 24)[0])[0] == 0

    def inverse_bind(self, bone):
        offset = self.bone_offset + bone * BONE_SIZE + 96
        return tuple(unpack_from("<4f", self.mdl, offset + 16 * row) for row in range(3))

    def textures(self):
        count, table = ints(self.mdl, 204, 2)
        for index in range(count):
            offset = table + index * 64
            name = zstring(self.mdl, offset + ints(self.mdl, offset)[0])
            yield name, self.mdl[offset:offset + 64]

    def material_directories(self):
        count, offset = ints(self.mdl, 212, 2)
        return [zstring(self.mdl, path) for path in ints(self.mdl, offset, count)]


def retarget(source, target, vector, point):
    local = [dot(row[:3], vector) + (row[3] if point else 0.0) for row in source]
    if point:
        local = [v - row[3] for v, row in zip(local, target)]
    return tuple(dot(column, local) for column in zip(*(row[:3] for row in target)))


def retarget_vertices(arms, weapon, bone_map):
    vertices = bytearray(arms.vvd[arms.vertex_start:arms.tangent_start])
    tangents = bytearray(arms.vvd[arms.tangent_start:])
    binds = [(arms.inverse_bind(i), weapon.inverse_bind(new)) for i, new in bone_map.items()]
    used = Counter()
    largest_move = 0.0
    for index in range(arms.count):
        base = index * VERTEX_SIZE
        count = vertices[base + 15]
        assert 1 <= count <= 3
        weights = unpack_from("<3f", vertices, base)[:count]
        assert all(isfinite(w) and 0.0 <= w <= 1.001 for w in weights)
        assert abs(sum(weights) - 1.0) < 0.005
        bones = tuple(vertices[base + 12:base + 12 + count])
        assert all(bone < len(binds) for bone in bones)
        tangent_offset = index * TANGENT_SIZE
        values = (
            (vertices, base + 16, True),
            (vertices, base + 28, False),
            (tangents, tangent_offset, False),
        )
        for block, offset, point in values:
            old = unpack_from("<3f", block, offset)
            vectors = [retarget(*binds[bone], old, point) for bone in bones]
            new = tuple(sum(weight * v for weight, v in zip(weights, axis)) for axis in zip(*vectors))
            new = new if point else normalized(new)
            assert all(isfinite(c) for c in new)
            if point:
                largest_move = max(largest_move, xyz(a - b for a, b in zip(old, new)))
            pack_into("<3f", block, offset, *new)
        for slot, bone in enumerate(bones):
            target = bone_map[bone]
            vertices[base + 12 + slot] = target
            used[target] += 1
    return vertices, tangents, used, largest_move
