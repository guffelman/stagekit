--!nocheck
local Mixin = require("Augment.Mixin")
local Player = require("Courage.Player")
local Save = require("Courage.Save")
local Memory = require("stagekit_memory")

local OUTFIT = { clothes = 0x2F, sword = 0x28, shield = 0x2C }
local QUARTER_HEARTS = 12
local EPONA_TAMED = 0x0601
local NOTHING = 0xFF
local ITEM_SLOTS = 24
local USE_CARD = "_ZN10dSv_info_c14card_to_memoryEPci"
local CLEAR_SAVE = "_ZN10dSv_info_c4initEv"
local KEEP_STAGE = "_ZN10dSv_info_c7putSaveEi"
local CLEAR_WEATHER = "_Z19dKy_clear_game_initv"
local SET_ITEM = "_ZN17dSv_player_item_c7setItemEih"
local SET_COLLECTED = "_ZN20dSv_player_collect_c10setCollectEih"
local NOTE_ITEM = "_ZN21dSv_player_get_item_c10onFirstBitEh"
local SET_CLOTHES = "_Z20dMeter2Info_setClothhb"
local SET_SWORD = "_Z20dMeter2Info_setSwordhb"
local SET_SHIELD = "_Z21dMeter2Info_setShieldhb"
local CHANGE_CLOTHES = "_ZN9daAlink_c16setClothesChangeEi"
local CHANGE_SHIELD = "_ZN9daAlink_c15setShieldChangeEv"
local LOAD_SHIELD = "_ZN9daAlink_c18loadShieldModelDVDEv"
local ASK_HUMAN, ASK_WOLF, LONGEST_TRANSFORM = 1, 2, 5
local COLLECTED = {
	[0x2F] = { 0, 0 },
	[0x28] = { 1, 0 }, [0x29] = { 1, 1 }, [0x3F] = { 1, 2 }, [0x49] = { 1, 3 },
	[0x2A] = { 2, 0 }, [0x2B] = { 2, 1 }, [0x2C] = { 2, 2 },
}

local offsetIn, game = Memory.offsetIn, Memory.game
local EVENTS = Memory.EVENTS
local KEPT_PARTS = {
	{ offsetIn("dSv_info_c", "mSavedata") - EVENTS, offsetIn("dSv_info_c", "mMemory") },
	{ offsetIn("dSv_info_c", "mTmp") - EVENTS, offsetIn("dSv_info_c", "mTurnRestart") - offsetIn("dSv_info_c", "mTmp") },
}
local PLAYER = offsetIn("dSv_info_c", "mSavedata") + offsetIn("dSv_save_c", "mPlayer") - EVENTS

local function inPlayer(part, struct, field, index)
	return PLAYER + offsetIn("dSv_player_c", part) + offsetIn(struct, field) + (index or 0)
end

local function status(field, index)
	return inPlayer("mPlayerStatusA", "dSv_player_status_a_c", field, index)
end

local ITEMS = inPlayer("mItem", "dSv_player_item_c", "mItems")
local BOMBS = inPlayer("mItemRecord", "dSv_player_item_record_c", "mBombNum")
local COLLECTION = PLAYER + offsetIn("dSv_player_c", "mCollect")
local NOTED_ITEMS = PLAYER + offsetIn("dSv_player_c", "mGetItem")
local NUMBERS = {
	{ "health", status("mLife"), "u16" },
	{ "heartPieces", status("mMaxLife"), "u16" },
	{ "rupees", status("mRupee"), "u16" },
	{ "wallet", status("mWalletSize"), "u8" },
	{ "oil", status("mOil"), "u16" },
	{ "mostOil", status("mMaxOil"), "u16" },
	{ "arrows", inPlayer("mItemRecord", "dSv_player_item_record_c", "mArrowNum"), "u8" },
	{ "mostArrows", inPlayer("mItemMax", "dSv_player_item_max_c", "mItemMax"), "u8" },
	{ "seeds", inPlayer("mItemRecord", "dSv_player_item_record_c", "mPachinkoNum"), "u8" },
	{ "bombs1", BOMBS, "u8" },
	{ "bombs2", BOMBS + 1, "u8" },
	{ "bombs3", BOMBS + 2, "u8" },
	{ "clothes", status("mSelectEquip", 0), "u8" },
	{ "sword", status("mSelectEquip", 1), "u8" },
	{ "shield", status("mSelectEquip", 2), "u8" },
	{ "lockOn", inPlayer("mConfig", "dSv_player_config_c", "mAttentionType"), "u8" },
	{ "rumble", inPlayer("mConfig", "dSv_player_config_c", "mVibration"), "u8" },
	{ "cameraControl", inPlayer("mConfig", "dSv_player_config_c", "mCameraControl"), "u8" },
}
local PLAY = offsetIn("dComIfG_inf_c", "play")
local USE_RUMBLE = "_ZN14dComIfG_play_c15setNowVibrationEh"
local STAGE_INFO = PLAY + offsetIn("dComIfG_play_c", "mStageData") + offsetIn("dStage_stageDt_c", "mStagInfo") - EVENTS
local SAVE_TABLE = offsetIn("stage_stag_info_class", "field_0x09")
local REQUESTS = offsetIn("daPy_py_c", "mEndResetFlg0")

local M = {}
local owner = nil
local heldForShield = nil
local transforming = nil

function M.setup(id)
	owner, heldForShield, transforming = id, nil, nil
end

function M.read()
	local bits = Save.event_bits()
	local message = { items = {}, wolf = Player.facing().is_wolf }
	for _, number in ipairs(NUMBERS) do
		message[number[1]] = Mixin.read(bits, number[2], number[3])
	end
	for slot = 1, ITEM_SLOTS do
		message.items[slot] = Mixin.read(bits, ITEMS + slot - 1, "u8")
	end
	local seen = { tostring(message.wolf), table.concat(message.items, " ") }
	for _, number in ipairs(NUMBERS) do
		seen[#seen + 1] = message[number[1]]
	end
	return message, table.concat(seen, " ")
end

local function savePart(offset)
	return Memory.addressOf(Save.event_bits()) + offset
end

local function noteItem(item)
	Mixin.call(NOTE_ITEM, { "u64", "u8" }, { savePart(NOTED_ITEMS), item })
	local place = COLLECTED[item]
	if place then
		Mixin.call(SET_COLLECTED, { "u64", "i32", "u8" }, { savePart(COLLECTION), place[1], place[2] })
	end
end

local function wear(symbol, item)
	Mixin.call(symbol, { "u8", "bool" }, { item, false })
	if item ~= NOTHING then
		noteItem(item)
	end
end

local function holdLink()
	return Mixin.register("fopAc_Execute", "before", function(ctx)
		if Mixin.arg(0, "ptr") == Player.actor() then
			ctx.cancelled = true
			ctx.ret = 1
		end
	end, 0, owner)
end

local equip = {}

function equip.clothes(item)
	wear(SET_CLOTHES, item)
	if Player.actor() then
		Mixin.call(CHANGE_CLOTHES, { "ptr", "i32" }, { Player.actor(), 0 })
	end
end

function equip.sword(item)
	wear(SET_SWORD, item)
end

function equip.shield(item)
	wear(SET_SHIELD, item)
	if Player.actor() then
		Mixin.call(CHANGE_SHIELD, { "ptr" }, { Player.actor() })
		heldForShield = heldForShield or holdLink()
	end
end

local function loadShield()
	if heldForShield and Mixin.call(LOAD_SHIELD, { "ptr" }, { Player.actor() }) ~= 0 then
		Mixin.unregister(heldForShield)
		heldForShield = nil
	end
end

local function changeShape(delta)
	if not transforming then
		return nil
	end
	transforming.age += delta
	if Player.facing().is_wolf ~= transforming.wolf then
		transforming = nil
	elseif transforming.age > LONGEST_TRANSFORM then
		transforming = nil
		return "Link can only change shape while standing on the ground"
	else
		local request = if transforming.wolf then ASK_HUMAN else ASK_WOLF
		local requests = Mixin.read(Player.actor(), REQUESTS, "u32")
		Mixin.write(Player.actor(), REQUESTS, "u32", bit32.bor(requests, request))
	end
	return nil
end

function M.update(delta)
	loadShield()
	return changeShape(delta)
end

function M.setNumber(name, value)
	if equip[name] then
		equip[name](value)
		return
	end
	for _, number in ipairs(NUMBERS) do
		if number[1] == name then
			Mixin.write(Save.event_bits(), number[2], number[3], value)
			if name == "rumble" then
				Mixin.call(USE_RUMBLE, { "u64", "u8" }, { Memory.save() + PLAY, value })
			end
			return
		end
	end
	error("the game keeps no " .. name, 0)
end

function M.setItem(slot, item)
	Mixin.call(SET_ITEM, { "u64", "i32", "u8" }, { savePart(ITEMS), slot, item })
	if item ~= NOTHING then
		noteItem(item)
	end
end

function M.transform()
	transforming = { wolf = Player.facing().is_wolf, age = 0 }
end

local function newSave()
	game().mSavedata.mPlayer.mPlayerStatusA.mLife = QUARTER_HEARTS
	for part, item in pairs(OUTFIT) do
		equip[part](item)
	end
	Memory.setEvent(EPONA_TAMED, true)
end

local function loadSave(address, saved)
	local data = saved.data:gsub("%x%x", function(byte)
		return string.char(tonumber(byte, 16))
	end)
	Mixin.call(USE_CARD, { "u64", "ptr", "i32" }, { address, Mixin.cstr(data), 0 })
	Mixin.call(CLEAR_WEATHER, {}, {})
	game().mDataNum = saved.slot
end

local STAGE_BITS = offsetIn("dSv_info_c", "mMemory") + offsetIn("dSv_memory_c", "mBit")
local SET_BIT = {
	chest = { at = STAGE_BITS, on = "_ZN12dSv_memBit_c6onTboxEi", off = "_ZN12dSv_memBit_c7offTboxEi" },
	taken = { on = "_ZN10dSv_info_c6onItemEii" },
	switch = { on = "_ZN10dSv_info_c8onSwitchEii", off = "_ZN10dSv_info_c9offSwitchEii" },
}
local DUNGEON_TAKEN = offsetIn("dSv_info_c", "mDan") + offsetIn("dSv_danBit_c", "mItem") - EVENTS
local STAGE_TAKEN = STAGE_BITS + offsetIn("dSv_memBit_c", "mItem") - EVENTS
local ZONES, MOST_ZONES = offsetIn("dSv_info_c", "mZone") - EVENTS, 32
local ZONE_SIZE = (offsetIn("dSv_info_c", "mRestart") - EVENTS - ZONES) / MOST_ZONES
local ZONE_TAKEN = offsetIn("dSv_zone_c", "mBit") + offsetIn("dSv_zoneBit_c", "mItem")

local function giveBack(number, room)
	if number < 0 or number >= 208 then
		return
	end
	local bits, zone = Save.event_bits(), 0
	while number >= 160 and Mixin.read(bits, ZONES + zone * ZONE_SIZE, "i8") ~= room do
		zone += 1
		if zone == MOST_ZONES then
			return
		end
	end
	local at = if number < 128 then DUNGEON_TAKEN + number // 8
		elseif number < 160 then STAGE_TAKEN + (number - 128) // 8
		else ZONES + zone * ZONE_SIZE + ZONE_TAKEN + (number - 160) // 8
	Mixin.write(bits, at, "u8", bit32.band(Mixin.read(bits, at, "u8"), 255 - 2 ^ (number % 8)))
end

function M.setStageBit(bit, room)
	if bit.kind == "taken" and not bit.on then
		giveBack(bit.number, room)
		return
	end
	local set = SET_BIT[bit.kind]
	local symbol = if bit.on then set.on else set.off
	if set.at then
		Mixin.call(symbol, { "u64", "i32" }, { Memory.save() + set.at, bit.number })
	else
		Mixin.call(symbol, { "u64", "i32", "i32" }, { Memory.save(), bit.number, room })
	end
end

local function eachWord(run)
	for _, part in ipairs(KEPT_PARTS) do
		for offset = part[1], part[1] + part[2] - 4, 4 do
			run(offset)
		end
	end
end

local function keepStageFlags()
	local stage = Memory.follow(Save.event_bits(), STAGE_INFO)
	if not stage then
		error("the game has not loaded a stage yet", 0)
	end
	local slot = bit32.extract(Mixin.read(stage, SAVE_TABLE, "u8"), 1, 5)
	Mixin.call(KEEP_STAGE, { "u64", "i32" }, { Memory.save(), slot })
end

function M.readMemory()
	keepStageFlags()
	local bits, words = Save.event_bits(), {}
	eachWord(function(offset)
		words[#words + 1] = string.format("%08x", Mixin.read(bits, offset, "u32"))
	end)
	return table.concat(words)
end

local function writeMemory(words)
	local bits, at = Save.event_bits(), 1
	eachWord(function(offset)
		Mixin.write(bits, offset, "u32", tonumber(words:sub(at, at + 7), 16))
		at += 8
	end)
end

function M.prepareSave(saved, memory)
	local save = Memory.save()
	Mixin.call(CLEAR_SAVE, { "u64" }, { save })
	if saved then
		loadSave(save, saved)
	else
		newSave()
	end
	if memory then
		writeMemory(memory)
	end
end

return M
