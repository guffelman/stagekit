--!nocheck
local ActorClass = require("Courage.ActorClass")
local Json = require("Petrichor.Json")
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Model = require("Courage.Model")
local Player = require("Courage.Player")
local Pose = require("stagekit_creature_pose")
local Storage = require("Petrichor.Storage")

local HEAP, OUT_OF_THE_WAY = 0x80000, -20000
local CULL = Memory.offsetIn("fopAc_ac_c", "cullMtx")

local Rig = {}
Rig.__index = Rig
local classes, files = {}, {}

local function classOf(reach)
	classes[reach] = classes[reach]
		or ActorClass.define({
			heap_size = HEAP,
			cull = { -reach, -reach, -reach, reach, reach, reach },
			collider = { radius = 1, height = 1, offset_y = OUT_OF_THE_WAY },
			on_heap = function(_, rig)
				rig.model = Model.from_res(rig.file.archive, "model.bmd")
				return rig.model ~= nil
			end,
			on_create = function(actor, rig)
				Mixin.write(actor, CULL, "ptr", Model.base_mtx(rig.model))
				Mixin.call(Pose.CALCULATE, { "ptr" }, { rig.model })
				rig.owner:settle(rig)
				rig.isSettled = true
			end,
			on_execute = function(actor, rig)
				rig.owner:move(actor)
			end,
			on_draw = function(actor, rig)
				rig.owner:show(actor)
			end,
		})
	return classes[reach]
end

local function isUsed(file)
	for id in pairs(file.actors) do
		if ActorClass.find_any(id) then
			return true
		end
		file.actors[id] = nil
	end
	return false
end

local function release(file)
	Model.arc_release(file.archive)
	Pose.forget(file.archive)
end

local function fileOf(name)
	local known = files[name]
	if known and isUsed(known) then
		return known
	end
	local now = Json.decode(Storage.asset("rigs.json"))[name] or error("no plugin has the rig " .. name, 0)
	if known and known.version == now.version then
		return known
	end
	if known then
		release(known)
	end
	files[name] = { archive = now.archive, version = now.version, actors = {} }
	return files[name]
end

function Rig.new(name, owner, reach)
	return setmetatable({ name = name, owner = owner, reach = reach }, Rig)
end

function Rig:isReady()
	if self.id and not ActorClass.find_any(self.id) then
		self.id, self.isSettled = nil, false
	end
	if self.id == nil then
		self.file = fileOf(self.name)
		self:spawn()
	end
	return self.isSettled == true
end

function Rig:spawn()
	if Model.arc_request(self.file.archive) then
		self.about = Pose.read(self.file.archive)
		local x, y, z = Player.get_position()
		local id, problem = ActorClass.spawn(classOf(self.reach), x, y, z, 0, -1, self)
		self.id = id or error(self.name .. ": " .. problem, 0)
		self.file.actors[self.id] = true
	end
end

function Rig:remove()
	if self.id then
		self.file.actors[self.id] = nil
		if ActorClass.find_any(self.id) then
			ActorClass.delete(self.id)
		end
	end
	if self.file and self.file == files[self.name] and not isUsed(self.file) then
		release(self.file)
		files[self.name] = nil
	end
	self.id, self.isSettled = nil, false
end

function Rig.stop()
	for _, file in pairs(files) do
		release(file)
	end
	classes, files = {}, {}
end

return Rig
