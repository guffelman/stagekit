--!nocheck
local Creature = require("stagekit_creature")
local Tactics = require("creatures/shared/tactics")

local AWAKE, NEAR, CLOSE = 1.5, 0.3, 0.8
local FAR = 2.5
local WALK = 0.45
local VIEW = 1.2
local HOME = 40
local LIE = 0.7
local WAITING, ORBIT, EASY = 1.3, 0.9, 0.15
local SIDE_TIME = { 1.2, 2.8 }
local ROOM, LONGEST_RETREAT = 1.5, 2
local FRONT, DANGER = 1.1, 1.3
local HOLD_TIME, HOLD_PACE, HOLD_EASE, LATE = { 0.15, 0.5 }, 0.15, 0.4, 0.6
local PATIENCE = 0.4
local FORGETS = 2
local FLOW, LONGEST_STRING = 8, 5
local BACKS, HASTE, TRACKS, LUNGES = -9, 1.35, 0.05, 0.5
local LEAD = 12
local CHARGE_PACE, LONGEST_CHARGE = 0.06, 2.2
local WITS, PRESSES, WEAK = 0.3, 0.75, 0.35
local RECOIL = 0.8
local DODGES = { "stepBack", "stepLeft", "stepRight" }
local SIDES = {
	Left = { 4, 6, 16, 22, 23, 37 },
	Right = { 3, 8, 17, 21, 24, 38 },
	High = { 1, 5, 7, 10, 18, 19, 20, 39 },
	Low = { 2, 26, 31, 32, 33 },
}
local SIDE_OF = {}
for side, cuts in pairs(SIDES) do
	for _, cut in ipairs(cuts) do
		SIDE_OF[cut] = side
	end
end

local Fighter = {}
Fighter.__index = Fighter

Fighter.sounds = {}
Fighter.voice = {}
Fighter.stands = 0.62
Fighter.moves = {
	attack = { from = 0.44, to = 0.58, reach = 1, width = 0.8, power = 1 },
	sweep = { from = 0.4, to = 0.58, reach = 0.95, width = 1.4, power = 1 },
	slam = { from = 0.48, to = 0.54, reach = 1.4, width = math.pi, power = 2, heavy = true, pounds = 1.6 },
}
Fighter.force = 1
Fighter.lockRange = "near"
Fighter.skill = { guard = 0, dodge = 0, chain = 0, feint = 0, mix = 0, punish = 0, read = 0, poise = 1 }

local function between(range)
	return range[1] + math.random() * (range[2] - range[1])
end

local function namesOf(moves)
	local out = {}
	for name in pairs(moves) do
		table.insert(out, name)
	end
	return out
end

function Fighter.new()
	return setmetatable({}, Fighter)
end

function Fighter:create(actor)
	self.body = Creature.of(actor)
	self.body.sounds, self.body.voice, self.body.room = self.sounds, self.voice, self.room
	self.life, self.pace, self.struck, self.calmFor = self.health, 1, 0, 0
	self.tactics = Tactics.new(self.moves, function(name)
		return self.body:has(name) and self.body:framesOf(name)
	end)
	self.side, self.sideFor, self.drift, self.string = 1, 0, vector.zero, 0
	if self.body:isSwitch(self.switch) then
		self.body:remove()
		return
	end
	self.body:beFoe(self.lockRange)
	self:decide(self.think)
end

function Fighter:decide(work)
	if self.mind then
		self:stop(self.mind)
	end
	self.isStriking, self.isGuarding, self.isDodging, self.isHurt, self.isSpent = false, false, false, false, false
	self.body:endSwing()
	self.body:stopAim()
	self.mind = self:start(function()
		work(self)
		self:think()
	end)
end

function Fighter:think()
	while true do
		local link = self.body:link()
		if link == nil or self.body:isPaused() then
			self.body:play("idle")
		elseif self:notices(link) then
			self:fight(link)
		else
			self:goHome()
		end
		self:wait(0)
	end
end

function Fighter:notices(link)
	local _, far = self.body:wayTo(link)
	if self.awake then
		self.awake = far < self.sight * AWAKE
		if not self.awake then
			self.body:watch(false)
			self:giveUp()
		end
	elseif far < self.sight * NEAR or self.body:sees(link, self.sight, VIEW) then
		self.awake = true
		self.body:watch(true)
		self:emit("noticed")
		self:greet()
	end
	return self.awake
end

function Fighter:greet()
	self.body:sound("notice")
end

function Fighter:giveUp() end

function Fighter:walkTo(goal, near, speed)
	local way, far = self.body:wayTo(goal)
	if far < near then
		return true
	end
	local runs = far > near * FAR and speed == self.speed
	self.body:face(way, 0.15)
	self.body:move(self.body:forward(), if runs then speed * self.pace else speed * self.pace * WALK)
	self.body:play(if runs and self.body:has("run") then "run" else "walk", self.pace)
	return false
end

function Fighter:goHome()
	if self:walkTo(self.body.home, HOME, self.speed * WALK) then
		self.body:play("idle")
	end
end

function Fighter:hasTurn()
	local other = Fighter.attacker
	if other == nil or other.life <= 0 or not other.awake or not Creature.present[other.body] then
		Fighter.attacker = self
	end
	return Fighter.attacker == self
end

function Fighter:circle(link)
	local way, far = self.body:wayTo(link)
	self.sideFor -= Creature.STEP
	if self.sideFor <= 0 then
		self.side, self.sideFor = if math.random() < 0.5 then 1 else -1, between(SIDE_TIME)
	end
	local around = vector.create(way.z, 0, -way.x) * self.side
	local waits = if self.body:linkLife() < WEAK then WAITING * PRESSES else WAITING
	local ahead = math.clamp((far - self.reach * waits) / self.reach, -1, 1)
	self.drift += (way * ahead + around * ORBIT - self.drift) * EASY
	self.body:face(way, 0.2)
	self.body:move(self.drift, self.speed * WALK)
	local strafe = if self.side > 0 then "strafeLeft" else "strafeRight"
	self.body:play(if ahead < ORBIT and self.body:has(strafe) then strafe else "walk", self.pace)
end

function Fighter:fight(link)
	if not self:hasTurn() then
		self:circle(link)
		return
	end
	local name = self:choose()
	if name == nil then
		self:walkTo(link, self.reach * CLOSE, self.speed)
		return
	end
	self.string = 0
	if self:attack(name) == "hit" and not self.skill.presses then
		self:giveRoom()
	end
	Fighter.attacker = nil
	self:rest(self.pause / self.pace)
end

function Fighter:chance(name)
	return math.random() < (self.skill[name] or 0)
end

function Fighter:farFromLink()
	local link = self.body:link()
	local _, far = self.body:wayTo(link or self.body.home)
	return far / self.reach
end

function Fighter:fits(name, far, side)
	local move = self.moves[name]
	return name ~= self.lastMove
		and far >= (move.near or 0)
		and far <= (move.far or CLOSE)
		and (side == nil or move.starts == side)
end

function Fighter:situation()
	local link = self.body:link() or self.body.home
	local way, far = self.body:wayTo(link)
	return {
		far = far / self.reach,
		behind = math.acos(math.clamp(vector.dot(self.body:forward(), way), -1, 1)),
		act = self.body:linkDoes(),
		linkLife = self.body:linkLife(),
		life = self.life / self.health,
		wits = self.skill.wits or WITS,
	}
end

function Fighter:options(now)
	if self.slots then
		return Tactics.slotFor(self.slots, now)
	end
	self.everyMove = self.everyMove or namesOf(self.moves)
	return self.everyMove
end

function Fighter:pick(side)
	local now = self:situation()
	local name = self.tactics:choose(self:options(now) or {}, now, function(option)
		return self:fits(option, now.far, side)
	end)
	self.lastMove = name or self.lastMove
	return name
end

function Fighter:choose()
	local name = self:pick()
	if name == nil then
		self.lastMove = nil
	end
	return name
end

function Fighter:watchLink(pace, frames)
	local link = self.body:linkSoon(frames or 0)
	if link then
		self.body:face((self.body:wayTo(link)), pace)
	end
end

function Fighter:framesTo(share)
	return math.max(0, share - self.body:progress()) * self.body:framesOf(self.body.motion) / self.pace
end

function Fighter:approach(move, left)
	local _, far = self.body:wayTo(self.body:linkSoon(math.min(left, LEAD)) or self.body.home)
	local gap = far - (move.stands or self.stands) * self.reach
	local speed = math.clamp(gap / math.max(left, 1) * HASTE, BACKS, move.closes)
	self.body.isStriding = true
	self.body:move(self.body:forward(), speed)
end

function Fighter:lunge(move)
	local gap = (self:farFromLink() - (move.stands or self.stands)) * self.reach
	if gap > 0 then
		self.body.isStriding = move.runs == true
		self.body:move(self.body:forward(), math.min(move.lunge, gap), LUNGES)
	end
end

function Fighter:holdsBack(late)
	if not late then
		return false
	elseif self.holdFor > 0 then
		self.holdFor -= Creature.STEP
		return true
	elseif self.patience > 0 and self.body:linkAct() == "roll" then
		self.patience -= Creature.STEP
		return true
	end
	return false
end

function Fighter:windUp(move, hit)
	self.holdFor = if self:chance("feint") then between(HOLD_TIME) else 0
	self.patience = if self:chance("read") then PATIENCE else 0
	if not move.area and not hit.area then
		self.body:aimAt(hit.from, hit.to)
	end
	repeat
		local left = self:framesTo((hit.from + hit.to) / 2)
		self:watchLink(move.turns or 0.25, math.min(left, LEAD) * (self.skill.wits or WITS))
		if move.closes and self.body:progress() > (move.leaps or 0) then
			self:approach(move, left)
		end
		local holds = self:holdsBack(self.body:progress() > hit.from * LATE)
		local speed = if holds then self.pace * HOLD_PACE else self.pace
		self.body.speed += (speed - self.body.speed) * HOLD_EASE
		self:wait(0)
	until self.body:progress() >= hit.from
	self.body.speed = self.pace
end

function Fighter:touch(move, hit)
	local damage = self.damage * self.force * move.power
	if move.area or hit.area or not self.body:hasEdge() then
		return self.body:strike(self.reach * move.reach, move.width, damage, move.heavy, self.knocks)
	end
	return self.body:cut(damage, move.heavy, self.knocks)
end

function Fighter:awaitLink()
	local left = LONGEST_CHARGE
	while left > 0 and not self.body:canHurt() do
		self:watchLink(0.2)
		left -= Creature.STEP
		self:wait(0)
	end
end

function Fighter:cast(move, hit)
	self.body.speed = self.pace * CHARGE_PACE
	self:awaitLink()
	self.body.speed = self.pace
	self.body:sound(move.sound or "swing")
	self[move.casts](self, self.damage * self.force * move.power)
	self:playTill(hit.to)
	return "cast"
end

function Fighter:swing(move, hit)
	if move.casts then
		return self:cast(move, hit)
	end
	local result = nil
	self.body:startSwing()
	self.body:sound("swing")
	if move.stirs then
		self.body:dust(self.body:spot(), move.stirs)
	end
	repeat
		self:watchLink(TRACKS)
		if move.lunge then
			self:lunge(move)
		elseif move.retreats then
			self.body:move(-self.body:forward(), move.retreats, LUNGES)
		end
		result = result or self:touch(move, hit)
		self:wait(0)
	until result == "parried" or self.body:progress() >= hit.to
	self.body:endSwing()
	self.body:stopAim()
	if move.pounds and result ~= "parried" then
		self.body:sound("slam")
		self.body:pound(self.reach * 0.7, move.pounds)
	end
	return result
end

function Fighter:followUp(move)
	if move.leaves == nil or self.string >= LONGEST_STRING or not self:chance("chain") then
		return nil
	end
	return self:pick(move.ends)
end

function Fighter:flow(move, name)
	repeat
		self:watchLink(0.2)
		self:wait(0)
	until self.body:progress() >= move.leaves
	self.string += 1
	return self:attack(name, self.moves[name].enters)
end

function Fighter:attack(name, start)
	local move = self.moves[name]
	self.isStriking = true
	self.tactics:used(name)
	self.body:play(name, self.pace, start and FLOW, start)
	local result = nil
	for _, hit in ipairs(move.hits or { move }) do
		self:windUp(move, hit)
		result = self:swing(move, hit) or result
		if result == "parried" then
			self.isStriking = false
			self:recoil()
			return result
		end
	end
	self.tactics:learn(name, result)
	if result == "blocked" then
		self.body:mark(false)
	end
	local after = self:followUp(move)
	if after then
		return self:flow(move, after)
	end
	self.isSpent = true
	self:finish()
	self.isStriking, self.isSpent = false, false
	return result
end

function Fighter:recoil()
	self:clash()
	self.isHurt = true
	self.body:play("hurt", RECOIL, 2)
	self:finish()
	self.isHurt = false
end

function Fighter:clash()
	self.body:mark(false)
	self.body:sparks(self.body:chest() + self.body:forward() * self.body:wide(), 1)
end

function Fighter:giveRoom()
	local left = LONGEST_RETREAT
	local link = self.body:link()
	while link and left > 0 do
		local way, far = self.body:wayTo(link)
		if far > self.reach * ROOM then
			return
		end
		local home = self.body:wayTo(self.body.home)
		self.body:face(way, 0.15)
		self.body:move(home * 0.5 - way, self.speed * WALK)
		self.body:play("walk", self.pace)
		left -= Creature.STEP
		self:wait(0)
		link = self.body:link()
	end
end

function Fighter:finish()
	repeat
		self:wait(0)
	until self.body:isDone()
end

function Fighter:playTill(share)
	repeat
		self:wait(0)
	until self.body:progress() >= share
end

function Fighter:isTempted()
	local act = self.body:linkAct()
	local starts = act ~= nil and act ~= self.lastAct
	self.lastAct = act
	return starts and self:chance("punish")
end

function Fighter:rest(seconds)
	while seconds > 0 and not self:isTempted() do
		local link = self.body:link()
		if link and self.skill.prowls then
			self:circle(link)
		else
			self.body:play("idle")
			self:watchLink(0.1)
		end
		seconds -= Creature.STEP
		self:wait(0)
	end
end

function Fighter:execute()
	if self.body == nil or self.life <= 0 then
		return
	end
	self.calmFor += Creature.STEP
	if self.calmFor > FORGETS then
		self.struck = 0
	end
	local hit = self.body:hurt()
	if hit then
		self:suffer(hit)
	else
		self:watchSword()
	end
end

function Fighter:watchSword()
	local cut = self.body:linkCut()
	local starts = cut ~= 0 and cut ~= self.lastCut
	self.lastCut = cut
	if not starts or not self.awake or self:isBusy() or self:farFromLink() > DANGER then
		return
	end
	if self:chance("dodge") then
		self:decide(self.dodge)
	elseif self:facesLink() and self:chance("guard") then
		self:decide(self.guard)
	end
end

function Fighter:isBusy()
	return self.isStriking or self.isHurt or self.isDodging or self.isGuarding
end

function Fighter:facesLink()
	local link = self.body:link()
	return link ~= nil and self.body:sees(link, math.huge, FRONT)
end

function Fighter:guard()
	local clip = self:sided("parry", self.body:linkCut(), "guard")
	if not self.body:has(clip) then
		return
	end
	self.isGuarding = true
	self.body:play(clip, 1, 2)
	self:finish()
	self.isGuarding = false
end

function Fighter:dodge()
	local able = {}
	for _, name in ipairs(DODGES) do
		if self.body:has(name) then
			table.insert(able, name)
		end
	end
	if #able == 0 then
		return
	end
	local name = able[math.random(#able)]
	local forward = self.body:forward()
	local ways = {
		stepBack = -forward,
		stepLeft = vector.create(forward.z, 0, -forward.x),
		stepRight = vector.create(-forward.z, 0, forward.x),
	}
	self.isDodging = true
	self.body:play(name, 1, 2)
	repeat
		self.body:move(ways[name], self.speed * 2.2 * (1 - self.body:progress()), LUNGES)
		self:watchLink(0.2)
		self:wait(0)
	until self.body:isDone()
	self.isDodging = false
end

function Fighter:suffer(hit)
	self.awake, self.calmFor = true, 0
	if self.isGuarding and self:facesLink() then
		self:parry()
		return
	end
	self.body:mark(true)
	if self:lose(hit.damage) then
		return
	end
	self.struck += 1
	if self.isSpent and self.struck >= (self.skill.temper or math.huge) then
		self.struck = 0
		self:decide(self.breakOut)
		return
	end
	local holds = self.isHurt or (self.isStriking and self.skill.steady)
	if self.struck >= self.skill.poise and not holds then
		self.struck = 0
		self:decide(function()
			self:flinch(hit)
		end)
	end
end

function Fighter:answer()
	local name = self:choose()
	if name then
		self.string = 0
		self:attack(name, self.moves[name].enters)
	end
end

function Fighter:breakOut()
	self:dodge()
	self:answer()
end

function Fighter:parry()
	self:clash()
	self:decide(self.answer)
end

function Fighter:lose(damage)
	self.life -= damage
	local isOver = self.life <= 0
	if isOver then
		self:decide(self.die)
	end
	return isOver
end

function Fighter:sided(name, cut, plain)
	local side = SIDE_OF[cut]
	local clip = side and name .. side
	return if clip and self.body:has(clip) then clip else plain
end

function Fighter:flinch(hit)
	self.isHurt = true
	self.body:play(self:sided("hurt", hit.cut, "hurt"), 1, 2)
	self:finish()
	self.isHurt = false
end

function Fighter:die()
	self.body:calm()
	self.body:play("die")
	self:finish()
	self:wait(LIE)
	self.body:setSwitch(self.switch)
	self:emit("beaten")
	self.body:vanish()
	self:wait(1)
end

return Fighter
