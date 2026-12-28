-- The SDK's example of a replaced mesh, its data stage: one of the original's meshes, the first Celtic house, drawn with the
-- mod's own model. The replacement changes the look only: the house keeps the original's size, points and states for
-- the game logic. The model is the mod's assets/BuildingCeltic1.glb, which the modder brings.
sdk.define.replace_mesh("BuildingCeltic1", "assets/BuildingCeltic1")

print("the first Celtic house is drawn with " .. sdk.id .. ":assets/BuildingCeltic1")
