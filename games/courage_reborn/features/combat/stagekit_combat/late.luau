local Fields = require("stagekit_movement.fields")
local Mixin = require("Augment.Mixin")
local Model = require("Courage.Model")
local Native = require("Augment.Native")
local Particles = require("stagekit_combat.particles")
local Save = require("Courage.Save")

local BEGINS = "_ZN6J3DSys8drawInitEv"
local POINTER, SEE_THROUGH = 8, 1
local AFTER_WATER = 0x0C
local SLOT = Fields.of("J3DSys").mDrawBuffer + SEE_THROUGH * POINTER
local LIST = Particles.PLAY - Fields.of("dComIfG_inf_c").play + Fields.of("dComIfG_inf_c").drawlist
	+ Fields.of("dDlst_list_c").mDrawBuffers + AFTER_WATER * POINTER

local M = {}
local system = nil

function M.draw(link, model)
	if not system then
		return
	end
	local usual = Native.read(system, SLOT, "u64")
	Native.write(system, SLOT, "u64", Native.read(Save.event_bits(), LIST, "u64"))
	Model.draw(link, model)
	Native.write(system, SLOT, "u64", usual)
end

function M.setup(id)
	Mixin.register(BEGINS, "before", function(ctx)
		system = ctx.self
	end, 0, id)
end

return M
