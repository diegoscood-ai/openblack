-- The user's natural plants: grass, flowers, rushes, water plants, dead bushes, beach things, ferns, tropical and tundra
-- plants, drawn over the land by its ground through the grass mod
return {
	id = "plantas_naturales",
	name = "Plantas naturales",
	description = "Grass, flowers, rushes, water plants, beach things, ferns, tropical and tundra plants, by the land's ground.",
	version = "1.0.0",
	author = "openblack",
	api = 1,
	requires = { "grass" },
	changes_play = false,
	-- online: this machine's look only, needed by no other player (docs/wiki/sdk/online-roles.md)
	online = "client",
}
