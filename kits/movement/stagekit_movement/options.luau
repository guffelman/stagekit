local Check = require("stagekit_movement.check")

local M = {
	FORMS = { sets = "table", switch = "table", body = "boolean", clearance = "boolean", weight = "setting" },
}

function M.plays(where, options)
	local plays = {}
	if options.body then
		local Player = require("stagekit_movement.body.player")
		Player.clear = options.clearance == true
		table.insert(plays, Player)
	elseif options.clearance then
		Check.blame(where, "clearance needs body = true")
	end
	if options.weight then
		local Weight = require("stagekit_movement.weight")
		Weight.use(where, options.weight)
		table.insert(plays, Weight)
	end
	return plays
end

return M
