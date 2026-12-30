--!nocheck
local Creature = require("stagekit_creature")
local Fighter = require("creatures/shared/fighter")
local LifeBar = require("stagekit_life_bar")

local OPEN_DAMAGE = 2
local NO_GATE = 255
local PARRIED, STRUCK = 0.34, 0.06
local HOLDS, EASES = 2, 0.1
local BROKEN, STEPS = 3, 50
local BLAST, BLAST_AT, QUAKE = 1.2, 0.33, 2

local Boss = setmetatable({}, Fighter)
Boss.__index = Boss
Boss.lockRange = "far"

function Boss.new()
	return setmetatable({}, Boss)
end

function Boss:create(actor)
	self.strain, self.steadyFor, self.stage = 0, 0, 0
	Fighter.create(self, actor)
	if self:hasNextStage() then
		self:enterStage(1)
	end
	self:shutGate(false)
end

function Boss:enterStage(number)
	self.stage, self.life, self.strain = number, self.health, 0
	for key, value in pairs(self.stages[number]) do
		self[key] = value
	end
end

function Boss:hasNextStage()
	return self.stages ~= nil and self.stages[self.stage + 1] ~= nil
end

function Boss:lose(damage)
	if damage < self.life or not self:hasNextStage() then
		return Fighter.lose(self, damage)
	end
	self:enterStage(self.stage + 1)
	self:decide(self[self.opening])
	return true
end

function Boss:hasGate()
	return self.gate ~= nil and self.gate < NO_GATE
end

function Boss:shutGate(isShut)
	self.isShut = isShut
	if self:hasGate() then
		self.body:setSwitch(self.gate, isShut)
	end
end

function Boss:notices(link)
	return self.isShut or Fighter.notices(self, link)
end

function Boss:showLife()
	LifeBar.show(self.title, self.life / self.health, self.strain)
end

function Boss:addStrain(amount)
	self.strain, self.steadyFor = self.strain + amount, 0
	local breaks = self.strain >= 1
	if breaks then
		self.strain = 0
	end
	self:showLife()
	return breaks
end

function Boss:crumble()
	self:clash()
	self:kneel(BROKEN)
end

function Boss:recoil()
	if self:addStrain(PARRIED) then
		self:crumble()
	else
		Fighter.recoil(self)
	end
end

function Boss:ease()
	self.steadyFor += Creature.STEP
	if self.strain == 0 or self.steadyFor < HOLDS or self.open then
		return
	end
	local before = math.ceil(self.strain * STEPS)
	self.strain = math.max(0, self.strain - EASES * Creature.STEP)
	if math.ceil(self.strain * STEPS) ~= before then
		self:showLife()
	end
end

function Boss:execute()
	if self.body and self.life > 0 then
		if self.awake then
			self.body:lendBash(true)
		end
		self:ease()
	end
	Fighter.execute(self)
end

function Boss:greet()
	self:shutGate(self:hasGate())
	self:showLife()
	self:roar()
end

function Boss:roar()
	self.isRoaring = true
	self.body:play("roar")
	self:finish()
	self.isRoaring = false
end

function Boss:burst()
	self.isRoaring = true
	self.body:play("roar")
	self:playTill(BLAST_AT)
	self.body:pound(0, QUAKE)
	self.body:strike(self.reach * BLAST, math.pi, 1, true)
	self:finish()
	self.isRoaring = false
end

function Boss:kneel(seconds)
	self.open = true
	self.body:play("stagger", 1, 8)
	self:wait(seconds / self.pace)
	self.open = false
end

function Boss:decide(work)
	self.open = false
	Fighter.decide(self, work)
end

function Boss:isBusy()
	return self.isRoaring or self.open or Fighter.isBusy(self)
end

function Boss:suffer(hit)
	self.awake = true
	if self.isRoaring then
		self.body:mark(false)
	elseif self.open then
		self.body:mark(true)
		self:lose(hit.damage * OPEN_DAMAGE)
	else
		local before = self.life
		self:endure(hit)
		if self.life > 0 and self.life < before and not self.isRoaring and self:addStrain(STRUCK) then
			self:decide(self.crumble)
		end
	end
	if self.life > 0 then
		self:showLife()
	end
end

function Boss:endure(hit)
	Fighter.suffer(self, hit)
end

function Boss:giveUp()
	self.body:lendBash(false)
	LifeBar.hide()
end

function Boss:die()
	self.body:lendBash(false)
	LifeBar.hide()
	self:shutGate(false)
	Fighter.die(self)
end

return Boss
