local Clock = require("stagekit_movement.clock")

local M = { A = 16, B = 8 }

function M.new()
	return { pressed = {}, held = {}, tapped = {}, ages = {}, styles = {}, stick = 0, wasReady = false }
end

local function ageOf(now, name, pressed, held)
	if pressed then
		return 0
	end
	local age = now.ages[name]
	return if age and held then age + Clock.step else nil
end

function M.advance(now, trigger, held)
	if (now.ready and not now.wasReady) or not now.free then
		now.ages.A = nil
	end
	now.wasReady = now.ready
	for _, name in { "A", "B" } do
		local pressed, holding = bit32.btest(trigger, M[name]), bit32.btest(held, M[name])
		now.pressed[name], now.held[name] = pressed, holding
		now.tapped[name] = now.ages[name] ~= nil and not pressed and not holding
		now.ages[name] = ageOf(now, name, pressed, holding)
	end
end

function M.use(now, move)
	for _, one in move.when do
		if one.spends then
			now.ages[one.button] = nil
		end
	end
end

return M
