local Air = require("stagekit_movement.plays.air")
local Ask = require("stagekit_movement.ask")
local Buttons = require("stagekit_movement.buttons")
local Chooser = require("stagekit_movement.chooser")
local Clock = require("stagekit_movement.clock")
local Fields = require("stagekit_movement.fields")
local Fly = require("stagekit_movement.plays.fly")
local Input = require("Courage.Input")
local Link = require("stagekit_movement.link")
local Kinds = require("stagekit_movement.kinds")
local Log = require("Petrichor.Log")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")
local Prompts = require("stagekit_movement.prompts")
local Timer = require("stagekit_movement.timer")
local Storage = require("Petrichor.Storage")

local UPDATE, STICK = "_ZN9daAlink_c7executeEv", "_ZN9daAlink_c12setStickDataEv"
local MOVE_BODY, GRAVITY = "_ZN9daAlink_c7posMoveEv", "_ZN9daAlink_c11initGravityEv"
local LINK = Fields.of("daAlink_c")
local TRIGGER, HELD = LINK.mItemTrigger, LINK.mItemButton
local HALF_TURN, STICK_HELD = 32768, 0.3
local SET_KEPT = "moves.set"

local M = {}
local sets, now, waiting = {}, Buttons.new(), nil
local mod, switches, word, wanted = nil, {}, 0, nil
local plays, starts = {}, {}

local function each(name, ...)
	for _, play in plays do
		if play[name] then
			play[name](...)
		end
	end
end

local function lean(link, gap)
	if now.stick < STICK_HELD then
		return nil
	end
	local way = Native.read(link, LINK.mMoveAngle, "i16") / HALF_TURN * math.pi
	return math.abs((way - math.atan2(gap.x, gap.z) + math.pi) % (2 * math.pi) - math.pi)
end

local function look(link)
	local target = Link.target(link)
	now.link = link
	now.armed, now.ready = Link.armed(link), Link.neutral(link)
	now.free = now.armed or Prompts.free(word)
	now.airborne, now.healthy = Link.aloft(link), Link.healthy()
	now.stick = Native.read(link, LINK.mStickValue, "f32")
	now.locked, now.lean, now.near = target ~= nil, nil, nil
	if target then
		local gap = Link.gapTo(link, target)
		now.lean, now.near = lean(link, gap), vector.magnitude(gap)
	end
	Buttons.advance(now, Native.read(link, TRIGGER, "u8"), Native.read(link, HELD, "u8"))
end

local function take(link, offset, button)
	Native.write(link, offset, "u8", bit32.band(Native.read(link, offset, "u8"), bit32.bnot(button)))
end

local function may(move)
	local kind = starts[move.kind]
	return kind ~= nil and (kind.may == nil or kind.may(now.link, move))
end

local function takePressed(link, move)
	for _, one in move.when do
		if one.button and now.pressed[one.button] then
			take(link, TRIGGER, Buttons[one.button])
		end
	end
end

local function start(link, move)
	local kind = starts[move.kind]
	kind.start(link, move)
	if not kind.pays then
		Ask.pay(move)
	end
end

local function begin(link, move)
	if not Ask.afford(move) then
		return
	end
	takePressed(link, move)
	Buttons.use(now, move)
	each("chosen", link, move)
	if starts[move.kind].onMove then
		waiting = move
		return
	end
	start(link, move)
end

local function reset()
	waiting = nil
	each("reset")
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
	each("watch", link, now)
	local move = Chooser.choose(Ask.set, now, may)
	if now.ready and now.free then
		take(link, TRIGGER, Buttons.A)
		take(link, HELD, Buttons.A)
	end
	if move then
		begin(link, move)
	end
	each("after", link)
end

local function moveBody(ctx)
	local link, move = ctx.self, waiting
	waiting = nil
	if move and may(move) then
		start(link, move)
	end
	each("move", link)
end

local function weigh(ctx)
	each("weigh", ctx.self)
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

function M.stop()
	each("shutdown")
end

function M.current()
	return Ask.set.name
end

function M.change(name)
	wanted = find(name) or error(`there is no move set {name}`, 2)
end

local function gather(given)
	plays = { Air, Fly }
	table.move(given, 1, #given, 3, plays)
	for _, kind in Kinds.order do
		local spec = Kinds.moves[kind]
		if spec.start then
			table.insert(plays, spec)
			starts[kind] = spec
		end
		for _, play in plays do
			starts[kind] = starts[kind] or play[kind]
		end
	end
end

function M.start(id, options, given)
	mod, sets, M.switch = id, options.sets, options.switch
	Ask.now = now
	Ask.set = find(Storage.default(SET_KEPT, sets[1].name)) or sets[1]
	for _, set in sets do
		for name in set.styles do
			now.styles[name] = Storage.default(name, false)
		end
	end
	gather(given)
	Mixin.register(UPDATE, "before", function(ctx)
		word = Prompts.word(ctx.self)
	end, 0, id)
	Mixin.register(STICK, "after", sense, 0, id)
	Mixin.register(MOVE_BODY, "before", moveBody, 0, id)
	Mixin.register(GRAVITY, "after", weigh, 0, id)
	each("setup", id)
	Prompts.setup(id, does)
end

return M
