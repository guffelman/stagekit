--!nocheck
local Pose = require("stagekit_creature_pose")

local SIDES = { "L", "R" }
local LOW, REST, STRETCH = 7, 0.4, 0.994
local FAR, TOO_FAR, TWIST = 46, 105, 0.75
local STEP_TIME, STEP_LIFT = 8, 16
local RETURNS = 0.72
local MOST_DROP = 70

local Legs = {}
Legs.__index = Legs

function Legs.of(about, names)
	local hips = names.hips
	if hips == nil then
		return nil
	end
	local legs = {}
	for _, side in ipairs(SIDES) do
		local thigh, shin, foot = names["thigh." .. side], names["shin." .. side], names["foot." .. side]
		if thigh == nil or shin == nil or foot == nil then
			return nil
		end
		table.insert(legs, { thigh = thigh, shin = shin, foot = foot, off = vector.zero, turned = vector.zero })
	end
	return setmetatable({ about = about, hips = hips, legs = legs, drop = 0 }, Legs)
end

local function floorOf(self, idle)
	for _, leg in ipairs(self.legs) do
		leg.floor = Pose.jointAt(self.about, idle, 0, leg.foot, vector.zero, 0, 1).place.y
	end
end

local function flat(way)
	return vector.create(way.x, 0, way.z)
end

function Legs:goals(pose, stride, share, root)
	for _, leg in ipairs(self.legs) do
		local own = Pose.placeOf(self.about, pose, leg.foot, root)
		if stride and share > 0.01 then
			own = Pose.between(own, Pose.placeOf(self.about, stride, leg.foot, root), share)
		end
		leg.goal, leg.isLow = own, own.place.y - root.place.y < leg.floor * root.scale.y + LOW
	end
end

local function apartOf(leg)
	local v, w = Pose.multiply(leg.held.v, leg.held.w, -leg.goal.v, leg.goal.w)
	return flat(leg.held.place - leg.goal.place), Pose.shorten(v, w)
end

local function release(leg)
	leg.off, leg.turned = apartOf(leg)
	leg.held = nil
end

local function isStrained(leg, limit)
	local off, turned = apartOf(leg)
	return vector.magnitude(off) > limit or math.abs(turned.y) > TWIST * limit / FAR
end

function Legs:startStep()
	local left, right = self.legs[1], self.legs[2]
	if left.step or right.step then
		for _, leg in ipairs(self.legs) do
			if leg.held and isStrained(leg, TOO_FAR) then
				release(leg)
				leg.step = 0
			end
		end
		return
	end
	local worst, most = nil, 0
	for _, leg in ipairs(self.legs) do
		if leg.held and isStrained(leg, FAR) then
			local off = vector.magnitude((apartOf(leg)))
			if worst == nil or off > most then
				worst, most = leg, off
			end
		end
	end
	if worst then
		release(worst)
		worst.step = 0
	end
end

local function aloft(leg)
	local share = leg.step / STEP_TIME
	local ease = share * share * (3 - 2 * share)
	return leg.off * (1 - ease) + vector.create(0, STEP_LIFT * math.sin(math.pi * share), 0), leg.turned * (1 - ease)
end

local function offsetOf(leg)
	if leg.held then
		return apartOf(leg)
	elseif leg.step then
		return aloft(leg)
	end
	return leg.off, leg.turned
end

local function track(leg)
	if leg.step then
		leg.step += 1
		if leg.step >= STEP_TIME then
			leg.step, leg.off, leg.turned = nil, vector.zero, vector.zero
		end
	elseif leg.held and not leg.isLow then
		release(leg)
	elseif not leg.held then
		leg.off *= RETURNS
		leg.turned *= RETURNS
	end
	if leg.isLow and not leg.held and not leg.step then
		local v, w = Pose.lengthen(leg.turned)
		v, w = Pose.multiply(v, w, leg.goal.v, leg.goal.w)
		leg.held = { v = v, w = w, place = leg.goal.place + leg.off }
	end
end

function Legs:track()
	for _, leg in ipairs(self.legs) do
		track(leg)
	end
	self:startStep()
	for _, leg in ipairs(self.legs) do
		local off, turned = offsetOf(leg)
		local v, w = Pose.lengthen(turned)
		v, w = Pose.multiply(v, w, leg.goal.v, leg.goal.w)
		leg.set = { v = v, w = w, place = leg.goal.place + off }
	end
end

local function longOf(pose, leg, size)
	return vector.magnitude(pose[leg.shin].place) * size, vector.magnitude(pose[leg.foot].place) * size
end

function Legs:lower(pose, root)
	local hips = Pose.placeOf(self.about, pose, self.hips, root)
	local goal = 0
	for _, leg in ipairs(self.legs) do
		local hip = Pose.attach(hips, pose[leg.thigh]).place
		local upper, lower = longOf(pose, leg, root.scale.y)
		local way = leg.set.place - hip
		local aside, most = vector.magnitude(flat(way)), (upper + lower) * STRETCH
		if vector.magnitude(way) > most and aside < most then
			goal = math.max(goal, -way.y - math.sqrt(most * most - aside * aside))
		end
	end
	self.drop += (math.min(goal, MOST_DROP) - self.drop) * REST
	if self.drop > 0.1 then
		local parent = Pose.placeOf(self.about, pose, self.about.joints[self.hips].parent, root)
		local down = Pose.turned(-parent.v, parent.w, vector.create(0, -self.drop, 0)) / root.scale.y
		pose[self.hips].place += down
	end
	return Pose.placeOf(self.about, pose, self.hips, root)
end

local function aimed(joint, from, to)
	local v, w = Pose.aim(joint.v, joint.w, Pose.turned(-joint.v, joint.w, vector.normalize(from)), vector.normalize(to))
	return { v = v, w = w, place = joint.place, scale = joint.scale }
end

local function kneeOf(hip, ankle, knee, upper, lower)
	local way = ankle - hip
	local far = math.clamp(vector.magnitude(way), math.abs(upper - lower) + 1, (upper + lower) * STRETCH)
	way = vector.normalize(way)
	local side = knee - hip
	side = vector.normalize(side - way * vector.dot(side, way))
	local along = (upper * upper - lower * lower + far * far) / (2 * far)
	return hip + way * along + side * math.sqrt(math.max(upper * upper - along * along, 0)), hip + way * far
end

function Legs:bend(pose, leg, hips, size)
	local thigh = Pose.attach(hips, pose[leg.thigh])
	local shin = Pose.attach(thigh, pose[leg.shin])
	local upper, lower = longOf(pose, leg, size)
	local knee, ankle = kneeOf(thigh.place, leg.set.place, shin.place, upper, lower)
	local newThigh = aimed(thigh, shin.place - thigh.place, knee - thigh.place)
	pose[leg.thigh].v, pose[leg.thigh].w = Pose.under(hips, newThigh.v, newThigh.w)
	shin = Pose.attach(newThigh, pose[leg.shin])
	local foot = Pose.attach(shin, pose[leg.foot])
	local newShin = aimed(shin, foot.place - shin.place, ankle - shin.place)
	pose[leg.shin].v, pose[leg.shin].w = Pose.under(newThigh, newShin.v, newShin.w)
	pose[leg.foot].v, pose[leg.foot].w = Pose.under(newShin, leg.set.v, leg.set.w)
end

function Legs:stand(pose, stride, share, root)
	if self.legs[1].floor == nil then
		floorOf(self, self.about.motions.idle or self.about.motions.walk)
	end
	self:goals(pose, stride, share, root)
	self:track()
	local hips = self:lower(pose, root)
	for _, leg in ipairs(self.legs) do
		self:bend(pose, leg, hips, root.scale.y)
	end
end

function Legs:letGo()
	for _, leg in ipairs(self.legs) do
		leg.held, leg.step, leg.off, leg.turned = nil, nil, vector.zero, vector.zero
	end
end

return Legs
