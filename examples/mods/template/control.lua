-- The control stage: wires the mod's modules to the game's events. This one says a line each new day, while its
-- setting is on (scripts/greeting)
local greeting = require("greeting")

sdk.on.day(greeting.day)
