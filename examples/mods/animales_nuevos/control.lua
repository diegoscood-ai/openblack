-- On Land 1's first turn the herds of boars and deer are made at their places, and a bull joins each of the first of
-- the land's own cow flocks. The mod's record says it was done, so a saved game loaded makes no more.
local kinds = require("kinds")

-- the cows the land was made with, as they are made
local cows = {}
sdk.on.made("animal", function(thing, kind, why)
	if why == "land" and sdk.world.kind_of(thing) == kinds.bull.base then
		cows[#cows + 1] = thing
	end
end)

local function herds(variant, kind)
	for _, place in ipairs(kind.places) do
		local made, why = sdk.world.make_flock(variant, place[1] * 1000, place[2] * 1000, kind.herd)
		print(made ~= nil and (#made .. " " .. variant .. " at " .. place[1] .. ", " .. place[2]) or why)
	end
end

sdk.on.turn(function()
	if sdk.state.record.placed or sdk.world.land() ~= 1 then
		return
	end
	sdk.state.record.placed = true
	herds("animales_nuevos:boar", kinds.boar)
	herds("animales_nuevos:deer", kinds.deer)
	-- one bull to a flock, beside one of its cows
	local flocks = {}
	local bulls = 0
	for _, cow in ipairs(cows) do
		local flock = sdk.world.flock_of(cow)
		if bulls < kinds.bull.bulls and flock ~= nil and not flocks[flock] then
			local x, z = sdk.world.place_of(cow)
			local bull = x ~= nil and sdk.world.make("animales_nuevos:bull", x + 2000, z) or nil
			if bull ~= nil and sdk.world.join_flock(bull, cow) then
				flocks[flock] = true
				bulls = bulls + 1
			end
		end
	end
	print(bulls .. " bulls among the cows")
end)
