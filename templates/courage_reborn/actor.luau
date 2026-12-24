-- actor is the raw pointer for the Courage API, view reads and writes its fields.
local Script = {}

-- Runs once, when the game has created the actor.
function Script:create(actor, view)
	self.time = 0
end

-- Runs every frame, after the actor's own code.
function Script:execute(actor, view)
	self.time += 1
end

function Script:draw(actor, view)
end

return Script
