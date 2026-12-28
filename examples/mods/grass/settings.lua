-- The settings stage: the grass's own, each player's: how many tufts against the row's density (data.lua), how far
-- from the camera they are drawn, how tall against the row's heights, and how strongly they gather in patches and the slope thins them. Only the look changes; the field follows them after the pause menu closes
-- (docs/wiki/sdk/grass.md#settings)
local ui = require("serapeum_library.settings")
return {
	ui.slider({ id = "density", min = 0, max = 100, step = 5, default = 50, label = "Density (%)" }),
	ui.slider({ id = "draw_distance", min = 80, max = 410, step = 10, default = 250, label = "Draw distance (m)" }),
	ui.slider({ id = "size", min = 25, max = 200, step = 5, default = 100, label = "Size (%)" }),
	ui.slider({ id = "patches", min = 0, max = 100, step = 10, default = 70, label = "Patches (%)" }),
	ui.slider({ id = "slope", min = 0, max = 100, step = 5, default = 50, label = "Slope (%)" }),
}
