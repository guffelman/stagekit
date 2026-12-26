local Conditions = require("stagekit_moves.conditions")

local CLOSE_ENOUGH = 3
local CHAINS, RESTS = 6, 12

local M = {}
local lines = setmetatable({}, { __mode = "k" })

local function blame(where, text)
	error(`{where}: {text}`, 0)
end

local function distance(a, b)
	local last = {}
	for at = 0, #b do
		last[at] = at
	end
	for i = 1, #a do
		local row = { [0] = i }
		for j = 1, #b do
			local swap = last[j - 1] + (if string.byte(a, i) == string.byte(b, j) then 0 else 1)
			row[j] = math.min(last[j] + 1, row[j - 1] + 1, swap)
		end
		last = row
	end
	return last[#b]
end

local function guess(word, ...)
	local found, near = nil, CLOSE_ENOUGH
	for _, words in { ... } do
		for known in words do
			local away = distance(string.lower(word), string.lower(known))
			if away < near or away == near and found and known < found then
				found, near = known, away
			end
		end
	end
	return if found then `, did you mean {found}?` else ""
end

local function listed(words)
	local all = {}
	for word in words do
		table.insert(all, word)
	end
	table.sort(all)
	return table.concat(all, ", ")
end

local forms = {}

function forms.span(value)
	return type(value) == "table"
		and type(value[1]) == "number"
		and type(value[2]) == "number"
		and value[1] < value[2],
		"needs two frames, the smaller one first"
end

function forms.blend(value)
	return type(value) == "number" and value >= 1, "needs a blend of 1 or more, or Link jumps to the pose"
end

function forms.rule(value)
	return type(value) == "boolean" or Conditions.is(value), "needs true, false or a condition"
end

local function checkValue(where, name, value, form)
	local ok, wants
	if type(form) == "table" then
		ok = form[value] ~= nil
		wants = `is {tostring(value)}, but can be: {listed(form)}`
	elseif forms[form] then
		ok, wants = forms[form](value)
	else
		ok, wants = type(value) == form, `needs a {form}, got {type(value)}`
	end
	if not ok then
		blame(where, `{name} {wants}`)
	end
end

local function checkWhen(where, when)
	if type(when) ~= "table" or #when == 0 then
		blame(where, "when needs a list of at least one condition")
	end
	for at, one in when do
		if type(one) == "function" then
			blame(where, `condition {at} needs its number, like hold.A(4)`)
		elseif not Conditions.is(one) then
			blame(where, `condition {at} is not a condition`)
		end
	end
end

local function sortFrames(where, made, frames)
	table.sort(frames, function(a, b)
		return a.frame < b.frame
	end)
	for _, one in frames do
		if type(one.act) ~= "function" and not (type(one.act) == "table" and one.act.event) then
			blame(where, `frame {one.frame} needs hit, leap, sound, voice or a function`)
		elseif made.length and one.frame > made.length then
			blame(where, `frame {one.frame} comes after the end, length is {made.length}`)
		end
	end
	made.frames = frames
end

local function fill(where, given, spec, made)
	local needs, takes = spec.needs or {}, spec.takes or {}
	local frames = {}
	for name, value in spec.gives do
		made[name] = value
	end
	for name, value in given do
		if type(name) == "number" then
			table.insert(frames, { frame = name, act = value })
		elseif name == "when" then
			made.when = value
		else
			local form = needs[name] or takes[name]
			if not form then
				blame(where, `there is no {name} here{guess(name, needs, takes)}`)
			end
			checkValue(where, name, value, form)
			made[name] = value
		end
	end
	for name in needs do
		if made[name] == nil then
			blame(where, `{name} is missing`)
		end
	end
	return frames
end

function M.line(level)
	local file, line = debug.info(level + 1, "sl")
	return `{file}:{line}`
end

function M.move(kind, spec, given, where)
	local made = { kind = kind, event = if spec.onFrame then kind else nil }
	local frames = fill(where, given, spec, made)
	if made.when or not spec.onFrame then
		checkWhen(where, made.when)
	end
	if kind == "cut" then
		made.chain = made.chain or made.strike[2] + CHAINS
		made.rest = made.rest or math.min(made.length, made.strike[2] + RESTS)
	end
	if made.strike and made.length and made.strike[2] > made.length then
		blame(where, `the strike ends after the move, length is {made.length}`)
	end
	sortFrames(where, made, frames)
	lines[made] = where
	return made
end

function M.event(name, spec, given, where)
	local made = { event = name }
	fill(where, given, spec, made)
	if made.when then
		checkWhen(where, made.when)
	end
	return made
end

local function covers(first, later)
	local names = {}
	for _, one in later.when do
		names[one.name] = true
	end
	for _, one in first.when do
		if not names[one.name] then
			return false
		end
	end
	return true
end

local RULES = { repeats = "table", remember = "number", juggles = "number", sinks = "number", toughness = "number" }
local USUAL = { repeats = { 1, 0.75, 0.5 }, remember = 3, juggles = 5, sinks = 0.85, toughness = 1 }

local function rules(where, given)
	local made = table.clone(USUAL)
	for name, value in given or {} do
		if not RULES[name] then
			blame(where, `balance has no {name}{guess(name, RULES)}`)
		end
		checkValue(where, name, value, RULES[name])
		made[name] = value
	end
	return made
end

function M.set(given, where)
	local seen, found, hits = {}, {}, 0
	for at, name in given.order do
		local move = given.moves[name]
		if not move then
			blame(where, `order names {name}, which is not a move{guess(name, given.moves)}`)
		elseif seen[name] then
			blame(where, `order names {name} twice`)
		end
		seen[name] = true
		checkWhen(lines[move], move.when)
		for _, one in move.when do
			move.answers = move.answers or one.asks
			if one.hit then
				hits = math.max(hits, one.hit)
				found[one.hit] = true
			end
		end
		for before = 1, at - 1 do
			local first = given.order[before]
			if covers(given.moves[first], move) then
				blame(lines[move], `{name} can never start, {first} comes first and wants no more than it. Put {name} above {first}`)
			end
		end
	end
	for hit = 1, hits do
		if not found[hit] then
			blame(where, `the combo has {hits} hits, but none for combo({hit})`)
		end
	end
	for name, move in given.moves do
		if not seen[name] then
			blame(lines[move] or where, `{name} is missing in order`)
		end
		move.name = name
	end
	return {
		name = given.name,
		order = given.order,
		moves = given.moves,
		hits = hits,
		styles = given.styles or {},
		balance = rules(where, given.balance),
	}
end

return M
