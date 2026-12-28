/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <array>

#include "ModLoader.h"

// The mods' scripts: the seam between the game and the Lua that runs inside the mod loader library. The game hands the
// library a table of host functions, the only way a mod's script reaches the game, and the library hands back an
// opaque handle to the running scripts. Everything that crosses is plain C: numbers, UTF-8 strings that live only for
// the call, and status codes. This header is part of the SDK's version, as every header of src/ModSdk is.

/// The SDK's API level: the agreement between the library and the mods' Lua code. A mod's manifest names the level its
/// scripts are written for, and they run only at this one. It moves when a Lua function changes its meaning or goes
constexpr int k_ModSdkApiLevel = 1;

/// What the land is at a point, as serapeum_library.land reads it (docs/wiki/sdk/libraries.md#serapeum_libraryland): its biome
/// (an index of k_ModSdkBiomes), its terrain material (of k_ModSdkGrounds) and cell flags as groundAt gives them; its slope in
/// thousandths of a degree, altitude in thousandths of the land's units, the metres to the nearest fresh water in
/// thousandths (k_ModSdkFarFromWater for none near); what its drawn colour is like, each 0 to 1000 (green, brown or
/// dry, light, like sand, dark) and whether it is near white; and how much of it is a figure painted in a material, 0
/// to 1000. Whole numbers, so every machine reads the same
struct ModSdkReading
{
	uint32_t biome;
	uint32_t material;
	uint32_t flags;
	int64_t slope;
	int64_t altitude;
	int64_t freshWater;
	int64_t green;
	int64_t brown;
	int64_t light;
	int64_t sand;
	int64_t dark;
	int nearWhite;
	int64_t figure;
	/// the words of the material drawn most there (sdk.define.ground_words): an index of k_ModSdkBiomeWords and of
	/// k_ModSdkGroundWords plus 1, 0 for none (the words themselves: Savanna is not Desert)
	uint32_t biomeWord;
	uint32_t groundWord;
	/// what the reading's search for the waterline did, for its charge (mod_nature_land::WaterlineSearch): the shore's
	/// squares looked up, and the shore's pieces and the river beds' triangles measured
	uint32_t waterSquares;
	uint32_t waterPieces;
};
/// The habitat map at a point (docs/wiki/sdk/habitat.md), as its texel holds it, in whole numbers so every machine reads
/// the same: the metres to the nearest building's footprint or field, to fresh water, to the sea, to the nearest path's
/// edge and to the nearest sparse print (thousandths of a metre, a quarter metre a step; the channel's most where none is
/// near), the sand's share, the fertility, the path's strength and the painted vegetation's share (0 to 1000), and the
/// slope (thousandths of a degree, half a degree a step)
struct ModSdkHabitat
{
	int64_t built;
	int64_t sand;
	int64_t fertility;
	int64_t slope;
	int64_t freshWater;
	int64_t sea;
	int64_t path;
	int64_t pathStrength;
	int64_t vegetation;
	int64_t sparse;
};

/// A reading's fresh water when it finds none within its reach, or when none was asked for
constexpr int64_t k_ModSdkFarFromWater = 100000000;
/// The most a reading searches for fresh water, in thousandths of a metre (100 metres)
constexpr int64_t k_ModSdkFreshWaterReach = 100000;

/// The game's side of the seam: the functions the mods' scripts reach the game through, each given the context the
/// game put here
struct ModSdkHost
{
	void* context;
	/// A mod's line for the game's log
	void (*log)(void* context, const char* modId, const char* line);
	/// A number from 0 to n - 1 on the game's synchronised random stream, the one the game logic draws from; 0 for 0
	uint32_t (*gameRandom)(void* context, uint32_t n);
	/// A number from 0 to n - 1 on the game's local stream, for what is only shown; 0 for 0. n is below 2^31
	uint32_t (*localRandom)(void* context, uint32_t n);
	/// A mod asks for one of the original's meshes, named by its base id, to be drawn as one of the mod's own
	/// (`<modid>:assets/<name>`), its collision the original's (`ownCollision` 0) or its model's physics part (1). 0
	/// when kept, 1 when the original has no mesh of that name
	int (*replaceMesh)(void* context, const char* modId, const char* baseMesh, const char* modMesh, int ownCollision);
	/// Each town of the land, by its handle, in the game's own order
	void (*towns)(void* context, void (*each)(uint32_t thing, void* eachContext), void* eachContext);
	/// A field of a mod component on a thing (the component by its index among every mod's, ModLoader_EachComponent):
	/// 1 with the value put in `value`, 0 when the thing has no such component or is gone
	int (*getField)(void* context, uint32_t thing, uint32_t component, uint32_t field, int64_t* value);
	/// Sets a field of a mod component of `fields` fields on a thing, giving the thing the component (every other field
	/// 0) when it has none: 0 when kept, 1 when the thing is gone
	int (*setField)(void* context, uint32_t thing, uint32_t component, uint32_t fields, uint32_t field, int64_t value);
	/// Takes a mod component off a thing: 0 when done (or it had none), 1 when the thing is gone
	int (*removeComponent)(void* context, uint32_t thing, uint32_t component);
	/// Makes a thing of a variant a mod's data stage made (`<modid>:<name>`) on the land at x, z (in thousandths of
	/// the game's unit), its handle put in `thing`: k_ModSdkMade, or why not (k_ModSdkNoVariant...)
	int (*makeVariant)(void* context, const char* variant, int64_t x, int64_t z, uint32_t* thing);
	/// A thing's choice of one of its modular model's slots (`choice` null or empty: none of its children shown), or of
	/// an object's material: k_ModSdkChosen, or why not (k_ModSdkThingGone...)
	int (*setSlot)(void* context, uint32_t thing, const char* slot, const char* choice);
	int (*setMaterial)(void* context, uint32_t thing, const char* object, const char* material);
	/// A flock of `count` things of an animal variant (1 to k_ModSdkMostInAFlock) made on the land about x, z (in
	/// thousandths), the first alone with a flock of its own and the others in it: their handles put in `things`, how
	/// many in `made`; k_ModSdkMade, or why not as makeVariant answers
	int (*makeFlock)(void* context, const char* variant, int64_t x, int64_t z, uint32_t count, uint32_t* things,
	                 uint32_t* made);
	/// An animal joins the flock another animal is in (leaving its own): 0 when kept, 1 when either is gone or is no
	/// animal, 2 when the other is in no flock
	int (*joinFlock)(void* context, uint32_t thing, uint32_t other);
	/// The land's number as its script set it (Land 1 is 1); 0 for none
	int32_t (*landNumber)(void* context);
	/// The land's side, in thousandths of a metre (its cells times their 10 m), from the land itself; 0 for none
	int64_t (*landSide)(void* context);
	/// A thing's kind, as the data stage names it (an animal's `base:<name>` or its variant's `<modid>:<name>`), put in
	/// `name` (at most `size` bytes with its end); its length, 0 for a thing that is gone or of no kind given yet
	uint32_t (*kindOf)(void* context, uint32_t thing, char* name, uint32_t size);
	/// The flock a living is in, its handle put in `flock`: 1, or 0 for none or a thing gone
	int (*flockOf)(void* context, uint32_t thing, uint32_t* flock);
	/// Where a thing is on the land, x and z in thousandths: 1, or 0 for a thing gone
	int (*placeOf)(void* context, uint32_t thing, int64_t* x, int64_t* z);
	/// The ground at x, z (in thousandths): its terrain material, as the game itself reads it (an index of
	/// k_ModSdkGrounds), and its cell's flags (k_ModSdkGroundWater, k_ModSdkGroundCoast, and its ambient type, an index of
	/// k_ModSdkAmbients, in the bits k_ModSdkAmbientShift up); 0 off the land, 1 on it
	int (*groundAt)(void* context, int64_t x, int64_t z, uint32_t* material, uint32_t* flags);
	/// A town's stores: the food and the wood its storage pit holds, put in `food` and `wood`. 1, or 0 for a thing gone,
	/// one that is no town, or a town with no storage pit
	int (*storesOf)(void* context, uint32_t town, uint32_t* food, uint32_t* wood);
	/// Food or wood (k_ModSdkFood, k_ModSdkWood) put into a town's storage pit (`amount` above 0) or taken from it (below
	/// 0), as much as it takes or holds, through the game's own store; what changed, signed, put in `changed`. 1, or 0
	/// as storesOf answers
	int (*changeStores)(void* context, uint32_t town, int resource, int64_t amount, int64_t* changed);
	/// Food or wood moved from a town's storage pit to another's in one step: at most `amount`, as much as the first
	/// holds and the second takes (what it does not take stays in the first); what moved put in `moved`. 1, or 0 when
	/// either is not a town with a storage pit, or they are the same
	int (*moveStores)(void* context, uint32_t from, uint32_t to, int resource, uint32_t amount, uint32_t* moved);
	/// A mod sends a villager or an animal to x, z (thousandths) by the game's own walk, the script's move: k_ModSdkSent,
	/// or why not (k_ModSdkThingGone, k_ModSdkNotLiving, k_ModSdkCannotWalk). Its arrival, the turn the game marks it,
	/// is the mod's k_ModSdkEventArrived; its going while sent, k_ModSdkEventLost
	int (*sendThing)(void* context, const char* modId, uint32_t thing, int64_t x, int64_t z);
	/// The mod lets a thing it sent go back to its own life: k_ModSdkSent when done, k_ModSdkThingGone, or
	/// k_ModSdkNotSent for one it did not send or that flies
	int (*releaseThing)(void* context, const char* modId, uint32_t thing);
	/// A villager's job, its disciple's kind (an index of k_ModSdkJobs), put in `job`: 1, or 0 for a thing gone or not a
	/// villager
	int (*jobOf)(void* context, uint32_t thing, uint32_t* job);
	/// A villager given a job as the land scripts' SET_DISCIPLE gives one (an index of k_ModSdkJobs below
	/// k_ModSdkJobsGiven, 0 an ordinary villager again): k_ModSdkSent, or k_ModSdkThingGone, k_ModSdkNotLiving for one
	/// that is no villager
	int (*setJob)(void* context, uint32_t thing, uint32_t job);
	/// A mod asks for a share (1 to 99, in percent) of the buildings drawn with one of the original's meshes, named by
	/// its base id, to be drawn as one of the mod's (`<modid>:assets/<name>`), each building by a hash of its place;
	/// drawing only. 0 when kept, 1 when the original has no mesh of that name
	int (*lookMesh)(void* context, const char* modId, const char* baseMesh, const char* modMesh, int share);
	/// A thing given an owner, another thing (`owner` k_ModSdkNoThing for none: the owner taken off): k_ModSdkSent, or
	/// k_ModSdkThingGone for either gone. Kept through a save and a load; the game's logic never reads it
	int (*setOwner)(void* context, const char* modId, uint32_t thing, uint32_t owner);
	/// A thing's owner put in `owner`: 1, or 0 for none, a thing gone or an owner gone
	int (*ownerOf)(void* context, uint32_t thing, uint32_t* owner);
	/// Each thing whose owner is `owner`, by its handle in increasing order
	void (*eachOwned)(void* context, uint32_t owner, void (*each)(uint32_t thing, void* eachContext), void* eachContext);
	/// Each member of a flock, from its head, by its handle: 1, or 0 for a thing that is no flock
	int (*flockMembers)(void* context, uint32_t flock, void (*each)(uint32_t thing, void* eachContext), void* eachContext);
	/// A building variant's plan laid at x, z (thousandths) turned by `angle` (thousandths of a radian), of the town
	/// nearest it, and its scaffold made, through the game's own placement: the building being built put in `thing`;
	/// k_ModSdkMade, or why not as makeVariant answers (k_ModSdkNotMade where the placement refuses it)
	int (*buildVariant)(void* context, const char* variant, int64_t x, int64_t z, int64_t angle, uint32_t* thing);
	/// A building's state (sdk.world.building_of) put in `building`: 1, or 0 for a thing gone or no building
	int (*buildingOf)(void* context, uint32_t thing, struct ModSdkBuilding* building);
	/// Each villager whose home is the building, by its handle in increasing order: 1, or 0 for a thing gone or no
	/// building
	int (*residentsOf)(void* context, uint32_t building, void (*each)(uint32_t thing, void* eachContext), void* eachContext);
	/// Each villager working at the building, by its handle in increasing order: its job's work on it (its target is
	/// the building) or building it (its building site's): 1, or 0 for a thing gone or no building
	int (*workersOf)(void* context, uint32_t building, void (*each)(uint32_t thing, void* eachContext), void* eachContext);
	/// A villager's home put in `home`: 1, or 0 for a thing gone, no villager or a villager with none
	int (*homeOf)(void* context, uint32_t villager, uint32_t* home);
	/// A mod's lines of information (sdk.ui.info, sdk.ui.thing_info): of a thing (shown while the hand points at it), or
	/// with `thing` k_ModSdkNoThing the mod's own panel (on its page of the Mods tab); `lines` one a line, null or
	/// empty to take them off. Drawing only: never saved, hashed or read by the game's logic
	void (*setInfo)(void* context, const char* modId, uint32_t thing, const char* lines);
	/// A mobile object or mobile static of the game's tables by its name (`base:<name>`, its info.dat name, spaces as _;
	/// the mobile objects' table first) made on the land at x, z
	/// (thousandths) turned by `angle` (thousandths of a radian), as a land script makes one, its handle put in `thing`:
	/// k_ModSdkMade, k_ModSdkNoVariant for no such row, or k_ModSdkNotMade
	int (*makeObject)(void* context, const char* name, int64_t x, int64_t z, int64_t angle, uint32_t* thing);
	/// A mobile static or mobile object attached to a living (a villager, an animal or a creature) at an offset in the
	/// living's frame, across and ahead (thousandths): it follows it at each mods' step, turned with it, until it is
	/// detached or the living goes. k_ModSdkSent, k_ModSdkThingGone for either gone, or k_ModSdkNotAttachable
	int (*attach)(void* context, const char* modId, uint32_t thing, uint32_t living, int64_t across, int64_t ahead);
	/// A thing detached from its living, where it stands: k_ModSdkSent, or k_ModSdkNotSent for one attached to none
	int (*detach)(void* context, uint32_t thing);
	/// The game's language as the mods' text files name it (`en`, `es`...: docs/wiki/sdk/mods.md#translations-text), for
	/// sdk.text; a null function or result is English
	const char* (*language)(void* context);
	/// The land at x, z (in thousandths), into `reading`: 1, or 0 off the land or with no land. Its fresh water is
	/// searched for within `freshWaterReach` (thousandths of a metre, at most k_ModSdkFreshWaterReach) only when that is
	/// above 0, and is k_ModSdkFarFromWater otherwise or with none within it
	int (*readAt)(void* context, int64_t x, int64_t z, int64_t freshWaterReach, ModSdkReading* reading);
	/// One of the mod's own variants drawn `depth` thousandths of a metre lower than it stands (0 back up), drawing only:
	/// k_ModSdkSent, k_ModSdkThingGone, or k_ModSdkNotSent for a thing that is not the mod's variant
	int (*setDrawnDepth)(void* context, const char* modId, uint32_t thing, int64_t depth);
	/// One of the mod's own variants taken off the land, as a land script deletes a thing: k_ModSdkSent,
	/// k_ModSdkThingGone, or k_ModSdkNotSent for a thing that is not the mod's variant
	int (*removeThing)(void* context, const char* modId, uint32_t thing);
	/// The habitat map at x, z (in thousandths), into `habitat`, as the turn's start left it: 1, or 0 off the land, with
	/// no land or with the habitat mod off
	int (*habitatAt)(void* context, int64_t x, int64_t z, ModSdkHabitat* habitat);
};

/// The most lines of information a mod gives a thing or its panel, and the most bytes in a line
constexpr size_t k_ModSdkMostInfoLines = 12;
constexpr size_t k_ModSdkMostInfoLine = 96;

/// A building's state as sdk.world.building_of gives it: whether it is built, how far (thousandths), its town's key
/// (k_ModSdkNoThing for none), and the food and wood it holds
struct ModSdkBuilding
{
	int built;
	int64_t percent;
	uint32_t town;
	int64_t food;
	int64_t wood;
};

/// A villager's jobs, its disciples' kinds by their numbers in the game: the first k_ModSdkJobsGiven may be given by a
/// mod; the others are the game's passing ones (a villager changing house, worshipping, out of a vortex)
constexpr std::array<const char*, 13> k_ModSdkJobs = {"none",           "farmer",     "forester",   "fisherman", "builder",
                                                      "breeder",        "protection", "missionary", "craftsman", "trader",
                                                      "changing_house", "worship",    "from_vortex"};
constexpr uint32_t k_ModSdkJobsGiven = 10;

/// No thing, where a handle may be none
constexpr uint32_t k_ModSdkNoThing = 0xFFFFFFFF;

/// What sendThing and releaseThing answer
constexpr int k_ModSdkSent = 0;
constexpr int k_ModSdkNotLiving = 2;
constexpr int k_ModSdkCannotWalk = 3;
constexpr int k_ModSdkNotSent = 4;
/// What attach answers for a thing that cannot be attached (no mobile static or object) or to what is no living
constexpr int k_ModSdkNotAttachable = 5;

/// The game's resources a town stores, as storesOf, changeStores and moveStores name them
constexpr int k_ModSdkFood = 0;
constexpr int k_ModSdkWood = 1;

/// The game's terrain materials (info.dat's, MATERIAL_TYPE_ less its prefix, lower case), by their numbers
constexpr std::array<const char*, 43> k_ModSdkGrounds = {
    "none",
    "deep_water",
    "shallow_water",
    "river_mud",
    "wet_earth",
    "earth",
    "hard_earth",
    "sand",
    "wet_sand",
    "gravel",
    "wet_gravel",
    "small_rocks",
    "small_rocks_in_shallow_water",
    "small_loose_rocks_on_solid_rock",
    "large_rocks",
    "solid_rock",
    "wet_solid_rock",
    "unstable_solid_rock",
    "grass",
    "wet_grass",
    "dry_grass",
    "rushes",
    "ferns",
    "corn",
    "scrub",
    "heather",
    "forest_undergrowth",
    "snow",
    "pack_ice",
    "solid_ice",
    "snowy_mountain_tops",
    "pavement",
    "wet_pavement",
    "crystal",
    "metal",
    "hollow_metal",
    "flesh",
    "groaning_flesh",
    "timber",
    "scales",
    "cloud",
    "hair",
    "jungle_floor",
};
/// The biomes the mods' reads of the land name, in the game's order (mod_biomes::k_BiomeNames the same)
constexpr std::array<const char*, 9> k_ModSdkBiomes = {
    "water", "snow", "mountain", "beach", "desert", "forest", "meadow", "generic", "volcanic",
};
/// The words a name gives a place (serapeum_library.names: <Biome><Ground>_...), each with what the mods' reads
/// of the land take it for: a biome of k_ModSdkBiomes, a ground of k_ModSdkGrounds
struct ModSdkWord
{
	const char* word;
	const char* means;
};
constexpr std::array<ModSdkWord, 9> k_ModSdkBiomeWords = {{
    {"meadow", "meadow"},
    {"forest", "forest"},
    {"jungle", "forest"},
    {"savanna", "desert"},
    {"desert", "desert"},
    {"beach", "beach"},
    {"mountain", "mountain"},
    {"snow", "snow"},
    {"volcanic", "volcanic"},
}};
constexpr std::array<ModSdkWord, 8> k_ModSdkGroundWords = {{
    {"grass", "grass"},
    {"sand", "sand"},
    {"rock", "solid_rock"},
    {"mud", "river_mud"},
    {"snow", "snow"},
    {"ice", "solid_ice"},
    {"soil", "earth"},
    {"water", "shallow_water"},
}};
/// The game's lands, each by its file's stem, its readable name, which names its textures' folder and files in a
/// retexture mod (<Land>_<Kind>_<n>.png) and its settings (sdk.world.lands() gives them), and the folder of
/// Data/Landscape its file is in, as the game's scripts load it (the multiplayer lands' Multi_Player; empty for the
/// others)
struct ModSdkLand
{
	const char* file;
	const char* name;
	const char* folder {""};
};
constexpr std::array<ModSdkLand, 21> k_ModSdkLands = {{
    {"Land1", "Land1"},
    {"Land2", "Land2"},
    {"Land3", "Land3"},
    {"Land4", "Land4"},
    {"Land5", "Land5"},
    {"LandT", "Tutorial"},
    {"0GOODXEVIL", "GoodAndEvil"},
    {"1Norsegodland", "NorseGod"},
    {"2Celticgodland", "CelticGod"},
    {"3Indiangodland", "IndianGod"},
    {"4Japanesegodland", "JapaneseGod"},
    {"5Egyptiangodland", "EgyptianGod"},
    {"6Greekgodland", "GreekGod"},
    {"7Tibetangodland", "TibetanGod"},
    {"8Aztecgodland", "AztecGod"},
    {"9Africangodland", "AfricanGod"},
    {"9DEMON", "Demon"},
    {"Ultimate", "Ultimate"},
    {"MPM_2P_1", "TwoPlayers", "Multi_Player"},
    {"MPM_3P_1", "ThreePlayers", "Multi_Player"},
    {"MPM_4P_1", "FourPlayers", "Multi_Player"},
}};
/// A cell's ambient types (its sound's), by their numbers
constexpr std::array<const char*, 10> k_ModSdkAmbients = {
    "none", "sea", "fresh_water", "coastal", "jungle", "arctic", "desert", "countryside", "swamp", "running_water",
};
constexpr uint32_t k_ModSdkGroundWater = 1;
constexpr uint32_t k_ModSdkGroundCoast = 2;
constexpr uint32_t k_ModSdkAmbientShift = 8;

/// The most things one flock is made with
constexpr uint32_t k_ModSdkMostInAFlock = 16;

/// What setSlot and setMaterial answer
constexpr int k_ModSdkChosen = 0;
constexpr int k_ModSdkThingGone = 1;
/// the thing is not drawn with a mod's model
constexpr int k_ModSdkNoModModel = 2;
/// its model has no such slot, or no such object
constexpr int k_ModSdkNoSuchPart = 3;
/// no such child of the slot, or a material the object does not take
constexpr int k_ModSdkNoSuchChoice = 4;

/// What makeVariant answers
constexpr int k_ModSdkMade = 0;
constexpr int k_ModSdkNoVariant = 1;
/// a variant of a table whose things the game doesn't make for a mod yet (made: animals and buildings; built: buildings)
constexpr int k_ModSdkNotMadeYet = 2;
constexpr int k_ModSdkNotMade = 3;

/// The kinds of value a mod's record keeps
constexpr int k_ModSdkInteger = 0;
constexpr int k_ModSdkBoolean = 1;
constexpr int k_ModSdkText = 2;

/// The kinds of a mod's setting
constexpr int k_ModSdkToggle = 0;
constexpr int k_ModSdkSlider = 1;
constexpr int k_ModSdkChoice = 2;
/// Any of its values at once, each a bit of the value (bit i its i-th value)
constexpr int k_ModSdkSet = 3;
/// The most values a set has
constexpr size_t k_ModSdkSetMostValues = 63;
/// A section's heading on the mod's settings page: a label and no value (always 0), never kept in its settings file
constexpr int k_ModSdkHeading = 5;

/// Receives each setting a mod declared: its mod, its name and label, its kind (k_ModSdkToggle...), its range and step
/// (a toggle 0 to 1, a choice 0 to the count of its choices less one, a set 0 to all its bits), its choices' names
/// (one a line, a choice's and a set's only), its default and its value (a toggle 0 or 1, a choice its index, a set its
/// bits), whether it changes play, and whether it is kept in the file only. A list's settings are one for each of its
/// items and fields, named `<list>.<item>.<field>` (no other setting's name has a dot)
using ModLoaderSettingFn = void (*)(const char* modId, const char* name, const char* label, int kind, int64_t least,
                                    int64_t most, int64_t step, const char* choices, int64_t defaultValue, int64_t value,
                                    int play, int hidden, void* context);

/// Receives each entry a mod's data stage made in the `data` table, in the order made: an edit of a field of one of
/// the original's rows (`row` its base id, `base` empty), or a field of a variant (`row` the variant's id, `base` the
/// base id it copies; a variant with no fields gives one entry with an empty field). A value is a whole number, a
/// boolean 0 or 1, or a text (`text`, null for a number)
using ModLoaderDataFn = void (*)(const char* modId, const char* table, const char* row, const char* base, const char* field,
                                 int64_t value, const char* text, void* context);

/// Receives each running mod: its id and version
using ModLoaderScriptModFn = void (*)(const char* modId, const char* version, void* context);
/// Receives each mod component declared: its index among every mod's, its id (`<modid>:<name>`) and its fields' names,
/// one space between each
using ModLoaderComponentFn = void (*)(uint32_t index, const char* id, const char* fields, void* context);
/// Receives each value of a mod's record: the mod, the key, the kind (k_ModSdkInteger...), the number (an integer, or 0
/// or 1) and the text (empty for a number)
using ModLoaderRecordFn = void (*)(const char* modId, const char* key, int kind, int64_t number, const char* text,
                                   void* context);

/// The running scripts of the switched-on mods, one Lua state each, in the mods' load order; only the library knows
/// what it holds
struct ModLoaderScripts;

constexpr const char* k_ModLoaderStartScriptsSymbol = "ModLoader_StartScripts";
constexpr const char* k_ModLoaderScriptModCountSymbol = "ModLoader_ScriptModCount";
constexpr const char* k_ModLoaderRunTurnSymbol = "ModLoader_RunTurn";
constexpr const char* k_ModLoaderStopScriptsSymbol = "ModLoader_StopScripts";
using ModLoaderStartScriptsFn = ModLoaderScripts* (*)(const char* modsFolder, const ModSdkHost* host);
using ModLoaderScriptModCountFn = int (*)(const ModLoaderScripts* scripts);
using ModLoaderRunTurnFn = int (*)(ModLoaderScripts* scripts, uint32_t turn);
using ModLoaderStopScriptsFn = void (*)(ModLoaderScripts* scripts);

/// The game's events a mod's control stage may answer (sdk.on.made, sdk.on.gone, sdk.on.day): a thing of a kind made, a
/// thing of a kind gone, a day begun. The kinds are the k_ModSdkEventKinds
constexpr int k_ModSdkEventMade = 0;
constexpr int k_ModSdkEventGone = 1;
constexpr int k_ModSdkEventDay = 2;
/// A thing the mod sent got there, the turn the game marked it (sdk.on.arrived), or went while sent (sdk.on.lost):
/// the event's kind is the sending mod's id, its value the turn
constexpr int k_ModSdkEventArrived = 3;
constexpr int k_ModSdkEventLost = 4;
/// A villager deciding what to do next (sdk.on.decide, D18): a mod's hook may choose for it
constexpr int k_ModSdkEventDecide = 5;
/// A building of a mod's variant built whole (sdk.on.built): its kind "abode", its why the variant's id
constexpr int k_ModSdkEventBuilt = 6;
/// A modifier point (sdk.on.modify): a mod's hook given a thing and the game's value, giving the value to use; its kind
/// the point's name, one of k_ModSdkModifyPoints
constexpr int k_ModSdkEventModify = 8;
/// A land's things begin (sdk.on.land): a new land, or a saved game loaded; told before any of its things' made events,
/// its why "land" or "load", so a mod lets go there what it kept of the land before (its things' handles above all)
constexpr int k_ModSdkEventLand = 9;
/// The modifier points: a villager's hunger (thousandths of the game's own rate, 1000 its own) and its meal (the food it
/// eats at a meal)
constexpr std::array<const char*, 2> k_ModSdkModifyPoints = {"hunger", "meal"};
constexpr const char* k_ModLoaderModifySymbol = "ModLoader_Modify";
using ModLoaderModifyFn = int (*)(ModLoaderScripts* scripts, const char* point, uint32_t thing, int64_t* value);
/// A mod's load step (sdk.ui.load_step): the mod's id, the step's number within the mod (from 0), its label and its
/// phase (k_ModSdkLoadPhases' index)
using ModLoaderLoadStepFn = void (*)(const char* modId, int step, const char* label, int phase, void* context);
constexpr const char* k_ModLoaderEachLoadStepSymbol = "ModLoader_EachLoadStep";
using ModLoaderEachLoadStepFn = int (*)(const ModLoaderScripts* scripts, ModLoaderLoadStepFn each, void* context);
constexpr const char* k_ModLoaderRunLoadStepSymbol = "ModLoader_RunLoadStep";
using ModLoaderRunLoadStepFn = int (*)(ModLoaderScripts* scripts, const char* modId, int step, uint32_t* done, uint32_t* total);
/// A mod's test (tests/*.lua): its mod, its name (<file>.<test>), whether it passed, and why not (empty when it did)
using ModLoaderTestFn = void (*)(const char* modId, const char* test, int passed, const char* why, void* context);
/// A load step's phases by name: at the program's start, at every land load, once the land's camera is placed
constexpr std::array<const char*, 3> k_ModSdkLoadPhases = {"start", "land", "camera"};
/// A villager ate, at the game's own eating step (sdk.on.ate): its kind "villager", its value the food eaten (as the
/// town counts it), its why where the meal was eaten ("home", "held", "worship")
constexpr int k_ModSdkEventAte = 7;

/// A mod's choice at a villager's decision: none (the game decides as it does), a job given (`job`, an index of
/// k_ModSdkJobs, the villager then doing its job's work), or a walk to x, z (thousandths), after which it decides again
constexpr int k_ModSdkChoiceNone = 0;
constexpr int k_ModSdkChoiceJob = 1;
constexpr int k_ModSdkChoiceGo = 2;
struct ModSdkChoice
{
	int kind;
	uint32_t job;
	int64_t x;
	int64_t z;
};
constexpr const char* k_ModLoaderDecideSymbol = "ModLoader_Decide";
using ModLoaderDecideFn = int (*)(ModLoaderScripts* scripts, const char* kind, uint32_t thing, ModSdkChoice* choice);
/// The kinds of things whose making and going a mod may answer
constexpr std::array<const char*, 5> k_ModSdkEventKinds = {"animal", "villager", "abode", "tree", "creature"};
constexpr const char* k_ModLoaderWantsEventSymbol = "ModLoader_WantsEvent";
constexpr const char* k_ModLoaderRunEventSymbol = "ModLoader_RunEvent";
using ModLoaderWantsEventFn = int (*)(const ModLoaderScripts* scripts, int event, const char* kind);
using ModLoaderRunEventFn = int (*)(ModLoaderScripts* scripts, int event, const char* kind, uint32_t thing, int64_t value,
                                    const char* why);
/// Why a thing was made or went: with its land (as the land was made or cleared), by a saved game's load, or in play
constexpr std::array<const char*, 3> k_ModSdkEventWhy = {"land", "load", "play"};
constexpr const char* k_ModLoaderEachScriptModSymbol = "ModLoader_EachScriptMod";
constexpr const char* k_ModLoaderEachComponentSymbol = "ModLoader_EachComponent";
constexpr const char* k_ModLoaderSaveRecordsSymbol = "ModLoader_SaveRecords";
constexpr const char* k_ModLoaderClearRecordsSymbol = "ModLoader_ClearRecords";
constexpr const char* k_ModLoaderLoadRecordSymbol = "ModLoader_LoadRecord";
using ModLoaderEachScriptModFn = int (*)(const ModLoaderScripts* scripts, ModLoaderScriptModFn each, void* context);
using ModLoaderEachComponentFn = int (*)(const ModLoaderScripts* scripts, ModLoaderComponentFn each, void* context);
using ModLoaderSaveRecordsFn = int (*)(ModLoaderScripts* scripts, ModLoaderRecordFn each, void* context);
using ModLoaderClearRecordsFn = void (*)(ModLoaderScripts* scripts);
using ModLoaderLoadRecordFn = int (*)(ModLoaderScripts* scripts, const char* modId, const char* key, int kind, int64_t number,
                                      const char* text);
/// Receives an ambience (sdk.define.ambience): its mod and name, its sound (an MP3 path), its place (crickets, frogs,
/// meadow, ambience) and its volume in percent
using ModLoaderAmbienceFn = void (*)(const char* modId, const char* name, const char* sound, const char* place, int64_t volume,
                                     void* context);
constexpr const char* k_ModLoaderEachAmbienceSymbol = "ModLoader_EachAmbience";
using ModLoaderEachAmbienceFn = int (*)(const ModLoaderScripts* scripts, ModLoaderAmbienceFn each, void* context);
/// Receives a role a mod's data stage took (sdk.define.retexture: "retexture"; sdk.define.display: "display"): its mod
/// and the role's name. The game reads a role's settings from the mod that took it, never by a mod's id
using ModLoaderRoleFn = void (*)(const char* modId, const char* role, void* context);
constexpr const char* k_ModLoaderEachRoleSymbol = "ModLoader_EachRole";
using ModLoaderEachRoleFn = int (*)(const ModLoaderScripts* scripts, ModLoaderRoleFn each, void* context);
/// Receives a land texture's words a mod's data stage gave (sdk.define.ground_words): its mod, the texture (its name
/// in its land's catalog, <Land>_<Kind>_<n> with no extension, or its key, the sha1 of its texels), and its biome word
/// and its ground word (k_ModSdkBiomeWords, k_ModSdkGroundWords), each empty when it names none, and its fertility in
/// percent (0 to 100, -1 when it gives none: the texture's colour's then). Only what the mods read of the land: the
/// game's own material types and rules stay as they are
using ModLoaderGroundWordsFn = void (*)(const char* modId, const char* texture, const char* biome, const char* ground,
                                        int fertility, void* context);
constexpr const char* k_ModLoaderEachGroundWordsSymbol = "ModLoader_EachGroundWords";
using ModLoaderEachGroundWordsFn = int (*)(const ModLoaderScripts* scripts, ModLoaderGroundWordsFn each, void* context);
constexpr const char* k_ModLoaderReadSoundSymbol = "ModLoader_ReadSound";
using ModLoaderReadSoundFn = int (*)(const char* modsFolder, const char* modFolder, const char* path, ModLoaderBytesFn each,
                                     void* context);
constexpr const char* k_ModLoaderImportImageSymbol = "ModLoader_ImportImage";
using ModLoaderImportImageFn = int (*)(const char* modsFolder, const char* modFolder, const char* path, ModLoaderPictureFn each,
                                       void* context);
constexpr const char* k_ModLoaderImageSizeSymbol = "ModLoader_ImageSize";
using ModLoaderImageSizeFn = int (*)(const char* modsFolder, const char* modFolder, const char* path, uint32_t* width,
                                     uint32_t* height);
constexpr const char* k_ModLoaderImportAnimationSymbol = "ModLoader_ImportAnimation";
using ModLoaderImportAnimationFn = int (*)(const char* modsFolder, const char* modFolder, const char* path,
                                           ModLoaderAnimationFn each, void* context);
constexpr const char* k_ModLoaderEachDataSymbol = "ModLoader_EachData";
using ModLoaderEachDataFn = int (*)(const ModLoaderScripts* scripts, ModLoaderDataFn each, void* context);
constexpr const char* k_ModLoaderEachSettingSymbol = "ModLoader_EachSetting";
constexpr const char* k_ModLoaderSetSettingSymbol = "ModLoader_SetSetting";
using ModLoaderEachSettingFn = int (*)(const ModLoaderScripts* scripts, ModLoaderSettingFn each, void* context);
using ModLoaderSetSettingFn = int (*)(ModLoaderScripts* scripts, const char* modId, const char* name, int64_t value);
/// Receives each running mod's stats, as the host measures them (never given to the mods' Lua): its scripts' time a
/// turn over the last 60 turns, average and most, in microseconds, and its Lua memory in KiB
using ModLoaderModStatsFn = void (*)(const char* modId, double averageMicros, double mostMicros, double memoryKiB,
                                     void* context);
constexpr const char* k_ModLoaderEachModStatsSymbol = "ModLoader_EachModStats";
using ModLoaderEachModStatsFn = int (*)(const ModLoaderScripts* scripts, ModLoaderModStatsFn each, void* context);
/// What a running mod holds, for the debug SDK probe (never given to the mods' Lua): its Lua memory in KiB after a full
/// collection (the live heap), the entries
/// of its Lua registry (the functions the SDK keeps for it among them), its turn hooks and, of them, those that run on
/// every nth turn, its handlers of the game's events (decisions and modifiers among them), its load steps and its
/// record's keys
struct ModLoaderModProbe
{
	double luaKiB;
	uint32_t registryEntries;
	uint32_t turnHooks;
	uint32_t nthTurnHooks;
	uint32_t eventHooks;
	uint32_t loadSteps;
	uint32_t recordKeys;
	/// the Lua instructions its calls of one game turn ran together (its handlers of the turn's events, the game's
	/// decisions and modifiers asking it, its turn hooks; counted in the count hook's strides of 1000): the last turn's
	/// and the most of any turn so far
	uint64_t lastTurnInstructions;
	uint64_t peakTurnInstructions;
};
using ModLoaderModProbeFn = void (*)(const char* modId, const ModLoaderModProbe* probe, void* context);
constexpr const char* k_ModLoaderEachModProbeSymbol = "ModLoader_EachModProbe";
using ModLoaderEachModProbeFn = int (*)(const ModLoaderScripts* scripts, ModLoaderModProbeFn each, void* context);
/// Why a running mod was stopped for the rest of the game (docs/wiki/sdk/sandbox-and-determinism.md): one
/// call of it ran past the instructions a call may run, its calls in one turn past the turn's, its Lua past its memory,
/// or the saved game it was loaded from says it was stopped (with the reason it was stopped for then)
constexpr int k_ModStopCallBudget = 1;
constexpr int k_ModStopTurnBudget = 2;
constexpr int k_ModStopMemory = 3;
/// Receives each stopped mod: its id, why (k_ModStop...), the game's turn it was stopped in, and whether it affects
/// only the look (`affects: look`: its stop turns its looks off, as it is in no player's lockstep)
using ModLoaderModStopFn = void (*)(const char* modId, int reason, uint32_t turn, int lookOnly, void* context);
constexpr const char* k_ModLoaderEachModStopSymbol = "ModLoader_EachModStop";
using ModLoaderEachModStopFn = int (*)(const ModLoaderScripts* scripts, ModLoaderModStopFn each, void* context);
constexpr const char* k_ModLoaderStopModSymbol = "ModLoader_StopMod";
using ModLoaderStopModFn = int (*)(ModLoaderScripts* scripts, const char* modId, int reason, uint32_t turn);
constexpr const char* k_ModLoaderClearStopsSymbol = "ModLoader_ClearStops";
using ModLoaderClearStopsFn = void (*)(ModLoaderScripts* scripts);
/// Receives each running mod part way through its turn's budget: its id and the instructions the turn has left it
using ModLoaderTurnLeftFn = void (*)(const char* modId, int64_t left, void* context);
constexpr const char* k_ModLoaderEachTurnLeftSymbol = "ModLoader_EachTurnLeft";
using ModLoaderEachTurnLeftFn = int (*)(const ModLoaderScripts* scripts, ModLoaderTurnLeftFn each, void* context);
constexpr const char* k_ModLoaderSetTurnLeftSymbol = "ModLoader_SetTurnLeft";
using ModLoaderSetTurnLeftFn = int (*)(ModLoaderScripts* scripts, const char* modId, int64_t left);
/// Receives each list setting that names a preview: its mod, the list's name and the preview's name
using ModLoaderListPreviewFn = void (*)(const char* modId, const char* list, const char* preview, void* context);
constexpr const char* k_ModLoaderEachListPreviewSymbol = "ModLoader_EachListPreview";
using ModLoaderEachListPreviewFn = int (*)(const ModLoaderScripts* scripts, ModLoaderListPreviewFn each, void* context);
/// Receives each value a preset gives: its mod, the preset (a choice setting), the index of its value that gives it,
/// the setting it sets and the value (as ModLoaderSettingFn's values)
using ModLoaderPresetValueFn = void (*)(const char* modId, const char* preset, int64_t choice, const char* setting,
                                        int64_t value, void* context);
constexpr const char* k_ModLoaderEachPresetValueSymbol = "ModLoader_EachPresetValue";
/// Receives each item of a list shown as an object panel: its mod, the list, the item, its group (empty for none), its
/// picture (a path of the mod's assets/, empty for none), the list's switch field (empty for none), the item's label
/// (empty for its text's or its name's) and the list's strip ("land_textures", empty for none)
using ModLoaderListObjectFn = void (*)(const char* modId, const char* list, const char* item, const char* group,
                                       const char* picture, const char* switchField, const char* label, const char* strip,
                                       void* context);
constexpr const char* k_ModLoaderEachListObjectSymbol = "ModLoader_EachListObject";
using ModLoaderEachListObjectFn = int (*)(const ModLoaderScripts* scripts, ModLoaderListObjectFn each, void* context);
using ModLoaderEachPresetValueFn = int (*)(const ModLoaderScripts* scripts, ModLoaderPresetValueFn each, void* context);

extern "C" {
/// Starts the scripts of the switched-on mods of the mods folder: each mod with a settings.lua, a data.lua or a
/// control.lua, written for k_ModSdkApiLevel, gets a Lua state of its own and runs its settings and data stages, in the
/// mods' load order, then every mod's control stage; a mod whose stage fails is refused, with its error in the log. The
/// host is copied and must stay valid until the scripts stop. Nothing when the folder is not read (its version.txt does
/// not match) or the host is missing
MODLOADER_API ModLoaderScripts* ModLoader_StartScripts(const char* modsFolder, const ModSdkHost* host) noexcept;

/// How many mods' scripts run; 0 for none
MODLOADER_API int ModLoader_ScriptModCount(const ModLoaderScripts* scripts) noexcept;

/// The game's turn reached the mods' step: each mod's turn hooks run, in load order and then in the order the mod
/// registered them, given the turn's number. A hook that fails is stopped for the rest of the game, with its error in
/// the log. Returns how many hooks ran
MODLOADER_API int ModLoader_RunTurn(ModLoaderScripts* scripts, uint32_t turn) noexcept;

/// Stops the scripts and frees them; nothing for none
MODLOADER_API void ModLoader_StopScripts(ModLoaderScripts* scripts) noexcept;

/// Whether any mod answers the event (for a thing's, of that kind): 1 or 0
MODLOADER_API int ModLoader_WantsEvent(const ModLoaderScripts* scripts, int event, const char* kind) noexcept;

/// A thing of a kind (`villager`) deciding what to do: each mod's decision hooks run in load order, then in the order
/// it registered them, until one chooses; its choice put in `choice`. 1 when one chose, 0 for the game's own decision
MODLOADER_API int ModLoader_Decide(ModLoaderScripts* scripts, const char* kind, uint32_t thing, ModSdkChoice* choice) noexcept;
/// The modifier hooks of a point (k_ModSdkModifyPoints) for a thing, each mod's in load order, each given the value the
/// last gave: 1 when one gave a value (put in `value`), 0 when none did
MODLOADER_API int ModLoader_Modify(ModLoaderScripts* scripts, const char* point, uint32_t thing, int64_t* value) noexcept;

/// One of the game's events, in the turn, at the mods' step: each mod's handlers of it run, in load order and then in
/// the order the mod registered them, as a turn hook does (a made or gone thing's handler given the thing, its kind
/// and why, one of k_ModSdkEventWhy; a day's the day's number in `value`). A handler that fails is stopped for the rest
/// of the game. Returns how many ran
MODLOADER_API int ModLoader_RunEvent(ModLoaderScripts* scripts, int event, const char* kind, uint32_t thing, int64_t value,
                                     const char* why) noexcept;

/// Each running mod, in load order; how many
MODLOADER_API int ModLoader_EachScriptMod(const ModLoaderScripts* scripts, ModLoaderScriptModFn each, void* context) noexcept;

/// Each mod component the mods declared while they loaded, by its index; how many
MODLOADER_API int ModLoader_EachComponent(const ModLoaderScripts* scripts, ModLoaderComponentFn each, void* context) noexcept;

/// Each value of every mod's record (its sdk.state.record), mod by mod in load order and key by key in byte order;
/// a value of another kind than a whole number, a boolean or a text, or under a key that is not a name, is left out
/// with a log line. How many were given
MODLOADER_API int ModLoader_SaveRecords(ModLoaderScripts* scripts, ModLoaderRecordFn each, void* context) noexcept;

/// Empties every mod's record, as a saved game's load begins; the record stays the same table
MODLOADER_API void ModLoader_ClearRecords(ModLoaderScripts* scripts) noexcept;

/// Runs every running mod's tests, mod by mod in load order: each file of its tests/ (in the files' order) returns a
/// table of its tests by name, each a function run in the mod's own state with sdk.test.equal(actual, expected), which
/// fails the test unless the two are equal; each test given to `each`, in its name's order. The game never calls it
/// (the SDK's tests do). How many ran
MODLOADER_API int ModLoader_RunTests(ModLoaderScripts* scripts, ModLoaderTestFn each, void* context) noexcept;

/// Each load step every mod's control stage declared, mod by mod in load order, each mod's in its order; how many
MODLOADER_API int ModLoader_EachLoadStep(const ModLoaderScripts* scripts, ModLoaderLoadStepFn each, void* context) noexcept;
/// One call of a mod's load step, given its progress (`done` and `total`, given back as the step left them): 1 when it
/// says it is done, 0 when it is to be called again, -1 when it failed (a line in the mod's log) or there is no such step
MODLOADER_API int ModLoader_RunLoadStep(ModLoaderScripts* scripts, const char* modId, int step, uint32_t* done,
                                        uint32_t* total) noexcept;

/// Each ambience every mod's data stage defined, mod by mod in load order; how many
MODLOADER_API int ModLoader_EachAmbience(const ModLoaderScripts* scripts, ModLoaderAmbienceFn each, void* context) noexcept;

/// Each role every running mod's data stage took, mod by mod in load order; how many
MODLOADER_API int ModLoader_EachRole(const ModLoaderScripts* scripts, ModLoaderRoleFn each, void* context) noexcept;

/// Each land texture's words every running mod's data stage gave, mod by mod in load order; how many
MODLOADER_API int ModLoader_EachGroundWords(const ModLoaderScripts* scripts, ModLoaderGroundWordsFn each,
                                            void* context) noexcept;

/// A mod's sound file's bytes, `<mods folder>/<mod folder>/<path>.mp3` (path such as `assets/Crickets_Ambience`), for
/// the game to decode: 0 when given, 1 when there is no such file
MODLOADER_API int ModLoader_ReadSound(const char* modsFolder, const char* modFolder, const char* path, ModLoaderBytesFn each,
                                      void* context) noexcept;


/// A mod's picture, `<mods folder>/<mod folder>/<path>.png` (path such as `assets/grass_1`), decoded: 0 when given, 1
/// when there is no such file, 2 when it is no PNG the library reads
MODLOADER_API int ModLoader_ImportImage(const char* modsFolder, const char* modFolder, const char* path,
                                        ModLoaderPictureFn each, void* context) noexcept;

/// A mod's picture's size, `<mods folder>/<mod folder>/<path>.png`, read from its header alone (its pixels not
/// decoded): 0 when given, 1 when there is no such file, 2 when it is no PNG
MODLOADER_API int ModLoader_ImageSize(const char* modsFolder, const char* modFolder, const char* path, uint32_t* width,
                                      uint32_t* height) noexcept;

/// A mod's animated picture, `<mods folder>/<mod folder>/<path>.gif` (path such as `assets/Moving_Bees`), decoded into its
/// frames' atlas (mod_loader::DecodeGif): 0 when given, 1 when there is no such file, 2 when it is no GIF the library
/// reads
MODLOADER_API int ModLoader_ImportAnimation(const char* modsFolder, const char* modFolder, const char* path,
                                            ModLoaderAnimationFn each, void* context) noexcept;

/// Each entry every mod's data stage made in the `data` table, mod by mod in load order; how many
MODLOADER_API int ModLoader_EachData(const ModLoaderScripts* scripts, ModLoaderDataFn each, void* context) noexcept;

/// Each setting every mod declared in its data stage, mod by mod in load order and in the order declared; how many
MODLOADER_API int ModLoader_EachSetting(const ModLoaderScripts* scripts, ModLoaderSettingFn each, void* context) noexcept;

/// Each running mod's stats, in load order; how many
MODLOADER_API int ModLoader_EachModStats(const ModLoaderScripts* scripts, ModLoaderModStatsFn each, void* context) noexcept;

/// Each running mod's probe (ModLoaderModProbe), in load order; how many
MODLOADER_API int ModLoader_EachModProbe(const ModLoaderScripts* scripts, ModLoaderModProbeFn each, void* context) noexcept;

/// Each running mod stopped for the rest of the game (ModLoaderModStopFn), in load order; how many
MODLOADER_API int ModLoader_EachModStop(const ModLoaderScripts* scripts, ModLoaderModStopFn each, void* context) noexcept;

/// The mod of that id stopped for the rest of the game, as a saved game records it (its reason and turn kept): no
/// hook, handler or step of it runs again. 1 done (or already stopped), 0 no such running mod
MODLOADER_API int ModLoader_StopMod(ModLoaderScripts* scripts, const char* modId, int reason, uint32_t turn) noexcept;

/// Every running mod's stop let go, its hooks as they were before it, and its turn's budget whole: a load, before it
/// takes the saved game's stops and budgets
MODLOADER_API void ModLoader_ClearStops(ModLoaderScripts* scripts) noexcept;

/// Each running mod part way through its turn's budget (ModLoaderTurnLeftFn), in load order: a game saved inside a turn
/// (a script's save) keeps what each has left, so its load gives the same budget as the game played on; how many
MODLOADER_API int ModLoader_EachTurnLeft(const ModLoaderScripts* scripts, ModLoaderTurnLeftFn each, void* context) noexcept;

/// The mod of that id given the instructions a saved game says its turn had left (at most the whole budget). 1 done, 0
/// no such running mod
MODLOADER_API int ModLoader_SetTurnLeft(ModLoaderScripts* scripts, const char* modId, int64_t left) noexcept;

/// Each list setting that names a preview (`preview = "animal"`), mod by mod in load order and in the order declared;
/// how many
MODLOADER_API int ModLoader_EachListPreview(const ModLoaderScripts* scripts, ModLoaderListPreviewFn each,
                                            void* context) noexcept;

/// Each value a preset gives (a choice setting with `presets`), mod by mod in load order, preset by preset in the
/// order declared, each of its values' in its values' order; how many
MODLOADER_API int ModLoader_EachPresetValue(const ModLoaderScripts* scripts, ModLoaderPresetValueFn each,
                                            void* context) noexcept;

/// Each item of the lists shown as object panels (`panel = "objects"`), mod by mod in load order, list by list in
/// the order declared; how many
MODLOADER_API int ModLoader_EachListObject(const ModLoaderScripts* scripts, ModLoaderListObjectFn each, void* context) noexcept;

/// Gives a mod's setting a value (a toggle 0 or 1, a slider a number of its range and step, a choice its index): 0 when
/// kept, 1 when no such setting, 2 when the value is not one of the setting's
MODLOADER_API int ModLoader_SetSetting(ModLoaderScripts* scripts, const char* modId, const char* name, int64_t value) noexcept;

/// Puts a value back into a mod's record, as a saved game's load reads it: 0 when kept, 1 when no such mod runs
MODLOADER_API int ModLoader_LoadRecord(ModLoaderScripts* scripts, const char* modId, const char* key, int kind, int64_t number,
                                       const char* text) noexcept;
}
