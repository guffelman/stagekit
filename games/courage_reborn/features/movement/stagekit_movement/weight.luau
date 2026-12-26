local Actions = require("stagekit_movement.actions")
local Check = require("stagekit_movement.check")
local Fields = require("stagekit_movement.fields")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")

local SET_SPEED = "_ZN9daAlink_c15setNormalSpeedFEff"
local LINK = Fields.of("daAlink_c")
local FORMS = {
	start = "number", cruise = "number", top = "number", stop = "number", lockedStart = "number", lockedStop = "number",
}
local USUAL = { start = 3.4, cruise = 1.3, top = 23, stop = 3, lockedStart = 2.4, lockedStop = 2.8 }

local M = {}
local feel = USUAL

local function weigh(ctx)
	local action = Native.read(ctx.self, LINK.mProcID, "u16")
	local push, brake = Mixin.arg(0, "f32"), Mixin.arg(1, "f32")
	if action == Actions.MOVE then
		if push > 0 then
			local share = math.clamp(math.abs(Native.read(ctx.self, LINK.mNormalSpeed, "f32")) / feel.top, 0, 1)
			Mixin.setArg(0, "f32", feel.start + (feel.cruise - feel.start) * share)
		end
		Mixin.setArg(1, "f32", feel.stop)
	elseif action == Actions.LOCKED_MOVE or action == Actions.LOCKED_FREE_MOVE then
		Mixin.setArg(0, "f32", math.min(push, feel.lockedStart))
		Mixin.setArg(1, "f32", math.min(brake, feel.lockedStop))
	end
end

function M.use(where, given)
	feel = Check.options(where, "weight", given, FORMS, USUAL)
end

function M.setup(id)
	Mixin.register(SET_SPEED, "before", weigh, 0, id)
end

return M
