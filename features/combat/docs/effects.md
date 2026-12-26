# Making an effect

An effect is a Python script that builds a model in Blender. Run it with:

```sh
stagekit effect my_mod/effects/smoke.py out/smoke
```

The folder gets the models the script writes, and a `.blend` of the finished scene to look at. If the script fails, its error is printed.

## A small one

```python
import sys
from pathlib import Path

import numpy as np
from stagekit_effects.cards import glowing, material, rigged, skinned
from stagekit_effects.paint import blended, curled, seeded

seeded(1)
smoke = curled(256, 256, 3)
picture = np.zeros((256, 256, 4))
picture[..., :3] = blended(smoke, (0, 0, 0), (0.2, 0.1, 0.7), (0.9, 0.9, 1.0))
picture[..., 3] = smoke
rig = rigged("Smoke", ["puff"])
card = [((x, y, 0), ((x + 1) / 2, (y + 1) / 2), "puff") for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
skinned("puff", rig, material("puff", picture), [card])
glowing(Path(sys.argv[-1]) / "smoke.glb", rig)
```

A face is a list of corners. Each corner is a place, a spot on the picture from 0 to 1, and the joint that moves it. The mod moves the joints while playing.

## The parts

| Module | Has |
| --- | --- |
| `stagekit_effects.paint` | pictures from noise: `cloud`, `curled`, `cracks`, `carved` lines, `squares`, `around` a circle, soft edges with `spread`, colors with `blended` |
| `stagekit_effects.cards` | joints, faces and materials, and the two ways to write a model: `glowing` ignores the light of the game, `written` does not |
| `stagekit_effects.solids` | solid things such as a sword: `Shape`, `turned`, `swept`, materials with `Look`, and `baked`, which paints the light into one picture |
| `stagekit_effects.sound` | sounds from other sounds: `pitched`, `tuned`, `flanged`, `broken`, `mixed`. Needs numpy and scipy, and runs without Blender |

## Good to know

- Call `seeded` first. The same number always gives the same effect.
- The joints of the finished model are in alphabetical order. Number them with two digits, as in `rib_07`.
- The game shows at most 1024 pixels a side. For an animation, use more pictures and one joint for each frame, and shrink all but one.
- Materials are drawn in alphabetical order, so `a_ground` is under `b_rune`.
- `glowing(path, rig, tags)` marks materials for a shader. The number arrives as the blue of the material color.
- For one texture that must fit into an archive of the game, stagekit's `tools/drop_mipmaps.py` leaves out the smaller copies.

## Playing it

An effect is a table. Everything in it is optional:

```lua
return {
	dusk = vector.create(-88, -80, -30),
	sparks = { light = { 50, 104, 255, 255 }, deep = { 44, 58, 255, 255 } },
	setup = function(id) end,
	reset = function() end,
	step = function(link, stage) end,
	ready = function(link, move) end,
	swing = function(link, move) end,
	whoosh = function(link, move) end,
	hit = function(link, move, place) end,
	storm = { open = open, burst = burst, close = close, showing = showing },
}
```

| Part | Is |
| --- | --- |
| `dusk` | added to the light of the world while B is held for a power attack |
| `sparks` | colors for the game's own hit sparks |
| `step` | every tick. `stage` has `move`, `cutting`, `share` (1 when the strike starts), `winding` and `whirling`. `move` is empty when another effect or none is playing |
| `ready`, `swing`, `whoosh`, `hit` | holding B, the strike, each turn of the whirl, the first hit |
| `storm` | the circle under the whirl. `showing` says if it is still there |

These help to draw and play one: `stagekit_combat.late` (draws a model over water and glass), `particles`, `screen` (flash and blur), `impact` (shake), `eye` (where the camera looks), and from movement `turns`, `clock`, `ground`, `link` and `fields`.
