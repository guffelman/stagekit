--!nocheck
local ActorClass = require("Courage.ActorClass")
local Camera = require("Courage.Camera")
local Hook = require("Augment.Hook")
local Mixin = require("Augment.Mixin")
local Player = require("Courage.Player")
local Save = require("Courage.Save")
local World = require("Courage.World")
local ActorList = require("stagekit_actor_list")
local Freeze = require("stagekit_freeze")
local Memory = require("stagekit_memory")
local PlayerSave = require("stagekit_player")
local Profile = require("stagekit_profile")
local Record = require("stagekit_record")

local DETAILS_EVERY = 15
local ACTORS_IN_A_MESSAGE = 40
local EVENT_BYTES, SWITCHES = 256, 240
local PLACE = Memory.offsetIn("fopAc_ac_c", "current")
local TURN = Memory.offsetIn("fopAc_ac_c", "shape_angle")

local M = {}
local send = nil
local sent = 0
local described = {}
local last = {}

function M.setup(sendMessage)
	send = sendMessage
end

function M.forgetActors()
	described = {}
end

function M.repeatAll()
	last = {}
end

local function sendChanged(kind, message, words)
	if last[kind] ~= words then
		last[kind] = words
		send(kind, message)
	end
end

local function movementOf(actor, id)
	return {
		id,
		Mixin.read(actor, PLACE, "f32"), Mixin.read(actor, PLACE + 4, "f32"), Mixin.read(actor, PLACE + 8, "f32"),
		Mixin.read(actor, TURN, "i16"), Mixin.read(actor, TURN + 2, "i16"), Mixin.read(actor, TURN + 4, "i16"),
	}
end

local function describe(actor, id)
	local at = Hook.View("fopAc_ac_c", actor)
	local home, size = at.home.pos, at.scale
	return table.move({
		ActorList.nameOf(actor), at.parameters, at.setID, at.current.roomNo,
		home.x, home.y, home.z, size.x, size.y, size.z,
	}, 1, 10, 8, movementOf(actor, id))
end

function M.actors()
	local all = {}
	sent += 1
	ActorList.each(function(actor)
		local id = ActorClass.id_of(actor)
		if id then
			local isDue = described[id] == nil or (id + sent) % DETAILS_EVERY == 0
			all[#all + 1] = isDue and describe(actor, id) or movementOf(actor, id)
			described[id] = true
		end
	end)
	local parts = math.max(1, math.ceil(#all / ACTORS_IN_A_MESSAGE))
	for part = 1, parts do
		local first = (part - 1) * ACTORS_IN_A_MESSAGE + 1
		local list = table.move(all, first, first + ACTORS_IN_A_MESSAGE - 1, 1, {})
		send("actors", { list = list, part = part, parts = parts, number = sent })
	end
end

function M.state()
	local link = Player.actor()
	local state = {
		stage = World.current_stage(), room = World.current_room(), layer = World.current_layer(),
		frozen = Freeze.isOn(), reason = Freeze.reason(), profiling = Profile.isOn(), recording = Record.isOn(),
	}
	if link then
		local at = Hook.View("fopAc_ac_c", link)
		state.link = { at.current.pos.x, at.current.pos.y, at.current.pos.z, at.shape_angle.y }
		state.linkId = ActorClass.id_of(link)
		state.time = Memory.game().mSavedata.mPlayer.mPlayerStatusB.mTime
	end
	local camera = Camera.state()
	if camera then
		state.eye, state.target, state.fovy = Memory.array(camera.eye), Memory.array(camera.target), camera.fovy
	end
	send("state", state)
end

function M.flags()
	local bits = Save.event_bits()
	local save = Memory.save()
	local events, switches, room = {}, {}, World.current_room()
	for at = 0, EVENT_BYTES - 1, 2 do
		events[#events + 1] = Mixin.read(bits, at, "u16")
	end
	for first = 0, SWITCHES - 1, 16 do
		local word = 0
		for bit = 0, 15 do
			if Mixin.call(Memory.IS_SWITCH, { "u64", "i32", "i32" }, { save, first + bit, room }) ~= 0 then
				word = bit32.bor(word, bit32.lshift(1, bit))
			end
		end
		switches[#switches + 1] = word
	end
	local now = table.concat(events, " ") .. "/" .. table.concat(switches, " ") .. "/" .. room
	sendChanged("flags", { events = events, switches = switches, room = room }, now)
end

function M.player()
	sendChanged("player", PlayerSave.read())
end

return M
