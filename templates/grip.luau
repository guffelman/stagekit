--!nocheck
local ActorClass = require("Courage.ActorClass")
local Hook = require("Augment.Hook")
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Motion = require("stagekit_motion")
local Player = require("Courage.Player")

local REBOUND = "_ZN9daAlink_c18procCutReverseInitENS_11daAlink_ANME"
local RECOIL = 0x6F
local CUT = Memory.offsetIn("daPy_py_c", "mCutType")
local AIRBORNE = { [5] = true, [10] = true, [18] = true, [19] = true, [20] = true }
local HANGS = 105

local Grip = {}

function Grip.rebound()
	local link = Player.actor()
	local cut = link and Mixin.read(link, CUT, "u8") or 0
	if cut ~= 0 and not AIRBORNE[cut] then
		Mixin.call(REBOUND, { "ptr", "i32" }, { link, RECOIL })
	end
end

function Grip.hold(hand, from)
	local link = Player.actor()
	if link == nil or not Motion.isClear(from, hand, link) then
		return
	end
	local view = Hook.View("fopAc_ac_c", link)
	local at = { hand.x, hand.y - HANGS, hand.z }
	Memory.copy(view.current.pos, at)
	Memory.copy(view.old.pos, at)
	view.speed.y, view.speedF = 0, 0
end

function Grip.throw(from, damage)
	ActorClass.link_react(from.x, from.z, true, damage)
end

return Grip
