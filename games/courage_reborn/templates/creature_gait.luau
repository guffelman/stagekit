--!nocheck
local Pose = require("stagekit_creature_pose")

local SIDES = { "L", "R" }
local WAYS = { "walk", "stalk", "prowl", "run", "runhigh", "strafeleft", "straferight" }
local STILL, HURRIES, QUICKEST = 0.5, 1.25, 2.2
local SETTLES, LEAST = 0.18, 0.05
local ROOT = Pose.rootOf(vector.zero, 0, 1)

local Gait = {}
Gait.__index = Gait

local function strideOf(about, motion, feet)
	local sum, last = vector.zero, motion.frames - 1
	for frame = 0, last - 1 do
		local best, step = math.huge, vector.zero
		for _, foot in ipairs(feet) do
			local now = Pose.jointAt(about, motion, frame, foot, ROOT.place, 0, 1).place
			local after = Pose.jointAt(about, motion, frame + 1, foot, ROOT.place, 0, 1).place
			local high = math.max(now.y, after.y)
			if high < best then
				best, step = high, now - after
			end
		end
		sum += step
	end
	return vector.create(sum.x, 0, sum.z), last
end

local function readWays(about, feet)
	local out = {}
	for _, name in ipairs(WAYS) do
		local motion = about.motions[name]
		if motion then
			local stride, last = strideOf(about, motion, feet)
			out[name] = { motion = motion, stride = stride, long = vector.magnitude(stride), last = last, speed = vector.magnitude(stride) / last }
		end
	end
	return out
end

function Gait.of(about, names)
	local feet = {}
	for _, side in ipairs(SIDES) do
		table.insert(feet, names["foot." .. side])
	end
	if #feet < 2 or about.motions.walk == nil then
		return nil
	end
	local ways = readWays(about, feet)
	return setmetatable({ about = about, ways = ways, slow = "walk", fast = "run", phase = 0, share = 0, mix = {}, out = {}, side = {} }, Gait)
end

function Gait:wear(slow, fast)
	self.slow = if self.ways[slow] then slow else "walk"
	self.fast = if self.ways[fast] then fast else "run"
end

function Gait:sideways(aside)
	for _, name in ipairs({ "strafeleft", "straferight" }) do
		local way = self.ways[name]
		if way and way.stride.x * aside > 0 then
			return name
		end
	end
	return nil
end

function Gait:goal(ahead, aside, speed)
	local walk, run = self.ways[self.slow], self.ways[self.fast]
	local isBack = ahead < 0
	local name = self:sideways(if isBack then -aside else aside)
	local across = if name then math.abs(aside) / (math.abs(aside) + math.abs(ahead)) else 0
	local start = walk.speed * HURRIES
	local hurry = if run and not isBack then math.clamp((speed - start) / math.max(1, run.speed - start), 0, 1) else 0
	local goal = { [self.slow] = (1 - across) * (1 - hurry), [self.fast] = (1 - across) * hurry }
	if name then
		goal[name] = across
	end
	return goal, if isBack then -1 else 1
end

function Gait:advance(ahead, aside)
	local speed = math.sqrt(ahead * ahead + aside * aside)
	self.share += (math.clamp(speed / (self.ways.walk.speed * STILL), 0, 1) - self.share) * SETTLES * 2
	if speed < LEAST then
		return
	end
	local goal, way = self:goal(ahead, aside, speed)
	local long, total = 0, 0
	for name, about in pairs(self.ways) do
		local share = self.mix[name] or goal[name] or 0
		share += ((goal[name] or 0) - share) * SETTLES
		self.mix[name] = share
		long += about.long * share
		total += share
	end
	local rate = math.min(speed / (long / total), QUICKEST / self.ways.walk.last)
	self.phase = (self.phase + rate * way) % 1
end

function Gait:sample()
	local total, out = 0, nil
	for name, share in pairs(self.mix) do
		if share > 0.01 then
			local way = self.ways[name]
			total += share
			local pose = Pose.sample(self.about, way.motion, self.phase * way.last, if out then self.side else self.out)
			if out then
				Pose.mix(pose, out, 1 - share / total)
			end
			out = out or pose
		end
	end
	return out
end

return Gait
