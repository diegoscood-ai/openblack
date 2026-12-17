-- A critter mod's kinds from its files (serapeum_library.names) and its numbers: each animated .gif with a critter's word
-- a kind drawn over the land by the game's critters' pass (drawing only), each .mp3 with a place's word an ambience
-- looped where the game's own atmos zones say that place is.
--
-- A spec: { kinds = { { word, kind }... }, colours = { ... }, coloured = "<kind with colours>", places = { { word,
-- place }... }, no_kind = "<why>", no_place = "<why>" (both optional: "it names no critter (<each kind's first word>)"
-- and "it names no place (...)" without them), numbers = { [kind] = { density, size = { least, most }, loop,
-- group } }, keep = function(critter) (nil for every one), volumes = { [place] = percent }, groups = { { id, label,
-- sized }... } }; a kind's numbers may give `words = { biomes, grounds }` (where it lives, its files' own words over them)
-- and `movement` (serapeum_library.movement's)

local names = require("serapeum_library.names")

local critters = {}

-- The data stage's part: every kind and ambience defined, the files refused printed
function critters.define(spec)
	local found, ambiences = names.critters(sdk.assets.files({ kinds = { "gif", "mp3" } }), spec)
	for _, file in ipairs(found) do
		if spec.keep == nil or spec.keep(file) then
			local kind = spec.numbers[file.kind]
			-- where it lives: its file's own words, else its kind's
			local words = kind.words
			if file.biome ~= nil or file.ground ~= nil then
				words = { biomes = file.biome and { file.biome } or (kind.words and kind.words.biomes),
				          grounds = file.ground and { file.ground } or (kind.words and kind.words.grounds) }
			end
			sdk.define.critter(file.name, {
				animation = file.animation,
				kind = file.kind,
				colour = file.colour ~= "" and file.colour or nil,
				density = kind.density,
				size = { kind.size[1], kind.size[2] },
				loop = kind.loop,
				group = kind.group,
				words = words,
				movement = kind.movement,
			})
		end
	end
	for _, file in ipairs(ambiences) do
		sdk.define.ambience(file.name, { sound = file.sound, place = file.place, volume = spec.volumes[file.place] })
	end
end

-- The settings stage's part, the page the Mods tab shows: a section for each group, shown or not, its population
-- (when `sized`), its size and its draw distance (a share of nature's), `<group>_enabled`, `_density`, `_size`,
-- `_distance`, which the game applies to the group's kinds
function critters.page(spec)
	local ui = require("serapeum_library.settings")
	local page = {}
	for _, group in ipairs(spec.groups) do
		local id, label = group.id, group.label
		page[#page + 1] = ui.section({ id = id, label = label })
		page[#page + 1] = ui.toggle({ id = id .. "_enabled", default = true, label = label .. ": shown" })
		if group.sized then
			page[#page + 1] = ui.slider({ id = id .. "_density", min = 0, max = 400, step = 10, default = 100,
			                              label = label .. ": population (% of their own)" })
		end
		page[#page + 1] = ui.slider({ id = id .. "_size", min = 50, max = 400, step = 10, default = 100,
		                              label = label .. ": size (% of their own)" })
		page[#page + 1] = ui.slider({ id = id .. "_distance", min = 10, max = 100, step = 10, default = 100,
		                              label = label .. ": draw distance (% of nature's)" })
	end
	return page
end

return critters
