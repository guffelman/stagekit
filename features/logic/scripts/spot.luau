local Motion = require("stagekit_motion")
local Player = require("Courage.Player")

local Spot = {}

Spot.events = { "arrived", "left" }
Spot.properties = {
	reach = 150,
	height = 200,
	onlyOnce = false,
}

function Spot:isInside(view)
	local x, y, z = Player.get_position()
	if not x then
		return false
	end
	local away = vector.create(x, y, z) - Motion.spotOf(view)
	return vector.magnitude(Motion.flat(away)) < self.reach and math.abs(away.y) < self.height
end

function Spot:execute(_, view)
	local isInside = self:isInside(view)
	if isInside == self.wasInside or self.isDone then
		return
	end
	if isInside or self.wasInside then
		self:emit(if isInside then "arrived" else "left")
	end
	self.isDone = self.onlyOnce and self.wasInside == true
	self.wasInside = isInside
end

function Spot:reset()
	self.isDone, self.wasInside = false, nil
end

return Spot
