local Motion = require("stagekit_motion")

local Sway = {}

Sway.properties = {
	wind = 6,
	touch = 14,
	reach = 90,
	springiness = 40,
	settling = 2.5,
	hangsFrom = 0,
}

function Sway:create()
	self.lean, self.speed = vector.zero, vector.zero
end

function Sway:execute(actor, view)
	local spot = Motion.spotOf(view)
	local gust = 0.6 + 0.4 * math.sin(Motion.time() * 1.7 + spot.x * 0.01 + spot.z * 0.013)
	local target = Motion.wind() * math.rad(self.wind) * gust
	Motion.near(spot, self.reach, function(_, away, share)
		target += away * math.rad(self.touch) * share
	end)
	self.lean, self.speed = Motion.spring(self.lean, self.speed, target, self.springiness, self.settling)
	Motion.lean(actor, self.lean, 1, self.hangsFrom)
end

return Sway
