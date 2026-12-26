local Read = require("read")

return {
	run = function(name)
		require(name)
		return Read.made
	end,
}
