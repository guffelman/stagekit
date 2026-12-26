local Motion = require("stagekit_motion")

local Look = {}

Look.properties = {
	reach = 500,
	speed = 0.12,
}

function Look:execute(_, view)
	local nearest, closest = nil, 0
	Motion.near(Motion.spotOf(view), self.reach, function(_, away, share)
		if share > closest then
			nearest, closest = away, share
		end
	end)
	if nearest then
		Motion.face(view, -nearest, self.speed)
	end
end

return Look
