-- The plants' kinds: the desert's only dry bushes, cacti and dune plants, and every kind in a group of the page (a word
-- not the SDK's is refused at load)
local kinds = require("plants.kinds")

local function contains(list, word)
	for _, one in ipairs(list or {}) do
		if one == word then
			return true
		end
	end
	return false
end

return {

	the_desert_grows_only_its_own = function()
		for _, kind in ipairs(kinds.kinds) do
			if contains(kind.biomes, "desert") then
				sdk.test.equal(kind.word == "dry_bush" or kind.word == "cactus" or kind.word == "dune_plant", true)
			end
		end
	end,
	every_kind_has_its_group = function()
		local groups = {}
		for _, group in ipairs(kinds.groups) do
			groups[group.id] = true
		end
		for _, kind in ipairs(kinds.kinds) do
			sdk.test.equal(groups[kind.group], true)
		end
	end,
}
