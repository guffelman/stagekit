local Timer = {}

Timer.events = { "rang" }
Timer.properties = {
	seconds = 5,
	startsAlone = false,
	repeats = false,
}

function Timer:create()
	if self.startsAlone then
		self:begin()
	end
end

function Timer:begin()
	self:cancel()
	self.task = self:start(function()
		repeat
			self:wait(self.seconds)
			self:emit("rang")
		until not self.repeats
	end)
end

function Timer:cancel()
	if self.task then
		self:stop(self.task)
		self.task = nil
	end
end

return Timer
