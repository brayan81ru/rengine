#!/usr/bin/env python3
"""Generates the source assets of the 3D scene of Sandbox. Everything is original work of the project.

Writes, under Projects/Sandbox/Assets: Props/Floor.glb, Props/FloorTiles.png, Props/MaterialGrid.glb, Props/Knot.glb,
Props/GlassPanes.glb, Props/GlassBall.glb, Props/Ground.glb, Props/Block.glb, Props/Panel.glb, Props/Fence.glb,
Props/Fence.png, Props/Tree.glb, Props/Leaves.png and Environment/Sky.hdr. The results are committed, so this only
runs after changing it (standard library only).
"""
import json
import math
import pathlib
import random
import struct
import zlib

ASSETS = pathlib.Path(__file__).resolve().parent.parent / "Assets"

GRID_METALLIC = [0.0, 0.25, 0.5, 0.75, 1.0]  # One row each, from the bottom.
GRID_ROUGHNESS = [0.05, 0.2, 0.35, 0.5, 0.65, 0.8, 1.0]  # One column each, from the left.
GRID_SPACING = 1.15
GRID_BASE_COLOR = [1.0, 0.71, 0.29, 1.0]  # Linear.


def write_glb(path, document, views):
    """views: list of bytes, one buffer view each."""
    binary = bytearray()
    document["bufferViews"] = []
    for data in views:
        document["bufferViews"].append({"buffer": 0, "byteOffset": len(binary), "byteLength": len(data)})
        binary += data
        binary += b"\0" * (-len(binary) % 4)
    document["buffers"] = [{"byteLength": len(binary)}]
    document["asset"] = {"version": "2.0", "generator": "Reality Engine Sandbox"}
    text = json.dumps(document, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    total = 12 + 8 + len(text) + 8 + len(binary)
    with open(path, "wb") as file:
        file.write(struct.pack("<4sII", b"glTF", 2, total))
        file.write(struct.pack("<I4s", len(text), b"JSON") + text)
        file.write(struct.pack("<I4s", len(binary), b"BIN\0") + bytes(binary))


def geometry(positions, normals, uvs, indices):
    views = [
        b"".join(struct.pack("<3f", *p) for p in positions),
        b"".join(struct.pack("<3f", *n) for n in normals),
        b"".join(struct.pack("<2f", *t) for t in uvs),
        struct.pack(f"<{len(indices)}H", *indices),
    ]
    low = [min(p[i] for p in positions) for i in range(3)]
    high = [max(p[i] for p in positions) for i in range(3)]
    accessors = [
        {"bufferView": 0, "componentType": 5126, "count": len(positions), "type": "VEC3", "min": low, "max": high},
        {"bufferView": 1, "componentType": 5126, "count": len(normals), "type": "VEC3"},
        {"bufferView": 2, "componentType": 5126, "count": len(uvs), "type": "VEC2"},
        {"bufferView": 3, "componentType": 5123, "count": len(indices), "type": "SCALAR"},
    ]
    return views, accessors


def primitive(material):
    return {"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3, "material": material}


def write_png(path, width, height, pixels, channels=3):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    rows = b"".join(b"\0" + bytes(pixels[y * width * channels:(y + 1) * width * channels]) for y in range(height))
    color_type = 2 if channels == 3 else 6
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, color_type, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def floor():
    """A square of 1 m, scaled by the scene, with a 2x2 block of tiles repeated 12 times per side."""
    size = 256
    pixels = bytearray()
    for y in range(size):
        for x in range(size):
            half = size // 2
            grout = min(x % half, half - 1 - x % half, y % half, half - 1 - y % half) < 2
            light = (x // half + y // half) % 2 == 0
            noise = ((x * 7919 + y * 104729) >> 3) % 7 - 3
            value = 70 if grout else (150 if light else 122) + noise
            pixels += bytes((value, value, value + 3))
    write_png(ASSETS / "Props" / "FloorTiles.png", size, size, pixels)

    positions = [(-0.5, 0.0, -0.5), (0.5, 0.0, -0.5), (0.5, 0.0, 0.5), (-0.5, 0.0, 0.5)]
    uvs = [(0.0, 0.0), (12.0, 0.0), (12.0, 12.0), (0.0, 12.0)]
    views, accessors = geometry(positions, [(0.0, 1.0, 0.0)] * 4, uvs, [0, 2, 1, 0, 3, 2])
    write_glb(ASSETS / "Props" / "Floor.glb", {
        "images": [{"uri": "FloorTiles.png"}],
        "textures": [{"source": 0}],
        "materials": [{"name": "Tiles", "pbrMetallicRoughness": {
            "baseColorTexture": {"index": 0}, "metallicFactor": 0.0, "roughnessFactor": 0.6}}],
        "meshes": [{"primitives": [primitive(0)]}],
        "nodes": [{"mesh": 0}], "scenes": [{"nodes": [0]}], "scene": 0,
        "accessors": accessors,
    }, views)


def write_mesh(name, material, shape, texture=None):
    views, accessors = shape
    document = {
        "materials": [material], "meshes": [{"primitives": [primitive(0)]}],
        "nodes": [{"mesh": 0}], "scenes": [{"nodes": [0]}], "scene": 0, "accessors": accessors,
    }
    if texture is not None:
        document["images"] = [{"uri": texture}]
        document["textures"] = [{"source": 0}]
    write_glb(ASSETS / "Props" / name, document, views)


def quads(corners):
    """corners: for each quad, its four corners counterclockwise from the bottom left one, and its texture coordinates or
    None for the whole texture."""
    positions, normals, uvs, indices = [], [], [], []
    for points, coordinates in corners:
        first = len(positions)
        side = tuple(b - a for a, b in zip(points[0], points[1]))
        up = tuple(b - a for a, b in zip(points[0], points[3]))
        positions += points
        normals += [normalized(cross(side, up))] * 4
        uvs += coordinates or [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)]
        indices += [first, first + 1, first + 2, first, first + 2, first + 3]
    return geometry(positions, normals, uvs, indices)


def ground():
    """The tiles of the floor, of 2 m, in a square of 1 m that the scene scales to 400."""
    positions = [(-0.5, 0.0, 0.5), (0.5, 0.0, 0.5), (0.5, 0.0, -0.5), (-0.5, 0.0, -0.5)]
    uvs = [(0.0, 200.0), (200.0, 200.0), (200.0, 0.0), (0.0, 0.0)]
    write_mesh("Ground.glb", {"name": "Ground", "pbrMetallicRoughness": {
        "baseColorTexture": {"index": 0}, "metallicFactor": 0.0, "roughnessFactor": 0.7}},
        quads([(positions, uvs)]), "FloorTiles.png")


PLASTER = {"name": "Plaster", "pbrMetallicRoughness": {
    "baseColorFactor": [0.62, 0.58, 0.52, 1.0], "metallicFactor": 0.0, "roughnessFactor": 0.85}}


def block():
    """A box of 1 m centered on the origin."""
    faces = []
    for axis in range(3):
        for side in (-0.5, 0.5):
            corners = []
            for u, v in ((-0.5, -0.5), (0.5, -0.5), (0.5, 0.5), (-0.5, 0.5)):
                corner = [0.0, 0.0, 0.0]
                corner[axis] = side
                corner[(axis + 1) % 3] = u if side > 0.0 else -u
                corner[(axis + 2) % 3] = v
                corners.append(tuple(corner))
            faces.append((corners, None))
    write_mesh("Block.glb", PLASTER, quads(faces))


def panel():
    """A square of 1 m that faces +Z, with only one side."""
    write_mesh("Panel.glb", PLASTER, quads([([(-0.5, -0.5, 0.0), (0.5, -0.5, 0.0), (0.5, 0.5, 0.0), (-0.5, 0.5, 0.0)],
                                             None)]))


def fence():
    """A wire fence of 2 x 1.5 m on the floor, with holes of 10 cm: masked."""
    size = 256
    pixels = bytearray()
    for y in range(size):
        for x in range(size):
            wire = min((x + y) % 32, (x - y) % 32) < 5
            pixels += bytes((150, 155, 160, 255 if wire else 0))
    write_png(ASSETS / "Props" / "Fence.png", size, size, pixels, 4)
    uvs = [(0.0, 1.875), (2.5, 1.875), (2.5, 0.0), (0.0, 0.0)]
    write_mesh("Fence.glb", {"name": "Fence", "alphaMode": "MASK", "alphaCutoff": 0.5, "doubleSided": True,
                             "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.0,
                                                      "roughnessFactor": 0.5}},
               quads([([(-1.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.5, 0.0), (-1.0, 1.5, 0.0)], uvs)]), "Fence.png")


def tree():
    """A tree of 5 m: a trunk and a crown of masked leaves, all in one texture whose corner is bark."""
    size = 256
    generator = random.Random(94)
    leaves = [(generator.uniform(24, 232), generator.uniform(24, 232), generator.uniform(0.0, math.pi),
               generator.uniform(0.7, 1.3)) for _ in range(46)]
    pixels = bytearray()
    for y in range(size):
        for x in range(size):
            color = (70, 110, 40, 0)
            for cx, cy, angle, shade in leaves:
                u = (x - cx) * math.cos(angle) + (y - cy) * math.sin(angle)
                v = (y - cy) * math.cos(angle) - (x - cx) * math.sin(angle)
                if (u / 21.0) ** 2 + (v / 9.0) ** 2 < 1.0:
                    color = (int(70 * shade), int(120 * shade), int(38 * shade), 255)
            if x < 16 and y < 16:
                color = (96, 72, 50, 255)
            pixels += bytes(color)
    write_png(ASSETS / "Props" / "Leaves.png", size, size, pixels, 4)

    faces = []
    bark = [(0.02, 0.04), (0.04, 0.04), (0.04, 0.02), (0.02, 0.02)]
    for i in range(8):
        a, b = 2.0 * math.pi * i / 8, 2.0 * math.pi * (i + 1) / 8
        faces.append(([(0.14 * math.sin(a), 0.0, 0.14 * math.cos(a)), (0.14 * math.sin(b), 0.0, 0.14 * math.cos(b)),
                       (0.07 * math.sin(b), 3.2, 0.07 * math.cos(b)), (0.07 * math.sin(a), 3.2, 0.07 * math.cos(a))],
                      bark))
    for _ in range(90):
        while True:
            center = tuple(generator.uniform(-1.0, 1.0) for _ in range(3))
            if sum(c * c for c in center) < 1.0:
                break
        center = (center[0] * 1.5, 3.4 + center[1] * 1.3, center[2] * 1.5)
        side = normalized(tuple(generator.uniform(-1.0, 1.0) for _ in range(3)))
        up = normalized(cross(side, normalized(tuple(generator.uniform(-1.0, 1.0) for _ in range(3)))))
        half = generator.uniform(0.35, 0.55)
        faces.append(([tuple(c + half * (u * s + v * t) for c, s, t in zip(center, side, up))
                       for u, v in ((-1.0, -1.0), (1.0, -1.0), (1.0, 1.0), (-1.0, 1.0))], None))
    write_mesh("Tree.glb", {"name": "Tree", "alphaMode": "MASK", "alphaCutoff": 0.5, "doubleSided": True,
                            "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.0,
                                                     "roughnessFactor": 0.8}}, quads(faces), "Leaves.png")


def sphere(rings, segments):
    """Of 1 m, centered on the origin."""
    positions, normals, uvs, indices = [], [], [], []
    for ring in range(rings + 1):
        polar = math.pi * ring / rings
        for segment in range(segments + 1):
            azimuth = 2.0 * math.pi * segment / segments
            normal = (math.sin(polar) * math.sin(azimuth), math.cos(polar), math.sin(polar) * math.cos(azimuth))
            normals.append(normal)
            positions.append(tuple(0.5 * c for c in normal))
            uvs.append((segment / segments, ring / rings))
    for ring in range(rings):
        for segment in range(segments):
            a = ring * (segments + 1) + segment
            b = a + segments + 1
            if ring != 0:
                indices += [a, b, a + 1]
            if ring != rings - 1:
                indices += [a + 1, b, b + 1]
    return geometry(positions, normals, uvs, indices)


def material_grid():
    """Spheres of 1 m that share their vertices and differ only in roughness and metallic."""
    views, accessors = sphere(24, 32)

    materials, meshes, nodes = [], [], []
    for row, metallic in enumerate(GRID_METALLIC):
        for column, roughness in enumerate(GRID_ROUGHNESS):
            index = len(materials)
            materials.append({"name": f"Metal{row}Rough{column}", "pbrMetallicRoughness": {
                "baseColorFactor": GRID_BASE_COLOR, "metallicFactor": metallic, "roughnessFactor": roughness}})
            meshes.append({"primitives": [primitive(index)]})
            x = (column - (len(GRID_ROUGHNESS) - 1) / 2) * GRID_SPACING
            nodes.append({"mesh": index, "translation": [round(x, 4), round(row * GRID_SPACING, 4), 0.0]})
    write_glb(ASSETS / "Props" / "MaterialGrid.glb", {
        "materials": materials, "meshes": meshes, "nodes": nodes,
        "scenes": [{"nodes": list(range(len(nodes)))}], "scene": 0, "accessors": accessors,
    }, views)


def knot():
    """A torus knot of 1 m and 65536 triangles, with a rope pattern: enough detail for the clusters of the mesh to
    matter. Its vertices are on both sides of the seams of the texture coordinates."""
    along, around = 512, 64
    turns = 24.0  # Of the strands of the rope, in the whole length.

    def center(t):
        radius = 0.33 + 0.12 * math.cos(3.0 * t)
        return (radius * math.cos(2.0 * t), 0.15 * math.sin(3.0 * t), radius * math.sin(2.0 * t))

    def surface(s, r):
        t, angle = 2.0 * math.pi * s, 2.0 * math.pi * r
        here, ahead = center(t), center(t + 1e-4)
        tangent = normalized(tuple(b - a for a, b in zip(here, ahead)))
        side = normalized(cross(tangent, (0.0, 1.0, 0.0)))
        up = cross(side, tangent)
        radius = 0.07 + 0.009 * math.cos(5.0 * angle + turns * t)
        return tuple(c + radius * (math.cos(angle) * a + math.sin(angle) * b) for c, a, b in zip(here, side, up))

    positions, normals, uvs, indices = [], [], [], []
    for i in range(along + 1):
        for j in range(around + 1):
            # The same values, and not only near ones, on both sides of a seam.
            s, r = (i % along) / along, (j % around) / around
            step = 1e-4
            ds = tuple(a - b for a, b in zip(surface(s + step, r), surface(s - step, r)))
            dr = tuple(a - b for a, b in zip(surface(s, r + step), surface(s, r - step)))
            positions.append(surface(s, r))
            normals.append(normalized(cross(ds, dr)))
            uvs.append((16.0 * i / along, j / around))
    for i in range(along):
        for j in range(around):
            a = i * (around + 1) + j
            b = a + around + 1
            indices += [a, b, a + 1, a + 1, b, b + 1]
    views, accessors = geometry(positions, normals, uvs, indices)
    write_glb(ASSETS / "Props" / "Knot.glb", {
        "materials": [{"name": "Copper", "pbrMetallicRoughness": {
            "baseColorFactor": [0.95, 0.55, 0.42, 1.0], "metallicFactor": 1.0, "roughnessFactor": 0.35}}],
        "meshes": [{"primitives": [primitive(0)]}],
        "nodes": [{"mesh": 0}], "scenes": [{"nodes": [0]}], "scene": 0,
        "accessors": accessors,
    }, views)


def glass(name, color, alpha, two_sided):
    return {"name": name, "alphaMode": "BLEND", "doubleSided": two_sided, "pbrMetallicRoughness": {
        "baseColorFactor": [*color, alpha], "metallicFactor": 0.0, "roughnessFactor": 0.08}}


def glass_panes():
    """Three upright panes, each one behind the previous one and to its right, with their origin on the floor."""
    colors = [("Red", (0.9, 0.08, 0.05)), ("Green", (0.05, 0.75, 0.15)), ("Blue", (0.05, 0.2, 0.9))]
    positions = [(-0.5, 0.0, 0.0), (0.5, 0.0, 0.0), (0.5, 1.5, 0.0), (-0.5, 1.5, 0.0)]
    uvs = [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)]
    views, accessors = geometry(positions, [(0.0, 0.0, 1.0)] * 4, uvs, [0, 1, 2, 0, 2, 3])
    write_glb(ASSETS / "Props" / "GlassPanes.glb", {
        "materials": [glass(name, color, 0.45, True) for name, color in colors],
        "meshes": [{"primitives": [primitive(i)]} for i in range(len(colors))],
        "nodes": [{"mesh": i, "translation": [(i - 1) * 0.5, 0.0, (1 - i) * 0.5]} for i in range(len(colors))],
        "scenes": [{"nodes": list(range(len(colors)))}], "scene": 0, "accessors": accessors,
    }, views)


def glass_ball():
    views, accessors = sphere(32, 48)
    write_glb(ASSETS / "Props" / "GlassBall.glb", {
        "materials": [glass("Glass", (0.3, 0.8, 0.9), 0.3, True)],
        "meshes": [{"primitives": [primitive(0)]}],
        "nodes": [{"mesh": 0}], "scenes": [{"nodes": [0]}], "scene": 0, "accessors": accessors,
    }, views)


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def normalized(v):
    length = math.sqrt(sum(c * c for c in v))
    return tuple(c / length for c in v)


def rgbe(red, green, blue):
    largest = max(red, green, blue)
    if largest < 1e-32:
        return bytes(4)
    mantissa, exponent = math.frexp(largest)
    scale = mantissa * 256.0 / largest
    return bytes((int(red * scale), int(green * scale), int(blue * scale), exponent + 128))


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def sky():
    """A clear sky in relative values, without the disc of the Sun: the scene has a directional light for it.
    A few soft bright patches, so that reflections have something to show how rough they are."""
    width, height = 512, 256
    zenith, horizon = (0.22, 0.42, 0.95), (1.05, 1.15, 1.30)
    ground, ground_far = (0.16, 0.13, 0.10), (0.38, 0.34, 0.29)
    patches = [  # Azimuth and elevation in degrees, radius in degrees, color.
        (-110.0, 30.0, 16.0, (3.5, 3.3, 3.0)), (75.0, 45.0, 11.0, (2.4, 2.5, 2.8)),
        (20.0, 34.0, 8.0, (1.7, 1.7, 1.7)), (160.0, 22.0, 20.0, (1.9, 1.9, 2.0)),
        (-35.0, 62.0, 9.0, (2.4, 2.4, 2.5)),
    ]
    centers = []
    for azimuth, elevation, radius, color in patches:
        a, e = math.radians(azimuth), math.radians(elevation)
        centers.append(((math.cos(e) * math.sin(a), math.sin(e), -math.cos(e) * math.cos(a)),
                        math.radians(radius), color))

    data = bytearray(f"#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y {height} +X {width}\n".encode())
    for row in range(height):
        polar = math.pi * (row + 0.5) / height
        for column in range(width):
            azimuth = 2.0 * math.pi * ((column + 0.5) / width - 0.5)
            direction = (math.sin(polar) * math.sin(azimuth), math.cos(polar), -math.sin(polar) * math.cos(azimuth))
            up = direction[1]
            if up >= 0.0:
                color = mix(horizon, zenith, up ** 0.55)
                for center, radius, patch in centers:
                    cosine = max(-1.0, min(1.0, sum(a * b for a, b in zip(direction, center))))
                    t = max(0.0, 1.0 - math.acos(cosine) / radius)
                    color = mix(color, patch, min(1.0, t * 2.0))
            else:
                # Short blend at the horizon, so that it has no jagged edge.
                color = mix(horizon, mix(ground_far, ground, min(1.0, -up * 3.0)), min(1.0, -up * 40.0))
            data += rgbe(*color)
    (ASSETS / "Environment").mkdir(exist_ok=True)
    (ASSETS / "Environment" / "Sky.hdr").write_bytes(bytes(data))


if __name__ == "__main__":
    floor()
    material_grid()
    knot()
    glass_panes()
    glass_ball()
    ground()
    block()
    panel()
    fence()
    tree()
    sky()
