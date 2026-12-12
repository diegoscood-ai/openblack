-- The display options' framework mod: the frame counter and the vertical sync, chosen in the Mods tab
return {
	id = "display_options",
	name = "Display options",
	description = "The frame counter and the vertical sync, chosen in the Mods tab's settings.",
	version = "1.0.0",
	author = "openblack",
	api = 1,
	changes_play = false,
	-- online: this machine's look only, needed by no other player (docs/wiki/sdk/online-roles.md)
	online = "client",
}
