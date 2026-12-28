# Ambiences: the mods' looped sounds

**Status: in.** A mod's looped sounds, heard where their place says, presentation only. The original has none. The
critters (insects drawn over the land) that were on this page were taken out on 2026-12-23 (the cleanup plan, car B);
the ambiences, their engine part, stay. With no mod the game is the same.

## The ambiences

- `sdk.define.ambience(name, { sound, place, volume })`: an MP3 (`assets/<name>`, without the extension), its place
  (crickets, frogs, meadow or ambience) and its volume in percent (50 by default). The game reads them through
  `ModLoader_EachAmbience` and each file's bytes through `ModLoader_ReadSound`, and decodes them with its own MPEG
  decoder (`audio::codec::DecodeMpegStream`), once each (2026-12-19): the game's start decodes them behind its loading
  screen, and the decoded sounds are kept, so an audio device opened again (a game's reset) or the looks made again
  only make their buffers again, with no read or decode in a turn. The log says how many were made, how many sounds
  decoded and in how long (`<n> ambiences (<d> sounds decoded) in <ms> ms`), and a mods' step slower than 50 ms names
  its parts (`a slow turn ...`: the land's maps, the ambiences, the events and the turn hooks).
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
- The ambience engine is an SDK capability, available to any mod (`sdk.define.ambience`). No mod in the tree defines one now: the critters mod that did (one for each MP3 in its `assets/`, by its name's place
  word: 50 for crickets and frogs, 45 for the meadow, 35 for the general ambiences) was taken out with the critters.

