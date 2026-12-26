local Ask = require("stagekit_movement.ask")
local Check = require("stagekit_movement.check")
local Clock = require("stagekit_movement.clock")

local FORMS = { most = "number", back = "number", waits = "number" }
local USUAL = { most = 100, back = 1.5, waits = 20 }

local M = {}
local rule, left, resting = nil, 0, 0

local function afford(move)
	return (move.cost or 0) <= left
end

local function pay(move)
	if move.cost then
		left, resting = left - move.cost, rule.waits
	end
end

function M.use(where, given)
	rule = Check.options(where, "stamina", given, FORMS, USUAL)
	left = rule.most
	Ask.afford, Ask.pay = afford, pay
end

function M.watch()
	if resting > 0 then
		resting -= Clock.step
	else
		left = math.min(left + rule.back * Clock.step, rule.most)
	end
end

function M.left()
	return if rule then left else nil, rule and rule.most
end

return M
