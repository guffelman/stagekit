local Fields = require("stagekit_movement.fields")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")

local MODEL, DATA = Fields.of("J3DModel"), Fields.of("J3DModelData")
local TREE, JOINT = Fields.of("J3DJointTree"), Fields.of("J3DJoint")
local BUFFER = Fields.of("J3DMtxBuffer")
local NAME = "_ZNK10JUTNameTab7getNameEt"
local LONGEST_NAME = 48

local at = Fields.pointer
local M = {}

function M.bones(model)
	return at(at(model, MODEL.mMtxBuffer), BUFFER.mpAnmMtx)
end

function M.read(model)
	local data = at(model, MODEL.mModelData)
	local tree = DATA.mJointTree
	local names = at(data, tree + TREE.mJointName)
	local joints = {}
	local function walk(joint, parent)
		while joint do
			local index = Native.read(joint, JOINT.mJntNo, "u16")
			local name = Mixin.call(NAME, { "ptr", "u16" }, { names, index })
			joints[index] = { parent = parent, name = Native.readStr(name, 0, LONGEST_NAME) }
			walk(at(joint, JOINT.mChild), index)
			joint = at(joint, JOINT.mYounger)
		end
	end
	walk(at(data, tree + TREE.mRootNode), -1)
	return { count = Native.read(data, tree + TREE.mJointNum, "u16"), joints = joints }
end

return M
