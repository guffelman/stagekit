# Movement

How Link moves: jump, roll, air dash, flight, run weight, and a body that reacts. It works alone. Combat is built on it.

```lua
local Movement = require("stagekit_movement")
local ready, airborne, press, tap = Movement.ready, Movement.airborne, Movement.press, Movement.tap

local Set = Movement.set({
	name = "Light",
	order = { "fly", "jump" },
	moves = {
		jump = Movement.leap({ when = { ready, tap.A } }),
		fly = Movement.fly({ when = { airborne, press.A }, ticks = 150 }),
	},
})

Movement.play("my-mod", { sets = { Set }, body = true, clearance = true, weight = true })
```

Call `Movement.stop()` from the mod's `shutdown`. Copy `stagekit_movement`, `stagekit_movement.luau` and `native` into the mod.

## Options

| Option | Does |
| --- | --- |
| `sets` | the move sets. The only one you need |
| `switch` | `{ key = 28, pad = "RIGHT" }` goes to the next set. `key` is an SDL scancode, `pad` is held together with L |
| `body` | Link leans into turns and reels from hits |
| `clearance` | keeps the tip of the sword out of the ground. Needs `body` |
| `weight` | Link builds up speed and takes a moment to stop. `true`, or your own `start`, `cruise`, `top`, `stop`, `lockedStart`, `lockedStop` |

## Kinds

| Kind | What Link does |
| --- | --- |
| `leap` | a jump, or one more jump in the air |
| `glide` | a dash through the air |
| `fly` | rises, then glides while the button is held |
| `roll`, `putAway` | the game's own actions |

`fly` takes `lift` and `climbs` (how fast and for how many ticks he rises), `sinks` (how fast he glides down), `speed`, `turn` (degrees a tick), `ticks` (`math.huge` never ends), `button` and a `clip` for the pose. He gets one flight for each jump, and landing from it never hurts. The usual pose is a sword stab, so give it your own.

The numbers each kind takes, and what they are if you leave them out, are in `stagekit_movement/kinds.luau`.

## A kind of your own

```lua
local Flip = Movement.kind("flip", {
	takes = { speed = "number" },
	gives = { speed = 20 },
	onMove = true,
	may = function(link, move) return Link.neutral(link) end,
	start = function(link, move) ... end,
})
```

`takes` is checked when a set loads, and mistakes name their line. `watch`, `move`, `weigh`, `after`, `reset`, `setup` and `shutdown` are called when the engine gets there, if you have them. `onMove` starts the move just before Link's body moves, which a jump needs.

## The body physics

`body/` is the C++. `build.sh` makes the Mac library and the Luau version from it. The Luau one runs everywhere else and gives slightly different numbers.
