--!nocheck
local BEHIND, WIDE = 1.5, 1.6
local FRESH, FORGETS, STALE = 10, 0.8, 5
local LOW_LIFE = 0.35
local QUICK, SLOW = 12, 18
local NOISE, ARM_REACH, LEAP = 4, 0.8, 20
local NEAR, FAR = 0.95, 1.8

local SLOTS = {
	{ name = "downed", suits = function(now) return now.act == "down" end },
	{ name = "behind", suits = function(now) return now.behind > BEHIND end },
	{ name = "heals", suits = function(now) return now.act == "drink" or now.act == "aim" end },
	{ name = "guards", suits = function(now) return now.act == "guard" end },
	{ name = "rolls", suits = function(now) return now.act == "roll" end },
	{ name = "finish", suits = function(now) return now.linkLife < LOW_LIFE and now.far < FAR end },
	{ name = "close", suits = function(now) return now.far < NEAR end },
	{ name = "mid", suits = function(now) return now.far < FAR end },
	{ name = "far", suits = function() return true end },
}

local WANTS = {
	drink = function(facts)
		return (if facts.windUp < SLOW then 2 else 0) + facts.reaches / 20
	end,
	aim = function(facts)
		return (if facts.windUp < SLOW then 1 else 0) + facts.reaches / 16
	end,
	roll = function(facts)
		return (facts.hits - 1) * 0.7 + (if facts.around then 1.5 else 0) + (if facts.windUp > SLOW then 1 else 0)
	end,
	guard = function(facts)
		return (if facts.heavy then 3 else 0) + (facts.hits - 1) * 0.4
	end,
	swing = function(facts)
		return (if facts.windUp < QUICK then 2 else 0) + (if facts.retreats then 1.5 else 0)
	end,
	down = function(facts)
		return (if facts.windUp > SLOW then 2 else 0) + (if facts.area then 1.5 else 0)
	end,
}

local Tactics = {}
Tactics.__index = Tactics

local function factsOf(move, frames)
	local near, far = move.near or 0, move.far or ARM_REACH
	return {
		best = move.best or (near + far) / 2,
		span = math.max(far - near, 0.1),
		windUp = (move.hits or { move })[1].from * frames,
		hits = if move.hits then #move.hits else 1,
		around = move.width >= WIDE,
		reaches = (move.lunge or 0) + (move.closes or 0) + (if move.leaps then LEAP else 0),
		power = move.power,
		heavy = move.heavy,
		retreats = move.retreats,
		area = move.area,
	}
end

function Tactics.new(moves, framesOf)
	local facts = {}
	for name, move in pairs(moves) do
		local frames = framesOf(name)
		facts[name] = frames and factsOf(move, frames)
	end
	return setmetatable({ facts = facts, recent = {}, worth = {} }, Tactics)
end

function Tactics.join(...)
	local out = {}
	for _, slots in ipairs({ ... }) do
		for name, moves in pairs(slots) do
			out[name] = out[name] or {}
			table.move(moves, 1, #moves, #out[name] + 1, out[name])
		end
	end
	return out
end

function Tactics.slotFor(slots, now)
	for _, slot in ipairs(SLOTS) do
		if slots[slot.name] and slot.suits(now) then
			return slots[slot.name]
		end
	end
	return nil
end

local function sizeUp(facts, now)
	local score = 2 - 2 * math.abs(now.far - facts.best) / facts.span
	if now.behind > BEHIND then
		score += if facts.around then 3 else -2
	end
	if WANTS[now.act] then
		score += WANTS[now.act](facts)
	end
	if now.linkLife < LOW_LIFE then
		score += (if facts.windUp < QUICK then 1 else 0) + facts.hits * 0.3
	end
	if now.life < LOW_LIFE then
		score += facts.power * 0.8 + facts.reaches / 60
	end
	return score
end

function Tactics:staleness(name)
	local age = table.find(self.recent, name)
	return if age then STALE * (FRESH + 1 - age) / FRESH else 0
end

function Tactics:choose(names, now, fits)
	local best, chosen = -math.huge, nil
	for _, name in ipairs(names) do
		if self.facts[name] and fits(name) then
			local sense = sizeUp(self.facts[name], now) + (self.worth[name] or 0)
			local score = sense * now.wits + math.random() * NOISE * (1 - now.wits) - self:staleness(name)
			if score > best then
				best, chosen = score, name
			end
		end
	end
	return chosen
end

function Tactics:freshest(names)
	local oldest, chosen = -1, nil
	for _, name in ipairs(names) do
		local age = (table.find(self.recent, name) or FRESH) + math.random()
		if age > oldest then
			oldest, chosen = age, name
		end
	end
	return chosen
end

function Tactics:used(name)
	local at = table.find(self.recent, name)
	if at then
		table.remove(self.recent, at)
	end
	table.insert(self.recent, 1, name)
	self.recent[FRESH + 1] = nil
end

local GAINS = { hit = 1, blocked = -0.3, cast = 0 }

function Tactics:learn(name, result)
	self.worth[name] = (self.worth[name] or 0) * FORGETS + (GAINS[result] or -0.6)
end

return Tactics
