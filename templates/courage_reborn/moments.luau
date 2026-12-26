
local REACH = 300
local LEAVES = 1.2
local USE_REACH = 200
local ANSWER_TIME = 15

local function linkDistance(view)
	local x, y, z = Player.get_position()
	if x == nil then
		return math.huge
	end
	local spot = view.current.pos
	return vector.magnitude(vector.create(x - spot.x, y - spot.y, z - spot.z))
end

local function noticeLink(script, before, view)
	local distance = linkDistance(view)
	local reach = script.reach or REACH
	local isNear = distance < (if before.isNear then reach * LEAVES else reach)
	if isNear ~= before.isNear then
		before.isNear = isNear
		play(script, if isNear then "linkNear" else "linkGone")
	end
	if script.used and distance < USE_REACH and World.has_control() then
		if bit32.btest(Input.pad_trigger(0), Input.BUTTON.A) then
			play(script, "used")
		end
	end
end

local function noticeWords(script, before, view)
	if before.isTalking or GameEvents.running() then
		before.isAsked = nil
		return
	end
	local isAsking = linkDistance(view) < USE_REACH and bit32.btest(Input.pad_trigger(0), Input.BUTTON.A)
	if isAsking and World.has_control() then
		before.isAsked = ANSWER_TIME
	elseif before.isAsked then
		before.isAsked -= 1
		if before.isAsked == 0 then
			before.isAsked = nil
			play(script, "spokenTo")
		end
	end
end

local function noticeTalk(script, before, actor)
	if before.isTalking then
		if not GameEvents.running() then
			before.isTalking = false
			play(script, "talkEnded")
			play(script, "spokenTo")
		end
	elseif GameEvents.mode() == GameEvents.MODE_TALK and GameEvents.get_talk_partner() == actor then
		before.isTalking = true
		play(script, "talked")
	end
end

local function notices(script, methods)
	for _, method in ipairs(methods) do
		if script[method] ~= nil then
			return true
		end
	end
	return false
end

local function momentsOf(script, actor, view)
	local before = { isNear = false, isTalking = false }
	local seesLink = notices(script, { "linkNear", "linkGone", "used" })
	local hearsTalk = notices(script, { "talked", "talkEnded", "spokenTo" })
	return function()
		if seesLink then
			noticeLink(script, before, view)
		end
		if hearsTalk then
			noticeTalk(script, before, actor)
			if script.spokenTo then
				noticeWords(script, before, view)
			end
		end
	end
end

local function hearsHits()
	for _, script in pairs(actorScripts) do
		if notices(script, { "hit", "beaten" }) then
			return true
		end
	end
	for _, stage in pairs(stages) do
		for _, script in pairs(stage.scripts) do
			if notices(script, { "hit", "beaten" }) then
				return true
			end
		end
	end
	return false
end

local function tellHit(method, hit)
	local id = ActorClass.id_of(hit.enemyPtr)
	for _, one in ipairs(table.clone(running)) do
		if one.id == id then
			play(one.script, method, hit.damage)
		end
	end
end

local function watchHits(owner)
	if not hearsHits() then
		return
	end
	Hooks.onEnemyDamaged(owner, function(hit)
		tellHit("hit", hit)
	end)
	Hooks.onEnemyKilled(owner, function(hit)
		tellHit("beaten", hit)
	end)
end
