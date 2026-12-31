# Creatures

A villager who talks, a guard who fights and a boss with a life bar.

## Making a fighter or a boss

- For a fighter with a mind of your own, start from `creatures/shared/fighter`.
- Bosses start from `creatures/shared/boss`. It brings the life bar, the entrance, the roar at half life and the moment when he is open.
- Each move in Script.moves says when it hits (from and to, as shares of the animation), how far it reaches and how close he should stand.
- Give a boss slots instead of one list: moves for close, mid, far, behind, heals, guards, rolls, finish and downed. He picks what fits where Link is and what Link does.
- Script.stages changes the slots, the speed and the skill for each part of the fight. An opening names what he does when a stage begins.
- In skill, wits is how well he picks, guard and dodge how often he saves himself, chain how often he keeps swinging, and temper how much he takes before he breaks out.
- A move with casts calls that function of your script at the hit, so a boss can throw something. `creatures/shared/cast_fire` has fire for that, see below.
- Give a boss a gate: the switch that keeps the gate of his room open. It shuts when he sees Link and opens again when he falls.

## Casting fire

```lua
local Fighter = require("creatures/shared/fighter")
local Fire = require("creatures/shared/cast_fire")

local Mage = Fighter.new()
Mage.properties = { health = 6, speed = 9, sight = 900, reach = 170, damage = 2, pause = 0.8, switch = 255 }
Mage.moves = { attack = { from = 0.44, to = 0.58, far = 5, width = 0.8, power = 1, casts = "throwBolt" } }

function Mage:create(actor)
	Fighter.create(self, actor)
	self.fire = Fire.new(self.body, { 255, 120, 40 }, "mage")
end

function Mage:execute()
	Fighter.execute(self)
	self.fire:advance()
end

function Mage:throwBolt(damage)
	self.fire:bolt(self.body:chest(), damage, { speed = 30 })
end

function Mage:die()
	self.fire:clear()
	Fighter.die(self)
end

return Mage
```

`far` is how far away Link can be when he casts, as a multiple of his `reach`.

| Call | Fire |
| --- | --- |
| `fire:bolt(from, damage, options)` | flies straight to where Link will be |
| `fire:wave(from, damage, options)` | runs along the ground to where Link will be |
| `fire:pillar(at, damage, options)` | a small flame as a warning, then a column at that place |

Each one hits Link once at most. Leave out the options you do not want to change:

| Option | Bolt | Wave | Pillar | Meaning |
| --- | --- | --- | --- | --- |
| `speed` | `24` | `18` | | distance in each tick. There are 30 ticks in a second |
| `width` | `60` | `180` | `120` | how wide it is and burns |
| `height` | `60` | `60` | `200` | how high it is and burns |
| `life` | `60` | `50` | `20` | how many ticks it burns |
| `warning` | | | `30` | ticks from the small flame to the column |
| `heavy` | `false` | `false` | `true` | knocks Link down and goes through a shield |

Numbers are at least 1, `warning` at least 0, and `life` and `warning` are whole. A wall between the fire and Link stops it.

`fire:clear()` puts out everything. Call it when the creature falls, as above. Fire goes out by itself when the creature is gone, for example when Link leaves the room.
