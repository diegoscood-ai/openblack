-- The SDK's example of a modular model, its control stage: each thing drawn with the cart, as it is made, takes a chest
-- in the cart's first place (the slot Place_1, one of its children shown) and a Celtic roof (the object Roof_Fabric's
-- material, one of those the catalog gives it). The choices are the thing's, saved with the game, and change its look
-- only; a thing that is not drawn with the cart answers nil, and is left as it is.
sdk.on.made("abode", function(thing, kind, why)
	if sdk.model.set_slot(thing, "Place_1", "Chest_A_P1") then
		sdk.model.set_material(thing, "Roof_Fabric", "Roof_Celtic")
	end
end)
