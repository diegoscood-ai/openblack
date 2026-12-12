/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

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
	/// (`<modid>:meshes/<name>`); inPlay 1 when the mod's mesh also gives the logic its size. 0 when kept, 1 when the
	/// original has no mesh of that name
	int (*replaceMesh)(void* context, const char* modId, const char* baseMesh, const char* modMesh, int inPlay);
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
	/// its base id, to be drawn as one of the mod's (`<modid>:meshes/<name>`), each building by a hash of its place;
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
/// a variant of a table whose things the game doesn't make for a mod yet (only animals)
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

/// Receives each setting a mod declared: its mod, its name and label, its kind (k_ModSdkToggle...), its range and step
/// (a toggle 0 to 1, a choice 0 to the count of its choices less one), its choices' names (one a line, a choice's
/// only), its default and its value (a toggle 0 or 1, a choice its index), whether it changes play, and whether it is
/// kept in the file only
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
/// Receives each plant kind a mod's data stage defined (sdk.define.plant, docs/wiki/sdk/plants.md): its mod and name,
/// its sprite (`textures/<name>`) or its mesh (`meshes/<name>`), one of them empty, its grounds and its conditions
/// (names, one a line), its plants a cell at full density, and its height from and to (thousandths of a metre)
/// A plant kind as its mod defined it; `flat` 1 for a sprite that lies on the ground (`lay = "ground"`), 0 upright
using ModLoaderPlantFn = void (*)(const char* modId, const char* name, const char* texture, const char* mesh,
                                  const char* grounds, const char* near, int64_t density, int64_t sizeLeast, int64_t sizeMost,
                                  int flat, void* context);
constexpr const char* k_ModLoaderEachPlantSymbol = "ModLoader_EachPlant";
using ModLoaderEachPlantFn = int (*)(const ModLoaderScripts* scripts, ModLoaderPlantFn each, void* context);
constexpr const char* k_ModLoaderImportImageSymbol = "ModLoader_ImportImage";
using ModLoaderImportImageFn = int (*)(const char* modsFolder, const char* modFolder, const char* path, ModLoaderPictureFn each,
                                       void* context);
constexpr const char* k_ModLoaderEachDataSymbol = "ModLoader_EachData";
using ModLoaderEachDataFn = int (*)(const ModLoaderScripts* scripts, ModLoaderDataFn each, void* context);
constexpr const char* k_ModLoaderEachSettingSymbol = "ModLoader_EachSetting";
constexpr const char* k_ModLoaderSetSettingSymbol = "ModLoader_SetSetting";
using ModLoaderEachSettingFn = int (*)(const ModLoaderScripts* scripts, ModLoaderSettingFn each, void* context);
using ModLoaderSetSettingFn = int (*)(ModLoaderScripts* scripts, const char* modId, const char* name, int64_t value);

extern "C" {
/// Starts the scripts of the switched-on mods of the mods folder: each format 2 mod with a scripts/main.lua, written for
/// k_ModSdkApiLevel, gets a Lua state of its own and runs its main.lua once, in the mods' load order; a mod whose
/// main.lua fails is refused, with its error in the log. The host is copied and must stay valid until the scripts
/// stop. Nothing when the folder is not read (its version.txt does not match) or the host is missing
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

/// One of the game's events, in the turn, at the mods' step: each mod's handlers of it run, in load order and then in
/// the order the mod registered them, as a turn hook does (a made or gone thing's handler given the thing, its kind
/// and why, one of k_ModSdkEventWhy; a day's the day's number in `value`). A handler that fails is stopped for the rest
/// of the game. Returns how many ran
/// A thing of a kind (`villager`) deciding what to do: each mod's decision hooks run in load order, then in the order
/// it registered them, until one chooses; its choice put in `choice`. 1 when one chose, 0 for the game's own decision
MODLOADER_API int ModLoader_Decide(ModLoaderScripts* scripts, const char* kind, uint32_t thing, ModSdkChoice* choice) noexcept;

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

/// Each plant kind every mod's data stage defined, mod by mod in load order; how many
MODLOADER_API int ModLoader_EachPlant(const ModLoaderScripts* scripts, ModLoaderPlantFn each, void* context) noexcept;

/// A mod's picture, `<mods folder>/<mod folder>/<path>.png` (path such as `textures/grass_1`), decoded: 0 when given, 1
/// when there is no such file, 2 when it is no PNG the library reads
MODLOADER_API int ModLoader_ImportImage(const char* modsFolder, const char* modFolder, const char* path,
                                        ModLoaderPictureFn each, void* context) noexcept;

/// Each entry every mod's data stage made in the `data` table, mod by mod in load order; how many
MODLOADER_API int ModLoader_EachData(const ModLoaderScripts* scripts, ModLoaderDataFn each, void* context) noexcept;

/// Each setting every mod declared in its data stage, mod by mod in load order and in the order declared; how many
MODLOADER_API int ModLoader_EachSetting(const ModLoaderScripts* scripts, ModLoaderSettingFn each, void* context) noexcept;

/// Gives a mod's setting a value (a toggle 0 or 1, a slider a number of its range and step, a choice its index): 0 when
/// kept, 1 when no such setting, 2 when the value is not one of the setting's
MODLOADER_API int ModLoader_SetSetting(ModLoaderScripts* scripts, const char* modId, const char* name, int64_t value) noexcept;

/// Puts a value back into a mod's record, as a saved game's load reads it: 0 when kept, 1 when no such mod runs
MODLOADER_API int ModLoader_LoadRecord(ModLoaderScripts* scripts, const char* modId, const char* key, int kind, int64_t number,
                                       const char* text) noexcept;
}
