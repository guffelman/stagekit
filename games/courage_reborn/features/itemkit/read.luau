local Define = require("define")

local made, taken = {}, {}

local Anything = setmetatable({}, {
	__index = function(self)
		return self
	end,
	__call = function(self)
		return self
	end,
})

local Items = setmetatable({}, {
	__index = function()
		return function() end
	end,
})

function Items.add(given)
	local item = Define(given, 2)
	if taken[item.key] then
		error(`two items are called {item.key}`, 2)
	end
	taken[item.key] = true
	for name, value in item do
		if type(value) == "function" then
			item[name] = true
		end
	end
	table.insert(made, item)
	return Anything
end

return {
	made = made,
	require = function(name)
		return if string.sub(name, -#"itemkit") == "itemkit" then Items else Anything
	end,
}
