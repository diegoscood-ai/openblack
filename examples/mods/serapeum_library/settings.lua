-- Nature's settings, each player's own: they change only the drawing, never the game. The engine reads them by their
-- names for every plant and critter mod; the rest of nature's numbers are the engine's own (docs/wiki/sdk/plants.md)
local ui = require("serapeum_library.settings")

return {
	-- how far from the camera the plants and the critters are drawn
	ui.slider({ id = "distance", min = 20, max = 200, step = 10, default = 60, label = "Nature: draw distance (m)" }),
	-- the share of each kind's plants a cell grows
	ui.slider({ id = "amount", min = 0, max = 100, step = 10, default = 100, label = "Nature: amount (%)" }),
	-- how strongly the game's own wind sways the plants, its storms too
	ui.slider({ id = "wind", min = 0, max = 200, step = 10, default = 100, label = "Nature: wind (%)" }),
	-- how strongly the player's hand bends the plants near it, before they spring back
	ui.slider({ id = "hand_bend", min = 0, max = 200, step = 10, default = 100, label = "Nature: hand bend (%)" }),
	-- the frame rate kept: while the frames run slower, fewer plants are drawn, evenly, and never more than the
	-- engine's budget a frame; 0 keeps none (no budget, no target)
	ui.slider({ id = "keep_fps", min = 0, max = 240, step = 10, default = 60, label = "Nature: keep FPS (0 off)" }),
}
