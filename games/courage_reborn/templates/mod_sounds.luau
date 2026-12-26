--!nocheck
local Assets = require("Courage.Assets")
local Audio = require("Courage.Audio")
local Json = require("Petrichor.Json")
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Sounds = require("stagekit_sounds")
local Storage = require("Petrichor.Storage")

local CARRIERS = { 0x8003B, 0x8003C, 0x8003D, 0x8003E }
local MIX = "JAISe_JAISeCategoryMgr_mixOut_"
local SET_PAN, NO_HANDLE = "PC_SetPCMPan", -1
local QUIET = 1 / 4096
local PAUSED, HAS_LIFE = 2, 2

local NUMBER = Memory.offsetIn("JAISound", "soundID_")
local STEPS = Memory.offsetIn("JAISound", "count_")
local STATE = Memory.offsetIn("JAISound", "status_")
local VOLUME = Memory.offsetIn("JAISound", "params_")
local IN_WORLD = Memory.offsetIn("JAISound", "audible_")
local CHANNEL = Memory.offsetIn("Z2Audible", "mChannel")
local FLAT = Memory.offsetIn("JAISe", "inner_") + 8
local PAN = Memory.offsetIn("JASSoundParams", "mPan")

local files = Json.decode(Storage.asset("sounds.json"))
local waiting, heard = {}, {}
local frame, carrier = 0, 0

local function flag(sound, offset, bit)
	return bit32.btest(Mixin.read(sound, STATE + offset, "u8"), bit)
end

local function heardAt(sound)
	local world = Memory.follow(sound, IN_WORLD)
	local from, offset = world or sound, if world then CHANNEL else FLAT
	return Mixin.read(from, offset, "f32") / QUIET, Mixin.read(from, offset + PAN, "f32")
end

local function fileFor(sound, number, steps)
	local own = if steps <= 1 then waiting[number] else nil
	if own then
		waiting[number] = nil
		return own, 1
	end
	return files.game[tostring(number)], Mixin.read(sound, VOLUME, "f32")
end

local function replace(sound)
	local number, steps = Mixin.read(sound, NUMBER, "u32"), Mixin.read(sound, STEPS, "i32")
	local own = heard[tostring(sound)]
	if own and own.number == number and own.steps <= steps then
		own.steps = steps
		return
	end
	if own and own.repeats and own.handle then
		Audio.stop(own.handle)
	end
	local file, volume = fileFor(sound, number, steps)
	heard[tostring(sound)] = file and { number = number, steps = steps, file = file, repeats = flag(sound, 1, HAS_LIFE) }
	if file then
		Mixin.write(sound, VOLUME, "f32", volume * QUIET)
	end
end

local function play(sound)
	local own = heard[tostring(sound)]
	if own == nil or own.steps == 0 then
		return
	end
	local volume, pan = heardAt(sound)
	if own.repeats and flag(sound, 0, PAUSED) then
		volume = 0
	end
	own.frame = frame
	own.handle = own.handle or Audio.play(Assets.path(own.file), volume, own.repeats) or NO_HANDLE
	Audio.set_volume(own.handle, volume)
	Mixin.call(SET_PAN, { "i32", "f32" }, { own.handle, pan })
end

local function stopGone()
	for _, own in pairs(heard) do
		if own.repeats and own.handle and own.frame ~= frame then
			Audio.stop(own.handle)
			own.handle = nil
		end
	end
	frame += 1
end

local function numberOf(sound)
	if tonumber(sound) then
		return tonumber(sound)
	end
	local file = files.own[sound] or error("the mod has no sound " .. tostring(sound), 0)
	carrier = carrier % #CARRIERS + 1
	waiting[CARRIERS[carrier]] = file
	return CARRIERS[carrier]
end

return {
	start = function(owner)
		Sounds.setup(owner)
		Sounds.setNames(numberOf)
		if next(files.game) == nil and next(files.own) == nil then
			return
		end
		Mixin.register(MIX, "before", function(ctx)
			replace(ctx.self)
		end, 0, owner)
		Mixin.register(MIX, "after", function(ctx)
			play(ctx.self)
		end, 0, owner)
		Mixin.register("Z2SoundMgr_framework", "after", stopGone, 0, owner)
	end,
	play = Sounds.play,
}
