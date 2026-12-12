-- The SDK's example of the game's events: the mod answers the things of a kind made and gone, and a day begun, instead
-- of looking at every thing every turn. A turn's events reach the mods at their step of that turn, after the game's own
-- code, in the order they happened (those the mods' own changes make, at the next); the things a land is made with, or
-- a saved game loaded, are made events too, told apart by why: "land", "load" or "play".
local animals = 0
local born = 0

sdk.on.made("animal", function(thing, kind, why)
	animals = animals + 1
	if why == "play" then
		born = born + 1
	end
end)

sdk.on.gone("animal", function(thing, kind, why)
	animals = animals - 1
end)

sdk.on.day(function(day)
	print("day " .. day .. " begins with " .. animals .. " animals, " .. born .. " of them come in play")
end)
