local STICK_HELD, BEHIND, AHEAD = 0.3, math.rad(125), math.rad(50)

local M = {}
local words = {}
local tests = {}

function M.make(name, test, button, spends)
	local made = { name = name, button = button, spends = spends }
	tests[made] = test
	return made
end

function M.flag(name)
	return M.make(name, function(now)
		return now[name] == true
	end)
end

function M.asked(name, test)
	local made = M.make(name, test or function(now)
		return now.asked == name
	end)
	made.asks = true
	return made
end

local function forButtons(kind, make)
	local each = {}
	for _, button in { "A", "B" } do
		each[button] = make(button, `{kind}.{button}`)
	end
	return table.freeze(each)
end

function M.holds(one, now)
	return tests[one](now)
end

function M.is(one)
	return tests[one] ~= nil
end

M.words = words
words.ready, words.armed, words.locked = M.flag("ready"), M.flag("armed"), M.flag("locked")
words.airborne, words.healthy = M.flag("airborne"), M.flag("healthy")

words.moving = M.make("moving", function(now)
	return now.stick > STICK_HELD
end)
words.still = M.make("still", function(now)
	return now.stick <= STICK_HELD
end)
words.back = M.make("back", function(now)
	return now.lean ~= nil and now.lean > BEHIND
end)
words.toward = M.make("toward", function(now)
	return now.lean ~= nil and now.lean < AHEAD
end)

words.press = forButtons("press", function(button, name)
	return M.make(name, function(now)
		return now.pressed[button]
	end, button)
end)
words.tap = forButtons("tap", function(button, name)
	return M.make(name, function(now)
		return now.tapped[button]
	end, button)
end)
words.hold = forButtons("hold", function(button, name)
	return function(ticks)
		return M.make(`{name}({ticks})`, function(now)
			local held = now.ages[button]
			return held ~= nil and held >= ticks
		end, button, true)
	end
end)

function words.between(near, far)
	return M.make(`between({near}, {far})`, function(now)
		return now.near ~= nil and now.near > near and now.near < far
	end)
end

function words.style(name)
	return M.make(`style({name})`, function(now)
		return now.styles[name] == true
	end)
end

function words.either(...)
	local options, names = { ... }, {}
	for at, one in options do
		names[at] = one.name
	end
	return M.make(`either({table.concat(names, ", ")})`, function(now)
		for _, one in options do
			if M.holds(one, now) then
				return true
			end
		end
		return false
	end)
end

function words.check(name, test)
	return M.make(name, test)
end

return M
