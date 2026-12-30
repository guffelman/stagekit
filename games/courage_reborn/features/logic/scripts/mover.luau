local Motion = require("stagekit_motion")

local Mover = {}

Mover.everyStep = true
Mover.events = { "arrived", "returned" }
Mover.properties = {
	right = 0,
	up = 300,
	forward = 0,
	seconds = 3,
	pause = 1,
	startsAlone = true,
	repeats = true,
}

function Mover:create(_, view)
	local turn = view.home.angle.y / 32768 * math.pi
	local ahead, side = vector.create(math.sin(turn), 0, math.cos(turn)), vector.create(math.cos(turn), 0, -math.sin(turn))
	self.home = view.home.pos
	self.way = side * self.right + ahead * self.forward + vector.create(0, self.up, 0)
	self.share, self.target = 0, 0
	if self.startsAlone then
		self:go()
	end
end

function Mover:go()
	self.target = 1
end

function Mover:back()
	self.target = 0
end

function Mover:flip()
	self.target = 1 - self.target
end

function Mover:arrive()
	self:emit(if self.target == 1 then "arrived" else "returned")
	if self.repeats then
		self:after(self.pause, function()
			self:flip()
		end)
	end
end

function Mover:execute(_, view)
	if self.share ~= self.target then
		local step = Motion.STEP / math.max(self.seconds, Motion.STEP)
		self.share = if self.share < self.target then math.min(self.share + step, 1) else math.max(self.share - step, 0)
		if self.share == self.target then
			self:arrive()
		end
	end
	local smooth = self.share * self.share * (3 - 2 * self.share)
	local at = vector.create(self.home.x, self.home.y, self.home.z) + self.way * smooth
	local now = view.current.pos
	now.x, now.y, now.z = at.x, at.y, at.z
end

return Mover
