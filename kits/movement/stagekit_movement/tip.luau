local Clock = require("stagekit_movement.clock")
local Fields = require("stagekit_movement.fields")
local Ground = require("stagekit_movement.ground")
local Link = require("stagekit_movement.link")
local Model = require("Courage.Model")
local Native = require("Augment.Native")
local Turns = require("stagekit_movement.turns")

local LINK = Fields.of("daAlink_c")
local MASTER, ORDON = 120, 100
local CLEAR, STEEPEST = 14, 0.98
local LIFTS, LOWERS, STILL = 0.9, 0.15, 0.002

local M = {}
local raised = 0

local function length(link)
	local held = Fields.pointer(link, LINK.mSwordModel)
	return if held == Fields.pointer(link, LINK.mpSwMModel) then MASTER else ORDON
end

local function needed(link, wrist, tip)
	local reach = tip - wrist
	local long = vector.magnitude(reach)
	local floor = Ground.height(link, LINK.mLinkGndChk, tip)
	if not floor then
		return 0
	end
	local now = math.asin(math.clamp(reach.y / long, -1, 1))
	local clear = math.asin(math.clamp((floor + CLEAR - wrist.y) / long, -STEEPEST, STEEPEST))
	return math.max(0, clear - now)
end

local function turnAbout(pivot, axis, angle)
	local turn = Turns.spun(axis, angle, vector.zero)
	turn.place = pivot - Turns.point(turn, pivot)
	return turn
end

function M.lift(link, model)
	local hand = Model.joint_mtx(model, Native.read(link, LINK.mLeftHandJntNo, "u16"))
	local item = Model.joint_mtx(model, Native.read(link, LINK.mLeftItemJntNo, "u16"))
	local held, grip = Turns.read(hand), Turns.read(item)
	local tip = Turns.point(grip, vector.create(length(link), 0, 0))
	local minds = Link.armed(link) and Link.neutral(link)
	local want = if minds then needed(link, held.place, tip) else 0
	raised += (want - raised) * Clock.ease(if want > raised then LIFTS else LOWERS)
	local flat = (tip - held.place) * vector.create(1, 0, 1)
	if raised < STILL or vector.magnitude(flat) < 1 then
		return
	end
	local axis = vector.normalize(vector.cross(flat, vector.create(0, 1, 0)))
	local turn = turnAbout(held.place, axis, raised)
	Turns.write(hand, Turns.join(turn, held), vector.one)
	Turns.write(item, Turns.join(turn, grip), vector.one)
	Model.recalc(model)
end

return M
