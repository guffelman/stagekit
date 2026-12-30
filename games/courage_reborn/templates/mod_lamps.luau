--!nocheck
local Clock = require("stagekit_clock")
local Fires = require("stagekit_fires")
local Json = require("Petrichor.Json")
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Player = require("Courage.Player")
local Shaders = require("Courage.Shaders")
local Storage = require("Petrichor.Storage")
local World = require("Courage.World")

local UPDATE_SKY = "dScnKy_env_light_c_exeKankyo"
local UPDATE_ROOM, DELETE_ROOM = "_ZL12daBg_ExecuteP6daBg_c", "_ZL11daBg_DeleteP6daBg_c"
local FIND_ROOM = "_ZN20dStage_roomControl_c15getStatusRoomDtEi"
local SLOTS = @slots@
local FADE = @fade@
local BRIGHTEST = @brightest@
local ALWAYS = 255
local TOGETHER = 130
local FLAME_VERTEX = [==[
@flameVertex@]==]
local FLAME_PIXEL = [==[
@flamePixel@]==]
local LAMP_SIZE, SHAPE, LOOK = 0x20, 0x0C, 0x1C
local ROOM_PATTERNS, PATTERN_SIZE, PATTERN_PALETTES = 65, 12, 8
local PALETTE_SIZE, FIRST_COLOR = 0x34, 0x0F
local ROOM_MODELS = 6
local FLAME_RED, FLAME_GREEN, HALO_GREEN, FLAME_SIZE = 253, 141, 147, 2
local DARKEST, SECOND = 0.16, 30
local FOG = { { at = 0x21, kind = "u8", dark = 0 }, { at = 0x22, kind = "u8", dark = 0 }, { at = 0x23, kind = "u8", dark = 0 }, { at = 0x24, kind = "f32", dark = -300 }, { at = 0x28, kind = "f32", dark = 1500 } }
local ROOM = {
	parts = Memory.offsetIn("daBg_c", "mBgParts"),
	model = Memory.offsetIn("J3DModel", "mModelData"),
	vertices = Memory.offsetIn("J3DModelData", "mVertexData"),
	count = Memory.offsetIn("J3DVertexData", "mColNum"),
	colors = Memory.offsetIn("J3DVertexData", "mVtxColorArray"),
}
ROOM.size = (Memory.offsetIn("daBg_c", "mpBgW") - ROOM.parts) / ROOM_MODELS
local LAMPS = Memory.offsetIn("dStage_roomDt_c", "mLightVecInfo")
local SKY = {
	palettes = Memory.offsetIn("dScnKy_env_light_c", "stage_palette_info"),
	patterns = Memory.offsetIn("dScnKy_env_light_c", "stage_pselect_info"),
	rooms = Memory.offsetIn("dScnKy_env_light_c", "stage_envr_info"),
}

local stages = Json.decode(Storage.asset("lamps.json"))

local clock = 0
local fires = { now = 1, goal = 1, pace = 1 }
local roomFlames, shades = {}, {}

local function isBeside(near, place)
	for _, spot in ipairs(near) do
		if vector.magnitude(spot.place - place) < TOGETHER then
			return true
		end
	end
	return false
end

local function nearest(lamps, room, most)
	local link = vector.create(Player.get_position())
	local burning, near = {}, {}
	for _, lamp in ipairs(lamps) do
		if lamp.switch == ALWAYS or Memory.isSwitch(lamp.switch, room) then
			local place = vector.create(table.unpack(lamp.position))
			table.insert(burning, { lamp = lamp, place = place, away = vector.magnitude(place - link) })
		end
	end
	table.sort(burning, function(a, b)
		return a.away < b.away
	end)
	for _, spot in ipairs(burning) do
		if not isBeside(near, spot.place) then
			table.insert(near, spot)
			if #near > most then
				return near, spot.away
			end
		end
	end
	return near, math.huge
end

local function palettesOf(sky, room)
	local rooms, patterns = Memory.follow(sky, SKY.rooms), Memory.follow(sky, SKY.patterns)
	local found = {}
	for layer = 0, ROOM_PATTERNS - 1 do
		local pattern = Mixin.read(rooms, room * ROOM_PATTERNS + layer, "u8")
		for part = 0, PATTERN_PALETTES - 1 do
			found[Mixin.read(patterns, pattern * PATTERN_SIZE + part, "u8")] = true
		end
	end
	return found
end

local function place(lights, slot, lamp)
	local at = slot * LAMP_SIZE
	Memory.writePoint(lights, at, lamp.position)
	for index, value in ipairs(lamp.shape) do
		Mixin.write(lights, at + SHAPE + (index - 1) * 4, "f32", value)
	end
	for index, value in ipairs(lamp.look) do
		Mixin.write(lights, at + LOOK + index - 1, "u8", value)
	end
end

local function paint(sky, palettes, slot, color, share)
	local start = Memory.follow(sky, SKY.palettes)
	for palette in pairs(palettes) do
		for channel, value in ipairs(color) do
			local at = palette * PALETTE_SIZE + FIRST_COLOR + slot * 3 + channel - 1
			Mixin.write(start, at, "u8", math.min(255, math.floor(value * share)))
		end
	end
end

local function flicker(lamp)
	if lamp.flame == 0 then
		return 1
	end
	local seed = lamp.position[1] * 0.37 + lamp.position[3] * 0.11
	return 0.9 + 0.3 * math.noise(clock * 0.13, seed) + 0.16 * math.noise(clock * 0.41, seed)
end

local function balance(near, edge, most)
	local glow = 0
	for index = 1, math.min(most, #near) do
		local spot = near[index]
		spot.share = math.clamp((edge - spot.away) / FADE, 0, 1)
		glow += spot.share * math.max(table.unpack(spot.lamp.color)) / 255 / (1 + (spot.away / spot.lamp.reach) ^ 2)
	end
	return math.min(1, BRIGHTEST / glow)
end

local function litHere()
	local room, stage = World.current_room(), stages[World.current_stage()]
	return stage and Player.get_position() and stage[tostring(room)], room
end

local function eachFlame(visit)
	local lit, room = litHere()
	for _, lamp in ipairs(lit and lit.lamps or {}) do
		if lamp.flame ~= 0 and fires.now > 0 and (lamp.switch == ALWAYS or Memory.isSwitch(lamp.switch, room)) then
			visit(vector.create(table.unpack(lamp.position)))
		end
	end
end

local function setFires(share, seconds)
	fires.goal = share
	fires.pace = math.abs(share - fires.now) / math.max(1, (seconds or 0) * SECOND)
end

local function burn()
	local left = fires.goal - fires.now
	fires.now += math.clamp(left, -fires.pace, fires.pace)
end

local function fade(start, at, kind, dark)
	local value, known = Mixin.read(start, at, kind), shades[at]
	if known == nil or known.shown ~= value then
		known = { full = value }
		shades[at] = known
	end
	local mixed = dark + (known.full - dark) * fires.now
	Mixin.write(start, at, kind, if kind == "u8" then math.floor(mixed) else mixed)
	known.shown = Mixin.read(start, at, kind)
end

local function shade(sky, palettes)
	local start = Memory.follow(sky, SKY.palettes)
	for palette in pairs(palettes) do
		local first = palette * PALETTE_SIZE
		for at = first, first + FIRST_COLOR - 1 do
			local known = shades[at]
			fade(start, at, "u8", if known then known.full * DARKEST else 0)
		end
		for _, part in ipairs(FOG) do
			fade(start, first + part.at, part.kind, part.dark)
		end
	end
end

local function flamesOf(colors, count)
	local found = {}
	for at = 0, (count - 1) * 4, 4 do
		if Mixin.read(colors, at, "u8") == FLAME_RED then
			local green = Mixin.read(colors, at + 1, "u8")
			if green == FLAME_GREEN or green == HALO_GREEN then
				table.insert(found, { at = at + FLAME_SIZE, size = Mixin.read(colors, at + FLAME_SIZE, "u8") })
			end
		end
	end
	return found
end

local function flamesIn(room)
	local found = {}
	for part = 0, ROOM_MODELS - 1 do
		local model = Memory.follow(room, ROOM.parts + part * ROOM.size)
		local data = model and Memory.follow(model, ROOM.model)
		local colors = data and Memory.follow(data, ROOM.vertices + ROOM.colors)
		if colors then
			table.insert(found, { colors = colors, flames = flamesOf(colors, Mixin.read(data, ROOM.vertices + ROOM.count, "u32")) })
		end
	end
	return { models = found, shown = 1 }
end

local function dimFlames(room)
	local key = Memory.addressOf(room)
	if roomFlames[key] == nil and fires.now == 1 then
		return
	end
	roomFlames[key] = roomFlames[key] or flamesIn(room)
	local known = roomFlames[key]
	if known.shown == fires.now then
		return
	end
	known.shown = fires.now
	for _, model in ipairs(known.models) do
		for _, flame in ipairs(model.flames) do
			Mixin.write(model.colors, flame.at, "u8", math.floor(flame.size * fires.now))
		end
	end
end

local function update(sky)
	clock += Clock.step
	burn()
	local lit, room = litHere()
	if not lit then
		return
	end
	local lights = Memory.follow(Mixin.call(FIND_ROOM, { "u64", "i32" }, { 0, room }), LAMPS)
	if lights == nil then
		return
	end
	local most = SLOTS - lit.first
	local near, edge = nearest(lit.lamps, room, most)
	local palettes = palettesOf(sky, room)
	if fires.now < 1 or next(shades) then
		shade(sky, palettes)
	end
	local share = balance(near, edge, most) * lit.share * fires.now
	for index = 1, most do
		local slot, spot = lit.first + index - 1, near[index]
		if spot then
			place(lights, slot, spot.lamp)
			paint(sky, palettes, slot, spot.lamp.color, spot.share * share * flicker(spot.lamp))
		else
			paint(sky, palettes, slot, { 0, 0, 0 }, 0)
		end
	end
end

return {
	setFires = setFires,
	start = function(owner)
		Fires.addSource(eachFlame)
		Shaders.register_vertex(owner .. " flame shape", FLAME_VERTEX)
		Shaders.register_fragment(owner .. " flame color", FLAME_PIXEL)
		Shaders.apply()
		Mixin.register(UPDATE_SKY, "before", function(ctx)
			update(ctx.self)
		end, 0, owner)
		Mixin.register(UPDATE_ROOM, "before", function()
			dimFlames(Mixin.arg(0, "ptr"))
		end, 0, owner)
		Mixin.register(DELETE_ROOM, "before", function()
			roomFlames[Memory.addressOf(Mixin.arg(0, "ptr"))] = nil
		end, 0, owner)
	end,
}
