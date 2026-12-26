local Fields = require("stagekit_movement.fields")
local Mixin = require("Augment.Mixin")

local ADVANCE = "_ZN12J3DFrameCtrl6updateEv"
local CONTROL = Fields.of("J3DFrameCtrl")
local TIMER = Mixin.cstr("a timer of our own, long enough for one")
local LOOPS, LAST = 2, 1000

local M = {}

function M.step()
	Mixin.write(TIMER, CONTROL.mAttribute, "u8", LOOPS)
	Mixin.write(TIMER, CONTROL.mStart, "i16", 0)
	Mixin.write(TIMER, CONTROL.mEnd, "i16", LAST)
	Mixin.write(TIMER, CONTROL.mLoop, "i16", 0)
	Mixin.write(TIMER, CONTROL.mRate, "f32", 1)
	Mixin.write(TIMER, CONTROL.mFrame, "f32", 0)
	Mixin.call(ADVANCE, { "ptr" }, { TIMER })
	return Mixin.read(TIMER, CONTROL.mFrame, "f32")
end

return M
