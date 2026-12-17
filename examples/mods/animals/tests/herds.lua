-- The animals' kinds and the herds' rules: every word the SDK's, the walk over the land, which readings suit a kind,
-- the herds' sizes, the land's own things kept clear and the settings applied
local spec = require("animals.spec")
local herds = require("serapeum_library.herds")

-- a fake settings reader from a table
local function settings(values)
	return function(name)
		return values[name]
	end
end

return {
	every_word_is_the_sdks = function()
		sdk.test.equal(#herds.wrong_words(spec, sdk.world.words(), "animals"), 0)
		local wrong = herds.wrong_words({ kinds = { { id = "x", biomes = { "meadoww" }, grounds = { "grass" } } } },
			sdk.world.words(), "animals")
		sdk.test.equal(wrong[1], "animals:x: meadoww is not a biome")
	end,

	the_walk_visits_every_point_once_from_each_corner = function()
		for corner = 0, 3 do
			local seen, count = {}, 0
			for index = 0, 15 do
				local column, row = herds.walk_point(index, 4, corner)
				local at = column .. ":" .. row
				sdk.test.equal(seen[at], nil)
				seen[at] = true
				count = count + 1
			end
			sdk.test.equal(count, 16)
		end
		-- from the far corner, the first point is the last one's of the near corner
		local column, row = herds.walk_point(0, 4, 3)
		sdk.test.equal(column, 3)
		sdk.test.equal(row, 3)
	end,
	a_reading_suits_a_kind_by_its_words_slope_water_and_figure = function()
		local sheep = spec.kinds[1]
		local meadow = { biome_word = "meadow", ground_word = "grass", slope = 5000, water = false, figure = 0 }
		sdk.test.equal(herds.suits(sheep, meadow), true)
		sdk.test.equal(herds.suits(sheep, { biome_word = "desert", ground_word = "grass", slope = 0, figure = 0 }), false)
		sdk.test.equal(herds.suits(sheep, { biome_word = "meadow", ground_word = "rock", slope = 0, figure = 0 }), false)
		sdk.test.equal(herds.suits(sheep, { biome_word = "meadow", ground_word = "grass", slope = 20000, figure = 0 }), false)
		sdk.test.equal(herds.suits(sheep, { biome_word = "meadow", ground_word = "grass", slope = 0, water = true }), false)
		sdk.test.equal(herds.suits(sheep, { biome_word = "meadow", ground_word = "grass", slope = 0, figure = 600 }), false)
		sdk.test.equal(herds.suits(sheep, nil), false)
	end,
	a_herds_size_is_drawn_from_its_range = function()
		sdk.test.equal(herds.size_of({ 3, 6 }, function(n)
			sdk.test.equal(n, 4)
			return 0
		end), 3)
		sdk.test.equal(herds.size_of({ 3, 6 }, function(n)
			return n - 1
		end), 6)
		sdk.test.equal(herds.size_of({ 2, 2 }, function()
			error("no draw for a fixed size")
		end), 2)
	end,
	the_land_things_squares_keep_the_base_animals_away = function()
		local squares = { [herds.square_of(1000, 1000)] = true }
		sdk.test.equal(herds.near_squares(squares, 1020, 1020, 150), true)
		sdk.test.equal(herds.near_squares(squares, 1180, 1020, 150), true)
		sdk.test.equal(herds.near_squares(squares, 1300, 1020, 150), false)
		sdk.test.equal(herds.near_squares({}, 1000, 1000, 150), false)
	end,
	the_scan_step_grows_with_the_land_so_a_scan_is_about_128_points_a_side = function()
		sdk.test.equal(herds.step_of(40, 5120), 40)
		sdk.test.equal(herds.step_of(40, 2560), 40)
		sdk.test.equal(herds.step_of(40, 20480), 160)
		sdk.test.equal(20480 // herds.step_of(40, 20480), 128)
		sdk.test.equal(herds.step_of(40, 5121), 41)
	end,
	every_record_key_is_one_a_save_keeps = function()
		for _, key in ipairs({ herds.key("done", 1), herds.key("made", 12, "sea_turtle"), herds.key("spots", 3) }) do
			sdk.test.equal(string.find(key, "^[A-Za-z0-9_]+$") ~= nil, true)
		end
		sdk.test.equal(herds.key("made", 2, "boar"), "herds_made_2_boar")
	end,
	the_predators_are_off_and_the_amounts_apply = function()
		local plain = herds.amount(spec, settings({}))
		for _, kind in ipairs(plain.kinds) do
			sdk.test.equal(kind.predator, nil)
		end
		local with = herds.amount(spec, settings({ predators = true }))
		sdk.test.equal(#with.kinds, #spec.kinds)
		-- few of all, many sheep: 2 herds of sheep at 50 then 160 percent are 1.6, so 2
		local few = herds.amount(spec, settings({ amount = "few", ["animals.sheep.amount"] = "many" }))
		sdk.test.equal(few.kinds[1].id, "sheep")
		sdk.test.equal(few.kinds[1].herds, 2)
		local off = herds.amount(spec, settings({ amount = "off" }))
		sdk.test.equal(off.kinds[1].herds, 0)
		local hidden = herds.amount(spec, settings({ ["animals.sheep.on"] = false }))
		sdk.test.equal(hidden.kinds[1].id, "goat")
	end,
}
