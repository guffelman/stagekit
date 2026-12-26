local Memory = require("stagekit_memory")

local Switch = {}

Switch.events = { "turnedOn", "turnedOff" }
Switch.properties = {
	switch = 1,
}

function Switch:create(_, view)
	self.room = view.current.roomNo
	self.isOn = Memory.isSwitch(self.switch, self.room)
end

function Switch:execute()
	local isOn = Memory.isSwitch(self.switch, self.room)
	if isOn ~= self.isOn then
		self.isOn = isOn
		self:emit(if isOn then "turnedOn" else "turnedOff")
	end
end

function Switch:turnOn()
	Memory.setSwitch(self.switch, self.room, true)
end

function Switch:turnOff()
	Memory.setSwitch(self.switch, self.room, false)
end

function Switch:flip()
	Memory.setSwitch(self.switch, self.room, not self.isOn)
end

return Switch
