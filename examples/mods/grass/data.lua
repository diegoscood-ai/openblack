-- The plants' settings, each player's own (local: they change only the drawing, never the game). The engine reads them
-- by their names, so the plant mods that require this one share them
setting "plants_distance" {
	type = "slider",
	min = 20,
	max = 200,
	step = 10,
	default = 60,
	label = "Plants: drawing distance (m)",
}
setting "plants_density" {
	type = "slider",
	min = 0,
	max = 100,
	step = 10,
	default = 100,
	label = "Plants: density (%)",
}
-- how the player's hand bends the plants near it, away from it and along its movement, before they spring back
setting "plants_bend_radius" {
	type = "slider",
	min = 0,
	max = 10,
	step = 1,
	default = 3,
	label = "Plants: the hand bends them within (m)",
}
setting "plants_bend_strength" {
	type = "slider",
	min = 0,
	max = 200,
	step = 10,
	default = 100,
	label = "Plants: how strongly the hand bends them (%)",
}

-- The plant kinds the plant mods register, for the mods built on them (sdk.mods.get("grass")): each kind's mod, name,
-- grounds and conditions, in the order registered
local kinds = {}
local grounds = {}

local function names(list, what)
	if list == nil then
		return {}
	end
	if type(list) ~= "table" then
		error("grass.register: " .. what .. " is a list of names")
	end
	local copy = {}
	for i, name in ipairs(list) do
		if type(name) ~= "string" then
			error("grass.register: " .. what .. " is a list of names")
		end
		copy[i] = name
	end
	return copy
end

sdk.export({
	-- grass.register({ mod = sdk.id, name = "grass_1", ground = { "grass" }, near = { "coast" } }): a plant kind a mod
	-- defined (sdk.define.plant) made known to the mods built on the plants; gives its id, "<mod>:<name>"
	register = function(kind)
		if type(kind) ~= "table" or type(kind.mod) ~= "string" or type(kind.name) ~= "string" then
			error("grass.register: a kind is { mod = sdk.id, name = ..., ground = { ... } }")
		end
		local id = kind.mod .. ":" .. kind.name
		for _, known in ipairs(kinds) do
			if known.id == id then
				error("grass.register: " .. id .. " is registered once")
			end
		end
		local entry = { id = id, mod = kind.mod, name = kind.name, ground = names(kind.ground, "ground"),
		                near = names(kind.near, "near") }
		kinds[#kinds + 1] = entry
		for _, ground in ipairs(entry.ground) do
			grounds[ground] = grounds[ground] or {}
			local list = grounds[ground]
			list[#list + 1] = id
		end
		return id
	end,
	-- grass.by_ground("wet_sand"): the ids of the kinds registered on that ground, in the order registered
	by_ground = function(ground)
		return grounds[ground] or {}
	end,
	-- grass.kinds(): every kind registered, { id, mod, name, ground, near }, in the order registered
	kinds = function()
		return kinds
	end,
})
