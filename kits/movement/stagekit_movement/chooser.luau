local Conditions = require("stagekit_movement.conditions")

local M = {}

local function fits(move, now, may)
	if now.asked and not move.answers then
		return false
	end
	for _, one in move.when do
		if not Conditions.holds(one, now) then
			return false
		end
	end
	return may == nil or may(move)
end

function M.choose(set, now, may)
	for _, name in set.order do
		local move = set.moves[name]
		if fits(move, now, may) then
			return move
		end
	end
	return nil
end

return M
