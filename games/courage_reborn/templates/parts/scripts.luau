
local measure = nil

local function onMeasure(add)
	measure = add
end

local function finish(script, work, began)
	if measure then
		measure(tostring(script.name) .. " " .. work, os.clock() - began)
	end
end

local function call(script, method, ...)
	if script[method] == nil then
		return
	end
	local began = os.clock()
	local ok, answer = Follow.run(tostring(script.name) .. ":" .. method, script[method], script, ...)
	finish(script, method, began)
	if ok then
		return answer
	end
	Log.err(LOG_NAME, tostring(script.name) .. ":" .. method .. " stopped: " .. tostring(answer))
	script[method] = function() end
	return nil
end

local NEAR = 200

local Link = {}
Link.__index = Link

function Link:actor()
	return self.id and ActorClass.find_any(self.id)
end

function Link:view()
	local actor = self:actor()
	return actor and Hooks.actorView(actor)
end

function Link:call(method, ...)
	if self.script and self:actor() then
		call(self.script, method, ...)
	end
end

local LONGEST_TEST = 30

local running = {}
local inside = getmetatable
local Base = {}

function Base:emit(event, ...)
	for _, link in ipairs(inside(self).listeners[event] or {}) do
		link:call(link.method, ...)
	end
end

local function resume(script, task)
	local own = inside(script)
	local outer = own.task
	own.task = task
	local began = os.clock()
	local ok, wait = Follow.resume(tostring(script.name), task.thread)
	finish(script, "sequences", began)
	own.task = outer
	if not ok then
		Log.err(LOG_NAME, tostring(script.name) .. " stopped a sequence: " .. tostring(wait))
	end
	task.left += math.max(ok and tonumber(wait) or 0, Motion.STEP)
	task.done = task.done or coroutine.status(task.thread) == "dead"
end

local function begin(script, work, endsWithVisit)
	local task = { thread = coroutine.create(work), left = 0, endsWithVisit = endsWithVisit }
	table.insert(inside(script).tasks, task)
	resume(script, task)
	return task
end

function Base:start(work)
	local outer = inside(self).task
	return begin(self, work, outer and outer.endsWithVisit)
end

local function play(script, method, ...)
	if script[method] == nil then
		return
	end
	local told = table.pack(...)
	script:start(function()
		script[method](script, table.unpack(told, 1, told.n))
	end)
end

@moments@
function Base:stop(task)
	task.done = true
end

function Base:wait(seconds)
	if inside(self).task == nil then
		error("wait only works inside self:start", 2)
	end
	coroutine.yield(seconds)
end

function Base:after(seconds, work)
	return self:start(function()
		self:wait(seconds)
		work()
	end)
end

function Base:every(seconds, work)
	return self:start(function()
		while true do
			self:wait(seconds)
			work()
		end
	end)
end

function Base:pause(reason)
	Events.fire("stagekit:pause", tostring(self.name) .. ": " .. tostring(reason or "paused"))
end

function Base:body()
	local id = inside(self).id
	local actor = id and ActorClass.find_any(id)
	return actor and Hooks.actorView(actor)
end

function Base:vanish()
	local id = inside(self).id
	local actor = id and ActorClass.find_any(id)
	if actor then
		ActorClass.remove_actor(actor)
	end
end

function Base:playScene(number)
	Memory.playScene(number)
end

function Base:expect(isTrue, wanted)
	if not isTrue then
		error("expected " .. tostring(wanted or "something else"), 2)
	end
end

local function spotOf(point)
	return vector.create(point.x, point.y, point.z)
end

function Base:showLine(from, to, color)
	table.insert(inside(self).shapes, { from = spotOf(from), to = spotOf(to), color = color })
end

function Base:showBall(center, radius, color)
	table.insert(inside(self).shapes, { from = spotOf(center), radius = radius, color = color })
end

local function advance(script, delta)
	local own = inside(script)
	own.shapes = {}
	for _, task in ipairs(table.clone(own.tasks)) do
		task.left -= delta
		if task.left < delta / 2 and not task.done then
			resume(script, task)
		end
	end
	for index = #own.tasks, 1, -1 do
		if own.tasks[index].done then
			table.remove(own.tasks, index)
		end
	end
end

local function instance(scripts, name, place)
	local script = scripts[name]
	local own = table.clone(script.properties or {})
	own.name = own.name or name
	local listeners = {}
	for key, value in pairs(place and place.values or {}) do
		if type(value) == type(own[key]) then
			own[key] = value
		end
	end
	for _, link in ipairs(place and place.links or {}) do
		setmetatable(link, Link)
		if link.method == "" then
			own[link.name] = link
		else
			listeners[link.name] = listeners[link.name] or {}
			table.insert(listeners[link.name], link)
		end
	end
	return setmetatable(own, {
		tasks = {},
		listeners = listeners,
		shapes = {},
		__index = function(_, key)
			local found = script[key]
			return if found == nil then Base[key] else found
		end,
	})
end

local function heightFrom(spot, home)
	local beside = math.abs(home.x - spot.x) < 1 and math.abs(home.z - spot.z) < 1
	return beside and math.abs(home.y - spot.y) or math.huge
end

local FIND_KIND = "_Z17dStage_searchNamePKc"
local PROCESS, ARGUMENT = Memory.offsetIn("dStage_objectNameInf", "procname"), Memory.offsetIn("dStage_objectNameInf", "argument")
local kinds = {}

local function kindNamed(name)
	if kinds[name] == nil then
		local found = Mixin.call(FIND_KIND, { "ptr" }, { Mixin.cstr(name) })
		kinds[name] = if found then { process = Mixin.read(found, PROCESS, "i16"), argument = Mixin.read(found, ARGUMENT, "i8") } else false
	end
	return kinds[name]
end

local function isNamed(actor, name)
	local kind = kindNamed(name)
	return not kind or kind.process == Actors.proc_of(actor) and kind.argument == Hook.View("fopAc_ac_c", actor).argument
end

local function isMeant(place, actor, home)
	return (place.room == nil or place.room == home.roomNo) and (place.actor == nil or isNamed(actor, place.actor))
end

local function isTaken(id)
	return id ~= nil and ActorClass.find_any(id) ~= nil
end

local function scriptAt(stage, actor, home)
	local found, nearest = nil, NEAR
	for _, place in ipairs(stage.placed) do
		local height = heightFrom(place, home.pos)
		if height < nearest and not isTaken(place.owner) and isMeant(place, actor, home) then
			found, nearest = place, height
		end
	end
	return found
end

local function meet(stage, actor, home, script)
	for _, place in ipairs(stage.placed) do
		for _, link in ipairs(place.links) do
			local height = heightFrom(link, home.pos)
			local isBetter = height < (link.height or NEAR) or height == link.height and not isTaken(link.id)
			if isBetter and isMeant(link, actor, home) then
				link.id, link.script, link.height = ActorClass.id_of(actor), script, height
			end
		end
	end
end

local function attach(name, script, component, actor, view)
	table.insert(running, { id = ActorClass.id_of(actor), name = name, script = script })
	inside(script).id = ActorClass.id_of(actor)
	call(script, "create", actor, view)
	local notice = momentsOf(script, actor, view)
	Actors.add_component(actor, component, {
		onExecute = function()
			if not (Clock.isBeat or script.everyStep) then
				return
			end
			Motion.STEP = if script.everyStep then Clock.step * Clock.BEAT else Clock.BEAT
			advance(script, Motion.STEP)
			notice()
			call(script, "execute", actor, view)
		end,
		onDraw = function()
			call(script, "draw", actor, view)
		end,
	})
end

local function onCreate(actor)
	if Actors.proc_of(actor) == nil then
		return
	end
	local view = Hooks.actorView(actor)
	local name = next(actorScripts) and ActorList.nameOf(actor)
	local script = nil
	if name and actorScripts[name] then
		script = instance(actorScripts, name)
		attach(name, script, MOD_ID .. " " .. name, actor, view)
	end
	local stage = stages[World.current_stage()]
	if stage == nil then
		return
	end
	local home = view.home
	local placed = scriptAt(stage, actor, home)
	if placed then
		placed.owner = ActorClass.id_of(actor)
		script = instance(stage.scripts, placed.script, placed)
		attach(placed.script, script, MOD_ID, actor, view)
	end
	meet(stage, actor, home, script)
end

local arrived = nil
local visit = nil
local isBetweenScenes = false
local everywhere = {}

local function startSystems()
	Motion.start(MOD_ID)
	for _, system in ipairs(systems) do
		local script = instance({ [system.name] = system.script }, system.name, system)
		table.insert(everywhere, script)
		call(script, "begin", MOD_ID)
	end
end

local function stopSystems()
	for _, script in ipairs(everywhere) do
		call(script, "finish")
	end
end

local function visitors()
	local all = table.clone(everywhere)
	table.insert(all, visit)
	return all
end

local function tellVisitors(method, ...)
	for _, script in ipairs(visitors()) do
		call(script, method, ...)
	end
end

local function forgetGone()
	for index = #running, 1, -1 do
		if not ActorClass.find_any(running[index].id) then
			table.remove(running, index)
		end
	end
end

local function eachScript(see)
	forgetGone()
	for _, script in ipairs(visitors()) do
		see({ id = 0, name = script.name, script = script, shapes = inside(script).shapes })
	end
	for _, one in ipairs(running) do
		see({ id = one.id, name = one.name, script = one.script, shapes = inside(one.script).shapes })
	end
end

local function runTest(script, name, actor, view)
	local before = table.clone(script)
	local problem = nil
	local task = script:start(function()
		local ok, why = pcall(script[name], script, actor, view)
		problem = if ok then nil else tostring(why)
	end)
	local spent = 0
	while not task.done and spent < LONGEST_TEST do
		script:wait(0)
		spent += Motion.STEP
	end
	if not task.done then
		script:stop(task)
		problem = "took longer than " .. LONGEST_TEST .. " seconds"
	end
	table.clear(script)
	for key, value in pairs(before) do
		script[key] = value
	end
	return { name = name, problem = problem }
end

local function onTest(request)
	eachScript(function(entry)
		if request.id or entry.name ~= request.script then
			return
		end
		request.id = entry.id
		local actor = ActorClass.find_any(entry.id)
		local view = actor and Hooks.actorView(actor)
		entry.script:start(function()
			for _, name in ipairs(request.names) do
				table.insert(request.results, runTest(entry.script, name, actor, view))
			end
			request.done = true
		end)
	end)
end

local function endVisit()
	if arrived == nil then
		return
	end
	tellVisitors("leave")
	for _, script in ipairs(visitors()) do
		for _, task in ipairs(inside(script).tasks) do
			task.done = task.done or task.endsWithVisit
		end
	end
	arrived, visit = nil, nil
	forgetGone()
end

local function beginVisit(arrival)
	local stage = stages[World.current_stage()]
	arrived = arrival
	visit = stage and stage.scripts.stage and instance(stage.scripts, "stage")
	for _, script in ipairs(visitors()) do
		if script.enter then
			begin(script, function()
				script:enter()
			end, true)
		end
	end
end

local function onSceneUnload()
	isBetweenScenes = true
	endVisit()
end

local function onSceneLoad()
	isBetweenScenes = false
end

function M:tick(delta)
	local link = if isBetweenScenes then nil else Player.actor()
	local arrival = if link then ActorClass.id_of(link) else arrived
	if arrival ~= arrived then
		endVisit()
		beginVisit(arrival)
	end
	local pace = { delta = delta }
	Events.fire("stagekit:pace", pace)
	Clock.isHeld = pace.delta <= 0
	if pace.delta <= 0 then
		return
	end
	Motion.STEP = pace.delta
	for _, script in ipairs(visitors()) do
		advance(script, pace.delta)
		call(script, "tick", pace.delta)
	end
end
