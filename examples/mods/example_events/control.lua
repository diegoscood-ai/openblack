-- The SDK's example of the game's events: the animals made and gone, and each new day's line (scripts/census.lua)
local census = require("census")

sdk.on.land(census.land)
sdk.on.made("animal", census.made)
sdk.on.gone("animal", census.gone)
sdk.on.day(census.day)
