-- serapeum_library.kinds: what is placed over the land by its ground and biome, found from a mod's files by their names. A
-- content mod hands it its own words and numbers (its spec) and gets its kinds defined and its settings page; the
-- engine places and draws them (the plants' and the critters' passes), and reads nature's own settings (the Serapeum Library's
-- settings.lua) for all of them.

local kinds = {}

local critters = require("serapeum_library.kinds.critters")
local grass = require("serapeum_library.kinds.grass")
local listed = require("serapeum_library.kinds.listed")

-- the grass, the same way (serapeum_library.kinds.grass): its kinds by the land's words, each picture's numbers shared
-- by its kind's
kinds.grass = grass.define
kinds.grass_page = grass.page

-- any plants by a table of kinds: `kinds.listed(spec)` in data.lua defines them, `return kinds.listed_page(spec)` in
-- settings.lua is their page (serapeum_library.kinds.listed): each file a kind of the table, its groups and one preset
-- over all of them
kinds.listed = listed.define
kinds.listed_page = listed.page

-- the critters and their ambiences, the same way (serapeum_library.kinds.critters)
kinds.critters = critters.define
kinds.critter_page = critters.page

return kinds
