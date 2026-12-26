local Use = {}

function Use:use()
	self:hold()
	self:play("drink")
	self:effect()
	self:take()
end

return Use
