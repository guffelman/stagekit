--!nocheck
local Camera = require("Courage.Camera")
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Strands = require("stagekit_strands")

local WEIGHS = "_ZN8J3DModel21calcWeightEnvelopeMtxEv"
local DATA = Memory.offsetIn("J3DModel", "mModelData")
local MATRICES = Memory.offsetIn("J3DModel", "mMtxBuffer")
local BONES = Memory.offsetIn("J3DMtxBuffer", "mpAnmMtx")
local TREE = Memory.offsetIn("J3DModelData", "mJointTree")
local ROOT = TREE + Memory.offsetIn("J3DJointTree", "mRootNode")
local NAMES = TREE + Memory.offsetIn("J3DJointTree", "mJointName")
local NAME_TABLE = Memory.offsetIn("JUTNameTab", "mNameTable")
local NUMBER = Memory.offsetIn("J3DJoint", "mJntNo")
local CHILD, YOUNGER = Memory.offsetIn("J3DJoint", "mChild"), Memory.offsetIn("J3DJoint", "mYounger")
local MATRIX, NAME_ENTRY, LONGEST_NAME = 48, 4, 32
local LEAF, SHORTEST = 14, 0.5
local AGAIN, FORGETS = 0.02, 0.5
local FAR = 3500
local GUST_PACE = 0.7
local KINDS = {
	hair = { look = Strands.HAIR, names = { "^hair", "^osage", "^kami" } },
	clothes = { look = Strands.CLOTH, names = { "skirt", "^mant" } },
	tails = { look = Strands.HAIR, names = { "tail%d" } },
}

local SoftBones = {}
SoftBones.__index = SoftBones

local function nameOf(names, index)
	local at = Mixin.read(names, NAME_ENTRY + index * NAME_ENTRY + 2, "u16")
	local letters = {}
	for offset = at, at + LONGEST_NAME do
		local letter = Mixin.read(names, offset, "u8")
		if letter == 0 then
			break
		end
		table.insert(letters, string.char(letter))
	end
	return string.lower(table.concat(letters))
end

function SoftBones.start(options, owner)
	local self = setmetatable({ options = options, rigs = {}, bodies = {} }, SoftBones)
	Mixin.register(WEIGHS, "before", function(ctx)
		self:bend(ctx.self)
	end, 0, owner)
	return self
end

function SoftBones:kindOf(name)
	for kind, about in pairs(KINDS) do
		for _, pattern in ipairs(about.names) do
			if self.options[kind] and string.find(name, pattern) then
				return about.look
			end
		end
	end
	return nil
end

function SoftBones:collect(names, joint, parent, out)
	while joint do
		local index = Mixin.read(joint, NUMBER, "u16")
		local above = out[parent]
		local look = self:kindOf(nameOf(names, index))
		if look then
			local depth = if above then above.depth + 1 else 0
			local soft = { index = index, parent = parent, depth = depth, look = look }
			out[index] = soft
			table.insert(out.order, soft)
			if above then
				above.child = above.child or index
			end
		end
		local child = Memory.follow(joint, CHILD)
		if child then
			self:collect(names, child, index, out)
		end
		joint = Memory.follow(joint, YOUNGER)
	end
end

function SoftBones:rigOf(data)
	local address = Memory.addressOf(data)
	if self.rigs[address] == nil then
		local out = { order = {} }
		local names, root = Memory.follow(data, NAMES), Memory.follow(data, ROOT)
		local list = names and Memory.follow(names, NAME_TABLE)
		if list and root then
			self:collect(list, root, -1, out)
		end
		self.rigs[address] = if #out.order > 0 then out.order else false
	end
	return self.rigs[address]
end

local function readCells(bones, index)
	local at, cells = index * MATRIX, table.create(12)
	for cell = 0, 11 do
		cells[cell + 1] = Mixin.read(bones, at + cell * 4, "f32")
	end
	return cells
end

local function placeOf(cells)
	return vector.create(cells[4], cells[8], cells[12])
end

local function turned(turn, point)
	local side = vector.cross(turn.v, point) * 2
	return point + side * turn.w + vector.cross(turn.v, side)
end

local function turnBetween(from, to)
	local v, w = vector.cross(from, to), 1 + vector.dot(from, to)
	local size = math.sqrt(vector.dot(v, v) + w * w)
	return if size > 0.001 then { v = v / size, w = w / size } else { v = vector.zero, w = 1 }
end

local function joined(after, before)
	return {
		v = after.v * before.w + before.v * after.w + vector.cross(after.v, before.v),
		w = after.w * before.w - vector.dot(after.v, before.v),
	}
end

local function writeTurned(bones, index, cells, turn, place)
	local at = index * MATRIX
	for column = 1, 3 do
		local axis = turned(turn, vector.create(cells[column], cells[column + 4], cells[column + 8]))
		Mixin.write(bones, at + (column - 1) * 4, "f32", axis.x)
		Mixin.write(bones, at + (column + 3) * 4, "f32", axis.y)
		Mixin.write(bones, at + (column + 7) * 4, "f32", axis.z)
	end
	Mixin.write(bones, at + 12, "f32", place.x)
	Mixin.write(bones, at + 28, "f32", place.y)
	Mixin.write(bones, at + 44, "f32", place.z)
end

local function wayOf(bones, soft, cells)
	local own = placeOf(cells)
	local way = if soft.child then placeOf(readCells(bones, soft.child)) - own else vector.create(cells[1], cells[5], cells[9])
	local long = vector.magnitude(way)
	if long < 0.001 then
		return vector.create(0, -1, 0), LEAF
	end
	return way / long, if soft.child then math.max(long, SHORTEST) else LEAF
end

local function isFar(place)
	local camera = Camera.state()
	return camera == nil or vector.magnitude(place - vector.create(camera.eye.x, camera.eye.y, camera.eye.z)) > FAR
end

function SoftBones:bodyOf(model, rig, now)
	local address = Memory.addressOf(model)
	local body = self.bodies[address]
	if body == nil or body.rig ~= rig or now - body.seen > FORGETS then
		body = { rig = rig, seen = 0, strands = {} }
		for number, soft in ipairs(rig) do
			body.strands[soft.index] = Strands.new(soft.look, soft.depth, number * 1.7)
		end
		self.bodies[address] = body
	end
	return body
end

function SoftBones:bend(model)
	local data = Memory.follow(model, DATA)
	local rig = data and self:rigOf(data)
	if not rig then
		return
	end
	local bones = Memory.follow(Memory.follow(model, MATRICES), BONES)
	if isFar(placeOf(readCells(bones, rig[1].index))) then
		return
	end
	local now = os.clock()
	local body = self:bodyOf(model, rig, now)
	local moves = now - body.seen > AGAIN
	body.seen = if moves then now else body.seen
	local wind = vector.create(math.sin(now * GUST_PACE), 0, math.cos(now * GUST_PACE * 0.7)) * self.options.wind
	local done = {}
	for _, soft in ipairs(rig) do
		done[soft.index] = self:bendOne(bones, soft, body.strands[soft.index], done[soft.parent], moves, wind)
	end
end

function SoftBones:bendOne(bones, soft, strand, above, moves, wind)
	local cells = readCells(bones, soft.index)
	local from = placeOf(cells)
	local way, long = wayOf(bones, soft, cells)
	local place, before = from, { v = vector.zero, w = 1 }
	if above then
		place, before = above.place + turned(above.turn, from - above.from), above.turn
		way = turned(before, way)
	end
	local guard = if above then above.guard else placeOf(readCells(bones, math.max(soft.parent, 0)))
	local aim = if moves or strand.tip == nil then Strands.aim(strand, place, way, long, wind, { guard }) else Strands.hold(strand, place)
	local turn = joined(turnBetween(way, aim), before)
	writeTurned(bones, soft.index, cells, turn, place)
	return { turn = turn, from = from, place = place, guard = guard }
end

function SoftBones:forget()
	self.rigs, self.bodies = {}, {}
end

return SoftBones
