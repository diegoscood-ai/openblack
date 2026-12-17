-- The long hut: the Celtic hut with its own model, which the modder brings as assets/longhut.glb, its submeshes named
-- BW_sNN_pNN as the hut's states (the plan, the scaffold's steps, the whole building); without the file it looks as the
-- hut. Everything else is the hut's: its villagers, its size and footprint for the game logic
data.abode["example_building_variant:longhut"] = data.copy("base:Celtic_Hut", {
	mesh = "assets/longhut",
	name = "Long hut",
})
