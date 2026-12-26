
function Base:hasItem(key)
	return Items.has(key)
end

function Base:giveItem(key)
	Items.give(key)
end

function Base:takeItem(key)
	Items.take(key)
end
