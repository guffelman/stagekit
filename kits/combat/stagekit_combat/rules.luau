local Check = require("stagekit_movement.check")

local FORMS = { repeats = "table", remember = "number", juggles = "number", sinks = "number", toughness = "number" }
local USUAL = { repeats = { 1, 0.75, 0.5 }, remember = 3, juggles = 5, sinks = 0.85, toughness = 1 }
local WHOLE = table.clone(FORMS)
WHOLE.danger, WHOLE.stamina = "number", "setting"

local M = {}

function M.check(where, given)
	return Check.options(where, "balance", given, FORMS, {})
end

function M.use(where, given, sets)
	local rules = Check.options(where, "rules", given, WHOLE, USUAL)
	for _, set in sets do
		set.balance = table.clone(rules)
		for name, value in set.own do
			set.balance[name] = value
		end
	end
	return rules
end

function M.hits(where, moves)
	local most, found = 0, {}
	for _, move in moves do
		for _, one in move.when do
			if one.hit then
				most, found[one.hit] = math.max(most, one.hit), true
			end
		end
	end
	for hit = 1, most do
		if not found[hit] then
			Check.blame(where, `the combo has {most} hits, but none for combo({hit})`)
		end
	end
	return most
end

return M
