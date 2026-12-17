# Critters: insects drawn over the land (the `critters` mod)

**Status: design approved (user, 2026-12-15); the GIF reading (sdk-animations), the critter kinds (sdk-critters, its
first car) and the pass (its second) are in; the grasshoppers' jump, the bees at the flowers, the moths at the lights,
the flat flowers' switch and the ambiences follow.** The original has no insects: this is a blue mod, presentation only.

## Summary

- **Kinds by their files' names**, by the one rule of `serapeum_library.names`: an animated GIF in the mod's `assets/`
  folder named `<Biome><Ground>_<Kind>_<name>.gif`, where it lives first, both words left out at will
  (`MeadowGrass_Bees_1.gif`, `Bees_moving.gif`), its kind part's words a critter's (`Grasshopper_jumping.gif`,
  `FireflyBlue_moving.gif`), and an ambience, an `.mp3` whose words are a place's (`Crickets_ambience.mp3`,
  `Frogs_ambience.mp3`, `Meadow_flies_and_bees.mp3`, `Ambience_1.mp3`). A critter's word elsewhere in the name is not
  read (`Moving_Bees.gif` is left out, with a line saying why: "it names no critter (butterfly, bee, ...)" or "it
  names no place (...)", made by the library from the spec's kinds and places, each kind's first word; a spec may give
  its own `no_kind` and `no_place`).
  - The words are the mod's own, in its spec: bee, fly, moth, ant,
    grasshopper, firefly, butterfly and crab, singular or plural, in any case, with a number after them (`moths2`). A
    firefly's colour word: blue, green or red.
  - Place words: crickets, frogs, meadow (also bees), ambience.
- **The critters mod is data**: its `data.lua` is `require("serapeum_library.kinds").critters(require("spec"))` and its
  `settings.lua` `return require("serapeum_library.kinds").critter_page(require("spec"))`. `serapeum_library.kinds` lists the mod's `.gif`
  and `.mp3` files (`sdk.assets.files`, in their paths' order), reads their names by the spec's words
  (`serapeum_library.names`), prints each file it refuses with why, and defines a kind for each critter file and an ambience
  for each sound. **`sdk.define.critter(name, { ... })`** defines a kind:
  - `animation`: the GIF, `assets/<name>` (without the extension);
  - `kind`: bees, flies, moths, ants, grasshopper, firefly, butterflies or crabs;
  - `colour`: a firefly's, blue, green or red;
  - `density`: how many in a hundred cells, 0 to 1000 (10 by default);
  - `size`: { least, most } in thousandths of a metre, 10 to 10000;
  - `loop`: the size of its loops in thousandths of the fireflies' (1000 by default);
  - `when`: day, night or always (by default the moths and fireflies at night, the rest by day);
  - `group`: its settings' group.
  The game reads them through `ModLoader_EachCritter`.
- **The GIFs** are read into one atlas each ([game data](game-data.md#animated-pictures)).
- **The movement**: flies, bees and moths fly the fireflies' two loops (`fire_flies::DriftOffset`, the same function
  the game's fireflies draw by), their speeds and phases from a hash of their place, never from the game's random
  stream.
- Each kind's places, and the ambiences', are written here as their pieces land.

## The pass

- `Renderer::DrawModCritters`, after the plants in the main view, one instanced draw a kind of quads of one frame of
  its atlas (`vs_critter.sc`, drawn by the plants' `fs_plant.sc`: cut out at half alpha, in the land's light at its
  place, hazed as an object). Nothing is made without a mod's critter kind.
- Where (`graphics::mod_critters_pass::SpotsOf`): the cells within the Serapeum Library's draw distance (`distance`) of the camera, times the
  section's `<section>_distance` share (`ReachOf`), each cell's count its kind's density in a hundred cells, one more by its hash, on a ground
  it lives on (`LivesOn`: the meadows' and forests' grounds; the ants on dry ground), its place, size, turn, phase,
  loops' speeds (0.6 to 1.4) and phases (0 to 2 pi) by the hash. A firefly's insect is at each firefly the game drew this
  frame (`ecs::FireFlySprites`), shown within its reach and whole within half of it; the game's glow is untouched.
- Footprints (user, 2026-12-16): no critter on the ground (the ants, at a tree's foot too, the grasshoppers and the
  crabs) is placed on a footprint (a building's, a field's, a print's, the plants' own: `Renderer::OnFootprint`, the
  triangles near each 10 m cell kept and read again only where the land marks a block changed), nor on a bank but the
  crabs. The flying ones need none: the butterflies' and bees' flowers are plants, which keep off them, and the moths
  follow the lights.
- Kept by their cell (user, 2026-12-16: nothing made again whole as the camera moves): the spots on the ground, the
  ants' at the trees too, are made as their cell first comes within reach (`mod_critters_pass::SpotCache`: the land,
  its grounds and its footprints read then), and each frame only takes those within reach, thinned by the frame
  rate's share, and animates them. Another land or kinds makes them again; a footprint changed only the cells it
  meets.
- How: the flies, bees and moths face the camera at their hover height (1.5, 0.8 and 2 m) and fly the fireflies' loops
  times their kind's `loop`; the butterflies and the fireflies' insects fly flat on a body and two hinged wings; a
  grasshopper and a crab stand upright, turning only about the vertical; the ants lie on the land's slope.
- The butterflies (user, 2026-12-16): at 3 in a hundred 3D flowers (a tenth of the first number), at most 2 in a
  plant cell (10 m) and the 150 nearest the camera (`KeepNearestButterflies`). Each wanders from its own flower
  through 2 or 3 other 3D flowers within 15 m, picked by a hash of the flowers' places (`PickStops`), on a simple
  routine (`StepButterfly`, its flight kept by its spot from frame to frame): it rests 2 to 6 s on a flower, its wings
  slow, turning a little; flies to the next (a stop, now and then home) at 2 m/s, its heading turning at most 105
  degrees a second, weaving and bobbing gently, rising mid-flight and slowing over its last metre onto the flower; and
  flees the hand at 4 m/s for 2.5 s, then flies home. Drawn at its place and heading, the picture's top forward. Its own section of the Mods tab,
  as the crabs' ("Butterflies", "Crabs (beach)": shown, population, size, draw distance).
- When: the day's kinds at the sky's day share (1 by day, fading out over the dusk), the night's at its night share.
- Its clock: the frames' game milliseconds (0 paused), counted by the pass; the frame shown is the animation's at that
  time plus its spot's phase.

## The grasshoppers' jump

- A grasshopper rests on its first frame until the hand's point on the land, a villager, an animal or the creature
  comes within 3 m of it (their places read only, those within 43 m of the camera), at least 2 s after it last landed.
  Then it jumps away from what came, its GIF played once at twice its own speed (user, 2026-12-15: about 1.7 s for the
  user's), mirrored when the jump goes to the camera's left, and rests again 0.82 of its quad's width further on, where
  the GIF's last frame leaves it (`graphics::mod_critters_pass::Hop`).
- The pass keeps each grasshopper near the camera by its kind and spot; one out of reach is forgotten and rests at
  its own spot again when it comes back into view. Drawing only.

## The bees at the flowers, the moths at the lights

- The bees gather at the 3D flowers: the feet of the plants' mesh kinds named for a flower (their id has `flower`)
  that the plants' pass drew this frame, each within its reach having a swarm by its place's hash at the kind's density in a
  hundredth (100: every flower), 0.8 m over the flower. With no 3D flower drawn, they are over the meadows' cells as
  the flies are.
- The moths, at night, also gather at each street lantern within its reach, at its flame (taken 3.5 m over the lantern's
  foot, a choice of the mod's, not a reading of the lantern's model), flying loops 0.4 of their kind's.

## The ambiences

- `sdk.define.ambience(name, { sound, place, volume })`: an MP3 (`assets/<name>`, without the extension), its place
  (crickets, frogs, meadow or ambience) and its volume in percent (50 by default). The game reads them through
  `ModLoader_EachAmbience` and each file's bytes through `ModLoader_ReadSound`, and decodes them with its own MPEG
  decoder (`audio::codec::DecodeMpegStream`).
- Each plays on its own looping source of the audio device (`audio::ModAmbiencePlayer`), heard at the listener as the
  game's atmos loops are, beside the game's 16 sample channels and 6 music channels and never one of theirs; nothing
  of the game's sound state is written, and only the atmos zones' volumes (`audio::sound_map::GetVolumes`) and the
  effects' main volume are read.
- How loud (`mod_ambience::TargetOf`), each game turn, its gain moving a fortieth towards it (4 s across):
  - crickets: the night's zone, or the countryside's at night;
  - frogs: still fresh water's or the swamp's, six tenths of it by day and all of it from dusk;
  - meadow (the flies and bees): the countryside's by day;
  - ambience: in the forests away from the coast (user, 2026-12-15): the jungle's zone, less the sea's and the
    coast's. The countryside's zone is left out: the lands lay it over their towns and open fields as well (Land 1:
    12647 cells of countryside, 1549 of jungle, its forests; Land 2 has no jungle, so no general ambience there). The
    ambiences of a place take turns, a whole loop each
    (`mod_ambience::TurnOf`), cross-fading over 4 s.
- The critters mod defines one for each MP3 in `assets/` by its name's place word, at the volumes of its spec: 50
  (crickets, frogs), 45 (the meadow) and 35 (the general ambiences, under the rest).

## The critters mod, made new (2026-12-17)

`examples/mods/critters` is the critters mod made new on the Serapeum Library, with the old mod's numbers.
- **Its kinds** (`scripts/spec.lua`) each live by the land's words:
  - butterflies: Meadow and Forest grass;
  - bees: Meadow grass;
  - flies: Meadow, Forest, Savanna;
  - moths: every biome but Snow;
  - ants: Meadow, Desert, Savanna;
  - grasshoppers: Meadow and Savanna grass;
  - crabs: the Beach's sand and rock;
  - the fireflies' insects: inside the game's own fireflies.
- **How they move:** each kind moves by its `serapeum_library.movement` preset.
- **Its files:** each GIF is `<Biome><Ground>_<Kind>_<name>.gif`, its words optional and in place of its kind's.
- **Its settings:** its groups' pages are as before.

## Movement

**The keys (2026-12-17):** `sdk.define.critter(name, { ..., words = { biomes = {...}, grounds = {...} },
movement = { routine = "own" | "swim" | "hover" | "walk", speed = { least, most }, loop, rest = { least, most }, reach,
flee, sideways } })`.
- The words are the SDK's own lists.
- Every movement number is optional, its kind's own when left out.
- A wrong word, routine, key or number is refused, saying which.
- They reach the game apart from the critter's other keys, through `ModLoader_EachCritterMovement` (a
  `ModSdkCritterMovement`, read by `src/ModLoader/CritterMovement.cpp`), and are set on the kind by
  `mod_critters::ApplyMovement`.

**In the pass:**
- A kind with words lives on the cells whose material drawn most has them (`mod_critters_pass::LivesOnCell`,
  `mod_plants::WordsMatch`, `WordsDrawnMost`). These are the same words the plants grow by, taken again only when
  they are resolved again (`ModPassesState::TakeLandWords`).
- With no 3D flowers drawn (the plants off, or none near), the butterflies live on their ground and fly between each
  other's places, which serve as their flowers.
- A butterfly kind's movement sets its routine's speed and rest (`ButterflyNumbersOf`); a kind's movement loop sets
  its loops.
- **Swim** (the flies): each swarm's middle weaves about its place as a fish about its shoal's point. The point
  wanders within its reach by the shoals' rule (`RetargetPoint`), it swims the fish's own step (`StepFish`), and what
  comes near scares it as a splash scares a fish (`ScareFish`, `DartPoint`). It bobs 0.3 m and is kept by its spot
  (`mod_critters_pass::Mover`, `StepSwimmer`).
- **Hover** (the bees, the moths): the fireflies' own loops through `movement::HoverOffset`.
- **Walk** (the crabs, sideways): a pause, then a short walk where its ground lets it go (its words, by the sea,
  off the footprints), running off from what comes near at 3 m/s for 2 m. A crab buries itself where its run ends,
  for 8 s, then comes up within 6 m, by its stream (`StepWalker`, `movement::StepWalk`). It replaces the crabs' own
  to-and-fro (Scuttle, removed).
- **Walk** (the ants): their columns creep 0.05 to 0.15 m/s for up to a metre, then lie still 2 to 5 s, on their own
  ground's cells only. The ants at the trees' feet are gone: the user's places for them are meadow, desert and savanna
  (2026-12-17).
- **Walk with a jump** (the grasshoppers): all but still on their first frame, shifting a hand's breadth now and then.
  What comes within 3 m makes one jump along the camera's right or left away from it: its GIF at twice its speed,
  landing 0.82 of its quad's width further on, mirrored to the camera's left, and at most once each 2 s
  (`k_Jump*`, `JumpSeconds`). It replaces the grasshoppers' own step (Hop, removed).
- **What comes near, and its cost:** the hands, and the villagers, animals and creatures the map files in the cells
  within the draw distance of the camera (a cell more each way), each once in the order of its entity; never a walk
  of the whole land. They are filed once a frame in 4 m squares (`mod_critters_pass::NearGrid`), and each critter
  tests only the squares within its reach, the first thing in the filed order winning as a walk of the list would.
  The street lanterns' flames are gathered again only for another land or another number of lanterns. Each critter's
  state (a butterfly's flight, a mover, a firefly's heading) is kept in place by its spot and stamped with the frame;
  those not drawn in a frame are let go at its end (`KeptStates`). A frame costs O(cells within reach + things near +
  critters drawn), whatever the land's size.

**The Lua side (`serapeum_library.movement`):**
- `movement.swim{ speed, reach, flee }`, `movement.hover{ loop, speed, rest, reach, flee }` and
  `movement.walk{ speed, reach, rest, flee, sideways }` check their numbers and give the `movement` table.
- `movement.presets` are the old critters' numbers: butterfly, moth, swarm, bee, crab, ant, grasshopper.
- `serapeum_library.kinds.critters` hands each kind's `words` and `movement` over. A file named
  `<Biome><Ground>_<Kind>_<name>.gif` gives its own words in place of its kind's.


The routines a critter kind moves by (`src/Mods/Nature/Movement.h`, namespace `mod_critters::movement`; 2026-12-17).
Each is built over the base game's own pure steps with the critter's own numbers, and none is wired to the pass yet.
The Lua builders and the pass come with the rebuilt critters mod.
- **Stream:** a critter's n-th number is SplitMix64 of its key (its mod's id, its land's file name, its cell, its
  kind and its number in the cell) and n. It is the same on every machine, whatever order the cells came into view
  in. It never draws the game's synced, local or C runtime streams (tests `CritterStream.*` and
  `CritterMovement.TheGamesRandomStreamsAreNeverDrawn`).
- **Swim:** a fish's own step (`ecs::StepFish`), exactly, towards a point. A swimmer is made with its heading, speed and
  turn drawn as the shoals' are, from its routine's ranges, and may bob up and down while it flies (test
  `CritterMovement.ASwimmersStepIsTheFishsOwnBitForBit`).
- **Hover:** a firefly's own loops (`fire_flies::DriftOffset`) times the kind's loop, with speeds and phases drawn as a
  firefly's are, and its eased flights between points (`FlightSeconds`, `Ease`) (test
  `CritterMovement.AHoverersLoopsAreTheFirefliesOwnBitForBit`).
- **Walk:** a short way on the ground at a drawn way, length and speed, then a drawn pause. A walk ends where the
  caller's rule says it may not go (a building, a print, off its ground), and a sideways walker faces across its way.
  No base critter walks; this is the mod's own.

## Pending

- An ambiences' volume setting on the critters' page.
