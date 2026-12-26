local Use = {}

function Use:use()
	local other = self:nearestFor("given", 300)
	self:hold()
	self:play("show")
	if other then
		self:tell(other, "given")
		self:effect()
		self:take()
	end
end

return Use
