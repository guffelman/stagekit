import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Quaternion, Vector

MOVES, OUT = sys.argv[-2:]
SIDE = Vector((1, 0, 0))
UP = Vector((0, 0, 1))
GUARDS = ["waitb", "at", "atl", "atr", "atls", "atrs"]
BREATH = [("backbone1", SIDE, 1.2, 0.0), ("backbone2", SIDE, 2.6, 0.08), ("backbone2", UP, 2.0, 0.3),
          ("head", SIDE, -2.4, 0.16), ("armL1", SIDE, 3.0, 0.2), ("armL2", SIDE, 3.5, 0.28),
          ("armR1", SIDE, 2.4, 0.18), ("armR2", SIDE, 2.4, 0.26)]
LIFT = [("neck", -8), ("head", -12)]
SETTLE = 4
LATEST = 0.55

scene = bpy.context.scene
rig = bpy.data.objects["Armature"]
bones = [bone for bone in rig.pose.bones if "skirt" not in bone.name]
moves = json.loads(Path(MOVES).read_text())


def play(name):
    action = bpy.data.actions[name]
    rig.animation_data.action = action
    rig.animation_data.action_slot = action.slots[0]
    return round(action.frame_range[1])


def sample(frame):
    scene.frame_set(frame)
    return {bone.name: (bone.location.copy(), bone.rotation_quaternion.copy()) for bone in bones}


def store(frame, pose):
    for bone in bones:
        bone.location, bone.rotation_quaternion = pose[bone.name]
        bone.keyframe_insert("location", frame=frame)
        bone.keyframe_insert("rotation_quaternion", frame=frame)


def turn(name, axis, degrees):
    bone = rig.pose.bones[name]
    bpy.context.view_layer.update()
    inner = bone.matrix.to_quaternion().inverted() @ axis
    bone.rotation_quaternion = bone.rotation_quaternion @ Quaternion(inner, math.radians(degrees))


def pose(name, breath):
    last = play(name)
    poses = []
    for frame in range(last + 1):
        scene.frame_set(frame)
        for bone, degrees in LIFT:
            turn(bone, SIDE, degrees)
        for bone, axis, degrees, delay in breath:
            turn(bone, axis, degrees * math.sin(math.tau * (frame / last - delay)))
        poses.append({bone.name: (bone.location.copy(), bone.rotation_quaternion.copy()) for bone in bones})
    for frame, pose in enumerate(poses):
        store(frame, pose)


def settle(name, move, guard):
    last = play(name)
    start = round(max(move.get("poses", move.get("marks"))[-2][0] + SETTLE, last * LATEST))
    poses = {frame: sample(frame) for frame in range(start, last + 1)}
    for frame, pose in poses.items():
        part = (frame - start) / (last - start)
        blend = part * part * (3 - 2 * part)
        store(frame, {bone: (place.lerp(guard[bone][0], blend), spin.slerp(guard[bone][1], blend))
                      for bone, (place, spin) in pose.items()})
    return start, last


def lower(name, guard, relaxed):
    last = play(name)
    for frame in range(last + 1):
        part = frame / last
        blend = part * part * (3 - 2 * part)
        store(frame, {bone: (place.lerp(relaxed[bone][0], blend), spin.slerp(relaxed[bone][1], blend))
                      for bone, (place, spin) in guard.items()})


for name in GUARDS:
    pose(name, BREATH)
for name, move in moves["strides"].items():
    if "armed" not in move:
        pose(name, [])
play("waitb")
guard = sample(0)
for name in [*moves["hops"], *moves["recoils"], *moves["crouches"]]:
    pose(name, [])
play("waits")
relaxed = sample(0)
for name in moves["lowers"]:
    lower(name, guard, relaxed)
for name, move in moves["swings"].items():
    if not move.get("goes_on"):
        settle(name, move, guard)
bpy.ops.wm.save_as_mainfile(filepath=OUT, copy=True, check_existing=False)
