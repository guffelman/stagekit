local Moves = require("stagekit_combat")

local ready, armed, moving, still = Moves.ready, Moves.armed, Moves.moving, Moves.still
local locked, toward, back, between = Moves.locked, Moves.toward, Moves.back, Moves.between
local press, tap, hold = Moves.press, Moves.tap, Moves.hold
local combo, airCombo = Moves.combo, Moves.airCombo
local airborne, cuttingAir, juggling = Moves.airborne, Moves.cuttingAir, Moves.juggling

return Moves.set({
	name = "Sword",
	order = {
		"counter", "launch", "lunge",
		"plunge", "airSpin", "whirlwind", "airLeft", "airRight", "airDown", "airDash",
		"roll", "sheathe", "jump",
		"slash1", "slash2", "slash3", "slash4",
		"runSlash", "charge", "parry",
	},
	moves = {
		slash1 = Moves.cut({ when = { combo(1) }, swing = "left", strike = { 7, 13 }, chain = 16, rest = 20, length = 27 }),
		slash2 = Moves.cut({ when = { combo(2) }, swing = "right", strike = { 7, 12 }, chain = 16, rest = 20, length = 27 }),
		slash3 = Moves.cut({ when = { combo(3) }, swing = "vertical", strike = { 5, 10 }, chain = 16, rest = 20, length = 27 }),
		slash4 = Moves.cut({
			when = { combo(4) },
			swing = "finish vertical",
			strike = { 5, 11 },
			length = 33,
			enemies = "throw",
			[6] = Moves.hit({ push = 20 }),
		}),

		counter = Moves.cut({
			when = { Moves.parried, armed, press.B },
			swing = "finish right",
			strike = { 8, 14 },
			length = 34,
			enemies = "throw",
			[9] = Moves.hit({ push = 25 }),
		}),
		launch = Moves.cut({
			when = { ready, armed, locked, back, press.B },
			swing = "finish left",
			strike = { 7, 12 },
			length = 29,
			enemies = "toss",
			[8] = Moves.hit({ lift = 22 }),
			[10] = Moves.leap({ when = { hold.A(1) }, speed = 18 }),
		}),
		lunge = Moves.cut({
			when = { ready, armed, locked, toward, between(250, 650), press.B },
			swing = "stab",
			strike = { 4, 16 },
			length = 27,
			chase = { speed = 50, stop = 150, passing = 10, reach = 150, push = 20 },
		}),

		airLeft = Moves.airCut({ when = { armed, airCombo(1) }, clip = "cut left", strike = { 7, 12 }, length = 20, chain = 14, rate = 1.8 }),
		airRight = Moves.airCut({ when = { armed, airCombo(2) }, clip = "cut right", strike = { 7, 12 }, length = 20, chain = 14, rate = 1.8 }),
		airDown = Moves.airCut({
			when = { armed, airCombo(3) },
			clip = "finish vertical",
			strike = { 5, 11 },
			length = 33,
			rate = 1.2,
			heavy = true,
			power = 2,
			enemies = "spike",
		}),
		whirlwind = Moves.storm({ when = { armed, juggling, airCombo(3) }, whirl = "cut right", power = 3 }),
		airSpin = Moves.spin({ when = { armed, airborne, locked, toward, press.B }, loop = { 5, 17 }, turn = 12 }),
		plunge = Moves.dive({ when = { armed, cuttingAir, hold.B(6) }, raised = 4, falling = 13, last = 17, landingLength = 35 }),
		airDash = Moves.glide({ when = { airborne, press.A } }),

		jump = Moves.leap({ when = { ready, tap.A } }),
		roll = Moves.roll({ when = { ready, moving, hold.A(5) } }),
		sheathe = Moves.putAway({ when = { ready, armed, still, hold.A(20) } }),

		runSlash = Moves.runSlash({ when = { Moves.running } }),
		charge = Moves.charge({ when = { Moves.charged } }),
		parry = Moves.parry({ when = { Moves.blocked, Moves.shieldRaised(8) } }),
	},
})
