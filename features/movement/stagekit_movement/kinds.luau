local Clips = require("stagekit_movement.clips")

local M = { moves = {}, order = {}, events = {} }

function M.add(name, spec)
	if M.moves[name] then
		error(`there is already a kind {name}`, 3)
	end
	spec.takes, spec.gives = spec.takes or {}, spec.gives or {}
	M.moves[name] = spec
	table.insert(M.order, name)
end

M.add("leap", {
	onFrame = true,
	takes = { speed = "number", fall = "number" },
	gives = { speed = 12.5, fall = -1.35 },
})
M.add("roll", {})
M.add("putAway", {})
M.add("glide", {
	takes = {
		clip = Clips, from = "number", to = "number", rate = "number", blend = "blend",
		ticks = "number", speed = "number", leaves = "number",
	},
	gives = {
		clip = "combo stab", from = 0, to = 14, rate = 1.5, blend = 4,
		ticks = 9, speed = 54, leaves = 30,
	},
})
M.add("fly", {
	takes = {
		clip = Clips, from = "number", to = "number", rate = "number", blend = "blend", button = { A = true, B = true },
		ticks = "number", climbs = "number", lift = "number", sinks = "number", speed = "number", turn = "number", fall = "number",
	},
	gives = {
		clip = "combo stab", from = 0, to = 14, rate = 1, blend = 6, button = "A",
		ticks = 90, climbs = 14, lift = 16, sinks = -2.5, speed = 34, turn = 6, fall = -1.35,
	},
})

return M
