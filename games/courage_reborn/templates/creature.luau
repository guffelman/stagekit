--!nocheck
local ActorClass = require("Courage.ActorClass")
local Aim = require("stagekit_creature_aim")
local Attention = require("Courage.Attention")
local Camera = require("Courage.Camera")
local Clock = require("stagekit_clock")
local Ease = require("stagekit_creature_ease")
local Gait = require("stagekit_creature_gait")
local GameEvents = require("Courage.GameEvents")
local Hook = require("Augment.Hook")
local Hurled = require("stagekit_hurled")
local Legs = require("stagekit_creature_legs")
local Memory = require("stagekit_memory")
local Meshes = require("stagekit_meshes")
local Mixin = require("Augment.Mixin")
local Model = require("Courage.Model")
local Motion = require("stagekit_motion")
local Player = require("Courage.Player")
local Particles = require("stagekit_particles")
local Pose = require("stagekit_creature_pose")
local Sounds = require("stagekit_sounds")
local Shake = require("stagekit_shake")
local Trail = require("stagekit_creature_trail")

local SMOKE = "_Z22fopAcM_createDisappearPK10fopAc_ac_cPK4cXyzhhh"
local SPOT = Memory.offsetIn("fopAc_ac_c", "current")
local CULL = Memory.offsetIn("fopAc_ac_c", "cullMtx")
local HIT_MARK, GLANCE_MARK = { 0x119, 0x11A, 0x11B }, { 0x117, 0x118 }
local HIT_SOUND, GLANCE_SOUND = 0x40000, 0x4000B
local MARK_SIZE = 1.2
local DUST, SPARKS = { 0xE7, 0x147, 0x148 }, { 0x32E }
local DUST_TINT = { 92, 80, 66, 255 }
local HEAVY = 260
local SWAY, GUST = "^sway%.", 0.09
local LIGHT = Memory.offsetIn("fopAc_ac_c", "tevStr")
local GONE = { sinks = 0.5 }
local MATERIAL_COLOR = 1
local FALLS, THROW, RISE, SPIN, LIES = 1.6, 16, 22, 0.24, 120
local CUT = Memory.offsetIn("daPy_py_c", "mCutType")
local SKILLS, BASH_SKILL = Memory.offsetIn("daPy_py_c", "mNoResetFlg3"), 8
local HURT_TIMER, LINK_MODE = Memory.offsetIn("daPy_py_c", "mDamageTimer"), Memory.offsetIn("daAlink_c", "mModeFlg")
local KNOCKED_DOWN = 8
local ACT = Memory.offsetIn("daAlink_c", "mProcID")
local DODGES, DODGE_STEPS = { [0x0E] = true, [0x11] = true, [0x0A] = true, [0x12] = true }, 11
local ACTS = { [0x0E] = "roll", [0x11] = "roll", [0x5E] = "aim", [0x5F] = "aim", [0x60] = "aim", [0x61] = "aim", [0xB3] = "drink", [0xB4] = "drink", [0xC4] = "aim", [0xC5] = "aim" }
local CHEST = 0.6
local LOOPS = { idle = true, rest = true, walk = true, run = true, talk = true, stagger = true, strafeleft = true, straferight = true, reach = true, downed = true }
local GAITS = { idle = true, walk = true, run = true, strafeleft = true, straferight = true }
local BLEND = 9
local PICKS_UP, TURNS, WIDEST_TURN, STRIDES = 0.2, 0.35, 0.5, 0.25
local LINK_TALL, LINK_CHEST, LINK_WIDE = 165, 85, 42
local CATCHES = 0.45
local LINK_FASTEST, LEARNS = 30, 0.35
local BLADE_POINTS, BLADE_STEPS, HILT = 9, 6, -0.4
local HALF_TURN = 32768
local BUFFER = Memory.offsetIn("J3DModel", "mMtxBuffer")
local BONES = { Memory.offsetIn("J3DMtxBuffer", "mpAnmMtx"), Memory.offsetIn("J3DMtxBuffer", "mpUserAnmMtx") }
local ACTOR_LIGHT = 0
local SHADOW = 2.6
local CAST_SHADOWS = "_ZN21dDlst_shadowControl_c9imageDrawEPA4_f"
local TALK, BATTLE = 2, 4
local SPEAK_DISTANCE = 199
local LOCK_RANGES = { near = 4, far = 22 }
local EYES = 0.9
local BATTLE_DISTANCE = Memory.offsetIn("fopAc_ac_c", "attention_info") + Memory.offsetIn("actor_attention_types", "distances") + 2
local NO_ITEM = 255
local UNHURT = 10
local LINK_RADIUS, FIRM, FIRMEST, SHY = 20, 0.4, 14, 0.3
local NO_SWITCH = 255
local BLOCKABLE_GROUP = 0
local FAR, FARTHEST, SLACK = 4, 9, 0.1

local Creature = { STEP = Clock.BEAT, present = {} }
Creature.__index = Creature

local function meshesOf(parts, about)
	local out = {}
	for _, model in ipairs(parts) do
		for _, mesh in ipairs(Meshes.of(model)) do
			local index = #out + 1
			local level = about.farLevels[index]
			table.insert(out, { mesh = mesh, effect = about.effects[index], near = level[1], far = level[2], isSheer = Meshes.isSheer(mesh) })
		end
	end
	return out
end

local function shareBones(from, to)
	local source, target = Memory.follow(from, BUFFER), Memory.follow(to, BUFFER)
	for _, bones in BONES do
		Mixin.write(target, bones, "ptr", Mixin.read(source, bones, "ptr"))
	end
end

local function showSheer(isShown)
	for creature in pairs(Creature.present) do
		creature:showMeshes(isShown)
	end
end

Mixin.register(CAST_SHADOWS, "before", function()
	showSheer(false)
end, 0, "stagekit shadows")
Mixin.register(CAST_SHADOWS, "after", function()
	showSheer(true)
end, 0, "stagekit shadows")

function Creature.new(info)
	local about = Pose.read(info.archive)
	local names = Pose.named(about)
	return setmetatable({ gait = Gait.of(about, names), legs = Legs.of(about, names), aim = Aim.of(about, names), going = vector.zero, agile = PICKS_UP, share = 1, spin = 0, turning = 0, striding = 0, linkPace = vector.zero, info = info, about = about, trail = Trail.of(about), sway = Pose.swayOf(about, SWAY), breath = 0, step = vector.zero, unhurt = 0, sounds = {}, voice = {}, spoke = 0, hidden = {}, shed = {}, melting = {}, effects = {}, dodged = 0, silentTill = 0, said = {} }, Creature)
end

function Creature.of(actor)
	return ActorClass.state(actor)
end

function Creature:build()
	self.parts = {}
	for index = 1, self.about.parts do
		local part = Model.from_res(self.info.archive, if index == 1 then "model.bmd" else `model{index - 1}.bmd`, nil, MATERIAL_COLOR)
		if part == nil then
			return false
		end
		self.parts[index] = part
	end
	self.model = self.parts[1]
	return true
end

function Creature:enter(actor)
	self.actor = actor
	self.view = Hook.View("fopAc_ac_c", actor)
	self.home = Motion.spotOf(self.view)
	self.walks = self:has("walk")
	self.meshes = meshesOf(self.parts, self.about)
	self.level = 0
	Creature.present[self] = self.walks or nil
	Mixin.write(actor, CULL, "ptr", Model.base_mtx(self.model))
	for index, part in ipairs(self.parts) do
		Mixin.call(Pose.CALCULATE, { "ptr" }, { part })
		if index > 1 then
			shareBones(self.model, part)
		end
	end
	self.pose = {}
	self:play(if self:has("idle") then "idle" else next(self.about.motions))
	self:place()
	self:put()
end

function Creature:has(name)
	return self.about.motions[string.lower(name)] ~= nil
end

function Creature:play(name, speed, blend, start)
	local clip = string.lower(name)
	local motion = self.about.motions[clip]
	if motion == nil then
		return false
	end
	self.speed = speed or 1
	local loops = self:isLooping(clip)
	if self.motion == clip and loops then
		return true
	end
	local flows = self:isWalking(self.motion) and self:isWalking(clip)
	if not flows then
		self:startEase(clip, start, blend or BLEND)
	end
	self.isStriding = false
	self.last = math.max(1, motion.frames - 1)
	self.motion, self.loops, self.frame = clip, loops, (start or 0) * self.last
	self.swing = nil
	self:sound(name)
	return true
end

function Creature:isLooping(clip)
	local chosen = self.info.loops and self.info.loops[clip]
	if chosen ~= nil then
		return chosen
	end
	return self.about.motions[clip].loops == true or LOOPS[clip] == true
end

function Creature:isWalking(clip)
	return self.gait ~= nil and GAITS[clip] == true
end

function Creature:startEase(clip, start, frames)
	self.ease = nil
	if self.shown and frames > 0 then
		local last = math.max(1, self.about.motions[clip].frames - 1)
		self.ease = Ease.new(self.shown, self.older, self:poseOf(clip, (start or 0) * last, {}), frames)
		self.blended = 1
	end
end

function Creature:aimAt(from, to)
	self.aim:learn(self.about.motions[self.motion], from * self.last, to * self.last)
	self.isAiming = true
end

function Creature:stopAim()
	self.aim:forget()
	self.isAiming = false
end

function Creature:watch(isWatching)
	self.isWatching = isWatching
end

function Creature:followAim()
	local link = self.isAiming and self:link()
	if link then
		local _, far = self:wayTo(link)
		self.aim:follow(self.frame, far / self.info.scale, (link.y + LINK_CHEST - self:spot().y) / self.info.scale)
	else
		self.aim:follow(self.frame)
	end
end

function Creature:startSwing()
	self.swing = { age = 0 }
end

function Creature:endSwing()
	if self.swing then
		self.swing.over = 0
	end
end

function Creature:isDone()
	local isBack = self.speed < 0 and self.frame <= 0
	return not self.loops and (isBack or self.frame >= self.last and self.speed > 0)
end

function Creature:progress()
	return self.frame / self.last
end

function Creature:chest()
	return self:spot() + vector.create(0, if self.walks then self:tall() * CHEST else 0, 0)
end

function Creature:oneOf(name, lines)
	local line = lines[math.random(#lines)]
	if line == self.said[name] then
		line = lines[table.find(lines, line) % #lines + 1]
	end
	self.said[name] = line
	return line
end

function Creature:heardFrom()
	return if self.isClose then nil else self:chest()
end

function Creature:sound(name)
	local sound = self.sounds[name]
	if sound then
		Sounds.play(if type(sound) == "table" then self:oneOf(name, sound) else sound, self:heardFrom())
	end
	self:say(name)
end

function Creature:say(name)
	local lines = self.voice[name]
	local now = os.clock()
	if lines == nil or now - self.spoke < (lines.pause or 0) or (now < self.silentTill and not lines.holds) then
		return
	end
	self.spoke = now
	self.silentTill = math.max(self.silentTill, now + (lines.holds or 0))
	Sounds.play(self:oneOf("voice", lines), self:heardFrom())
end

function Creature:mark(isHurt)
	local link = self:link() or self.home
	local spot = self:chest() + self:wayTo(link) * self:wide()
	Particles.play(if isHurt then HIT_MARK else GLANCE_MARK, {}, { spot.x, spot.y, spot.z }, { 0, 0, 0 }, MARK_SIZE)
	Sounds.play(if isHurt then HIT_SOUND else GLANCE_SOUND, spot)
end

function Creature:dust(spot, size)
	Particles.play(DUST, {}, { spot.x, spot.y, spot.z }, { 0, 0, 0 }, size, Memory.addressOf(self.actor) + LIGHT, DUST_TINT)
end

function Creature:sparks(spot, size)
	Particles.play(SPARKS, {}, { spot.x, spot.y, spot.z }, { 0, 0, 0 }, size)
end

function Creature:pound(ahead, size)
	local spot = self:spot() + self:forward() * ahead
	self:dust(spot, size)
	self:sparks(spot, size)
	Shake.start(size, self:link() and vector.magnitude(self:link() - spot) or 0)
end

function Creature:linkCut()
	local link = Player.actor()
	return if link then Mixin.read(link, CUT, "u8") else 0
end

function Creature:linkAct()
	local link = Player.actor()
	return link and ACTS[Mixin.read(link, ACT, "u16")]
end

function Creature:linkDoes()
	local link = Player.actor()
	if link == nil then
		return nil
	end
	local at = self.view.current.pos
	if bit32.band(Mixin.read(link, LINK_MODE, "u32"), KNOCKED_DOWN) ~= 0 then
		return "down"
	elseif ActorClass.link_blocking(at.x, at.z) then
		return "guard"
	end
	return self:linkAct() or (if self:linkCut() ~= 0 then "swing" else nil)
end

function Creature:linkLife()
	return Player.get_hearts() / math.max(1, Player.get_max_hearts())
end

function Creature:framesOf(name)
	return self.about.motions[string.lower(name)].frames
end

function Creature:watchDodge()
	local link = Player.actor()
	local isDodging = link and DODGES[Mixin.read(link, ACT, "u16")]
	self.dodged = if isDodging then self.dodged + 1 else 0
end

function Creature:isDodged()
	return self.dodged > 0 and self.dodged <= DODGE_STEPS
end

function Creature:tread()
	if self.gait == nil or self.gait.share < STRIDES then
		return
	end
	local tread = math.floor(self.gait.phase * 2)
	if tread ~= self.lastTread then
		self:sound("step")
		if self:tall() > HEAVY then
			self:dust(self:spot(), 0.8)
		end
	end
	self.lastTread = tread
end

function Creature:roll()
	self.frame += self.speed
	self:tread()
	if self.loops then
		self.frame %= self.last
	else
		self.frame = math.clamp(self.frame, 0, self.last)
	end
	self.blended = (self.blended or 0) + 1
	self.striding += ((if self.isStriding then 1 else 0) - self.striding) * STRIDES
	if self.swing then
		self.swing.age += 1
		self.swing.over = self.swing.over and self.swing.over + 1
	end
end

function Creature:spot()
	return Motion.spotOf(self.view)
end

function Creature:wayTo(goal)
	local way = Motion.flat(goal - self:spot())
	local far = vector.magnitude(way)
	return if far > 0.01 then way / far else vector.zero, far
end

function Creature:link()
	local x, y, z = Player.get_position()
	return x and vector.create(x, y, z)
end

function Creature:followLink()
	local link = self:link()
	if link and self.lastLink then
		local pace = Motion.limit(Motion.flat(link - self.lastLink), LINK_FASTEST)
		self.linkPace += (pace - self.linkPace) * LEARNS
	end
	self.lastLink = link
end

function Creature:linkSoon(frames)
	local link = self:link()
	return link and link + self.linkPace * frames
end

function Creature:forward()
	local turn = self.view.shape_angle.y / HALF_TURN * math.pi
	return vector.create(math.sin(turn), 0, math.cos(turn))
end

function Creature:sees(goal, reach, width)
	local way, far = self:wayTo(goal)
	local high = math.abs(goal.y - self.view.current.pos.y)
	return far < reach and high < reach / 2 and vector.dot(self:forward(), way) > math.cos(width)
end

function Creature:face(way, pace)
	pace = pace or 0.2
	if self.legs == nil or pace >= 1 then
		Motion.face(self.view, way, pace)
		return
	end
	local wanted = math.atan2(way.x, way.z) - self.aim.aside - self.view.shape_angle.y / HALF_TURN * math.pi
	local turn = (wanted + math.pi) % (2 * math.pi) - math.pi
	self.turning = math.clamp(turn * pace, -pace * WIDEST_TURN, pace * WIDEST_TURN)
end

function Creature:move(way, speed, agile)
	self.step, self.agile = way * speed, agile or PICKS_UP
end

function Creature:travel()
	if self.legs == nil then
		return
	end
	self.spin += (self.turning - self.spin) * TURNS
	self.turning = 0
	local angle = Motion.angle(self.view.shape_angle.y / HALF_TURN * math.pi + self.spin)
	self.view.shape_angle.y, self.view.current.angle.y = angle, angle
	self.going += (self.step - self.going) * self.agile
	self.step, self.agile = self.going, PICKS_UP
	if self.gait then
		local ahead = self:forward()
		local side = vector.create(ahead.z, 0, -ahead.x)
		self.gait:advance(vector.dot(self.going, ahead) / self.info.scale, vector.dot(self.going, side) / self.info.scale)
	end
end

function Creature:walkLike(slow, fast)
	if self.gait then
		self.gait:wear(slow, fast)
	end
end

function Creature:isPaused()
	return GameEvents.running() == true
end

function Creature:beFoe(range)
	self.view.group = BLOCKABLE_GROUP
	self.foe = LOCK_RANGES[range or "near"]
end

function Creature:calm()
	self.foe, self.calmed = nil, true
	Creature.present[self] = nil
	self.view.attention_info.flags = 0
end

function Creature:talk(message, distance)
	self.message = message
	Attention.enroll(self.actor, { type = "speak", distance = distance or SPEAK_DISTANCE, message = message, offset = { 0, self:tall(), 0 } })
end

function Creature:isTalking()
	return self.message ~= nil and Attention.is_talking(self.actor)
end

function Creature:tall()
	return self.about.height * self.info.scale
end

function Creature:hurt()
	local hit = self.taken
	self.taken = nil
	return hit
end

local SHIELD_BASH = 41

local function isLinkSafe()
	local link = Player.actor()
	return Mixin.read(link, HURT_TIMER, "s16") ~= 0 or bit32.band(Mixin.read(link, LINK_MODE, "u32"), KNOCKED_DOWN) ~= 0
end

function Creature:lendBash(isLent)
	local link = Player.actor()
	if link then
		local others = bit32.band(Mixin.read(link, SKILLS, "u32"), bit32.bnot(BASH_SKILL))
		Mixin.write(link, SKILLS, "u32", if isLent then bit32.bor(others, BASH_SKILL) else others)
	end
end

function Creature:canHurt()
	return self:link() ~= nil and not isLinkSafe() and not self:isDodged()
end

function Creature:canTouch(reach, width)
	return self:canHurt() and self:sees(self:link(), reach, width)
end

local function isInside(point, link)
	local away = point - link
	return away.y > -LINK_CHEST / 2 and away.y < LINK_TALL and vector.magnitude(Motion.flat(away)) < LINK_WIDE
end

local function sweeps(weapon, before, now, link)
	for step = 1, BLADE_STEPS do
		local held = Pose.between(before, now, step / BLADE_STEPS)
		for point = 0, BLADE_POINTS do
			local share = HILT + (1 - HILT) * point / BLADE_POINTS
			if isInside(Aim.along(weapon, held, share), link) then
				return true
			end
		end
	end
	return false
end

function Creature:cuts(link)
	for _, weapon in ipairs(self.aim.weapons) do
		local before = self.lastJoints and self.lastJoints[weapon.index]
		local isHeld = not self.hidden[weapon.index] and not self.shed[weapon.index]
		if before and isHeld and sweeps(weapon, before, self.joints[weapon.index], link) then
			return true
		end
	end
	return false
end

function Creature:cut(damage, heavy, knocks)
	local link = self:link()
	if not self:canHurt() or not self:cuts(link) then
		return nil
	end
	return self:land(damage, heavy, knocks)
end

function Creature:strike(reach, width, damage, heavy, knocks)
	if not self:canTouch(reach, width) then
		return nil
	end
	return self:land(damage, heavy, knocks)
end

function Creature:bladeSpot()
	for _, weapon in ipairs(self.aim.weapons) do
		if weapon.arm and self.joints and not self.hidden[weapon.index] and not self.shed[weapon.index] then
			return Aim.along(weapon, self.joints[weapon.index], CATCHES)
		end
	end
	return nil
end

function Creature:hasEdge()
	return #self.aim.weapons > 0
end

function Creature:land(damage, heavy, knocks)
	local at = self.view.current.pos
	if not heavy and self:linkCut() == SHIELD_BASH then
		return "parried"
	elseif not heavy and ActorClass.link_blocking(at.x, at.z) then
		return "blocked"
	end
	ActorClass.link_react(at.x, at.z, heavy == true or knocks == true, damage)
	return "hit"
end

function Creature:setSwitch(number, isOff)
	if number < NO_SWITCH then
		Memory.setSwitch(number, self.view.current.roomNo, not isOff)
	end
end

function Creature:isSwitch(number)
	return number < NO_SWITCH and Memory.isSwitch(number, self.view.current.roomNo)
end

function Creature:vanish(size)
	Mixin.call(
		SMOKE,
		{ "ptr", "u64", "u8", "u8", "u8" },
		{ self.actor, Memory.addressOf(self.actor) + SPOT, size or 10, 0, NO_ITEM }
	)
	self:remove()
end

function Creature:remove()
	Creature.present[self] = nil
	self.isRemoved = true
end

function Creature:listen()
	self.unhurt = math.max(0, self.unhurt - Clock.step)
	local from, damage, heavy = ActorClass.hit(self.actor)
	if from and self.unhurt == 0 then
		self.unhurt = UNHURT
		self.taken = { damage = math.max(1, damage), heavy = heavy, cut = self:linkCut() }
	end
end

function Creature:wide()
	return self.about.radius * self.info.scale
end

function Creature:keepApart()
	for other in pairs(Creature.present) do
		if other ~= self then
			local way, far = self:wayTo(other:spot())
			local inside = self:wide() + other:wide() - far
			if inside > 0 then
				self.step -= way * inside * SHY
			end
		end
	end
end

local function linkPlace()
	local link = Player.actor()
	return link and Hook.View("fopAc_ac_c", link).current.pos
end

function Creature:dragLink(speed)
	local at = linkPlace()
	if at then
		local way = self:wayTo(vector.create(at.x, at.y, at.z))
		at.x -= way.x * speed
		at.z -= way.z * speed
	end
end

function Creature:isOpenTo(goal)
	local from = self:spot()
	local high = vector.create(0, LINK_CHEST, 0)
	return Motion.isClear(from + high, vector.create(goal.x, goal.y, goal.z) + high, self.actor)
end

function Creature:pushLink()
	local at = linkPlace()
	if at == nil then
		return
	end
	local way, far = self:wayTo(vector.create(at.x, at.y, at.z))
	local inside = (self.room or self:wide()) + LINK_RADIUS - far
	if inside > 0 and math.abs(at.y - self.view.current.pos.y) < self:tall() then
		local push = math.min(inside * FIRM, FIRMEST)
		if self:isOpenTo(vector.create(at.x, at.y, at.z) + way * (push + LINK_RADIUS * 2)) then
			at.x += way.x * push
			at.z += way.z * push
		else
			self.step -= way * push
		end
	end
end

function Creature:advance()
	if self.isRemoved then
		ActorClass.delete(ActorClass.id_of(self.actor))
		return
	end
	self:listen()
	self.share = Clock.share
	if Clock.isBeat then
		self:beat()
	end
	self:beSeen()
end

function Creature:beat()
	self.isDue = true
	self:watchDodge()
	if self.walks then
		self:travel()
		self:keepApart()
		self.ground = ActorClass.move(self.actor, self.step.x, self.step.z)
		self.step = vector.zero
	end
	if (self.walks or self.solid) and not self.calmed then
		self:pushLink()
	end
	for _, effect in pairs(self.effects) do
		effect.age += 1
	end
	self:roll()
	self:followLink()
	self:followAim()
end

function Creature:beSeen()
	if self.message then
		self.view.attention_info.flags = bit32.bor(self.view.attention_info.flags, TALK)
	end
	local spot = self.view.current.pos
	Memory.copy(self.view.eyePos, { spot.x, spot.y + self:tall() * EYES, spot.z })
	if self.foe then
		local attention = self.view.attention_info
		Memory.copy(attention.position, { spot.x, spot.y + self:tall(), spot.z })
		attention.flags = bit32.bor(attention.flags, BATTLE)
		Mixin.write(self.actor, BATTLE_DISTANCE, "u8", self.foe)
	end
end

function Creature:poseOf(clip, frame, out)
	if not self:isWalking(clip) then
		return Pose.sample(self.about, self.about.motions[clip], frame, out)
	end
	local idle, stride = self.about.motions.idle, nil
	if self.gait.share > 0.01 then
		stride = self.gait:sample()
	end
	if idle then
		Pose.sample(self.about, idle, self.breath / GUST % (idle.frames - 1), out)
	end
	if stride then
		if idle then
			Pose.mix(out, stride, self.gait.share)
		end
		table.move(stride, 1, #stride, 1, out)
	end
	return out
end

function Creature:strideNow()
	local share = if self.gait and not self:isWalking(self.motion) then self.gait.share * self.striding else 0
	return if share > 0.01 then self.gait:sample() else nil, share
end

function Creature:place()
	local yaw = self.view.shape_angle.y / HALF_TURN * math.pi
	local root = Pose.rootOf(self:spot(), yaw, self.info.scale)
	self:poseOf(self.motion, self.frame, self.pose)
	if self.ease then
		self.ease:apply(self.pose, self.blended)
		self.ease = if self.ease:isOver(self.blended) then nil else self.ease
	end
	self.older, self.shown = self.shown, table.create(#self.pose)
	for index, joint in ipairs(self.pose) do
		self.shown[index] = table.clone(joint)
	end
	self.aim:apply(self.pose, root)
	local link = self.isWatching and not self.isClose and self:link()
	self.aim:look(self.pose, root, link and link + vector.create(0, LINK_CHEST, 0), self.breath)
	if self.legs then
		local stride, share = self:strideNow()
		self.legs:stand(self.pose, stride, share, root)
	end
	self.breath += GUST
	local wind = vector.create(math.sin(self.breath), 0, math.sin(self.breath * 0.7 + 1))
	self.lastJoints = self.joints
	self.joints = Pose.worldOf(self.about, self.pose, root, self.sway, wind)
	self.before, self.now = self.now, table.clone(self.joints)
	self:placeTrail()
	self:placeParts()
end

function Creature:put()
	local shown = self.now
	if self.share < 1 and self.before then
		shown = {}
		for index, joint in pairs(self.now) do
			shown[index] = Pose.between(self.before[index], joint, self.share)
		end
	end
	for index, joint in pairs(shown) do
		Pose.putJoint(self.model, index, joint)
	end
	for _, part in ipairs(self.parts) do
		Pose.putBase(part, shown[0])
		Model.recalc(part)
	end
end

function Creature:placeTrail()
	self.trail:place(self.now, self.joints, self.swing, function(weapon)
		return not self.hidden[weapon]
	end)
end

function Creature:part(name)
	for index, joint in ipairs(self.about.joints) do
		if joint.name == name then
			return index
		end
	end
	error(self.info.name .. " has no joint " .. name)
end

function Creature:hide(name, isHidden)
	self.hidden[self:part(name)] = isHidden or nil
end

function Creature:tearOff(name, way)
	local index = self:part(name)
	local joint = self.joints[index]
	self.shed[index] = {
		joint = table.clone(joint),
		speed = way * THROW + vector.create(0, RISE, 0),
		turn = vector.normalize(vector.cross(way, vector.create(0, 1, 0)) + way * 0.4),
		age = 0,
	}
	self:sparks(joint.place, 1)
end

function Creature:fall(part, floor)
	part.age += 1
	if part.landed then
		return
	end
	part.speed -= vector.create(0, FALLS, 0)
	part.joint.place += part.speed
	Pose.spin(part.joint, part.turn, SPIN)
	if part.joint.place.y < floor then
		part.joint.place = vector.create(part.joint.place.x, floor, part.joint.place.z)
		part.landed = true
		self:dust(part.joint.place, 0.8)
	end
end

function Creature:hurl(name, goal, damage)
	local index = self:part(name)
	self.shed[index] = Hurled.new(self.joints[index], goal, damage)
end

function Creature:lying(name)
	local part = self.shed[self:part(name)]
	return part and part.landed and part.joint.place
end

function Creature:reclaim(name)
	self.shed[self:part(name)] = nil
end

function Creature:melt(pattern, seconds, look)
	look = look or GONE
	for index, joint in ipairs(self.about.joints) do
		if string.find(joint.name, pattern) then
			local late = math.random() * 0.4
			self.melting[index] = { goal = joint.parent, age = -late * seconds / self.STEP, long = seconds * (1 - late) / self.STEP, look = look }
		end
	end
end

function Creature:meltsInto(index)
	local drip = self.melting[index]
	while drip and not drip.look.stays do
		index = drip.goal
		drip = self.melting[index]
	end
	return self.joints[index]
end

function Creature:placeMelting()
	for index, drip in pairs(self.melting) do
		drip.age += 1
		local share = math.clamp(drip.age / drip.long, 0, 1)
		local joint = self.joints[index]
		local thin = if drip.look.stays then 1 else 1 - share
		local sinks = vector.create(0, -drip.look.sinks * share * share, 0)
		self.now[index] = {
			v = joint.v,
			w = joint.w,
			place = if thin > 0 then joint.place + sinks * self.info.scale else self:meltsInto(index).place,
			scale = joint.scale * thin,
		}
	end
end

function Creature:movePart(index, part)
	if part.fly then
		if part:fly(self:spot().y) then
			self:sparks(part.joint.place, 1.4)
			self:sound("planted")
		end
		return
	end
	self:fall(part, self:spot().y)
	if part.age > LIES then
		self.shed[index], self.hidden[index] = nil, true
	end
end

function Creature:placeParts()
	self:placeMelting()
	for index in pairs(self.hidden) do
		local joint = self.joints[index]
		self.now[index] = { v = joint.v, w = joint.w, place = joint.place, scale = vector.zero }
	end
	for index, part in pairs(self.shed) do
		self:movePart(index, part)
		self.now[index] = table.clone(part.joint)
	end
end

function Creature:levelNow()
	local camera = Camera.state()
	if camera == nil then
		return 0
	end
	local far = vector.magnitude(self:spot() - vector.create(camera.eye.x, camera.eye.y, camera.eye.z)) / (FAR * self:tall())
	if far > self.level - SLACK and far < self.level + 1 + SLACK then
		return self.level
	end
	return math.min(FARTHEST, math.floor(far))
end

function Creature:showMeshes(withSheer)
	for _, piece in ipairs(self.meshes) do
		Meshes.show(piece.mesh, piece.near <= self.level and self.level <= piece.far and (withSheer or not piece.isSheer))
	end
end

function Creature:setEffect(material, amount, seconds)
	local now = self:effectNow(material)
	self.effects[material] = { from = now, goal = amount, age = 0, long = (seconds or 0) / self.STEP }
	self.info.usesEffects = true
end

function Creature:effectNow(material)
	local effect = self.effects[material]
	if effect == nil then
		return 0
	end
	local share = if effect.long > 0 then math.min(1, effect.age / effect.long) else 1
	return effect.from + (effect.goal - effect.from) * share
end

function Creature:showEffects()
	if not self.info.usesEffects then
		return
	end
	for _, piece in ipairs(self.meshes) do
		Meshes.setAmount(piece.mesh, self:effectNow(piece.effect))
	end
end

function Creature:show()
	if self.isRemoved then
		return
	end
	if self.isDue then
		self:place()
		self.isDue = false
	end
	self:put()
	self.level = self:levelNow()
	self:showMeshes(true)
	self:showEffects()
	ActorClass.shadow(self.actor, self.model, SHADOW * self:tall())
	for index, part in ipairs(self.parts) do
		Model.draw(self.actor, part, ACTOR_LIGHT)
		if index > 1 then
			ActorClass.shadow_add(self.actor, part)
		end
	end
end

return Creature
