-- Things found by their files' names: a mod drops a file named by its rule into assets/ and it is a kind, with no
-- code. One rule for every kind of file: <Words>_<name>, its words first, written as joined capitalised words
-- (DesertSand: desert, then sand) or as one word in any case (Desert, desert), then its own name. Where a name says
-- where something is (the plants, the lands' textures) its words are a biome and a ground, each from its own list and
-- either left out: <Biome><Ground> (DesertSand, Desert, Sand; names.biome_ground). The plants'
-- pictures end in their planes (<Words>_<name>_<N>P.png), the critters' animations and ambiences are <Words>_<name>.gif
-- and .mp3 (or only <Words>), the lands' textures <Words>_<Land>_<Texture>.png (names.land_texture). This module reads
-- the names only; the words that mean something (a biome, a ground, a critter, a place) are the calling mod's own
-- tables. Every list is in the order of the files' paths, byte by byte, so every machine reads them alike.

local names = {}

-- a text in lower case (A to Z only, as the files' names are read on every machine alike)
local function lower(text)
	return (string.gsub(text, "[A-Z]", string.lower))
end

-- whether two words are one letter apart: one letter changed, added or left out
local function one_letter_apart(a, b)
	if #a > #b then
		a, b = b, a
	end
	if #b - #a > 1 then
		return false
	end
	local i = 1
	while i <= #a and string.byte(a, i) == string.byte(b, i) do
		i = i + 1
	end
	if #a == #b then
		return i > #a or string.sub(a, i + 1) == string.sub(b, i + 1)
	end
	return string.sub(a, i) == string.sub(b, i + 1)
end

-- A word's meaning in `words`, a list of { word, meaning } pairs: its own entry in any case, or one letter off one
-- entry of 5 letters or more when only one meaning may be meant (Dessert a desert); nil for a word it cannot tell
function names.meaning(word, words)
	local low = lower(word)
	for _, pair in ipairs(words) do
		if low == pair[1] then
			return pair[2]
		end
	end
	local near
	for _, pair in ipairs(words) do
		if #pair[1] >= 5 and one_letter_apart(low, pair[1]) then
			if near ~= nil and near ~= pair[2] then
				return nil
			end
			near = pair[2]
		end
	end
	return near
end

-- A word part's meanings: the part written as joined capitalised words ("DesertSand") or as one word in any case
-- ("desert"), each word read by names.meaning in `words` (a word's digits at its end left out when it means nothing
-- with them); the meanings in order and the words as written, or nil and the first word it cannot tell
function names.words(part, words)
	local list = {}
	if string.find(part, "^[A-Z]") ~= nil and string.find(part, "[a-z0-9][A-Z]") ~= nil then
		for word in string.gmatch(part, "[A-Z][a-z0-9]*") do
			list[#list + 1] = word
		end
		if table.concat(list) ~= part then
			return nil, part
		end
	else
		list[1] = part
	end
	local meanings = {}
	for i, word in ipairs(list) do
		local meaning = names.meaning(word, words)
		if meaning == nil then
			local bare = string.gsub(word, "[0-9]+$", "")
			meaning = bare ~= "" and bare ~= word and names.meaning(bare, words) or nil
		end
		if meaning == nil then
			return nil, word
		end
		meanings[i] = meaning
	end
	return meanings, list
end

-- A word part's biome and ground (names.words' parts): at most one biome of `biomes` followed by at most one ground of
-- `grounds` (each a list of { word, meaning }), at least one of them: { biome = <meaning or nil>, ground = <meaning or
-- nil>, biome_word = <the biome as written, lower case> }, or nil and why; one word of both lists is both (Snow)
function names.biome_ground(part, biomes, grounds)
	local list = {}
	if string.find(part, "^[A-Z]") ~= nil and string.find(part, "[a-z0-9][A-Z]") ~= nil then
		for word in string.gmatch(part, "[A-Z][a-z0-9]*") do
			list[#list + 1] = word
		end
		if table.concat(list) ~= part then
			return nil, "its words are joined capitalised words, not " .. part
		end
	else
		list[1] = part
	end
	if #list > 2 then
		return nil, "its words are a biome and a ground at most, not " .. part
	end
	local found = {}
	local at = 1
	local biome = names.meaning(list[at], biomes)
	if biome ~= nil then
		found.biome = biome
		found.biome_word = lower(list[at])
		at = at + 1
	end
	-- one word of both lists is both (Snow: the snow biome on snow)
	if #list == 1 and found.biome ~= nil then
		found.ground = names.meaning(list[1], grounds)
	elseif list[at] ~= nil then
		local ground = names.meaning(list[at], grounds)
		if ground == nil then
			return nil, (found.biome == nil and "no biome or ground is called " or "no ground is called ") .. list[at]
		end
		found.ground = ground
	end
	if found.biome == nil and found.ground == nil then
		return nil, "no biome or ground is called " .. part
	end
	return found
end

-- A critter or ambience file's stem: its word part (before the first _, or all of it) and its name in lower case
local function split_stem(stem)
	local first = string.find(stem, "_", 1, true)
	return first ~= nil and string.sub(stem, 1, first - 1) or stem, lower(stem)
end

-- the SDK's word lists as { word, word } pairs, for the names that say where a thing is
local function each_its_own(list)
	local pairs_ = {}
	for _, word in ipairs(list) do
		pairs_[#pairs_ + 1] = { word, word }
	end
	return pairs_
end
local sdk_words = sdk.world.words()
names.biomes = each_its_own(sdk_words.biomes)
names.grounds = each_its_own(sdk_words.grounds)

-- The critter files among `files`: each animated .gif named <Biome><Ground>_<Kind>_<name> (where it lives first,
-- both words left out at will: names.biome_ground over names.biomes and names.grounds), its kind part's words a
-- critter of `spec.kinds` (a list of { word, kind }) and, a firefly's only, a colour of `spec.colours`, is
-- { animation, kind, colour, biome, ground, name };
-- each .mp3 whose words hold a place of `spec.places` ({ word, place }) is an ambience { sound, place, name }. A file
-- named otherwise is printed as `<path>.<kind>: <why>, left out`
-- "it names no <what> (<word>, <word>...)": each kind's first word of `pairs` ({ word, kind }...), in their order
local function names_none(what, pairs_)
	local seen, words = {}, {}
	for _, pair in ipairs(pairs_) do
		if not seen[pair[2]] then
			seen[pair[2]] = true
			words[#words + 1] = pair[1]
		end
	end
	return "it names no " .. what .. " (" .. table.concat(words, ", ") .. ")"
end

function names.critters(files, spec)
	-- why a file is left out: the spec's own words, else made from its kinds and places
	local no_kind = spec.no_kind or names_none("critter", spec.kinds)
	local no_place = spec.no_place or names_none("place", spec.places)
	local critter_words = {}
	for _, pair in ipairs(spec.kinds) do
		critter_words[#critter_words + 1] = { pair[1], { kind = pair[2] } }
	end
	for _, colour in ipairs(spec.colours) do
		critter_words[#critter_words + 1] = { colour, { colour = colour } }
	end
	local critters, ambiences = {}, {}
	for _, file in ipairs(files) do
		local where = file.path .. "." .. file.kind
		local part, name = split_stem(file.stem)
		if (file.kind == "gif" or file.kind == "mp3") and string.find(name, "^[a-z0-9_]*$") == nil then
			print(where .. ": its name is letters, digits and _, left out")
		elseif file.kind == "gif" then
			local critter = { animation = file.path, name = name, colour = "" }
			-- where it lives, when its first part says it and a kind part follows
			local rest = string.sub(file.stem, #part + 2)
			local place = rest ~= "" and names.biome_ground(part, names.biomes, names.grounds) or nil
			if place ~= nil then
				critter.biome = place.biome
				critter.ground = place.ground
				part = split_stem(rest)
			end
			for _, meaning in ipairs(names.words(part, critter_words) or {}) do
				critter.kind = critter.kind or meaning.kind
				if critter.colour == "" and meaning.colour ~= nil then
					critter.colour = meaning.colour
				end
			end
			if critter.kind == nil then
				print(where .. ": " .. no_kind .. ", left out")
			else
				critter.colour = critter.kind == spec.coloured and critter.colour or ""
				critters[#critters + 1] = critter
			end
		elseif file.kind == "mp3" then
			local meanings = names.words(part, spec.places)
			if meanings == nil then
				print(where .. ": " .. no_place .. ", left out")
			else
				ambiences[#ambiences + 1] = { sound = file.path, place = meanings[1], name = name }
			end
		end
	end
	return critters, ambiences
end


-- the kinds a land's texture is named by (the game's catalog: <Land>_<Kind>_<n>)
local land_kinds = { Water = true, Earth = true, Sand = true, Rock = true, Grass = true, Snow = true, Ground = true,
	Figure = true }

-- One land texture file's words, from an entry of sdk.assets.files: a file <Biome><Ground>_<Land>_<Kind>_<n>.png (its
-- land's texture <Land>_<Kind>_<n>, renamed with words before it; names.biome_ground) is { texture =
-- "<Land>_<Kind>_<n>", biome, ground }; a file as the game exported it (<Land>_<Kind>_<n>.png) is nil with no why, as
-- it says nothing; nil and why for one whose words mean nothing or that is not a land's texture
function names.land_texture(file, biomes, grounds)
	if file.kind ~= "png" then
		return nil
	end
	local parts = {}
	for part in string.gmatch(file.stem, "[^_]+") do
		parts[#parts + 1] = part
	end
	local count = #parts
	if count < 3 or string.find(parts[count], "^[0-9]+$") == nil or not land_kinds[parts[count - 1]] then
		return nil, "not named <Words>_<Land>_<Kind>_<n>.png"
	end
	if count == 3 then
		return nil
	end
	if count > 4 then
		return nil, "its words are one part, joined capitalised words (DesertSand), before <Land>_<Kind>_<n>"
	end
	local found, why = names.biome_ground(parts[1], biomes, grounds)
	if found == nil then
		return nil, why
	end
	return { texture = parts[2] .. "_" .. parts[3] .. "_" .. parts[4], biome = found.biome, ground = found.ground }
end

return names
