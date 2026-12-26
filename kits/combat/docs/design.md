# Movement and combat kits

Two kits for building a combat system in Courage Reborn.

## Why

The move engine, the body physics and one mod's look grew up together. Split up, anyone can make their own combat from settings instead of hooks, and the look stays in the mod it belongs to.

## The pieces

| Piece | Lives in | Has |
| --- | --- | --- |
| Movement | stagekit, `kits/movement` | How a body moves: custom animations and blends, run weight, jump, roll, air dash, flight, body physics, keeping the sword out of the ground. Also the buttons, prompts and the engine that picks a move |
| Combat | stagekit, `kits/combat` | What happens in a fight: attacks, hits, damage, combos, air combos, parry, stamina, enemy reactions, camera, effects. Built on movement |
| A combat mod | its own repo | Its sets, its numbers, its models, effects and sounds |

`kits/moves` is gone. Movement works alone, for a mod that only wants a jump or flight. Movement never loads combat.

## What a mod writes

```lua
local Combat = require("stagekit_combat")

Combat.play("my-mod", {
	sets = { require("my_mod.sword") },
	enemies = { require("stagekit_combat.enemies.bokoblin") },
	effects = { fire = require("my_mod.fire") },
	rules = { toughness = 4, danger = 3, juggles = 8, stamina = false },
	camera = { stays = true },
})
```

Everything but `sets` can be left out. Left out means the game's own behavior.

- **Sets** are lists of moves with their buttons and numbers. See [writing-a-set.md](writing-a-set.md).
- **Enemies** are a description: the actor, its bones with weight and radius, where it can be hit, and which of its own actions mean hurt, thrown and dead. The kit does the reeling, launching, floating, slamming and standing up, with movement's body physics. Bokoblin is the first.
- **Effects** are named by the mod and used by a move, as in `blade = "fire"`. The kit has no effect of its own. A move that names a missing one stops the set from loading, with its line.
- **New kinds of moves** can be added by a mod with `Combat.kind`. The whirl is one of the kit's kinds, without a fixed model.

## What is new

Everything else comes from `kits/moves`. These two are new:

- **Flight**, in movement: a kind of move like `leap`. Link rises, steers with the stick, glides and lands. The mod sets speed, lift, and how long it lasts, which can be forever.
- **Stamina**, in combat: a rule that is off unless a mod turns it on. Moves get a `cost`, it comes back over time, and a move that costs too much does not start. The kit draws nothing. It tells the mod how much is left, and the mod shows that or not.

A mod that uses neither plays as if they were not there.

## Approaches

1. Two kits in stagekit, combat on top of movement. Chosen: stagekit and stageforge share one copy, and movement is useful alone.
2. One combat kit. Simpler, but a mod that only wants a jump carries all of it.
3. A repo of its own. Easy to download, but stagekit and stageforge would need a copy kept up to date.

## In stagekit and stageforge

- Both kits are plugins with settings, so a project turns on Combat and picks a set without writing code.
- A plugin can only carry one `system` script today. It needs to carry libraries too, and to name the plugins it needs. That is a small change in stagekit's exporter and in stageforge's plugin loader.
- The moves timeline comes after this, as its own piece of work.
- Combat replaces `stagekit_attacks`.

## Not included

- How an enemy thinks. stagekit's fighter and boss scripts do that. Combat only covers what happens when something is hit.
- A stamina bar or any other display.

## Must stay the same

A mod moved over from `kits/moves` plays exactly as before: same buttons, timing, damage, look and sound.

## Order

Each step leaves everything working.

1. `kits/movement`: the engine, jump, roll, dash, run weight and animation, and a way for a kit to add kinds of moves, so movement stops loading attacks.
2. Body physics and sword clearance move into movement.
3. `kits/combat`: attacks, combos, parry, rules, camera, enemy descriptions with Bokoblin first, and effects that a mod plugs in.
4. A full combat mod runs on the kits, with its own look plugged in.
5. Flight and stamina.
6. Plugins carry libraries, and stageforge can turn both kits on.

Steps 1 to 5 are done. Step 6 waits for the plugin loader in stagekit and stageforge.

## Checks

- The engine checks and the recorded baselines run after every step, compared tick by tick.
- The real fights run after every step, with the native physics and with the Luau physics, with no errors.
- A small second mod, with another set and no effects, proves the kits do not depend on one mod.
- Movement runs alone in the game, with a jump and with flight.
- Stamina is tested on and off. Off must change nothing.
