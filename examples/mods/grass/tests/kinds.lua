-- The grass's kinds: none in the desert, and the densities the specs give (a word not the SDK's is refused at load)
local kinds = require("grass.kinds")

local function contains(list, word)
	for _, one in ipairs(list or {}) do
		if one == word then
			return true
		end
	end
	return false
end

return {

	none_grows_in_the_desert = function()
		for _, kind in ipairs(kinds.kinds) do
			sdk.test.equal(contains(kind.biomes, "desert"), false)
		end
	end,
	the_densities_are_the_specs = function()
		local by = {}
		for _, kind in ipairs(kinds.kinds) do
			by[kind.word] = kind.density
		end
		sdk.test.equal(by.grass, 60)
		sdk.test.equal(by.tall_grass, 15)
		sdk.test.equal(by.dry_grass, 40)
		sdk.test.equal(by.wet_grass, 30)
	end,
}
