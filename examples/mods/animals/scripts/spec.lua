-- The animals' kinds: where each lives by the land's words, its herd's size, its herds a land at Normal, and its
-- traits. The base animals' table and the story lands' rule are the user's (confirmed 2026-12-17): the base animals
-- keep 150 m from the things the land was made with (its quests' things among them), the variants not; the predators
-- stay off by default (the mod's `predators` switch) until the user answers
local life = require("serapeum_library.herds").lives.rise_and_sink({ thing = "animals:sea_turtle" })

return {
	step = 40,
	per_turn = 256,
	clear = 60,
	from_land_things = 150,
	kinds = {
		-- the game's own animals
		{ id = "sheep", thing = "base:Sheep", base = true, biomes = { "meadow", "mountain" }, grounds = { "grass" },
		  herd = { 4, 6 }, herds = 2 },
		{ id = "goat", thing = "base:Goat", base = true, biomes = { "mountain", "meadow" },
		  grounds = { "grass", "rock", "soil" }, herd = { 3, 4 }, herds = 1, max_slope = 30 },
		{ id = "cow", thing = "base:Cow", base = true, biomes = { "meadow" }, grounds = { "grass" }, herd = { 3, 5 },
		  herds = 2 },
		{ id = "horse", thing = "base:Horse", base = true, biomes = { "meadow", "savanna" }, grounds = { "grass" },
		  herd = { 3, 4 }, herds = 1 },
		{ id = "pig", thing = "base:Pig", base = true, biomes = { "forest", "meadow" }, grounds = { "grass", "soil", "mud" },
		  herd = { 3, 4 }, herds = 1 },
		{ id = "zebra", thing = "base:Zebra", base = true, biomes = { "savanna" }, grounds = { "grass", "soil" },
		  herd = { 4, 6 }, herds = 2 },
		{ id = "tortoise", thing = "base:Tortoise", base = true, biomes = { "savanna", "desert", "beach" },
		  grounds = { "sand", "soil" }, herd = { 1, 2 }, herds = 1 },
		{ id = "lion", thing = "base:Lion", base = true, predator = true, biomes = { "savanna", "desert" }, herd = { 1, 2 },
		  herds = 1, apart = 600 },
		{ id = "leopard", thing = "base:Leopard", base = true, predator = true, biomes = { "jungle", "savanna" },
		  herd = { 1, 1 }, herds = 1, apart = 600 },
		{ id = "tiger", thing = "base:Tiger", base = true, predator = true, biomes = { "jungle", "forest" }, herd = { 1, 1 },
		  herds = 1, apart = 600 },
		{ id = "wolf", thing = "base:Wolf", base = true, predator = true, biomes = { "forest", "snow", "mountain" },
		  herd = { 2, 4 }, herds = 1, apart = 600 },
		-- the user's variants
		{ id = "boar", thing = "animals:boar", biomes = { "forest", "jungle" }, grounds = { "grass", "soil", "mud" },
		  herd = { 3, 6 }, herds = 2 },
		{ id = "deer", thing = "animals:deer", biomes = { "forest", "meadow" }, grounds = { "grass" }, herd = { 3, 5 },
		  herds = 2 },
		{ id = "bull", thing = "animals:bull", join = "base:Cow", herds = 2 },
		{ id = "sea_turtle", thing = "animals:sea_turtle", where = "sea_sand", shore = 10, herd = { 2, 2 }, herds = 3,
		  apart = 500, life = life },
	},
	-- the variants: each a copy of its base with the user's model (assets/<id>.glb) and its own numbers
	variants = {
		boar = { base = "base:Pig", name = "Boar", size_from = 850, size_to = 1150, fears_humans = true,
		         flee_distance = 20, herd = true },
		deer = { base = "base:Horse", name = "Deer", size_from = 900, size_to = 1150, fears_humans = true,
		         flee_distance = 30, herd = true },
		bull = { base = "base:Cow", name = "Bull", size_from = 1000, size_to = 1200 },
		sea_turtle = { base = "base:Tortoise", name = "Sea turtle", size_from = 900, size_to = 1200, herd = true },
	},
}
