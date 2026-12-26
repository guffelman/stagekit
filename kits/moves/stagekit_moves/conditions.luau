local MOST_HITS = 4
local STICK_HELD, BEHIND, AHEAD = 0.3, math.rad(125), math.rad(50)

local M = {}
local tests = {}

local function condition(name, test, button, spends)
	local made = { name = name, button = button, spends = spends }
	tests[made] = test
	return made
end

local function flag(name)
	return condition(name, function(now)
		return now[name] == true
	end)
end

local function asked(name, test)
	local made = condition(name, test or function(now)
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

M.ready, M.armed, M.locked = flag("ready"), flag("armed"), flag("locked")
M.airborne, M.cuttingAir, M.lofted = flag("airborne"), flag("cuttingAir"), flag("lofted")
M.parried = flag("parried")
M.healthy, M.juggling = flag("healthy"), flag("juggling")
M.clicking, M.finishing = flag("clicking"), flag("finishing")
M.charged, M.running, M.blocked = asked("charged"), asked("running"), asked("blocked")

M.moving = condition("moving", function(now)
	return now.stick > STICK_HELD
end)
M.still = condition("still", function(now)
	return now.stick <= STICK_HELD
end)
M.back = condition("back", function(now)
	return now.lean ~= nil and now.lean > BEHIND
end)
M.toward = condition("toward", function(now)
	return now.lean ~= nil and now.lean < AHEAD
end)

M.press = forButtons("press", function(button, name)
	return condition(name, function(now)
		return now.pressed[button]
	end, button)
end)
M.tap = forButtons("tap", function(button, name)
	return condition(name, function(now)
		return now.tapped[button]
	end, button)
end)
M.hold = forButtons("hold", function(button, name)
	return function(ticks)
		return condition(`{name}({ticks})`, function(now)
			local held = now.ages[button]
			return held ~= nil and held >= ticks
		end, button, true)
	end
end)

function M.between(near, far)
	return condition(`between({near}, {far})`, function(now)
		return now.near ~= nil and now.near > near and now.near < far
	end)
end

function M.released(ticks)
	return asked(`released({ticks})`, function(now)
		return now.asked == "released" and now.wound >= ticks
	end)
end

function M.combo(number)
	if type(number) ~= "number" or number < 1 or number > MOST_HITS or number % 1 ~= 0 then
		error(`combo goes from 1 to {MOST_HITS}, the game counts no further`, 2)
	end
	local made = asked(`combo({number})`, function(now)
		return now.asked == "combo" and now.combo == number
	end)
	made.hit = number
	return made
end

function M.airCombo(...)
	local numbers = { ... }
	return condition(`airCombo({table.concat(numbers, ", ")})`, function(now)
		return table.find(numbers, now.airCombo) ~= nil
	end, "B")
end

function M.airCycle(number, of)
	return condition(`airCycle({number}, {of})`, function(now)
		return now.airCombo ~= nil and (now.airCombo - 1) % of + 1 == number
	end, "B")
end

function M.shieldRaised(ticks)
	return condition(`shieldRaised({ticks})`, function(now)
		return now.shield <= ticks
	end)
end

function M.style(name)
	return condition(`style({name})`, function(now)
		return now.styles[name] == true
	end)
end

function M.either(...)
	local options, names = { ... }, {}
	for at, one in options do
		names[at] = one.name
	end
	return condition(`either({table.concat(names, ", ")})`, function(now)
		for _, one in options do
			if M.holds(one, now) then
				return true
			end
		end
		return false
	end)
end

function M.check(name, test)
	return condition(name, test)
end

return M
