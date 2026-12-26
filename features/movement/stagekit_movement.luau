local Check = require("stagekit_movement.check")
local Kinds = require("stagekit_movement.kinds")
local Options = require("stagekit_movement.options")
local Words = require("stagekit_movement.words")

local M = Words.all()

function M.kind(name, spec)
	Kinds.add(name, spec)
	M[name] = Words.maker(name)
	return M[name]
end

function M.set(given)
	return Check.set(given, Check.line(2))
end

function M.play(id, options)
	local where = Check.line(2)
	Check.options(where, "play", options, Options.FORMS, {})
	require("stagekit_movement.engine").start(id, options, Options.plays(where, options))
end

function M.stop()
	require("stagekit_movement.engine").stop()
end

function M.change(name)
	require("stagekit_movement.engine").change(name)
end

function M.current()
	return require("stagekit_movement.engine").current()
end

return M
