-- serapeum_library.movement: how a critter kind moves, for sdk.define.critter's `movement`. Each builder checks its
-- numbers and gives the table the engine steps the kind by, over the base game's own steps (Mods/Nature/Movement.h):
-- swim (a fish's swim and turn about a wandering point), hover (a firefly's loops about a perch, and flights between
-- perches) and walk (a short way on the ground, a pause). The presets are the old critters' numbers, to copy and change.

local movement = {}

-- a { least, most } pair of numbers from `low` to `high`, or an error naming the field
local function pair(name, field, value, low, high)
	if value == nil then
		return nil
	end
	if type(value) ~= "table" or type(value[1]) ~= "number" or type(value[2]) ~= "number" or value[1] < low or
		value[2] > high or value[1] > value[2] then
		error("serapeum_library.movement." .. name .. ": " .. field .. " is { least, most } from " .. low .. " to " .. high, 3)
	end
	return { value[1], value[2] }
end

-- a number from `low` to `high`, or an error naming the field
local function number(name, field, value, low, high)
	if value == nil then
		return nil
	end
	if type(value) ~= "number" or value < low or value > high then
		error("serapeum_library.movement." .. name .. ": " .. field .. " is a number from " .. low .. " to " .. high, 3)
	end
	return value
end

-- the keys a builder takes, others refused
local function only(name, spec, keys)
	spec = spec or {}
	for key in pairs(spec) do
		local known = false
		for _, one in ipairs(keys) do
			known = known or key == one
		end
		if not known then
			error("serapeum_library.movement." .. name .. ": no key " .. tostring(key), 3)
		end
	end
	return spec
end

-- `movement.swim{ speed = { 0.5, 1.5 }, reach = 3, flee = 8 }`: weaving about a point that wanders within `reach` metres
function movement.swim(spec)
	spec = only("swim", spec, { "speed", "reach", "flee" })
	return { routine = "swim", speed = pair("swim", "speed", spec.speed, 0, 20), reach = number("swim", "reach", spec.reach, 0, 100),
	         flee = number("swim", "flee", spec.flee, 0, 100) }
end

-- `movement.hover{ loop = 0.4, speed = { 2, 2 }, rest = { 2, 6 }, reach = 15, flee = 3 }`: loops about a perch, `loop`
-- times a firefly's, resting `rest` seconds, then a flight at `speed` to another perch within `reach` metres
function movement.hover(spec)
	spec = only("hover", spec, { "loop", "speed", "rest", "reach", "flee" })
	return { routine = "hover", loop = number("hover", "loop", spec.loop, 0, 10), speed = pair("hover", "speed", spec.speed, 0, 20),
	         rest = pair("hover", "rest", spec.rest, 0, 60), reach = number("hover", "reach", spec.reach, 0, 100),
	         flee = number("hover", "flee", spec.flee, 0, 100) }
end

-- `movement.walk{ speed = { 0.2, 0.6 }, reach = 2, rest = { 1, 3 }, flee = 3, sideways = true }`: a walk of up to `reach`
-- metres at `speed`, a pause of `rest` seconds; a sideways walker faces across its way
function movement.walk(spec)
	spec = only("walk", spec, { "speed", "reach", "rest", "flee", "sideways" })
	if spec.sideways ~= nil and type(spec.sideways) ~= "boolean" then
		error("serapeum_library.movement.walk: sideways is true or false", 2)
	end
	return { routine = "walk", speed = pair("walk", "speed", spec.speed, 0, 20), reach = number("walk", "reach", spec.reach, 0, 100),
	         rest = pair("walk", "rest", spec.rest, 0, 60), flee = number("walk", "flee", spec.flee, 0, 100),
	         sideways = spec.sideways }
end

-- The presets: the old critters' numbers (the butterflies' routine the user approved on 2026-12-16)
movement.presets = {
	butterfly = movement.hover({ loop = 0.4, speed = { 2, 2 }, rest = { 2, 6 }, reach = 15, flee = 3 }),
	moth = movement.hover({ loop = 0.5 }),
	swarm = movement.hover({ loop = 1 }),
	-- a swarm of flies weaving about a point that wanders 3 m from its place, as a fish swims about its shoal's
	flies = movement.swim({ speed = { 0.5, 1.5 }, reach = 3, flee = 4 }),
	bee = movement.hover({ loop = 0.3 }),
	crab = movement.walk({ sideways = true }),
	-- an ants' column creeping a metre or so, then still a while
	ant = movement.walk({ speed = { 0.05, 0.15 }, reach = 1, rest = { 2, 5 } }),
	-- a grasshopper all but still, shifting a hand's breadth now and then, jumping away from what comes within 3 m
	grasshopper = movement.walk({ speed = { 0.02, 0.05 }, reach = 0.2, rest = { 4, 10 }, flee = 3 }),
}

return movement
