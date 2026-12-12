-- The SDK's example of stage (a), its data stage: one of the original's meshes, the first Celtic house, drawn with the
-- mod's own model. The replacement changes the look only: the house keeps the original's size, points and states for
-- the game logic. The model is the mod's meshes/BuildingCeltic1.glb, which the modder brings; the game draws it once
-- stage (a)'s import of glTF models is in.
sdk.define.replace_mesh("BuildingCeltic1", "meshes/BuildingCeltic1")

print("the first Celtic house is drawn with " .. sdk.id .. ":meshes/BuildingCeltic1")
