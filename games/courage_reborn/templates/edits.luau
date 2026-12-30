--!nocheck
local Actors = require("Courage.Actors")
local ActorClass = require("Courage.ActorClass")
local Hook = require("Augment.Hook")
local Log = require("Petrichor.Log")
local Mixin = require("Augment.Mixin")
local Player = require("Courage.Player")
local ActorList = require("stagekit_actor_list")
local Freeze = require("stagekit_freeze")
local LiveWords = require("stagekit_live_words")
local Memory = require("stagekit_memory")

local LONGEST_SWAP = 3
local CREATE = "fpcSCtRq_Request"
local STILL_LOADING = "_Z22fpcCtRq_IsCreatingByIDj"
local ESSENTIAL = { Bg = true, Midna = true, Vrbox = true, Vrbox2 = true }
local NEW_ANGLE = Memory.offsetIn("fopAcM_prmBase_class", "angle")
local NEW_ID = Memory.offsetIn("fopAcM_prmBase_class", "setID")
local NEW_SCALE = Memory.offsetIn("fopAcM_prm_class", "scale")

local M = { LATER = {} }
local owner = nil
local wanted = nil
local added, stock, lost, moved, swaps = {}, {}, {}, {}, {}

local function nothing() end

local function needSpare(id)
	local actor = ActorList.need(id)
	if ESSENTIAL[ActorList.nameOf(actor)] then
		error("the game needs this actor", 0)
	end
	return actor
end

local function place(actor, position, angle)
	local at = Hook.View("fopAc_ac_c", actor)
	for _, spot in ipairs({ at.current, at.old, at.home }) do
		Memory.copy(spot.pos, position)
		if angle then
			spot.angle.x, spot.angle.y, spot.angle.z = angle[1], angle[2], angle[3]
		end
	end
	if angle then
		at.shape_angle.x, at.shape_angle.y, at.shape_angle.z = angle[1], angle[2], angle[3]
	end
	Memory.copy(at.speed, { 0, 0, 0 })
	at.speedF = 0
end

local function placeNow(actor, position, angle)
	place(actor, position, angle)
	Freeze.step(ActorClass.id_of(actor), function()
		place(actor, position, angle)
	end)
end

local function recordOf(actor)
	local at = Hook.View("fopAc_ac_c", actor)
	local turn, size = at.home.angle, at.scale
	return {
		name = ActorList.nameOf(actor), params = at.parameters, set = at.setID, room = at.current.roomNo,
		position = Memory.array(at.home.pos), angle = { turn.x, turn.y, turn.z }, scale = { size.x, size.y, size.z },
	}
end

local function originalOf(id, actor)
	if stock[id] or added[id] then
		return stock[id]
	end
	return moved[id] or recordOf(actor)
end

local function fillIn()
	if wanted == nil then
		return
	end
	local request = Mixin.arg(4, "ptr")
	for axis = 1, 3 do
		Mixin.write(request, NEW_ANGLE + (axis - 1) * 2, "i16", wanted.angle[axis])
		Mixin.write(request, NEW_SCALE + axis - 1, "u8", math.clamp(math.round(wanted.scale[axis] * 10), 0, 255))
	end
	Mixin.write(request, NEW_ID, "u16", wanted.set or 0xFFFF)
	wanted = nil
end

local function create(record)
	local x, y, z = table.unpack(record.position)
	wanted = record
	local id, reason = Actors.spawn(record.name, x, y, z, record.angle[2], record.room, record.params)
	wanted = nil
	if id == nil then
		error(reason, 0)
	end
	return id
end

function M.replace(job)
	local actor = needSpare(job.id)
	local original = originalOf(job.id, actor)
	local id = create(job)
	Freeze.step(id, nothing)
	swaps[id] = { job = job, original = original, age = 0 }
	return M.LATER
end

function M.move(job)
	local actor = ActorList.need(job.id)
	if not added[job.id] and not stock[job.id] then
		moved[job.id] = originalOf(job.id, actor)
	end
	placeNow(actor, job.position, job.angle)
	return job.id
end

function M.link(job)
	if not Player.get_position() then
		error("Link is not in the stage", 0)
	end
	placeNow(Player.actor(), job.position, { 0, job.angle, 0 })
end

function M.add(job)
	local id = create(job)
	added[id] = true
	Freeze.step(id, nothing)
	return id
end

function M.remove(job)
	local actor = needSpare(job.id)
	local original = originalOf(job.id, actor)
	if not ActorClass.remove_actor(actor) then
		error("the game keeps this actor", 0)
	end
	if original then
		lost[#lost + 1] = original
	end
	added[job.id], stock[job.id], moved[job.id] = nil, nil, nil
	return job.id
end

local function attempt(action, ...)
	local ok, problem = pcall(action, ...)
	if not ok then
		Log.err(owner, tostring(problem))
	end
end

local function takeAway(id)
	local actor = ActorClass.find_any(id)
	if actor then
		ActorClass.remove_actor(actor)
	end
end

local function putBack(id, original)
	local actor = ActorClass.find_any(id)
	if actor then
		place(actor, original.position, original.angle)
	end
end

function M.forget()
	added, stock, lost, moved, swaps = {}, {}, {}, {}, {}
end

function M.undo()
	for id in pairs(swaps) do
		attempt(takeAway, id)
	end
	for id in pairs(added) do
		attempt(takeAway, id)
	end
	for id, original in pairs(stock) do
		attempt(takeAway, id)
		attempt(create, original)
	end
	for _, original in ipairs(lost) do
		attempt(create, original)
	end
	for id, original in pairs(moved) do
		attempt(putBack, id, original)
	end
	M.forget()
end

local function settle(id, change, ready, answer)
	local old = change.job.id
	if ready then
		if change.job.wordsSet then
			LiveWords.write(ActorList.need(id), change.job.angle)
		end
		takeAway(old)
		added[id], stock[id] = added[old], change.original or nil
		added[old], stock[old], moved[old] = nil, nil, nil
	end
	answer(change.job, ready, ready and id or "the game did not make the changed actor")
end

function M.update(delta, answer)
	for id, change in pairs(swaps) do
		change.age += delta
		local loading = Mixin.call(STILL_LOADING, { "u32" }, { id }) ~= 0
		if not change.late and (not loading or change.age > LONGEST_SWAP) then
			change.late = loading
			settle(id, change, not loading and ActorClass.find_any(id) ~= nil, answer)
			swaps[id] = if loading then change else nil
		elseif not loading then
			swaps[id] = nil
			takeAway(id)
		end
	end
end

function M.setup(mod, id)
	owner = id
	mod:before(CREATE, fillIn)
end

return M
