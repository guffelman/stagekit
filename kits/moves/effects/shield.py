import math
import sys
from pathlib import Path

import bmesh
import numpy as np
from palette import LINES, line_picture
from stagekit_effects.cards import attached, glowing, material, rigged, written
from stagekit_effects.paint import nearest
from stagekit_effects.solids import Look, Shape, baked, data_picture, preview, sized, smooth, started, swept, worn

OUT = Path(sys.argv[-1])
ART, MIDDLE = (512, 512), -14.6
RIGHT = [(0, 9), (8.5, 9), (12.6, 11.4), (14.4, 17), (14.2, 24.6), (9.6, 24.6), (8.6, 26), (8.8, 30), (10.4, 31.4), (17.4, 31.4),
         (20.8, 27.4), (23.6, 16), (27.8, 5), (28, -6.6), (24.6, -9.4), (20.4, -6.2), (17.2, -8.6), (18.8, -14), (14.2, -17.2),
         (11.2, -13.4), (8.6, -14.8), (7.8, -20.5), (12.4, -31.6), (7.6, -35.4)]
OUTLINE = RIGHT + [(0, -37.2)] + [(-x, y) for x, y in RIGHT[:0:-1]]
BAND = [(17.6, 24.5, 1.0), (18.6, 18, 1.7), (17.6, 11.4, 1.9), (13.4, 6.4, 1.9), (6.4, 5.4, 1.9), (4.4, 2.4, 1.9), (3.6, -2.0, 1.8), (0, -3.4, 1.6)]
FRONT, BACK, GRIP = (0.004, 0.004, 0.716, 0.996), (0.73, 0.52, 0.996, 0.996), (0.73, 0.01, 0.996, 0.24)
WIDE, LOW, TALL, THICK, EYE = 28.4, -38.0, 70.0, 3.2, -9.4


def curve(x, y):
    return 9.4 + 7.2 * (1 - (x / 29) ** 2) - 0.0030 * (y + 4) ** 2


def slab():
    build = bmesh.new()
    build.faces.new([build.verts.new((x, y, 0)) for x, y in OUTLINE])
    for axis, spots in ((0, range(-25, 26, 5)), (1, range(-35, 31, 6))):
        for spot in spots:
            place, way = [0, 0, 0], [0, 0, 0]
            place[axis], way[axis] = spot + 0.13, 1
            everything = [*build.verts, *build.edges, *build.faces]
            bmesh.ops.bisect_plane(build, geom=everything, plane_co=place, plane_no=way, dist=0.02)
    bmesh.ops.inset_region(build, faces=list(build.faces), thickness=0.9, use_boundary=True, use_even_offset=True)
    bmesh.ops.triangulate(build, faces=list(build.faces))
    front = {vert: (vert.co.x, vert.co.y, curve(vert.co.x, vert.co.y) - (1.1 if vert.is_boundary else 0)) for vert in build.verts}
    top = [[front[vert] for vert in face.verts] for face in build.faces]
    top = [face if turned_up(face) else face[::-1] for face in top]
    under = lambda spot: (spot[0], spot[1], curve(spot[0], spot[1]) - THICK)
    sides = [[front[a], front[b], under(front[b]), under(front[a])] for a, b in (edge.verts for edge in build.edges if edge.is_boundary)]
    return top, sides, [[under(spot) for spot in face[::-1]] for face in top]


def turned_up(face):
    (ax, ay, _), (bx, by, _), (cx, cy, _) = face
    return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax) > 0


def laid(shape, faces, box):
    left, low, right, top = box
    for face in faces:
        first = len(shape.verts)
        shape.verts += [(x + MIDDLE, y, z) for x, y, z in face]
        shape.faces.append(list(range(first, first + len(face))))
        shape.uvs.append([(left + (right - left) * (x / WIDE + 1) / 2, low + (top - low) * (y - LOW) / TALL) for x, y, _ in face])


def quads(spots):
    return [[tuple(spots[k]) for k in ((r, c), (r + 1, c), (r + 1, c + 1), (r, c + 1))]
            for r in range(spots.shape[0] - 1) for c in range(spots.shape[1] - 1)]


def raised():
    faces = []
    for side in (1, -1):
        band = swept([(x * side, y, r) for x, y, r in BAND], 30, 8, 0.95)
        band[..., 2] += curve(band[..., 0], band[..., 1]) + 0.1
        faces += quads(band)
    angles = np.linspace(0, 2 * math.pi, 29)
    rows = []
    for share, lift in ((1.0, -0.2), (0.93, 0.9), (0.74, 1.3), (0.58, 1.1), (0.46, 1.9), (0.25, 2.5), (0.03, 2.7)):
        x, y = np.cos(angles) * 6.4 * share, EYE + np.sin(angles) * np.abs(np.sin(angles)) ** 0.25 * 3.9 * share
        rows.append(np.stack([x, y, curve(x, y) + lift], 1))
    return faces + quads(np.array(rows))


def body(look):
    shape = Shape()
    top, sides, under = slab()
    laid(shape, top + sides + raised(), FRONT)
    laid(shape, under, BACK)
    for x, rows in ((MIDDLE, ((-13, 11), (-11, 1), (-6, -2.6), (0, -2.6), (5, 1), (7, 11))), (1.0, ((-7, 11), (-5, 3), (0, 1), (5, 3), (7, 11)))):
        strap = [[(x - 1.6, y, z - 0.6), (x + 1.6, y, z - 0.6), (x + 1.6, y, z + 0.6), (x - 1.6, y, z + 0.6), (x - 1.6, y, z - 0.6)] for y, z in rows]
        shape.grid(np.array(strap, float), GRIP)
    shape.verts = [tuple(k / 100 for k in vert) for vert in shape.verts]
    return shape.build("shield", look, 34)


def square(x, y, size, way, up, turns=9):
    line, reach = [(x, y)], size
    for turn in range(turns):
        x, y = (x + way * reach, y) if turn % 2 == 0 else (x, y + up * reach)
        line.append((x, y))
        if turn % 2 == 0:
            way = -way
        else:
            up = -up
        reach -= size * 0.13 * (turn > 0)
    return line


def carving():
    lines = [square(19.6, -4.6, 7.0, 1, 1), square(16.6, 25.6, 5.0, -1, 1, 7), square(13.2, -14.6, 4.0, 1, 1, 7), square(5.4, -33.0, 4.6, 1, 1, 8),
             [(26.4, 6.0), (24.0, 5.4), (22.0, 8.0), (22.4, 13.0)], [(25.4, 8.4), (23.8, 9.0), (24.0, 12.0)], [(21.6, 16.0), (21.0, 20.0), (19.8, 21.6), (20.2, 24.8)],
             [(18.2, 3.6), (15.6, 3.6), (15.6, 0.6), (11.6, 0.6)], [(18.0, -6.8), (14.6, -4.4), (14.6, -1.8), (9.0, -1.8), (9.0, 2.6)],
             [(12.8, -7.6), (9.0, -12.2), (6.4, -14.8), (6.4, -21.0), (8.6, -26.6), (3.0, -26.6)],
             [(2.6, -15.4), (2.6, -18.6), (4.4, -20.4), (4.4, -23.2), (2.6, -24.8), (2.6, -28.8)]]
    for x in np.arange(1.5, 11.5, 2.5):
        lines.append([(x + 0.9, 7.4), (x - 0.7, 7.4), (x - 0.7, 8.5), (x + 0.4, 8.5), (x + 0.4, 7.95)])
    return lines + [[(-x, y) for x, y in line] for line in lines] + [[(0, -15), (0, -36.4)]]


def ribs(x, y):
    line = smooth(BAND, 160)
    away = np.stack([np.hypot(np.abs(x) - ax, y - ay) for ax, ay, _ in line])
    at = away.argmin(0)
    lengths = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(line[:, :2], axis=0).T))])
    near = away.min(0)
    inside = near < line[at, 2] * 0.98
    return inside, np.where(inside, np.abs((lengths[at] / 1.75) % 1 - 0.5) * 1.75, 9.0), np.abs(near - line[at, 2] - 0.25)


def maps():
    high, wide = 1024, 720
    x, y = np.meshgrid(np.linspace(-WIDE, WIDE, wide), np.linspace(LOW, LOW + TALL, high))
    inside, between, beside = ribs(x, y)
    lines = nearest(x, y, carving(), [(side * 2.6, spot, 0.45) for side in (1, -1) for spot in (-15.4, -22.0, -28.8)])
    eye = np.hypot(x / 6.4, np.abs((y - EYE) / 3.9) ** 0.8 * np.sign(y - EYE))
    lids = nearest(x, y, [], [(0, EYE, 1.9), (0, EYE, 0.85)])
    lines = np.where((eye < 1.06) | inside, 9.0, lines)
    lids = np.where(eye < 1, np.minimum(lids, np.abs(eye - 0.84) * 4.2), 9.0)
    border = np.abs(nearest(x, y, [OUTLINE + OUTLINE[:1]], []) - 1.5)
    ridge = np.clip((0.52 - np.minimum(lines, lids)) / 0.22, 0, 1)
    groove = np.minimum(np.minimum(np.abs(np.minimum(lines, lids) - 0.78) + 0.05, border + 0.08), np.minimum(between + 0.02, beside + 0.05))
    glow = np.minimum(lines, lids)
    core, halo = np.clip((0.30 - glow) / 0.14, 0, 1), np.exp(-glow / 0.7)
    pixels = np.ones((high, wide, 4), np.float32)
    pixels[..., 0] = ridge
    pixels[..., 1] = np.clip(groove / 0.34, 0, 1)
    pixels[..., 2] = inside * np.clip(between / 0.6, 0, 1)
    return core * 0.55, halo * 0.55, pixels


def shield_look(art):
    look = Look("shield")
    clouds, pits, fine = look.noise((1, 1, 1), 7), look.noise((1, 1, 1), 26, 8), look.noise((1, 1, 1), 90, 6)
    split = look.node("ShaderNodeSeparateXYZ", {"Vector": look.uv})
    front = look.math("LESS_THAN", split.outputs[0], 0.72)
    placed = look.node("ShaderNodeMapping", {"Vector": look.uv, "Location": (-0.004 / 0.712, -0.004 / 0.992, 0), "Scale": (1 / 0.712, 1 / 0.992, 1)}).outputs[0]
    carved = look.node("ShaderNodeSeparateColor", {"Color": look.node("ShaderNodeTexImage", {"Vector": placed}, image=art).outputs[0]})
    ridge = look.math("MULTIPLY", carved.outputs[0], front)
    rib = look.math("MULTIPLY", carved.outputs[2], front)
    height = look.math("MAXIMUM", carved.outputs[1], look.math("SUBTRACT", 1.0, front))
    stone = look.ramp(clouds, (0.26, (0.075, 0.080, 0.072)), (0.50, (0.165, 0.170, 0.158)), (0.74, (0.270, 0.265, 0.250)))
    rose = look.ramp(look.noise((1, 1, 1), 11, 7), (0.44, 0.0), (0.66, 0.75))
    stone = look.mix(rose, stone, (0.250, 0.165, 0.200, 1))
    stone = look.mix(0.50, stone, look.ramp(pits, (0.30, 0.22), (0.62, 1.0)), "MULTIPLY")
    light = look.math("MAXIMUM", look.math("MULTIPLY", ridge, 0.55), look.math("MULTIPLY", rib, 0.60))
    stone = look.mix(light, stone, (0.470, 0.395, 0.395, 1))
    stone = look.mix(look.math("MULTIPLY", worn(look), 0.65), stone, (0.52, 0.47, 0.46, 1))
    stone = look.mix(height, (0.014, 0.015, 0.014, 1), stone)
    normal = look.bump(fine, 0.25, 0.004)
    normal = look.bump(look.ramp(pits, (0.30, 0.0), (0.48, 1.0)), 0.50, 0.007, normal)
    normal = look.bump(look.math("ADD", height, look.math("ADD", ridge, rib)), 0.9, 0.014, normal)
    look.finish(Base_Color=stone, Metallic=0.30, Roughness=look.ramp(clouds, (0.3, 0.45), (0.7, 0.70)), Normal=normal)
    return look


def haze():
    y, x = np.mgrid[-1:1:96j, -1:1:96j]
    out = np.ones((96, 96, 4))
    out[..., :3] = LINES[0]
    out[..., 3] = 0.12 * np.clip(1 - np.hypot(x, y), 0, 1) ** 1.4
    return out


def stood(thing):
    for vert in thing.data.vertices:
        vert.co = (vert.co.x, -vert.co.z, vert.co.y)
    return thing


def shine(core, halo):
    rig, front, mist = rigged("Shine", ["haze", "lines"]), Shape(), Shape()
    laid(front, [[(x, y, z + 0.14) for x, y, z in face] for face in slab()[0] + raised()], (0, 0, 1, 1))
    front.verts = [tuple(k / 100 for k in vert) for vert in front.verts]
    mist.grid(np.array([[((MIDDLE + x) / 100, y / 100, 0.10) for x in (-44, 44)] for y in (-50, 44)]), (0, 0, 1, 1))
    attached(stood(mist.build("a_haze", material("a_haze", haze()), 60)), rig, "haze")
    attached(stood(front.build("b_lines", material("b_lines", line_picture(core, halo)), 60)), rig, "lines")
    glowing(OUT / "shine.glb", rig)


started()
core, halo, pixels = maps()
look = shield_look(data_picture("maps", pixels))
shield = body(look.made)
print("faces", len(shield.data.polygons), "points", len(shield.data.vertices))
preview(OUT / "shield.png", (MIDDLE / 100, -0.03, 2), 0.74, (900, 900))
shine(core, halo)
done = baked(shield, look, ART)
rig = rigged("shield", ["sword"])
attached(sized(stood(shield), done, 1, 1), rig, "sword")
written(OUT / "shield.glb", rig)
