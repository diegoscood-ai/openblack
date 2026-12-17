-- serapeum_library.models: a mod's .glb in place of one of the original's meshes (docs/wiki/sdk/models.md). The model's
-- parts follow the modders' rule (BW_sNN_pMM a part, BW_phys its physics part, BW_sNN_bBBB a joint), and the engine
-- checks it against the original before it is used: an error refuses that replacement and the original draws on.
-- In data.lua only.

local models = {}

local known = { mesh = true, model = true, collision = true }

-- `models.replace({ mesh = "BuildingCelticHouse", model = "assets/models/celtic_house", collision = "original" })`:
-- `mesh` the original's mesh by its name or its number, `model` the .glb of the mod's assets/ without its extension,
-- `collision` "original" (the default: the original's collision, the look only) or "own" (its BW_phys part: play)
function models.replace(spec)
	if type(spec) ~= "table" then
		error("serapeum_library.models.replace: a table of mesh, model and collision", 2)
	end
	for key in pairs(spec) do
		if not known[key] then
			error("serapeum_library.models.replace: no key " .. tostring(key), 2)
		end
	end
	if type(spec.mesh) ~= "string" and math.type(spec.mesh) ~= "integer" then
		error("serapeum_library.models.replace: mesh is the original's mesh, by its name or its number", 2)
	end
	if type(spec.model) ~= "string" or string.sub(spec.model, 1, 7) ~= "assets/" then
		error("serapeum_library.models.replace: model is a .glb of the mod's assets/, without its extension", 2)
	end
	local collision = spec.collision or "original"
	if collision ~= "original" and collision ~= "own" then
		error("serapeum_library.models.replace: collision is \"original\" or \"own\"", 2)
	end
	sdk.define.replace_mesh(tostring(spec.mesh), spec.model, collision)
end

return models
