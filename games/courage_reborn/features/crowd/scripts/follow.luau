local Motion = require("stagekit_motion")
local Player = require("Courage.Player")

local Follow = {}

Follow.links = { "leader" }
Follow.properties = {
	distance = 200,
	reach = 1500,
	speed = 8,
}

function Follow:goal()
	if self.leader then
		local leader = self.leader:view()
		return leader and Motion.spotOf(leader)
	end
	local x, y, z = Player.get_position()
	return x and vector.create(x, y, z)
end

function Follow:execute(_, view)
	local goal = self:goal()
	if goal == nil then
		return
	end
	local way = Motion.flat(goal - Motion.spotOf(view))
	local far = vector.magnitude(way)
	if far > self.distance and far < self.reach then
		Motion.walk(view, way / far, math.min(self.speed, (far - self.distance) * 0.1))
	end
end

return Follow
