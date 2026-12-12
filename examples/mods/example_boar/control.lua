-- The SDK's example of a variant made in play: one boar, made once in a game's first turn beside the animals of
-- Land 1's first village (x 1905 and z 2600 in the game's units, given in thousandths). The mod's record says it was
-- made, so a saved game loaded does not make another; the boar itself is in the save as a pig, with its variant in the
-- side file.
sdk.on.turn(function()
	if sdk.state.record.boar_made then
		return
	end
	sdk.state.record.boar_made = true
	local boar, why = sdk.world.make("example_boar:boar", 1905000, 2600000)
	print(boar ~= nil and "a boar was made" or why)
end)
