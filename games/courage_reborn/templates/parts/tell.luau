
local function tellScripts(method, ...)
	local told = table.pack(...)
	eachScript(function(entry)
		call(entry.script, method, table.unpack(told, 1, told.n))
	end)
end

local function eachScriptOf(actor, see)
	local id = ActorClass.id_of(actor)
	eachScript(function(entry)
		if entry.id == id then
			see(entry.script)
		end
	end)
end

local function tellActor(actor, method, ...)
	local told = table.pack(...)
	local answer = nil
	eachScriptOf(actor, function(script)
		if script[method] ~= nil then
			script:start(function()
				answer = script[method](script, table.unpack(told, 1, told.n)) or answer
			end)
		end
	end)
	return answer
end

local function hears(actor, method)
	local found = false
	eachScriptOf(actor, function(script)
		found = found or script[method] ~= nil
	end)
	return found
end
