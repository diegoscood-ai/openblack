-- The critters' kinds: their words in a file's name, where each lives by the land's words, how many in a hundred
-- cells (a butterfly's or bee's: of the flowers), how big (thousandths of a metre), how it moves
-- (serapeum_library.movement's presets), and the settings' group it is in. A file named
-- <Biome><Ground>_<Kind>_<name>.gif gives its own words in place of its kind's
local movement = require("serapeum_library.movement")

return {
	kinds = {
		{ "butterfly", "butterflies" }, { "butterflies", "butterflies" }, { "bee", "bees" }, { "bees", "bees" },
		{ "fly", "flies" }, { "flies", "flies" }, { "moth", "moths" }, { "moths", "moths" }, { "ant", "ants" },
		{ "ants", "ants" }, { "grasshopper", "grasshopper" }, { "crab", "crabs" }, { "crabs", "crabs" },
		{ "firefly", "firefly" },
	},
	colours = { "blue", "green", "red" },
	coloured = "firefly",
	places = { { "crickets", "crickets" }, { "frogs", "frogs" }, { "meadow", "meadow" }, { "ambience", "ambience" } },
	-- the fireflies' insects: only the blue one for now
	keep = function(file)
		return file.kind ~= "firefly" or file.colour == "blue"
	end,
	numbers = {
		butterflies = { density = 3, size = { 800, 1200 }, loop = 400, group = "butterflies",
		                words = { biomes = { "meadow", "forest" }, grounds = { "grass" } },
		                movement = movement.presets.butterfly },
		bees = { density = 6, size = { 3600, 4800 }, loop = 300, group = "swarms",
		         words = { biomes = { "meadow" }, grounds = { "grass" } }, movement = movement.presets.bee },
		flies = { density = 4, size = { 4800, 6400 }, loop = 1000, group = "swarms",
		          words = { biomes = { "meadow", "forest", "savanna" } }, movement = movement.presets.flies },
		moths = { density = 3, size = { 4800, 6400 }, loop = 500, group = "swarms",
		          words = { biomes = { "meadow", "forest", "jungle", "savanna", "desert", "beach", "mountain", "volcanic" } },
		          movement = movement.presets.moth },
		ants = { density = 8, size = { 4500, 6000 }, loop = 0, group = "ground",
		         words = { biomes = { "meadow", "desert", "savanna" } }, movement = movement.presets.ant },
		grasshopper = { density = 10, size = { 2700, 3600 }, loop = 0, group = "ground",
		                words = { biomes = { "meadow", "savanna" }, grounds = { "grass" } },
		                movement = movement.presets.grasshopper },
		crabs = { density = 6, size = { 900, 1200 }, loop = 0, group = "crabs",
		          words = { biomes = { "beach" }, grounds = { "sand", "rock" } }, movement = movement.presets.crab },
		firefly = { density = 0, size = { 1000, 1000 }, loop = 0, group = "fireflies" },
	},
	volumes = { crickets = 50, frogs = 50, meadow = 45, ambience = 35 },
	groups = {
		{ id = "swarms", label = "Swarms", sized = true },
		{ id = "butterflies", label = "Butterflies", sized = true },
		{ id = "ground", label = "On the ground", sized = true },
		{ id = "crabs", label = "Crabs", sized = true },
		{ id = "fireflies", label = "The fireflies' insects", sized = false },
	},
}
