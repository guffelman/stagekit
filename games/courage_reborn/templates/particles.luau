--!nocheck
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Save = require("Courage.Save")

local PLAY = "_ZN13dPa_control_c3setEjhtPK4cXyzPK12dKy_tevstr_cPK5csXyzS2_hP18dPa_levelEcallBackaPK8_GXColorSD_S2_f"
local PLAY_KINDS = {
	"u64", "u32", "u8", "u16", "ptr", "u64", "ptr", "ptr", "u8", "u64", "i8", "u64", "u64", "u64", "f32",
}
local NOTHING, OPAQUE, ANY_ROOM, FULL_LIGHT = 0, 255, -1, 1
local PARTICLES = Memory.offsetIn("dComIfG_inf_c", "play")
	+ Memory.offsetIn("dComIfG_play_c", "mParticle")
	- Memory.EVENTS
local TINT = Mixin.cstr("tint")
local PLACE, ANGLE, SIZE = Mixin.cstr("effect place"), Mixin.cstr("effect angle"), Mixin.cstr("effect size!")

local Particles = {}

function Particles.play(parts, emitters, place, angle, size, light, tint)
	local control = Mixin.read(Save.event_bits(), PARTICLES, "u64")
	Memory.writePoint(PLACE, 0, place)
	Memory.writePoint(SIZE, 0, { size, size, size })
	for index, turn in ipairs(angle) do
		Mixin.write(ANGLE, (index - 1) * 2, "i16", turn)
	end
	for index, value in ipairs(tint or {}) do
		Mixin.write(TINT, index - 1, "u8", value)
	end
	local color = if tint then Memory.addressOf(TINT) else NOTHING
	for index, part in ipairs(parts) do
		emitters[index] = Mixin.call(PLAY, PLAY_KINDS, {
			control, emitters[index] or NOTHING, 0, part, PLACE, light or NOTHING, ANGLE, SIZE,
			OPAQUE, NOTHING, ANY_ROOM, color, color, NOTHING, FULL_LIGHT,
		})
	end
end

return Particles
