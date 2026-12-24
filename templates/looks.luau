--!nocheck
local ActorClass = require("Courage.ActorClass")
local Mixin = require("Augment.Mixin")
local Model = require("Courage.Model")
local Net = require("Petrichor.Net")
local Player = require("Courage.Player")
local Memory = require("stagekit_memory")

local LOOKS_EVERY = 2
local MESSAGE_BYTES = 9000
local LOOK_HEAD, BONE_SIZE, ARCHIVE_NAME = 48, 48, 16
local CALCULATES_MODEL = { "mDoExt_modelUpdateDL", "mDoExt_modelUpdate" }
local PLACE = Memory.offsetIn("fopAc_ac_c", "current")
local BODY = {
	data = Memory.offsetIn("J3DModel", "mModelData"),
	matrices = Memory.offsetIn("J3DModel", "mMtxBuffer"),
	count = Memory.offsetIn("J3DModelData", "mJointTree") + Memory.offsetIn("J3DJointTree", "mJointNum"),
	bones = Memory.offsetIn("J3DMtxBuffer", "mpAnmMtx"),
}

local M = {}
local socket, key = nil, nil
local pending = { data = buffer.create(MESSAGE_BYTES), size = 0, frame = 0 }
local sources = {}
local drawing = nil
local listening = false

local function sourceOf(model)
	local address = Mixin.read(model, BODY.data, "u64")
	if sources[address] == nil then
		local archive, entry = Model.res_of(model)
		sources[address] = archive and { archive = archive, entry = entry } or false
	end
	return sources[address]
end

local function flush()
	if pending.size > #key then
		Net.udp_send_data(socket, buffer.readstring(pending.data, 0, pending.size))
		pending.size = #key
	end
end

local function addLook(model)
	local source = sourceOf(model)
	local bones = Memory.follow(Memory.follow(model, BODY.matrices), BODY.bones)
	local joints = Mixin.read(Memory.follow(model, BODY.data), BODY.count, "u16")
	local size = LOOK_HEAD + joints * BONE_SIZE
	if not source or not bones or #key + size > MESSAGE_BYTES then
		return
	end
	if pending.size + size > MESSAGE_BYTES then
		flush()
	end
	local data, at = pending.data, pending.size
	local low, high = Model.shape_mask(model)
	buffer.writeu32(data, at, drawing.id)
	buffer.writeu32(data, at + 4, pending.frame)
	buffer.writeu32(data, at + 8, low)
	buffer.writeu32(data, at + 12, high)
	for axis = 0, 8, 4 do
		buffer.writef32(data, at + 16 + axis, Mixin.read(drawing.actor, PLACE + axis, "f32"))
	end
	buffer.writeu16(data, at + 28, joints)
	buffer.writeu16(data, at + 30, source.entry)
	buffer.fill(data, at + 32, 0, ARCHIVE_NAME)
	buffer.writestring(data, at + 32, source.archive, math.min(#source.archive, ARCHIVE_NAME - 1))
	at += LOOK_HEAD
	for cell = 0, joints * BONE_SIZE - 8, 8 do
		buffer.writef64(data, at + cell, Mixin.read(bones, cell, "f64"))
	end
	pending.size += size
end

local function beginDrawing()
	drawing = nil
	if listening then
		local actor = Mixin.arg(0, "ptr")
		local id = ActorClass.id_of(actor)
		if id and (actor == Player.actor() or (id + pending.frame) % LOOKS_EVERY == 0) then
			drawing = { actor = actor, id = id }
		end
	end
end

local function endDrawing()
	drawing = nil
end

local function noteModel()
	if drawing then
		addLook(Mixin.arg(0, "ptr"))
	end
end

function M.setup(mod, link, secret)
	socket, key, drawing, listening = link, secret, nil, false
	sources = {}
	buffer.writestring(pending.data, 0, key)
	pending.size = #key
	mod:before("fopAc_Draw", beginDrawing)
	mod:after("fopAc_Draw", endDrawing)
	mod:before("mDoExt_modelEntryDL", noteModel)
	for _, symbol in ipairs(CALCULATES_MODEL) do
		mod:after(symbol, noteModel)
	end
end

function M.listen(on)
	listening = on
end

function M.send()
	flush()
	pending.frame += 1
end

function M.forgetSources()
	sources = {}
end

return M
