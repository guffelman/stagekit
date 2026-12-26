# Making an effect

An effect is a Python script that builds a model in Blender. Run it with:

```sh
stagekit effect kits/moves/effects/storm.py out/storm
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
- The game shows at most 1024 pixels a side. For an animation, use more pictures and one joint for each frame, and shrink all but one. `storm.py` does this.
- Materials are drawn in alphabetical order, so `a_ground` is under `b_rune`.
- `glowing(path, rig, tags)` marks materials for a shader. The number arrives as the blue of the material color. The Twilight shader in `stagekit_moves/glow.luau` knows 244 to 250.
- For one texture that must fit into an archive of the game, `tools/drop_mipmaps.py` leaves out the smaller copies.

## The Twilight effects

| Script | Makes |
| --- | --- |
| `blade.py` | the Twilight around the sword, `Twilight` in the mod |
| `storm.py`, with `orb.py` | the circle, the beam and the burst of the whirl, `TwStorm` in the mod |
| `sword.py`, `shield.py` | the sword and the shield, and the glowing lines on them |
| `sounds.py RECORDINGS FOLDER` | the sounds. It needs recordings of the sounds from your own game, so never share what it makes |

```sh
PYTHONPATH=templates/blender python3 kits/moves/effects/sounds.py RECORDINGS FOLDER
```

`palette.py` has the colors they share. To make the effect in another color, start there.
