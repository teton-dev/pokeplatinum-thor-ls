#!/usr/bin/env python3
"""Converts the DS cartridge model (a .glb) into the small mesh the pickers draw (CartStage.java).

    cart_mesh.py --info model.glb                      what the model holds (nodes, materials, sizes)
    cart_mesh.py model.glb out.mesh [options]          the conversion

The model is "Nintendo DS Cartridge" by Pcwer (CC BY 4.0, licenses/ds-cartridge-model.txt). The output is the same
triangles, flattened to one list: centred, scaled so the cart is 1 unit tall, turned so that its label faces +Z and
its contacts point down, each vertex with its material's colour. The label's vertices also get texture coordinates
(a flat projection onto the label's rectangle), where the app puts the game's icon. A square is added just over the
flat of the cart's back, with texture coordinates from 2 to 3 (so the app can tell it from the label), for the text
moulded and printed there. The model's faces are double-sided
and some are wound backwards: the app lights whichever side faces the camera.

Mesh file (little-endian): "CRT1", u32 vertex count, u32 index count, f32 label width / height, then per vertex
11 f32 (position xyz, normal xyz, colour rgb, uv), then u16 indices. uv: 0..1 on the label, 2..3 (u) on the back's
square, -1 -1 elsewhere.
Only the Python standard library is used.
"""
import argparse
import json
import math
import struct
import sys


def read_glb(path):
    with open(path, "rb") as f:
        data = f.read()
    magic, version, length = struct.unpack_from("<4sII", data, 0)
    if magic != b"glTF" or version != 2 or length > len(data):
        raise SystemExit(f"{path}: not a glTF 2 binary")
    offset = 12
    doc, blob = None, b""
    while offset + 8 <= length:
        size, kind = struct.unpack_from("<I4s", data, offset)
        chunk = data[offset + 8:offset + 8 + size]
        if kind == b"JSON":
            doc = json.loads(chunk)
        elif kind == b"BIN\x00":
            blob = chunk
        offset += 8 + size + (-size % 4)
    if doc is None:
        raise SystemExit(f"{path}: no JSON chunk")
    return doc, blob


COMPONENTS = {5120: "b", 5121: "B", 5122: "h", 5123: "H", 5125: "I", 5126: "f"}
WIDTHS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def accessor(doc, blob, index):
    acc = doc["accessors"][index]
    view = doc["bufferViews"][acc["bufferView"]]
    fmt = COMPONENTS[acc["componentType"]]
    width = WIDTHS[acc["type"]]
    item = struct.calcsize("<" + fmt * width)
    stride = view.get("byteStride") or item
    start = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
    rows = [struct.unpack_from("<" + fmt * width, blob, start + i * stride) for i in range(acc["count"])]
    return rows if width > 1 else [row[0] for row in rows]


def mat_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def node_matrix(node):
    if "matrix" in node:
        m = node["matrix"]  # column-major
        return [[m[c * 4 + r] for c in range(4)] for r in range(4)]
    tx, ty, tz = node.get("translation", (0, 0, 0))
    x, y, z, w = node.get("rotation", (0, 0, 0, 1))
    sx, sy, sz = node.get("scale", (1, 1, 1))
    rot = [
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)],
    ]
    return [
        [rot[0][0] * sx, rot[0][1] * sy, rot[0][2] * sz, tx],
        [rot[1][0] * sx, rot[1][1] * sy, rot[1][2] * sz, ty],
        [rot[2][0] * sx, rot[2][1] * sy, rot[2][2] * sz, tz],
        [0, 0, 0, 1],
    ]


def point(m, p):
    return tuple(m[i][0] * p[0] + m[i][1] * p[1] + m[i][2] * p[2] + m[i][3] for i in range(3))


def direction(m, d):
    v = [m[i][0] * d[0] + m[i][1] * d[1] + m[i][2] * d[2] for i in range(3)]
    size = math.sqrt(sum(c * c for c in v)) or 1.0
    return tuple(c / size for c in v)


def material_name(doc, index):
    if index is None:
        return "(none)"
    return doc["materials"][index].get("name", f"material{index}")


def material_color(doc, index):
    if index is None:
        return (0.8, 0.8, 0.8)
    pbr = doc["materials"][index].get("pbrMetallicRoughness", {})
    return tuple(pbr.get("baseColorFactor", (0.8, 0.8, 0.8, 1.0))[:3])


def triangles(doc, blob):
    """Every triangle of the default scene, in world space: (material index, [(position, normal) x3])."""
    out = []
    identity = [[1.0 if i == j else 0.0 for j in range(4)] for i in range(4)]

    def visit(index, parent):
        node = doc["nodes"][index]
        world = mat_mul(parent, node_matrix(node))
        if "mesh" in node:
            for prim in doc["meshes"][node["mesh"]]["primitives"]:
                if prim.get("mode", 4) != 4:
                    continue
                positions = accessor(doc, blob, prim["attributes"]["POSITION"])
                normals = accessor(doc, blob, prim["attributes"]["NORMAL"]) if "NORMAL" in prim["attributes"] else None
                indices = accessor(doc, blob, prim["indices"]) if "indices" in prim else list(range(len(positions)))
                for t in range(0, len(indices) - 2, 3):
                    corners = [point(world, positions[i]) for i in indices[t:t + 3]]
                    if normals:
                        ns = [direction(world, normals[i]) for i in indices[t:t + 3]]
                    else:
                        a, b, c = corners
                        u = [b[i] - a[i] for i in range(3)]
                        v = [c[i] - a[i] for i in range(3)]
                        n = direction(identity, (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2],
                                                 u[0] * v[1] - u[1] * v[0]))
                        ns = [n, n, n]
                    out.append((prim.get("material"), list(zip(corners, ns))))
        for child in node.get("children", []):
            visit(child, world)

    scene = doc["scenes"][doc.get("scene", 0)]
    for root in scene["nodes"]:
        visit(root, identity)
    return out


def bounds(points):
    return [min(p[i] for p in points) for i in range(3)], [max(p[i] for p in points) for i in range(3)]


def info(doc, blob):
    tris = triangles(doc, blob)
    lo, hi = bounds([c[0] for _, t in tris for c in t])
    print(f"triangles {len(tris)}  bounds {[round(v, 4) for v in lo]} .. {[round(v, 4) for v in hi]}")
    print("nodes:", [n.get("name") for n in doc["nodes"]])
    for index in sorted({m for m, _ in tris}, key=lambda m: -1 if m is None else m):
        mine = [t for m, t in tris if m == index]
        mlo, mhi = bounds([c[0] for t in mine for c in t])
        normal = [round(sum(c[1][i] for t in mine for c in t) / (3 * len(mine)), 2) for i in range(3)]
        print(f"  material {index} {material_name(doc, index)!r}: {len(mine)} triangles, colour "
              f"{[round(c, 3) for c in material_color(doc, index)]}, bounds {[round(v, 4) for v in mlo]} .. "
              f"{[round(v, 4) for v in mhi]}, mean normal {normal}")
        material = doc["materials"][index] if index is not None else {}
        print("     ", json.dumps({k: v for k, v in material.items() if k != "name"}))


LABEL_LIFT = 0.002

AXES = {"+x": (0, 1), "-x": (0, -1), "+y": (1, 1), "-y": (1, -1), "+z": (2, 1), "-z": (2, -1)}


def convert(doc, blob, out_path, args):
    tris = triangles(doc, blob)
    up_axis, up_sign = AXES[args.up]
    front_axis, front_sign = AXES[args.front]
    if up_axis == front_axis:
        raise SystemExit("--up and --front must be different axes")
    side_axis = 3 - up_axis - front_axis

    def turn(v):
        # Output x = up cross front, so that the result is a rotation (no mirror image)
        up = [0, 0, 0]
        front = [0, 0, 0]
        up[up_axis] = up_sign
        front[front_axis] = front_sign
        right = (up[1] * front[2] - up[2] * front[1], up[2] * front[0] - up[0] * front[2],
                 up[0] * front[1] - up[1] * front[0])
        return (sum(right[i] * v[i] for i in range(3)), up_sign * v[up_axis], front_sign * v[front_axis])

    del side_axis
    turned = [(m, [(turn(p), turn(n)) for p, n in t]) for m, t in tris]
    lo, hi = bounds([c[0] for _, t in turned for c in t])
    centre = [(lo[i] + hi[i]) / 2 for i in range(3)]
    scale = 1.0 / (hi[1] - lo[1])

    def place(p):
        return tuple((p[i] - centre[i]) * scale for i in range(3))

    label = None
    for index in {m for m, _ in turned}:
        if index is not None and material_name(doc, index) == args.label:
            label = index
    if args.label and label is None:
        raise SystemExit(f"no material named {args.label!r} (see --info)")

    label_lo = label_hi = None
    if label is not None:
        # The label's face: its triangles that look forward
        face = [place(p) for m, t in turned if m == label for p, n in t if abs(n[2]) > 0.5]
        if not face:
            raise SystemExit("the label material has no triangle facing --front")
        label_lo, label_hi = bounds(face)

    vertices = {}
    order = []
    indices = []
    for m, t in turned:
        color = tuple(args.tint.get(material_name(doc, m), material_color(doc, m)))
        for p, n in t:
            pos = place(p)
            uv = (-1.0, -1.0)
            if m == label and abs(n[2]) > 0.5:
                # Just clear of the body's own surface under it, which is a hair away in the model
                pos = (pos[0], pos[1], pos[2] + LABEL_LIFT)
                uv = ((pos[0] - label_lo[0]) / (label_hi[0] - label_lo[0]),
                      1.0 - (pos[1] - label_lo[1]) / (label_hi[1] - label_lo[1]))
            key = tuple(round(v, 5) for v in pos + n + color + uv)
            if key not in vertices:
                vertices[key] = len(order)
                order.append(key)
            indices.append(vertices[key])
    # The back's square: on the largest flat that faces away from the label, as large as fits, centred on the cart
    # and against its top edge. Seen from behind, the cart's left is on the right: u runs the other way.
    back_z = min(key[2] for key in order)
    flat = [key for key in order if abs(key[2] - back_z) < 1e-4 and key[5] < -0.99]
    if flat:
        flat_lo, flat_hi = bounds(flat)
        side = min(flat_hi[0] - flat_lo[0], flat_hi[1] - flat_lo[1]) - 0.02
        left = max(flat_lo[0] + 0.01, min(-side / 2, flat_hi[0] - 0.01 - side))
        top = flat_hi[1] - 0.01
        body = min((key for key in flat), key=lambda key: abs(key[0]) + abs(key[1]))[6:9]
        corners = []
        for cx, cy in ((0, 0), (1, 0), (0, 1), (1, 1)):
            key = (left + cx * side, top - cy * side, back_z - LABEL_LIFT, 0.0, 0.0, -1.0) + tuple(body) + \
                (2.0 + (1 - cx), float(cy))
            corners.append(len(order))
            order.append(key)
        indices += [corners[0], corners[1], corners[2], corners[2], corners[1], corners[3]]
    if len(order) > 65535:
        raise SystemExit("too many vertices for 16-bit indices")
    aspect = 1.0
    if label is not None:
        aspect = (label_hi[0] - label_lo[0]) / (label_hi[1] - label_lo[1])
    with open(out_path, "wb") as f:
        f.write(struct.pack("<4sIIf", b"CRT1", len(order), len(indices), aspect))
        for key in order:
            f.write(struct.pack("<11f", *key))
        f.write(struct.pack(f"<{len(indices)}H", *indices))
    size = [round((hi[i] - lo[i]) * scale, 3) for i in range(3)]
    print(f"{out_path}: {len(order)} vertices, {len(indices) // 3} triangles, size {size}, label aspect "
          f"{round(aspect, 3)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("glb")
    parser.add_argument("out", nargs="?")
    parser.add_argument("--info", action="store_true")
    parser.add_argument("--up", default="+y", choices=AXES, help="the model's axis that points away from the contacts")
    parser.add_argument("--front", default="+z", choices=AXES, help="the model's axis the label faces")
    parser.add_argument("--label", default="", help="the label's material name")
    parser.add_argument("--tint", action="append", default=[], metavar="MATERIAL=R,G,B",
                        help="a colour (0..1) used in place of a material's own")
    args = parser.parse_args()
    tints = {}
    for item in args.tint:
        name, _, rgb = item.partition("=")
        tints[name] = tuple(float(v) for v in rgb.split(","))
    args.tint = tints
    doc, blob = read_glb(args.glb)
    if args.info or not args.out:
        info(doc, blob)
    else:
        convert(doc, blob, args.out, args)


if __name__ == "__main__":
    sys.exit(main())
