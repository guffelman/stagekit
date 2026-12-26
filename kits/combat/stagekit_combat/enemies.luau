local walkers = {
	bulblin = 468,
	chu = 445,
	dodongo = 434,
	dynalfos = 437,
	helmasaur = 477,
	lizalfos = 435,
	shadow_beast = 436,
	stalfos = 440,
	stalkin = 439,
	tektite = 518,
	white_wolfos = 521,
}

return {
	walkers = walkers,
	staggers = {
		[walkers.lizalfos] = { of = "e_dn_class", action = "action", mode = "mode", stagger = 20 },
		[walkers.dynalfos] = { of = "e_mf_class", action = "mAction", mode = "field_0x5b4", stagger = 20 },
		[walkers.stalkin] = { of = "e_bs_class", action = "action", mode = "mode", stagger = 4 },
	},
}
