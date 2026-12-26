local Counter = {}

Counter.events = { "reached", "failed" }
Counter.properties = {
	needed = 3,
	withinSeconds = 0,
}

function Counter:create()
	self.count = 0
end

function Counter:add()
	self.count += 1
	if self.count == 1 and self.withinSeconds > 0 then
		self.limit = self:after(self.withinSeconds, function()
			self:reset()
			self:emit("failed")
		end)
	end
	if self.count == self.needed then
		self:endLimit()
		self:emit("reached")
	end
end

function Counter:endLimit()
	if self.limit then
		self:stop(self.limit)
		self.limit = nil
	end
end

function Counter:reset()
	self.count = 0
	self:endLimit()
end

return Counter
