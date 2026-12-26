local Fields = require("stagekit_movement.fields")
local Mixin = require("Augment.Mixin")
local Save = require("Courage.Save")

local PLAY = "_ZN13dPa_control_c3setEjhtPK4cXyzPK12dKy_tevstr_cPK5csXyzS2_hP18dPa_levelEcallBackaPK8_GXColorSD_S2_f"
local KINDS = {
	"u64", "u32", "u8", "u16", "ptr", "u64", "ptr", "ptr", "u8", "u64", "i8", "u64", "u64", "u64", "f32",
}
local INFO = Fields.of("dComIfG_inf_c")
local EVENTS = Fields.of("dSv_info_c").mSavedata + Fields.of("dSv_save_c").mEvent
local PLAY_INFO = INFO.play - EVENTS
local CONTROL = PLAY_INFO + Fields.of("dComIfG_play_c").mParticle
local PLACE, ANGLE, SIZE = Mixin.cstr("moves place!!!"), Mixin.cstr("moves angle"), Mixin.cstr("moves size!!!!")
local OPAQUE, ANY_ROOM, FULL_LIGHT = 255, -1, 1

local M = { PLAY = PLAY_INFO }

function M.play(effect, place, size)
	for at, value in { place.x, place.y, place.z } do
		Mixin.write(PLACE, (at - 1) * 4, "f32", value)
		Mixin.write(SIZE, (at - 1) * 4, "f32", size)
		Mixin.write(ANGLE, (at - 1) * 2, "i16", 0)
	end
	Mixin.call(PLAY, KINDS, {
		Mixin.read(Save.event_bits(), CONTROL, "u64"), 0, 0, effect, PLACE, 0, ANGLE, SIZE,
		OPAQUE, 0, ANY_ROOM, 0, 0, 0, FULL_LIGHT,
	})
end

return M
