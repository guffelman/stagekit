local Use = {}

function Use:use()
	self:replaceSword()
	self:effect()
	self:waitForSheath()
end

return Use
