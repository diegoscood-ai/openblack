-- The three animals, shared by the data and the control stages: each one's base, its herd and where its herds are made
-- in Land 1 (x and z in the game's units; the places are open ground beside the land's own flocks)
return {
	boar = { base = "base:Pig", herd = 5, places = { { 1860, 2560 }, { 1700, 2440 }, { 2470, 2660 } } },
	deer = { base = "base:Horse", herd = 4, places = { { 1980, 3040 }, { 2540, 2750 }, { 1620, 2530 } } },
	-- the bulls join the land's own cow flocks: at most this many, one to a flock
	bull = { base = "base:Cow", bulls = 2 },
}
