-- The terrain's words: the Serapeum Library's defaults for every shipped texture, each a key of 40 hexadecimal digits
-- and words of the SDK's own lists, so a renamed file needs only the words that differ
local defaults = require("serapeum_library.land.default_words")

local function contains(list, word)
	for _, one in ipairs(list or {}) do
		if one == word then
			return true
		end
	end
	return false
end

return {
	every_shipped_texture_has_its_words = function()
		local count = 0
		for _ in pairs(defaults) do
			count = count + 1
		end
		sdk.test.equal(count, 76)
	end,
	every_key_and_word_is_good = function()
		local words = sdk.world.words()
		for key, given in pairs(defaults) do
			sdk.test.equal(string.find(key, "^[0-9a-f]+$") ~= nil and #key == 40, true)
			if given.biome ~= nil then
				sdk.test.equal(contains(words.biomes, given.biome), true)
			end
			sdk.test.equal(contains(words.grounds, given.ground), true)
		end
	end,
}
