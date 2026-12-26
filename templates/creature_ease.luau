--!nocheck
local Pose = require("stagekit_creature_pose")

local SMALLEST, SETTLES, FASTEST = 0.002, 5, 1.2

local Ease = {}
Ease.__index = Ease

local function apart(from, to)
	local v, w = Pose.multiply(from.v, from.w, -to.v, to.w)
	return { turn = Pose.shorten(v, w), place = from.place - to.place }
end

local function limited(way, most)
	local size = vector.magnitude(way)
	return if size > most then way * (most / size) else way
end

local function gapOf(last, before, goal)
	local now = apart(last, goal)
	if vector.magnitude(now.turn) < SMALLEST and vector.magnitude(now.place) < SMALLEST then
		return nil
	end
	local old = if before then apart(before, goal) else now
	now.turning = limited(now.turn - old.turn, FASTEST)
	now.moving = now.place - old.place
	return now
end

function Ease.new(last, before, goal, frames)
	local gaps = {}
	for index, joint in ipairs(goal) do
		gaps[index] = gapOf(last[index], before and before[index], joint)
	end
	return setmetatable({ gaps = gaps, rate = SETTLES / math.max(1, frames), frames = frames }, Ease)
end

function Ease:isOver(age)
	return age > self.frames * 2
end

function Ease:apply(pose, age)
	local fades = math.exp(-self.rate * age)
	for index, gap in pairs(self.gaps) do
		local joint = pose[index]
		local turn = (gap.turn + (gap.turning + gap.turn * self.rate) * age) * fades
		local v, w = Pose.lengthen(turn)
		joint.v, joint.w = Pose.multiply(v, w, joint.v, joint.w)
		joint.place += (gap.place + (gap.moving + gap.place * self.rate) * age) * fades
	end
end

return Ease
