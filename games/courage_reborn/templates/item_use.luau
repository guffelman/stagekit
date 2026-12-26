--!nocheck
local ActorClass = require("Courage.ActorClass")
local Actors = require("Courage.Actors")
local Hook = require("Augment.Hook")
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Player = require("Courage.Player")
local Sounds = require("stagekit_sounds")
local motions = require("@modules@.link_motions")

local SET_MOTION = "_ZN9daAlink_c13setUpperAnimeEtNS_13daAlink_UPPEREffsf"
local END_MOTION = "_ZN9daAlink_c15resetUpperAnimeENS_13daAlink_UPPEREf"
local EMPTY_HANDS = "_ZN9daAlink_c15deleteEquipItemEii"
local DRAW_SWORD = "_ZN9daAlink_c10swordEquipEi"
local CARRY = "_ZN9daAlink_c16setGrabItemActorEP10fopAc_ac_c"
local RAISE_ARMS = "_ZN9daAlink_c17setGrabUpperAnimeEf"
local START_RIDE = "_ZN9daAlink_c20procSpinnerReadyInitEv"
local HAND_MATRIX = "_ZN9daAlink_c17getLeftItemMatrixEv"
local ARMS, BLEND = 2, 3
local STEP, FRAMES = 1 / 30, 30
local SWORD, SPINNER = 0x103, 0x41
local POT, NO_ITEM, CARRY_HEIGHT = "carry00", 0xFF, 38
local SHOWN_ITEM, SHOWN_FLAGS = "DemoItm", 0x2B0000
local PERSON, FOE = 4, 2
local SWORD_HIT, CHEST = 2, 70
local DRAW_TIME, LONGEST_LOAD = 1, 5

local Use = { STEP = STEP }

local offsetIn = Memory.offsetIn
local MATRIX = offsetIn("J3DModel", "mBaseTransformMtx")
local UPPER, UNDER = offsetIn("daAlink_c", "mUpperFrameCtrl"), offsetIn("daAlink_c", "mUnderFrameCtrl")
local MOTION_END = UPPER + ARMS * (UPPER - UNDER) // 3 + offsetIn("J3DFrameCtrl", "mEnd")

local function link()
	return Hook.View("daAlink_c", Player.actor())
end

local function callLink(symbol, kinds, ...)
	return Mixin.call(symbol, { "ptr", table.unpack(kinds) }, { Player.actor(), ... })
end

local function spawn(name, params)
	local x, y, z = Player.get_position()
	return Actors.spawn(name, x, y, z, 0, -1, params) or error("the game cannot make " .. name, 0)
end

function Use.modelMatrix(struct, actor, name)
	return Mixin.read(actor, offsetIn(struct, name or "mpModel"), "ptr"), MATRIX
end

local function actorMatrix(struct, id)
	return function()
		local actor = ActorClass.find_any(id)
		if actor then
			return Use.modelMatrix(struct, actor)
		end
		return nil
	end
end

local function handMatrix()
	return callLink(HAND_MATRIX, {}), 0, true
end

local function swordMatrix()
	local model, offset = Use.modelMatrix("daAlink_c", Player.actor(), "mSwordModel")
	return model, offset, true
end

local function resizeSword(size)
	local sword = swordMatrix()
	Memory.writePoint(sword, offsetIn("J3DModel", "mBaseScale"), { size, size, size })
end

function Use:wait(seconds)
	coroutine.yield(seconds or 0)
end

function Use:show(place, hidden)
	self.place, self.hidden = place, hidden
	self.look = self.look or spawn(SHOWN_ITEM, SHOWN_FLAGS + self.item.number)
end

function Use:hold()
	self:show(handMatrix)
end

function Use:resize(size)
	self.size = size
end

function Use:begin(motion, speed)
	callLink(
		SET_MOTION,
		{ "u16", "i32", "f32", "f32", "i16", "f32" },
		motions[motion] or motion,
		ARMS,
		speed or 1,
		0,
		-1,
		BLEND
	)
	self.moves = true
	return Mixin.read(Player.actor(), MOTION_END, "i16") / (FRAMES * (speed or 1))
end

function Use:play(motion, speed)
	self:wait(self:begin(motion, speed))
end

function Use:keep(thing)
	table.insert(self.kept, thing)
	return thing
end

function Use:sound(number)
	Sounds.play(number, self:handSpot())
end

function Use:handSpot()
	local matrix = handMatrix()
	return vector.create(Mixin.read(matrix, 12, "f32"), Mixin.read(matrix, 28, "f32"), Mixin.read(matrix, 44, "f32"))
end

function Use:forward()
	local turn = Hook.View("fopAc_ac_c", Player.actor()).shape_angle.y / 32768 * math.pi
	return vector.create(math.sin(turn), 0, math.cos(turn))
end

function Use:chestOf(actor)
	local creature = ActorClass.state(actor)
	if creature and creature.chest then
		return creature:chest()
	end
	local spot = Hook.View("fopAc_ac_c", actor).current.pos
	return vector.create(spot.x, spot.y + CHEST, spot.z)
end

function Use:catchOf(actor)
	local creature = ActorClass.state(actor)
	return creature and creature.bladeSpot and creature:bladeSpot() or self:chestOf(actor)
end

function Use:nearest(reach, fits)
	local from = self:handSpot()
	local found, nearest = nil, reach
	self.eachActor(function(actor)
		local away = self:chestOf(actor) - from
		local far = vector.magnitude(away)
		if far < nearest and fits(actor, away / math.max(far, 1)) then
			found, nearest = actor, far
		end
	end)
	return found
end

local function isAhead(way, toward, width)
	local level = vector.create(toward.x, 0, toward.z)
	return vector.dot(way, vector.normalize(level)) > math.cos(width)
end

function Use:foeAhead(reach, width)
	local way = self:forward()
	return self:nearest(reach, function(actor, toward)
		local creature = ActorClass.state(actor)
		local isFoe = creature and creature.foe or Hook.View("fopAc_ac_c", actor).group == FOE
		return isFoe and isAhead(way, toward, width)
	end)
end

function Use:listenerAhead(method, reach, width)
	local way = self:forward()
	return self:nearest(reach, function(actor, toward)
		return self.hears(actor, method) and isAhead(way, toward, width)
	end)
end

function Use:strike(point, power)
	ActorClass.inject_hit(point.x, point.y, point.z, SWORD_HIT, power or 1)
end

function Use:waitForButton()
	self.pressed = false
	while not self.pressed do
		self:wait()
	end
end

function Use:waitUntilGone(id)
	while ActorClass.find_any(id) do
		self:wait()
	end
end

function Use:replaceSword()
	self:show(swordMatrix)
	self.noSword = true
	resizeSword(0)
	callLink(DRAW_SWORD, { "i32" }, 1)
	self:wait(DRAW_TIME)
end

function Use:waitForSheath()
	while link().mEquipItem == SWORD do
		self:wait()
	end
end

function Use:lift()
	local id = spawn(POT)
	local waited = 0
	local pot = nil
	repeat
		self:wait()
		waited += STEP
		local actor = ActorClass.find_any(id)
		pot = actor and Hook.View("daObjCarry_c", actor)
	until pot and pot.mpModel or waited > LONGEST_LOAD
	if not (pot and pot.mpModel) then
		error("the item could not be lifted", 0)
	end
	pot.mItemNo = NO_ITEM
	self:show(actorMatrix("daObjCarry_c", id), id)
	callLink(EMPTY_HANDS, { "i32", "i32" }, 1, 1)
	callLink(CARRY, { "ptr" }, ActorClass.find_any(id))
	link().field_0x33e4 = CARRY_HEIGHT
	callLink(RAISE_ARMS, { "f32" }, BLEND)
	return id
end

function Use:ride()
	link().mSelectItemId = self.button
	callLink(START_RIDE, {})
	local id = link().mRideAcKeep.mID
	self:show(actorMatrix("daSpinner_c", id), id)
	self.rides = SPINNER
	return id
end

function Use:carryLink(spot)
	local view = Hook.View("fopAc_ac_c", Player.actor())
	local at = { spot.x, spot.y, spot.z }
	Memory.copy(view.current.pos, at)
	Memory.copy(view.old.pos, at)
	view.speed.y, view.speedF = 0, 0
end

function Use:nearestFor(method, reach)
	return self:nearest(reach, function(actor)
		return Hook.View("fopAc_ac_c", actor).group == PERSON or self.hears(actor, method)
	end)
end

function Use:tell(actor, method)
	return self.tellActor(actor, method, self.item.key)
end

function Use:close()
	for _, thing in ipairs(self.kept) do
		thing:remove()
	end
	local look = self.look and ActorClass.find_any(self.look)
	if look then
		ActorClass.remove_actor(look)
	end
	if self.noSword then
		resizeSword(1)
	end
	if self.moves then
		callLink(END_MOTION, { "i32", "f32" }, ARMS, BLEND)
	end
end

return Use
