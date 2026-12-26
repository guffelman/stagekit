(function()
	local Events = require("Petrichor.Events")
	local seen = { name = @name@, version = @version@, steps = {}, values = {} }
	local nothing, something = { "nothing" }, { "something" }
	local function kept(value)
		local kind = type(value)
		if value == nil then
			return nothing
		elseif kind == "table" and getmetatable(value) == nil and #value > 0 then
			return { "a list of " .. #value }
		elseif kind == "table" or kind == "userdata" or kind == "function" then
			return something
		end
		return value
	end
	local function step(at)
		if not seen.open then
			Events.fire("stagekit:flow", seen)
		end
		local steps = seen.steps
		steps[at] = (steps[at] or 0) + 1
		if seen.pause == at then
			seen.paused = at
			Events.fire("stagekit:pause", seen.name .. " reached the marked card")
		end
	end
	local function see(first, last, ...)
		local values = seen.values
		local own = values[first]
		if not own then
			own = {}
			values[first] = own
		end
		own[last] = kept((...))
		local force = seen.force
		if force and force[1] == first and force[2] == last then
			seen.force = nil
			return true
		end
		return ...
	end
	return { step = step, see = see }
end)()
