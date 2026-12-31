# Writing a move set

Copy `stagekit_combat/sets/sword.luau` or `stagekit_combat/sets/greatsword.luau`, rename it and change the numbers. Leave out what you do not want to change: every kind has working defaults, listed in `stagekit_combat/kinds.luau` and `stagekit_movement/kinds.luau`.

```lua
local Moves = require("stagekit_combat")
local ready, press, tap = Moves.ready, Moves.press, Moves.tap

return Moves.set({
	name = "Mine",
	order = { "slash", "jump" },
	moves = {
		slash = Moves.cut({
			when = { Moves.combo(1) },
			swing = "left",
			strike = { 7, 13 },
			length = 27,
			[8] = Moves.hit({ push = 20 }),
		}),
		jump = Moves.leap({ when = { ready, tap.A } }),
	},
})
```

Play it from the mod's `init`, and call `Combat.stop()` from its `shutdown`:

```lua
Combat.play("my-mod", {
	sets = { Mine, Other },
	switch = { key = 28, pad = "RIGHT" },
	enemies = { require("stagekit_combat.enemies.bokoblin") },
	rules = { toughness = 4, danger = 3 },
	camera = { stays = true },
	body = true,
	clearance = true,
	weight = true,
})
```

Only `sets` is needed. Anything left out stays as the game does it. `switch`, `body`, `clearance` and `weight` are explained in [movement.md](../../movement/docs/movement.md). `Combat.change("Other")` switches sets from code, as soon as Link stands or walks.

The mod needs both kits: `stagekit_movement`, `stagekit_combat`, the two files next to them, and movement's `native` folder.

## Kinds

| Kind | What Link does |
| --- | --- |
| `cut` | a sword swing. `chase` makes him run at the target |
| `leap`, `glide`, `fly` | a jump, an air dash and flight, from movement |
| `spin` | the spinning air rush |
| `dive` | a plunge with a slam |
| `airCut` | one cut of an air combo. Link moves to the next enemy in the air |
| `storm` | the whirl that ends an air combo, the crash and the burst. Works without an effect |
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

`enemies = "toss"` lifts, `"throw"` knocks down and throws, `"shove"` throws whoever is already down, `"spike"` slams whoever is in the air.

An enemy in the `enemies` option gets a body that reels, flies, floats and gets up again. It is a description: its functions in the game, its fields, its bones with weight and radius, and its own actions for hurt, thrown and dead. `stagekit_combat/enemies/bokoblin.luau` is the one to copy. A missing part is named when the mod loads. Enemies without a description can still be pushed and staggered if they are in `stagekit_combat/enemies.luau`.

How an enemy thinks is not part of this. stagekit's fighter and boss scripts do that.

## Rules

| Rule | Usual | Meaning |
| --- | --- | --- |
| `toughness` | `1` | how many times longer enemies last |
| `danger` | off | how many times harder they hit |
| `repeats` | `{ 1, 0.75, 0.5 }` | damage for the first, second and later use of the same move |
| `remember` | `3` | how many landed moves count as recent |
| `juggles` | `5` | air hits before an enemy drops |
| `sinks` | `0.85` | how much of the lift each air hit keeps |
| `stamina` | off | `true`, or `{ most = 100, back = 1.5, waits = 20 }` |

`balance = { ... }` in a set changes a rule for that set only. `danger` and `stamina` are for the whole mod.

With `stamina` on, give moves a `cost`. A move that costs more than what is left does not start, and it comes back after `waits` ticks. Nothing is drawn. `Combat.stamina()` gives what is left and the most there can be.

A `dive` does full damage inside `core` and `edge` of it at `reach`. After a miss it recovers at `miss` speed. A `parry` staggers the attacker and pushes everybody else by `nudge`.

## Effects

`blade = "fire"` on a move uses the effect the mod plays as `effects = { fire = ... }`. A name that does not exist stops the set from loading. See [effects.md](effects.md).

## A kind of your own

`Combat.kind(name, spec)` works like `Movement.kind`, and its moves also take `enemies`, `rapid`, `spares` and `cost`.
