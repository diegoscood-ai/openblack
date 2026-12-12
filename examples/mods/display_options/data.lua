-- Each player's own (local: they change only the display, never the game). The engine reads them by their names, of
-- this mod only; the first value of each keeps the game's own, as without the mod
setting "frame_counter" {
	type = "choice",
	values = { "as the game", "shown", "hidden" },
	default = "as the game",
	label = "Frame counter",
}
setting "vsync" {
	type = "choice",
	values = { "as the command line", "on", "off" },
	default = "as the command line",
	label = "Vertical sync",
}
