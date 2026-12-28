-- serapeum_library.textures: the land textures of the mod that takes the retexture role. A texture of its
-- assets/textures/lands/<Land>/ renamed <Words>_<Land>_<Kind>_<n>.png (the one names rule,
-- serapeum_library.names) says what its ground is for the mods' reads (serapeum_library.land, the plants, the critters): its words a
-- biome and a ground, DesertSand the desert biome on sand. Only what the mods read: the game's own material types and
-- rules stay as they are.

local names = require("serapeum_library.names")

local textures = {}

-- the words a land texture's name may hold, in any case or joined capitalised (DesertSand): a biome, then a ground,
-- either left out (serapeum_library.names' biome_ground); the SDK's own lists (sdk.world.words), which the
-- mods' reads take for the engine's biomes and grounds
textures.biomes = names.biomes
textures.grounds = names.grounds

-- In data.lua: each land texture renamed with words declared to the game (sdk.define.ground_words), its biome and
-- its ground; a name whose words mean nothing printed as `<path>.png: <why>, left out`
function textures.ground_words()
	for _, file in ipairs(sdk.assets.files({ folder = "textures/lands", kinds = { "png" } })) do
		-- every land's folder but _all, whose files are named by their textures' keys
		local found, why
		if string.find(file.folder, "_all", 1, true) == nil then
			found, why = names.land_texture(file, textures.biomes, textures.grounds)
		end
		if found ~= nil then
			sdk.define.ground_words(found.texture, { biome = found.biome, ground = found.ground })
		elseif why ~= nil then
			print(file.path .. ".png: " .. why .. ", left out")
		end
	end
end

-- In settings.lua: the retexture role's page (the settings the game reads of the role's mod): the lands' textures and
-- the meshes' switched on or off, the largest picture drawn, the ground's repeats over a block for every land, and the
-- lands strip: an object panel of a row a land with its exported textures' thumbnails, each land's own repeats
-- (land_tiling.<land>.tiling, the land's readable name in lower case, "same" for every land's). `options`, each
-- left out for the default: `labels = "short"` for the short labels, `meshes = false` for the meshes' switch hidden
-- and off (their textures left as the game has them)
function textures.page(options)
	options = options or {}
	local ui = require("serapeum_library.settings")
	local short = options.labels == "short"
	local function text(key)
		return sdk.text.get("serapeum_library:assets." .. key .. (short and ".short" or ""))
	end
	local page = {
		ui.section({ id = "textures", label = text("textures") }),
		ui.toggle({ id = "lands", default = true, label = text("lands") }),
	}
	page[#page + 1] = ui.toggle({ id = "meshes", default = options.meshes ~= false, hidden = options.meshes == false,
	                              label = text("meshes") })
	page[#page + 1] = ui.choice({ id = "max_texture_size", values = { "512", "1024", "2048", "4096" }, default = "2048",
	                              label = text("max_texture_size") })
	page[#page + 1] = ui.section({ id = "repeats", label = text("tiling") })
	page[#page + 1] = ui.choice({ id = "tiling", values = { "x1", "x2", "x3", "x4" }, default = "x1",
	                              label = text("every_land") })
	local items, labels = {}, {}
	for _, land in ipairs(sdk.world.lands()) do
		local id = string.gsub(string.lower(land.name), "-", "_")
		items[#items + 1] = id
		labels[id] = land.name
	end
	page[#page + 1] = ui.objects({ id = "land_tiling", label = text("lands_strip"), items = items, labels = labels,
	                               strip = "land_textures", fields = {
		tiling = { type = "choice", values = { "same", "x1", "x2", "x3", "x4" }, default = "same", label = text("tiling") },
	} })
	return page
end

-- In data.lua: the mod takes the retexture role, and its renamed land textures give their words (ground_words)
function textures.retexture()
	sdk.define.retexture()
	textures.ground_words()
end

return textures
