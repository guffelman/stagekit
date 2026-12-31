--!nocheck
local ActorClass = require("Courage.ActorClass")
local Clock = require("stagekit_clock")
local Flames = require("creatures/shared/flames")
local Motion = require("stagekit_motion")

local BOLT = { speed = 24, width = 60, height = 60, life = 60, heavy = false }
local WAVE = { speed = 18, width = 180, height = 60, life = 50, heavy = false }
local PILLAR = { width = 120, height = 200, life = 20, warning = 30, heavy = true }
local LEAST = { speed = 1, width = 1, height = 1, life = 1, warning = 0 }
local WHOLE = { life = true, warning = true }

local MOST, LIGHT = 16, 400
local FLAME, WARNING_SIZE = 70, 0.4
local LINK_WIDE, LINK_TALL = 30, 150
local UP, CHEST, LOOK = vector.create(0, 1, 0), vector.create(0, 85, 0), vector.create(0, 150, 0)

local Fire = {}
Fire.__index = Fire

local burning = {}

Clock.onStep(function()
	for fire in pairs(burning) do
		if #fire.live == 0 or not ActorClass.find_any(fire.id) then
			fire:clear()
			burning[fire] = nil
		end
	end
end)

local function isFit(name, value)
	if LEAST[name] == nil then
		return type(value) == "boolean"
	end
	return type(value) == "number" and value >= LEAST[name] and value < math.huge and (value % 1 == 0 or not WHOLE[name])
end

local function optionsOf(usual, options)
	local made = table.clone(usual)
	for name, value in options or {} do
		if usual[name] == nil then
			error(`fire has no option {name} here`, 3)
		elseif not isFit(name, value) then
			error(`fire cannot use {name} = {value}`, 3)
		end
		made[name] = value
	end
	return made
end

local function directed(way, otherwise)
	return if vector.magnitude(way) > 0.01 then vector.normalize(way) else otherwise
end

local function middle()
	return { vector.zero }
end

local function across(thing)
	local count = math.max(1, math.round(thing.width / FLAME))
	local spots = table.create(count)
	for index = 1, count do
		spots[index] = thing.side * ((index - 0.5) / count - 0.5) * thing.width
	end
	return spots
end

local function upwards(thing)
	local count = math.max(1, math.round(thing.height / FLAME))
	local spots = table.create(count)
	for index = 1, count do
		spots[index] = UP * (index - 1) / count * thing.height
	end
	return spots
end

function Fire.new(body, color, name)
	return setmetatable({ body = body, id = ActorClass.id_of(body.actor), color = color, name = name, live = {}, slot = 0 }, Fire)
end

function Fire:light(thing, spots, size, light)
	local sizes = table.create(#spots, { size = size })
	self.slot = self.slot % (MOST * 2) + 1
	thing.spots = spots
	thing.flames = Flames.new(sizes, self.color, light, self.name .. self.slot)
	thing.flames.share = 1
end

function Fire:add(thing, step, at, way, damage, shape, size, light)
	thing.step, thing.at, thing.way, thing.damage, thing.age = step, at, way, damage, 0
	thing.side = directed(vector.cross(UP, way), vector.cross(UP, self.body:forward()))
	thing.up = vector.cross(way, thing.side)
	self:light(thing, shape(thing), size, light)
	if #self.live >= MOST then
		table.remove(self.live, 1).flames:stop()
	end
	table.insert(self.live, thing)
	burning[self] = true
end

function Fire:toLink(from, speed)
	local goal = self.body:link() or self.body.home
	return (self.body:linkSoon(vector.magnitude(goal - from) / speed) or goal) - from
end

function Fire:burn(thing)
	local places = table.create(#thing.spots)
	for index, spot in ipairs(thing.spots) do
		places[index] = thing.at + spot
	end
	thing.flames:burn(places)
end

local function meets(thing, away, low, deep)
	local wide, bottom, top = thing.width / 2, 0, LINK_TALL
	local sides = {
		{ thing.side, -wide, wide },
		{ thing.way, -deep - (thing.speed or 0), deep },
		{ thing.up, low, low + thing.height },
	}
	for _, side in ipairs(sides) do
		local axis = side[1]
		local start, around = vector.dot(away, axis), LINK_WIDE * vector.magnitude(Motion.flat(axis))
		local least, most = side[2] - around - start, side[3] + around - start
		if axis.y ~= 0 then
			local one, other = least / axis.y, most / axis.y
			bottom, top = math.max(bottom, math.min(one, other)), math.min(top, math.max(one, other))
		elseif least >= 0 or most <= 0 then
			return false
		end
	end
	return bottom < top
end

function Fire:hits(thing, before, low, deep)
	local link = self.body:link()
	if thing.isSpent or link == nil then
		return false
	end
	if not meets(thing, link - thing.at, low, deep) or not self.body:canHurt() or not Motion.isClear(before, link + CHEST, self.body.actor) then
		return false
	end
	thing.isSpent = true
	if thing.heavy or not ActorClass.link_blocking(before.x, before.z) then
		ActorClass.link_react(before.x, before.z, thing.heavy, thing.damage)
	end
	return true
end

function Fire:burst(at)
	self.body:sparks(at, 1)
	self.body:dust(at, 1)
end

local function flyBolt(self, bolt)
	local before = bolt.at
	bolt.at += bolt.way * bolt.speed
	self:burn(bolt)
	if self:hits(bolt, before, -bolt.height / 2, bolt.width / 2) or not Motion.isClear(before, bolt.at, self.body.actor) then
		self:burst(before)
		return true
	end
	return bolt.age >= bolt.life
end

local function runWave(self, wave)
	local before = wave.at
	local at = before + wave.way * wave.speed
	local floor = Motion.ground(at + LOOK)
	if floor == nil or not Motion.isClear(before + CHEST, at + CHEST, self.body.actor) then
		self:burst(before)
		return true
	end
	wave.at = vector.create(at.x, floor, at.z)
	self:burn(wave)
	self:hits(wave, before + CHEST, 0, 0)
	return wave.age >= wave.life
end

local function raisePillar(self, pillar)
	local since = pillar.age - pillar.warning
	if since == 1 then
		pillar.flames:stop()
		self:light(pillar, upwards(pillar), pillar.width / FLAME, LIGHT)
		self:burst(pillar.at)
	end
	self:burn(pillar)
	if since > 0 then
		self:hits(pillar, pillar.at + CHEST, 0, pillar.width / 2)
	end
	return since >= pillar.life
end

function Fire:bolt(from, damage, options)
	local bolt = optionsOf(BOLT, options)
	local way = directed(self:toLink(from, bolt.speed) + CHEST, self.body:forward())
	self:add(bolt, flyBolt, from, way, damage, middle, bolt.width / FLAME, LIGHT)
end

function Fire:wave(from, damage, options)
	local wave = optionsOf(WAVE, options)
	local way = directed(Motion.flat(self:toLink(from, wave.speed)), self.body:forward())
	self:add(wave, runWave, from, way, damage, across, wave.height / FLAME, LIGHT)
end

function Fire:pillar(at, damage, options)
	local pillar, floor = optionsOf(PILLAR, options), Motion.ground(at + LOOK)
	if floor then
		self:add(pillar, raisePillar, vector.create(at.x, floor, at.z), self.body:forward(), damage, middle, WARNING_SIZE, 0)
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
