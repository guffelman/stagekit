--!nocheck
local Json = require("Petrichor.Json")
local Mixin = require("Augment.Mixin")
local Model = require("Courage.Model")
local Storage = require("Petrichor.Storage")
local Strands = require("stagekit_strands")

local FLOATS, POSE = 10, 40
local HAIR, HELD_BY = "hair", { head = true, chest = true }
local readf32 = buffer.readf32

local NOWHERE = vector.zero

local M = { CALCULATE = "_ZN8J3DModel4calcEv" }
local known = {}

function M.read(archive)
	if known[archive] == nil then
		local text = Storage.asset("overrides/res/Object/" .. archive .. ".poses")
		local split = string.find(text, "\n", 1, true)
		local about = Json.decode(string.sub(text, 1, split - 1))
		about.values = buffer.fromstring(string.sub(text, split + 1))
		known[archive] = about
	end
	return known[archive]
end

function M.forget(archive)
	known[archive] = nil
end

function M.multiply(av, aw, bv, bw)
	return av * bw + bv * aw + vector.cross(av, bv), aw * bw - vector.dot(av, bv)
end

function M.turned(v, w, point)
	local side = vector.cross(v, point) * 2
	return point + side * w + vector.cross(v, side)
end

local multiply, turned = M.multiply, M.turned

local function mixTurns(av, aw, bv, bw, share)
	if vector.dot(av, bv) + aw * bw < 0 then
		bv, bw = -bv, -bw
	end
	local v, w = av + (bv - av) * share, aw + (bw - aw) * share
	local size = 1 / math.sqrt(vector.dot(v, v) + w * w)
	return v * size, w * size
end

local function readJoint(values, at)
	return vector.create(readf32(values, at), readf32(values, at + 4), readf32(values, at + 8)),
		readf32(values, at + 12),
		vector.create(readf32(values, at + 16), readf32(values, at + 20), readf32(values, at + 24)),
		vector.create(readf32(values, at + 28), readf32(values, at + 32), readf32(values, at + 36))
end

local function framesAt(about, motion, frame)
	local whole = math.min(math.floor(frame), motion.frames - 1)
	local share, size = frame - whole, #about.joints * POSE
	local start = motion.start * 4 + whole * size
	return start, if whole + 1 < motion.frames and share > 0.01 then start + size else nil, share
end

local function sampleJoint(values, index, start, after, share)
	local at = (index - 1) * POSE
	local v, w, place, scale = readJoint(values, start + at)
	if after then
		local nv, nw, nextPlace, nextScale = readJoint(values, after + at)
		v, w = mixTurns(v, w, nv, nw, share)
		place += (nextPlace - place) * share
		scale += (nextScale - scale) * share
	end
	return { v = v, w = w, place = place, scale = scale }
end

function M.angle(from, to)
	return 2 * math.acos(math.min(1, math.abs(vector.dot(from.v, to.v) + from.w * to.w)))
end

function M.sample(about, motion, frame, out)
	local start, after, share = framesAt(about, motion, frame)
	for index = 1, #about.joints do
		out[index] = sampleJoint(about.values, index, start, after, share)
	end
	return out
end

function M.between(from, to, share)
	local v, w = mixTurns(from.v, from.w, to.v, to.w, share)
	return { v = v, w = w, place = from.place + (to.place - from.place) * share, scale = from.scale + (to.scale - from.scale) * share }
end

function M.mix(from, to, share)
	for index, joint in ipairs(to) do
		local before = from[index]
		joint.v, joint.w = mixTurns(before.v, before.w, joint.v, joint.w, share)
		joint.place = before.place + (joint.place - before.place) * share
		joint.scale = before.scale + (joint.scale - before.scale) * share
	end
end

function M.under(parent, v, w)
	return multiply(-parent.v, parent.w, v, w)
end

function M.lengthen(turn)
	local size = vector.magnitude(turn)
	if size < 0.0001 then
		return NOWHERE, 1
	end
	return turn * (math.sin(size / 2) / size), math.cos(size / 2)
end

function M.shorten(v, w)
	if w < 0 then
		v, w = -v, -w
	end
	local size = vector.magnitude(v)
	return if size < 0.0001 then NOWHERE else v * (2 * math.atan2(size, w) / size)
end

function M.spin(joint, axis, angle)
	joint.v, joint.w = multiply(axis * math.sin(angle / 2), math.cos(angle / 2), joint.v, joint.w)
end

local function write(matrix, v, w, place, scale)
	local x, y, z = v.x, v.y, v.z
	local values = {
		(1 - 2 * (y * y + z * z)) * scale.x, 2 * (x * y - w * z) * scale.y, 2 * (x * z + w * y) * scale.z, place.x,
		2 * (x * y + w * z) * scale.x, (1 - 2 * (x * x + z * z)) * scale.y, 2 * (y * z - w * x) * scale.z, place.y,
		2 * (x * z - w * y) * scale.x, 2 * (y * z + w * x) * scale.y, (1 - 2 * (x * x + y * y)) * scale.z, place.z,
	}
	for index = 1, #values do
		Mixin.write(matrix, (index - 1) * 4, "f32", values[index])
	end
end

function M.aim(v, w, along, way)
	local now = turned(v, w, along)
	local size = 1 + vector.dot(now, way)
	if size < 0.001 then
		return v, w
	end
	local tv, tw = vector.cross(now, way), size
	local length = 1 / math.sqrt(vector.dot(tv, tv) + tw * tw)
	return multiply(tv * length, tw * length, v, w)
end

function M.put(model, world)
	for index, joint in ipairs(world) do
		write(Model.joint_mtx(model, index), joint.v, joint.w, joint.place, joint.scale)
	end
	local first = world[1]
	write(Model.base_mtx(model), first.v, first.w, first.place, first.scale)
	write(Model.joint_mtx(model, 0), first.v, first.w, first.place, first.scale)
	Model.recalc(model)
end

function M.rootOf(at, yaw, size)
	return {
		v = vector.create(0, math.sin(yaw / 2), 0),
		w = math.cos(yaw / 2),
		place = at,
		scale = vector.one * size,
	}
end

function M.attach(parent, own)
	local v, w = multiply(parent.v, parent.w, own.v, own.w)
	return {
		v = v,
		w = w,
		place = parent.place + turned(parent.v, parent.w, parent.scale * own.place),
		scale = parent.scale * own.scale,
	}
end

local rootOf, attach = M.rootOf, M.attach

function M.placeOf(about, pose, index, root)
	if index == 0 then
		return root
	end
	return attach(M.placeOf(about, pose, about.joints[index].parent, root), pose[index])
end

function M.jointAt(about, motion, frame, wanted, at, yaw, size)
	local start, after, share = framesAt(about, motion, frame)
	local function find(index)
		if index == 0 then
			return rootOf(at, yaw, size)
		end
		return attach(find(about.joints[index].parent), sampleJoint(about.values, index, start, after, share))
	end
	return find(wanted)
end

function M.named(about)
	local out = {}
	for index, joint in ipairs(about.joints) do
		out[joint.name] = index
	end
	return out
end

function M.putJoint(model, index, joint)
	write(Model.joint_mtx(model, index), joint.v, joint.w, joint.place, joint.scale)
end

local function restOf(about, index)
	for child, joint in ipairs(about.joints) do
		if joint.parent == index then
			return child
		end
	end
	return nil
end

local function bodyOf(about)
	local out = {}
	for index, joint in ipairs(about.joints) do
		if HELD_BY[joint.name] then
			table.insert(out, index)
		end
	end
	return out
end

function M.swayOf(about, name)
	local out, body, chains = {}, bodyOf(about), {}
	for index, joint in ipairs(about.joints) do
		if string.find(joint.name, name) then
			local depth = tonumber(string.match(joint.name, "%d+$")) or 0
			local isHair = string.find(joint.name, HAIR) ~= nil
			local chain = string.gsub(joint.name, "%d+$", "")
			chains[chain] = chains[chain] or {}
			out[index] = {
				child = restOf(about, index),
				strand = Strands.new(if isHair then Strands.HAIR else Strands.CLOTH, depth, index, chains[chain]),
				guards = if isHair then body else {},
			}
		end
	end
	return out
end

local function swing(part, joint, own, pose, wind, guards)
	local way = if part.child then pose[part.child].place else own.place
	local long = vector.magnitude(way) * joint.scale.x
	if long < 0.01 then
		return
	end
	local along = vector.normalize(way)
	local aim = Strands.aim(part.strand, joint.place, turned(joint.v, joint.w, along), long, wind, guards)
	joint.v, joint.w = M.aim(joint.v, joint.w, along, aim)
end

local function guardsOf(part, world)
	local out = {}
	for _, index in ipairs(part.guards) do
		table.insert(out, world[index].place)
	end
	return out
end

function M.putBase(model, root)
	write(Model.base_mtx(model), root.v, root.w, root.place, root.scale)
end

function M.worldOf(about, pose, root, sway, wind)
	local world = { [0] = root }
	for index, joint in ipairs(about.joints) do
		world[index] = attach(world[joint.parent], pose[index])
		if sway[index] then
			swing(sway[index], world[index], pose[index], pose, wind, guardsOf(sway[index], world))
		end
	end
	return world
end

return M
