local Chooser = require("stagekit_movement.chooser")

local M = { now = nil, set = nil }

function M.afford()
	return true
end

function M.pay() end

function M.game(question, combo)
	local now = M.now
	now.asked, now.combo = question, combo
	local move = Chooser.choose(M.set, now)
	now.asked, now.combo = nil, nil
	if move and not M.afford(move) then
		return nil, true
	end
	return move, false
end

return M
