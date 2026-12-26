local Actions = require("stagekit_movement.actions")
local Aim = require("stagekit_movement.aim")
local Ask = require("stagekit_movement.ask")
local Balance = require("stagekit_combat.balance")
local Clips = require("stagekit_movement.clips")
local Clock = require("stagekit_movement.clock")
local Conditions = require("stagekit_movement.conditions")
local Crowd = require("stagekit_combat.crowd")
local Fields = require("stagekit_movement.fields")
local Kinds = require("stagekit_combat.kinds")
local Link = require("stagekit_movement.link")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")
local Air = require("stagekit_movement.plays.air")
local Spin = require("stagekit_combat.plays.spin")
local Sword = require("stagekit_combat.sword")

local START_SWING, START_FINISHER = "_ZN9daAlink_c17procCutNormalInitEi", "_ZN9daAlink_c17procCutFinishInitEi"
local NEXT_SWING = "_ZN9daAlink_c14checkCutActionEv"
local LINK = Fields.of("daAlink_c")
local COMBO = Fields.of("daPy_py_c").mComboCutCount
local STRIKE_START, STRIKE_END, STEP, RELEASE = LINK.field_0x3478, LINK.field_0x347c, LINK.field_0x3480, LINK.field_0x3484
local MORTAL_DRAWS = { [3] = true, [4] = true }
local LEAST_STEP, MOST_STEP, FREE_STEP = 2, 17, 11
local CLIP_BLEND = 4
local REACH, BRAKE = 95, 2.2
local EARLY, GAME_HITS = 2, 4
local CHARGING, LET_GO = "_ZN9daAlink_c17procCutTurnChargeEv", "_ZN9daAlink_c15cancelCutChargeEv"
local START_CHARGE = "_ZN9daAlink_c21procCutTurnChargeInitEv"
local HELD, BUTTON_B, LAST_HIT = LINK.mItemButton, 8, 4

local M = { cut = { pays = true } }
local current, chosen, fired, arrived, wound, swapped = nil, nil, {}, false, 0, false

local function stepFor(link)
	local target = Link.target(link)
	if not target then
		return FREE_STEP
	end
	local short = vector.magnitude(Link.gapTo(link, target)) - REACH
	return math.clamp(math.sqrt(2 * BRAKE * math.max(short, 0)), LEAST_STEP, MOST_STEP)
end

local function swingAs(link, move)
	local swing = Kinds.SWINGS[move.swing]
	chosen = move
	Mixin.call(if swing.finisher then START_FINISHER else START_SWING, { "ptr", "i32" }, { link, swing.cut })
	chosen = nil
end

local function hitAt(count)
	local hits = Ask.set.hits
	if hits == 0 or count == 0 then
		return nil, false
	end
	return Ask.game("combo", (count - 1) % hits + 1)
end

local function holdSwing(ctx)
	local _, tired = hitAt(Native.read(ctx.self, COMBO, "u8") % GAME_HITS + 1)
	if tired then
		ctx.cancelled, ctx.ret = true, 0
	end
end

local function choose(ctx, finisher)
	current = chosen or hitAt(Native.read(ctx.self, COMBO, "u8"))
	if not current then
		return
	end
	local swing = Kinds.SWINGS[current.swing]
	if (swing.finisher == true) == finisher or chosen then
		Mixin.setArg(0, "i32", swing.cut)
		return
	end
	ctx.cancelled = true
	ctx.ret = 1
	swingAs(ctx.self, current)
	swapped = true
end

local function chooseSwing(ctx)
	choose(ctx, false)
end

local function chooseFinisher(ctx)
	if MORTAL_DRAWS[Mixin.arg(0, "i32")] then
		current = nil
	else
		choose(ctx, true)
	end
end

local function begin(ctx)
	if swapped then
		swapped = false
		return
	end
	local link, move = ctx.self, current
	Native.write(link, STEP, "f32", move and move.step or stepFor(link))
	fired, arrived = {}, false
	if not move then
		return
	end
	Balance.begin(move)
	Ask.pay(move)
	if move.clip then
		Link.show(link, Clips[move.clip], 1, 0, move.length, move.blend or CLIP_BLEND)
		Link.grip(link)
	end
	Native.write(link, STRIKE_START, "f32", move.strike[1])
	Native.write(link, STRIKE_END, "f32", move.strike[2])
	Native.write(link, RELEASE, "f32", move.rest)
	Native.write(link, Link.LAST, "i16", move.length)
	if move.width then
		Sword.widen(link, move.width)
	end
	if move.power then
		Sword.soften(link, move.power)
	end
end

function M.cut.start(link, move)
	Aim.at(link)
	swingAs(link, move)
end

local function release(ctx)
	local link = ctx.self
	if bit32.btest(Native.read(link, HELD, "u8"), BUTTON_B) then
		wound += Clock.step
		return
	end
	Ask.now.wound = wound
	local move = Ask.game("released")
	if move then
		Native.write(link, COMBO, "u8", LAST_HIT)
		M.cut.start(link, move)
		ctx.cancelled = true
		ctx.ret = 1
	end
end

local function chase(link)
	local frame, to = Link.frame(link), current.chase
	if frame < current.strike[1] - EARLY or frame > current.strike[2] then
		return
	end
	local target = Link.target(link)
	local close = target and vector.magnitude(Link.gapTo(link, target)) < to.stop
	Link.run(link, if close then to.passing else to.speed)
	if close and not arrived then
		arrived = true
		Crowd.throw(Link.place(target), to.reach, Link.ahead(link), 0, to.push, 0)
	end
end

local events = {}

function events.hit(link, hit)
	local ahead = Link.ahead(link)
	local middle = Link.place(link) + ahead * hit.ahead
	Crowd.throw(middle, hit.reach, ahead, hit.spread, hit.push, hit.lift)
	if hit.lift > 0 then
		Crowd.jolt(middle, hit.reach, true, true)
	end
end

function events.leap(link, leap)
	current = nil
	Air.leap.start(link, leap)
	if leap.lofts then
		Spin.loft()
	end
end

function events.sound(link, sound)
	Link.sound(link, sound.id)
end

function events.voice(link, voice)
	Link.voice(link, voice.id)
end

local function due(act)
	for _, one in type(act) == "table" and act.when or {} do
		if not Conditions.holds(one, Ask.now) then
			return false
		end
	end
	return true
end

local function fire(link, frames)
	local frame = Link.frame(link)
	for at, one in frames do
		if frame >= one.frame and not fired[at] and due(one.act) then
			fired[at] = true
			if type(one.act) == "function" then
				one.act(link)
			else
				events[one.act.event](link, one.act)
			end
		end
	end
end

function M.watch(link)
	if current and not Link.swinging(link) then
		current = nil
	end
end

function M.move(link)
	if not current or not Link.swinging(link) then
		return
	end
	if current.chase then
		chase(link)
	end
	fire(link, current.frames)
end

function M.winding(link, ready)
	local action = Link.action(link)
	if action ~= Actions.WIND_UP and action ~= Actions.WOUND then
		return nil
	end
	Ask.now.wound = ready
	return Ask.game("released"), wound
end

function M.current(link)
	return if current and Link.swinging(link) then current else nil
end

function M.reset()
	current = nil
end

function M.setup(id)
	Mixin.register(NEXT_SWING, "before", holdSwing, 0, id)
	Mixin.register(START_SWING, "before", chooseSwing, 0, id)
	Mixin.register(START_FINISHER, "before", chooseFinisher, 0, id)
	Mixin.register(START_CHARGE, "before", function(ctx)
		local _, tired = Ask.game("charged")
		if tired then
			ctx.cancelled, ctx.ret = true, 0
		end
	end, 0, id)
	Mixin.register(START_CHARGE, "after", function()
		wound = 0
	end, 0, id)
	Mixin.register(CHARGING, "before", release, 0, id)
	Mixin.register(LET_GO, "before", release, 0, id)
	Mixin.register(START_SWING, "after", begin, 0, id)
	Mixin.register(START_FINISHER, "after", begin, 0, id)
end

return M
