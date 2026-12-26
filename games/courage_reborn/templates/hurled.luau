--!nocheck
local ActorClass = require("Courage.ActorClass")
local Player = require("Courage.Player")
local Pose = require("stagekit_creature_pose")

local SPEED, SPIN, LONGEST = 58, 0.62, 70
local WIDE, TALL = 75, 190
local PLANTED = 40
local UP = vector.create(0, 1, 0)

local Hurled = {}
Hurled.__index = Hurled

function Hurled.new(joint, goal, damage)
	local away = goal - joint.place
	return setmetatable({
		joint = table.clone(joint),
		speed = vector.normalize(away) * SPEED,
		turn = vector.normalize(vector.cross(UP, away)),
		damage = damage,
		age = 0,
	}, Hurled)
end

function Hurled:cuts()
	local x, y, z = Player.get_position()
	if self.damage == nil or x == nil then
		return
	end
	local away = self.joint.place - vector.create(x, y, z)
	if vector.magnitude(vector.create(away.x, 0, away.z)) < WIDE and away.y > 0 and away.y < TALL then
		local from = self.joint.place - self.speed * 2
		ActorClass.link_react(from.x, from.z, true, self.damage)
		self.damage = nil
	end
end

function Hurled:fly(floor)
	self.age += 1
	if self.landed then
		return false
	end
	self.joint.place += self.speed
	Pose.spin(self.joint, self.turn, SPIN)
	self:cuts()
	if self.joint.place.y > floor + PLANTED and self.age < LONGEST then
		return false
	end
	self.joint.place = vector.create(self.joint.place.x, floor + PLANTED, self.joint.place.z)
	self.landed = true
	return true
end

return Hurled
