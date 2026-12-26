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

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ModSdkScripts.h"

// The mods' Lua, inside the mod loader library: one sandboxed state per mod (docs/wiki/sdk/sandbox-and-determinism.md)
namespace mod_loader
{

/// The most memory one mod's Lua state may hold, counted from the sizes Lua asks for
inline constexpr size_t k_MemoryCap = size_t {64} * 1024 * 1024;
/// The most Lua instructions one call into a mod may run
inline constexpr int64_t k_InstructionBudget = 10'000'000;
/// The most Lua instructions a mod's calls in one game turn may run together (its turn hooks, its handlers of the
/// turn's events, its decisions and modifiers in the game's logic), counted from the end of one of its turns to the end of
/// the next: past it the mod is stopped for the rest of the game. The smaller of 20 times the highest turn any mod ran
/// in the SDK probe and the instructions of 8 ms of typical work (its measure and sources in the commit that sets it)
inline constexpr int64_t k_TurnBudget = 506'930;
static_assert(k_TurnBudget > 0, "k_TurnBudget is measured, never a guess");

/// A mod component a mod declared: its id (`<modid>:<name>`) and its fields' names, each a whole number
struct ComponentDef
{
	std::string id;
	std::vector<std::string> fields;
};

class ScriptMod;
struct ScriptModDeleter
{
	void operator()(ScriptMod* mod) const noexcept;
};
using ScriptModPtr = std::unique_ptr<ScriptMod, ScriptModDeleter>;

/// Makes a mod's Lua state, sandboxed, and runs its settings stage (settings.lua) and its data stage (data.lua), each
/// when it has one; none, with a log line through the host, when the mod is refused (no state, a `^` operator, or an
/// error in either). `required` are the mods its manifest requires, whose modules and texts it reaches by id;
/// `lookOnly` a mod whose manifest says `affects: look`, whose play calls refuse. The host must outlive the mod
[[nodiscard]] ScriptModPtr LoadScriptMod(const std::string& id, const std::string& version, const std::filesystem::path& folder,
                                         const ModSdkHost& host, std::vector<ComponentDef>& components,
                                         std::vector<std::string> required, bool lookOnly);

/// The mod's turn hooks, in the order it registered them, given the turn's number; how many ran
int RunTurn(ScriptMod& mod, uint32_t turn);
/// Whether the mod answers the event (for a thing's, of that kind)
[[nodiscard]] bool WantsEvent(const ScriptMod& mod, int event, const char* kind);
/// The mod's handlers of the event, in the order it registered them; how many ran
int RunEvent(ScriptMod& mod, int event, const char* kind, uint32_t thing, int64_t value, const char* why);

/// The mod's decision hooks for a thing of that kind, in the order it registered them, until one chooses: true, with the
/// choice, when one did; a hook that fails or chooses nothing a choice can be is stopped or passed over, with a log line
bool Decide(ScriptMod& mod, const char* kind, uint32_t thing, ModSdkChoice& choice);
/// The mod's modifier hooks of the point for the thing, in order, each given the value the last gave: whether one gave
/// a value (a whole number), put in `value`
bool Modify(ScriptMod& mod, const char* point, uint32_t thing, int64_t& value);

/// The mod's tests (ModLoader_RunTests), each given to `each`; how many ran
int RunTests(const ScriptMod& mod, ModLoaderTestFn each, void* context);
/// The mod's load steps (sdk.ui.load_step) in the order declared, each given its number in the mod; how many
int EachLoadStep(const ScriptMod& mod, ModLoaderLoadStepFn each, void* context);
/// One call of the mod's load step `step`: 1 done, 0 again, -1 failed (with a line in the mod's log, and the step
/// stopped) or no such step
int RunLoadStep(ScriptMod& mod, int step, uint32_t& done, uint32_t& total);

/// The mod's control stage, control.lua, when it has one, after every mod's data stage: false, with a log line, when it
/// fails and the mod is refused
bool RunControl(ScriptMod& mod);

[[nodiscard]] const std::string& IdOf(const ScriptMod& mod);
/// Whether the mod affects only the look (`affects: look`)
[[nodiscard]] bool LookOnlyOf(const ScriptMod& mod);
[[nodiscard]] const std::string& VersionOf(const ScriptMod& mod);
/// The mod's record, key by key in byte order; how many values were given
int SaveRecord(ScriptMod& mod, ModLoaderRecordFn each, void* context);
/// The mod's record emptied, the same table
void ClearRecord(ScriptMod& mod);
/// A value put back into the mod's record
void LoadRecord(ScriptMod& mod, const char* key, int kind, int64_t number, const char* text);
/// The entries the mod's data stage made in the `data` table, in the order made; how many
int EachData(const ScriptMod& mod, ModLoaderDataFn each, void* context);
/// Each ambience the mod's data stage defined (sdk.define.ambience); how many
int EachAmbience(const ScriptMod& mod, ModLoaderAmbienceFn each, void* context);
/// The roles the mod's data stage took (sdk.define.retexture, sdk.define.display), each given with its mod
int EachRole(const ScriptMod& mod, ModLoaderRoleFn each, void* context);
/// The land textures' words the mod's data stage gave (sdk.define.ground_words); how many
int EachGroundWords(const ScriptMod& mod, ModLoaderGroundWordsFn each, void* context);
/// The mod's settings, in the order declared; how many
int EachSetting(const ScriptMod& mod, ModLoaderSettingFn each, void* context);
/// A mod's scripts' time a turn, over the last k_StatsTurns turns (microseconds, by the host's clock, never Lua's), and
/// its Lua memory
inline constexpr size_t k_StatsTurns = 60;
struct ModStats
{
	double averageMicros {0.0};
	double mostMicros {0.0};
	double memoryKiB {0.0};
};
/// Closes a turn of the mod's stats, as the next turn begins
void EndTurnStats(ScriptMod& mod);
[[nodiscard]] ModStats StatsOf(const ScriptMod& mod);
/// Why and when the mod was stopped for the rest of the game (k_ModStop..., the turn), none while it runs
struct ModStop
{
	int reason {0};
	uint32_t turn {0};
};
[[nodiscard]] std::optional<ModStop> StopOf(const ScriptMod& mod);
/// The mod stopped for the rest of the game, as a saved game records it (nothing when it is stopped already)
void StopFromSave(ScriptMod& mod, int reason, uint32_t turn);
/// The mod's stop let go, its hooks as they were before it (a load of a game saved before the stop)
void ClearStop(ScriptMod& mod);
/// The instructions the mod's turn has left it (k_TurnBudget), from the end of its last turn hooks: a game saved part
/// way through a turn (a script's save) keeps it, so a load gives the mod the same budget as the game played on
[[nodiscard]] int64_t TurnLeftOf(const ScriptMod& mod);
void SetTurnLeft(ScriptMod& mod, int64_t left);
/// What the mod holds (ModLoaderModProbe), its memory read after a full collection, without running any of its Lua
[[nodiscard]] ModLoaderModProbe ProbeOf(const ScriptMod& mod);
/// The mod's list settings that name a preview, in the order declared; how many
int EachListPreview(const ScriptMod& mod, ModLoaderListPreviewFn each, void* context);
/// The values the mod's presets give, preset by preset in the order declared; how many
int EachPresetValue(const ScriptMod& mod, ModLoaderPresetValueFn each, void* context);
/// The mod's object panels' items, list by list in the order declared, each list's in its items' order; how many
int EachListObject(const ScriptMod& mod, ModLoaderListObjectFn each, void* context);
/// A value given to one of the mod's settings: 0 when kept, 1 when no such setting, 2 when it is not one of its values
int SetSetting(ScriptMod& mod, const char* name, int64_t value);

} // namespace mod_loader

/// The running scripts of the switched-on mods, in load order (src/ModSdk/ModSdkScripts.h)
struct ModLoaderScripts
{
	ModSdkHost host {};
	std::vector<mod_loader::ScriptModPtr> mods;
	/// Every mod's components, in the order they were declared: their index is the one the host functions take
	std::vector<mod_loader::ComponentDef> components;
};
