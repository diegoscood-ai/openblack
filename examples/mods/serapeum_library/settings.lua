-- Nature's settings, each player's own: they change only the drawing, never the game. The engine reads them by their
-- names for the mods' grass (docs/wiki/sdk/grass.md)
local ui = require("serapeum_library.settings")

return {
	-- how strongly the game's own wind sways the grass, its storms too
	ui.slider({ id = "wind", min = 0, max = 200, step = 10, default = 100, label = "Nature: wind (%)" }),
	-- how strongly the player's hand bends the grass near it, before it springs back
	ui.slider({ id = "hand_bend", min = 0, max = 200, step = 10, default = 100, label = "Nature: hand bend (%)" }),
}
