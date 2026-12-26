local Fields = require("stagekit_movement.fields")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")

local TAKE_DAMAGE = "_ZN9daAlink_c14setDamagePointEiiii"
local LAND = "_ZN9daAlink_c18setLandDamagePointEi"
local CYLINDERS, CYLINDER_SIZE = 3, 448
local TARGETS = Fields.of("daAlink_c").mTgCyls + Fields.of("dCcD_Cyl").mObjTg + Fields.of("cCcD_ObjTg").mRPrm
local STRUCK, FLOOR = 1, 1

local M = { times = 1 }
local landing = false

local function struck(link)
	for index = 0, CYLINDERS - 1 do
		if bit32.btest(Native.read(link, TARGETS + index * CYLINDER_SIZE, "u32"), STRUCK) then
			return true
		end
	end
	return false
end

local function harden(ctx)
	local damage, fromFight = Mixin.arg(0, "i32"), Mixin.arg(2, "i32") ~= 0
	if damage <= 0 or landing or not fromFight then
		return
	end
	if damage > FLOOR or struck(ctx.self) then
		Mixin.setArg(0, "i32", math.round(damage * M.times))
	end
end

function M.setup(id)
	Mixin.register(LAND, "before", function()
		landing = true
	end, 0, id)
	Mixin.register(LAND, "after", function()
		landing = false
	end, 0, id)
	Mixin.register(TAKE_DAMAGE, "before", harden, 0, id)
end

return M
