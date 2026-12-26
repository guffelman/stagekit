# Creatures

A villager who talks, a guard who fights and a boss with a life bar.

## Making a fighter or a boss

- For a fighter with a mind of your own, start from `creatures/shared/fighter`.
- Bosses start from `creatures/shared/boss`. It brings the life bar, the entrance, the roar at half life and the moment when he is open.
- Each move in Script.moves says when it hits (from and to, as shares of the animation), how far it reaches and how close he should stand.
- Give a boss slots instead of one list: moves for close, mid, far, behind, heals, guards, rolls, finish and downed. He picks what fits where Link is and what Link does.
- Script.stages changes the slots, the speed and the skill for each part of the fight. An opening names what he does when a stage begins.
- In skill, wits is how well he picks, guard and dodge how often he saves himself, chain how often he keeps swinging, and temper how much he takes before he breaks out.
- A move with casts calls that function of your script at the hit, so a boss can throw something. `creatures/shared/cast_fire` has bolts, waves and pillars of fire.
- Give a boss a gate: the switch that keeps the gate of his room open. It shuts when he sees Link and opens again when he falls.
