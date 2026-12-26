local Check = require("stagekit_moves.check")
local Conditions = require("stagekit_moves.conditions")
local Kinds = require("stagekit_moves.kinds")

local M = {}

for name, condition in Conditions do
	M[name] = condition
end
M.holds, M.is = nil, nil

for name, spec in Kinds.events do
	M[name] = function(given)
		return Check.event(name, spec, given, Check.line(2))
	end
end

for kind, spec in Kinds.moves do
	M[kind] = function(given)
		return Check.move(kind, spec, given, Check.line(2))
	end
end

function M.set(given)
	return Check.set(given, Check.line(2))
end

function M.play(id, sets, options)
	require("stagekit_moves.engine").start(id, sets, options or {})
end

function M.change(name)
	require("stagekit_moves.engine").change(name)
end

function M.current()
	return require("stagekit_moves.engine").current()
end

function M.reaction()
	return require("stagekit_moves.engine").reaction()
end

return M
