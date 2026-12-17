-- The grass's kinds: where each grows by the land's words, how many a cell (at Normal) and how tall, its patches and
-- its slope. Pictures named <Biome><Ground>_<kind>_<more>_<N>P.png in assets/ take these; their own words narrow them
return {
	mod = "grass",
	group = "grass",
	kinds = {
		-- green grass of the meadows, forests and jungles
		{ word = "grass", density = 60, size = { 600, 1400 }, biomes = { "meadow", "forest", "jungle" },
		  grounds = { "grass" }, saturation = 100, patch = { metres = 14, mean = 0.5 }, slope = { full = 24, none = 31 } },
		-- taller, in fewer and smaller patches, of the meadows and jungles
		{ word = "tall_grass", density = 15, size = { 900, 1700 }, biomes = { "meadow", "jungle" }, grounds = { "grass" },
		  saturation = 100, patch = { metres = 10, mean = 0.35 }, slope = { full = 18, none = 24 } },
		-- dry grass of the savanna, on its grass and its soil, never greener than its ground
		{ word = "dry_grass", density = 40, size = { 400, 1000 }, biomes = { "savanna" }, grounds = { "grass", "soil" },
		  saturation = 80, patch = { metres = 16, mean = 0.5 }, slope = { full = 24, none = 31 } },
		-- by fresh water on any grass ground but the desert's
		{ word = "wet_grass", density = 30, size = { 500, 1100 },
		  biomes = { "meadow", "forest", "jungle", "savanna", "beach", "mountain" }, grounds = { "grass" }, fresh_water = 8,
		  saturation = 110, patch = { metres = 10, mean = 0.5 }, slope = { full = 24, none = 31 } },
	},
}
