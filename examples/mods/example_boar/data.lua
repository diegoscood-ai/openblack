-- The SDK's example of the data stage: an edit of one of the original's rows and a variant made from it. The
-- original's rows are named by their names in info.dat, spaces as _ ("base:Pig", "base:Oak_Tree", "base:Celtic_Hut").
-- The boar is the pig with its own numbers, its own mesh and its name; it keeps everything it does not name (the pig's
-- skeleton, animations and behaviour, and its size and footprint for the game logic). Its traits: it runs from a
-- villager within 20 m, through the original's flight from a frightening thing, and lives in herds of up to 6.
--
-- Its mesh is the mod's meshes/boar.glb, which the modder brings: a model skinned to the pig's skeleton, each joint
-- named for the pig's bone it moves (BW_s00_b000 to BW_s00_b012), so that the pig's own clips move it. The user's
-- model, user_files/mod_economia/assets/2_Natural_Economy_Mod/1_Animals/Boar/BW_Mesh_028_AnimalPig1_RIG.glb, is one,
-- copied in as meshes/boar.glb; without the file the boar looks as a pig.
data.animal["base:Pig"].max_flock_size = 8

data.animal["example_boar:boar"] = data.copy("base:Pig", {
	fears_humans = true,
	flee_distance = 20,
	herd = true,
	herd_size = 6,
	hunger = 4,
	mesh = "meshes/boar",
	name = "Boar",
})

print("the boar is a variant of the pig, in herds of up to " .. data.animal["base:Pig"].max_flock_size .. " pigs and 6 boars")
