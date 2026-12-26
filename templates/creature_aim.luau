--!nocheck
local Pose = require("stagekit_creature_pose")

local AHEAD, SWEEPS = 0.7, 1.6
local SPINE, MOST_SPINE = 0.4, 0.5
local LOWEST, HIGHEST = 0.45, -0.35
local NEARS, FLOOR = 9, 4
local QUICK, RELAXES = 0.11, 0.86
local POINTS = 8
local LOOKS, SETTLES, WIDEST = 0.075, 0.62, 0.95
local NOTICES, ARRIVES = 0.16, 0.03
local SHOULDERS, DRIFTS = 0.3, 0.035
local ROOT = Pose.rootOf(vector.zero, 0, 1)
local RIGHT, TARGET = vector.create(1, 0, 0), vector.create(0, 85, 200)

local Aim = {}
Aim.__index = Aim

local function armOf(about, index)
	while index > 0 and not string.find(about.joints[index].name, "^arm%.") do
		index = about.joints[index].parent
	end
	return if index > 0 then index else nil
end

local function pointOf(list)
	return vector.create(list[1], list[2], list[3])
end

function Aim.of(about, names)
	local weapons = {}
	for joint, edge in pairs(about.edges or {}) do
		local index = tonumber(joint)
		table.insert(weapons, { index = index, arm = armOf(about, index), low = pointOf(edge[1]), high = pointOf(edge[2]), bend = 0, share = 0 })
	end
	return setmetatable({ about = about, weapons = weapons, aside = 0, spine = names.spine, head = names.head, glance = vector.zero, haste = vector.zero, gaze = vector.zero }, Aim)
end

function Aim.along(weapon, held, share)
	return held.place + Pose.turned(held.v, held.w, (weapon.low + (weapon.high - weapon.low) * share) * held.scale.x)
end

local function tilt(about, pose, index, root, angle)
	local joint = pose[index]
	local parent = Pose.placeOf(about, pose, about.joints[index].parent, root)
	local world = Pose.attach(parent, joint)
	local axis = Pose.turned(root.v, root.w, RIGHT)
	local v, w = Pose.multiply(axis * math.sin(angle / 2), math.cos(angle / 2), world.v, world.w)
	v, w = Pose.under(parent, v, w)
	pose[index] = { v = v, w = w, place = joint.place, scale = joint.scale }
end

local function nearest(weapon, held)
	local best, spot = math.huge, nil
	for point = 0, POINTS do
		local at = Aim.along(weapon, held, point / POINTS)
		local gap = vector.magnitude(at - TARGET)
		if gap < best then
			best, spot = gap, at
		end
	end
	return best, math.atan2(spot.x, spot.z)
end

function Aim:contact(motion, from, to, weapon)
	local best, found, turn, before, passes = math.huge, nil, 0, nil, false
	for frame = math.floor(from), math.ceil(to) do
		local held = Pose.jointAt(self.about, motion, math.min(frame, motion.frames - 1), weapon.index, ROOT.place, 0, 1)
		local at = Aim.along(weapon, held, 0.5)
		local aside = math.atan2(at.x, at.z)
		passes = passes or before ~= nil and before * aside <= 0 and math.abs(before - aside) < SWEEPS
		local gap, off = nearest(weapon, held)
		if gap < best and math.abs(off) < AHEAD then
			best, found, turn = gap, frame, off
		end
		before = aside
	end
	return found, if passes then 0 else turn
end

function Aim:learn(motion, from, to)
	self.aside = 0
	for _, weapon in ipairs(self.weapons) do
		local frame, aside = nil, 0
		if weapon.arm then
			frame, aside = self:contact(motion, from, to, weapon)
		end
		weapon.contact = if frame then Pose.sample(self.about, motion, frame, {}) else nil
		weapon.frame = frame
		if math.abs(aside) > math.abs(self.aside) then
			self.aside = aside
		end
	end
end

function Aim:forget()
	self.aside = 0
	for _, weapon in ipairs(self.weapons) do
		weapon.contact = nil
	end
end

local function spineOf(self)
	local most = 0
	for _, weapon in ipairs(self.weapons) do
		local bend = weapon.bend * weapon.share
		if math.abs(bend) > math.abs(most) then
			most = bend
		end
	end
	return math.clamp(most * SPINE, -MOST_SPINE, MOST_SPINE)
end

local function pitchOf(way)
	return -math.atan2(way.y, math.sqrt(way.x * way.x + way.z * way.z))
end

function Aim:miss(weapon, far, high)
	local pose = weapon.contact
	local spine, arm = pose[self.spine], pose[weapon.arm]
	tilt(self.about, pose, self.spine, ROOT, math.clamp(weapon.bend * SPINE, -MOST_SPINE, MOST_SPINE))
	tilt(self.about, pose, weapon.arm, ROOT, weapon.bend)
	local shoulder = Pose.placeOf(self.about, pose, weapon.arm, ROOT).place
	local held = Pose.placeOf(self.about, pose, weapon.index, ROOT)
	pose[self.spine], pose[weapon.arm] = spine, arm
	local best, way = math.huge, nil
	for point = 0, POINTS do
		local at = Aim.along(weapon, held, point / POINTS)
		local off = math.abs(math.sqrt(at.x * at.x + at.z * at.z) - far)
		if off < best then
			best, way = off, at - shoulder
		end
	end
	local reach = vector.create(way.x, 0, way.z)
	return pitchOf(vector.create(0, high - shoulder.y, vector.magnitude(reach))) - pitchOf(way)
end

local function nearness(weapon, frame)
	local left = math.clamp(1 - math.abs(frame - weapon.frame) / NEARS, 0, 1)
	return left * left * (3 - 2 * left)
end

function Aim:follow(frame, far, high)
	for _, weapon in ipairs(self.weapons) do
		if weapon.contact and far then
			weapon.share = nearness(weapon, frame)
			local step = math.clamp(self:miss(weapon, far, high), -QUICK, QUICK)
			weapon.bend = math.clamp(weapon.bend + step, HIGHEST, LOWEST)
		else
			weapon.bend *= RELAXES
		end
	end
end

function Aim:clearFloor(weapon, pose, root)
	local held = Pose.placeOf(self.about, pose, weapon.index, root)
	local low, high = Aim.along(weapon, held, 0), Aim.along(weapon, held, 1)
	local blade, floor = high - low, root.place.y + FLOOR
	if high.y >= floor then
		return
	end
	local length = vector.magnitude(blade)
	local flat = vector.normalize(vector.create(blade.x, 0, blade.z))
	local rise = math.clamp((floor - low.y) / length, -1, 0)
	local way = flat * math.sqrt(1 - rise * rise) + vector.create(0, rise, 0)
	local v, w = Pose.aim(held.v, held.w, Pose.turned(-held.v, held.w, blade / length), way)
	pose[weapon.index].v, pose[weapon.index].w = Pose.under(Pose.placeOf(self.about, pose, self.about.joints[weapon.index].parent, root), v, w)
end

function Aim:apply(pose, root)
	local spine = spineOf(self)
	if self.spine and math.abs(spine) > 0.005 then
		tilt(self.about, pose, self.spine, root, spine)
	end
	for _, weapon in ipairs(self.weapons) do
		local bend = weapon.bend * weapon.share
		if weapon.arm and math.abs(bend) > 0.005 then
			tilt(self.about, pose, weapon.arm, root, bend)
		end
		if weapon.arm then
			self:clearFloor(weapon, pose, root)
		end
	end
end

function Aim:noseOf()
	if self.nose == nil then
		local held = Pose.jointAt(self.about, self.about.motions.idle, 0, self.head, ROOT.place, 0, 1)
		self.nose = Pose.turned(-held.v, held.w, vector.create(0, 0, 1))
	end
	return self.nose
end

function Aim:turnTo(world, goal)
	local v, w = Pose.aim(world.v, world.w, self:noseOf(), vector.normalize(goal - world.place))
	v, w = Pose.multiply(v, w, -world.v, world.w)
	local turn = Pose.shorten(v, w)
	local size = vector.magnitude(turn)
	return if size > WIDEST then turn * (WIDEST / size * math.clamp(2 - size / WIDEST, 0, 1)) else turn
end

function Aim:follows(turn)
	local off = vector.magnitude(turn - self.gaze)
	if off > NOTICES then
		self.isTurning = true
	elseif off < ARRIVES then
		self.isTurning = false
	end
	if self.isTurning then
		self.gaze = turn
	end
	self.haste = (self.haste + (self.gaze - self.glance) * LOOKS) * SETTLES
	self.glance += self.haste
end

local function spin(about, pose, index, root, turn)
	local parent = Pose.placeOf(about, pose, about.joints[index].parent, root)
	local world = Pose.attach(parent, pose[index])
	local v, w = Pose.lengthen(turn)
	v, w = Pose.multiply(v, w, world.v, world.w)
	pose[index].v, pose[index].w = Pose.under(parent, v, w)
end

function Aim:look(pose, root, goal, clock)
	if self.head == nil or self.about.motions.idle == nil then
		return
	end
	local world = Pose.placeOf(self.about, pose, self.head, root)
	self:follows(if goal then self:turnTo(world, goal) else vector.zero)
	local isBusy = self.weapons[1] ~= nil and self.weapons[1].contact ~= nil
	local lean = if self.spine and not isBusy then SHOULDERS else 0
	self.lean = (self.lean or 0) + (lean - (self.lean or 0)) * LOOKS
	if self.spine then
		spin(self.about, pose, self.spine, root, vector.create(0, self.glance.y * self.lean, 0))
	end
	local drift = vector.create(math.sin(clock * 0.31), math.sin(clock * 0.23 + 1), math.sin(clock * 0.17 + 2)) * DRIFTS
	spin(self.about, pose, self.head, root, self.glance - vector.create(0, self.glance.y * self.lean, 0) + drift)
end

return Aim
