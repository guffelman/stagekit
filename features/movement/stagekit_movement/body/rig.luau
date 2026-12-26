local Body = require("stagekit_movement.body.library")
local Clock = require("stagekit_movement.clock")
local Fields = require("stagekit_movement.fields")
local Model = require("Courage.Model")
local Skeleton = require("stagekit_movement.body.skeleton")

local FRAME = 1 / 30
local MATRIX = 48
local TWIST = 0.25
local MOMENTUM = 11000
local NOTHING = { mass = 0, radius = 0 }

local Rig = {}
Rig.__index = Rig

function Rig.new(model, flesh)
	local skeleton = Skeleton.read(model)
	local body = Body.create(skeleton.count)
	if body < 0 then
		return nil
	end
	local masses = {}
	for index = 0, skeleton.count - 1 do
		local joint = skeleton.joints[index]
		local part = flesh[joint.name] or NOTHING
		masses[index] = part.mass
		local hinge = math.sin((part.hinge or 0) / 2)
		local pinned = if part.pinned then 1 else 0
		Body.joint(body, index, joint.parent, part.mass, part.radius, part.limit or 0, part.twist or TWIST, hinge, pinned)
	end
	return setmetatable({ body = body, model = model, masses = masses }, Rig)
end

function Rig:step()
	Body.step(self.body, Skeleton.bones(self.model), FRAME * Clock.step)
	Model.recalc(self.model)
end

function Rig:ease(seconds)
	Body.ease(self.body, seconds)
end

function Rig:lean(pivot, angle)
	Body.lean(self.body, pivot.x, pivot.y, pivot.z, angle.x, angle.y, angle.z)
end

function Rig:reel(point, push)
	Body.reel(self.body)
	Body.hit(self.body, point.x, point.y, point.z, push.x, push.y, push.z)
end

function Rig:collapse(point, push)
	Body.collapse(self.body)
	Body.hit(self.body, point.x, point.y, point.z, push.x, push.y, push.z)
	self.down = true
end

function Rig:launch(velocity)
	Body.collapse(self.body)
	for index, mass in pairs(self.masses) do
		if mass > 0 then
			local at, push = self:joint(index), velocity * mass / MOMENTUM
			Body.hit(self.body, at.x, at.y, at.z, push.x, push.y, push.z)
		end
	end
	self.down = true
end

function Rig:carry(speed, share, poise, tilt)
	Body.carry(self.body, speed.x, speed.y, speed.z, share, poise, tilt.x, tilt.y, tilt.z)
end

function Rig:rise()
	Body.rise(self.body)
	self.down = false
end

function Rig:ground(point, up)
	Body.ground(self.body, point.x, point.y, point.z, up.x, up.y, up.z)
end

function Rig:joint(index)
	return Fields.place(Skeleton.bones(self.model), index * MATRIX)
end

function Rig:release()
	Body.release(self.body)
end

return Rig
