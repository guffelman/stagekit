local TAKES = {
	name = "string",
	key = "string",
	number = "number",
	found = "string",
	text = "string",
	model = "string",
	picture = "string",
	use = "string or function",
	onFound = "function",
	onUsed = "function",
	onGiven = "function",
}

local function distance(from, to)
	local row = {}
	for at = 0, #to do
		row[at] = at
	end
	for i = 1, #from do
		local corner = row[0]
		row[0] = i
		for j = 1, #to do
			local change = if string.byte(from, i) == string.byte(to, j) then corner else corner + 1
			corner = row[j]
			row[j] = math.min(change, row[j] + 1, row[j - 1] + 1)
		end
	end
	return row[#to]
end

local function closest(word)
	local best, least = nil, 4
	for name in TAKES do
		local away = distance(string.lower(word), string.lower(name))
		if away < least or away == least and best and name < best then
			best, least = name, away
		end
	end
	return if best then `, did you mean {best}?` else ""
end

return function(item, level)
	level += 1
	if type(item) ~= "table" or type(item.name) ~= "string" or item.name == "" then
		error("an item needs a name", level)
	end
	for field, value in item do
		local wants = TAKES[field]
		if wants == nil then
			error(`{item.name} has no {field}{closest(tostring(field))}`, level)
		elseif not string.find(wants, type(value), 1, true) then
			error(`{field} of {item.name} must be a {wants}`, level)
		end
	end
	local made = table.clone(item)
	made.key = item.key or string.gsub(string.gsub(string.lower(item.name), "[^%w]+", "_"), "^_*(.-)_*$", "%1")
	return made
end
