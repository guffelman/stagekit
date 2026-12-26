local Moves = require("stagekit_moves")

local ready, armed, moving, still = Moves.ready, Moves.armed, Moves.moving, Moves.still
local locked, toward, back, between = Moves.locked, Moves.toward, Moves.back, Moves.between
local press, tap, hold, combo = Moves.press, Moves.tap, Moves.hold, Moves.combo
local airborne, cuttingAir = Moves.airborne, Moves.cuttingAir
local either, style, hit = Moves.either, Moves.style, Moves.hit
local airCombo, airCycle, juggling, healthy = Moves.airCombo, Moves.airCycle, Moves.juggling, Moves.healthy
local clicking, finishing = Moves.clicking, Moves.finishing
local plain = Moves.check("plain", function(now)
	return not now.styles.rush
end)

local alone = Moves.check("alone", function(now)
	return not now.juggling
end)

local function slice(number, clip, above)
	return Moves.airCut({
		when = { armed, plain, juggling, airCycle(number, 4) },
		clip = clip,
		strike = { 2, 9 },
		length = 12,
		rate = 3.2,
		chain = 8,
		above = above,
		width = 75,
		blend = 3,
	})
end

local function chop(when, power, rate)
	return Moves.airCut({
		when = when,
		clip = "air chop",
		strike = { 13, 19 },
		length = 32,
		rate = rate,
		rise = 8,
		fall = -1.1,
		over = 90,
		above = 15,
		arm = 80,
		width = 110,
		spares = false,
		power = power,
		heavy = true,
		enemies = "spike",
		blade = "twilight",
		swell = 1.15,
	})
end

return Moves.set({
	name = "Sword",
	styles = { rush = { key = 23, pad = "LEFT" } },
	order = {
		"counter", "launcher", "stinger",
		"slam", "airRush", "storm", "sliceLeft", "sliceRight", "sliceDown", "sliceUp", "airSlash1", "airSlash2", "airChop", "airDash",
		"roll", "sheathe", "jump",
		"slash1", "slash2", "slash3", "uplift", "slash4",
		"runSlash", "power", "cleave", "parry",
	},
	moves = {
		slash1 = Moves.cut({ when = { combo(1) }, swing = "left", strike = { 5, 9 }, chain = 15, rest = 30, length = 46, width = 70, spares = healthy }),
		slash2 = Moves.cut({ when = { combo(2) }, swing = "right", strike = { 6, 11 }, chain = 17, rest = 34, length = 50, width = 70, spares = healthy }),
		slash3 = Moves.cut({ when = { combo(3) }, swing = "vertical", strike = { 14, 19 }, chain = 27, rest = 44, length = 62, width = 70, spares = healthy }),
		slash4 = Moves.cut({ when = { combo(4) }, swing = "finish vertical", strike = { 14, 20 }, chain = 46, rest = 46, length = 66, width = 80, enemies = "throw", blade = "twilight" }),
		uplift = Moves.cut({
			when = { combo(4), healthy },
			swing = "finish vertical",
			strike = { 14, 20 },
			chain = 46,
			rest = 46,
			length = 66,
			blade = "twilight",
			enemies = "toss",
			rapid = true,
			spares = true,
			width = 80,
			[16] = hit({ reach = 260, push = 4, lift = 26 }),
			[20] = Moves.leap({ when = { either(hold.B(1), clicking) }, speed = 25 }),
		}),

		launcher = Moves.cut({
			when = { ready, armed, locked, back, press.B },
			swing = "finish left",
			strike = { 10, 15 },
			chain = 24,
			rest = 30,
			length = 40,
			step = 9,
			power = 1,
			enemies = "toss",
			[11] = hit({ reach = 170, push = 2, lift = 24 }),
			[15] = Moves.leap({ when = { hold.B(1) }, speed = 20, lofts = true }),
		}),
		stinger = Moves.cut({
			when = { ready, armed, locked, toward, between(280, 900), press.B },
			swing = "stab",
			strike = { 9, 21 },
			chain = 28,
			rest = 32,
			length = 42,
			step = 58,
			chase = { speed = 58, stop = 140, passing = 8, reach = 120, push = 30 },
		}),
		counter = Moves.cut({
			when = { Moves.parried, armed, press.B },
			swing = "finish right",
			strike = { 5, 10 },
			chain = 20,
			rest = 28,
			length = 44,
			step = 22,
			enemies = "throw",
			[6] = hit({ reach = 190, push = 34, spread = 0.5 }),
		}),

		jump = Moves.leap({ when = { ready, tap.A } }),
		roll = Moves.roll({ when = { ready, moving, hold.A(4) } }),
		sheathe = Moves.putAway({ when = { ready, armed, still, hold.A(27) } }),

		airDash = Moves.glide({ when = { airborne, press.A } }),
		airRush = Moves.spin({ when = { style("rush"), armed, either(airborne, cuttingAir), press.B } }),
		airSlash1 = Moves.airCut({ when = { armed, plain, airCombo(1) }, clip = "air slash left", strike = { 3, 7 }, length = 12 }),
		airSlash2 = Moves.airCut({ when = { armed, plain, airCombo(2) }, clip = "air slash right", strike = { 3, 7 }, length = 12 }),
		sliceLeft = slice(1, "air slice left", -10),
		sliceRight = slice(2, "air slice right", 25),
		sliceDown = slice(3, "air slice down", 0),
		sliceUp = slice(4, "air slice up", 0),
		storm = Moves.storm({ when = { armed, plain, juggling, finishing, airCycle(1, 1) } }),
		airChop = chop({ armed, plain, airCombo(3) }, 2, 1.5),
		slam = Moves.dive({ when = { alone, plain, cuttingAir, hold.B(8) } }),

		runSlash = Moves.runSlash({ when = { Moves.running } }),
		power = Moves.cut({
			when = { Moves.released(6) },
			swing = "finish vertical",
			clip = "overhead",
			strike = { 11, 17 },
			chain = 38,
			rest = 38,
			length = 50,
			step = 14,
			enemies = "throw",
			blade = "twilight",
			swell = 1.25,
			quake = 17,
			[15] = hit({ reach = 180, ahead = 120, push = 26, spread = 0.4 }),
		}),
		cleave = Moves.charge({ when = { Moves.charged }, blade = "twilight", swell = 1.25 }),
		parry = Moves.parry({ when = { Moves.blocked, Moves.shieldRaised(10) } }),
	},
	balance = { juggles = 8, sinks = 0.93, toughness = 4 },
})
