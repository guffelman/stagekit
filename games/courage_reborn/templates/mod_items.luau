--!nocheck
local ActorClass = require("Courage.ActorClass")
local Hook = require("Augment.Hook")
local J2D = require("Courage.J2D")
local Json = require("Petrichor.Json")
local Log = require("Petrichor.Log")
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Numbers = require("stagekit_item_numbers")
local Player = require("Courage.Player")
local Save = require("Courage.Save")
local Storage = require("Petrichor.Storage")

local FOUND_TEXT, NAME_TEXT, WHEEL_TEXT = 0x65, 0x165, 0x265
local SHOW_FOUND = "_ZN8daItem_c20procInitGetDemoEventEv"
local LOAD_FILE = Hook.dComIfG_resLoad:sig("ptr,ptr")
local CREATES = { "daDitem_c_create", "daItem_c__daItem_create" }
local MODEL_PARTS = { "bmd", "btk", "bpk", "bck", "bxa", "brk", "btp" }
local REACH, HEIGHT = 30, 60
local OWN_MODEL, NO_PART = 3, -1
local PLAIN_PICTURE = 61
local SHORTS, OFFSETS = { 0x02, 0x04, 0x0A }, { 0x0C, 0x1C }
local BIG_FIND = 72
local PLAY_JINGLE = "_ZN9daAlink_c12setGetSubBgmEi"
local STARTED = bit32.bor(bit32.lshift(1, 4), bit32.lshift(1, 5))

local offsetIn = Memory.offsetIn
local M = { list = Json.decode(Storage.asset("items.json")) }
local byNumber, byKey, looks, pictures = {}, {}, {}, {}
local loading, picture = nil, nil

local ITEM_SHAPE_END = offsetIn("daItem_c", "mShadowKey")
local JINGLE_STARTED, FOUND_NUMBER = offsetIn("daAlink_c", "mProcVar0"), offsetIn("daAlink_c", "mProcVar2")
local FOUND_BITS = offsetIn("dSv_info_c", "mSavedata")
	+ offsetIn("dSv_save_c", "mPlayer")
	+ offsetIn("dSv_player_c", "mGetItem")
	- Memory.EVENTS

local function letters(text)
	return (string.gsub(text, utf8.charpattern, function(letter)
		return string.char(utf8.codepoint(letter))
	end))
end

local function has(number)
	local word = Mixin.read(Save.event_bits(), FOUND_BITS + 4 * (number // 32), "u32")
	return bit32.extract(word, number % 32) == 1
end

local function find(key)
	return byKey[key] or error("the mod has no item called " .. tostring(key), 0)
end

function M.has(key)
	return has(find(key).number)
end

function M.give(key)
	Memory.giveItem(find(key).number)
end

function M.take(key)
	local item = find(key)
	local at = FOUND_BITS + 4 * (item.number // 32)
	local word = Mixin.read(Save.event_bits(), at, "u32")
	Mixin.write(Save.event_bits(), at, "u32", bit32.replace(word, 0, item.number % 32))
end

local function lookOf(model)
	return if type(model) == "string" then { arc = model, bmd = OWN_MODEL } else Save.item_resource(model)
end

local function copyPicture(target, bytes)
	for at = 0, #bytes - 4, 4 do
		Mixin.write(target, at, "u32", (string.unpack("<I4", bytes, at + 1)))
	end
	for _, at in ipairs(SHORTS) do
		Mixin.write(target, at, "u16", (string.unpack(">I2", bytes, at + 1)))
	end
	for _, at in ipairs(OFFSETS) do
		Mixin.write(target, at, "u32", (string.unpack(">I4", bytes, at + 1)))
	end
end

local function useFile(argument, look)
	Mixin.set_arg(argument, "ptr", Mixin.cstr(look.arc))
end

local function claim(item, owner)
	local other = Numbers[item.number]
	if other and other ~= owner then
		Log.err("item", `{owner} and {other} both use item number {item.number}. Give {item.name} another number.`)
	end
	Numbers[item.number] = owner
end

function M.stop(mod)
	for _, item in ipairs(M.list) do
		if Numbers[item.number] == mod.__name then
			Numbers[item.number] = nil
		end
	end
end

local function playJingle(mod)
	local wasStarted = 0
	mod:before("daAlink_c_procCoGetItem", function()
		wasStarted = Mixin.read(Player.actor(), JINGLE_STARTED, "i16")
	end)
	mod:after("daAlink_c_procCoGetItem", function()
		local isStarted = Mixin.read(Player.actor(), JINGLE_STARTED, "i16")
		if wasStarted == 0 and isStarted == 1 and byNumber[Mixin.read(Player.actor(), FOUND_NUMBER, "i16")] then
			Mixin.call(PLAY_JINGLE, { "ptr", "i32" }, { Player.actor(), BIG_FIND })
		end
	end)
end

local function dress(mod)
	for _, create in ipairs(CREATES) do
		mod:before(create, function(ctx)
			loading = looks[bit32.band(ctx.self.parameters, 0xFF)]
		end)
		mod:after(create, function()
			loading = nil
		end)
	end
	LOAD_FILE:before(function()
		if loading then
			useFile(1, loading)
		end
	end)
	mod:before("fopAcM_entrySolidHeap", function(ctx)
		if loading then
			ctx.i_size = 0
		end
	end)
	mod:before("daItemBase_c_CreateItemHeap", function(ctx)
		if loading then
			useFile(0, loading)
			for _, part in ipairs(MODEL_PARTS) do
				ctx["i_" .. part .. "Name"] = loading[part] or NO_PART
			end
		end
	end)
	Mixin.register("daItem_c_CreateInit", "after", function(ctx)
		if loading then
			Mixin.write(ctx.self, ITEM_SHAPE_END - 12, "f32", REACH)
			Mixin.write(ctx.self, ITEM_SHAPE_END - 8, "f32", HEIGHT)
		end
	end, 0, mod.__name)
	mod:before("daItemBase_c_DeleteBase", function(ctx)
		local look = looks[ctx.self.m_itemNo]
		if look then
			useFile(0, look)
		end
	end)
	mod:before("dMeter2Info_c_readItemTexture", function(ctx)
		local item = byNumber[ctx.i_itemNo]
		if item then
			picture = pictures[item.number]
			ctx.i_itemNo = if picture then PLAIN_PICTURE else item.picture
		end
	end)
	mod:after("JKRArchive_readIdxResource", function()
		if picture then
			copyPicture(Mixin.arg(0, "ptr"), picture)
		end
	end)
	mod:after("dMeter2Info_c_readItemTexture", function()
		picture = nil
	end)
end

function M.start(mod, act, tellScripts)
	for _, item in ipairs(M.list) do
		claim(item, mod.__name)
		byNumber[item.number], byKey[item.key] = item, item
		looks[item.number] = lookOf(item.model)
		if type(item.picture) == "string" then
			pictures[item.number] = Storage.asset(item.picture)
		end
		J2D.set(FOUND_TEXT + item.number, letters(item.found))
		J2D.set(NAME_TEXT + item.number, letters(item.name))
		J2D.set(WHEEL_TEXT + item.number, letters(item.text))
	end
	dress(mod)
	playJingle(mod)
	mod:after("execItemGet", function()
		local item = byNumber[Mixin.arg(0, "u8")]
		if item then
			if item.action ~= "" then
				act(item.action, item.value)
			end
			tellScripts("itemFound", item.key)
		end
	end)
	mod:after("checkItemGet", function(ctx)
		local number = Mixin.arg(0, "u8")
		if byNumber[number] then
			ctx.ret = if has(number) then 1 else 0
		end
	end)
	mod:before("daItem_c_itemGetNextExecute", function(ctx)
		if byNumber[ctx.self.m_itemNo] and bit32.band(ctx.self.mFlag, STARTED) == 0 then
			Mixin.call(SHOW_FOUND, { "ptr" }, { ActorClass.find_any(ctx.self.id) })
		end
	end)
end

return M
