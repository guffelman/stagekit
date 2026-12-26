local Moves = require("stagekit_combat")

local ready, armed, locked, back = Moves.ready, Moves.armed, Moves.locked, Moves.back
local press, tap, hold, combo = Moves.press, Moves.tap, Moves.hold, Moves.combo

return Moves.set({
	name = "Greatsword",
	order = {
		"counter", "uppercut",
		"meteor", "secondJump",
		"roll", "sheathe", "jump",
		"heave", "backhand", "crush",
		"cleave", "parry",
	},
	moves = {
		heave = Moves.cut({
			when = { combo(1) },
			swing = "finish right",
			strike = { 10, 16 },
			chain = 24,
			length = 50,
			step = 8,
			[11] = Moves.hit({ push = 14 }),
		}),
		backhand = Moves.cut({
			when = { combo(2) },
			swing = "left",
			strike = { 5, 10 },
			chain = 20,
			length = 46,
			step = 8,
			[6] = Moves.hit({ push = 14 }),
		}),
		crush = Moves.cut({
			when = { combo(3) },
			swing = "finish vertical",
			strike = { 14, 20 },
			chain = 44,
			length = 66,
			enemies = "throw",
			[15] = Moves.hit({ reach = 220, push = 34, spread = 0.5 }),
		}),
		uppercut = Moves.cut({
			when = { ready, armed, locked, back, press.B },
			swing = "finish left",
			strike = { 10, 15 },
			length = 44,
			power = 1,
			enemies = "toss",
			[11] = Moves.hit({ reach = 200, push = 2, lift = 28 }),
		}),
		counter = Moves.cut({
			when = { Moves.parried, armed, press.B },
			swing = "finish right",
			strike = { 5, 10 },
			length = 44,
			step = 22,
			enemies = "throw",
			[6] = Moves.hit({ reach = 220, push = 40, spread = 0.5 }),
		}),
		meteor = Moves.dive({ when = { Moves.cuttingAir, hold.B(5) }, hang = 7, speed = 60, reach = 380, push = 40 }),
		jump = Moves.leap({ when = { ready, tap.A }, speed = 11 }),
		secondJump = Moves.leap({ when = { Moves.airborne, press.A }, speed = 11 }),
		roll = Moves.roll({ when = { ready, Moves.moving, hold.A(4) } }),
		sheathe = Moves.putAway({ when = { ready, armed, Moves.still, hold.A(27) } }),
		cleave = Moves.charge({ when = { Moves.charged }, push = 56, reach = 230 }),
		parry = Moves.parry({ when = { Moves.blocked, Moves.shieldRaised(6) } }),
	},
})
