local Motion = require("stagekit_motion")

local Wobble = {}

Wobble.properties = {
	reach = 80,
	strength = 1,
	springiness = 260,
	settling = 5,
}

function Wobble:create()
	self.lean, self.leanSpeed = vector.zero, vector.zero
	self.stretch, self.stretchSpeed = 1, 0
	self.touched = {}
end

function Wobble:execute(actor, view)
	local near = {}
	Motion.near(Motion.spotOf(view), self.reach, function(body, away)
		near[body.id] = true
		if not self.touched[body.id] then
			self.leanSpeed += away * 4 * self.strength
			self.stretchSpeed -= 3 * self.strength
		end
	end)
	self.touched = near
	self.lean, self.leanSpeed = Motion.spring(self.lean, self.leanSpeed, vector.zero, self.springiness, self.settling)
	self.stretch, self.stretchSpeed = Motion.spring(self.stretch, self.stretchSpeed, 1, self.springiness, self.settling)
	self.stretch = math.clamp(self.stretch, 0.6, 1.5)
	Motion.lean(actor, self.lean, self.stretch)
end

return Wobble
