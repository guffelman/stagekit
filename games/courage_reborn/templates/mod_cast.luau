--!nocheck
local ActorClass = require("Courage.ActorClass")
local ActorList = require("stagekit_actor_list")
local Anim = require("Courage.Anim")
local Clock = require("stagekit_clock")
local Hook = require("Augment.Hook")
local Json = require("Petrichor.Json")
local Log = require("Petrichor.Log")
local Memory = require("stagekit_memory")
local Mixin = require("Augment.Mixin")
local Player = require("Courage.Player")
local Storage = require("Petrichor.Storage")

local EVENT_NAME = "_ZN16dEvent_manager_c15getRunEventNameEv"
local FIND_STAFF = "_ZN16dEvent_manager_c12getMyStaffIdEPKcP10fopAc_ac_ci"
local CUT_NAME = "_ZN16dEvent_manager_c15getMyNowCutNameEi"
local END_CUT = "_ZN16dEvent_manager_c6cutEndEi"
local SET_FACE, SET_FACE_PICTURE = "_ZN9daAlink_c10setFaceBckEtit", "_ZN9daAlink_c17setFacePriTextureENS_13daAlink_FTANME"
local RESET_FACE = "_ZN9daAlink_c17resetFacePriAnimeEv"
local GAPING, WIDE_EYES, NO_ARCHIVE = 0xFE, 136, 0xFFFF
local UPPER = Memory.offsetIn("daAlink_c", "mUpperFrameCtrl")
local UPPER_SIZE = (Memory.offsetIn("daAlink_c", "m_oldFrameCalc") - UPPER) // 3
local FACE_FRAME = UPPER + 2 * UPPER_SIZE + Memory.offsetIn("J3DFrameCtrl", "mFrame")
local FACE_NOW = Memory.offsetIn("daAlink_c", "mFaceBckHeap") + Memory.offsetIn("daPy_anmHeap_c", "mPriIdx")
local MOUTH_OPEN = 8
local NOBODY, NO_TAG, NO_STAFF = 0, 0, 0xFFFFFFFF
local LONGEST_NAME = 16
local SKIPPED = "$0"
local NEVER_PAUSES, NOT_DRAWN = bit32.lshift(1, 17), bit32.lshift(1, 24)
local NEAR = 200
local HALF_TURN = 0x8000
local BODIES = { daNpcT_c = "mpMorf", daNpcF_c = "mAnm_p" }
local MODEL = Memory.offsetIn("fopAc_ac_c", "model")
local BODY_MODEL = Memory.offsetIn("mDoExt_morf_c", "mpModel")

local EVENTS = Memory.save()
	+ Memory.offsetIn("dComIfG_inf_c", "play")
	+ Memory.offsetIn("dComIfG_play_c", "mEvtManager")
local STAFF, LINK = Memory.cstr("CAST"), Memory.cstr("Link")
local TRAVELS = { ["002"] = true, ["003"] = true }

local kinds = {
@cues@}
local scenes = Json.decode(Storage.asset("cast.json"))
local roles, byId = {}, {}
local playing, shown = nil, nil
local gapes = false
local due, acting, clock = {}, {}, 0
local lastPose = nil
local tellScripts = nil

local function runningEvent()
	return Hook.readCString(Mixin.call(EVENT_NAME, { "u64" }, { EVENTS }), LONGEST_NAME)
end

local function cutOf(name)
	local staff = Mixin.call(FIND_STAFF, { "u64", "ptr", "u64", "i32" }, { EVENTS, name, NOBODY, NO_TAG })
	if staff < 0 or staff == NO_STAFF then
		return nil, ""
	end
	local cut = Mixin.call(CUT_NAME, { "u64", "i32" }, { EVENTS, staff })
	return staff, Hook.readCString(cut, LONGEST_NAME), Memory.addressOf(cut)
end

local function endCut(staff)
	if staff then
		Mixin.call(END_CUT, { "u64", "i32" }, { EVENTS, staff })
	end
end

local function currentShot()
	local staff, shot = cutOf(STAFF)
	endCut(staff)
	return tonumber(shot)
end

local function endPose(isNewShot)
	local staff, name, cut = cutOf(LINK)
	local isLate = isNewShot and cut == lastPose
	if isLate or not TRAVELS[string.sub(name, 1, 3)] then
		endCut(staff)
	end
	lastPose = cut
end

local function findActor(part)
	local home = vector.create(table.unpack(part.home))
	local found, nearest = nil, NEAR
	ActorList.each(function(actor)
		local at = Hook.View("fopAc_ac_c", actor).home.pos
		local away = vector.magnitude(vector.create(at.x, at.y, at.z) - home)
		if away < nearest and ActorList.nameOf(actor) == part.actor then
			found, nearest = actor, away
		end
	end)
	return found
end

local function roleOf(part)
	local key = part.actor .. " " .. table.concat(part.home, " ")
	if roles[key] == nil then
		local actor = findActor(part)
		if actor == nil then
			Log.warn("cutscene", part.actor .. " is not in the stage")
			roles[key] = { gone = true }
			return roles[key]
		end
		local view = Hook.View("fopAc_ac_c", actor)
		local at = view.current.pos
		roles[key] = {
			id = view.id,
			spot = vector.create(at.x, at.y, at.z),
			angle = view.shape_angle.y,
			paused = bit32.band(view.actor_status, NEVER_PAUSES) == 0,
		}
		byId[view.id] = roles[key]
	end
	return roles[key]
end

local function stopClip(role)
	if role.clip then
		Anim.stop(role.clip)
		role.clip = nil
	end
end

local function headingTo(role, goal)
	local way = goal - role.spot
	if way.x == 0 and way.z == 0 then
		return role.angle
	end
	return math.round(math.atan2(way.x, way.z) / math.pi * HALF_TURN)
end

local function act(part)
	local role = roleOf(part)
	if role.gone then
		return
	end
	stopClip(role)
	role.goal = nil
	role.hidden = part.move == "hide"
	local goal = part.position and vector.create(table.unpack(part.position))
	if part.move == "place" then
		role.spot, role.angle = goal, part.angle
	elseif part.pace then
		role.goal, role.pace = goal, part.pace
		role.angle = headingTo(role, goal)
	end
	if part.clip then
		role.clip = Anim.play(ActorClass.find_any(role.id), part.clip.archive, part.clip.entry, { loop = part.clip.loops })
	end
end

local function closeMouth()
	local link = Player.actor()
	if gapes and link then
		Mixin.call(RESET_FACE, { "ptr" }, { link })
	end
	gapes = false
end

local function holdMouthOpen()
	local link = Player.actor()
	if Mixin.read(link, FACE_NOW, "u16") ~= GAPING then
		Mixin.call(SET_FACE, { "ptr", "u16", "i32", "u16" }, { link, GAPING, 1, NO_ARCHIVE })
		Mixin.call(SET_FACE_PICTURE, { "ptr", "i32" }, { link, WIDE_EYES })
	end
	Mixin.write(link, FACE_FRAME, "f32", MOUTH_OPEN)
end

local function cueFor(part)
	local kind = kinds[part.cue]
	local cue = setmetatable({}, { __index = kind })
	for name, usual in pairs(kind.properties or {}) do
		cue[name] = if part.values[name] == nil then usual else part.values[name]
	end
	return cue
end

local function try(cue, name, ...)
	if cue[name] == nil then
		return true, nil
	end
	local isFine, answer = pcall(cue[name], cue, ...)
	if not isFine then
		Log.error("cutscene", tostring(answer))
	end
	return isFine, answer
end

local function startCue(part)
	local cue = cueFor(part)
	if try(cue, "start") then
		table.insert(acting, cue)
	end
end

local function advanceCues()
	clock += Clock.step * Clock.BEAT
	for index = #due, 1, -1 do
		if due[index].at <= clock then
			startCue(table.remove(due, index))
		end
	end
	for index = #acting, 1, -1 do
		local cue = acting[index]
		local isFine, isOver = try(cue, "step")
		if not isFine or isOver then
			table.remove(acting, index)
			try(cue, "finish")
		end
	end
end

local function finishCues()
	for _, part in ipairs(due) do
		try(cueFor(part), "skip")
	end
	for _, cue in ipairs(acting) do
		try(cue, "finish")
	end
	due, acting, clock = {}, {}, 0
end

local function begin(part, isSkipped)
	if part.cue then
		if isSkipped then
			try(cueFor(part), "skip")
		else
			table.insert(due, part)
		end
	elseif part.signal then
		tellScripts("sceneSignal", part.signal, isSkipped)
	elseif part.gapes then
		gapes = true
	else
		act(part)
	end
end

local function arrive(role)
	role.spot, role.goal = role.goal, nil
	stopClip(role)
end

local function walk(role)
	local way = role.goal - role.spot
	local left = vector.magnitude(vector.create(way.x, 0, way.z))
	local step = role.pace * Clock.step * Clock.BEAT
	if left <= step then
		arrive(role)
	else
		role.spot += way * (step / left)
	end
end

local function pose(role, view)
	Memory.copy(view.current.pos, { role.spot.x, role.spot.y, role.spot.z })
	view.current.angle.y, view.shape_angle.y = role.angle, role.angle
end

local function hold(role)
	local actor = ActorClass.find_any(role.id)
	if actor == nil then
		role.gone = true
		return
	end
	if role.goal then
		walk(role)
	end
	local view = Hook.View("fopAc_ac_c", actor)
	pose(role, view)
	view.speedF = 0
	view.actor_status = bit32.bor(view.actor_status, NEVER_PAUSES, if role.hidden then NOT_DRAWN else 0)
end

local function eachRole(visit)
	for _, role in pairs(roles) do
		if not role.gone then
			visit(role)
		end
	end
end

local function release(role)
	if role.goal then
		arrive(role)
	end
	stopClip(role)
	local actor = ActorClass.find_any(role.id)
	if actor then
		if role.lentModel then
			Mixin.write(actor, MODEL, "u64", 0)
		end
		local view = Hook.View("fopAc_ac_c", actor)
		pose(role, view)
		if role.paused then
			view.actor_status = bit32.band(view.actor_status, bit32.bnot(NEVER_PAUSES))
		end
	end
end

local function finish()
	finishCues()
	closeMouth()
	eachRole(release)
	roles, byId = {}, {}
	playing, shown, lastPose = nil, nil, nil
end

local function skipTo(shots)
	for _, cast in ipairs(shots) do
		for _, part in ipairs(cast) do
			begin(part, true)
		end
		eachRole(function(role)
			if role.goal then
				arrive(role)
			end
		end)
	end
end

local function follow()
	local event = runningEvent()
	local isSkipped = string.sub(event, -#SKIPPED) == SKIPPED
	local name = if isSkipped then string.sub(event, 1, -#SKIPPED - 1) else event
	if playing and playing ~= name then
		finish()
	end
	if scenes[name] == nil then
		return
	end
	playing = name
	local shot = if isSkipped then SKIPPED else currentShot()
	local isNewShot = shot ~= nil and shot ~= shown
	endPose(isNewShot)
	if isNewShot then
		shown, clock = shot, 0
		closeMouth()
		if isSkipped then
			skipTo(scenes[name])
		else
			for _, part in ipairs(scenes[name][shot + 1]) do
				begin(part, false)
			end
		end
	end
	if gapes and Player.actor() then
		holdMouthOpen()
	end
	eachRole(hold)
	advanceCues()
end

local function lendModel(role, body)
	if role.lentModel ~= nil then
		return
	end
	local actor = ActorClass.find_any(role.id)
	role.lentModel = Mixin.read(actor, MODEL, "u64") == 0
	if role.lentModel then
		Mixin.write(actor, MODEL, "ptr", Memory.follow(Memory.follow(actor, body), BODY_MODEL))
	end
end

local function turn(ctx, body)
	local role = byId[ctx.self.id]
	if role == nil then
		return
	end
	role.spot = vector.create(role.spot.x, ctx.self.current.pos.y, role.spot.z)
	lendModel(role, body)
	pose(role, ctx.self)
	ctx.self.mCurAngle.y = role.angle
end

return {
	start = function(mod, tell)
		tellScripts = tell
		for struct, field in pairs(BODIES) do
			local body = Memory.offsetIn(struct, field)
			mod:before(struct .. "_setMtx", function(ctx)
				turn(ctx, body)
			end)
		end
		mod:after("dEvt_control_c_Step", follow)
	end,
	stop = finish,
}
