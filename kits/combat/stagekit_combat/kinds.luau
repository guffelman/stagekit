local Clips = require("stagekit_movement.clips")
local Kinds = require("stagekit_movement.kinds")

local SWINGS = {
	["vertical"] = { cut = 0 },
	["left"] = { cut = 1 },
	["right"] = { cut = 2 },
	["combo stab"] = { cut = 3 },
	["stab"] = { cut = 4 },
	["finish left"] = { cut = 0, finisher = true },
	["finish vertical"] = { cut = 1, finisher = true },
	["finish stab"] = { cut = 2, finisher = true },
	["finish right"] = { cut = 5, finisher = true },
}
local REACTIONS = { toss = true, throw = true, shove = true, spike = true }

local REACTS = { enemies = REACTIONS, rapid = "boolean", spares = "rule" }
local CHAINS, RESTS = 6, 12

local M = { SWINGS = SWINGS }

function M.add(name, spec)
	Kinds.add(name, spec)
	spec.takes.cost = "number"
	for react, form in REACTS do
		spec.takes[react] = form
	end
end

M.add("cut", {
	needs = { swing = SWINGS, strike = "span", length = "number" },
	takes = {
		chain = "number", rest = "number", step = "number", power = "number", chase = "table",
		clip = Clips, blend = "blend", blade = "string", swell = "number", quake = "number", width = "number",
	},
	complete = function(made)
		made.chain = made.chain or made.strike[2] + CHAINS
		made.rest = made.rest or math.min(made.length, made.strike[2] + RESTS)
	end,
})
M.add("spin", {
	takes = {
		loop = "span", rate = "number", turn = "number", ticks = "number", again = "number", most = "number",
		speed = "number", leaves = "number", passing = "number", drift = "number", close = "number", holds = "number",
		rise = "number", keepUp = "number", fall = "number", power = "number",
		cone = "number", over = "number", climb = "number", sink = "number",
	},
	gives = {
		loop = { 18, 34 }, rate = 1.5, turn = 8, ticks = 16, again = 7, most = 3,
		speed = 50, leaves = 30, passing = 9, drift = 8, close = 130, holds = 48,
		rise = 4, keepUp = 2, fall = -1.2, power = 1,
		cone = 60, over = 40, climb = 8, sink = -14, rapid = true,
	},
})
M.add("airCut", {
	needs = { clip = Clips, strike = "span", length = "number" },
	takes = {
		rate = "number", chain = "number", blend = "blend", power = "number", heavy = "boolean",
		speed = "number", passing = "number", close = "number", leaves = "number",
		rise = "number", fall = "number", reach = "number", cone = "number",
		over = "number", climb = "number", sink = "number", above = "number", arm = "number", width = "number", blade = "string", swell = "number",
	},
	gives = {
		rate = 0.9, chain = 9, blend = 3, power = 1, heavy = false,
		speed = 22, passing = 6, close = 130, leaves = -1.35,
		rise = 4, fall = -0.6, reach = 320, cone = 60,
		over = 80, climb = 9, sink = -3.5, above = -10, arm = 95, width = 75, rapid = true, spares = true,
	},
})
M.add("dive", {
	takes = {
		clip = Clips, raised = "number", falling = "number", last = "number", blend = "blend",
		hang = "number", float = "number", speed = "number",
		landing = Clips, landingLength = "number", landingBlend = "blend",
		reach = "number", push = "number", lift = "number", power = "number",
		core = "number", edge = "number", miss = "number", blade = "string", swell = "number",
	},
	gives = {
		clip = "air cut", raised = 35, falling = 44, last = 56, blend = 4,
		hang = 5, float = 3, speed = 48,
		landing = "slam landing", landingLength = 46, landingBlend = 2,
		reach = 300, push = 30, lift = 14, power = 2, enemies = "throw", rapid = true,
		core = 130, edge = 0.5, miss = 0.7,
	},
})
M.add("storm", {
	takes = {
		whirl = Clips, whirlRate = "number", whirlLength = "number", whirlBlend = "blend",
		ticks = "number", above = "number", high = "number", radius = "number", swirl = "number",
		hang = "number", float = "number", speed = "number", reach = "number", push = "number", lift = "number",
		power = "number", core = "number", edge = "number", miss = "number", blade = "string", swell = "number",
	},
	gives = {
		whirl = "air whirl", whirlRate = 1.7, whirlLength = 12, whirlBlend = 3,
		ticks = 36, above = 130, high = 130, radius = 175, swirl = 0.13, bursts = true, swell = 1.2,
		clip = "air cut", raised = 35, falling = 44, last = 56, blend = 3,
		hang = 4, float = 3, speed = 66,
		landing = "slam landing", landingLength = 46, landingBlend = 2,
		reach = 430, push = 34, lift = 0, power = 40, enemies = "throw", rapid = true,
		core = 340, edge = 1, miss = 1,
	},
})
M.add("charge", {
	takes = {
		strike = "span", length = "number", swings = "number", rest = "number",
		speed = "number", carry = "number", hurry = "number", cone = "number", stop = "number",
		ahead = "number", reach = "number", height = "number", push = "number", trail = "number",
		blade = "string", swell = "number",
	},
	gives = {
		strike = { 16, 20 }, length = 42, swings = 12, rest = 30,
		speed = 46, carry = 16, hurry = 3, cone = 60, stop = 210,
		ahead = 150, reach = 200, height = 60, push = 42, trail = 21, enemies = "shove",
	},
})
M.add("runSlash", {
	takes = { length = "number", rate = "number" },
	gives = { length = 20, rate = 0.8 },
})
M.add("parry", {
	takes = { open = "number", reach = "number", push = "number", nudge = "number" },
	gives = { open = 30, reach = 220, push = 16, nudge = 7 },
})
Kinds.moves.leap.takes.lofts = "boolean"
for _, spec in Kinds.moves do
	spec.takes.cost = "number"
end

Kinds.events.hit = {
	takes = {
		reach = "number", ahead = "number", push = "number", spread = "number", lift = "number",
	},
	gives = { reach = 170, ahead = 100, push = 0, spread = 0, lift = 0 },
}
Kinds.events.sound = { needs = { id = "number" }, gives = {} }
Kinds.events.voice = { needs = { id = "number" }, gives = {} }

return M
