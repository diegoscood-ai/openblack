-- The mod's tests: a test file returns its tests by name, each run in the mod's own state by ModLoader_RunTests
-- (docs/wiki/sdk/testing.md), with sdk.test.equal
local greeting = require("greeting")

return {
	a_day_has_its_line = function()
		sdk.test.equal(greeting.line(3), "Hello from the template mod, on day 3")
	end,
}
