local Actions = require("stagekit_moves.actions")
local Air = require("stagekit_moves.plays.air")
local Ask = require("stagekit_moves.ask")
local Balance = require("stagekit_moves.balance")
local Blade = require("stagekit_moves.blade")
local Buttons = require("stagekit_moves.buttons")
local Charge = require("stagekit_moves.plays.charge")
local Chooser = require("stagekit_moves.chooser")
local Clock = require("stagekit_moves.clock")
local Crowd = require("stagekit_moves.crowd")
local Cut = require("stagekit_moves.plays.cut")
local Dive = require("stagekit_moves.plays.dive")
local Eye = require("stagekit_moves.eye")
local Feel = require("stagekit_moves.feel")
local Fields = require("stagekit_moves.fields")
local Input = require("Courage.Input")
local Link = require("stagekit_moves.link")
local Log = require("Petrichor.Log")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")
local Parry = require("stagekit_moves.plays.parry")
local Prompts = require("stagekit_moves.prompts")
local Settle = require("stagekit_moves.settle")
local Slash = require("stagekit_moves.plays.slash")
local Spin = require("stagekit_moves.plays.spin")
local Storm = require("stagekit_moves.plays.storm")
local Ring = require("stagekit_moves.ring")
local Timer = require("stagekit_moves.timer")
local Storage = require("Petrichor.Storage")

local UPDATE, STICK = "_ZN9daAlink_c7executeEv", "_ZN9daAlink_c12setStickDataEv"
local MOVE_BODY, GRAVITY = "_ZN9daAlink_c7posMoveEv", "_ZN9daAlink_c11initGravityEv"
local LINK = Fields.of("daAlink_c")
local TRIGGER, HELD = LINK.mItemTrigger, LINK.mItemButton
local HALF_TURN, STICK_HELD = 32768, 0.3
local SET_KEPT = "moves.set"

local PLAYS = { Air, Spin, Slash, Dive, Cut, Charge, Parry, Balance, Storm, Ring, Blade }
local STARTS = {}
for _, play in PLAYS do
	for _, kind in { "leap", "glide", "roll", "putAway", "spin", "airCut", "dive", "cut", "storm" } do
		STARTS[kind] = STARTS[kind] or play[kind]
	end
end

local M = {}
local sets, now, waiting = {}, Buttons.new(), nil
local mod, switches, word, wanted = nil, {}, 0, nil

local function lean(link, gap)
	if now.stick < STICK_HELD then
		return nil
	end
	local way = Native.read(link, LINK.mMoveAngle, "i16") / HALF_TURN * math.pi
	return math.abs((way - math.atan2(gap.x, gap.z) + math.pi) % (2 * math.pi) - math.pi)
end

local function look(link)
	local action, target = Link.action(link), Link.target(link)
	now.link = link
	now.armed, now.ready = Link.armed(link), Link.neutral(link)
	now.free = now.armed or Prompts.free(word)
	now.airborne, now.cuttingAir = Link.aloft(link), action == Actions.AIR_CUT
	now.stick = Native.read(link, LINK.mStickValue, "f32")
	now.locked, now.lean, now.near = target ~= nil, nil, nil
	if target then
		local gap = Link.gapTo(link, target)
		now.lean, now.near = lean(link, gap), vector.magnitude(gap)
	end
	local guarding = bit32.btest(Input.pad_hold(), Input.BUTTON.L)
	now.shield = if guarding and not now.guarding then 0 else now.shield + Clock.step
	now.guarding = guarding
	now.parried = Parry.look()
	Buttons.advance(now, Native.read(link, TRIGGER, "u8"), Native.read(link, HELD, "u8"))
end

local function take(link, offset, button)
	Native.write(link, offset, "u8", bit32.band(Native.read(link, offset, "u8"), bit32.bnot(button)))
end

local function may(move)
	local start = STARTS[move.kind]
	return start ~= nil and (start.may == nil or start.may(now.link, move))
end

local function takePressed(link, move)
	for _, one in move.when do
		if one.button and now.pressed[one.button] then
			take(link, TRIGGER, Buttons[one.button])
		end
	end
end

local function begin(link, move)
	takePressed(link, move)
	Buttons.use(now, move)
	if move.kind == "cut" then
		Parry.close()
	end
	if STARTS[move.kind].onMove then
		waiting = move
		return
	end
	if move.kind == "putAway" then
		Prompts.putAway(link)
	end
	STARTS[move.kind].start(link, move)
end

local function reset()
	waiting = nil
	Crowd.reset()
	for _, play in PLAYS do
		play.reset()
	end
end

local function find(name)
	for _, set in sets do
		if set.name == name then
			return set
		end
	end
	return nil
end

local function nextSet()
	wanted = sets[table.find(sets, Ask.set) % #sets + 1]
end

local function change(link)
	Ask.set, wanted = wanted, nil
	reset()
	Storage.store(SET_KEPT, Ask.set.name)
	Storage.save()
	Link.voice(link, Link.SHOUT)
	Log.info(mod, `moves: {Ask.set.name}`)
end

local function toggle(link, name)
	now.styles[name] = not now.styles[name]
	Storage.store(name, now.styles[name])
	Storage.save()
	Log.info(mod, `{name} {if now.styles[name] then "on" else "off"}`)
	if now.styles[name] then
		Link.voice(link, Link.SHOUT)
	else
		Link.sound(link, Link.SWING_SOUND)
	end
end

local function flick(link, name, keys, act)
	local pad = Input.pad_hold()
	local both = keys.pad and bit32.btest(pad, Input.BUTTON.L) and bit32.btest(pad, Input.BUTTON[keys.pad])
	local down = both or keys.key ~= nil and Input.key_down(keys.key)
	if down and not switches[name] then
		act(link, name)
	end
	switches[name] = down
end

local function watchSwitches(link)
	for name, keys in Ask.set.styles do
		flick(link, name, keys, toggle)
	end
	if #sets > 1 and M.switch then
		flick(link, SET_KEPT, M.switch, nextSet)
	end
	if wanted and Link.neutral(link) then
		change(link)
	end
end

local function sense(ctx)
	local link = ctx.self
	Clock.step = Timer.step()
	look(link)
	watchSwitches(link)
	Air.watch(link)
	Spin.watch(link)
	Slash.watch(link)
	Dive.watch(link)
	Storm.watch(link)
	Cut.watch(link)
	Balance.watch(link)
	Crowd.step()
	now.healthy, now.juggling = Link.healthy(), Crowd.aloft(Link.place(link)) ~= nil
	now.lofted, now.airCombo = Spin.lofted(), Slash.asks()
	now.clicking, now.finishing = Slash.clicking(), Slash.finishing()
	local move = Chooser.choose(Ask.set, now, may)
	if now.ready and now.free then
		take(link, TRIGGER, Buttons.A)
		take(link, HELD, Buttons.A)
	end
	if move then
		begin(link, move)
	end
	Feel.remember(link)
end

local function moveBody(ctx)
	local link, move = ctx.self, waiting
	waiting = nil
	if move and may(move) then
		STARTS[move.kind].start(link, move)
	end
	Air.move(link)
	Cut.move(link)
end

local function weigh(ctx)
	Air.weigh(ctx.self)
	Spin.weigh(ctx.self)
	Slash.weigh(ctx.self)
	Dive.weigh(ctx.self)
	Storm.weigh(ctx.self)
end

local function has(kind)
	for _, move in Ask.set.moves do
		if move.kind == kind then
			return true
		end
	end
	return false
end

local does = {}

function does.jump(link)
	return has("leap") and Link.armed(link)
end

function does.roll(link)
	return has("roll") and Link.armed(link) and Link.swinging(link)
end

function does.dash(link)
	return has("glide") and Air.glide.may(link)
end

function M.reaction()
	return Dive.falling() or Dive.landing() or Spin.active() or Slash.current(now.link) or Cut.current(now.link) or Charge.active()
end

function M.current()
	return Ask.set.name
end

function M.change(name)
	wanted = find(name) or error(`there is no move set {name}`, 2)
end

function M.start(id, given, options)
	mod, sets, M.switch = id, given, options.switch
	Ask.now = now
	Ask.set = find(Storage.default(SET_KEPT, given[1].name)) or given[1]
	for _, set in given do
		for name in set.styles do
			now.styles[name] = Storage.default(name, false)
		end
	end
	Crowd.setup()
	Eye.setup(id)
	Mixin.register(UPDATE, "before", function(ctx)
		word = Prompts.word(ctx.self)
	end, 0, id)
	Mixin.register(STICK, "after", sense, 0, id)
	Mixin.register(MOVE_BODY, "before", moveBody, 0, id)
	Mixin.register(GRAVITY, "after", weigh, 0, id)
	for _, play in { Balance, Spin, Slash, Dive, Cut, Charge, Parry, Feel, Settle, Storm, Ring, Blade } do
		play.setup(id)
	end
	Prompts.setup(id, does)
end

return M
