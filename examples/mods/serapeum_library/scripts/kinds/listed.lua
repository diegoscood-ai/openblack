-- A plant mod's kinds from a table: each picture or model of its assets/ a kind of the table, named
-- <Biome><Ground>_<kind>_<more>_<N>P.png (a sprite of N planes, 0 lying on the ground) or <Biome><Ground>_<kind>_<more>.glb
-- (a 3D plant). The kind is one of the table's words, the words before it (both optional, capitalised) say where that
-- file grows in place of its kind's own, <more> is the author's (letters, digits and _). A kind's numbers are shared by
-- its files, so more files mix rather than add.
--
-- A spec: { group = "<a default group>", preset = "group" | "all", kinds = { { word = "<kind>", density = <a cell, at
-- Normal>, size = { least, most }, biomes = { ... }, grounds = { ... } (the land's words), ground = { ... }, near = {
-- ... } (the game's own grounds and conditions, for the waters and the shallows), fresh_water = <metres>, saturation =
-- <percent>, patch = { metres, mean }, slope = { full, none }, mesh = true (models, not pictures), group = "<id>" }... },
-- groups = { { id, label, shown, shallows = <percent kept in the shallows> } }, folders = { "<a folder of assets/>"... }
-- (only those folders read, a missing one skipped; all of assets/ without it) }. The words are sdk.world.words()'s.

local names = require("serapeum_library.names")

local listed = {}

local shapes = { [1] = "plane", [2] = "cross", [3] = "cross3" }

-- a picture's planes (the _<N>P at its stem's end) and the stem before them; nil for none
local function planes_of(stem)
	local count = string.match(stem, "_([0123])P$")
	if count == nil then
		return nil
	end
	return tonumber(count), string.sub(stem, 1, #stem - 3)
end

-- the longest of the spec's kinds whose word the name starts with (the word, then an end or an _)
local function kind_of(spec, name, mesh)
	local best
	for _, kind in ipairs(spec.kinds) do
		local word = kind.word
		if (kind.mesh == true) == mesh and (name == word or string.sub(name, 1, #word + 1) == word .. "_") and
			(best == nil or #word > #best.word) then
			best = kind
		end
	end
	return best
end

-- the pictures and models the spec reads: those of its folders, in their order, or all of assets/
local function files_of_spec(spec)
	local kinds = { "png", "glb" }
	if spec.folders == nil then
		return sdk.assets.files({ kinds = kinds })
	end
	local files = {}
	for _, folder in ipairs(spec.folders) do
		local ok, found = pcall(sdk.assets.files, { folder = folder, kinds = kinds })
		if ok then
			for _, file in ipairs(found) do
				files[#files + 1] = file
			end
		end
	end
	return files
end

-- Each file a kind: { name, kind, group, definition }, in the files' order; the files refused printed when `report` is
-- set (the data stage's, once). Two files naming one kind (their names alike in lower case, without the planes) give
-- it once: the later is refused
function listed.kinds(spec, report)
	local found = {}
	local files_of = {}
	local named = {}
	for _, file in ipairs(files_of_spec(spec)) do
		local where = file.path .. "." .. file.kind
		local mesh = file.kind == "glb"
		local planes, stem
		if mesh then
			stem = file.stem
		else
			planes, stem = planes_of(file.stem)
		end
		local why
		if stem == nil then
			why = "its name ends with its planes, _0P to _3P"
		else
			local first = string.match(stem, "^([A-Z][A-Za-z0-9]*)_")
			local place
			if first ~= nil then
				local reason
				place, reason = names.biome_ground(first, names.biomes, names.grounds)
				if place == nil then
					why = reason
				end
			end
			local rest = string.lower(place ~= nil and string.sub(stem, #first + 2) or stem)
			local kind = why == nil and kind_of(spec, rest, mesh) or nil
			if why == nil and kind == nil then
				why = mesh and "it names none of the 3D kinds" or "it names none of the kinds"
			elseif why == nil and string.find(rest, "^[a-z0-9_]+$") == nil then
				why = "its name is letters, digits and _"
			elseif why == nil and named[string.lower(stem)] ~= nil then
				why = "it names the kind " .. string.lower(stem) .. ", " .. named[string.lower(stem)] .. "'s already"
			end
			if why == nil then
				found[#found + 1] = { file = file, planes = planes, kind = kind, place = place, name = string.lower(stem) }
				named[string.lower(stem)] = where
				files_of[kind.word] = (files_of[kind.word] or 0) + 1
			end
		end
		if why ~= nil and report then
			print(where .. ": " .. why .. ", left out")
		end
	end
	local made = {}
	for _, one in ipairs(found) do
		local kind, place = one.kind, one.place
		local words
		if kind.biomes ~= nil or kind.grounds ~= nil or place ~= nil then
			words = {
				biomes = (place ~= nil and place.biome_word ~= nil) and { place.biome_word } or kind.biomes,
				grounds = (place ~= nil and place.ground ~= nil) and { place.ground } or kind.grounds,
			}
		end
		local definition = {
			density = math.max(kind.density / files_of[kind.word], 0.001),
			size = { kind.size[1], kind.size[2] },
			saturation = kind.saturation,
			near_fresh_water = kind.fresh_water,
			words = words,
			ground = kind.ground,
			near = kind.near,
			patch = kind.patch,
			slope = kind.slope,
			group = kind.group or spec.group,
		}
		if one.file.kind == "glb" then
			definition.mesh = one.file.path
		else
			definition.texture = one.file.path
			definition.tint = kind.tint == false and "none" or "ground"
			if one.planes == 0 then
				definition.lay = "ground"
				definition.tint = "none"
			else
				definition.shape = shapes[one.planes]
			end
		end
		made[#made + 1] = { name = one.name, kind = kind.word, group = definition.group, definition = definition }
	end
	return made
end

-- The data stage's part: every file's kind defined
function listed.define(spec)
	for _, kind in ipairs(listed.kinds(spec, true)) do
		sdk.define.plant(kind.name, kind.definition)
	end
end

-- A setting's label: the mod's own text `<mod>:setting.<id>` (its translations) when the spec names its mod and the
-- text is there, the spec's own label otherwise
local function label_of(spec, id, fallback)
	if spec.mod == nil then
		return fallback
	end
	local key = spec.mod .. ":setting." .. id
	local text = sdk.text.get(key)
	return (text ~= nil and text ~= key) and text or fallback
end

-- The settings stage's part: the preset (`preset = "all"`: the mod's all_amount, off, sparse, normal, lush; `"group"`:
-- the group's own, <group>_amount), then each group shown or not (its `shown` the default) with its files, each shown
-- and its own amount (few, normal, many), with its preview
function listed.page(spec)
	local ui = require("serapeum_library.settings")
	local amounts = { "off", "sparse", "normal", "lush" }
	local page = {}
	if spec.preset == "all" then
		page[#page + 1] = ui.choice({ id = "all_amount", values = amounts, default = "normal",
		                              label = label_of(spec, "all_amount", spec.label or "Plants") })
	end
	local by_group = {}
	for _, kind in ipairs(listed.kinds(spec, false)) do
		by_group[kind.group] = by_group[kind.group] or {}
		local list = by_group[kind.group]
		list[#list + 1] = kind.name
	end
	for _, group in ipairs(spec.groups or { { id = spec.group, label = spec.label } }) do
		local label = label_of(spec, group.id, group.label)
		page[#page + 1] = ui.section({ id = group.id, label = label })
		if spec.preset == "group" then
			page[#page + 1] = ui.choice({ id = group.id .. "_amount", values = amounts, default = "normal", label = label })
		else
			page[#page + 1] = ui.toggle({ id = group.id .. "_enabled", default = group.shown ~= false, label = label })
		end
		-- a group's share of its plants kept in the shallows, where the land meets the sea (`shallows`, percent)
		if group.shallows ~= nil then
			page[#page + 1] = ui.slider({ id = group.id .. "_shallows", min = 0, max = 100, step = 10, default = group.shallows,
			                              hidden = true, label = label })
		end
		local items = by_group[group.id] or {}
		if #items > 0 then
			page[#page + 1] = ui.list({
				id = group.id .. "_kinds",
				items = items,
				preview = "plant",
				label = label,
				fields = {
					enabled = { type = "toggle", default = true,
					            label = label_of({ mod = "serapeum_library" }, "kind_shown", "Shown") },
					amount = { type = "choice", values = { "few", "normal", "many" }, default = "normal",
					           label = label_of({ mod = "serapeum_library" }, "kind_amount", "Amount") },
				},
			})
		end
	end
	return page
end

return listed
