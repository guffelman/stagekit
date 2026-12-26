local Ask = require("stagekit_movement.ask")
local Conditions = require("stagekit_movement.conditions")
local Fields = require("stagekit_movement.fields")
local Link = require("stagekit_movement.link")
local Mixin = require("Augment.Mixin")
local Native = require("Augment.Native")

local CHECK, POWER = "_Z11cc_at_checkP10fopAc_ac_cP11dCcU_AtInfo", "_Z14at_power_checkP11dCcU_AtInfo"
local HIT = Fields.of("dCcU_AtInfo")
local SWORD, HEAVY = 1, 9

local HEALTH, ID = Fields.of("fopAc_ac_c").health, Fields.of("fopAc_ac_c").id

local M = {}
local HARD = 1
local kept, guarded = nil, false
local SPARE = 10000
local landed, current, share, struck, struckBy = {}, nil, 1, nil, nil
local swings = 0

local function repeats(name)
	local count = 0
	for _, one in landed do
		if one == name then
			count += 1
		end
	end
	return count
end

function M.begin(move)
	current, share = { move = move, hit = false }, 1
	swings += 1
end

function M.swings()
	return swings
end

local function land()
	if current.hit then
		return
	end
	local rules, name = Ask.set.balance, current.move.name
	share = rules.repeats[math.min(repeats(name) + 1, #rules.repeats)]
	current.hit = true
	table.insert(landed, name)
	if #landed > rules.remember then
		table.remove(landed, 1)
	end
end

local function edge(move)
	if not (move.core and struckBy and struck) then
		return 1
	end
	local away = vector.magnitude(Link.gapTo(struckBy, struck))
	local out = math.clamp((away - move.core) / (move.reach - move.core), 0, 1)
	return 1 - out * (1 - move.edge)
end

local function guard(actor)
	guarded = true
	Native.write(actor, HEALTH, "i16", Native.read(actor, HEALTH, "i16") + SPARE)
end

local function unguard(actor)
	guarded = false
	local left = Native.read(actor, HEALTH, "i16") - SPARE
	if left <= 0 then
		left, kept = 1, Native.read(actor, ID, "u32")
	end
	Native.write(actor, HEALTH, "i16", left)
end

local function spares(move)
	if type(move.spares) == "table" then
		return Conditions.holds(move.spares, Ask.now)
	end
	return move.spares
end

local function byMove(info, kind)
	if not current or kind ~= SWORD and kind ~= HEAVY then
		return 1
	end
	land()
	if current.move.blade then
		Native.write(info, HIT.mHitStatus, "i8", HARD)
		M.at = struck and Link.place(struck)
	end
	if struck and spares(current.move) then
		guard(struck)
	end
	return share * edge(current.move)
end

local function weaken(ctx)
	local info = Mixin.arg(0, "ptr")
	local power = Native.read(info, HIT.mAttackPower, "u16")
	if power == 0 then
		return
	end
	local part = byMove(info, Native.read(info, HIT.mHitType, "u8")) / Ask.set.balance.toughness
	Native.write(info, HIT.mAttackPower, "u16", math.max(1, math.round(power * part)))
end

function M.hit(move)
	return current ~= nil and current.move == move and current.hit
end

function M.spared(id)
	return kept == id
end

function M.spiking()
	return current ~= nil and current.move.enemies == "spike"
end

function M.lift(count)
	local rules = Ask.set.balance
	return if count < rules.juggles then rules.sinks ^ count else 0
end

function M.striker()
	return struckBy
end

function M.watch(link)
	struckBy = link
end

function M.reset()
	landed, current, share = {}, nil, 1
end

function M.setup(id)
	Mixin.register(CHECK, "before", function()
		struck, kept = Mixin.arg(0, "ptr"), nil
	end, 0, id)
	Mixin.register(CHECK, "after", function()
		if guarded then
			unguard(struck)
		end
		struck = nil
	end, 0, id)
	Mixin.register(POWER, "after", weaken, 0, id)
end

return M
