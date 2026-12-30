--!nocheck
local ActorClass = require("Courage.ActorClass")
local Clock = require("stagekit_clock")
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Player = require("Courage.Player")

local UPDATE_SKY, SET_HIT = "dScnKy_env_light_c_exeKankyo", "_ZN4cCcS3SetEP8cCcD_Obj"
local OWNER = "stagekit_fires"
local TORCHLIGHT, FIRE = 0x200, 1
local SLOTS, POINTER, WARM = 100, 8, 1.4
local LINK_SIZE = 0x4000

local LIGHTS = Memory.offsetIn("dScnKy_env_light_c", "pointlight")
local COLOR, POWER = Memory.offsetIn("LIGHT_INFLUENCE", "mColor"), Memory.offsetIn("LIGHT_INFLUENCE", "mPow")
local HITS, OWNER_OF = Memory.offsetIn("cCcD_Obj", "mStts"), Memory.offsetIn("cCcD_Stts", "mp_actor")
local EYE = Memory.offsetIn("fopAc_ac_c", "eyePos")
local LASTING = 3
local KIND = Memory.offsetIn("cCcD_ObjHitInf", "mObjAt") + Memory.offsetIn("cCcD_ObjAt", "mType")
local MATERIAL = Memory.offsetIn("dCcD_GObjInf", "mGObjAt") + Memory.offsetIn("dCcD_GObjAt", "mMtrl")

local Fires = {}
local sources, heated, burning = {}, {}, {}
local sky, isWatching, clock = nil, false, 0

Mixin.register(UPDATE_SKY, "before", function(ctx)
	sky = ctx.self
	clock += Clock.step
end, 0, OWNER)

local function isWarm(light)
	local red, blue = Mixin.read(light, COLOR, "i16"), Mixin.read(light, COLOR + 4, "i16")
	return red > blue * WARM and Mixin.read(light, POWER, "f32") > 0
end

local function eachLight(visit)
	local link = Memory.addressOf(Player.actor())
	for slot = 0, if sky then SLOTS - 1 else -1 do
		local light = Memory.follow(sky, LIGHTS + slot * POINTER)
		if light then
			local isLinks = math.abs(Memory.addressOf(light) - link) < LINK_SIZE
			if not isLinks and isWarm(light) then
				visit(vector.create(Mixin.read(light, 0, "f32"), Mixin.read(light, 4, "f32"), Mixin.read(light, 8, "f32")))
			end
		end
	end
end

local function eachBurning(visit)
	for key, fire in pairs(burning) do
		if clock - fire.at > LASTING then
			burning[key] = nil
		else
			visit(fire.spot)
		end
	end
end

function Fires.addSource(each)
	table.insert(sources, each)
end

function Fires.nearest(at, reach, fits)
	local found, least = nil, reach
	local function visit(spot)
		local far = vector.magnitude(spot - at)
		if far < least and (fits == nil or fits(spot)) then
			found, least = spot, far
		end
	end
	eachLight(visit)
	eachBurning(visit)
	for _, each in ipairs(sources) do
		each(visit)
	end
	return found
end

local function remember(actor)
	local spot = vector.create(Mixin.read(actor, EYE, "f32"), Mixin.read(actor, EYE + 4, "f32"), Mixin.read(actor, EYE + 8, "f32"))
	burning[Memory.addressOf(actor)] = { spot = spot, at = clock }
end

local function heat(hit)
	local isTorch = Mixin.read(hit, KIND, "u32") == TORCHLIGHT
	local isHot = Mixin.read(hit, MATERIAL, "u8") == FIRE
	if not isTorch and not isHot then
		return
	end
	local hits = Memory.follow(hit, HITS)
	local actor = hits and Memory.follow(hits, OWNER_OF)
	if actor == nil or actor == Player.actor() then
		return
	end
	local isOurs, key = ActorClass.state(actor) ~= nil, Memory.addressOf(hit)
	if not isOurs then
		if isHot then
			remember(actor)
		end
	elseif isTorch and not isHot then
		heated[key] = true
		Mixin.write(hit, MATERIAL, "u8", FIRE)
	elseif heated[key] and not isTorch then
		heated[key] = nil
		Mixin.write(hit, MATERIAL, "u8", 0)
	end
end

function Fires.watch()
	if not isWatching then
		isWatching = true
		Mixin.register(SET_HIT, "before", function()
			heat(Mixin.arg(0, "ptr"))
		end, 0, OWNER)
	end
end

function Fires.light(point)
	Fires.watch()
	ActorClass.inject_hit(point.x, point.y, point.z, TORCHLIGHT, 1)
end

return Fires
