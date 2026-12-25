#!/usr/bin/env python3
"""Generates the source assets of the reference scene of Sandbox, the village where the performance is measured (see
docs/architecture/performance.md). Everything is original work of the project.

Writes Projects/Sandbox/Assets/Village. The results are committed, so this only runs after changing it (standard library
only). They have the detail of the assets of a game, so that clusters and levels of detail matter: the tiles of the roofs
and the stones of the streets are geometry.
"""
import json
import math
import random
import struct

from generate_scene_assets import ASSETS, cross, normalized, write_glb, write_png

VILLAGE = ASSETS / "Village"


class Shape:
    """Triangles of one material. Vertices are shared only inside of what each method adds."""

    def __init__(self):
        self.positions, self.normals, self.uvs, self.indices = [], [], [], []

    def quad(self, points, uvs=((0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)), normal=None):
        """points: counterclockwise from the bottom left one."""
        first = len(self.positions)
        if normal is None:
            normal = normalized(cross(subtract(points[1], points[0]), subtract(points[3], points[0])))
        self.positions += points
        self.normals += [normal] * 4
        self.uvs += uvs
        self.indices += [first, first + 1, first + 2, first, first + 2, first + 3]

    def box(self, center, size, axes=((1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0)), texture_size=1.0):
        """axes: right-handed, of the sides of the box."""
        for axis in range(3):
            u, v = (axis + 1) % 3, (axis + 2) % 3
            for side in (-0.5, 0.5):
                points = []
                for a, b in ((-0.5, -0.5), (0.5, -0.5), (0.5, 0.5), (-0.5, 0.5)):
                    local = [0.0, 0.0, 0.0]
                    local[axis] = side * size[axis]
                    local[u] = (a if side > 0.0 else -a) * size[u]
                    local[v] = b * size[v]
                    points.append(tuple(center[i] + sum(local[k] * axes[k][i] for k in range(3)) for i in range(3)))
                s, t = size[u] / texture_size, size[v] / texture_size
                self.quad(points, ((0.0, t), (s, t), (s, 0.0), (0.0, 0.0)))

    def grid(self, rows, columns, surface):
        """surface(s, t), both in [0, 1], gives a position. The normal goes along d/ds x d/dt."""
        first = len(self.positions)
        step = 1e-3
        for row in range(rows + 1):
            for column in range(columns + 1):
                s, t = column / columns, row / rows
                ds = subtract(surface(min(s + step, 1.0), t), surface(max(s - step, 0.0), t))
                dt = subtract(surface(s, min(t + step, 1.0)), surface(s, max(t - step, 0.0)))
                normal = cross(ds, dt)
                if sum(c * c for c in normal) < 1e-20:  # A pole.
                    inner = min(max(t, 0.02), 0.98)
                    ds = subtract(surface(min(s + step, 1.0), inner), surface(max(s - step, 0.0), inner))
                    dt = subtract(surface(s, inner + step), surface(s, inner - step))
                    normal = cross(ds, dt)
                self.positions.append(surface(s, t))
                self.normals.append(normalized(normal))
                self.uvs.append((s, 1.0 - t))
        for row in range(rows):
            for column in range(columns):
                a = first + row * (columns + 1) + column
                b = a + columns + 1
                self.indices += [a, a + 1, b + 1, a, b + 1, b]


def subtract(a, b):
    return tuple(x - y for x, y in zip(a, b))


def write_model(name, parts):
    """parts: list of (material, shape, texture or None)."""
    views, accessors, materials, primitives, textures = [], [], [], [], []
    for material, shape, texture in parts:
        assert len(shape.positions) < 65536, name
        first = len(accessors)
        for data, size in ((shape.positions, 3), (shape.normals, 3), (shape.uvs, 2)):
            views.append(b"".join(struct.pack(f"<{size}f", *value) for value in data))
            accessors.append({"bufferView": len(views) - 1, "componentType": 5126, "count": len(data),
                              "type": f"VEC{size}"})
        accessors[first]["min"] = [min(p[i] for p in shape.positions) for i in range(3)]
        accessors[first]["max"] = [max(p[i] for p in shape.positions) for i in range(3)]
        views.append(struct.pack(f"<{len(shape.indices)}H", *shape.indices))
        accessors.append({"bufferView": len(views) - 1, "componentType": 5123, "count": len(shape.indices),
                          "type": "SCALAR"})
        if texture is not None:
            if texture not in textures:
                textures.append(texture)
            material = json.loads(json.dumps(material))
            material["pbrMetallicRoughness"]["baseColorTexture"] = {"index": textures.index(texture)}
        materials.append(material)
        primitives.append({"attributes": {"POSITION": first, "NORMAL": first + 1, "TEXCOORD_0": first + 2},
                           "indices": first + 3, "material": len(materials) - 1})
    document = {"materials": materials, "meshes": [{"primitives": primitives}], "nodes": [{"mesh": 0}],
                "scenes": [{"nodes": [0]}], "scene": 0, "accessors": accessors}
    if textures:
        document["images"] = [{"uri": texture} for texture in textures]
        document["textures"] = [{"source": i} for i in range(len(textures))]
    write_glb(VILLAGE / name, document, views)
    print(name, sum(len(shape.indices) for _, shape, _ in parts) // 3, "triangles")


def material(name, color, roughness, metallic=0.0, **extra):
    return {"name": name, "pbrMetallicRoughness": {"baseColorFactor": [*color, 1.0], "metallicFactor": metallic,
                                                   "roughnessFactor": roughness}, **extra}


def masked(name, roughness):
    return material(name, (1.0, 1.0, 1.0), roughness, alphaMode="MASK", alphaCutoff=0.5, doubleSided=True)


WOOD = material("Wood", (0.23, 0.14, 0.08), 0.8)
IRON = material("Iron", (0.06, 0.06, 0.07), 0.5, 1.0)


def noise_texture(name, size, low, high, seed, octaves=(8, 16, 32, 64)):
    """Tileable value noise between two colors, from 0 to 255."""
    generator = random.Random(seed)
    layers = [[[generator.random() for _ in range(n)] for _ in range(n)] for n in octaves]
    pixels = bytearray()
    for y in range(size):
        for x in range(size):
            total, weights = 0.0, 0.0
            for index, (n, layer) in enumerate(zip(octaves, layers)):
                u, v = x * n / size, y * n / size
                i, j, fu, fv = int(u), int(v), u % 1.0, v % 1.0
                fu, fv = fu * fu * (3.0 - 2.0 * fu), fv * fv * (3.0 - 2.0 * fv)
                a = layer[j][i] * (1.0 - fu) + layer[j][(i + 1) % n] * fu
                b = layer[(j + 1) % n][i] * (1.0 - fu) + layer[(j + 1) % n][(i + 1) % n] * fu
                weight = 0.75 ** index
                total += (a * (1.0 - fv) + b * fv) * weight
                weights += weight
            t = min(max((total / weights - 0.5) * 2.2 + 0.5, 0.0), 1.0)
            pixels += bytes(int(l + (h - l) * t) for l, h in zip(low, high))
    write_png(VILLAGE / name, size, size, pixels)


# The windows of the house: center in its wall, and which wall by the direction that it faces.
WINDOWS = [(x, y, side) for side in (-1.0, 1.0) for x, y in ((-2.6, 1.5), (2.6, 1.5), (-1.3, 3.9), (1.3, 3.9))]
HOUSE = (8.0, 5.2, 6.0)  # Of the walls, meters. The front looks at +Z, with its door in the middle.


def house():
    width, height, depth = HOUSE
    plaster, wood, tiles, stone = Shape(), Shape(), Shape(), Shape()
    generator = random.Random(1)
    ridge = 3.2
    for side in (-1.0, 1.0):
        z = side * depth / 2
        plaster.quad([(-side * width / 2, 0.0, z), (side * width / 2, 0.0, z), (side * width / 2, height, z),
                      (-side * width / 2, height, z)], ((0.0, 2.6), (4.0, 2.6), (4.0, 0.0), (0.0, 0.0)))
        x = side * width / 2
        plaster.quad([(x, 0.0, side * depth / 2), (x, 0.0, -side * depth / 2), (x, height, -side * depth / 2),
                      (x, height, side * depth / 2)], ((0.0, 2.6), (3.0, 2.6), (3.0, 0.0), (0.0, 0.0)))
        first = len(plaster.positions)
        plaster.positions += [(x, height, side * depth / 2), (x, height, -side * depth / 2), (x, height + ridge, 0.0)]
        plaster.normals += [(side, 0.0, 0.0)] * 3
        plaster.uvs += [(0.0, 1.6), (3.0, 1.6), (1.5, 0.0)]
        plaster.indices += [first, first + 1, first + 2]
        # Timber: posts, beams and braces, 4 cm out of the plaster.
        for px in (-3.9, -1.95, 0.75, -0.75, 1.95, 3.9):
            wood.box((px, height / 2, z), (0.2, height, 0.12))
        for py in (0.12, 2.65, height - 0.1):
            wood.box((0.0, py, z), (width + 0.1, 0.2, 0.14))
        for pz in (-2.9, 0.0, 2.9):
            wood.box((x, height / 2, pz), (0.12, height, 0.2))
        for py in (0.12, 2.65, height - 0.1):
            wood.box((x, py, 0.0), (0.14, 0.2, depth + 0.1))
        wood.box((x, height + ridge / 2, 0.0), (0.12, ridge, 0.18))
    for x, y, side in WINDOWS:
        z = side * (depth / 2 + 0.03)
        for dx in (-0.5, 0.0, 0.5):
            wood.box((x + dx, y, z), (0.07, 1.2, 0.1))
        for dy in (-0.6, 0.0, 0.6):
            wood.box((x, y + dy, z), (1.07, 0.07, 0.1))
        for shutter in (-0.85, 0.85):
            for slat in range(9):
                wood.box((x + shutter, y - 0.52 + slat * 0.13, z), (0.55, 0.11, 0.05))
    for plank in range(7):
        wood.box((-0.54 + plank * 0.18, 1.05, depth / 2 + 0.05), (0.165, 2.1, 0.08))
    stone.box((0.0, 0.08, depth / 2 + 0.45), (1.6, 0.16, 0.9))
    # A footing of stones, and a chimney of bricks.
    for side in (-1.0, 1.0):
        for i in range(16):
            stone.box((-3.75 + i * 0.5, 0.2, side * (depth / 2 + 0.05)),
                      (0.47, 0.36 + generator.uniform(-0.03, 0.05), 0.2 + generator.uniform(0.0, 0.05)))
    for row in range(26):
        for i in range(3):
            shift = 0.13 if row % 2 else 0.0
            for face in (-0.34, 0.34):
                stone.box((2.4 - 0.26 + i * 0.26 + shift * 0.5, height + 1.2 + row * 0.1, 0.9 + face), (0.25, 0.09, 0.12))
                stone.box((2.4 + face, height + 1.2 + row * 0.1, 0.9 - 0.26 + i * 0.26 + shift * 0.5), (0.12, 0.09, 0.25))
    # Each tile of the roof is a curved plate with its front edge.
    slope = math.hypot(depth / 2, ridge)
    down = (0.0, -ridge / slope, depth / 2 / slope)
    out = (0.0, depth / 2 / slope, ridge / slope)
    rows, columns = 17, 40
    length, tile_width = (slope + 0.6) / rows, (width + 0.8) / columns
    for side in (1.0, -1.0):
        for row in range(rows):
            for column in range(columns):
                lift = 0.045 + generator.uniform(-0.006, 0.008)
                turn = generator.uniform(-0.02, 0.02)
                left = -(width + 0.8) / 2 + column * tile_width + (0.5 * tile_width if row % 2 else 0.0)

                def surface(s, t):
                    along = (row + 1.12 - 1.12 * t) * length
                    over = 0.02 + lift * (1.0 - t) + 0.035 * math.sin(math.pi * s)
                    x = left + s * tile_width + turn * (1.0 - t)
                    y = height + ridge + down[1] * along + out[1] * over
                    z = down[2] * along + out[2] * over
                    return (x * side, y, z * side)

                tiles.grid(1, 5, surface)
                for i in range(5):
                    a, b = surface(i / 5, 0.0), surface((i + 1) / 5, 0.0)
                    tiles.quad([(a[0], a[1] - 0.035, a[2]), (b[0], b[1] - 0.035, b[2]), b, a])
    write_model("House.glb", [(material("Plaster", (0.75, 0.7, 0.6), 0.9), plaster, "Plaster.png"), (WOOD, wood, None),
                              (material("RoofTiles", (0.42, 0.15, 0.08), 0.75), tiles, None),
                              (material("Stone", (0.36, 0.34, 0.31), 0.9), stone, None)])

    glass = Shape()
    for x, y, side in WINDOWS:
        z = side * (depth / 2 + 0.045)
        glass.quad([(x - side * 0.5, y - 0.6, z), (x + side * 0.5, y - 0.6, z), (x + side * 0.5, y + 0.6, z),
                    (x - side * 0.5, y + 0.6, z)])
    pane = material("WindowGlass", (0.55, 0.42, 0.22), 0.08, alphaMode="BLEND")
    pane["pbrMetallicRoughness"]["baseColorFactor"][3] = 0.4
    write_model("HouseGlass.glb", [(pane, glass, None)])


def street():
    """4 x 4 m of round stones, in rows that repeat."""
    stones, sand = Shape(), Shape()
    generator = random.Random(2)
    count = 18
    size = 4.0 / count
    for row in range(count):
        for column in range(count):
            # Centered in the quincunx, wrapped, so that the patches join.
            x = -2.0 + (column + 0.5) * size
            z = -2.0 + (row + 0.5) * size
            half_x, half_z = size * generator.uniform(0.43, 0.48), size * generator.uniform(0.43, 0.48)
            top = generator.uniform(0.028, 0.042)

            def surface(s, t):
                u, v = 2.0 * s - 1.0, 1.0 - 2.0 * t
                return (x + u * half_x, top * (1.0 - u ** 4) * (1.0 - v ** 4), z + v * half_z)

            stones.grid(6, 6, surface)
    sand.quad([(-2.0, 0.005, 2.0), (2.0, 0.005, 2.0), (2.0, 0.005, -2.0), (-2.0, 0.005, -2.0)])
    write_model("Street.glb", [(material("Cobbles", (0.33, 0.31, 0.29), 0.7), stones, None),
                               (material("Sand", (0.25, 0.21, 0.16), 0.95), sand, None)])


def rock():
    """A subdivided octahedron with noise, 2 m wide."""
    generator = random.Random(3)
    waves = [(normalized(tuple(generator.uniform(-1.0, 1.0) for _ in range(3))), generator.uniform(1.5, 14.0),
              generator.uniform(0.0, 6.28)) for _ in range(40)]

    def place(direction):
        radius = 1.0 + sum(0.22 / frequency * math.sin(frequency * sum(a * b for a, b in zip(axis, direction)) + phase)
                           for axis, frequency, phase in waves)
        return (direction[0] * radius, direction[1] * radius * 0.7, direction[2] * radius * 0.85)

    shape = Shape()

    def surface(s, t):
        azimuth, polar = 2.0 * math.pi * s, math.pi * (1.0 - t)
        if s >= 1.0:
            azimuth = 0.0
        return place((math.sin(polar) * math.sin(azimuth), math.cos(polar), math.sin(polar) * math.cos(azimuth)))

    shape.grid(72, 120, surface)
    write_model("Rock.glb", [(material("Rock", (0.4, 0.38, 0.35), 0.9), shape, "Rock.png")])


def leaves_texture(name, size, count, seed, colors, blades=False):
    generator = random.Random(seed)
    pixels = bytearray((*colors[0], 0) * (size * size))
    for _ in range(count):
        shade = generator.uniform(0.65, 1.3)
        color = [min(int(c * shade), 255) for c in generator.choice(colors)]
        if blades:
            root, tip = generator.uniform(0.15, 0.85) * size, generator.uniform(-0.22, 0.22) * size
            tall, thick = generator.uniform(0.5, 0.98) * size, generator.uniform(0.012, 0.024) * size
            for y in range(int(size - tall), size):
                t = (size - y) / tall
                center, half = root + tip * t * t, thick * (1.0 - t) + 0.4
                for x in range(max(int(center - half), 0), min(int(center + half) + 1, size)):
                    pixels[(y * size + x) * 4:(y * size + x) * 4 + 4] = bytes((*[int(c * (0.55 + 0.45 * t)) for c in color], 255))
            continue
        angle = generator.uniform(0.0, math.pi)
        a, b = 0.075 * size, 0.034 * size
        cx, cy = generator.uniform(a, size - a), generator.uniform(a, size - a)
        for y in range(int(cy - a), int(cy + a) + 1):
            for x in range(int(cx - a), int(cx + a) + 1):
                u = (x - cx) * math.cos(angle) + (y - cy) * math.sin(angle)
                v = (y - cy) * math.cos(angle) - (x - cx) * math.sin(angle)
                if (u / a) ** 2 + (v / b) ** 2 < 1.0 and 0 <= x < size and 0 <= y < size:
                    pixels[(y * size + x) * 4:(y * size + x) * 4 + 4] = bytes((*color, 255))
    write_png(VILLAGE / name, size, size, pixels, 4)


def cards(shape, generator, center, radii, count, half_sizes):
    """Cards of leaves in an ellipsoid, denser at its surface, with the normals of the ellipsoid: they shade as a volume."""
    for _ in range(count):
        direction = normalized(tuple(generator.gauss(0.0, 1.0) for _ in range(3)))
        distance = generator.uniform(0.45, 1.0) ** 0.5
        place = tuple(c + d * r * distance for c, d, r in zip(center, direction, radii))
        side = normalized(tuple(generator.gauss(0.0, 1.0) for _ in range(3)))
        up = normalized(cross(side, normalized(tuple(generator.gauss(0.0, 1.0) for _ in range(3)))))
        half = generator.uniform(*half_sizes)
        shape.quad([tuple(c + half * (u * s + v * t) for c, s, t in zip(place, side, up))
                    for u, v in ((-1.0, -1.0), (1.0, -1.0), (1.0, 1.0), (-1.0, 1.0))])


def tube(shape, start, end, first_radius, last_radius, sides, rows=1):
    axis = normalized(subtract(end, start))
    side = normalized(cross(axis, (0.0, 0.0, 1.0) if abs(axis[2]) < 0.9 else (1.0, 0.0, 0.0)))
    other = cross(axis, side)

    def surface(s, t):
        angle = 2.0 * math.pi * (s % 1.0)
        radius = first_radius + (last_radius - first_radius) * t
        return tuple(a + (b - a) * t + radius * (math.cos(angle) * u + math.sin(angle) * v)
                     for a, b, u, v in zip(start, end, side, other))

    shape.grid(rows, sides, surface)


def plants():
    generator = random.Random(4)
    bark, crown = Shape(), Shape()
    tube(bark, (0.0, -0.1, 0.0), (0.1, 3.6, 0.0), 0.3, 0.17, 14, 6)
    for i in range(9):
        angle = i * 2.4
        end = (1.9 * math.cos(angle), 4.4 + 0.35 * i, 1.9 * math.sin(angle))
        tube(bark, (0.08, 2.4 + 0.15 * i, 0.0), end, 0.1, 0.03, 8, 3)
        cards(crown, generator, end, (1.5, 1.1, 1.5), 62, (0.28, 0.48))
    cards(crown, generator, (0.1, 6.6, 0.0), (2.2, 1.7, 2.2), 160, (0.3, 0.5))
    write_model("Oak.glb", [(material("Bark", (0.2, 0.14, 0.09), 0.9), bark, None),
                            (masked("OakLeaves", 0.75), crown, "OakLeaves.png")])

    bush = Shape()
    cards(bush, generator, (0.0, 0.45, 0.0), (0.7, 0.5, 0.7), 90, (0.16, 0.28))
    write_model("Bush.glb", [(masked("BushLeaves", 0.75), bush, "OakLeaves.png")])

    grass = Shape()
    for _ in range(110):
        x, z, angle = generator.uniform(-1.0, 1.0), generator.uniform(-1.0, 1.0), generator.uniform(0.0, math.pi)
        half, tall = generator.uniform(0.14, 0.24), generator.uniform(0.18, 0.42)
        for turn in (0.0, math.pi / 2):
            u, v = half * math.cos(angle + turn), half * math.sin(angle + turn)
            # The normal of the ground: grass shades as the meadow that it covers.
            grass.quad([(x - u, -0.02, z - v), (x + u, -0.02, z + v), (x + u, tall, z + v), (x - u, tall, z - v)],
                       normal=(0.0, 1.0, 0.0))
    write_model("Grass.glb", [(masked("Grass", 0.85), grass, "Grass.png")])


def props():
    iron, wood = Shape(), Shape()
    tube(iron, (0.0, 0.0, 0.0), (0.0, 0.5, 0.0), 0.12, 0.07, 16)
    tube(iron, (0.0, 0.5, 0.0), (0.0, 3.6, 0.0), 0.05, 0.04, 16, 4)
    iron.box((0.0, 3.62, 0.0), (0.34, 0.04, 0.34))
    iron.box((0.0, 4.14, 0.0), (0.4, 0.04, 0.4))
    iron.box((0.0, 4.2, 0.0), (0.24, 0.08, 0.24))
    for x in (-0.15, 0.15):
        for z in (-0.15, 0.15):
            iron.box((x, 3.88, z), (0.02, 0.5, 0.02))
    write_model("Lamp.glb", [(IRON, iron, None)])

    hoops = Shape()

    def radius(y):
        return 0.3 + 0.08 * (1.0 - (2.0 * y / 0.95 - 1.0) ** 2)

    for stave in range(20):
        begin = 2.0 * math.pi * stave / 20

        def surface(s, t):
            angle, y = begin + 2.0 * math.pi / 20 * (0.03 + 0.94 * s), 0.95 * t
            r = radius(y) + 0.006 * math.sin(math.pi * s)
            return (r * math.sin(angle), y, r * math.cos(angle))

        wood.grid(12, 4, surface)
    for y in (0.12, 0.3, 0.65, 0.83):
        hoops.grid(4, 48, lambda s, t: ((radius(y) + 0.014) * math.sin(2.0 * math.pi * (s % 1.0)), y - 0.025 + 0.05 * t,
                                        (radius(y) + 0.014) * math.cos(2.0 * math.pi * (s % 1.0))))
    wood.grid(1, 40, lambda s, t: (0.3 * (1.0 - t) * math.sin(2.0 * math.pi * (s % 1.0)), 0.92,
                                   0.3 * (1.0 - t) * math.cos(2.0 * math.pi * (s % 1.0))))
    write_model("Barrel.glb", [(WOOD, wood, None), (IRON, hoops, None)])

    cloth, skin = Shape(), Shape()

    def ellipsoid(shape, center, radii, rows, columns):
        def surface(s, t):
            azimuth, polar = 2.0 * math.pi * (s % 1.0), math.pi * (1.0 - t)
            return (center[0] + radii[0] * math.sin(polar) * math.sin(azimuth), center[1] + radii[1] * math.cos(polar),
                    center[2] + radii[2] * math.sin(polar) * math.cos(azimuth))
        shape.grid(rows, columns, surface)

    ellipsoid(cloth, (0.0, 1.15, 0.0), (0.24, 0.4, 0.17), 28, 40)
    tube(cloth, (0.0, 0.25, 0.0), (0.0, 1.05, 0.0), 0.34, 0.2, 40, 12)
    for x in (-1.0, 1.0):
        tube(cloth, (x * 0.24, 1.4, 0.0), (x * 0.34, 0.95, 0.12), 0.07, 0.06, 16, 6)
        ellipsoid(skin, (x * 0.35, 0.9, 0.14), (0.05, 0.08, 0.05), 10, 14)
        ellipsoid(cloth, (x * 0.12, 0.08, 0.05), (0.07, 0.09, 0.14), 12, 16)
        tube(cloth, (x * 0.12, 0.08, 0.0), (x * 0.12, 0.5, 0.0), 0.07, 0.09, 14, 3)
    ellipsoid(skin, (0.0, 1.66, 0.0), (0.11, 0.14, 0.12), 24, 32)
    ellipsoid(cloth, (0.0, 1.75, -0.01), (0.2, 0.05, 0.2), 14, 32)
    write_model("Villager.glb", [(material("Cloth", (0.16, 0.2, 0.32), 0.9), cloth, None),
                                 (material("Skin", (0.62, 0.4, 0.29), 0.55), skin, None)])

    sails = Shape()
    for i in range(4):
        angle = i * math.pi / 2
        out, side = (math.cos(angle), math.sin(angle), 0.0), (-math.sin(angle), math.cos(angle), 0.0)
        axes = (out, side, (0.0, 0.0, 1.0))
        sails.box(tuple(3.6 * c for c in out), (7.2, 0.16, 0.16), axes)
        for bar in range(16):
            sails.box(tuple((1.3 + bar * 0.39) * a + 0.75 * b for a, b in zip(out, side)), (0.05, 1.5, 0.05), axes)
        for bar in (0.4, 0.8, 1.2, 1.5):
            sails.box(tuple(4.2 * a + bar * b for a, b in zip(out, side)), (5.9, 0.05, 0.05), axes)
    write_model("Sails.glb", [(WOOD, sails, None)])


def meadow():
    """A square of 1 m that the scene scales to 500, with a texture that repeats every 5."""
    ground = Shape()
    ground.quad([(-0.5, 0.0, 0.5), (0.5, 0.0, 0.5), (0.5, 0.0, -0.5), (-0.5, 0.0, -0.5)],
                ((0.0, 100.0), (100.0, 100.0), (100.0, 0.0), (0.0, 0.0)))
    write_model("Meadow.glb", [(material("Meadow", (1.0, 1.0, 1.0), 0.95), ground, "Meadow.png")])


if __name__ == "__main__":
    VILLAGE.mkdir(exist_ok=True)
    noise_texture("Meadow.png", 256, (52, 66, 26), (104, 112, 52), 11)
    noise_texture("Plaster.png", 256, (196, 188, 172), (246, 240, 228), 12)
    noise_texture("Rock.png", 256, (120, 116, 108), (235, 230, 220), 13)
    leaves_texture("OakLeaves.png", 256, 95, 14, [(66, 104, 34), (84, 118, 40), (52, 88, 30)])
    leaves_texture("Grass.png", 256, 46, 15, [(92, 118, 44), (110, 126, 56), (74, 102, 36)], blades=True)
    house()
    street()
    rock()
    plants()
    props()
    meadow()
