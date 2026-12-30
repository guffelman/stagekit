local Any = {}

local function any()
	return setmetatable({}, Any)
end

for _, act in { "__index", "__call", "__add", "__sub", "__mul", "__div", "__mod", "__pow", "__unm", "__concat" } do
	Any[act] = any
end

return any()
