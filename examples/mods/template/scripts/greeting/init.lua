-- A module that is a folder: `require("greeting")` takes scripts/greeting/init.lua. A module returns a table and
-- keeps no globals; its pieces come from the same folder (`require("greeting.words")`)
local words = require("greeting.words")

local greeting = {}

-- the line of a day
function greeting.line(day)
	return words.hello .. ", on day " .. day
end

-- a new day: its line in the log, while the setting is on
function greeting.day(day)
	if sdk.settings.get("say_hello") then
		print(greeting.line(day))
	end
end

return greeting
