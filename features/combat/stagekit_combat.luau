local Check = require("stagekit_movement.check")
local Conditions = require("stagekit_combat.conditions")
local Kinds = require("stagekit_combat.kinds")
local Movement = require("stagekit_movement")
local Rules = require("stagekit_combat.rules")
local Words = require("stagekit_movement.words")

local M = Words.all()

for name, condition in Conditions do
	M[name] = condition
end
M.change, M.current, M.stop = Movement.change, Movement.current, Movement.stop

function M.kind(name, spec)
	Kinds.add(name, spec)
	M[name] = Words.maker(name)
	return M[name]
end

function M.set(given)
	local where = Check.line(2)
	local made = Check.set(given, where)
	made.hits, made.own = Rules.hits(where, made.moves), Rules.check(where, given.balance)
	return made
end

function M.stamina()
	return require("stagekit_combat.stamina").left()
end

function M.play(id, options)
	local plays = require("stagekit_combat.options").plays(Check.line(2), options)
	require("stagekit_movement.engine").start(id, options, plays)
end

return M
