--!nocheck
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")

local HIDDEN, SHEER = 1, 4
local MODEL = Memory.offsetIn("J3DModel", "mModelData")
local TABLE = Memory.offsetIn("J3DModelData", "mShapeTable")
local COUNT = TABLE + Memory.offsetIn("J3DShapeTable", "mShapeNum")
local LIST = TABLE + Memory.offsetIn("J3DShapeTable", "mShapeNodePointer")
local MATERIAL = Memory.offsetIn("J3DShape", "mMaterial")
local FLAGS = Memory.offsetIn("J3DShape", "mFlags")
local PIECES = Memory.offsetIn("J3DShape", "mMtxGroupNum")
local DRAWS = Memory.offsetIn("J3DShape", "mShapeDraw")
local COLORS = Memory.offsetIn("J3DMaterial", "mColorBlock")
local AMOUNT = Memory.offsetIn("J3DColorBlockLightOff", "mMatColor") + 4
local MODE = Memory.offsetIn("J3DMaterial", "mMaterialMode")
local SIZE = Memory.offsetIn("J3DShapeDraw", "mDisplayListSize")

local Meshes = {}

function Meshes.of(model)
	local data = Memory.follow(model, MODEL)
	local list, out = Memory.follow(data, LIST), {}
	for index = 0, Mixin.read(data, COUNT, "u16") - 1 do
		table.insert(out, Memory.follow(list, index * 8))
	end
	return out
end

function Meshes.isSheer(mesh)
	return Mixin.read(Memory.follow(mesh, MATERIAL), MODE, "u32") == SHEER
end

function Meshes.setAmount(mesh, amount)
	local colors = Memory.follow(Memory.follow(mesh, MATERIAL), COLORS)
	Mixin.write(colors, AMOUNT, "u8", math.round(math.clamp(amount, 0, 1) * 255))
end

function Meshes.bytes(mesh)
	local draws, total = Memory.follow(mesh, DRAWS), 0
	for index = 0, Mixin.read(mesh, PIECES, "u16") - 1 do
		total += Mixin.read(Memory.follow(draws, index * 8), SIZE, "u32")
	end
	return total
end

function Meshes.show(mesh, isShown)
	local flags = Mixin.read(mesh, FLAGS, "u32")
	Mixin.write(mesh, FLAGS, "u32", if isShown then bit32.band(flags, bit32.bnot(HIDDEN)) else bit32.bor(flags, HIDDEN))
end

return Meshes
