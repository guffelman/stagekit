local Memory = require("stagekit_memory")
local Motion = require("stagekit_motion")
local Sounds = require("stagekit_sounds")

local WARNING, FLICKER = 3, 0.25
local GO_OUT, TICK = 0x80019, 0x8A

local Embers = {}

Embers.events = { "allBurning", "wentOut" }
Embers.properties = {
	first = 1,
	count = 4,
	seconds = 15,
}

function Embers:create(_, view)
	self.room, self.spot = view.current.roomNo, Motion.spotOf(view)
	self.left = self.seconds
end

function Embers:burning()
	local count = 0
	for index = 0, self.count - 1 do
		if Memory.isSwitch(self.first + index, self.room) then
			count += 1
		end
	end
	return count
end

function Embers:putOut()
	for index = 0, self.count - 1 do
		Memory.setSwitch(self.first + index, self.room, false)
	end
	Sounds.play(GO_OUT, self.spot)
	self:emit("wentOut")
end

function Embers:tick()
	local before = self.left
	self.left -= Motion.STEP
	if self.left < WARNING and math.floor(before / FLICKER) ~= math.floor(self.left / FLICKER) then
		Sounds.play(TICK, self.spot)
	end
end

function Embers:execute()
	if self.isDone then
		return
	end
	local burning = self:burning()
	if burning == self.count then
		self.isDone = true
		self:emit("allBurning")
	elseif burning == 0 then
		self.left = self.seconds
	elseif self.left > 0 then
		self:tick()
	else
		self:putOut()
	end
end

return Embers
