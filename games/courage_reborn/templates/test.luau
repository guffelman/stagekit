--!nocheck
local ActorClass = require("Courage.ActorClass")
local Events = require("Petrichor.Events")
local GameEvents = require("Courage.GameEvents")
local Hook = require("Augment.Hook")
local Mixin = require("Augment.Mixin")
local Player = require("Courage.Player")
local World = require("Courage.World")
local List = require("stagekit_actor_list")
local Memory = require("stagekit_memory")

local BUTTONS = {
	left = 0x1, right = 0x2, down = 0x4, up = 0x8,
	Z = 0x10, R = 0x20, L = 0x40, A = 0x100, B = 0x200, X = 0x400, Y = 0x800, start = 0x1000,
}
local HELD = Memory.offsetIn("JUTGamePad", "mButton")
local PRESSED = HELD + 4
local TRIGGERS, PULLED = { [BUTTONS.L] = HELD + 0xE, [BUTTONS.R] = HELD + 0xF }, 255
local SET_POSITION = "_ZN9daAlink_c20setPlayerPosAndAngleEPK4cXyzsi"
local FULL_TURN, STEP = 0x10000, 1 / 30
local SETTLE, TRAVEL_TIME, HOUR = 1.5, 25, 15
local SET_TIME = "_Z19dKy_instant_timechgf"
local LIMIT, NEAR, STUCK_AFTER, MOVES, PHOTO_TIME = 60, 70, 3, 25, 1.2

local pad = { held = 0, before = 0, heading = nil, push = 1, played = nil }
local isSetUp = false
local hasLoaded = false

local Test = {}
Test.__index = Test

local function spotOf(point)
	return vector.create(point.x or point[1], point.y or point[2], point.z or point[3])
end

local function angleTo(from, to)
	return math.floor(math.atan2(to.x - from.x, to.z - from.z) / (math.pi * 2) * FULL_TURN)
end

local function flatly(from, to)
	return math.sqrt((to.x - from.x) ^ 2 + (to.z - from.z) ^ 2)
end

local function codeOf(button)
	return BUTTONS[button] or error("there is no button " .. tostring(button), 3)
end

local function linkHere()
	return if Player.get_position() then Player.actor() else error("Link is not in the stage", 3)
end

function Test.new(about)
	local self = setmetatable(about or {}, Test)
	self.__index = self
	return self
end

function Test.link()
	return Player.actor()
end

function Test:wait(seconds)
	coroutine.yield(seconds or 0)
end

function Test:expect(isTrue, wanted)
	if not isTrue then
		error("expected " .. tostring(wanted or "something else"), 2)
	end
end

function Test:expectAt(point, near)
	local far = self:farFrom(point)
	if far > (near or NEAR) then
		error(string.format("expected Link somewhere else, he is %.0f away", far), 2)
	end
end

function Test:waitFor(check, seconds, wanted)
	local left = seconds or 5
	while left > 0 do
		local found = check()
		if found then
			return found
		end
		left -= self:step()
	end
	return error(string.format("waited %g seconds for %s", seconds or 5, wanted or "something"), 2)
end

function Test:never(check, seconds, unwanted)
	local left = seconds
	while left > 0 do
		if check() then
			error("did not expect " .. tostring(unwanted or "this"), 2)
		end
		left -= self:step()
	end
end

function Test:step()
	return coroutine.yield(0) or STEP
end

function Test:hold(button)
	pad.held = bit32.bor(pad.held, codeOf(button))
end

function Test:release(button)
	pad.held = if button then bit32.band(pad.held, bit32.bnot(codeOf(button))) else 0
end

function Test:press(button, seconds)
	self:hold(button)
	self:wait(seconds or 0.1)
	self:release(button)
	self:wait(0.1)
end

function Test:walk(angle, push)
	pad.heading, pad.push = angle, push or 1
end

function Test:replay(played)
	pad.played = { steps = played, at = 1, left = played[1] and played[1][1] or 0 }
	while pad.played do
		self:step()
	end
	self:release()
	self:stand()
end

function Test:stand()
	pad.heading = nil
end

function Test:spot()
	local x, y, z = Player.get_position()
	return if x then vector.create(x, y, z) else error("Link is not in the stage", 2)
end

function Test:farFrom(point)
	return vector.magnitude(spotOf(point) - self:spot())
end

function Test:walkTo(point, near)
	local goal = spotOf(point)
	local closest, waited = math.huge, 0
	while true do
		local at = self:spot()
		local far = flatly(at, goal)
		if far < (near or NEAR) then
			break
		elseif far < closest - MOVES then
			closest, waited = far, 0
		elseif waited > STUCK_AFTER then
			self:stand()
			error(string.format("Link is stuck at %.0f %.0f %.0f, %.0f away from where he should go", at.x, at.y, at.z, far), 2)
		end
		self:walk(angleTo(at, goal))
		waited += self:step()
	end
	self:stand()
end

function Test:put(point, angle)
	local link, spot = linkHere(), spotOf(point)
	Mixin.call(SET_POSITION, { "ptr", "ptr", "i16", "i32" }, { link, Mixin.cstr(string.pack("<fff", spot.x, spot.y, spot.z)), angle or 0, 1 })
	self:wait(0.1)
end

function Test:face(point)
	local link = Hook.View("fopAc_ac_c", linkHere())
	local angle = angleTo(self:spot(), spotOf(point))
	link.shape_angle.y, link.current.angle.y = angle, angle
end

function Test:wander(seconds, seed)
	math.randomseed(seed or 1)
	local names = { "A", "B", "X", "Y", "Z", "L", "R" }
	local left = seconds
	while left > 0 do
		self:walk(math.random(-0x8000, 0x7FFF))
		if math.random() < 0.6 then
			self:press(names[math.random(1, #names)])
		end
		left -= 0.5
		self:wait(0.3)
	end
	self:stand()
end

function Test:hearts()
	return Player.get_hearts() / 4
end

function Test:setHearts(hearts, most)
	Player.set_max_hearts((most or math.max(hearts, 3)) * 4)
	Player.set_hearts(hearts * 4)
end

function Test:stage()
	return World.current_stage(), World.current_room()
end

function Test:switch(number, room)
	return Memory.isSwitch(number, room or World.current_room())
end

function Test:setSwitch(number, on, room)
	Memory.setSwitch(number, room or World.current_room(), on)
end

function Test:flag(flag)
	return Memory.isEvent(flag)
end

function Test:setFlag(flag, on)
	Memory.setEvent(flag, on)
end

function Test:has(item)
	return Memory.hasItem(item)
end

function Test:give(item)
	Memory.giveItem(item)
end

function Test:actors(name)
	local out = {}
	List.each(function(actor)
		if List.nameOf(actor) == name then
			table.insert(out, Hook.View("fopAc_ac_c", actor))
		end
	end)
	return out
end

function Test:actor(name)
	local nearest, least = nil, math.huge
	for _, view in ipairs(self:actors(name)) do
		local far = self:farFrom(view.current.pos)
		if far < least then
			nearest, least = view, far
		end
	end
	return nearest
end

function Test:script(name)
	local found = nil
	Events.fire("stagekit:scripts", function(entry)
		if entry.name == name and (entry.id == 0 or ActorClass.find_any(entry.id)) then
			found = found or entry.script
		end
	end)
	return found
end

function Test:say(text, ...)
	self.tell("say", { text = if select("#", ...) > 0 then string.format(text, ...) else tostring(text) })
end

function Test:photo(name)
	local taken = rawget(self, "photosTaken") or {}
	if taken[name] then
		error(string.format("this test already took a picture called %s, give each picture its own name", name), 2)
	end
	taken[name] = true
	self.photosTaken = taken
	self.tell("photo", { photo = name })
	self:wait(PHOTO_TIME)
end

local function go(stage, room, spawn)
	local left, refusal = TRAVEL_TIME, nil
	hasLoaded = false
	repeat
		local isLeaving, reason = pcall(World.warp, stage, spawn, room)
		refusal = reason
		left -= coroutine.yield(0.2) or STEP
	until isLeaving or left < 0
	while left > 0 and not (hasLoaded and World.current_stage() == stage and Player.get_position()) do
		left -= coroutine.yield(0) or STEP
	end
	left -= coroutine.yield(SETTLE) or SETTLE
	while left > 0 and GameEvents.running() do
		left -= coroutine.yield(0) or STEP
	end
	if left <= 0 then
		error(string.format("could not enter %s room %d at spawn %d: %s", stage, room, spawn, tostring(refusal or "it never let Link go")), 0)
	end
end

function Test:begin()
	local starts = self.starts or {}
	if starts.stage then
		go(starts.stage, starts.room or 0, starts.spawn or 0)
	else
		self:waitFor(Player.get_position, TRAVEL_TIME, "Link to be in the stage")
	end
	if starts.at then
		self:put(starts.at, starts.angle)
	end
	if starts.back then
		local restart = Memory.game().mRestart
		Memory.copy(restart.mRoomPos, starts.back)
		restart.mRoomAngleY = starts.backAngle or 0
	end
	if starts.hour then
		Mixin.call(SET_TIME, { "f32" }, { starts.hour * HOUR })
	end
	if starts.hearts then
		self:setHearts(starts.hearts)
	end
end

local function playStep()
	local played = pad.played
	while played.left == 0 do
		played.at += 1
		local step = played.steps[played.at]
		if step == nil then
			pad.played = nil
			return
		end
		played.left = step[1]
	end
	played.left -= 1
	local step = played.steps[played.at]
	pad.held, pad.push = step[2], step[4]
	pad.heading = if step[4] > 0 then step[3] else nil
end

local Runner = {}
Runner.__index = Runner

function Test.runner(list, tell)
	return setmetatable({ list = list, tellAll = tell, at = 0 }, Runner)
end

function Runner:next()
	self.at += 1
	local entry = self.list[self.at]
	if entry == nil then
		return false
	end
	local function tell(kind, more)
		more = more or {}
		more.kind, more.file, more.name = kind, entry.file, entry.name
		self.tellAll(more)
	end
	self.tell, self.spent, self.left, self.limit = tell, 0, 0, LIMIT
	tell("start")
	self.thread = coroutine.create(function()
		local class = entry.load()
		local case = setmetatable({ tell = tell }, class)
		self.limit = class.limit or LIMIT
		case:begin()
		self.spent = 0
		case[entry.name](case)
	end)
	return true
end

function Runner:stop()
	pad.held, pad.heading, pad.played, self.thread = 0, nil, nil, nil
end

function Runner:finish(problem)
	self:stop()
	self.tell(if problem then "fail" else "pass", { problem = problem, seconds = self.spent })
end

function Runner:advance(delta)
	if self.thread == nil then
		return self:next()
	end
	self.spent += delta
	self.left -= delta
	if self.spent > self.limit then
		self:finish("took longer than " .. self.limit .. " seconds")
	elseif self.left <= 0 then
		local fine, answer = coroutine.resume(self.thread, delta)
		if not fine then
			self:finish(tostring(answer))
		elseif coroutine.status(self.thread) == "dead" then
			self:finish(nil)
		else
			self.left = tonumber(answer) or 0
		end
	end
	return true
end

function Test.setup(mod, id)
	if isSetUp then
		return
	end
	isSetUp = true
	Events.on("scene_load", function()
		hasLoaded = true
	end)
	Mixin.register("JUTGamePad_update", "after", function(ctx)
		if pad.held ~= 0 then
			Mixin.write(ctx.self, HELD, "u32", pad.held)
			Mixin.write(ctx.self, PRESSED, "u32", bit32.band(pad.held, bit32.bnot(pad.before)))
			for button, trigger in pairs(TRIGGERS) do
				if bit32.band(pad.held, button) ~= 0 then
					Mixin.write(ctx.self, trigger, "u8", PULLED)
				end
			end
		end
		pad.before = pad.held
	end, 0, id)
	mod:after("daAlink_c_setStickData", function(ctx)
		if pad.played then
			playStep()
		end
		if pad.heading then
			local angle = pad.heading % FULL_TURN
			ctx.self.mStickValue, ctx.self.mMoveValue = pad.push, pad.push
			ctx.self.mMoveAngle = if angle >= FULL_TURN / 2 then angle - FULL_TURN else angle
		end
	end)
end

return Test
