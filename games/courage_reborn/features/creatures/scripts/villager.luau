local Creature = require("stagekit_creature")

local ARRIVED = 30
local BEYOND = 0.6

local Villager = {}

Villager.events = { "spokenTo" }
Villager.properties = {
	message = 0,
	wander = 250,
	speed = 2.4,
	pause = 4,
	notices = 350,
}

function Villager:create(actor)
	self.body = Creature.of(actor)
	if self.message > 0 then
		self.body:talk(self.message)
	end
	self:start(function()
		while true do
			self:live()
			self:wait(0)
		end
	end)
end

function Villager:nextSpot()
	local turn, far = math.random() * math.pi * 2, math.sqrt(math.random()) * self.wander
	return self.body.home + vector.create(math.sin(turn), 0, math.cos(turn)) * far
end

function Villager:live()
	if self.body:isTalking() then
		self:chat()
	elseif self:seesLink() then
		self:greet()
	elseif self.goal then
		self:stroll()
	else
		self.body:play("idle")
		self.rest = (self.rest or self.pause * math.random()) - Creature.STEP
		if self.rest <= 0 and self.wander > 0 then
			self.goal, self.rest = self:nextSpot(), nil
		end
	end
end

function Villager:seesLink()
	local link = self.body:link()
	return link ~= nil and self.body:sees(link, self.notices, math.pi / 2)
end

function Villager:watchLink(pace)
	local link = self.body:link()
	if link then
		self.body:face((self.body:wayTo(link)), pace)
	end
end

function Villager:greet()
	self:watchLink(0.1)
	self.body:play("idle")
end

function Villager:chat()
	self:emit("spokenTo")
	while self.body:isTalking() do
		self:watchLink(0.15)
		self.body:play("talk")
		self:wait(0)
	end
	self.body:play("nod")
end

function Villager:stroll()
	local way, far = self.body:wayTo(self.goal)
	if far < ARRIVED or (self.body.ground and self.body.ground.wall) then
		self.goal = nil
		return
	end
	self.body:face(way, 0.08)
	if vector.dot(self.body:forward(), way) > BEYOND then
		self.body:move(self.body:forward(), self.speed)
	end
	self.body:play("walk")
end

return Villager
