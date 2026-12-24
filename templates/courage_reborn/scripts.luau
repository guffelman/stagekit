
local function call(script, method, ...)
	if script[method] == nil then
		return
	end
	local ok, problem = pcall(script[method], script, ...)
	if not ok then
		Log.err(LOG_NAME, tostring(script.name) .. ":" .. method .. " stopped: " .. tostring(problem))
		script[method] = function() end
	end
end

local function instance(scripts, name)
	return setmetatable({ name = name }, { __index = scripts[name] })
end

local function scriptAt(stage, home)
	local found, nearest = nil, 200
	for _, place in ipairs(stage.placed) do
		local height = math.abs(home.y - place.y)
		if math.abs(home.x - place.x) < 1 and math.abs(home.z - place.z) < 1 and height < nearest then
			found, nearest = place.script, height
		end
	end
	return found
end

local function attach(script, component, actor, view)
	call(script, "create", actor, view)
	Actors.add_component(actor, component, {
		onExecute = function()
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
	if name and actorScripts[name] then
		attach(instance(actorScripts, name), MOD_ID .. " " .. name, actor, view)
	end
	local stage = stages[World.current_stage()]
	local placed = stage and scriptAt(stage, view.home.pos)
	if placed then
		attach(instance(stage.scripts, placed), MOD_ID, actor, view)
	end
end

local visited = nil
local visit = nil

function M:tick(delta)
	local here = World.current_stage()
	if here ~= visited then
		if visit then
			call(visit, "leave")
		end
		local stage = stages[here]
		visited = here
		visit = stage and stage.scripts.stage and instance(stage.scripts, "stage")
		if visit then
			call(visit, "enter")
		end
	end
	if visit then
		call(visit, "tick", delta)
	end
end
