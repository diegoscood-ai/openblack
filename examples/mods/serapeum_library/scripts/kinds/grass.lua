-- Grass: each picture of a grass mod's assets/ a kind of grass, named <Biome><Ground>_<kind>_<more>_<N>P.png
-- (serapeum_library.kinds.listed's rule), its kind's numbers shared by its pictures; its page the grass's amount (off,
-- sparse, normal, lush) and each picture's own. A spec: listed's, with its `group` and its kinds.

local listed = require("serapeum_library.kinds.listed")

local grass = {}

-- the spec as listed reads it: one group, its own amount, its labels the mod's own texts (its `mod`)
local function as_listed(spec)
	return { group = spec.group, label = spec.label or "Grass", preset = "group", kinds = spec.kinds, mod = spec.mod,
	         folders = spec.folders, groups = { { id = spec.group, label = spec.label or "Grass" } } }
end

-- Each picture a grass kind (serapeum_library.kinds.listed)
function grass.kinds(spec, report)
	return listed.kinds(as_listed(spec), report)
end

-- The data stage's part: every picture's kind defined
function grass.define(spec)
	listed.define(as_listed(spec))
end

-- The settings stage's part: the grass's amount, then each picture shown or not and its own amount, with its preview
function grass.page(spec)
	return listed.page(as_listed(spec))
end

return grass
