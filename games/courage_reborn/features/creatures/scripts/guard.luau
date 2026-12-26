local Fighter = require("creatures/shared/fighter")

local Guard = Fighter.new()

Guard.sounds = {
	notice = 0x7008F,
	attack = 0x7008E,
	sweep = 0x7008E,
	swing = 0x70099,
	hurt = 0x70092,
	die = 0x70096,
	step = 0x30039,
}
Guard.events = { "noticed", "beaten" }
Guard.properties = {
	health = 6,
	speed = 9,
	sight = 900,
	reach = 170,
	damage = 2,
	pause = 0.8,
	switch = 255,
}

return Guard
