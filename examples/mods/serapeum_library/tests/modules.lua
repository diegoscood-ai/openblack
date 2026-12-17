-- The Serapeum Library's own modules, the functions the content mods' tests do not reach: names' word reading, the
-- critters' movement builders, the object panel's setting and the sea turtles' life numbers
local names = require("serapeum_library.names")
local movement = require("serapeum_library.movement")
local ui = require("serapeum_library.settings")
local herds = require("serapeum_library.herds")

-- whether a call fails, its message holding `part`
local function fails_with(part, fn, ...)
	local ok, why = pcall(fn, ...)
	return not ok and string.find(tostring(why), part, 1, true) ~= nil
end

local biomes = { { "desert", "desert" }, { "snow", "snow" } }
local grounds = { { "sand", "sand" }, { "snow", "snow" } }

return {
	a_word_means_its_entry_or_one_letter_off_a_long_one = function()
		sdk.test.equal(names.meaning("Desert", biomes), "desert")
		sdk.test.equal(names.meaning("Dessert", biomes), "desert")
		-- one letter off a word under 5 letters is not read
		sdk.test.equal(names.meaning("Sant", grounds), nil)
		-- one letter off two meanings at once is not read either
		sdk.test.equal(names.meaning("Grase", { { "grass", "grass" }, { "grade", "grade" } }), nil)
	end,
	a_part_is_a_biome_then_a_ground = function()
		local found = names.biome_ground("DesertSand", biomes, grounds)
		sdk.test.equal(found.biome, "desert")
		sdk.test.equal(found.ground, "sand")
		sdk.test.equal(found.biome_word, "desert")
		-- one word of both lists is both
		local snow = names.biome_ground("Snow", biomes, grounds)
		sdk.test.equal(snow.biome, "snow")
		sdk.test.equal(snow.ground, "snow")
		local none, why = names.biome_ground("Swamp", biomes, grounds)
		sdk.test.equal(none, nil)
		sdk.test.equal(why, "no biome or ground is called Swamp")
		local _, three = names.biome_ground("DesertSandSnow", biomes, grounds)
		sdk.test.equal(three, "its words are a biome and a ground at most, not DesertSandSnow")
	end,
	a_land_textures_words_come_before_its_name = function()
		local found = names.land_texture({ kind = "png", stem = "DesertSand_Land1_Sand_3" }, biomes, grounds)
		sdk.test.equal(found.texture, "Land1_Sand_3")
		sdk.test.equal(found.biome, "desert")
		sdk.test.equal(found.ground, "sand")
		-- as the game exported it: nothing said, and no why
		local plain, none = names.land_texture({ kind = "png", stem = "Land1_Sand_3" }, biomes, grounds)
		sdk.test.equal(plain, nil)
		sdk.test.equal(none, nil)
		local _, why = names.land_texture({ kind = "png", stem = "picture" }, biomes, grounds)
		sdk.test.equal(why, "not named <Words>_<Land>_<Kind>_<n>.png")
		sdk.test.equal(names.land_texture({ kind = "gif", stem = "DesertSand_Land1_Sand_3" }, biomes, grounds), nil)
	end,
	the_swim_and_hover_builders_check_their_numbers = function()
		local swim = movement.swim({ speed = { 0.5, 1.5 }, reach = 3, flee = 8 })
		sdk.test.equal(swim.routine, "swim")
		sdk.test.equal(swim.speed[2], 1.5)
		sdk.test.equal(swim.reach, 3)
		sdk.test.equal(fails_with("swim: reach is a number from 0 to 100", movement.swim, { reach = 200 }), true)
		sdk.test.equal(fails_with("swim: no key jump", movement.swim, { jump = 1 }), true)
		local hover = movement.hover({ loop = 0.4, rest = { 2, 6 } })
		sdk.test.equal(hover.routine, "hover")
		sdk.test.equal(hover.rest[2], 6)
		sdk.test.equal(fails_with("hover: rest is { least, most } from 0 to 60", movement.hover, { rest = { 6, 2 } }),
			true)
	end,
	an_object_panel_shows_three_fields_at_most = function()
		local panel = ui.objects({ id = "kinds", items = { "daisy" }, fields = { on = 1, density = 2 } })
		sdk.test.equal(panel.type, "list")
		sdk.test.equal(panel.panel, "objects")
		sdk.test.equal(fails_with("an object panel shows at most 3 fields an item", ui.objects,
			{ id = "kinds", items = { "daisy" }, fields = { a = 1, b = 2, c = 3, d = 4 } }), true)
		sdk.test.equal(fails_with("setting kinds has no key colour", ui.objects, { id = "kinds", colour = 1 }), true)
	end,
	the_sea_turtles_life_keeps_its_step_apart_from_its_turn = function()
		local life = herds.lives.rise_and_sink({ thing = "animals:sea_turtle" })
		sdk.test.equal(life.depth, 400)
		sdk.test.equal(life.depth_step, 20)
		sdk.test.equal(life.shore, 10)
		sdk.test.equal(type(life.step), "function")
		sdk.test.equal(type(life.start), "function")
		sdk.test.equal(herds.lives.rise_and_sink({ step = 50, depth = 100 }).depth_step, 50)
	end,
}
