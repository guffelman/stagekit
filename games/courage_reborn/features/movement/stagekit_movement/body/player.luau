local Fields = require("stagekit_movement.fields")
local Motion = require("stagekit_movement.body.motion")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")
local Player = require("Courage.Player")
local Rig = require("stagekit_movement.body.rig")
local Tip = require("stagekit_movement.tip")

local FLESH = {
	center = { mass = 9, radius = 12, limit = 0, pinned = true },
	backbone1 = { mass = 8, radius = 11, limit = 0.45 },
	backbone2 = { mass = 9, radius = 12, limit = 0.4 },
	neck = { mass = 4, radius = 6, limit = 0.45 },
	head = { mass = 5, radius = 11, limit = 0.5 },
	shoulderL = { mass = 4, radius = 6, limit = 0.25 },
	armL1 = { mass = 3, radius = 5, limit = 0.7 },
	armL2 = { mass = 2, radius = 4, limit = 0.6 },
	shoulderR = { mass = 4, radius = 6, limit = 0.25 },
	armR1 = { mass = 3, radius = 5, limit = 0.7 },
	armR2 = { mass = 2, radius = 4, limit = 0.6 },
}
local SET_ITEMS = "_ZN9daAlink_c13setItemMatrixEi"
local TAKE_DAMAGE = "_ZN9daAlink_c14setDamagePointEiiii"
local GUARD = "_ZN9daAlink_c17procGuardSlipInitEiP12dCcD_GObjInf"

local LINK = Fields.of("daAlink_c")
local PLACE = Fields.of("fopAc_ac_c").current
local MODE_JUMP = 0x2
local CYLINDER = Fields.of("dCcD_Cyl")
local TARGET, HIT = Fields.of("dCcD_GObjTg"), Fields.of("cCcD_ObjTg")
local CYLINDERS, CYLINDER_SIZE = 3, 448
local STRUCK = 1
local LIGHT, HEAVY, GUARDED = 0.45, 0.8, 0.2
local SWORD_HAND = 10

local M = { clear = false }
local rig = nil
local hand, swing = nil, vector.zero

local function push(link, base, offset, strength)
	local target = offset + CYLINDER.mGObjTg
	local attacker = Fields.pointer(base, target + TARGET.mAc)
	if not rig or not attacker then
		return
	end
	local away = Fields.point(link, PLACE) - Fields.point(attacker, PLACE)
	away = vector.create(away.x, 0, away.z)
	if vector.magnitude(away) > 0 then
		rig:reel(Fields.point(base, target + TARGET.mHitPos), vector.normalize(away) * strength)
	end
end

local function pose(ctx)
	local model = if Player.facing().is_wolf then nil else Fields.pointer(ctx.self, LINK.mpLinkModel)
	local aloft = bit32.btest(Native.read(ctx.self, LINK.mModeFlg, "u32"), MODE_JUMP)
	if rig and (aloft or rig.model ~= model) then
		rig:release()
		rig, hand, swing = nil, nil, vector.zero
	end
	if model and not aloft then
		rig = rig or Rig.new(model, FLESH)
		if rig then
			Motion.update(ctx.self, rig)
			rig:step()
			if M.clear then
				Tip.lift(ctx.self, model)
			end
			local now = rig:joint(SWORD_HAND)
			swing = if hand then now - hand else vector.zero
			hand = now
		end
	end
end

local function hurt(ctx)
	local damage = Mixin.arg(0, "i32")
	if damage <= 0 then
		return
	end
	for index = 0, CYLINDERS - 1 do
		local cylinder = LINK.mTgCyls + index * CYLINDER_SIZE
		if bit32.btest(Native.read(ctx.self, cylinder + CYLINDER.mObjTg + HIT.mRPrm, "u32"), STRUCK) then
			push(ctx.self, ctx.self, cylinder, if damage > 1 then HEAVY else LIGHT)
			return
		end
	end
end

function M.swing()
	return swing
end

function M.setup(id)
	Mixin.register(SET_ITEMS, "before", pose, 0, id)
	Mixin.register(TAKE_DAMAGE, "before", hurt, 0, id)
	Mixin.register(GUARD, "before", function(ctx)
		push(ctx.self, Mixin.arg(1, "ptr"), 0, GUARDED)
	end, 0, id)
end

function M.shutdown()
	if rig then
		rig:release()
		rig = nil
	end
end

return M
