--!nocheck
local ActorClass = require("Courage.ActorClass")
local ActorList = require("stagekit_actor_list")
local Hook = require("Augment.Hook")
local Json = require("Petrichor.Json")
local Memory = require("stagekit_memory")
local Particles = require("stagekit_particles")
local Storage = require("Petrichor.Storage")

local EFFECT_ACTOR = "SmkEmt"
local ALWAYS, USUAL_SIZE, SIZE_STEPS = 255, 255, 10

local effects, playing = {}, {}
for number, parts in pairs(Json.decode(Storage.asset("effects.json"))) do
	effects[tonumber(number)] = parts
end

local function partsOf(actor)
	return effects[bit32.band(actor.parameters, 0xFFFF)]
end

local function isOn(actor)
	local switch = bit32.extract(actor.parameters, 16, 8)
	return switch == ALWAYS or Memory.isSwitch(switch, actor.current.roomNo)
end

local function sizeOf(actor)
	local size = bit32.extract(actor.parameters, 24, 8)
	return if size == USUAL_SIZE then 1 else size / SIZE_STEPS
end

local function play(actor, emitters)
	local place, angle = actor.current.pos, actor.current.angle
	Particles.play(partsOf(actor), emitters, { place.x, place.y, place.z }, { angle.x, angle.y, angle.z }, sizeOf(actor))
end

local function playAll()
	for id, emitters in pairs(playing) do
		local found = ActorClass.find_any(id)
		local actor = found and Hook.View("fopAc_ac_c", found)
		if actor == nil then
			playing[id] = nil
		elseif isOn(actor) then
			play(actor, emitters)
		end
	end
end

local function watch(actor)
	if partsOf(actor) then
		playing[actor.id] = {}
	end
end

return {
	start = function(mod)
		mod:before("daTagSmkEmt_c_createSmkEmt", function(ctx)
			watch(ctx.self)
			ctx.cancelled = playing[ctx.self.id] ~= nil
		end)
		mod:before("dPa_control_c_calc3D", playAll)
		ActorList.each(function(actor)
			if ActorList.nameOf(actor) == EFFECT_ACTOR then
				watch(Hook.View("fopAc_ac_c", actor))
			end
		end)
	end,
}
