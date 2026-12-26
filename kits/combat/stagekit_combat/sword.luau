local Fields = require("stagekit_movement.fields")
local Native = require("Augment.Native")

local LINK = Fields.of("daAlink_c")
local BLADES, BLADE = 3, Fields.of("dCcD_Cps")
local BLADE_SIZE = (LINK.mGuardAtCps - LINK.mAtCps) / BLADES
local WIDTH = LINK.mAtCps + BLADE_SIZE - 8
local POWER = LINK.mAtCps + BLADE.mObjAt + Fields.of("cCcD_ObjAt").mAtp
local KIND = LINK.mAtCps + BLADE.mGObjAt + Fields.of("dCcD_GObjAt").mSpl

local M = {}

function M.soften(link, power)
	for blade = 0, BLADES - 1 do
		Native.write(link, POWER + blade * BLADE_SIZE, "u8", power)
	end
end

function M.widen(link, width)
	for blade = 0, BLADES - 1 do
		Native.write(link, WIDTH + blade * BLADE_SIZE, "f32", width)
	end
end

function M.plain(link)
	for blade = 0, BLADES - 1 do
		Native.write(link, KIND + blade * BLADE_SIZE, "u8", 0)
	end
end

return M
