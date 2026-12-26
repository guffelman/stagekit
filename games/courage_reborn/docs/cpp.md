# Stages in C++

`include/courage` is a normal library, link `stagekit::courage`. It brings `stagekit::stagekit` with it. A stage is a function that places models from the
disc, shapes the ground, borrows a sky and adds spawns, exits and actors. `runRecipes` in
`courage/project/recipe.hpp` turns a list of them into a program that builds the mods.

| Header | What's in it |
| --- | --- |
| `courage/stage/shapes.hpp` | ground, paths, walls, boxes, boulders, pieces cut out of a room |
| `courage/stage/nature.hpp` | curves, noise, planting that keeps its distance |
| `courage/stage/sculpt.hpp` | painting, trimming and skirts on a finished model |
| `courage/stage/occlusion.hpp` | light baked into the vertices |
| `courage/stage/gaps.hpp` | finds invisible walls and holes |

## Natural ground

The original stages paint grass, dirt and rock over each other instead of cutting between them. To do the same:

1. Make the base with `shapes::terrain` or `shapes::sheet` and an `aa_` material.
2. Copy it with `shapes::withLook` and a see-through edge material (they end in `_v_x`).
3. Set the alpha of each corner with `shapes::paint`, 0 for none and 255 for full.
4. Remove the triangles that ended up invisible with `shapes::dropTransparent`.

`Occlusion` darkens what sits under trees and cliffs. Give it every occluder before the first `bake`.

## Water

Water needs three things: the surface materials stacked at one height, `Room::addAnimation` with the animations of
the room they came from, and a collision surface marked `asWater()`. Without the last one Link walks on the bottom.

## Collision

`Room::place` draws a model and makes it solid. `Room::addCollision` only makes it solid. Both take a `Surface`.

Pieces cut from the game are often missing the side its own rooms hide. `shapes::withSkirt` grows the open bottom of
a tree or rock into the ground, and `shapes::doubleSided` gives a thin piece a back.

## Gaps

`findGaps` walks everywhere Link can reach from the spawns and compares what is drawn with what is solid.
`runRecipes` runs it on every build and writes `gaps/STAGE.txt`. Leaves and other partly see-through things are
allowed to be walked into.

## Photos

`stagekit photo` reads a list of cameras and takes a picture from each one in the game, without the HUD. It works on
original stages too, which is handy for comparing. `runRecipes` writes this file to `views/STAGE.json`.

```json
{"stage": "F_SP108", "room": 1, "spawn": 0, "views": [
  {"name": "spring", "eye": [0, 300, 0], "target": [0, 200, -900], "degrees": 50, "hour": 12}]}
```

`stagekit walk` uses the same file. It steers Link through the points in `"route"` and fails if he gets stuck, falls
out or leaves the stage.

## Borrowed light

`GameData::environment(stage, room, layer)` takes the light tables and the room's own flags. Without those flags the
game treats the room as indoors: about half as bright, and the clock stands still.

## The game patch

`stagekit engine` applies `patches/augment_manifest.patch` to the game. It fixes two bugs in Augment's manifest tool:
Objective-C names broke its symbol decoder on Mac builds, and it lost the fields of any class with a static member, a
nested type or a base class. The patch can go once the pinned commit has both fixes.
