-- One long hut, made whole once in a game's first turn beside Land 1's first village (x 1935 and z 2600 in the game's
-- units, given in thousandths), of the town nearest it, and a second one laid as a plan for the town's builders to
-- build (x 1955, z 2620, turned a quarter, 1571 thousandths of a radian), as the town's own plans are built. The mod's
-- record says it was done, so a saved game loaded does not make more; the huts are in the save as Celtic huts, with
-- their variant in the side file.
sdk.on.turn(function()
	if sdk.state.record.hut_made or sdk.world.land() ~= 1 then
		return
	end
	sdk.state.record.hut_made = true
	local hut, why = sdk.world.make("example_building_variant:longhut", 1935000, 2600000)
	print(hut ~= nil and "a long hut was made" or why)
	local plan, refused = sdk.world.build("example_building_variant:longhut", 1955000, 2620000, 1571)
	print(plan ~= nil and "a long hut is being built" or refused)
end)

-- the built one, once the town's builders finish it: its town and what it holds
sdk.on.built(function(hut, variant)
	local state = sdk.world.building_of(hut)
	print(variant .. " built in town " .. tostring(state and state.town) .. ", " .. (state and state.percent or 0) ..
	      " thousandths, " .. (state and state.wood or 0) .. " wood")
end)
