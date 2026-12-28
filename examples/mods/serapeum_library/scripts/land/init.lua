-- serapeum_library.land: the questions a mod asks of the land, in metres, over the engine's reads (sdk.world, in thousandths).
-- The land's size is read from the land itself, so a bigger land needs no change here.

local land = {}

local k_Thousand = 1000

-- the land's side in metres, 0 for none
function land.size()
	return sdk.world.size() // k_Thousand
end

-- What the land is at x, z (metres), in the turn (sdk.world.read): its biome, ground, water, coast, ambient, slope
-- (thousandths of a degree), altitude, colour and figure; nil off the land. Its fresh water only with `fresh_metres`
-- (1 to 100): thousandths of a metre within that many metres, nil for none there; a reading without it leaves the
-- search for fresh water out, and its cost
function land.reading(x, z, fresh_metres)
	if fresh_metres == nil then
		return sdk.world.read(x * k_Thousand, z * k_Thousand)
	end
	return sdk.world.read(x * k_Thousand, z * k_Thousand, fresh_metres)
end

-- the biome's name, one of the engine's (k_ModSdkBiomes): water, snow, mountain, beach, desert, forest, meadow, generic
-- or volcanic; a land texture's words (sdk.world.words: Savanna, Jungle...) are read as the one each stands for
function land.biome_at(x, z)
	local r = land.reading(x, z)
	return r and r.biome
end

-- the slope in thousandths of a degree
function land.slope_at(x, z)
	local r = land.reading(x, z)
	return r and r.slope
end

-- whether fresh water is within that many metres
function land.near_fresh_water(x, z, metres)
	local r = land.reading(x, z, math.max(1, math.min(metres, 100)))
	return r ~= nil and r.fresh_water ~= nil and r.fresh_water <= metres * k_Thousand
end

-- whether the ground there is mostly a figure painted in its material (a land's own drawing, kept clear)
function land.on_figure(x, z)
	local r = land.reading(x, z)
	return r ~= nil and r.figure >= 500
end

-- whether the land's cell at x, z is water
function land.water_at(x, z)
	local _, cell = sdk.world.ground(x * k_Thousand, z * k_Thousand)
	return cell ~= nil and cell.water
end

-- Whether x, z is sand by the sea: the sea's or the coast's ambient, not the water itself, and wet sand, or plain sand
-- with water within `shore` metres along x or z (a land's beaches may be plain sand)
function land.sand_by_the_sea(x, z, shore)
	local ground, cell = sdk.world.ground(x * k_Thousand, z * k_Thousand)
	if cell == nil or cell.water or (cell.ambient ~= "sea" and cell.ambient ~= "coastal") then
		return false
	end
	if ground == "wet_sand" then
		return true
	end
	return ground == "sand" and (land.water_at(x + shore, z) or land.water_at(x - shore, z) or
		land.water_at(x, z + shore) or land.water_at(x, z - shore))
end

-- In the library's data.lua: the game's own land textures' words (land/default_words.lua), declared by their keys
-- so that every mod reads them (sdk.define.ground_words); a later mod's, or a renamed texture's, go over them
function land.declare_default_words()
	local defaults = require("serapeum_library.land.default_words")
	local keys = {}
	for key in pairs(defaults) do
		keys[#keys + 1] = key
	end
	table.sort(keys)
	for _, key in ipairs(keys) do
		sdk.define.ground_words(key, { biome = defaults[key].biome, ground = defaults[key].ground })
	end
end

return land
