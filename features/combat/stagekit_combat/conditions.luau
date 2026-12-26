local Conditions = require("stagekit_movement.conditions")

local MOST_HITS = 4

local make, flag, asked = Conditions.make, Conditions.flag, Conditions.asked
local M = {}

M.cuttingAir, M.lofted, M.parried = flag("cuttingAir"), flag("lofted"), flag("parried")
M.juggling, M.clicking, M.finishing = flag("juggling"), flag("clicking"), flag("finishing")
M.charged, M.running, M.blocked = asked("charged"), asked("running"), asked("blocked")

function M.released(ticks)
	return asked(`released({ticks})`, function(now)
		return now.asked == "released" and now.wound >= ticks
	end)
end

function M.combo(number)
	if type(number) ~= "number" or number < 1 or number > MOST_HITS or number % 1 ~= 0 then
		error(`combo goes from 1 to {MOST_HITS}, the game counts no further`, 2)
	end
	local made = asked(`combo({number})`, function(now)
		return now.asked == "combo" and now.combo == number
	end)
	made.hit = number
	return made
end

function M.airCombo(...)
	local numbers = { ... }
	return make(`airCombo({table.concat(numbers, ", ")})`, function(now)
		return table.find(numbers, now.airCombo) ~= nil
	end, "B")
end

function M.airCycle(number, of)
	return make(`airCycle({number}, {of})`, function(now)
		return now.airCombo ~= nil and (now.airCombo - 1) % of + 1 == number
	end, "B")
end

function M.shieldRaised(ticks)
	return make(`shieldRaised({ticks})`, function(now)
		return now.shield ~= nil and now.shield <= ticks
	end)
end

return M
