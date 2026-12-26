local Actions = require("stagekit_moves.actions")
local Fields = require("stagekit_moves.fields")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")
local Save = require("Courage.Save")

local POSE = "_ZN9daAlink_c14setSingleAnimeENS_11daAlink_ANMEffsf"
local SWORD_SOUND, VOICE = "_ZN9daAlink_c15seStartSwordCutEj", "_ZN9daAlink_c10voiceStartEj"
local LINK, ACTOR, CONTROL = Fields.of("daAlink_c"), Fields.of("fopAc_ac_c"), Fields.of("J3DFrameCtrl")
local PLACE, FACING, SPEED_Y = ACTOR.current, ACTOR.shape_angle + 2, ACTOR.speed + 4
local BLADES, BLADE = 3, Fields.of("dCcD_Cps")
local BLADE_SIZE = (LINK.mGuardAtCps - LINK.mAtCps) / BLADES
local WIDTH = LINK.mAtCps + BLADE_SIZE - 8
local POWER = LINK.mAtCps + BLADE.mObjAt + Fields.of("cCcD_ObjAt").mAtp
local KIND = LINK.mAtCps + BLADE.mGObjAt + Fields.of("dCcD_GObjAt").mSpl
local GRIP = 0x64
local STATUS = Fields.of("dSv_player_status_a_c")
local HEARTS = Fields.of("dSv_save_c").mPlayer + Fields.of("dSv_player_c").mPlayerStatusA - Fields.of("dSv_save_c").mEvent
local PIECES, QUARTERS = 5, 4
local SWORD_DRAWN, HALF_TURN = 0x103, 32768

local NEUTRAL = {
	[Actions.WAIT] = true,
	[Actions.MOVE] = true,
	[Actions.LOCKED_FREE_MOVE] = true,
	[Actions.LOCKED_WAIT] = true,
	[Actions.LOCKED_MOVE] = true,
	[Actions.TURN] = true,
	[Actions.SIDE_STEP] = true,
}
local ALOFT = { [Actions.JUMP] = true, [Actions.FALL] = true }

local FRAMES = LINK.mUnderFrameCtrl
local M = {
	FRAMES = FRAMES,
	FRAME = FRAMES + CONTROL.mFrame,
	RATE = FRAMES + CONTROL.mRate,
	LAST = FRAMES + CONTROL.mEnd,
	LOOP = FRAMES + CONTROL.mLoop,
	REPEATS = FRAMES + CONTROL.mAttribute,
	SWING_SOUND = 0x20002,
	SHOUT = 0x10001,
}

function M.action(link)
	return Native.read(link, LINK.mProcID, "u16")
end

function M.healthy()
	local save = Save.event_bits()
	local most = Mixin.read(save, HEARTS + STATUS.mMaxLife, "u16") // PIECES * QUARTERS
	return Mixin.read(save, HEARTS + STATUS.mLife, "u16") >= most
end

function M.neutral(link)
	return NEUTRAL[M.action(link)] == true
end

function M.swinging(link)
	local now = M.action(link)
	return now == Actions.SWING or now == Actions.FINISHER
end

function M.aloft(link)
	return ALOFT[M.action(link)] == true
end

function M.armed(link)
	return Native.read(link, LINK.mEquipItem, "u16") == SWORD_DRAWN
end

function M.frame(link)
	return Native.read(link, M.FRAME, "f32")
end

function M.place(link)
	return Fields.point(link, PLACE)
end

function M.ahead(link)
	local way = M.heading(link)
	return vector.create(math.sin(way), 0, math.cos(way))
end

function M.heading(link)
	return Native.read(link, FACING, "i16") / HALF_TURN * math.pi
end

function M.target(link)
	return Fields.pointer(link, LINK.mTargetedActor)
end

function M.gapTo(link, target)
	local gap = M.place(target) - M.place(link)
	return vector.create(gap.x, 0, gap.z)
end

function M.run(link, speed)
	Native.write(link, LINK.mNormalSpeed, "f32", speed)
end

function M.pace(link)
	return Native.read(link, LINK.mNormalSpeed, "f32")
end

function M.rise(link, speed)
	Native.write(link, SPEED_Y, "f32", speed)
end

function M.climb(link)
	return Native.read(link, SPEED_Y, "f32")
end

function M.weigh(link, gravity)
	Native.write(link, ACTOR.gravity, "f32", gravity)
end

function M.show(link, clip, rate, from, to, blend)
	Mixin.call(POSE, { "ptr", "i32", "f32", "f32", "i16", "f32" }, { link, clip, rate, from, to, blend })
end

function M.grip(link)
	Native.write(link, LINK.mLeftHandIndex, "u8", GRIP)
end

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

function M.sound(link, id)
	Mixin.call(SWORD_SOUND, { "ptr", "u32" }, { link, id })
end

function M.voice(link, id)
	Mixin.call(VOICE, { "ptr", "u32" }, { link, id })
end

return M
