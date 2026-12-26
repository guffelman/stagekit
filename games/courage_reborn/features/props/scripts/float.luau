local Motion = require("stagekit_motion")

local Float = {}

local ABOVE = vector.create(0, 200, 0)

Float.properties = {
	depth = 10,
	waves = 6,
	tilt = 5,
	reach = 110,
	drift = 1,
}

function Float:create(_, view)
	local at = view.current.pos
	self.height, self.rise = at.y, 0
	self.slide, self.lean = vector.zero, vector.zero
end

function Float:execute(actor, view)
	local at = view.current.pos
	local spot = Motion.spotOf(view)
	local water = Motion.water(spot + ABOVE)
	if water == nil then
		return
	end
	local phase = Motion.time() * 1.4 + at.x * 0.01
	Motion.near(spot, self.reach, function(body, away, share)
		self.slide += away * share * 1.5
		self.rise -= vector.magnitude(body.speed) * share
	end)
	self.slide *= 0.96
	self.height, self.rise = Motion.spring(self.height, self.rise, water - self.depth + math.sin(phase) * self.waves, 30, 3)
	self.lean = vector.create(math.sin(phase * 0.8), 0, math.cos(phase)) * math.rad(self.tilt)
	at.x += self.slide.x * self.drift
	at.y = self.height
	at.z += self.slide.z * self.drift
	Motion.lean(actor, self.lean)
end

return Float
