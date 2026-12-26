--!nocheck
local ActorClass = require("Courage.ActorClass")
local Flames = require("creatures/shared/flames")
local Motion = require("stagekit_motion")
local Shake = require("stagekit_shake")

local MOST = 14
local UP, CHEST, LOOK = vector.create(0, 1, 0), vector.create(0, 85, 0), vector.create(0, 150, 0)
local BOLT = { speed = 30, wide = 62, steers = 0.05, chases = 14, lasts = 55, size = 0.9, light = 350 }
local CRESCENT = { speed = 27, half = 105, deep = 48, tall = 90, lasts = 42, size = 0.95, light = 420 }
local PILLAR = { warns = 22, bursts = 14, harms = 8, wide = 88, tall = 260, size = 0.3, light = 600 }
local HEIGHTS = { vector.zero, vector.create(0, 85, 0), vector.create(0, 170, 0) }

local Fire = {}
Fire.__index = Fire

function Fire.new(body, color, name)
	return setmetatable({ body = body, color = color, name = name, live = {}, slot = 0 }, Fire)
end

function Fire:flames(count, size, light)
	local spots = table.create(count)
	for index = 1, count do
		spots[index] = { size = size }
	end
	self.slot = self.slot % MOST + 1
	local flames = Flames.new(spots, self.color, light, self.name .. self.slot)
	flames.share = 1
	return flames
end

function Fire:add(thing)
	if #self.live >= MOST then
		table.remove(self.live, 1).flames:stop()
	end
	thing.age = 0
	table.insert(self.live, thing)
end

function Fire:burns(from, damage, heavy)
	if not self.body:canHurt() then
		return false
	elseif not heavy and ActorClass.link_blocking(from.x, from.z) then
		return true
	end
	ActorClass.link_react(from.x, from.z, heavy, damage)
	return true
end

function Fire:burst(at)
	self.body:sparks(at, 1.2)
	self.body:dust(at, 0.8)
end

function Fire:meeting(from, speed)
	local goal = self.body:link() or self.body.home
	for _ = 1, 3 do
		goal = self.body:linkSoon(vector.magnitude(goal - from) / speed) or goal
	end
	return goal
end

local function flyBolt(self, bolt)
	local link, before = self.body:link(), bolt.at
	if link and bolt.age < BOLT.chases then
		local wanted = vector.normalize(link + CHEST - bolt.at)
		bolt.way = vector.normalize(bolt.way + (wanted - bolt.way) * BOLT.steers)
	end
	bolt.at += bolt.way * BOLT.speed
	bolt.flames:burn({ bolt.at })
	local hits = link ~= nil and vector.magnitude(link + CHEST - bolt.at) < BOLT.wide and self:burns(before, bolt.damage, false)
	if hits or not Motion.isClear(before, bolt.at, self.body.actor) then
		self:burst(before)
		return true
	end
	return bolt.age > BOLT.lasts
end

local function runCrescent(self, wave)
	local before = wave.at
	wave.at += wave.way * CRESCENT.speed
	local floor = Motion.ground(wave.at + LOOK)
	if floor == nil or not Motion.isClear(before + CHEST, wave.at + CHEST, self.body.actor) then
		self:burst(before)
		return true
	end
	wave.at = vector.create(wave.at.x, floor, wave.at.z)
	wave.flames:burn({ wave.at, wave.at + wave.side, wave.at - wave.side })
	local link = self.body:link()
	if link and not wave.isSpent then
		local away = link - wave.at
		local isIn = math.abs(vector.dot(away, wave.way)) < CRESCENT.deep and math.abs(vector.dot(away, wave.side)) < CRESCENT.half * CRESCENT.half
		wave.isSpent = isIn and math.abs(away.y) < CRESCENT.tall and self:burns(before, wave.damage, true)
	end
	return wave.age > CRESCENT.lasts
end

local function raisePillar(self, pillar)
	local since = pillar.age - pillar.warns
	if since < 0 then
		pillar.flames:burn({ pillar.at })
		return false
	elseif since == 0 then
		pillar.flames:stop()
		pillar.flames = self:flames(#HEIGHTS, 1.5, PILLAR.light)
		pillar.places = {}
		for index, high in ipairs(HEIGHTS) do
			pillar.places[index] = pillar.at + high
		end
		self:burst(pillar.at)
		self.body:sound("ignite")
		local link = self.body:link()
		Shake.start(0.8, link and vector.magnitude(link - pillar.at) or 0)
	end
	pillar.flames:burn(pillar.places)
	local link = self.body:link()
	if link and since < PILLAR.harms and not pillar.isSpent then
		local away = link - pillar.at
		local isIn = vector.magnitude(Motion.flat(away)) < PILLAR.wide and away.y > -20 and away.y < PILLAR.tall
		pillar.isSpent = isIn and self:burns(pillar.at, pillar.damage, true)
	end
	return since > PILLAR.bursts
end

function Fire:bolt(from, damage)
	local goal = self:meeting(from, BOLT.speed)
	self:add({ step = flyBolt, at = from, way = vector.normalize(goal + CHEST - from), damage = damage, flames = self:flames(1, BOLT.size, BOLT.light) })
end

function Fire:crescent(from, damage)
	local way = vector.normalize(Motion.flat(self:meeting(from, CRESCENT.speed) - from))
	local side = vector.cross(UP, way) * CRESCENT.half
	self:add({ step = runCrescent, at = from, way = way, side = side, damage = damage, flames = self:flames(3, CRESCENT.size, CRESCENT.light) })
end

function Fire:pillar(at, damage, late)
	local floor = Motion.ground(at + LOOK)
	if floor then
		local warns = PILLAR.warns + (late or 0)
		self:add({ step = raisePillar, at = vector.create(at.x, floor, at.z), warns = warns, damage = damage, flames = self:flames(1, PILLAR.size, 0) })
	end
end

function Fire:advance()
	for index = #self.live, 1, -1 do
		local thing = self.live[index]
		thing.age += 1
		if thing.step(self, thing) then
			thing.flames:stop()
			table.remove(self.live, index)
		end
	end
end

function Fire:clear()
	for _, thing in ipairs(self.live) do
		thing.flames:stop()
	end
	self.live = {}
end

return Fire
