--!nocheck
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")

local NEXT_STEP, ADVANCE = "_Z13fapGm_Executev", "_ZN12J3DFrameCtrl6updateEv"
local TIMER = Mixin.cstr("a timer of our own, long enough for one")
local FRAME, RATE = Memory.offsetIn("J3DFrameCtrl", "mFrame"), Memory.offsetIn("J3DFrameCtrl", "mRate")
local MODE, START, ENDS = Memory.offsetIn("J3DFrameCtrl", "mAttribute"), Memory.offsetIn("J3DFrameCtrl", "mStart"), Memory.offsetIn("J3DFrameCtrl", "mEnd")
local LAST = 1000
local ROUNDING = 0.001

local Clock = { BEAT = 1 / 30, step = 1, share = 1, isBeat = true, isHeld = false }
local passed, listeners = 0, {}

local function measure()
	Mixin.write(TIMER, MODE, "u8", 0)
	Mixin.write(TIMER, START, "i16", 0)
	Mixin.write(TIMER, ENDS, "i16", LAST)
	Mixin.write(TIMER, RATE, "f32", 1)
	Mixin.write(TIMER, FRAME, "f32", 0)
	Mixin.call(ADVANCE, { "ptr" }, { TIMER })
	return Mixin.read(TIMER, FRAME, "f32")
end

function Clock.onStep(listener)
	table.insert(listeners, listener)
end

Mixin.register(NEXT_STEP, "before", function()
	if Clock.isHeld then
		return
	end
	Clock.step = measure()
	passed += Clock.step
	Clock.isBeat = passed >= 1 - ROUNDING
	if Clock.isBeat then
		passed = math.max(0, passed - 1)
	end
	Clock.share = math.min(1, passed + Clock.step)
	for _, listener in ipairs(listeners) do
		listener()
	end
end, 0, "stagekit clock")

return Clock
