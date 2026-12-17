-- The critters' kinds: their numbers are the old mod's, and the ants and crabs live where the specs say (meadow,
-- desert and savanna; the beach's sand and rock); a word not the SDK's is refused at load
local spec = require("critters.spec")

local function contains(list, word)
	for _, one in ipairs(list or {}) do
		if one == word then
			return true
		end
	end
	return false
end

return {
	the_numbers_are_the_old_mods = function()
		sdk.test.equal(spec.numbers.butterflies.density, 3)
		sdk.test.equal(spec.numbers.bees.density, 6)
		sdk.test.equal(spec.numbers.flies.density, 4)
		sdk.test.equal(spec.numbers.moths.density, 3)
		sdk.test.equal(spec.numbers.ants.density, 8)
		sdk.test.equal(spec.numbers.grasshopper.density, 10)
		sdk.test.equal(spec.numbers.crabs.density, 6)
	end,

	the_ants_and_crabs_live_where_the_specs_say = function()
		sdk.test.equal(contains(spec.numbers.ants.words.biomes, "meadow"), true)
		sdk.test.equal(contains(spec.numbers.ants.words.biomes, "desert"), true)
		sdk.test.equal(contains(spec.numbers.ants.words.biomes, "forest"), false)
		sdk.test.equal(contains(spec.numbers.crabs.words.biomes, "beach"), true)
	end,
	the_butterflies_fly_the_approved_routine = function()
		sdk.test.equal(spec.numbers.butterflies.movement.routine, "hover")
		sdk.test.equal(spec.numbers.butterflies.movement.rest[2], 6)
	end,
}
