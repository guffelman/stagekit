local Check = require("stagekit_movement.check")
local Fields = require("stagekit_movement.fields")
local Native = require("Augment.Native")
local Skeleton = require("stagekit_movement.body.skeleton")

local MORF, MODEL = Fields.of("mDoExt_McaMorfSO"), Fields.of("J3DModel")
local INFO, SPHERE = Fields.of("dCcU_AtInfo"), Fields.of("dCcD_Sph")
local TARGET, HIT = Fields.of("dCcD_GObjTg"), Fields.of("cCcD_ObjTg")
local SPHERE_SIZE, STRUCK, MATRIX = 440, 1, 48
local FORMS = {
	kind = "number", struct = "string", poses = "string", hurts = "string", leaves = "string", fields = "table",
	spheres = "number", weapon = "number", root = "number", head = "number", hips = "number", chest = "number",
	actions = "table", flesh = "table",
}
local OPTIONAL = { weapon = true }

local Foe = {}
Foe.__index = Foe

function Foe.new(where, given)
	local foe = Check.options(where, "an enemy", given, FORMS, {})
	for name in FORMS do
		if foe[name] == nil and not OPTIONAL[name] then
			Check.blame(where, `an enemy needs {name}`)
		end
	end
	local known = Fields.of(foe.struct)
	foe.at = {}
	for name, field in foe.fields do
		foe.at[name] = known[field] or Check.blame(where, `{foe.struct} has no {field}`)
	end
	foe.collision = foe.at.collision
	return setmetatable(foe, Foe)
end

function Foe:model(actor)
	return Fields.pointer(Fields.pointer(actor, self.at.body), MORF.mpModel)
end

function Foe:act(actor, name)
	local action = self.actions[name]
	Native.write(actor, self.at.action, "i32", action[1])
	Native.write(actor, self.at.mode, "i32", action[2])
end

function Foe:down(actor)
	local action = Native.read(actor, self.at.action, "i32")
	return action == self.actions.dead
		or action == self.actions.thrown[1] and Native.read(actor, self.at.mode, "i32") < self.actions.standing
end

function Foe:shield(actor, ticks)
	Native.write(actor, self.at.untouchable, "f32", ticks)
end

function Foe:hitFrom(actor)
	return Native.read(actor, self.at.attack + INFO.mHitDirection + 2, "i16")
end

function Foe:expose(actor)
	for index = 0, self.spheres - 1 do
		local flags = self.at.spheres + index * SPHERE_SIZE + SPHERE.mObjTg + HIT.mSPrm
		Native.write(actor, flags, "u32", bit32.bor(Native.read(actor, flags, "u32"), STRUCK))
	end
end

function Foe:struckAt(actor)
	for index = 0, self.spheres - 1 do
		local sphere = self.at.spheres + index * SPHERE_SIZE
		if bit32.btest(Native.read(actor, sphere + SPHERE.mObjTg + HIT.mRPrm, "u32"), STRUCK) then
			return Fields.point(actor, sphere + SPHERE.mGObjTg + TARGET.mHitPos)
		end
	end
	return nil
end

function Foe:arm(actor, model)
	local weapon = self.weapon and Fields.pointer(actor, self.at.weapon)
	if not weapon then
		return
	end
	local bones = Skeleton.bones(model)
	for at = 0, MATRIX - 4, 4 do
		Native.write(weapon, MODEL.mBaseTransformMtx + at, "f32", Native.read(bones, self.weapon * MATRIX + at, "f32"))
	end
end

return Foe
