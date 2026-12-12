-- The three variants. Each mesh is the user's rigged model of the base's own mesh, skinned to its skeleton by its
-- BW_s00_bNNN joints, so the base's own clips move it; the modder copies them into this mod's meshes/ folder:
--   meshes/boar.glb from user_files/mod_economia/assets/2_Natural_Economy_Mod/1_Animals/Boar/BW_Mesh_028_AnimalPig1_RIG.glb
--   meshes/deer.glb from user_files/mod_economia/assets/2_Natural_Economy_Mod/1_Animals/Deer/BW_Mesh_019_AnimalHorse1_RIG.glb
--   meshes/bull.glb from user_files/mod_economia/assets/2_Natural_Economy_Mod/1_Animals/Bull/BW_Mesh_016_AnimalBull1_RIG.glb
-- Without a file the animal looks as its base.
local kinds = require("kinds")

data.animal["animales_nuevos:boar"] = data.copy(kinds.boar.base, {
	mesh = "meshes/boar",
	name = "Boar",
	fears_humans = true,
	flee_distance = 20,
	herd = true,
	herd_size = kinds.boar.herd + 1,
})

data.animal["animales_nuevos:deer"] = data.copy(kinds.deer.base, {
	mesh = "meshes/deer",
	name = "Deer",
	fears_humans = true,
	flee_distance = 30,
	herd = true,
	herd_size = kinds.deer.herd + 1,
})

data.animal["animales_nuevos:bull"] = data.copy(kinds.bull.base, {
	mesh = "meshes/bull",
	name = "Bull",
})
