-- The land's animals counted as they are made and go, instead of looking at every thing every turn. A turn's events
-- reach the mods at their step of that turn, after the game's own code, in the order they happened (those the mods'
-- own changes make, at the next); the things a land is made with, or a saved game loaded, are made events too, told
-- apart by why: "land", "load" or "play".
local census = { animals = 0, born = 0 }

-- A land's things begin (a new land, or a saved game loaded): counted again from none, as its made events come after
function census.land()
	census.animals = 0
	census.born = 0
end

function census.made(_, _, why)
	census.animals = census.animals + 1
	if why == "play" then
		census.born = census.born + 1
	end
end

function census.gone()
	census.animals = census.animals - 1
end

function census.day(day)
	print("day " .. day .. " begins with " .. census.animals .. " animals, " .. census.born .. " of them come in play")
end

return census
