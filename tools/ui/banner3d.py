#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Builds the animated HOME Menu banner: python3 tools/ui/banner3d.py PYCGFX_FOLDER data/cia data/cia/banner.cgfx
pycgfx (MIT, https://github.com/skyfloogle/pycgfx) writes the file format; Python 3.12 or newer, no other packages.

The HOME Menu turns the whole scene around the vertical axis, about once in 8 seconds, so the pearls only stand in a ring and hop: the menu
makes them circle the logo. Everything is a flat card that always faces the viewer (billboard mode 5, unlit, as in the banners bannertool
makes).
What a real HOME Menu accepts is stricter than any emulator. The first version of this banner froze it. Rules that others found on consoles
(3dsDL, 3ds-d2, ClouDS Music FA), all kept here: every mesh names its bone, every name can be looked up, at most 3 moving bones that each
carry a mesh, few materials, no bending parts, cut-out edges instead of soft ones, and nothing shrinks to almost nothing.
Units: the menu's camera stands 44.8 away at height 1, where one unit is 10 pixels of the top screen."""
import math, struct, sys, zlib
from unittest.mock import MagicMock
for name in ("PIL", "PIL.Image", "gltflib"): sys.modules[name] = MagicMock()  # pycgfx needs them for glTF files only
sys.path.insert(0, sys.argv[1])
from main import make_material_animation
from cgfx.cgfx import CGFX
from cgfx.cmdl import CMDLWithSkeleton
from cgfx.shared import StringTable, Vector3
from cgfx.txob import ImageTexture, ReferenceTexture, TextureFormat
from cgfx.sobj import SOBJMesh, SOBJShape, SOBJSkeleton, Bone, BillboardMode, BoneFlag, SkeletonFlag
from cgfx.primitives import Primitive, PrimitiveSet, IndexStream, VertexStream, VertexAttributeUsage, DataType
from cgfx.mtob import MTOB, CullMode, PicaCommand, TexInfo
from cgfx.animation import GraphicsAnimationGroup, AnimationGroupMember, AnimationGroupMemberType
from cgfx.canm import CANM, CANMBoneTransform, FloatAnimationCurve, FloatSegment, InterpolationType, QuantizationType, StepLinear64Key

LOGO_W, LOGO_Y = 22.0, 3.2   # width, and height of the middle
RING, FLOOR = 10.5, -6.0     # radius of the ring of pearls, and where they stand
PIXEL = 0.09                 # size of a pearl's pixel
LOOP, STEP = 240, 3          # frames (60 a second), and frames between two keys

def read_png(path):  # 8-bit RGBA, as (width, height, rows of [r, g, b, a])
    b = open(path, "rb").read(); assert b[:8] == b"\x89PNG\r\n\x1a\n"; p, z = 8, b""
    while p < len(b):
        n, t = struct.unpack(">I4s", b[p:p + 8]); d = b[p + 8:p + 8 + n]; p += 12 + n
        if t == b"IHDR": w, h, depth, kind, _, _, lace = struct.unpack(">IIBBBBB", d); assert (depth, kind, lace) == (8, 6, 0), path
        if t == b"IDAT": z += d
    z = zlib.decompress(z); n = w * 4; prev = bytearray(n); rows = []
    for y in range(h):
        f = z[y * (n + 1)]; row = bytearray(z[y * (n + 1) + 1:(y + 1) * (n + 1)])
        for i in range(n):
            a = row[i - 4] if i > 3 else 0; u = prev[i]; c = prev[i - 4] if i > 3 else 0
            if f == 1: v = a
            elif f == 2: v = u
            elif f == 3: v = (a + u) >> 1
            elif f == 4: q = a + u - c; pa, pb, pc = abs(q - a), abs(q - u), abs(q - c); v = a if pa <= pb and pa <= pc else u if pb <= pc else c
            else: v = 0
            row[i] = (row[i] + v) & 255
        rows.append([list(row[i:i + 4]) for i in range(0, n, 4)]); prev = row
    return w, h, rows

def crop(im):
    w, h, r = im; ys = [y for y in range(h) if any(p[3] > 8 for p in r[y])]; xs = [x for x in range(w) if any(r[y][x][3] > 8 for y in ys)]
    return xs[-1] - xs[0] + 1, ys[-1] - ys[0] + 1, [r[y][xs[0]:xs[-1] + 1] for y in range(ys[0], ys[-1] + 1)]

def shrink(im, W, H):  # area average, colours weighted by their alpha
    w, h, r = im
    def cover(n, N): return [[(i, min(i + 1, (k + 1) * n / N) - max(i, k * n / N)) for i in range(int(k * n / N), min(n, math.ceil((k + 1) * n / N)))] for k in range(N)]
    cx, cy = cover(w, W), cover(h, H); out = []
    for ys in cy:
        row = []
        for xs in cx:
            s = [0.0] * 4; area = 0
            for y, wy in ys:
                for x, wx in xs:
                    p = r[y][x]; k = wy * wx; a = p[3] * k; area += k; s[3] += a; s[0] += p[0] * a; s[1] += p[1] * a; s[2] += p[2] * a
            row.append([s[i] / s[3] if s[3] else 0 for i in range(3)] + [s[3] / area])
        out.append(row)
    return W, H, out

def pad(im, W, H, x0, y0):  # on a clear canvas; clear pixels take the colour beside them, so smoothing draws no dark rim
    w, h, r = im; c = [[[0, 0, 0, 0] for _ in range(W)] for _ in range(H)]
    for y in range(h):
        for x in range(w): c[y + y0][x + x0] = list(r[y][x])
    known = {(x, y) for y in range(H) for x in range(W) if c[y][x][3] > 0}; edge = known
    for _ in range(4):
        new = {}
        for x, y in edge:
            for q in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                if 0 <= q[0] < W and 0 <= q[1] < H and q not in known: new[q] = c[y][x][:3]
        for (x, y), v in new.items(): c[y][x][:3] = v
        known |= new.keys(); edge = new.keys()
    return W, H, c

def texture(cgfx, name, im, dither):  # RGBA4: 16 levels a channel; the menu cannot show RGBA8
    W, H, r = im; bayer = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]; out = bytearray(W * H * 2)
    for y in range(H):
        for x in range(W):
            t = (bayer[y & 3][x & 3] + .5) / 16; q = [min(15, int(v / 17 + (t if dither and 0 < v < 255 else .5))) for v in r[y][x]]
            m = sum(((x >> b & 1) << 2 * b) | ((y >> b & 1) << 2 * b + 1) for b in range(3)); o = ((y >> 3) * (W >> 3) + (x >> 3)) * 64 + m
            struct.pack_into("<H", out, o * 2, q[0] << 12 | q[1] << 8 | q[2] << 4 | q[3])
    t = ImageTexture(); t.name = name; t.width = t.pixel_based_image.width = W; t.height = t.pixel_based_image.height = H
    t.hw_format = TextureFormat.RGBA4; t.pixel_based_image.data = bytes(out); t.mipmap_level_count = 1; t.gl_format, t.gl_type, t.pixel_based_image.bits_per_pixel = 0x6752, 0x8033, 16  # as in the standard banner
    cgfx.data.textures.add(name, t); return t

def material(cmdl, name, tex):
    m = MTOB(); m.name = name; cmdl.materials.add(name, m); m.fragment_shader.alpha_test.enabled = True  # shows or hides a pixel, no blending
    m.rasterization.cull_mode = CullMode.Never; m.rasterization.command = PicaCommand(CullMode.Never, 0x00010040)
    c = m.fragment_shader.texture_combiners
    for t in c: t.src_rgb = t.src_alpha = 0xE1F
    c[0].src_rgb = c[0].src_alpha = 0xE30; c[0].combine_rgb = c[0].combine_alpha = 1  # the texture times white
    i = TexInfo(ReferenceTexture(tex)); i.commands[2].head |= 0x2206  # smooth, and no repeating
    m.texture_mappers[0] = i; m.used_texture_coordinates_count = 1; return m

def stream(usage, n, values):
    v = VertexStream(); v.usage = usage; v.components_count = n; v.format_type = DataType.Float; v.vertex_stream_data = struct.pack(f"<{len(values)}f", *values); return v

def cards(cmdl, bone, mat, quads):  # one mesh of flat cards: x0, y0, x1, y1, z and u0, v0, u1, v1, where v counts from the bottom of the picture
    mesh = SOBJMesh(cmdl); mesh.name = f"{bone.name}_{mat.name}"; mesh.mesh_node_visibility_index = 65535; mesh.shape_index = len(cmdl.shapes)
    mesh.mesh_node_name = bone.name  # the HOME Menu follows this name without checking: left empty, it crashes
    mesh.material_index = cmdl.materials.get_index(mat.name)
    s = SOBJShape(); s.name = mesh.name; ps = PrimitiveSet(); ps.related_bones.add(bone.joint_id); pr = Primitive(); ix = IndexStream(); ix.data_type = DataType.UByte
    ix.face_data = bytes(4 * k + n for k in range(len(quads)) for n in (0, 1, 2, 2, 1, 3)); pr.index_streams.add(ix); pr.buffer_objects.add(0)
    ps.primitives.add(pr); s.primitive_sets.add(ps); at, uv = [], []
    for (x0, y0, x1, y1, z), (u0, v0, u1, v1) in quads: at += [x0, y0, z, x1, y0, z, x0, y1, z, x1, y1, z]; uv += [u0, v0, u1, v0, u0, v1, u1, v1]
    s.vertex_attributes.add(stream(VertexAttributeUsage.Position, 3, at)); s.vertex_attributes.add(stream(VertexAttributeUsage.TextureCoordinate0, 2, uv))
    cmdl.shapes.add(s); cmdl.meshes.add(mesh)

def hop(t):  # one loop, t in frames: height, width, tallness
    n = LOOP // 3; k, t = int(t // n) % 3, t % n; big = k == 2; crouch, air = 14, 46 if big else 32; high = 6.4 if big else 2.6
    if t < crouch: s = math.sin(math.pi * t / crouch); return 0, 1 + .12 * s, 1 - .2 * s
    t -= crouch
    if t < air: q = t / air; s = .10 * abs(1 - 2 * q); return 4 * high * q * (1 - q), 1 - s, 1 + s
    t -= air; rest = n - crouch - air; q = t / rest; s = .2 * math.exp(-4 * q) * math.cos(3 * math.pi * q) * (1 - q)
    j = .10 * max(0, 1 - t / 3); return 0, 1 + s * .6 - j * 1.6, 1 - s + j * 2

def curve(values):
    c = FloatAnimationCurve(); s = FloatSegment(); c.end_frame = s.end_frame = float(LOOP); s.interpolation = InterpolationType.Linear; s.quantization = QuantizationType.StepLinear64
    if len(set(values)) == 1: s.keys = [StepLinear64Key(0.0, values[0]), StepLinear64Key(float(LOOP), values[0])]
    else: s.keys = [StepLinear64Key(float(i * STEP), v) for i, v in enumerate(values)]
    c.segments.append(s); return c

def group(cmdl, name, kind, ops, timing, flags=0):
    g = GraphicsAnimationGroup(); g.name = name; g.member_type = kind; g.evalution_timing = timing; g.flags = flags
    for o in ops: g.blend_operations.add(o)
    cmdl.animation_group_descriptions.add(name, g); return g

def write(cgfx):
    strings, imag = StringTable(), StringTable()
    for n in cgfx.data.textures: imag.add(cgfx.data.textures[n].pixel_based_image.data)  # pictures first, before the corner points
    end = strings.prepare(cgfx.prepare(0, strings, imag)); cgfx.data.section_size = end - cgfx.data.offset
    gap = -(end + 8) % 128; end += gap; cgfx.data.section_size += gap  # pictures start at a multiple of 128
    cgfx.header.nr_blocks = 2; cgfx.header.file_size = imag.prepare(end + 8)
    return cgfx.write(strings, imag) + strings.write() + bytes(gap) + b"IMAG" + imag.size().to_bytes(4, "little") + imag.write()

def found(d, name):  # looks a name up as the console does, by walking the table's tree
    n = d.dict.nodes; s = name.encode(); at, to = n[0], n[n[0].left_index]; first = True
    while first or at.refbit > to.refbit:
        first = False; bit = to.refbit; c = s[bit >> 3] if bit >> 3 < len(s) else 0; at, to = to, n[to.right_index if c >> (bit & 7) & 1 else to.left_index]
    return to is not n[0] and to.name == name

def check(cgfx, cmdl, moves):  # stops rather than write a file that may freeze a console
    sk, d = cmdl.skeleton, cgfx.data; assert 1 <= moves.member_animations_data.len() <= 3 and cmdl.materials.len() <= 4
    for t in (d.models, d.textures, d.skeletal_animations, sk.bones, cmdl.materials, cmdl.animation_group_descriptions, moves.member_animations_data): assert all(found(t, n) for n in t)
    for g in cmdl.animation_group_descriptions: t = cmdl.animation_group_descriptions[g].members; assert all(found(t, n) for n in t)
    names = [m.mesh_node_name for m in cmdl.meshes.data.contents]; assert len(set(names)) == len(names) and all(found(sk.bones, n) for n in names)
    assert all(n in names for n in moves.member_animations_data) and all(m.transluscency_kind == 0 for m in map(cmdl.materials.__getitem__, cmdl.materials))
    assert all(s.skinning_mode == 0 for h in cmdl.shapes.data.contents for s in h.primitive_sets.data.contents)
    keys = [k.value for n in moves.member_animations_data for c in "xyz" for k in getattr(moves.member_animations_data[n], "scale_" + c).segments[0].keys]; assert min(keys) > .5

def main():
    src, out = sys.argv[2], sys.argv[3]; cgfx = CGFX(); cmdl = CMDLWithSkeleton(); cmdl.name = "COMMON"; cgfx.data.models.add("COMMON", cmdl)
    sk = cmdl.skeleton = SOBJSkeleton(); sk.flags = SkeletonFlag.IsTranslateAnimationEnabled; calc = BoneFlag.IsNeedRendering | BoneFlag.IsLocalMatrixCalculate | BoneFlag.IsWorldMatrixCalculate
    still = BoneFlag.IsIdentity | BoneFlag.IsTranslateZero | BoneFlag.IsRotateZero | BoneFlag.IsScaleOne | BoneFlag.IsUniformScale
    root = Bone(); root.name = "root"; root.flags = calc | still; sk.root_bone = root; sk.bones.add("root", root); kids = []
    def bone(name, flags):
        b = Bone(); b.name = name; b.joint_id = len(kids) + 1; b.parent = root; b.parent_id = 0; b.flags = flags; b.billboard_mode = BillboardMode.YAxial
        if kids: b.previous_sibling = kids[-1]; kids[-1].next_sibling = b
        kids.append(b); sk.bones.add(name, b); return b
    moves = CANM(); moves.name = "COMMON"; moves.target_animation_group_name = "SkeletalAnimation"; moves.frame_size = float(LOOP)
    ims = [crop(read_png(f"{src}/pearls/{i + 1}.png")) for i in range(6)]; sheet = [[[0] * 4 for _ in range(256)] for _ in range(128)]; at = []
    for (w, h, _), im, (x, y, W) in zip(ims, ims, ((0, 0, 64), (64, 0, 64), (128, 0, 64), (64, 64, 128), (0, 64, 64), (192, 64, 64))):  # all pearls on one sheet
        assert w <= W - 2 and h <= 62; at.append((x + (W - w) // 2, y + 1, w, h))
        for k, row in enumerate(pad(im, W, 64, (W - w) // 2, 1)[2]): sheet[y + k][x:x + W] = row
    mat = material(cmdl, "mt_pearls", texture(cgfx, "pearls", (256, 128, sheet), False))
    for i in range(3):  # two pearls on each moving bone
        b = bone(f"pearls{i + 1}", calc | BoneFlag.IsRotateZero); a = i * 2 * math.pi / 3; x, z = RING * math.sin(a), RING * math.cos(a); b.position = Vector3(x, FLOOR, z)
        two = at[2 * i:2 * i + 2]; left = -(two[0][2] + two[1][2] + 1) * PIXEL / 2; quads = []
        for k, (sx, sy, w, h) in enumerate(two):  # with a clear pixel around each
            y = k * .5; quads.append(((left - PIXEL, y - PIXEL, left + (w + 1) * PIXEL, y + (h + 1) * PIXEL, -k * .1), ((sx - 1) / 256, 1 - (sy + h + 1) / 128, (sx + w + 1) / 256, 1 - (sy - 1) / 128)))
            left += (w + 1) * PIXEL
        cards(cmdl, b, mat, quads)
        keys = [hop((k * STEP + i * LOOP * 5 // 18) % LOOP) for k in range(LOOP // STEP + 1)]; t = CANMBoneTransform(); t.bone_path = b.name
        t.pos_x, t.pos_y, t.pos_z = curve([x, x]), curve([FLOOR + k[0] for k in keys]), curve([z, z])
        t.scale_x, t.scale_y, t.scale_z = curve([k[1] for k in keys]), curve([k[2] for k in keys]), curve([1.0, 1.0]); moves.member_animations_data.add(b.name, t)
    im = crop(read_png(f"{src}/logo.png")); H = 126; W = round(im[0] * H / im[1]); assert W <= 254; x0 = (256 - W) // 2; u = LOGO_W / W
    mat = material(cmdl, "mt_logo", texture(cgfx, "logo", pad(shrink(im, W, H), 256, 128, x0, 1), True)); b = bone("logo", calc | still)
    cards(cmdl, b, mat, [((-128 * u, LOGO_Y - 64 * u, 128 * u, LOGO_Y + 64 * u, 0), (0, 0, 1, 1))])
    root.child = kids[0]
    g = group(cmdl, "SkeletalAnimation", 1, [8], 1, 1)
    for n in sk.bones:
        m = AnimationGroupMember(); m.object_type = AnimationGroupMemberType.Bone; m.path = m.member = m.parent_name = n; g.members.add(n, m)
    g = group(cmdl, "VisibilityAnimation", 3, [0], 0); m = AnimationGroupMember(); m.object_type = AnimationGroupMemberType.Model; m.path = "IsVisible"
    m.value_offset, m.value_size, m.field_type, m.value_index = 212, 1, 6, 1; g.members.add("IsVisible", m)
    for i in range(len(cmdl.meshes)):
        m = AnimationGroupMember(); m.object_type = AnimationGroupMemberType.Mesh; m.path = f"Meshes[{i}].IsVisible"; m.member = str(i)
        m.value_offset, m.value_size, m.field_type, m.parent_index = 36, 1, 7, i; g.members.add(m.path, m)
    g = group(cmdl, "MaterialAnimation", 2, [3, 7, 5, 2], 1)  # unused, but every banner lists it
    for n in cmdl.materials: make_material_animation(g, cmdl.materials[n])
    cgfx.data.skeletal_animations.add("COMMON", moves); check(cgfx, cmdl, moves); data = write(cgfx); assert len(data) <= 0x80000, "too big for the HOME Menu"
    open(out, "wb").write(data); print(f"{out}: {len(data)} bytes of {0x80000}")
main()
