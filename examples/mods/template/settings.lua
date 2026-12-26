-- The settings stage: runs first, alone, and returns the mod's settings, which the Mods tab shows on its Settings
-- page. Each label is the key of its words in text/ (here setting.say_hello)
local ui = require("serapeum_library.settings")

return {
	ui.toggle({ id = "say_hello", default = true, label = "Say hello each day" }),
}
