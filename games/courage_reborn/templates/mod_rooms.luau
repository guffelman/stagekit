--!nocheck
local Memory = require("stagekit_memory")
local Meshes = require("stagekit_meshes")
local Mixin = require("Augment.Mixin")

local UPDATE_ROOM, DELETE_ROOM = "_ZL12daBg_ExecuteP6daBg_c", "_ZL11daBg_DeleteP6daBg_c"
local MOST_MODELS = 6
local BYTES_A_STEP = 500000
local PARTS = Memory.offsetIn("daBg_c", "mBgParts")
local PART_SIZE = (Memory.offsetIn("daBg_c", "mpBgW") - PARTS) / MOST_MODELS

local BOX, BOX_NUMBERS = Memory.offsetIn("J3DShape", "mMin"), 6
local OUT_OF_SIGHT = -1e8

local waiting = {}

local function tuckAway(mesh)
	local box = {}
	for number = 0, BOX_NUMBERS - 1 do
		table.insert(box, Mixin.read(mesh, BOX + number * 4, "f32"))
		Mixin.write(mesh, BOX + number * 4, "f32", OUT_OF_SIGHT)
	end
	return { mesh = mesh, box = box }
end

local function bringBack(piece)
	for number, value in ipairs(piece.box) do
		Mixin.write(piece.mesh, BOX + (number - 1) * 4, "f32", value)
	end
end

local function piecesOf(room)
	local out = {}
	for part = 0, MOST_MODELS - 1 do
		local model = Memory.follow(room, PARTS + part * PART_SIZE)
		if model then
			for _, mesh in ipairs(Meshes.of(model)) do
				table.insert(out, tuckAway(mesh))
			end
		end
	end
	return out
end

local function reveal(room)
	local key = Memory.addressOf(room)
	waiting[key] = waiting[key] or piecesOf(room)
	local left, budget = waiting[key], BYTES_A_STEP
	while #left > 0 and budget > 0 do
		local piece = table.remove(left)
		bringBack(piece)
		budget -= Meshes.bytes(piece.mesh)
	end
end

return {
	start = function(owner)
		Mixin.register(UPDATE_ROOM, "before", function()
			reveal(Mixin.arg(0, "ptr"))
		end, 0, owner)
		Mixin.register(DELETE_ROOM, "before", function()
			waiting[Memory.addressOf(Mixin.arg(0, "ptr"))] = nil
		end, 0, owner)
	end,
}
