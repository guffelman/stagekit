local Chooser = require("stagekit_moves.chooser")

local M = { now = nil, set = nil }

function M.game(question, combo)
	local now = M.now
	now.asked, now.combo = question, combo
	local move = Chooser.choose(M.set, now)
	now.asked, now.combo = nil, nil
	return move
end

return M
