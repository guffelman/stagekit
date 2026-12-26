local Fields = require("stagekit_movement.fields")
local Mixin = require("Augment.Mixin")
local Save = require("Courage.Save")

local CROSS = "_ZN4cBgS11GroundCrossEP11cBgS_GndChk"
local LINE = "_ZN11fopAcM_lc_c9lineCheckEPK4cXyzS2_PK10fopAc_ac_c"
local REACH, ABOVE = 40, 60
local CHEST, BODY = 50, 45
local LOWEST = -1e6

local SAVED = Fields.of("dSv_info_c").mSavedata + Fields.of("dSv_save_c").mEvent
local GROUNDS = Fields.of("dComIfG_inf_c").play + Fields.of("dComIfG_play_c").mBgs - SAVED
local POINT = Fields.of("cBgS_GndChk").m_pos
local CHECK = Fields.of("dBgS_Acch").m_gnd
local SLOT = Mixin.cstr("address!")
local FROM, TO = Mixin.cstr("line start.."), Mixin.cstr("line end....")
local PLACE = Fields.of("fopAc_ac_c").current

local M = {}

local function heightAt(grounds, check, x, y, z)
	Mixin.write(SLOT, 0, "u64", check)
	local pointer = Mixin.read(SLOT, 0, "ptr")
	Mixin.write(pointer, POINT, "f32", x)
	Mixin.write(pointer, POINT + 4, "f32", y)
	Mixin.write(pointer, POINT + 8, "f32", z)
	return Mixin.call(CROSS, { "u64", "ptr" }, { grounds, pointer })
end

function M.height(actor, probe, point)
	local grounds = Fields.address(Save.event_bits()) + GROUNDS
	local here = heightAt(grounds, Fields.address(actor) + probe, point.x, point.y + ABOVE, point.z)
	return if here < LOWEST then nil else here
end

local function rise(here, there)
	return if math.abs(there - here) < REACH then there - here else 0
end

function M.under(actor, collision, point)
	local grounds = Fields.address(Save.event_bits()) + GROUNDS
	local check = Fields.address(actor) + collision + CHECK
	local y = point.y + ABOVE
	local east = heightAt(grounds, check, point.x + REACH, y, point.z)
	local south = heightAt(grounds, check, point.x, y, point.z + REACH)
	local here = heightAt(grounds, check, point.x, y, point.z)
	if here < LOWEST then
		return nil
	end
	return vector.create(point.x, here, point.z), vector.normalize(vector.create(-rise(here, east), REACH, -rise(here, south)))
end

local function put(slot, point)
	Mixin.write(slot, 0, "f32", point.x)
	Mixin.write(slot, 4, "f32", point.y)
	Mixin.write(slot, 8, "f32", point.z)
end

function M.wallBetween(actor, push)
	local from = Fields.point(actor, PLACE) + vector.create(0, CHEST, 0)
	put(FROM, from)
	put(TO, from + push + vector.normalize(push) * BODY)
	return bit32.btest(Mixin.call(LINE, { "ptr", "ptr", "ptr", "ptr" }, { actor, FROM, TO, actor }), 1)
end

return M
