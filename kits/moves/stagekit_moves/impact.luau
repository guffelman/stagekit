local Fields = require("stagekit_moves.fields")
local Mixin = require("Augment.Mixin")
local Particles = require("stagekit_moves.particles")
local Screen = require("stagekit_moves.screen")
local Sounds = require("stagekit_moves.sounds")
local Save = require("Courage.Save")

local SOUND = "_ZN9daAlink_c17seStartOnlyReverbEj"
local SHOCK = Particles.PLAY + Fields.of("dComIfG_play_c").mVibration
local MODE, PATTERN, LENGTH, ROUNDS, FLAGS, PLACE, FRAME = 4, 8, 12, 16, 20, 24, 36
local TREMOR, RUMBLE, UP_AND_DOWN = 0xA8000000, 0xAAA80000, 0x1E
local SQUARES, THUD = 0x9F4, 0x200B3
local GROUND = { 0x9D0, 0x9D1, 0x9D2, 0x9D3, 0x9D4, 0x9D5 }
local CHEST = vector.create(0, 90, 0)
local MARK = "_ZN13dPa_control_c10setHitMarkEtP10fopAc_ac_cPK4cXyzPK5csXyzS4_j"
local SPARK = "_ZN13dPa_control_c3setEhtPK4cXyzPK12dKy_tevstr_cPK5csXyzS2_hP18dPa_levelEcallBackaPK8_GXColorSD_S2_f"
local SLAM_EFFECT = "_ZN9daAlink_c25setCutLargeJumpLandEffectEv"
local SKIPS_PAUSE = "_ZNK9daAlink_c22checkCutJumpCancelTurnEv"
local PAINT, SHADE = 9, 10
local LIGHT, DEEP = Mixin.cstr("TWLT"), Mixin.cstr("TWDK")
local COLORS = { [LIGHT] = { 50, 104, 255, 255 }, [DEEP] = { 44, 58, 255, 255 } }
local BURST = { vector.create(0, 0, 0), vector.create(38, 34, 0), vector.create(-34, 20, 26), vector.create(6, -40, -30) }

local SMALL_MARK, APART = 7, 0.07

local M = { charged = false, small = false, blast = false, silent = false }
local marking, marked = false, {}

local function soften(ctx)
	local now = os.clock()
	local struck = tostring(Mixin.arg(1, "ptr"))
	if now - (marked[struck] or 0) < APART then
		ctx.cancelled = true
		return
	end
	marked[struck] = now
	Mixin.setArg(0, "u16", SMALL_MARK)
end

function M.shake(big)
	local events = Save.event_bits()
	Mixin.write(events, SHOCK + PATTERN, "u32", if big then RUMBLE else TREMOR)
	Mixin.write(events, SHOCK + LENGTH, "i32", if big then 16 else 8)
	Mixin.write(events, SHOCK + ROUNDS, "i32", 0)
	Mixin.write(events, SHOCK + FLAGS, "i32", UP_AND_DOWN)
	for at, value in { 0, 1, 0 } do
		Mixin.write(events, SHOCK + PLACE + (at - 1) * 4, "f32", value)
	end
	Mixin.write(events, SHOCK + FRAME, "i32", 0)
	Mixin.write(events, SHOCK + MODE, "i32", 0)
end

function M.sound(link, id)
	Mixin.call(SOUND, { "ptr", "u32" }, { link, id })
end

function M.hit(link, blade, place, big)
	M.shake(big)
	Screen.flash(link, if big then 0.6 else 0.45)
	Sounds.play(blade, if big then "heavy" else "hit")
	for _, from in BURST do
		Particles.play(SQUARES, place + CHEST + from, if big then 1.3 else 0.9)
	end
end

function M.quake(link, place, size)
	M.shake(true)
	M.sound(link, THUD)
	for _, effect in GROUND do
		Particles.play(effect, place, size)
	end
end

function M.setup(id)
	for address, color in COLORS do
		for at, value in color do
			Mixin.write(address, at - 1, "u8", value)
		end
	end
	for _, loud in { SLAM_EFFECT, SOUND } do
		Mixin.register(loud, "before", function(ctx)
			if M.silent then
				ctx.cancelled = true
			end
		end, 0, id)
	end
	Mixin.register(SKIPS_PAUSE, "before", function(ctx)
		if M.small or M.blast then
			ctx.cancelled, ctx.ret = true, 1
		end
	end, 0, id)
	Mixin.register(MARK, "before", function(ctx)
		marking = M.charged
		if M.small then
			soften(ctx)
		end
	end, 0, id)
	Mixin.register(MARK, "after", function()
		marking = false
	end, 0, id)
	Mixin.register(SPARK, "before", function()
		if marking or M.blast then
			Mixin.setArg(PAINT, "ptr", LIGHT)
			Mixin.setArg(SHADE, "ptr", DEEP)
		end
	end, 0, id)
end

return M
