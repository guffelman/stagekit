local Actions = require("stagekit_movement.actions")
local Clock = require("stagekit_movement.clock")
local Fields = require("stagekit_movement.fields")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")
local Link = require("stagekit_movement.link")

local MOVE_BODY = "_ZN9daAlink_c7posMoveEv"
local ACTOR = Fields.of("fopAc_ac_c")
local HEIGHT, SPEED_Y = ACTOR.current + 4, ACTOR.speed + 4
local POP, SHARE, DONE = 8, 0.3, 0.5

local M = {}
local before, cutting, owed = 0, false, 0

local function note(ctx)
	before = Native.read(ctx.self, HEIGHT, "f32")
end

local function ease(ctx)
	local link = ctx.self
	local began = not cutting
	cutting = Link.action(link) == Actions.AIR_CUT
	if not cutting then
		owed = 0
		return
	end
	local height = Native.read(link, HEIGHT, "f32")
	local popped = before + Native.read(link, SPEED_Y, "f32") * Clock.step - height
	if began and popped > POP then
		owed = popped
		Native.write(link, HEIGHT, "f32", height + owed)
	elseif owed > DONE then
		local share = Clock.ease(SHARE)
		Native.write(link, HEIGHT, "f32", height - owed * share)
		owed *= 1 - share
	end
end

function M.setup(id)
	Mixin.register(MOVE_BODY, "before", note, 0, id)
	Mixin.register(MOVE_BODY, "after", ease, 0, id)
end

return M
