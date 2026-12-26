local Motion = require("stagekit_motion")

local SCARY = { [Motion.PLAYER] = true, [Motion.ENEMY] = true }

local Flee = {}

Flee.properties = {
	reach = 350,
	speed = 12,
	calm = 0.92,
}

function Flee:create()
	self.fear = vector.zero
end

function Flee:execute(_, view)
	Motion.near(Motion.spotOf(view), self.reach, function(body, away, share)
		if SCARY[body.group] and vector.magnitude(body.speed) > 2 then
			self.fear += away * share
		end
	end)
	self.fear = Motion.limit(self.fear * self.calm, 1)
	local size = vector.magnitude(self.fear)
	if size > 0.05 then
		Motion.walk(view, self.fear / size, self.speed * size)
	end
end

return Flee
