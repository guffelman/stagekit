local ActorClass = require("Courage.ActorClass")
local Hooks = require("Courage.Hooks")
local Motion = require("stagekit_motion")

local PUSH = 2
local QUIET = 0.1

local members = {}

local Flock = {}

Flock.properties = {
	reach = 900,
	apart = 120,
	speed = 5,
}

function Flock:create(actor)
	self.id = ActorClass.id_of(actor)
	members[self.id] = true
end

function Flock:others(visit)
	for id in pairs(members) do
		local actor = ActorClass.find_any(id)
		if actor == nil then
			members[id] = nil
		elseif id ~= self.id then
			visit(Motion.spotOf(Hooks.actorView(actor)))
		end
	end
end

function Flock:way(spot)
	local together, apart, count = vector.zero, vector.zero, 0
	self:others(function(other)
		local toward = Motion.flat(other - spot)
		local far = vector.magnitude(toward)
		if far > 0.01 and far < self.reach then
			together += toward / self.reach
			count += 1
			apart -= toward / far * math.max(0, 1 - far / self.apart) * PUSH
		end
	end)
	return if count > 0 then together / count + apart else apart
end

function Flock:execute(_, view)
	local way = Motion.limit(self:way(Motion.spotOf(view)), 1)
	local size = vector.magnitude(way)
	if size > QUIET then
		Motion.walk(view, way / size, self.speed * size)
	end
end

return Flock
