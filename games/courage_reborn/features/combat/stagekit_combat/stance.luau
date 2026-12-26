local Actions = require("stagekit_movement.actions")
local Ask = require("stagekit_movement.ask")
local Clock = require("stagekit_movement.clock")
local Cut = require("stagekit_combat.plays.cut")
local Fields = require("stagekit_movement.fields")
local Link = require("stagekit_movement.link")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")

local SWING, FINISHER = "_ZN9daAlink_c13procCutNormalEv", "_ZN9daAlink_c13procCutFinishEv"
local START_SWING, START_FINISHER = "_ZN9daAlink_c17procCutNormalInitEi", "_ZN9daAlink_c17procCutFinishInitEi"
local ROLL = "_ZN9daAlink_c17procFrontRollInitEv"
local START_RUN_SLASH, RUN_SLASHING = "_ZN9daAlink_c10setCutDashEii", "_ZNK9daAlink_c17checkCutDashAnimeEv"
local CHOOSE_STANCE = "_ZN9daAlink_c17setBlendMoveAnimeEf"

local LINK, PLAYER, ACTOR = Fields.of("daAlink_c"), Fields.of("daPy_py_c"), Fields.of("fopAc_ac_c")
local CONTROL = Fields.of("J3DFrameCtrl")
local RATE, FRAME = LINK.mUnderFrameCtrl + CONTROL.mRate, LINK.mUnderFrameCtrl + CONTROL.mFrame
local STRIKE_START, STRIKE_END = LINK.field_0x3478, LINK.field_0x347c
local RELEASE, FOLLOW_THROUGH = LINK.field_0x3484, 2
local UPPER_BODIES = 3
local UPPER_SIZE = (LINK.m_oldFrameCalc - LINK.mUpperFrameCtrl) / UPPER_BODIES
local RUN_CONTROL = LINK.mUpperFrameCtrl + (UPPER_BODIES - 1) * UPPER_SIZE
local FACING = ACTOR.shape_angle + 2

local BUTTON_A, REMEMBERED = 16, 9
local WINDUP, STRIKE, RECOVERY = 0.9, 1.5, 1.15
local STICK_HELD = 0.3
local GUARD_TIME = LINK.field_0x2fb3
local ON_GUARD, STAY = 90, 2
local FINISHERS = { [0] = { 10, 15 }, [1] = { 17, 22 }, [2] = { 9, 14 }, [5] = { 17, 22 } }
local FINISHER_FOLLOW_THROUGH = 6
local EARLY_FINISH, BUFFERED = 0x8000, 2
local M = {}
local dodge, ready = 0, 0

local function startSwing(ctx)
	if Cut.current(ctx.self) then
		return
	end
	local release = Native.read(ctx.self, STRIKE_END, "f32") + FOLLOW_THROUGH
	Native.write(ctx.self, RELEASE, "f32", math.min(release, Native.read(ctx.self, RELEASE, "f32")))
end

local function startFinisher(ctx)
	if Cut.current(ctx.self) then
		return
	end
	local strike = FINISHERS[Mixin.arg(0, "i32")]
	if strike then
		Native.write(ctx.self, STRIKE_START, "f32", strike[1])
		Native.write(ctx.self, STRIKE_END, "f32", strike[2])
		Native.write(ctx.self, RELEASE, "f32", strike[2] + FINISHER_FOLLOW_THROUGH)
	end
end

local function holdRunSlash(ctx)
	local _, tired = Ask.game("running")
	if tired then
		ctx.cancelled, ctx.ret = true, 0
	end
end

local function startRunSlash(ctx)
	local charged = Mixin.arg(1, "i32") ~= 0
	if charged or Mixin.call(RUN_SLASHING, { "ptr" }, { ctx.self }) == 0 then
		return
	end
	local move = Ask.game("running")
	if move then
		Ask.pay(move)
		Native.write(ctx.self, RUN_CONTROL + CONTROL.mEnd, "i16", move.length)
		Native.write(ctx.self, RUN_CONTROL + CONTROL.mRate, "f32", move.rate)
	end
end

local function swing(ctx)
	local link, hit = ctx.self, Cut.current(ctx.self)
	local frame = Native.read(link, FRAME, "f32")
	local strikeEnd = Native.read(link, STRIKE_END, "f32")
	if dodge > 0 and frame >= strikeEnd then
		dodge = 0
		if Native.read(link, LINK.mStickValue, "f32") > STICK_HELD then
			Native.write(link, FACING, "i16", Native.read(link, LINK.mMoveAngle, "i16"))
		end
		ctx.cancelled = true
		ctx.ret = Mixin.call(ROLL, { "ptr" }, { link })
		return
	end
	local flags = Native.read(link, PLAYER.mNoResetFlg0, "u32")
	Native.write(link, PLAYER.mNoResetFlg0, "u32", bit32.band(flags, bit32.bnot(EARLY_FINISH)))
	if hit then
		local buffered = bit32.btest(Native.read(link, PLAYER.mNoResetFlg2, "u32"), BUFFERED)
		Native.write(link, RELEASE, "f32", if buffered then hit.chain else hit.rest)
	end
	if Native.read(link, RATE, "f32") == 0 then
		return
	end
	if hit then
		Native.write(link, RATE, "f32", 1)
		return
	end
	local rate = RECOVERY
	if frame < Native.read(link, STRIKE_START, "f32") then
		rate = WINDUP
	elseif frame < strikeEnd then
		rate = STRIKE
	end
	Native.write(link, RATE, "f32", rate)
end

local function stayReady(link, action)
	local attacking = action == Actions.SWING or action == Actions.FINISHER
	local armed = Link.armed(link)
	if attacking or (action == Actions.ROLL and armed) then
		ready = ON_GUARD
	else
		ready = if armed then math.max(ready - Clock.step, 0) else 0
	end
end

local function chooseStance(ctx)
	if ready > 0 then
		Native.write(ctx.self, GUARD_TIME, "u8", math.max(Native.read(ctx.self, GUARD_TIME, "u8"), STAY))
	end
end

function M.after(link)
	local action = Link.action(link)
	stayReady(link, action)
	if action ~= Actions.SWING and action ~= Actions.FINISHER then
		dodge = 0
	elseif bit32.btest(Native.read(link, LINK.mItemTrigger, "u8"), BUTTON_A) then
		dodge = REMEMBERED
	else
		dodge = math.max(dodge - Clock.step, 0)
	end
end

function M.setup(id)
	Mixin.register(START_SWING, "after", startSwing, 0, id)
	Mixin.register(START_FINISHER, "after", startFinisher, 0, id)
	Mixin.register(START_RUN_SLASH, "before", holdRunSlash, 0, id)
	Mixin.register(START_RUN_SLASH, "after", startRunSlash, 0, id)
	Mixin.register(SWING, "before", swing, 0, id)
	Mixin.register(FINISHER, "before", swing, 0, id)
	Mixin.register(CHOOSE_STANCE, "before", chooseStance, 0, id)
end

return M
