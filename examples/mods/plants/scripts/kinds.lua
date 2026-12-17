-- The plants' kinds: where each grows by the land's words (or the game's own grounds and conditions, for the waters and
-- the shallows), how many a cell (at Normal) and how tall, its patches and its slope, and its group. Files named
-- <Biome><Ground>_<kind>_<more>_<N>P.png or <Biome><Ground>_<kind>_<more>.glb in assets/ take these; their own words
-- narrow them. The kinds' words are those of the user's own files (shells, stones, algae, footprint, rushes)
return {
	mod = "plants",
	preset = "all",
	label = "Plants",
	groups = {
		-- the flat flowers off by default: the 3D flowers take their place, and the butterflies perch on those
		{ id = "flowers", label = "Flat flowers", shown = false },
		{ id = "bushes", label = "Bushes" },
		{ id = "desert", label = "Desert" },
		{ id = "water", label = "Water's edge" },
		-- the beach's things, 30% of them kept in the shallows
		{ id = "beach", label = "Beach", shallows = 30 },
		{ id = "models", label = "3D plants" },
	},
	kinds = {
		{ word = "flower", density = 3, size = { 600, 1200 }, biomes = { "meadow", "forest" }, grounds = { "grass" },
		  tint = false, patch = { metres = 6, mean = 0.5 }, slope = { full = 24, none = 31 }, group = "flowers" },
		{ word = "bush", density = 2, size = { 500, 1000 }, biomes = { "meadow", "forest", "savanna" },
		  grounds = { "grass", "soil" }, tint = false, patch = { metres = 20, mean = 0.5 }, slope = { full = 28, none = 35 },
		  group = "bushes" },
		-- the desert (the user, 2026-12-16): only dry bushes, the dunes' plants and cacti
		{ word = "dry_bush", density = 3, size = { 400, 900 }, biomes = { "desert", "savanna" },
		  grounds = { "grass", "sand", "rock", "mud", "soil" }, tint = false, saturation = 80,
		  patch = { metres = 20, mean = 0.5 }, slope = { full = 28, none = 35 }, group = "desert" },
		{ word = "cactus", density = 2, size = { 750, 1900 }, biomes = { "desert" }, grounds = { "sand", "soil", "rock" },
		  tint = false, patch = { metres = 10, mean = 0.35 }, slope = { full = 20, none = 28 }, group = "desert" },
		{ word = "dune_plant", density = 4, size = { 300, 800 }, biomes = { "beach", "desert" }, grounds = { "sand" },
		  near = { "coastal" }, tint = false, saturation = 70, patch = { metres = 18, mean = 0.5 },
		  slope = { full = 20, none = 28 }, group = "desert" },
		-- by fresh water, the desert's too (the user, 2026-12-16: water plants mixed with the reeds): the rushes (reeds) within 3 m
		-- of it, on any ground of a bank; the water plants at its edge and in it, on the game's own wet grounds, mixed with
		-- the reeds by patches of their own
		{ word = "rushes", density = 16, size = { 1000, 1800 }, grounds = { "grass", "sand", "rock", "mud", "soil" },
		  fresh_water = 3, tint = false, patch = { metres = 12, mean = 0.6 }, slope = { full = 20, none = 30 },
		  group = "water" },
		{ word = "water_plant", density = 2, size = { 300, 600 },
		  ground = { "shallow_water", "river_mud", "wet_earth", "wet_sand", "wet_grass" }, fresh_water = 1, tint = false,
		  patch = { metres = 12, mean = 0.4 }, group = "water" },
		-- the beach's things, lying on it: shells, starfish and stones on the beach's sand and rock by the sea, algae on the
		-- wet sand and in the shallows, coral in the shallows alone, footprints in the sand
		{ word = "shells", density = 1, size = { 100, 200 }, biomes = { "beach" }, grounds = { "sand", "rock" },
		  near = { "sea", "coastal" }, group = "beach" },
		{ word = "starfish", density = 1, size = { 100, 200 }, biomes = { "beach" }, grounds = { "sand" },
		  near = { "sea", "coastal" }, group = "beach" },
		{ word = "stones", density = 1, size = { 150, 300 }, biomes = { "beach" }, grounds = { "sand", "rock" },
		  near = { "sea", "coastal" }, group = "beach" },
		{ word = "footprint", density = 1, size = { 100, 200 }, biomes = { "beach" }, grounds = { "sand" },
		  near = { "sea", "coastal" }, patch = { metres = 8, mean = 0.3 }, group = "beach" },
		{ word = "algae", density = 1, size = { 100, 300 }, ground = { "wet_sand", "shallow_water" }, near = { "coast" },
		  group = "beach" },
		{ word = "coral", density = 1, size = { 200, 500 }, ground = { "shallow_water" }, near = { "coast" },
		  group = "beach" },
		-- the 3D plants, models (.glb): the flowers the butterflies perch on (any mesh kind named for a flower), clover,
		-- ferns in the shade, and the jungle's own
		{ word = "flower", mesh = true, density = 1, size = { 300, 600 }, biomes = { "meadow", "forest" }, grounds = { "grass" },
		  patch = { metres = 8, mean = 0.5 }, slope = { full = 24, none = 31 }, group = "models" },
		{ word = "clover", mesh = true, density = 2, size = { 100, 250 }, biomes = { "meadow" }, grounds = { "grass" },
		  patch = { metres = 6, mean = 0.4 }, slope = { full = 24, none = 31 }, group = "models" },
		{ word = "fern", mesh = true, density = 3, size = { 500, 1000 }, biomes = { "forest", "jungle" },
		  grounds = { "grass", "soil" }, patch = { metres = 10, mean = 0.5 }, slope = { full = 28, none = 35 },
		  group = "models" },
		{ word = "tropical_plant", mesh = true, density = 1, size = { 700, 1500 }, biomes = { "jungle" },
		  grounds = { "grass", "soil" }, patch = { metres = 12, mean = 0.5 }, slope = { full = 24, none = 31 },
		  group = "models" },
		{ word = "tropical_flower", mesh = true, density = 1, size = { 500, 1000 }, biomes = { "jungle" },
		  grounds = { "grass" }, patch = { metres = 8, mean = 0.5 }, slope = { full = 24, none = 31 }, group = "models" },
	},
}
