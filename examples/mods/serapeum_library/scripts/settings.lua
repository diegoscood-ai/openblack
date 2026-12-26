-- serapeum_library.settings: the settings a mod's settings.lua returns, one table each, in the order the Mods tab shows them. Each
-- helper copies only the keys its type takes, so a misspelt key fails here, by its setting's id, rather than on the page.
-- `affects = "play"` marks a setting that changes play: every player of an online game has it alike, and it applies
-- from the next land; the others change this machine's look only.

local ui = {}

-- the keys every setting may give besides its type's own
local common = { "label", "affects", "hidden" }

-- a copy of the keys a setting of that type takes, the others refused
local function entry(kind, spec, keys)
	if type(spec) ~= "table" or type(spec.id) ~= "string" then
		error("serapeum_library.settings: a setting is a table with its id", 3)
	end
	local made = { id = spec.id, type = kind }
	local known = { id = true }
	for _, list in ipairs({ keys, common }) do
		for _, key in ipairs(list) do
			known[key] = true
			made[key] = spec[key]
		end
	end
	for key in pairs(spec) do
		if not known[key] then
			error("serapeum_library.settings: setting " .. spec.id .. " has no key " .. tostring(key), 3)
		end
	end
	return made
end

-- a section's heading: `ui.section{ id = "general", label = "General" }`
function ui.section(spec)
	local made = entry("heading", spec, {})
	made.affects, made.hidden = nil, nil
	return made
end

-- `ui.slider{ id = "distance", min = 0, max = 200, step = 10, default = 100, label = "Distance" }`
function ui.slider(spec)
	return entry("slider", spec, { "min", "max", "step", "default" })
end

-- `ui.toggle{ id = "wind", default = true, label = "Wind" }`
function ui.toggle(spec)
	return entry("toggle", spec, { "default" })
end

-- `ui.choice{ id = "shape", values = { "plane", "cross" }, default = "plane", label = "Shape" }`
function ui.choice(spec)
	return entry("choice", spec, { "values", "default" })
end

-- a preset, a choice each of whose values sets other settings of the mod; the page shows them again once it is
-- picked, and it goes first on the page: `ui.preset{ id = "preset", values = { "low", "lush" }, default = "lush",
-- presets = { low = { density = 50, wind = false }, lush = { density = 150 } } }` (a toggle's true or false, a
-- slider's number, a choice's value, a set's list of values; a value with no preset sets nothing)
function ui.preset(spec)
	return entry("choice", spec, { "values", "default", "presets" })
end

-- `ui.set{ id = "biomes", values = { "meadow", "forest" }, default = { "meadow" }, label = "Biomes" }`
function ui.set(spec)
	return entry("set", spec, { "values", "default" })
end

-- a list: each of its items (names) its own settings of the fields, `<id>.<item>.<field>`, with the preview the page
-- shows of the item picked: `ui.list{ id = "herd", items = { "a", "b" }, preview = "animal", fields = { ... } }`
function ui.list(spec)
	return entry("list", spec, { "items", "fields", "preview" })
end

-- an object panel: a list shown as rows of its items, each a thumbnail of its picture and its label, under foldable
-- group headers with a switch each, searched by a box over them; the item picked shows its preview and its 2 or 3
-- fields beside the rows: `ui.objects{ id = "kinds", items = { "daisy", "rye" }, fields = { on = ..., density = ... },
-- preview = "animal", groups = { daisy = "flowers", rye = "grass" }, pictures = { daisy = "assets/plants/daisy.png" },
-- switch = "on" }` (the switch, a toggle field, is what a group's switch sets for all its items)
function ui.objects(spec)
	local made = entry("list", spec, { "items", "fields", "preview", "groups", "pictures", "switch", "labels", "strip" })
	local count = 0
	for _ in pairs(made.fields or {}) do
		count = count + 1
	end
	if count > 3 then
		error("serapeum_library.settings: setting " .. spec.id .. ": an object panel shows at most 3 fields an item", 2)
	end
	made.panel = "objects"
	return made
end

return ui
