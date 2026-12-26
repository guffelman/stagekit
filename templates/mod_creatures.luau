--!nocheck
local ActorClass = require("Courage.ActorClass")
local Creature = require("stagekit_creature")
local FrameTimer = require("Courage.FrameTimer")
local Json = require("Petrichor.Json")
local LifeBar = require("stagekit_life_bar")
local Model = require("Courage.Model")
local Player = require("Courage.Player")
local Storage = require("Petrichor.Storage")
local World = require("Courage.World")

local HEAP = 0x100000
local ROOM = 3

local stages = Json.decode(Storage.asset("creatures.json"))
local classes, loaded, spawned = {}, {}, {}
local arrived, waiting = nil, nil

local function classOf(creature)
	local about, scale = creature.about, creature.info.scale
	local wide, tall = about.radius * scale, about.height * scale
	local key = wide .. " " .. tall
	classes[key] = classes[key]
		or ActorClass.define({
			heap_size = HEAP,
			cull = { -wide * ROOM, -tall, -wide * ROOM, wide * ROOM, tall * 2, wide * ROOM },
			movement = { radius = wide, height = tall / 2 },
			collider = { radius = wide, height = tall, offset_y = 0 },
			on_heap = function(_, creature)
				return creature:build()
			end,
			on_create = function(actor, creature)
				creature:enter(actor)
			end,
			on_execute = function(_, creature)
				creature:advance()
			end,
			on_draw = function(_, creature)
				creature:show()
			end,
		})
	return classes[key]
end

local function isLoaded(list)
	local ready = true
	for _, info in ipairs(list) do
		loaded[info.archive] = Model.arc_request(info.archive)
		ready = ready and loaded[info.archive]
	end
	return ready
end

local function releaseOthers(list)
	local wanted = {}
	for _, info in ipairs(list) do
		wanted[info.archive] = true
	end
	for archive in pairs(loaded) do
		if not wanted[archive] then
			Model.arc_release(archive)
			loaded[archive] = nil
		end
	end
end

local function spawn(info)
	local creature = Creature.new(info)
	local x, y, z = table.unpack(info.position)
	local id, problem = ActorClass.spawn(classOf(creature), x, y, z, info.angle, -1, creature)
	table.insert(spawned, id or error(info.archive .. ": " .. problem, 0))
end

local function follow()
	local link = Player.actor()
	local arrival = link and ActorClass.id_of(link)
	if arrival == nil then
		return
	end
	if arrival ~= arrived then
		arrived, spawned = arrival, {}
		Creature.present = {}
		LifeBar.hide()
		waiting = stages[World.current_stage()] or {}
		releaseOthers(waiting)
	end
	if waiting and isLoaded(waiting) then
		local ready = waiting
		waiting = nil
		for _, info in ipairs(ready) do
			spawn(info)
		end
	end
end

local function stop(id)
	LifeBar.stop(id)
	for _, id in ipairs(spawned) do
		if ActorClass.find_any(id) then
			ActorClass.delete(id)
		end
	end
	releaseOthers({})
end

return {
	start = function(id)
		LifeBar.start(id)
		FrameTimer.every(1, follow)
	end,
	stop = stop,
}
