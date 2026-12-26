# Writing a move set

Copy `sets/sword.luau` or `sets/greatsword.luau`, rename it and change the numbers. Leave out what you do not want to change: every kind has working defaults, listed in `stagekit_moves/kinds.luau`.

```lua
local Moves = require("stagekit_moves")
local ready, press, tap = Moves.ready, Moves.press, Moves.tap

return Moves.set({
	name = "Mine",
	order = { "slash", "jump" },
	moves = {
		slash = Moves.cut({
			when = { Moves.combo(1) },
			swing = "left",
			strike = { 5, 9 },
			length = 46,
			[6] = Moves.hit({ push = 14 }),
		}),
		jump = Moves.leap({ when = { ready, tap.A } }),
	},
})
```

Play one or more sets from the mod's `init`:

```lua
Moves.play("my-mod", { Mine, Other }, { switch = { key = 28, pad = "RIGHT" } })
```

`key` is an SDL scancode. `pad` is held together with L. `Moves.change("Other")` switches from code, as soon as Link stands or walks.

## Kinds

| Kind | What Link does |
| --- | --- |
| `cut` | a sword swing. `chase` makes him run at the target |
| `leap` | a jump, or one more jump in the air |
| `glide` | a dash through the air |
| `spin` | the spinning air rush |
| `dive` | a plunge with a slam |
| `airCut` | one cut of an air combo. Link moves to the next enemy in the air |
| `storm` | the whirl that ends an air combo, the crash and the burst. Needs `TwStorm.arc` in the mod |
| `charge` | what a held and released B does |
| `runSlash` | the slash while running |
| `roll`, `putAway`, `parry` | the game's own actions |

## Conditions

- Link: `ready`, `armed`, `moving`, `still`, `airborne`, `cuttingAir`, `lofted`, `parried`
- Target: `locked`, `toward`, `back`, `between(near, far)`
- Buttons: `press.B`, `tap.A`, `hold.A(ticks)`. There are 30 ticks in a second.
- Asked by the game: `combo(1)` to `combo(4)`, `running`, `released(ticks)` for a short hold of B, `charged`, `blocked`
- Others: `shieldRaised(ticks)`, `style(name)`, `either(a, b)`, `check(name, function(now) ... end)`

Put the pickier move first in `order`. A move that can never start is an error, and names the move in its way.

## Frames

A number in brackets is an animation frame: `hit`, `leap`, `sound`, `voice` or a function that gets Link. With `when`, it waits from that frame on until the conditions hold.

## Enemies

`enemies = "toss"` lifts, `"throw"` knocks down and throws, `"shove"` throws whoever is already down. Which enemies can be pushed and staggered is in `stagekit_moves/enemies.luau`.

## Balance

Every set has these rules. Add `balance = { ... }` to the set to change them.

| Rule | Usual | Meaning |
| --- | --- | --- |
| `repeats` | `{ 1, 0.75, 0.5 }` | damage for the first, second and later use of the same move |
| `remember` | `3` | how many landed moves count as recent |
| `juggles` | `5` | air hits before an enemy drops |
| `sinks` | `0.85` | how much of the lift each air hit keeps |

A `dive` does full damage inside `core` and `edge` of it at `reach`. After a miss it recovers at `miss` speed. A `parry` staggers the attacker and pushes everybody else by `nudge`.

## Blades

`blade = "twilight"` on a `cut`, `charge` or `dive` covers the sword while the move winds up and strikes. The model is made by `effects/blade.py` and needs `Twilight.arc` in the mod. See [effects.md](effects.md).
