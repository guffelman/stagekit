local Motion = require("stagekit_motion")

local Push = {}

Push.properties = {
	reach = 90,
	weight = 3,
	friction = 0.85,
}

function Push:create()
	self.move = vector.zero
end

function Push:execute(_, view)
	Motion.near(Motion.spotOf(view), self.reach, function(body, away)
		local force = vector.dot(Motion.flat(body.speed), away)
		if force > 0 then
			self.move += away * force / self.weight
		end
	end)
	self.move *= self.friction
	if vector.magnitude(self.move) > 0.05 and not Motion.slide(view, self.move) then
		self.move = vector.zero
	end
end

return Push
