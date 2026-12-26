--!nocheck
local Json = require("Petrichor.Json")
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Storage = require("Petrichor.Storage")
local World = require("Courage.World")

local LIGHT_ACTOR = "_ZN18dScnKy_env_light_c16settingTevStructEiP4cXyzP12dKy_tevstr_c"
local PEOPLE = { [0] = true, [2] = true, [3] = true, [9] = true, [10] = true }
local CARRIED, SCENERY, ROOMS, AFTER_ROOMS = 8, 16, 32, 64
local PLANTS = { "_ZN15dGrass_packet_c4drawEv", "_ZN16dFlower_packet_c4drawEv" }
local LAMPS, COLOR = 6, 0x18
local ROW = 7
local WIDE = 100000
local TALLEST = 420
local CHEST = 60
local DIMMEST = 0.12
local BRIGHTEST, KNEE = 58, 4

local AMBIENT = Memory.offsetIn("dKy_tevstr_c", "AmbCol")
local LIGHTS = Memory.offsetIn("dKy_tevstr_c", "mLights")
local LIGHT_SIZE = (Memory.offsetIn("dKy_tevstr_c", "field_0x32c") - LIGHTS) / LAMPS

local stages = Json.decode(Storage.asset("light_probes.json"))
local grids, roomLooks, kept = {}, {}, {}

local function gridOf(room)
	local cells, rows = {}, room.probes
	for at = 1, #rows, ROW do
		local key = math.floor(rows[at] / room.spacing) * WIDE + math.floor(rows[at + 2] / room.spacing)
		cells[key] = cells[key] or {}
		table.insert(cells[key], {
			height = rows[at + 1],
			light = vector.create(rows[at + 3], rows[at + 4], rows[at + 5]),
			lamps = rows[at + 6],
		})
	end
	return { cells = cells, spacing = room.spacing, shade = vector.create(table.unpack(room.shade)), ambient = room.ambient, ground = room.ground, x = rows[1] % room.spacing, z = rows[3] % room.spacing }
end

local function gridHere()
	local rooms = stages[World.current_stage()]
	local room = rooms and rooms[tostring(World.current_room())]
	if room and grids[room] == nil then
		grids[room] = gridOf(room)
	end
	return room and grids[room]
end

local function nearest(cell, height)
	local best, away = nil, TALLEST
	for _, probe in cell or {} do
		local apart = math.abs(probe.height - height)
		if apart < away then
			best, away = probe, apart
		end
	end
	return best
end

local function lightAt(grid, x, y, z)
	local across, along = (x - grid.x) / grid.spacing, (z - grid.z) / grid.spacing
	local column, row = math.floor(across), math.floor(along)
	local light, lamps, total = vector.zero, 0, 0
	for corner = 0, 3 do
		local right, down = corner % 2, corner // 2
		local probe = nearest(grid.cells[(column + right) * WIDE + row + down], y)
		if probe then
			local share = math.abs(1 - right - (across - column)) * math.abs(1 - down - (along - row))
			light += probe.light * share
			lamps += probe.lamps * share
			total += share
		end
	end
	if total > 0 then
		return light / total, lamps / total
	end
	return grid.shade, 1
end

local function ambientOf(look)
	return vector.create(Mixin.read(look, AMBIENT, "s16"), Mixin.read(look, AMBIENT + 2, "s16"), Mixin.read(look, AMBIENT + 4, "s16"))
end

local function writeAmbient(look, color)
	for index, value in { color.x, color.y, color.z } do
		Mixin.write(look, AMBIENT + (index - 1) * 2, "s16", math.floor(value + 0.5))
	end
end

local function peak(color)
	return math.max(color.x, color.y, color.z)
end

local function shade(look, light, own)
	local color = light * ambientOf(look)
	local most = math.max(BRIGHTEST, own)
	color *= (1 + (peak(color) / most) ^ KNEE) ^ (-1 / KNEE)
	writeAmbient(look, color)
end

local function dim(look, share)
	for lamp = 0, LAMPS - 1 do
		local at = LIGHTS + lamp * LIGHT_SIZE + COLOR
		for index = at, at + 2 do
			Mixin.write(look, index, "u8", math.min(255, math.floor(Mixin.read(look, index, "u8") * share)))
		end
	end
end

local function lightActor()
	local kind, isPlaced = Mixin.arg(0, "i32"), Mixin.arg(1, "u64") ~= 0
	local isScenery = kind >= SCENERY and (isPlaced or kind < ROOMS or kind >= AFTER_ROOMS)
	if kind >= ROOMS and not isScenery then
		roomLooks[Mixin.arg(2, "u64")] = Mixin.arg(2, "ptr")
	end
	if not (isScenery or kind == CARRIED or PEOPLE[kind]) then
		return
	end
	local grid = gridHere()
	if not grid then
		return
	end
	local light, lamps = grid.shade, 1
	if isPlaced then
		local place = Mixin.arg(1, "ptr")
		light, lamps = lightAt(grid, Mixin.read(place, 0, "f32"), Mixin.read(place, 4, "f32") + CHEST, Mixin.read(place, 8, "f32"))
	end
	local look = Mixin.arg(2, "ptr")
	if PEOPLE[kind] then
		shade(look, light / grid.shade, peak(ambientOf(look)))
	else
		shade(look, light / grid.ambient, peak(grid.shade) * 255)
	end
	dim(look, math.max(DIMMEST, lamps) / (if isScenery then grid.ground else 1))
end

local function shadePlants()
	local grid = gridHere()
	for _, look in if grid then roomLooks else {} do
		kept[look] = ambientOf(look)
		writeAmbient(look, kept[look] * grid.shade / grid.ambient)
	end
end

local function restoreRooms()
	for look, color in kept do
		writeAmbient(look, color)
	end
	table.clear(kept)
end

return {
	start = function(owner)
		for _, draw in PLANTS do
			Mixin.register(draw, "before", shadePlants, 0, owner)
			Mixin.register(draw, "after", restoreRooms, 0, owner)
		end
		Mixin.register(LIGHT_ACTOR, "after", lightActor, 0, owner)
	end,
}
