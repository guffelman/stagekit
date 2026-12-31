--!nocheck
local MODELS = {}

local Assets = require("Courage.Assets")
local Json = require("Petrichor.Json")
local Log = require("Petrichor.Log")
local Mixin = require("Augment.Mixin")
local Storage = require("Petrichor.Storage")

local LOAD = "_ZN22J3DModelLoaderDataBase4loadEPKvj"
local HEAP = "_Z19mDoExt_getZeldaHeapv"
local ALLOC = "_ZN7JKRHeap5allocEji"
local FREE = "_ZN7JKRHeap11getFreeSizeEv"

local TILES = {
	[0] = { 8, 8, 32 }, [1] = { 8, 4, 32 }, [2] = { 8, 4, 32 }, [3] = { 4, 4, 32 }, [4] = { 4, 4, 32 },
	[5] = { 4, 4, 32 }, [6] = { 4, 4, 64 }, [8] = { 8, 8, 32 }, [9] = { 8, 4, 32 }, [10] = { 4, 4, 32 },
	[14] = { 8, 8, 32 },
}
local HEAD, ENTRY = 32, 20
local PALETTE, IMAGE = 12, 28
local WRAP = { [6] = true, [7] = true }
local ROOM = 0x8000
local RESERVE = 0x2000000
local IS_FILE = 0x01000000

local Shared = mod("SharedTextures")
local archives, donors, warned = {}, {}, {}
local models, room, disc
local u16, u32 = buffer.readu16, buffer.readu32

local function attempt(what, action, ...)
	local ok, result = pcall(action, ...)
	if not ok and not warned[what] then
		warned[what] = true
		Log.warn("shared textures", `{what}: {string.gsub(tostring(result), "%[.-%]:%d+: ", "")}`)
	end
	return ok and result
end

local function allocate(size)
	local heap = Mixin.call(HEAP, {}, {})
	assert(Mixin.call(FREE, { "ptr" }, { heap }) > size + RESERVE, "the game has too little memory left")
	return Mixin.call(ALLOC, { "ptr", "u32", "i32" }, { heap, size, -HEAD })
end

local function addressOf(place)
	Mixin.write(room, 0, "ptr", place)
	return Mixin.read(room, 0, "u64")
end

local function readInto(place, at, size)
	local got = Mixin.call("DVDReadPrio", { "ptr", "ptr", "i32", "i32", "i32" }, { disc, place, size, at, 2 })
	assert(got == size, "the game file is cut off")
end

local function pull(at, size)
	local data = buffer.create(size + 3)
	for from = 0, size - 1, ROOM do
		local part = math.min(ROOM, size - from)
		readInto(room, at + from, part)
		for word = 0, part - 1, 4 do
			buffer.writeu32(data, from + word, Mixin.read(room, word, "u32"))
		end
	end
	return data
end

local function store(at, size)
	local place = allocate(size)
	readInto(place, at, size)
	return addressOf(place)
end

local function text(data, at)
	local stop = at
	while buffer.readu8(data, stop) ~= 0 do
		stop += 1
	end
	return buffer.readstring(data, at, stop - at)
end

local function within(data)
	return function(at, size)
		return buffer.fromstring(buffer.readstring(data, at, size))
	end
end

local function filesOf(read)
	local start = read(0, HEAD)
	assert(buffer.readstring(start, 0, 4) == "CRAR", "not an archive")
	local info, size = u32(start, 8), u32(start, 12)
	local data, files = read(info, size), {}
	local first, names = u32(data, 12), u32(data, 20)
	for at = first, first + (u32(data, 8) - 1) * ENTRY, ENTRY do
		local kind = u32(data, at + 4)
		if bit32.btest(kind, IS_FILE) then
			local name = string.lower(text(data, names + bit32.band(kind, 0xFFFFFF)))
			files[name] = if files[name] then "twice" else { info + size + u32(data, at + 8), u32(data, at + 12) }
		end
	end
	return files
end

local function find(files, name)
	local found = files[string.lower(name)] or error(`no file {name}`, 0)
	return table.unpack(if found == "twice" then error(`more than one file {name}`, 0) else found)
end

local function textures(read, model)
	local start, at = read(model, HEAD), model + HEAD
	assert(buffer.readstring(start, 0, 3) == "2D3", "not a model")
	for _ = 1, u32(start, 12) do
		local block = read(at, HEAD)
		if buffer.readstring(block, 0, 4) == "1XET" then
			local names = u32(block, 16)
			return u16(block, 8), at + u32(block, 12), read(at + names, u32(block, 4) - names)
		end
		at += u32(block, 4)
	end
	error("the model has no textures", 0)
end

local function nameAt(names, count, index)
	assert(index >= 0 and index < count and index % 1 == 0, `no texture {index} in the model`)
	return text(names, u16(names, 6 + index * 4))
end

local function indexOf(names, count, name, index)
	for at = index or 0, index or count - 1 do
		if nameAt(names, count, at) == name then
			return at
		end
	end
	error(`no texture {name}`, 0)
end

local function imageSize(head)
	local tile = TILES[buffer.readu8(head, 0)]
	local width, height, size = u16(head, 2), u16(head, 4), 0
	for _ = 1, math.max(buffer.readu8(head, 24), 1) do
		size += math.ceil(width / tile[1]) * math.ceil(height / tile[2]) * tile[3]
		width, height = math.max(width // 2, 1), math.max(height // 2, 1)
	end
	return size
end

local function readDonor(path, name, texture, index)
	Mixin.write_str(room, 0, ROOM, path)
	assert(Mixin.call("DVDOpen", { "ptr", "ptr" }, { room, disc }) ~= 0, "the game has no such file")
	local ok, result = pcall(function()
		archives[path] = archives[path] or filesOf(pull)
		local count, heads, names = textures(pull, (find(archives[path], name)))
		local at = heads + indexOf(names, count, texture, index) * HEAD
		local head = pull(at, HEAD)
		local colors = u16(head, 10)
		return {
			head = head,
			image = store(at + u32(head, IMAGE), imageSize(head)),
			palette = colors > 0 and store(at + u32(head, PALETTE), colors * 2),
		}
	end)
	Mixin.call("DVDClose", { "ptr" }, { disc })
	return if ok then result else error(result, 0)
end

local function donorOf(entry)
	local key = Json.encode({ table.unpack(entry, 1, 4) })
	donors[key] = donors[key] or { pcall(readDonor, table.unpack(entry, 1, 4)) }
	local ok, result = table.unpack(donors[key])
	return if ok then result else error(`{key}: {result}`, 0)
end

local function fill(memory, model, entry)
	if entry.donor == nil then
		return
	end
	local index = entry.index
	local name = nameAt(model.names, model.count, index)
	assert((entry.name or name) == name, `texture {index} is {name}, not {entry.name}`)
	local donor = donorOf(entry.donor)
	local head = model.heads + index * HEAD
	assert(head + HEAD <= buffer.len(model.data), "the model is damaged")
	local here = addressOf(memory) + head
	local image, palette = donor.image - here, if donor.palette then donor.palette - here else 0
	assert(math.max(math.abs(image), math.abs(palette)) < 0x80000000, "the picture is too far away in memory")
	for at = 0, HEAD - 1 do
		if not WRAP[at] then
			Mixin.write(memory, head + at, "u8", buffer.readu8(donor.head, at))
		end
	end
	Mixin.write(memory, head + PALETTE, "i32", palette)
	Mixin.write(memory, head + IMAGE, "i32", image)
end

local function findModel(path)
	local archive, folder, name = string.match(path, "^(.-%.arc)(/.-)([^/]+)%.bmd$")
	assert(archive, "a model is written as <archive>.arc/<folder>/<name>.bmd")
	local read = within(buffer.fromstring(Assets.read(archive) or error("the archive is not there", 0)))
	local files = filesOf(read)
	local list = Storage.asset(`overrides/{archive}{folder}{name}.tex.json`) or buffer.tostring(read(find(files, name .. ".tex.json")))
	local entries = Json.decode(list).textures
	assert(type(entries) == "table", "the list has no textures")
	local model = read(find(files, name .. ".bmd"))
	assert(u32(model, 8) <= buffer.len(model), "the model is cut off")
	local count, heads, names = textures(within(model), 0)
	table.insert(models, { path = path, data = model, entries = entries, count = count, heads = heads, names = names })
end

local function isSame(memory, model)
	if Mixin.read(memory, 8, "u32") ~= u32(model, 8) then
		return false
	end
	for at = 0, u32(model, 8) - 4, 4 do
		if Mixin.read(memory, at, "u32") ~= u32(model, at) then
			return false
		end
	end
	return true
end

local function setUp()
	room, disc = allocate(ROOM), allocate(256)
	for _, path in MODELS do
		attempt(path, findModel, path)
	end
end

local function onLoad(ctx)
	if not models then
		models = {}
		attempt("setup", setUp)
	end
	local memory = ctx.self or Mixin.arg(0, "ptr")
	for _, model in models do
		if isSame(memory, model.data) then
			for at, entry in model.entries do
				attempt(`{model.path} entry {at}`, fill, memory, model, entry)
			end
		end
	end
end

function Shared:init()
	assert(Mixin.register(LOAD, "before", onLoad))
end

return Shared
