-- The plants' framework mod: the engine's plants pass, switched on for every mod that defines plant kinds
return {
	id = "grass",
	name = "Grass",
	description = "Plants and grass drawn over the land by its ground: the drawing distance and density, for the plant mods.",
	version = "1.0.0",
	author = "openblack",
	api = 1,
	changes_play = false,
	-- online: this machine's look only, needed by no other player (docs/wiki/sdk/online-roles.md)
	online = "client",
}
