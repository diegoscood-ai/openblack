-- serapeum_library.herds: herds of animals placed by the land's words over a land's first turns, once a land, through
-- the game's own random stream so every player of an online game makes the same herds in the same places
-- (docs/wiki/sdk/animals.md). The land is read on a grid of points, a few hundred a turn, from a corner the game's
-- stream picks; each kind takes the first points that suit it, far enough from the other herds, the towns and the
-- things the land was made with, and its herd is made in the turn its spot is found. What it keeps is in the mod's
-- record under "herds_" (its keys letters, digits and _, as a save keeps them), so a saved game goes on where it stopped and a land done is never placed again.
--
-- A spec: { kinds = { { id, thing = "<mod>:<variant>" | "base:<name>", biomes = { ... }, grounds = { ... } (the land's
-- words), herd = { least, most }, herds = <a land>, max_slope = <degrees>, apart = <metres>, base = true (one of the
-- game's own animals: kept from the land's own things), where = "sea_sand" (sand by the sea, not words), join =
-- "base:<name>" (no herd of its own: one each joins that many flocks of the land's), predator = true, shown = <the
-- default>, life = herds.lives.rise_and_sink{ ... } }... }, step = <metres>, per_turn = <points>, clear = <metres from
-- a town>, from_land_things = <metres> }. The numbers in metres and whole degrees.

local land = require("serapeum_library.land")

local herds = {}

local k_Thousand = 1000
-- the squares the land's own things are kept in, so a saved game needs no list of them (metres)
local k_ThingSquare = 50

-- the record's key for a land, `herds_<what>_<land>[_<more>]`: letters, digits and _ only, as a save keeps a key
function herds.key(what, land_number, more)
	return "herds_" .. what .. "_" .. land_number .. (more ~= nil and ("_" .. more) or "")
end
local key = herds.key

local function contains(list, word)
	if list == nil then
		return true
	end
	for _, item in ipairs(list) do
		if item == word then
			return true
		end
	end
	return false
end

-- The scan's step on a land of `side` metres: the spec's own on a land of today's size (5120 m) or smaller, wider on a
-- bigger land in proportion, so a scan is about 128 by 128 points (some 64 turns) on any land; never under the spec's
function herds.step_of(step, side)
	return math.max(step, (step * side + 5119) // 5120)
end

-- The point `index` (0 first) of a walk over a grid of `count` points a side, row by row from `corner` (0 to 3: which
-- corner of the land it starts at), as its column and row
function herds.walk_point(index, count, corner)
	local row = index // count
	local column = index % count
	if corner == 1 or corner == 3 then
		column = count - 1 - column
	end
	if corner == 2 or corner == 3 then
		row = count - 1 - row
	end
	return column, row
end

-- Whether a reading of the land (sdk.world.read) suits a kind: its words among the kind's, under its most slope, not
-- water and not on a figure the land draws
function herds.suits(kind, reading)
	if reading == nil or reading.water or (reading.figure or 0) >= 500 then
		return false
	end
	if reading.slope ~= nil and reading.slope >= (kind.max_slope or 20) * k_Thousand then
		return false
	end
	return contains(kind.biomes, reading.biome_word) and contains(kind.grounds, reading.ground_word)
end

-- A herd's size, from its least to its most, by a draw of the game's stream (`draw(n)` gives 0 to n - 1)
function herds.size_of(range, draw)
	local least, most = range[1], range[2]
	if most <= least then
		return least
	end
	return least + draw(most - least + 1)
end

-- The square (k_ThingSquare metres) a point is in, as a key
function herds.square_of(x, z)
	return (x // k_ThingSquare) .. ":" .. (z // k_ThingSquare)
end

-- Whether any of `squares` (a set of square keys) lies within `metres` of x, z: each square within reach tested by its
-- nearest corner, so a thing anywhere in a square that near counts
function herds.near_squares(squares, x, z, metres)
	local reach = metres // k_ThingSquare + 1
	local sx, sz = x // k_ThingSquare, z // k_ThingSquare
	for dx = -reach, reach do
		for dz = -reach, reach do
			if squares[(sx + dx) .. ":" .. (sz + dz)] then
				local nx = math.max((sx + dx) * k_ThingSquare, math.min(x, (sx + dx + 1) * k_ThingSquare))
				local nz = math.max((sz + dz) * k_ThingSquare, math.min(z, (sz + dz + 1) * k_ThingSquare))
				if (nx - x) * (nx - x) + (nz - z) * (nz - z) < metres * metres then
					return true
				end
			end
		end
	end
	return false
end

-- the spots a land got, from the record: { { x, z }... }
local function spots_of(record, land_number)
	local spots = {}
	for x, z in string.gmatch(record[key("spots", land_number)] or "", "(%-?%d+),(%-?%d+)") do
		spots[#spots + 1] = { tonumber(x), tonumber(z) }
	end
	return spots
end

local function far_from(spots, x, z, apart)
	for _, spot in ipairs(spots) do
		local dx, dz = spot[1] - x, spot[2] - z
		if dx * dx + dz * dz < apart * apart then
			return false
		end
	end
	return true
end

-- The spec with the mod's settings applied (read in the turn): the amount preset, the predators' switch, each kind
-- shown and its own amount (the object panel's fields, `herds.page`), its herds a land rounded to the nearest; `get` is
-- sdk.settings.get by default
function herds.amount(spec, settings)
	local get = settings or sdk.settings.get
	local percent = ({ off = 0, few = 50, normal = 100, many = 160 })[get("amount") or "normal"] or 100
	local predators = get("predators") == true
	local kinds = {}
	for _, kind in ipairs(spec.kinds) do
		local shown = get("animals." .. kind.id .. ".on")
		if shown == nil then
			shown = kind.shown ~= false
		end
		if kind.predator and not predators then
			shown = false
		end
		if shown == true then
			local copy = {}
			for k, v in pairs(kind) do
				copy[k] = v
			end
			-- its own amount over the preset's: few, normal or many (50, 100, 160%), by its word
			local own = ({ few = 50, normal = 100, many = 160 })[get("animals." .. kind.id .. ".amount") or "normal"] or 100
			copy.herds = ((kind.herds or 1) * percent * own + 5000) // 10000
			kinds[#kinds + 1] = copy
		end
	end
	local made = {}
	for k, v in pairs(spec) do
		made[k] = v
	end
	made.kinds = kinds
	return made
end

-- The things the land was made with (or a saved game loaded with), by their squares, until its scan starts
local pending = { land = nil, squares = {}, cows = {} }
-- the land's squares while its scan runs (read again from the record after a load)
local current = { land = nil, squares = nil }
-- the things whose life the module runs, by their handles (made again from the made events after a load)
local living = {}
-- the kinds whose thing the game has not (an animal missing from its info.dat, or a variant no mod made), by id: each
-- said once and counted as done, so the scan's end does not wait for them
local missing = {}
local plan = nil

-- what is pending is the land's it was heard on: another land's let go
local function pending_here()
	local land_number = sdk.world.land()
	if pending.land ~= land_number then
		pending.land = land_number
		pending.squares, pending.cows = {}, {}
		pending.begun = land_number ~= nil and sdk.state.record[key("scan", land_number)] ~= nil
	end
end

local function note_thing(thing, why)
	if why ~= "land" and why ~= "load" then
		return
	end
	pending_here()
	-- (once the land's scan has begun its own things are in the record: nothing more to keep)
	if pending.begun then
		return
	end
	local x, z = sdk.world.place_of(thing)
	if x ~= nil then
		pending.squares[herds.square_of(x // k_Thousand, z // k_Thousand)] = true
	end
end

-- What is wrong with a spec's words, each "<mod>:<kind>: <word> is not a biome" (or a ground), against the SDK's own
-- lists (`words`, sdk.world.words()); an empty list when every word is one. A misspelt word would never match the land
function herds.wrong_words(spec, words, mod)
	local wrong = {}
	local function check(kind, list, known, what)
		for _, word in ipairs(list or {}) do
			if not contains(known, word) then
				wrong[#wrong + 1] = (mod or "herds") .. ":" .. kind.id .. ": " .. word .. " is not a " .. what
			end
		end
	end
	for _, kind in ipairs(spec.kinds or {}) do
		check(kind, kind.biomes, words.biomes, "biome")
		check(kind, kind.grounds, words.grounds, "ground")
	end
	return wrong
end

-- Set up the herds of a spec in a mod's control.lua: its words checked (a wrong one stops the mod, saying which), its
-- events heard, its settings read at each land's start
function herds.plan(spec)
	local wrong = herds.wrong_words(spec, sdk.world.words(), sdk.id)
	if #wrong > 0 then
		error(table.concat(wrong, "; "), 2)
	end
	plan = spec
	-- a land's things begin (a new land, or a saved game loaded): what was kept of the land before is let go, its
	-- things' handles above all (a load hands them out again: one kept would name another thing, or one twice)
	sdk.on.land(function()
		living = {}
		pending = { land = nil, squares = {}, cows = {} }
		current = { land = nil, squares = nil }
	end)
	for _, kind in ipairs({ "animal", "villager", "abode", "creature" }) do
		sdk.on.made(kind, function(thing, _, why)
			note_thing(thing, why)
			if kind == "animal" and (why == "land" or why == "load") then
				local of = not pending.begun and sdk.world.kind_of(thing) or nil
				if of ~= nil and string.sub(of, 1, 5) == "base:" then
					pending.cows[#pending.cows + 1] = { thing = thing, kind = of }
				end
				-- a thing living a life the module runs, as it was saved
				if sdk.state.get(thing, "herds_life", "phase") ~= nil then
					living[#living + 1] = thing
				end
			end
		end)
	end
	sdk.on.arrived(function(thing)
		if sdk.state.get(thing, "herds_life", "phase") == 3 then
			sdk.state.set(thing, "herds_life", "phase", 4)
		end
	end)
	sdk.on.lost(function(thing)
		sdk.state.remove(thing, "herds_life")
	end)
end

-- the fields a variant takes from its spec onto the copy of its base, and the most of a variant's herd
local k_VariantFields = { "name", "size_from", "size_to", "fears_humans", "flee_distance", "herd" }
local k_VariantHerdSize = 16

-- In a mod's data.lua: the spec's variants (`spec.variants`, by id: { base = "base:<name>", and k_VariantFields }) each
-- the copy of its base with the mod's model assets/<id>.glb, named "<mod>:<id>", in the order of their ids so every
-- machine defines them alike; a variant whose model is not there is left out, saying so, rather than made to look like
-- its base. Then the component a life keeps on its things
function herds.define_data(spec)
	local models = {}
	for _, file in ipairs(sdk.assets.files({ kinds = { "glb" } })) do
		models[string.lower(file.stem)] = file.path
	end
	local ids = {}
	for id in pairs(spec ~= nil and spec.variants or {}) do
		ids[#ids + 1] = id
	end
	table.sort(ids)
	for _, id in ipairs(ids) do
		local variant = spec.variants[id]
		if models[id] == nil then
			print(sdk.id .. ":" .. id .. ": no assets/" .. id .. ".glb, left out")
		else
			local numbers = { mesh = models[id], herd_size = k_VariantHerdSize }
			for _, field in ipairs(k_VariantFields) do
				numbers[field] = variant[field]
			end
			data.animal[sdk.id .. ":" .. id] = data.copy(variant.base, numbers)
		end
	end
	sdk.define.component("herds_life", { "phase", "x", "z", "depth", "until" })
end

-- the land's start: the walk's corner, the land's own things' squares kept, the joiners joined
local function begin(record, land_number, spec)
	record[key("scan", land_number)] = 0
	record[key("corner", land_number)] = sdk.random.game(4)
	local squares = {}
	for square in pairs(pending.squares) do
		squares[#squares + 1] = square
	end
	table.sort(squares)
	record[key("near", land_number)] = table.concat(squares, " ")
	-- the land's own herds count towards each kind's (a land whose own script made two flocks of sheep gets only what is
	-- missing): each base kind starts at its thing's flocks among the land's own animals (a lone one its own flock),
	-- never more than its herds
	local own, counted = {}, {}
	for _, animal in ipairs(pending.cows) do
		local flock = sdk.world.flock_of(animal.thing) or animal.thing
		if not counted[flock] then
			counted[flock] = true
			own[animal.kind] = (own[animal.kind] or 0) + 1
		end
	end
	for _, kind in ipairs(spec.kinds) do
		if kind.join == nil and kind.base and own[kind.thing] ~= nil then
			record[key("made", land_number, kind.id)] = math.min(kind.herds, own[kind.thing])
		end
	end
	-- the joiners (a bull among the cows): one to each flock of the land's own of their base, the flocks in the order
	-- their first animal was made
	for _, kind in ipairs(spec.kinds) do
		if kind.join ~= nil and kind.herds > 0 then
			local flocks, seen = {}, {}
			for _, cow in ipairs(pending.cows) do
				if cow.kind == kind.join then
					local flock = sdk.world.flock_of(cow.thing) or cow.thing
					if not seen[flock] then
						seen[flock] = true
						flocks[#flocks + 1] = cow.thing
					end
				end
			end
			local joined = 0
			for _, member in ipairs(flocks) do
				if joined >= kind.herds then
					break
				end
				local x, z = sdk.world.place_of(member)
				local made = x ~= nil and sdk.world.make(kind.thing, x, z) or nil
				if made ~= nil and sdk.world.join_flock(made, member) then
					joined = joined + 1
				end
			end
			record[key("made", land_number, kind.id)] = joined
		end
	end
	pending.squares, pending.cows = {}, {}
	pending.land, pending.begun = land_number, true
end

local function squares_of(record, land_number)
	if current.land ~= land_number or current.squares == nil then
		current.land = land_number
		current.squares = {}
		for square in string.gmatch(record[key("near", land_number)] or "", "%S+") do
			current.squares[square] = true
		end
	end
	return current.squares
end

local function start_life(kind, thing, x, z)
	if kind.life ~= nil then
		kind.life.start(thing, x, z)
		living[#living + 1] = thing
	end
end

-- The turn's scan state, read once a turn after the land's beginning: each kind's made count and its record key, how
-- many kinds are still short of their herds and the spots the land got. try_point keeps it up to date the moment it
-- makes a herd, so the next point reads what the record says
local function scan_state(record, land_number, spec)
	local state = { made = {}, keys = {}, short = 0, spots = spots_of(record, land_number) }
	for _, kind in ipairs(spec.kinds) do
		local made_key = key("made", land_number, kind.id)
		state.keys[kind.id] = made_key
		state.made[kind.id] = record[made_key] or 0
		if kind.join == nil and not missing[kind.id] and state.made[kind.id] < kind.herds then
			state.short = state.short + 1
		end
	end
	return state
end

-- the point read for each kind still short of its herds, in the kinds' order; one point a herd at most. Whether the
-- point is near the land's own things is worked out once, for the first base kind that suits it
local function try_point(record, land_number, spec, x, z, reading, state)
	local near = nil
	for _, kind in ipairs(spec.kinds) do
		local made = state.made[kind.id]
		if kind.join == nil and not missing[kind.id] and made < kind.herds then
			local suits
			if kind.where == "sea_sand" then
				suits = land.sand_by_the_sea(x, z, kind.shore or 10)
			else
				suits = herds.suits(kind, reading)
			end
			if suits then
				local clear = true
				if kind.base then
					if near == nil then
						near = herds.near_squares(squares_of(record, land_number), x, z, spec.from_land_things or 150)
					end
					clear = not near
				end
				if clear and far_from(state.spots, x, z, kind.apart or 300) then
					local size = herds.size_of(kind.herd, sdk.random.game)
					local things, why = sdk.world.make_flock(kind.thing, x * k_Thousand, z * k_Thousand, size)
					if things == nil and why ~= nil and (string.find(why, "the game has no animal", 1, true) or
						string.find(why, "no mod made a variant", 1, true)) then
						missing[kind.id] = true
						state.short = state.short - 1
						print(sdk.id .. ":" .. kind.id .. ": " .. kind.thing .. " is none of the game's animals, left out")
					end
					if things ~= nil then
						state.made[kind.id] = made + 1
						record[state.keys[kind.id]] = made + 1
						if made + 1 >= kind.herds then
							state.short = state.short - 1
						end
						local text = record[key("spots", land_number)] or ""
						record[key("spots", land_number)] = text .. (text ~= "" and " " or "") .. x .. "," .. z
						state.spots[#state.spots + 1] = { x, z }
						for _, thing in ipairs(things) do
							start_life(kind, thing, x, z)
						end
						return
					end
				end
			end
		end
	end
end

-- the towns' places in metres, read once a turn
local function town_places()
	local places = {}
	for _, town in ipairs(sdk.world.towns() or {}) do
		local tx, tz = sdk.world.place_of(town)
		if tx ~= nil then
			places[#places + 1] = { tx // k_Thousand, tz // k_Thousand }
		end
	end
	return places
end

-- whether x, z is within `metres` of a town, kept clear of herds
local function near_town(towns, x, z, metres)
	for _, town in ipairs(towns) do
		local dx, dz = town[1] - x, town[2] - z
		if dx * dx + dz * dz < metres * metres then
			return true
		end
	end
	return false
end

-- One turn of the herds, from the mod's own turn hook: the lives run, then a step of the land's scan
function herds.turn(turn)
	if plan == nil then
		return
	end
	local record = sdk.state.record
	herds.lives.run(turn, living)
	local land_number = sdk.world.land()
	if land_number == nil or record[key("done", land_number)] then
		return
	end
	local spec = herds.amount(plan)
	if record[key("scan", land_number)] == nil then
		begin(record, land_number, spec)
	end
	local side = land.size()
	local step = herds.step_of(spec.step or 40, side)
	local count = side // step
	local total = count * count
	local at = record[key("scan", land_number)]
	local corner = record[key("corner", land_number)]
	local last = math.min(total, at + (spec.per_turn or 256))
	local clear = spec.clear or 60
	local towns = town_places()
	local state = scan_state(record, land_number, spec)
	while at < last and state.short > 0 do
		local column, row = herds.walk_point(at, count, corner)
		local x, z = column * step + step // 2, row * step + step // 2
		if not near_town(towns, x, z, clear) then
			try_point(record, land_number, spec, x, z, land.reading(x, z), state)
		end
		at = at + 1
	end
	record[key("scan", land_number)] = at
	if at >= total or state.short == 0 then
		record[key("done", land_number)] = 1
		local said = {}
		for _, kind in ipairs(spec.kinds) do
			said[#said + 1] = kind.id .. " " .. (record[key("made", land_number, kind.id)] or 0)
		end
		print("herds on land " .. land_number .. ": " .. table.concat(said, ", "))
	end
end

-- The settings page (settings.lua): the amount preset and the predators' switch (off by default), then the object panel of the kinds, each shown or not and its own amount; each changes play, from the next
-- land
function herds.page(spec)
	local ui = require("serapeum_library.settings")
	local items, groups = {}, {}
	for _, kind in ipairs(spec.kinds) do
		items[#items + 1] = kind.id
		groups[kind.id] = kind.predator and "predators" or (kind.base and "animals" or "new")
	end
	return {
		ui.choice({ id = "amount", values = { "off", "few", "normal", "many" }, default = "normal", label = "Animals",
		            affects = "play" }),
		ui.toggle({ id = "predators", default = false, label = "Predators", affects = "play" }),
		ui.objects({
			id = "animals",
			items = items,
			groups = groups,
			preview = "animal",
			switch = "on",
			affects = "play",
			fields = {
				on = { type = "toggle", default = true, label = "Shown" },
				amount = { type = "choice", values = { "few", "normal", "many" }, default = "normal", label = "Amount" },
			},
		}),
	}
end

-- The lives a kind's things may live, each { start(thing, x, z), step(thing, turn) } over the "herds_life" component
herds.lives = {}

-- The sea turtles' life (user, 2026-12-15): it rises out of the sand at the waterline, walks the wet sand a while,
-- walks back to its place by the water and sinks into it, then rises again elsewhere along the same coast. Rising and
-- sinking are drawn only (sdk.world.set_drawn_depth); a sunk one is taken off and made again at its next place
function herds.lives.rise_and_sink(numbers)
	-- `step` is how deep it rises or sinks a turn, kept as depth_step: life.step is the life's turn below
	local life = { depth = numbers.depth or 400, depth_step = numbers.step or 20, walk_from = numbers.walk_from or 200,
	               walk_more = numbers.walk_more or 200, coast = numbers.coast or 200, tries = numbers.tries or 12,
	               lost_after = numbers.lost_after or 600, shore = numbers.shore or 10, thing = numbers.thing }
	local phases = { rise = 1, walk = 2, going = 3, sink = 4 }
	local function set(thing, field, value)
		sdk.state.set(thing, "herds_life", field, value)
	end
	local function get(thing, field)
		return sdk.state.get(thing, "herds_life", field)
	end
	function life.start(thing, x, z)
		set(thing, "phase", phases.rise)
		set(thing, "x", x)
		set(thing, "z", z)
		set(thing, "depth", life.depth)
		sdk.world.set_drawn_depth(thing, life.depth)
	end
	local function next_place(x, z)
		for _ = 1, life.tries do
			local nx = x + sdk.random.game(2 * life.coast + 1) - life.coast
			local nz = z + sdk.random.game(2 * life.coast + 1) - life.coast
			if land.sand_by_the_sea(nx, nz, life.shore) then
				return nx, nz
			end
		end
		return x, z
	end
	-- one turn of a thing's life; a new thing when it rose again elsewhere, false when it is gone
	function life.step(thing, turn)
		local phase = get(thing, "phase")
		if phase == nil then
			return false
		end
		local depth = get(thing, "depth") or 0
		if phase == phases.rise then
			depth = math.max(0, depth - life.depth_step)
			set(thing, "depth", depth)
			sdk.world.set_drawn_depth(thing, depth)
			if depth == 0 then
				set(thing, "phase", phases.walk)
				set(thing, "until", turn + life.walk_from + sdk.random.game(life.walk_more + 1))
			end
		elseif phase == phases.walk and turn >= (get(thing, "until") or 0) then
			local sent = sdk.world.send(thing, get(thing, "x") * k_Thousand, get(thing, "z") * k_Thousand)
			set(thing, "phase", sent and phases.going or phases.sink)
			set(thing, "until", turn + life.lost_after)
		elseif phase == phases.going and turn >= (get(thing, "until") or 0) then
			set(thing, "phase", phases.sink)
		elseif phase == phases.sink then
			depth = math.min(life.depth, depth + life.depth_step)
			set(thing, "depth", depth)
			sdk.world.set_drawn_depth(thing, depth)
			if depth == life.depth then
				local x, z = next_place(get(thing, "x"), get(thing, "z"))
				sdk.world.remove(thing)
				local again = sdk.world.make(life.thing, x * k_Thousand, z * k_Thousand)
				if again ~= nil then
					life.start(again, x, z)
					return again
				end
				return false
			end
		end
		return thing
	end
	herds.lives.by_thing = herds.lives.by_thing or {}
	herds.lives.by_thing[#herds.lives.by_thing + 1] = life
	return life
end

-- Each living thing's life stepped, in the order they started; those gone dropped, those made again kept in place
function herds.lives.run(turn, things)
	local lives = herds.lives.by_thing or {}
	if #lives == 0 then
		return
	end
	local kept = 1
	for i = 1, #things do
		local thing = things[i]
		-- the life a thing lives: the one whose kind made it (one life a mod for now: the first)
		local now = lives[1].step(thing, turn)
		if now then
			things[kept] = now
			kept = kept + 1
		end
	end
	for i = #things, kept, -1 do
		things[i] = nil
	end
end

return herds
