--!nocheck
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Save = require("Courage.Save")

local SHOCK = Memory.offsetIn("dComIfG_inf_c", "play") + Memory.offsetIn("dComIfG_play_c", "mVibration") - Memory.EVENTS
local MODE, PATTERN, LENGTH, ROUNDS, FLAGS, PLACE, FRAME = 4, 8, 12, 16, 20, 24, 36
local CUSTOM, UP_AND_DOWN = 0, 0x1E
local TREMOR, RUMBLE = 0xA8000000, 0xAAA80000
local BIG = 1.5
local UP = { 0, 1, 0 }
local FARTHEST = 1500

local Shake = {}

function Shake.start(size, far)
	if far > FARTHEST then
		return
	end
	local big = size >= BIG
	local events = Save.event_bits()
	Mixin.write(events, SHOCK + PATTERN, "u32", if big then RUMBLE else TREMOR)
	Mixin.write(events, SHOCK + LENGTH, "i32", if big then 16 else 8)
	Mixin.write(events, SHOCK + ROUNDS, "i32", 0)
	Mixin.write(events, SHOCK + FLAGS, "i32", UP_AND_DOWN)
	Memory.writePoint(events, SHOCK + PLACE, UP)
	Mixin.write(events, SHOCK + FRAME, "i32", 0)
	Mixin.write(events, SHOCK + MODE, "i32", CUSTOM)
end

return Shake
