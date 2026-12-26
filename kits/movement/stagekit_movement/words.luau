local Check = require("stagekit_movement.check")
local Conditions = require("stagekit_movement.conditions")
local Kinds = require("stagekit_movement.kinds")

local M = {}

function M.maker(kind)
	local spec = Kinds.moves[kind]
	return function(given)
		return Check.move(kind, spec, given, Check.line(2))
	end
end

local function event(name, spec)
	return function(given)
		return Check.event(name, spec, given, Check.line(2))
	end
end

function M.all()
	local words = table.clone(Conditions.words)
	for name, spec in Kinds.events do
		words[name] = event(name, spec)
	end
	for kind in Kinds.moves do
		words[kind] = M.maker(kind)
	end
	return words
end

return M
