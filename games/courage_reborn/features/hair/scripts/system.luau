local SoftBones = require("hair/shared/soft_bones")

local System = {}

System.properties = {
	hair = true,
	clothes = true,
	tails = true,
	wind = 1,
}

function System:begin(owner)
	self.bones = SoftBones.start(self, owner)
end

function System:enter()
	self.bones:forget()
end

return System
