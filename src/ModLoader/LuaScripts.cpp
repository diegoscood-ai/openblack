/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "LuaScripts.h"

#include <cmath>
#include <cstdlib>

#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

// Lua is built as C++ (vcpkg's lua with its cpp feature), so its headers are included as they are, with C++ names, and
// its errors unwind as C++ exceptions through the functions below
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>

#include "CritterMovement.h"
#include "LoadOrder.h"
#include "ModText.h"
#include "PlantWords.h"
#include "ScriptRules.h"

namespace mod_loader
{
namespace
{
/// The instructions between two checks of the budget
constexpr int k_HookStride = 1000;
/// The longest string string.rep may make, the longest subject and pattern a pattern function takes, and the most
/// items table.sort sorts: the work the library's C functions do in one call, which no instruction count sees
constexpr size_t k_MostRepeated = size_t {4} * 1024 * 1024;
constexpr size_t k_MostSubject = size_t {64} * 1024;
constexpr size_t k_MostPattern = 128;
constexpr lua_Integer k_MostSorted = 100'000;
/// The registry's table of the modules a mod has required, by name
constexpr const char* k_LoadedKey = "openblack.loaded";
/// The registry's place of the mod's record, the table sdk.state.record holds as the mod loads
constexpr const char* k_RecordKey = "openblack.record";
/// The registry's place of the metatable that marks a table data.copy made
constexpr const char* k_CopyKey = "openblack.copy";

/// The most fields a mod component may have
constexpr lua_Integer k_MostFields = 32;

/// When a mod's code is running: what it may do depends on it
enum class Phase
{
	Idle,
	/// settings.lua: the mod's settings, declared by the list it returns
	Settings,
	/// data.lua: definitions only
	Data,
	/// control.lua: hooks only
	Control,
	Turn,
};

/// A file's whole text; nothing when it cannot be read
std::optional<std::string> ReadText(const std::filesystem::path& path)
{
	std::ifstream file(path, std::ios::binary);
	if (!file)
	{
		return std::nullopt;
	}
	return std::string {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
} // namespace

/// One mod's Lua state and what its scripts registered
class ScriptMod
{
	/// A setting a mod declared, before the member functions that take one (a list's fields are settings too)
	struct SettingDef
	{
		std::string name;
		std::string label;
		int kind {k_ModSdkToggle};
		int64_t least {0};
		int64_t most {1};
		int64_t step {1};
		std::vector<std::string> choices;
		int64_t defaultValue {0};
		int64_t value {0};
		bool play {false};
		bool hidden {false};
	};

public:
	ScriptMod(std::string id, std::string version, std::filesystem::path folder, const ModSdkHost& host,
	          std::vector<ComponentDef>& components, std::vector<std::string> required, bool lookOnly)
	    : _lookOnly(lookOnly)
	    , _id(std::move(id))
	    , _version(std::move(version))
	    , _folder(std::move(folder))
	    , _host(&host)
	    , _allComponents(&components)
	    , _requires(std::move(required))
	{
		_state = lua_newstate(&Allocate, this);
		if (_state != nullptr)
		{
			*static_cast<ScriptMod**>(lua_getextraspace(_state)) = this;
			lua_sethook(_state, &CountHook, LUA_MASKCOUNT, k_HookStride);
		}
	}
	~ScriptMod()
	{
		if (_state != nullptr)
		{
			lua_close(_state);
		}
	}
	ScriptMod(const ScriptMod&) = delete;
	ScriptMod& operator=(const ScriptMod&) = delete;
	ScriptMod(ScriptMod&&) = delete;
	ScriptMod& operator=(ScriptMod&&) = delete;

	/// Sandboxes the state and runs the data stage; false, with a log line, when the mod is refused
	bool Load()
	{
		if (_state == nullptr)
		{
			Log("refused: no Lua state could be made");
			return false;
		}
		lua_pushcfunction(_state, &Sandbox);
		if (!Call(0))
		{
			Log("refused: its sandbox could not be made");
			return false;
		}
		if (_lookOnly)
		{
			RefusePlayCalls();
		}
		// a module of its own may not take the name of a mod it requires, which `require` reaches by that name
		for (const auto& entry : _requires)
		{
			const auto required = ParseRequirement(entry);
			std::error_code error;
			if (required.has_value() && (std::filesystem::exists(_folder / ModuleFile(required->id), error) ||
			                             std::filesystem::exists(_folder / "scripts" / required->id, error)))
			{
				Log("refused: its module scripts/" + required->id + " has the name of a mod it requires");
				return false;
			}
		}
		return RunSettings() && RunStage("data.lua", Phase::Data);
	}

	/// The control stage; a mod refused in it no longer runs
	bool Control()
	{
		_refused = !RunStage("control.lua", Phase::Control);
		return !_refused;
	}

	[[nodiscard]] const std::string& Id() const { return _id; }
	[[nodiscard]] const std::string& Version() const { return _version; }

	/// The record's values, key by key in byte order; one of another kind is left out with a log line
	int SaveRecord(ModLoaderRecordFn each, void* context)
	{
		struct Value
		{
			int kind {k_ModSdkInteger};
			int64_t number {0};
			std::string text;
		};
		std::map<std::string, Value> values;
		lua_getfield(_state, LUA_REGISTRYINDEX, k_RecordKey);
		if (lua_type(_state, -1) != LUA_TTABLE)
		{
			lua_pop(_state, 1);
			return 0;
		}
		lua_pushnil(_state);
		while (lua_next(_state, -2) != 0)
		{
			// the key is read as a string only when it is one, so that the walk is not disturbed
			if (lua_type(_state, -2) != LUA_TSTRING || !IsRecordKey(lua_tostring(_state, -2)))
			{
				Log("its record has a key that is not a name (letters, digits and _): left out of the save");
			}
			else
			{
				const std::string key = lua_tostring(_state, -2);
				if (lua_type(_state, -1) == LUA_TBOOLEAN)
				{
					values[key] = Value {.kind = k_ModSdkBoolean, .number = lua_toboolean(_state, -1) != 0 ? 1 : 0};
				}
				else if (lua_type(_state, -1) == LUA_TNUMBER && lua_isinteger(_state, -1) != 0)
				{
					values[key] = Value {.kind = k_ModSdkInteger, .number = lua_tointeger(_state, -1)};
				}
				else if (lua_type(_state, -1) == LUA_TSTRING)
				{
					size_t size = 0;
					const char* text = lua_tolstring(_state, -1, &size);
					values[key] = Value {.kind = k_ModSdkText, .text = std::string(text, size)};
				}
				else
				{
					Log("its record's " + key + " is a " + luaL_typename(_state, -1) +
					    ", not a whole number, a boolean or a text: left out of the save");
				}
			}
			lua_pop(_state, 1);
		}
		lua_pop(_state, 1);
		for (const auto& [key, value] : values)
		{
			if (each != nullptr)
			{
				each(_id.c_str(), key.c_str(), value.kind, value.number, value.text.c_str(), context);
			}
		}
		return static_cast<int>(values.size());
	}

	void ClearRecord()
	{
		lua_getfield(_state, LUA_REGISTRYINDEX, k_RecordKey);
		if (lua_type(_state, -1) == LUA_TTABLE)
		{
			lua_pushnil(_state);
			while (lua_next(_state, -2) != 0)
			{
				lua_pop(_state, 1);
				lua_pushvalue(_state, -1);
				lua_pushnil(_state);
				lua_rawset(_state, -4);
			}
		}
		lua_pop(_state, 1);
	}

	void LoadRecord(const char* key, int kind, int64_t number, const char* text)
	{
		lua_getfield(_state, LUA_REGISTRYINDEX, k_RecordKey);
		if (lua_type(_state, -1) == LUA_TTABLE && key != nullptr && IsRecordKey(key))
		{
			lua_pushstring(_state, key);
			if (kind == k_ModSdkBoolean)
			{
				lua_pushboolean(_state, number != 0 ? 1 : 0);
			}
			else if (kind == k_ModSdkText)
			{
				lua_pushstring(_state, text != nullptr ? text : "");
			}
			else
			{
				lua_pushinteger(_state, static_cast<lua_Integer>(number));
			}
			lua_rawset(_state, -3);
		}
		lua_pop(_state, 1);
	}

	/// What loading one of the mod's stage files gave: it is not there, it is loaded (its chunk on the stack), or it
	/// fails (logged, the mod refused)
	enum class StageFile : uint8_t
	{
		Missing,
		Loaded,
		Failed,
	};

	/// Loads one of the mod's stage files as a chunk, onto the stack
	StageFile LoadStageFile(std::string_view file)
	{
		std::error_code error;
		if (!std::filesystem::is_regular_file(_folder / file, error))
		{
			return StageFile::Missing;
		}
		const auto source = ReadText(_folder / file);
		if (!source.has_value())
		{
			Log("refused: " + std::string(file) + " cannot be read");
			return StageFile::Failed;
		}
		if (const auto line = FirstPowerOperator(*source); line.has_value())
		{
			Log("refused: " + std::string(file) + ":" + std::to_string(*line) +
			    " uses the ^ operator, which is left out of the sandbox");
			return StageFile::Failed;
		}
		const std::string chunk = "@" + _id + ":" + std::string(file);
		if (luaL_loadbufferx(_state, source->data(), source->size(), chunk.c_str(), "t") != LUA_OK)
		{
			LogError();
			Log("refused");
			return StageFile::Failed;
		}
		return StageFile::Loaded;
	}

	/// Runs one of the mod's stage files, when it has it; false, with a log line, when it fails and the mod is refused
	bool RunStage(std::string_view file, Phase phase)
	{
		const auto loaded = LoadStageFile(file);
		if (loaded != StageFile::Loaded)
		{
			return loaded == StageFile::Missing;
		}
		_phase = phase;
		const bool ran = Call(0);
		_phase = Phase::Idle;
		if (!ran)
		{
			Log("refused");
		}
		return ran;
	}

	/// The settings stage: settings.lua, when the mod has it, returns the list of its settings, each declared in its
	/// order (DeclareSettings); false, with a log line, when it fails and the mod is refused
	bool RunSettings()
	{
		constexpr std::string_view k_File = "settings.lua";
		const auto loaded = LoadStageFile(k_File);
		if (loaded != StageFile::Loaded)
		{
			return loaded == StageFile::Missing;
		}
		_phase = Phase::Settings;
		bool ran = Call(0, 1);
		if (ran && lua_type(_state, -1) != LUA_TTABLE)
		{
			Log("refused: settings.lua returns the list of the mod's settings, not a " +
			    std::string(luaL_typename(_state, -1)));
			lua_pop(_state, 1);
			_phase = Phase::Idle;
			return false;
		}
		if (ran)
		{
			lua_pushcfunction(_state, &DeclareSettings);
			lua_insert(_state, -2);
			ran = Call(1, 0);
		}
		_phase = Phase::Idle;
		if (!ran)
		{
			Log("refused");
		}
		return ran;
	}

	int EachData(ModLoaderDataFn each, void* context) const
	{
		for (const auto& entry : _data)
		{
			if (each != nullptr)
			{
				each(_id.c_str(), entry.table.c_str(), entry.row.c_str(), entry.base.c_str(), entry.field.c_str(), entry.value,
				     entry.text ? entry.text->c_str() : nullptr, context);
			}
		}
		return static_cast<int>(_data.size());
	}

	/// The calls that change play, or draw on a stream the game's own shows by (sdk.random.local_stream): a mod that says
	/// it changes only the look (`affects: look`) has each of them refuse with one log line, so its look only is
	/// guaranteed, not declared. Its data.* tables refuse too (DataTableNewIndex)
	/// sdk.define.replace_mesh is not one: the game's logic keeps the original mesh, and only its "own" collision, which
	/// changes play, is refused there (ReplaceMesh)
	static constexpr std::array<std::pair<std::string_view, std::string_view>, 21> k_PlayCalls = {{
	    {"random", "game"},       {"random", "local_stream"}, {"on", "decide"},        {"on", "modify"},
	    {"define", "component"},  {"state", "set"},           {"state", "remove"},     {"world", "make"},
	    {"world", "make_flock"},  {"world", "build"},         {"world", "join_flock"}, {"world", "change_stores"},
	    {"world", "move_stores"}, {"world", "send"},          {"world", "release"},    {"world", "remove"},
	    {"world", "set_owner"},   {"world", "make_object"},   {"world", "attach"},     {"world", "detach"},
	    {"world", "set_job"},
	}};

	/// One play call a look-only mod made: an error, and a line in its log the first time (its upvalue the call's name)
	static int RefusedPlayCall(lua_State* state)
	{
		auto& mod = Self(state);
		const std::string name = lua_tostring(state, lua_upvalueindex(1));
		if (mod._refusedCalls.insert(name).second)
		{
			mod.Log("error: " + name + ": the mod says it changes only the look (affects: look), so it may not change play");
		}
		return luaL_error(state, "%s: the mod says it changes only the look (affects: look)", name.c_str());
	}

	void RefusePlayCalls()
	{
		lua_getglobal(_state, "sdk");
		for (const auto& [table, call] : k_PlayCalls)
		{
			if (lua_getfield(_state, -1, std::string(table).c_str()) == LUA_TTABLE)
			{
				lua_pushstring(_state, ("sdk." + std::string(table) + "." + std::string(call)).c_str());
				lua_pushcclosure(_state, &RefusedPlayCall, 1);
				lua_setfield(_state, -2, std::string(call).c_str());
			}
			lua_pop(_state, 1);
		}
		lua_pop(_state, 1);
	}

	int EachGroundWords(ModLoaderGroundWordsFn each, void* context) const
	{
		if (_refused)
		{
			return 0;
		}
		for (const auto& words : _groundWords)
		{
			if (each != nullptr)
			{
				each(_id.c_str(), words.texture.c_str(), words.biome.c_str(), words.ground.c_str(), context);
			}
		}
		return static_cast<int>(_groundWords.size());
	}

	int EachRole(ModLoaderRoleFn each, void* context) const
	{
		if (_refused)
		{
			return 0;
		}
		for (const auto& role : _roles)
		{
			if (each != nullptr)
			{
				each(_id.c_str(), role.c_str(), context);
			}
		}
		return static_cast<int>(_roles.size());
	}

	int EachAmbience(ModLoaderAmbienceFn each, void* context) const
	{
		for (const auto& ambience : _ambiences)
		{
			if (each != nullptr)
			{
				each(_id.c_str(), ambience.name.c_str(), ambience.sound.c_str(), ambience.place.c_str(), ambience.volume,
				     context);
			}
		}
		return static_cast<int>(_ambiences.size());
	}

	/// ModLoader_EachCritterMovement for this mod: its critter kinds with words or a movement of their own
	int EachCritterMovement(ModLoaderCritterMovementFn each, void* context) const
	{
		int given = 0;
		for (const auto& critter : _critters)
		{
			const auto& movement = critter.movement;
			const ModSdkCritterMovement none;
			if (movement.biomes == none.biomes && movement.grounds == none.grounds && movement.routine == none.routine &&
			    movement.speedLeast == none.speedLeast && movement.loop == none.loop && movement.restLeast == none.restLeast &&
			    movement.reach == none.reach && movement.flee == none.flee && movement.sideways == none.sideways)
			{
				continue;
			}
			if (each != nullptr)
			{
				each(_id.c_str(), critter.name.c_str(), &movement, context);
			}
			++given;
		}
		return given;
	}

	int EachCritter(ModLoaderCritterFn each, void* context) const
	{
		for (const auto& critter : _critters)
		{
			if (each != nullptr)
			{
				each(_id.c_str(), critter.name.c_str(), critter.animation.c_str(), critter.kind.c_str(), critter.colour.c_str(),
				     critter.density, critter.sizeLeast, critter.sizeMost, critter.loop, static_cast<int>(critter.when),
				     critter.group.c_str(), context);
			}
		}
		return static_cast<int>(_critters.size());
	}

	/// ModLoader_EachPlantWords for this mod: its plant kinds with words, patches or a slope of their own
	int EachPlantWords(ModLoaderPlantWordsFn each, void* context) const
	{
		int given = 0;
		for (const auto& plant : _plants)
		{
			const auto& words = plant.words;
			if (words.biomes == 0 && words.grounds == 0 && words.patchMetres == 0 && words.patchMean == 0 &&
			    words.slopeFull < 0)
			{
				continue;
			}
			if (each != nullptr)
			{
				each(_id.c_str(), plant.name.c_str(), &words, context);
			}
			++given;
		}
		return given;
	}

	int EachPlant(ModLoaderPlantFn each, void* context) const
	{
		for (const auto& plant : _plants)
		{
			if (each != nullptr)
			{
				each(_id.c_str(), plant.name.c_str(), plant.texture.c_str(), plant.mesh.c_str(), plant.grounds.c_str(),
				     plant.near.c_str(), plant.density, plant.sizeLeast, plant.sizeMost, plant.flat ? 1 : 0,
				     plant.tinted ? 1 : 0, static_cast<int>(plant.shape), plant.maxSlope, static_cast<int>(plant.groundColour),
				     plant.saturation, plant.group.c_str(), plant.nearFreshWater, plant.biomes.c_str(),
				     plant.biomeReplace ? 1 : 0, plant.desertLand ? 1 : (plant.notDesertLand ? 2 : 0), context);
			}
		}
		return static_cast<int>(_plants.size());
	}

	int EachSetting(ModLoaderSettingFn each, void* context) const
	{
		for (const auto& setting : _settings)
		{
			std::string choices;
			for (const auto& choice : setting.choices)
			{
				choices += choices.empty() ? choice : "\n" + choice;
			}
			if (each != nullptr)
			{
				each(_id.c_str(), setting.name.c_str(), setting.label.c_str(), setting.kind, setting.least, setting.most,
				     setting.step, choices.c_str(), setting.defaultValue, setting.value, setting.play ? 1 : 0,
				     setting.hidden ? 1 : 0, context);
			}
		}
		return static_cast<int>(_settings.size());
	}

	/// The time its scripts took since the last turn began closes a turn of its stats
	void EndTurnStats()
	{
		_history.at(_historyAt) = std::exchange(_turnMicros, 0.0);
		_historyAt = (_historyAt + 1) % _history.size();
		_historyCount = std::min(_historyCount + 1, _history.size());
	}

	[[nodiscard]] ModStats Stats() const
	{
		ModStats stats {.memoryKiB = static_cast<double>(lua_gc(_state, LUA_GCCOUNT, 0)) +
		                             (static_cast<double>(lua_gc(_state, LUA_GCCOUNTB, 0)) / 1024.0)};
		for (size_t i = 0; i < _historyCount; ++i)
		{
			stats.averageMicros += _history.at(i) / static_cast<double>(_historyCount);
			stats.mostMicros = std::max(stats.mostMicros, _history.at(i));
		}
		return stats;
	}

	int EachListPreview(ModLoaderListPreviewFn each, void* context) const
	{
		for (const auto& [list, preview] : _listPreviews)
		{
			if (each != nullptr)
			{
				each(_id.c_str(), list.c_str(), preview.c_str(), context);
			}
		}
		return static_cast<int>(_listPreviews.size());
	}

	int EachListObject(ModLoaderListObjectFn each, void* context) const
	{
		for (const auto& object : _listObjects)
		{
			if (each != nullptr)
			{
				each(_id.c_str(), object.list.c_str(), object.item.c_str(), object.group.c_str(), object.picture.c_str(),
				     object.switchField.c_str(), object.label.c_str(), object.strip.c_str(), context);
			}
		}
		return static_cast<int>(_listObjects.size());
	}

	int EachPresetValue(ModLoaderPresetValueFn each, void* context) const
	{
		for (const auto& given : _presetValues)
		{
			if (each != nullptr)
			{
				each(_id.c_str(), given.preset.c_str(), given.choice, given.setting.c_str(), given.value, context);
			}
		}
		return static_cast<int>(_presetValues.size());
	}

	int SetSetting(const char* name, int64_t value)
	{
		const auto found = std::ranges::find_if(
		    _settings, [name](const SettingDef& setting) { return name != nullptr && setting.name == name; });
		if (found == _settings.end())
		{
			return 1;
		}
		if (found->kind == k_ModSdkHeading)
		{
			return 2;
		}
		if (value < found->least || value > found->most || (value - found->least) % found->step != 0)
		{
			return 2;
		}
		found->value = value;
		return 0;
	}

	int EachLoadStep(ModLoaderLoadStepFn each, void* context) const
	{
		int given = 0;
		for (size_t i = 0; i < _loadSteps.size(); ++i)
		{
			if (each != nullptr)
			{
				each(_id.c_str(), static_cast<int>(i), _loadSteps[i].label.c_str(), _loadSteps[i].phase, context);
			}
			++given;
		}
		return given;
	}

	int RunLoadStep(int step, uint32_t& done, uint32_t& total)
	{
		if (step < 0 || static_cast<size_t>(step) >= _loadSteps.size() || !_loadSteps[static_cast<size_t>(step)].active)
		{
			return -1;
		}
		auto& hook = _loadSteps[static_cast<size_t>(step)];
		_phase = Phase::Turn;
		lua_rawgeti(_state, LUA_REGISTRYINDEX, hook.function);
		// the step's progress, a table it may write: done and total
		lua_createtable(_state, 0, 2);
		lua_pushinteger(_state, static_cast<lua_Integer>(done));
		lua_setfield(_state, -2, "done");
		lua_pushinteger(_state, static_cast<lua_Integer>(total));
		lua_setfield(_state, -2, "total");
		// the stack: progress, function, progress (the first kept to read back)
		lua_pushvalue(_state, -1);
		lua_insert(_state, -3);
		const int progress = lua_gettop(_state) - 2;
		const bool ran = Call(1, 1);
		_phase = Phase::Idle;
		if (!ran)
		{
			lua_settop(_state, progress - 1);
			hook.active = false;
			Log("its load step \"" + hook.label + "\" is stopped");
			return -1;
		}
		const bool finished = lua_toboolean(_state, -1) != 0;
		lua_pop(_state, 1);
		const auto read = [this, progress](const char* key, uint32_t& value) {
			lua_getfield(_state, progress, key);
			if (lua_isinteger(_state, -1) != 0)
			{
				value = static_cast<uint32_t>(std::clamp<lua_Integer>(lua_tointeger(_state, -1), 0, lua_Integer {UINT32_MAX}));
			}
			lua_pop(_state, 1);
		};
		read("done", done);
		read("total", total);
		lua_settop(_state, progress - 1);
		return finished ? 1 : 0;
	}

	/// sdk.test.equal(actual, expected): nothing when the two are equal, else the test fails at the caller's place
	static int TestEqual(lua_State* state)
	{
		luaL_checkany(state, 2);
		if (lua_compare(state, 1, 2, LUA_OPEQ) == 0)
		{
			const char* expected = luaL_tolstring(state, 2, nullptr);
			const char* actual = luaL_tolstring(state, 1, nullptr);
			// at the test's own place: the Lua function that called this one
			luaL_where(state, 1);
			lua_pushfstring(state, "sdk.test.equal: expected %s, got %s", expected, actual);
			lua_concat(state, 2);
			return lua_error(state);
		}
		return 0;
	}

	/// ModLoader_RunTests for this mod: each file of tests/ in the files' order, each of its tests in its name's order,
	/// with sdk.test there only while they run; a file that does not load or return a table is one failed test
	int RunTests(ModLoaderTestFn each, void* context)
	{
		std::vector<std::string> files;
		std::error_code error;
		for (std::filesystem::directory_iterator it(_folder / "tests", error), end; !error && it != end; it.increment(error))
		{
			if (it->path().extension() == ".lua" && it->is_regular_file(error))
			{
				files.push_back(it->path().filename().string());
			}
		}
		std::ranges::sort(files);
		const auto tell = [&](const std::string& test, bool passed, const std::string& why) {
			if (each != nullptr)
			{
				each(_id.c_str(), test.c_str(), passed ? 1 : 0, why.c_str(), context);
			}
		};
		lua_getglobal(_state, "sdk");
		lua_newtable(_state);
		lua_pushcfunction(_state, &TestEqual);
		lua_setfield(_state, -2, "equal");
		lua_setfield(_state, -2, "test");
		lua_pop(_state, 1);
		int ran = 0;
		const auto previous = std::exchange(_phase, Phase::Control);
		for (const auto& file : files)
		{
			const auto stem = std::filesystem::path(file).stem().string();
			const auto loaded = LoadStageFile("tests/" + file);
			if (loaded != StageFile::Loaded || !Call(0, 1) || lua_type(_state, -1) != LUA_TTABLE)
			{
				lua_settop(_state, 0);
				tell(stem, false, "tests/" + file + " does not load or return a table of tests");
				++ran;
				continue;
			}
			std::vector<std::string> names;
			lua_pushnil(_state);
			while (lua_next(_state, -2) != 0)
			{
				if (lua_type(_state, -2) == LUA_TSTRING && lua_type(_state, -1) == LUA_TFUNCTION)
				{
					names.emplace_back(lua_tostring(_state, -2));
				}
				lua_pop(_state, 1);
			}
			std::ranges::sort(names);
			for (const auto& name : names)
			{
				lua_getfield(_state, -1, name.c_str());
				_instructions = k_InstructionBudget;
				_spent = false;
				const bool passed = lua_pcall(_state, 0, 0, 0) == LUA_OK && !std::exchange(_spent, false);
				const std::string why =
				    passed ? std::string {} : (lua_isstring(_state, -1) != 0 ? lua_tostring(_state, -1) : "it failed");
				if (!passed)
				{
					lua_pop(_state, 1);
				}
				tell(stem + "." + name, passed, why);
				++ran;
			}
			lua_settop(_state, 0);
		}
		_phase = previous;
		lua_getglobal(_state, "sdk");
		lua_pushnil(_state);
		lua_setfield(_state, -2, "test");
		lua_pop(_state, 1);
		return ran;
	}

	/// RunTests in a fresh state of the mod, loaded as at the start (its settings, data and control stages), so that
	/// its tests leave the running mod as it was; a mod that does not load again is one failed test
	int RunTestsFresh(ModLoaderTestFn each, void* context) const
	{
		std::vector<ComponentDef> components;
		ScriptMod fresh(_id, _version, _folder, *_host, components, _requires, _lookOnly);
		if (!fresh.Load() || !fresh.Control())
		{
			if (each != nullptr)
			{
				each(_id.c_str(), "load", 0, "the mod does not load in a fresh state", context);
			}
			return 1;
		}
		return fresh.RunTests(each, context);
	}

	int Turn(uint32_t turn)
	{
		int ran = 0;
		_phase = Phase::Turn;
		_turn = turn;
		for (size_t i = 0; i < _turnHooks.size(); ++i)
		{
			auto& hook = _turnHooks[i];
			if (!hook.active || turn % hook.every != 0)
			{
				continue;
			}
			lua_rawgeti(_state, LUA_REGISTRYINDEX, hook.function);
			lua_pushinteger(_state, static_cast<lua_Integer>(turn));
			++ran;
			if (!Call(1))
			{
				hook.active = false;
				Log("its turn hook " + std::to_string(i + 1) + " is stopped for the rest of the game");
			}
		}
		_phase = Phase::Idle;
		return ran;
	}

	[[nodiscard]] bool WantsEvent(int event, const char* kind) const
	{
		return std::ranges::any_of(_eventHooks, [event, kind](const EventHook& hook) {
			return hook.active && hook.event == event && (event == k_ModSdkEventDay || (kind != nullptr && hook.kind == kind));
		});
	}

	int Event(int event, const char* kind, uint32_t thing, int64_t value, const char* why)
	{
		int ran = 0;
		_phase = Phase::Turn;
		for (size_t i = 0; i < _eventHooks.size(); ++i)
		{
			auto& hook = _eventHooks[i];
			if (!hook.active || hook.event != event || (event != k_ModSdkEventDay && (kind == nullptr || hook.kind != kind)))
			{
				continue;
			}
			lua_rawgeti(_state, LUA_REGISTRYINDEX, hook.function);
			int arguments = 1;
			if (event == k_ModSdkEventDay)
			{
				lua_pushinteger(_state, static_cast<lua_Integer>(value));
			}
			else if (event == k_ModSdkEventAte)
			{
				// the villager, the food it ate, and where
				lua_pushinteger(_state, static_cast<lua_Integer>(thing));
				lua_pushinteger(_state, static_cast<lua_Integer>(value));
				lua_pushstring(_state, why != nullptr ? why : "held");
				arguments = 3;
			}
			else if (event == k_ModSdkEventBuilt)
			{
				// the building, and its variant's id
				lua_pushinteger(_state, static_cast<lua_Integer>(thing));
				lua_pushstring(_state, why != nullptr ? why : "");
				arguments = 2;
			}
			else if (event == k_ModSdkEventArrived || event == k_ModSdkEventLost)
			{
				// the thing the mod sent, and the turn; a loss's why too ("gone", "interrupted")
				lua_pushinteger(_state, static_cast<lua_Integer>(thing));
				lua_pushinteger(_state, static_cast<lua_Integer>(value));
				arguments = 2;
				if (event == k_ModSdkEventLost)
				{
					lua_pushstring(_state, why != nullptr ? why : "gone");
					arguments = 3;
				}
			}
			else
			{
				lua_pushinteger(_state, static_cast<lua_Integer>(thing));
				lua_pushstring(_state, kind);
				lua_pushstring(_state, why != nullptr ? why : "play");
				arguments = 3;
			}
			++ran;
			if (!Call(arguments))
			{
				hook.active = false;
				Log("its " + std::string(k_EventNames.at(static_cast<size_t>(event))) + " handler " + std::to_string(i + 1) +
				    " is stopped for the rest of the game");
			}
		}
		_phase = Phase::Idle;
		return ran;
	}

private:
	struct Hook
	{
		int function;
		bool active;
		/// it runs on the turns whose number this divides
		uint32_t every;
	};

	/// A load step (sdk.ui.load_step): its label, its phase (k_ModSdkLoadPhases' index) and its function
	struct LoadStepHook
	{
		std::string label;
		int phase;
		int function;
		bool active;
	};

	/// A handler of one of the game's events (k_ModSdkEventMade...), for a thing's of one kind
	struct EventHook
	{
		int event;
		std::string kind;
		int function;
		bool active;
	};
	static constexpr std::array<const char*, 9> k_EventNames = {"made",   "gone",  "day", "arrived", "lost",
	                                                            "decide", "built", "ate", "modify"};

	/// A number or a string key of a table, as the sorted traversal orders them: numbers first, in their order, then
	/// strings in byte order
	struct TableKey
	{
		enum class Kind
		{
			Integer,
			Float,
			Text,
		};
		Kind kind {Kind::Integer};
		lua_Integer integer {0};
		lua_Number number {0};
		std::string text;

		[[nodiscard]] bool IsNumber() const { return kind != Kind::Text; }
		[[nodiscard]] lua_Number AsNumber() const { return kind == Kind::Integer ? static_cast<lua_Number>(integer) : number; }
		friend bool operator<(const TableKey& a, const TableKey& b)
		{
			if (a.IsNumber() != b.IsNumber())
			{
				return a.IsNumber();
			}
			if (!a.IsNumber())
			{
				return a.text < b.text;
			}
			if (a.kind == Kind::Integer && b.kind == Kind::Integer)
			{
				return a.integer < b.integer;
			}
			if (a.AsNumber() != b.AsNumber())
			{
				return a.AsNumber() < b.AsNumber();
			}
			return a.kind == Kind::Integer && b.kind == Kind::Float;
		}
	};

	static ScriptMod& Self(lua_State* state) { return **static_cast<ScriptMod**>(lua_getextraspace(state)); }

	void Log(const std::string& line) const
	{
		if (_host->log != nullptr)
		{
			_host->log(_host->context, _id.c_str(), line.c_str());
		}
	}

	/// Logs the error on the top of the stack, and takes it off
	void LogError()
	{
		const char* message = lua_tostring(_state, -1);
		Log(std::string("error: ") + (message != nullptr ? message : "(an error that is not a string)"));
		lua_pop(_state, 1);
	}

public:
	/// The decision hooks for a thing of `kind`, in order, until one chooses (Decide)
	bool Decide(const char* kind, uint32_t thing, ModSdkChoice& choice)
	{
		// never into a mod already running (a game decision its own call caused)
		if (_running || kind == nullptr)
		{
			return false;
		}
		const auto before = _phase;
		_phase = Phase::Turn;
		bool chosen = false;
		for (size_t i = 0; i < _eventHooks.size() && !chosen; ++i)
		{
			auto& hook = _eventHooks[i];
			if (!hook.active || hook.event != k_ModSdkEventDecide || hook.kind != kind)
			{
				continue;
			}
			lua_rawgeti(_state, LUA_REGISTRYINDEX, hook.function);
			lua_pushinteger(_state, static_cast<lua_Integer>(thing));
			if (!Call(1, 1))
			{
				hook.active = false;
				Log("its decide handler " + std::to_string(i + 1) + " is stopped for the rest of the game");
				continue;
			}
			chosen = ReadChoice(choice);
			lua_pop(_state, 1);
		}
		_phase = before;
		return chosen;
	}

	/// The modifier hooks of a point for a thing, in order, each given the value the last gave (Modify)
	bool Modify(const char* point, uint32_t thing, int64_t& value)
	{
		// never into a mod already running (a game step its own call caused)
		if (_running || point == nullptr)
		{
			return false;
		}
		const auto before = _phase;
		_phase = Phase::Turn;
		bool given = false;
		for (size_t i = 0; i < _eventHooks.size(); ++i)
		{
			auto& hook = _eventHooks[i];
			if (!hook.active || hook.event != k_ModSdkEventModify || hook.kind != point)
			{
				continue;
			}
			lua_rawgeti(_state, LUA_REGISTRYINDEX, hook.function);
			lua_pushinteger(_state, static_cast<lua_Integer>(thing));
			lua_pushinteger(_state, static_cast<lua_Integer>(value));
			if (!Call(2, 1))
			{
				hook.active = false;
				Log("its modify handler " + std::to_string(i + 1) + " is stopped for the rest of the game");
				continue;
			}
			if (lua_isinteger(_state, -1) != 0)
			{
				value = lua_tointeger(_state, -1);
				given = true;
			}
			else if (!lua_isnil(_state, -1))
			{
				Log(std::string("sdk.on.modify(") + point + "): a value is a whole number, or nil to leave it");
			}
			lua_pop(_state, 1);
		}
		_phase = before;
		return given;
	}

private:
	/// The choice a decision hook gave, on the top of the stack: false for nil, or for what is no choice (said)
	bool ReadChoice(ModSdkChoice& choice)
	{
		if (lua_isnil(_state, -1))
		{
			return false;
		}
		if (lua_type(_state, -1) == LUA_TTABLE)
		{
			if (lua_getfield(_state, -1, "job") == LUA_TSTRING)
			{
				const std::string job = lua_tostring(_state, -1);
				lua_pop(_state, 1);
				for (uint32_t j = 0; j < k_ModSdkJobsGiven; ++j)
				{
					if (job == k_ModSdkJobs.at(j))
					{
						choice = {.kind = k_ModSdkChoiceJob, .job = j, .x = 0, .z = 0};
						return true;
					}
				}
			}
			else
			{
				lua_pop(_state, 1);
			}
			if (lua_getfield(_state, -1, "go") == LUA_TTABLE)
			{
				lua_rawgeti(_state, -1, 1);
				lua_rawgeti(_state, -2, 2);
				const bool place = lua_isinteger(_state, -2) != 0 && lua_isinteger(_state, -1) != 0;
				choice = {.kind = k_ModSdkChoiceGo,
				          .job = 0,
				          .x = place ? lua_tointeger(_state, -2) : 0,
				          .z = place ? lua_tointeger(_state, -1) : 0};
				lua_pop(_state, 3);
				if (place)
				{
					return true;
				}
			}
			else
			{
				lua_pop(_state, 1);
			}
		}
		Log("sdk.on.decide: a choice is nil, { job = <a job> } or { go = { x, z } }: the game decides");
		return false;
	}

	/// Calls the function below its arguments, with a fresh instruction budget, leaving `results` results on the stack;
	/// false, with the error logged and nothing left, when it fails
	bool Call(int arguments, int results)
	{
		_instructions = k_InstructionBudget;
		_spent = false;
		const bool wasRunning = std::exchange(_running, true);
		const auto started = std::chrono::steady_clock::now();
		const bool ran = lua_pcall(_state, arguments, results, 0) == LUA_OK;
		// the host's own count of the time the mod's scripts take; never given to Lua (no clock in the sandbox)
		if (!wasRunning)
		{
			_turnMicros += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - started).count();
		}
		_running = wasRunning;
		if (!ran)
		{
			LogError();
		}
		const bool spent = std::exchange(_spent, false);
		lua_sethook(_state, &CountHook, LUA_MASKCOUNT, k_HookStride);
		if (spent && ran)
		{
			Log("error: the instruction budget of one call is spent");
			lua_pop(_state, results);
		}
		return ran && !spent;
	}

	/// Calls the function below its arguments, with a fresh instruction budget; false, with the error logged, when it
	/// fails
	bool Call(int arguments)
	{
		_instructions = k_InstructionBudget;
		_spent = false;
		const bool wasRunning = std::exchange(_running, true);
		const auto started = std::chrono::steady_clock::now();
		const bool ran = lua_pcall(_state, arguments, 0, 0) == LUA_OK;
		// the host's own count of the time the mod's scripts take; never given to Lua (no clock in the sandbox)
		if (!wasRunning)
		{
			_turnMicros += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - started).count();
		}
		_running = wasRunning;
		if (!ran)
		{
			LogError();
		}
		// a call that spent its budget fails even when a pcall inside it caught the error: the hook went on raising it
		// on every instruction until the call returned
		const bool spent = std::exchange(_spent, false);
		lua_sethook(_state, &CountHook, LUA_MASKCOUNT, k_HookStride);
		if (spent && ran)
		{
			Log("error: the instruction budget of one call is spent");
		}
		return ran && !spent;
	}

	/// Lua's allocator: the state's bytes are counted, and a growth past the cap is refused, so Lua raises its
	/// out-of-memory error
	static void* Allocate(void* context, void* block, size_t oldSize, size_t newSize)
	{
		auto& mod = *static_cast<ScriptMod*>(context);
		// with no block, oldSize tells the kind of object, not a size
		const size_t held = block != nullptr ? oldSize : 0;
		if (newSize == 0)
		{
			std::free(block); // NOLINT(cppcoreguidelines-no-malloc): Lua's allocator contract is realloc and free
			mod._memory -= held;
			return nullptr;
		}
		if (newSize > held && mod._memory - held + newSize > k_MemoryCap)
		{
			return nullptr;
		}
		void* grown = std::realloc(block, newSize); // NOLINT(cppcoreguidelines-no-malloc)
		if (grown != nullptr)
		{
			mod._memory = mod._memory - held + newSize;
		}
		return grown;
	}

	/// The budget, checked every k_HookStride instructions. Once it is spent, the call is dead: the hook is called on
	/// every instruction and raises the error each time, so that a pcall or a coroutine catching it cannot go on, until
	/// the call returns (Call)
	static void CountHook(lua_State* state, lua_Debug* /*debug*/)
	{
		auto& mod = Self(state);
		if (mod._spent)
		{
			luaL_error(state, "the instruction budget of one call is spent");
			return;
		}
		const int counted = lua_gethookcount(state);
		if (counted != k_HookStride)
		{
			// a coroutine left at one instruction by a dead call counts as every thread does again
			lua_sethook(state, &CountHook, LUA_MASKCOUNT, k_HookStride);
		}
		mod._instructions -= counted;
		if (mod._instructions < 0)
		{
			mod._spent = true;
			lua_sethook(state, &CountHook, LUA_MASKCOUNT, 1);
			luaL_error(state, "the instruction budget of one call is spent");
		}
	}

	/// The sandbox, made in a protected call: only the libraries that compute the same on every machine, without what
	/// reaches files, the clock, the system, the collector or addresses, and the mod's own functions
	static int Sandbox(lua_State* state)
	{
		constexpr std::array<std::pair<const char*, lua_CFunction>, 6> k_Libraries = {{
		    {LUA_GNAME, &luaopen_base},
		    {LUA_STRLIBNAME, &luaopen_string},
		    {LUA_TABLIBNAME, &luaopen_table},
		    {LUA_UTF8LIBNAME, &luaopen_utf8},
		    {LUA_COLIBNAME, &luaopen_coroutine},
		    {LUA_MATHLIBNAME, &luaopen_math},
		}};
		for (const auto& [name, open] : k_Libraries)
		{
			luaL_requiref(state, name, open, 1);
			lua_pop(state, 1);
		}
		for (const char* name : {"dofile", "loadfile", "load", "collectgarbage", "warn"})
		{
			lua_pushnil(state);
			lua_setglobal(state, name);
		}
		lua_getglobal(state, LUA_STRLIBNAME);
		lua_pushnil(state);
		lua_setfield(state, -2, "dump");
		lua_getfield(state, -1, "format");
		lua_pushcclosure(state, &Format, 1);
		lua_setfield(state, -2, "format");
		lua_getfield(state, -1, "rep");
		lua_pushcclosure(state, &Rep, 1);
		lua_setfield(state, -2, "rep");
		for (const char* name : {"find", "match", "gmatch", "gsub"})
		{
			lua_getfield(state, -1, name);
			lua_pushcclosure(state, &Pattern, 1);
			lua_setfield(state, -2, name);
		}
		lua_pop(state, 1);
		lua_getglobal(state, LUA_TABLIBNAME);
		lua_getfield(state, -1, "sort");
		lua_pushcclosure(state, &Sort, 1);
		lua_setfield(state, -2, "sort");
		lua_pop(state, 1);
		lua_getglobal(state, LUA_MATHLIBNAME);
		for (const char* name : {"random", "randomseed", "sin", "cos", "tan", "asin", "acos", "atan", "exp", "log"})
		{
			lua_pushnil(state);
			lua_setfield(state, -2, name);
		}
		lua_pop(state, 1);
		lua_register(state, "pairs", &Pairs);
		lua_register(state, "next", &Next);
		lua_register(state, "tostring", &ToString);
		lua_register(state, "print", &Print);
		lua_register(state, "require", &Require);
		// the data table
		lua_newtable(state);
		lua_setfield(state, LUA_REGISTRYINDEX, k_CopyKey);
		lua_newtable(state);
		for (const char* table : k_DataTables)
		{
			lua_newtable(state);
			lua_newtable(state);
			lua_pushstring(state, table);
			lua_pushcclosure(state, &DataTableIndex, 1);
			lua_setfield(state, -2, "__index");
			lua_pushstring(state, table);
			lua_pushcclosure(state, &DataTableNewIndex, 1);
			lua_setfield(state, -2, "__newindex");
			lua_setmetatable(state, -2);
			lua_setfield(state, -2, table);
		}
		lua_pushcfunction(state, &DataCopy);
		lua_setfield(state, -2, "copy");
		lua_setglobal(state, "data");
		lua_getglobal(state, "setmetatable");
		lua_pushcclosure(state, &SetMetatable, 1);
		lua_setglobal(state, "setmetatable");
		lua_newtable(state);
		lua_setfield(state, LUA_REGISTRYINDEX, k_LoadedKey);

		lua_newtable(state);
		lua_pushstring(state, Self(state)._id.c_str());
		lua_setfield(state, -2, "id");
		lua_pushinteger(state, k_ModSdkApiLevel);
		lua_setfield(state, -2, "api");
		lua_pushcfunction(state, &CurrentTurn);
		lua_setfield(state, -2, "turn");
		lua_newtable(state);
		lua_pushcfunction(state, &OnTurn);
		lua_setfield(state, -2, "turn");
		lua_pushcfunction(state, &OnNthTurn);
		lua_setfield(state, -2, "nth_turn");
		lua_pushcfunction(state, &OnMade);
		lua_setfield(state, -2, "made");
		lua_pushcfunction(state, &OnGone);
		lua_setfield(state, -2, "gone");
		lua_pushcfunction(state, &OnDay);
		lua_setfield(state, -2, "day");
		lua_pushcfunction(state, &OnDecide);
		lua_setfield(state, -2, "decide");
		lua_pushcfunction(state, &OnArrived);
		lua_setfield(state, -2, "arrived");
		lua_pushcfunction(state, &OnLost);
		lua_setfield(state, -2, "lost");
		lua_pushcfunction(state, &OnBuilt);
		lua_setfield(state, -2, "built");
		lua_pushcfunction(state, &OnAte);
		lua_setfield(state, -2, "ate");
		lua_pushcfunction(state, &OnModify);
		lua_setfield(state, -2, "modify");
		lua_setfield(state, -2, "on");
		lua_newtable(state);
		lua_pushcfunction(state, &RandomGame);
		lua_setfield(state, -2, "game");
		lua_pushcfunction(state, &RandomLocal);
		lua_setfield(state, -2, "local_stream");
		lua_pushcfunction(state, &RandomHash);
		lua_setfield(state, -2, "hash");
		lua_setfield(state, -2, "random");
		lua_newtable(state);
		lua_pushcfunction(state, &ReplaceMesh);
		lua_setfield(state, -2, "replace_mesh");
		lua_pushcfunction(state, &DefinePlant);
		lua_setfield(state, -2, "plant");
		lua_pushcfunction(state, &DefineCritter);
		lua_setfield(state, -2, "critter");
		lua_pushcfunction(state, &DefineAmbience);
		lua_setfield(state, -2, "ambience");
		lua_pushstring(state, "retexture");
		lua_pushcclosure(state, &DefineRole, 1);
		lua_setfield(state, -2, "retexture");
		lua_pushstring(state, "display");
		lua_pushcclosure(state, &DefineRole, 1);
		lua_setfield(state, -2, "display");
		lua_pushcfunction(state, &DefineGroundWords);
		lua_setfield(state, -2, "ground_words");
		lua_pushcfunction(state, &BuildingLook);
		lua_setfield(state, -2, "building_look");
		lua_pushcfunction(state, &DefineComponent);
		lua_setfield(state, -2, "component");
		lua_setfield(state, -2, "define");
		lua_newtable(state);
		lua_newtable(state);
		lua_pushvalue(state, -1);
		lua_setfield(state, LUA_REGISTRYINDEX, k_RecordKey);
		lua_setfield(state, -2, "record");
		lua_pushcfunction(state, &StateGet);
		lua_setfield(state, -2, "get");
		lua_pushcfunction(state, &StateSet);
		lua_setfield(state, -2, "set");
		lua_pushcfunction(state, &StateRemove);
		lua_setfield(state, -2, "remove");
		lua_setfield(state, -2, "state");
		lua_newtable(state);
		lua_pushcfunction(state, &SettingsGet);
		lua_setfield(state, -2, "get");
		lua_setfield(state, -2, "settings");
		lua_newtable(state);
		lua_pushcfunction(state, &TextGet);
		lua_setfield(state, -2, "get");
		lua_setfield(state, -2, "text");
		lua_newtable(state);
		lua_pushcfunction(state, &AssetsFiles);
		lua_setfield(state, -2, "files");
		lua_setfield(state, -2, "assets");
		lua_newtable(state);
		lua_pushcfunction(state, &WorldTowns);
		lua_setfield(state, -2, "towns");
		lua_pushcfunction(state, &WorldMake);
		lua_setfield(state, -2, "make");
		lua_pushcfunction(state, &WorldMakeFlock);
		lua_setfield(state, -2, "make_flock");
		lua_pushcfunction(state, &WorldBuild);
		lua_setfield(state, -2, "build");
		lua_pushcfunction(state, &WorldBuildingOf);
		lua_setfield(state, -2, "building_of");
		lua_pushcfunction(state, &WorldJoinFlock);
		lua_setfield(state, -2, "join_flock");
		lua_pushcfunction(state, &WorldLand);
		lua_setfield(state, -2, "land");
		lua_pushcfunction(state, &WorldSize);
		lua_setfield(state, -2, "size");
		lua_pushcfunction(state, &WorldLands);
		lua_setfield(state, -2, "lands");
		lua_pushcfunction(state, &WorldWords);
		lua_setfield(state, -2, "words");
		lua_pushcfunction(state, &WorldKindOf);
		lua_setfield(state, -2, "kind_of");
		lua_pushcfunction(state, &WorldFlockOf);
		lua_setfield(state, -2, "flock_of");
		lua_pushcfunction(state, &WorldPlaceOf);
		lua_setfield(state, -2, "place_of");
		lua_pushcfunction(state, &WorldGround);
		lua_setfield(state, -2, "ground");
		lua_pushcfunction(state, &WorldRead);
		lua_setfield(state, -2, "read");
		lua_pushcfunction(state, &WorldStores);
		lua_setfield(state, -2, "stores");
		lua_pushcfunction(state, &WorldChangeStores);
		lua_setfield(state, -2, "change_stores");
		lua_pushcfunction(state, &WorldMoveStores);
		lua_setfield(state, -2, "move_stores");
		lua_pushcfunction(state, &WorldSend);
		lua_setfield(state, -2, "send");
		lua_pushcfunction(state, &WorldRelease);
		lua_setfield(state, -2, "release");
		lua_pushcfunction(state, &WorldSetDrawnDepth);
		lua_setfield(state, -2, "set_drawn_depth");
		lua_pushcfunction(state, &WorldRemove);
		lua_setfield(state, -2, "remove");
		lua_pushcfunction(state, &WorldJobOf);
		lua_setfield(state, -2, "job_of");
		lua_pushcfunction(state, &WorldSetOwner);
		lua_setfield(state, -2, "set_owner");
		lua_pushcfunction(state, &WorldOwnerOf);
		lua_setfield(state, -2, "owner_of");
		lua_pushcfunction(state, &WorldOwnedBy);
		lua_setfield(state, -2, "owned_by");
		lua_pushcfunction(state, &WorldFlockMembers);
		lua_setfield(state, -2, "flock_members");
		lua_pushcfunction(state, &WorldResidentsOf);
		lua_setfield(state, -2, "residents_of");
		lua_pushcfunction(state, &WorldWorkersOf);
		lua_setfield(state, -2, "workers_of");
		lua_pushcfunction(state, &WorldHomeOf);
		lua_setfield(state, -2, "home_of");
		lua_pushcfunction(state, &WorldMakeObject);
		lua_setfield(state, -2, "make_object");
		lua_pushcfunction(state, &WorldAttach);
		lua_setfield(state, -2, "attach");
		lua_pushcfunction(state, &WorldDetach);
		lua_setfield(state, -2, "detach");
		lua_pushcfunction(state, &WorldSetJob);
		lua_setfield(state, -2, "set_job");
		lua_setfield(state, -2, "world");
		lua_newtable(state);
		lua_pushcfunction(state, &UiInfo);
		lua_setfield(state, -2, "info");
		lua_pushcfunction(state, &UiThingInfo);
		lua_setfield(state, -2, "thing_info");
		lua_pushcfunction(state, &UiLoadStep);
		lua_setfield(state, -2, "load_step");
		lua_setfield(state, -2, "ui");
		lua_newtable(state);
		lua_pushcfunction(state, &ModelSetSlot);
		lua_setfield(state, -2, "set_slot");
		lua_pushcfunction(state, &ModelSetMaterial);
		lua_setfield(state, -2, "set_material");
		lua_setfield(state, -2, "model");
		lua_setglobal(state, "sdk");
		return 0;
	}

	static std::vector<TableKey> SortedKeys(lua_State* state, int table)
	{
		std::vector<TableKey> keys;
		lua_pushnil(state);
		while (lua_next(state, table) != 0)
		{
			lua_pop(state, 1);
			TableKey key;
			if (lua_type(state, -1) == LUA_TNUMBER)
			{
				if (lua_isinteger(state, -1) != 0)
				{
					key.integer = lua_tointeger(state, -1);
				}
				else
				{
					key.kind = TableKey::Kind::Float;
					key.number = lua_tonumber(state, -1);
				}
			}
			else if (lua_type(state, -1) == LUA_TSTRING)
			{
				size_t size = 0;
				const char* text = lua_tolstring(state, -1, &size);
				key.kind = TableKey::Kind::Text;
				key.text.assign(text, size);
			}
			else
			{
				luaL_error(state,
				           "pairs and next walk only number and string keys, in their order; this table has a key of "
				           "type %s",
				           luaL_typename(state, -1));
			}
			keys.push_back(std::move(key));
		}
		std::ranges::sort(keys, [](const TableKey& a, const TableKey& b) { return a < b; });
		return keys;
	}

	static void PushKey(lua_State* state, const TableKey& key)
	{
		switch (key.kind)
		{
		case TableKey::Kind::Integer:
			lua_pushinteger(state, key.integer);
			break;
		case TableKey::Kind::Float:
			lua_pushnumber(state, key.number);
			break;
		case TableKey::Kind::Text:
			lua_pushlstring(state, key.text.data(), key.text.size());
			break;
		}
	}

	/// The sorted traversal's step: its upvalues are the sorted keys and the place reached
	static int PairsStep(lua_State* state)
	{
		const lua_Integer place = lua_tointeger(state, lua_upvalueindex(2)) + 1;
		lua_pushinteger(state, place);
		lua_replace(state, lua_upvalueindex(2));
		if (lua_rawgeti(state, lua_upvalueindex(1), place) == LUA_TNIL)
		{
			return 1;
		}
		lua_pushvalue(state, -1);
		lua_rawget(state, 1);
		return 2;
	}

	/// pairs, walking a table's keys in their sorted order; a table's own __pairs is still honoured
	static int Pairs(lua_State* state)
	{
		if (luaL_getmetafield(state, 1, "__pairs") != LUA_TNIL)
		{
			lua_pushvalue(state, 1);
			lua_call(state, 1, 3);
			return 3;
		}
		luaL_checktype(state, 1, LUA_TTABLE);
		const auto keys = SortedKeys(state, 1);
		lua_createtable(state, static_cast<int>(keys.size()), 0);
		for (size_t i = 0; i < keys.size(); ++i)
		{
			PushKey(state, keys[i]);
			lua_rawseti(state, -2, static_cast<lua_Integer>(i + 1));
		}
		lua_pushinteger(state, 0);
		lua_pushcclosure(state, &PairsStep, 2);
		lua_pushvalue(state, 1);
		lua_pushnil(state);
		return 3;
	}

	/// next, in the sorted order
	static int Next(lua_State* state)
	{
		luaL_checktype(state, 1, LUA_TTABLE);
		lua_settop(state, 2);
		const auto keys = SortedKeys(state, 1);
		size_t place = 0;
		if (!lua_isnil(state, 2))
		{
			const auto found = std::ranges::find_if(keys, [state](const TableKey& key) {
				PushKey(state, key);
				const bool same = lua_rawequal(state, -1, 2) != 0;
				lua_pop(state, 1);
				return same;
			});
			if (found == keys.end())
			{
				return luaL_error(state, "next: the key given is not in the table");
			}
			place = static_cast<size_t>(std::distance(keys.begin(), found)) + 1;
		}
		if (place >= keys.size())
		{
			lua_pushnil(state);
			return 1;
		}
		PushKey(state, keys[place]);
		lua_pushvalue(state, -1);
		lua_rawget(state, 1);
		return 2;
	}

	/// The text of a value, as tostring gives it, without an address: a table, function, thread or userdata gives its
	/// __tostring, else its __name, else its type
	static void PushText(lua_State* state, int index)
	{
		index = lua_absindex(state, index);
		if (luaL_callmeta(state, index, "__tostring") != 0)
		{
			if (lua_isstring(state, -1) == 0)
			{
				luaL_error(state, "'__tostring' must return a string");
			}
			return;
		}
		switch (lua_type(state, index))
		{
		case LUA_TNIL:
		case LUA_TBOOLEAN:
		case LUA_TNUMBER:
		case LUA_TSTRING:
			luaL_tolstring(state, index, nullptr);
			return;
		default:
			break;
		}
		const int name = luaL_getmetafield(state, index, "__name");
		if (name == LUA_TSTRING)
		{
			return;
		}
		if (name != LUA_TNIL)
		{
			lua_pop(state, 1);
		}
		lua_pushstring(state, luaL_typename(state, index));
	}

	static int ToString(lua_State* state)
	{
		luaL_checkany(state, 1);
		PushText(state, 1);
		return 1;
	}

	/// print, into the game's log with the mod's id
	static int Print(lua_State* state)
	{
		const int count = lua_gettop(state);
		std::string line;
		for (int i = 1; i <= count; ++i)
		{
			PushText(state, i);
			size_t size = 0;
			const char* text = lua_tolstring(state, -1, &size);
			if (i > 1)
			{
				line += '\t';
			}
			line.append(text, size);
			lua_pop(state, 1);
		}
		Self(state).Log(line);
		return 0;
	}

	/// string.format, refusing %p; the library's own is its upvalue
	static int Format(lua_State* state)
	{
		size_t size = 0;
		const char* format = luaL_checklstring(state, 1, &size);
		if (FormatHasPointer({format, size}))
		{
			return luaL_error(state, "string.format: %%p would show an address, which is not the same on every machine");
		}
		// a table, function, thread or userdata given for a %s shows as tostring shows it, without an address
		for (int i = 2; i <= lua_gettop(state); ++i)
		{
			const int type = lua_type(state, i);
			if (type == LUA_TTABLE || type == LUA_TFUNCTION || type == LUA_TTHREAD || type == LUA_TUSERDATA ||
			    type == LUA_TLIGHTUSERDATA)
			{
				PushText(state, i);
				lua_replace(state, i);
			}
		}
		lua_pushvalue(state, lua_upvalueindex(1));
		lua_insert(state, 1);
		lua_call(state, lua_gettop(state) - 1, 1);
		return 1;
	}

	/// Calls the library's own function, the upvalue, with the arguments given
	static int CallOriginal(lua_State* state)
	{
		lua_pushvalue(state, lua_upvalueindex(1));
		lua_insert(state, 1);
		lua_call(state, lua_gettop(state) - 1, LUA_MULTRET);
		return lua_gettop(state);
	}

	/// string.rep, refusing a result longer than k_MostRepeated
	static int Rep(lua_State* state)
	{
		size_t length = 0;
		luaL_checklstring(state, 1, &length);
		const lua_Integer count = luaL_checkinteger(state, 2);
		size_t separator = 0;
		if (!lua_isnoneornil(state, 3))
		{
			luaL_checklstring(state, 3, &separator);
		}
		const auto each = static_cast<double>(length + separator);
		if (count > 0 && each * static_cast<double>(count) > static_cast<double>(k_MostRepeated))
		{
			return luaL_error(state, "string.rep: the result would be longer than %d bytes", static_cast<int>(k_MostRepeated));
		}
		return CallOriginal(state);
	}

	/// string.find, match, gmatch and gsub, refusing a subject longer than k_MostSubject or a pattern longer than
	/// k_MostPattern, so that a pattern's backtracking stays small
	static int Pattern(lua_State* state)
	{
		size_t subject = 0;
		size_t pattern = 0;
		luaL_checklstring(state, 1, &subject);
		luaL_checklstring(state, 2, &pattern);
		if (subject > k_MostSubject)
		{
			return luaL_error(state, "string patterns take a text of at most %d bytes", static_cast<int>(k_MostSubject));
		}
		if (pattern > k_MostPattern)
		{
			return luaL_error(state, "string patterns are at most %d bytes long", static_cast<int>(k_MostPattern));
		}
		return CallOriginal(state);
	}

	/// table.sort, refusing more than k_MostSorted items
	static int Sort(lua_State* state)
	{
		luaL_checktype(state, 1, LUA_TTABLE);
		if (luaL_len(state, 1) > k_MostSorted)
		{
			return luaL_error(state, "table.sort sorts at most %d items", static_cast<int>(k_MostSorted));
		}
		return CallOriginal(state);
	}

	/// setmetatable, refusing a metatable with __gc or __mode; the library's own is its upvalue. The table is given a
	/// copy of the metatable as it is now, so that a __mode or __gc written into it later never reaches the table (the
	/// collector reads __mode at every collection: a weak table's contents would follow its timing); getmetatable
	/// gives the mod's own back (the copy's __metatable, unless the mod's has one)
	static int SetMetatable(lua_State* state)
	{
		lua_settop(state, 2);
		if (lua_type(state, 2) == LUA_TTABLE)
		{
			for (const char* field : {"__gc", "__mode"})
			{
				lua_pushstring(state, field);
				const bool has = lua_rawget(state, 2) != LUA_TNIL;
				lua_pop(state, 1);
				if (has)
				{
					return luaL_error(state, "setmetatable: %s is left out of the sandbox", field);
				}
			}
			lua_newtable(state);
			lua_pushnil(state);
			while (lua_next(state, 2) != 0)
			{
				lua_pushvalue(state, -2);
				lua_insert(state, -2);
				lua_rawset(state, 3);
			}
			lua_pushstring(state, "__metatable");
			if (lua_rawget(state, 3) == LUA_TNIL)
			{
				lua_pop(state, 1);
				lua_pushstring(state, "__metatable");
				lua_pushvalue(state, 2);
				lua_rawset(state, 3);
			}
			else
			{
				lua_pop(state, 1);
			}
			lua_replace(state, 2);
		}
		lua_pushvalue(state, lua_upvalueindex(1));
		lua_insert(state, 1);
		lua_call(state, lua_gettop(state) - 1, 1);
		return 1;
	}

	/// require(name): a module of the mod's own scripts/ folder (`a.b` is scripts/a/b.lua, or scripts/a/b/init.lua for a
	/// folder), or of a mod it requires (`serapeum_library.settings` is the scripts/settings module of the Serapeum Library). A
	/// required mod's module runs in this mod's own state, its own copy: nothing is shared between mods' states. First required
	/// only while the mod loads (once loaded, any time); each module runs once, its result kept
	static int Require(lua_State* state)
	{
		auto& mod = Self(state);
		const std::string name = luaL_checkstring(state, 1);
		if (!IsModuleName(name))
		{
			return luaL_error(state,
			                  "require: \"%s\" is not a module's name (lower case letters, digits and _, joined by dots)",
			                  name.c_str());
		}
		// the module's mod: a required mod when its first part is one's id, the mod itself when it is its own id
		// (`serapeum_library.names` in the library's own state), else this mod; kept by one name either way
		const auto dot = name.find('.');
		const std::string first = name.substr(0, dot);
		const bool own = dot != std::string::npos && first == mod._id;
		const bool other = dot != std::string::npos && !own && mod.Requires(first);
		const std::string owner = other ? first : mod._id;
		const std::string inOwner = other || own ? name.substr(dot + 1) : name;
		const std::string key = other ? name : inOwner;
		lua_settop(state, 1);
		lua_getfield(state, LUA_REGISTRYINDEX, k_LoadedKey);
		if (lua_getfield(state, 2, key.c_str()) != LUA_TNIL)
		{
			return 1;
		}
		lua_pop(state, 1);
		if (mod._phase != Phase::Settings && mod._phase != Phase::Data && mod._phase != Phase::Control)
		{
			return luaL_error(state, "require: a module is first required while the mod loads (%s)", name.c_str());
		}
		const auto ownerFolder = other ? mod._folder.parent_path() / first : mod._folder;
		std::string file = ModuleFile(inOwner);
		auto source = ReadText(ownerFolder / file);
		if (!source.has_value())
		{
			file = ModuleFolderFile(inOwner);
			source = ReadText(ownerFolder / file);
		}
		if (!source.has_value())
		{
			return luaL_error(state, "require: %s:%s cannot be read (nor %s)", owner.c_str(), ModuleFile(inOwner).c_str(),
			                  file.c_str());
		}
		if (const auto line = FirstPowerOperator(*source); line.has_value())
		{
			return luaL_error(state, "require: %s:%d uses the ^ operator, which is left out of the sandbox", file.c_str(),
			                  *line);
		}
		const std::string chunk = "@" + owner + ":" + file;
		if (luaL_loadbufferx(state, source->data(), source->size(), chunk.c_str(), "t") != LUA_OK)
		{
			return lua_error(state);
		}
		lua_pushvalue(state, 1);
		lua_call(state, 1, 1);
		if (lua_isnil(state, -1))
		{
			lua_pop(state, 1);
			lua_pushboolean(state, 1);
		}
		lua_pushvalue(state, -1);
		lua_setfield(state, 2, key.c_str());
		return 1;
	}

	/// sdk.turn(): the turn's number in the turn, nil at other times
	static int CurrentTurn(lua_State* state)
	{
		const auto& mod = Self(state);
		if (mod._phase == Phase::Turn)
		{
			lua_pushinteger(state, static_cast<lua_Integer>(mod._turn));
		}
		else
		{
			lua_pushnil(state);
		}
		return 1;
	}

	/// sdk.on.turn(fn): fn runs at the mods' step of each game turn, given the turn's number
	/// sdk.ui.load_step(label, fn[, { phase = "start" | "land" | "camera" }]): fn runs behind the game's loading screen at
	/// that phase ("land" by default), called again and again with its progress table ({ done, total }, which it may set
	/// for the screen's count) until it gives true. Registered in the control stage
	static int UiLoadStep(lua_State* state)
	{
		auto& mod = Self(state);
		const std::string label = luaL_checkstring(state, 1);
		luaL_checktype(state, 2, LUA_TFUNCTION);
		if (mod._phase != Phase::Control)
		{
			return luaL_error(state, "sdk.ui.load_step: load steps are registered only in the control stage (control.lua)");
		}
		int phase = 1;
		if (lua_type(state, 3) == LUA_TTABLE)
		{
			lua_getfield(state, 3, "phase");
			if (lua_type(state, -1) == LUA_TSTRING)
			{
				const std::string_view named = lua_tostring(state, -1);
				const auto found = std::ranges::find(k_ModSdkLoadPhases, named);
				if (found == k_ModSdkLoadPhases.end())
				{
					return luaL_error(state, "sdk.ui.load_step: phase %s is not start, land or camera", named.data());
				}
				phase = static_cast<int>(found - k_ModSdkLoadPhases.begin());
			}
			lua_pop(state, 1);
		}
		lua_pushvalue(state, 2);
		mod._loadSteps.push_back(
		    {.label = label, .phase = phase, .function = luaL_ref(state, LUA_REGISTRYINDEX), .active = true});
		return 0;
	}

	static int OnTurn(lua_State* state)
	{
		auto& mod = Self(state);
		luaL_checktype(state, 1, LUA_TFUNCTION);
		if (mod._phase != Phase::Control)
		{
			return luaL_error(state, "sdk.on.turn: hooks are registered only in the control stage (control.lua)");
		}
		lua_settop(state, 1);
		mod._turnHooks.push_back({.function = luaL_ref(state, LUA_REGISTRYINDEX), .active = true, .every = 1});
		return 0;
	}

	/// sdk.on.nth_turn(n, fn): fn runs at the mods' step of every turn whose number n divides, given the turn's number
	static int OnNthTurn(lua_State* state)
	{
		auto& mod = Self(state);
		const lua_Integer every = luaL_checkinteger(state, 1);
		luaL_argcheck(state, every >= 1 && every <= lua_Integer {UINT32_MAX}, 1, "a whole number of turns from 1 is needed");
		luaL_checktype(state, 2, LUA_TFUNCTION);
		if (mod._phase != Phase::Control)
		{
			return luaL_error(state, "sdk.on.nth_turn: hooks are registered only in the control stage (control.lua)");
		}
		lua_settop(state, 2);
		mod._turnHooks.push_back(
		    {.function = luaL_ref(state, LUA_REGISTRYINDEX), .active = true, .every = static_cast<uint32_t>(every)});
		return 0;
	}

	/// sdk.on.made(kind, fn) and sdk.on.gone(kind, fn): fn runs at the mods' step of the turn after a thing of the kind
	/// (one of k_ModSdkEventKinds) was made or went, given the thing, its kind and why (k_ModSdkEventWhy: with its land,
	/// by a saved game's load, or in play)
	static int OnThing(lua_State* state, int event)
	{
		auto& mod = Self(state);
		const std::string where = std::string("sdk.on.") + k_EventNames.at(static_cast<size_t>(event));
		const std::string kind = luaL_checkstring(state, 1);
		luaL_checktype(state, 2, LUA_TFUNCTION);
		if (mod._phase != Phase::Control)
		{
			return luaL_error(state, "%s: hooks are registered only in the control stage (control.lua)", where.c_str());
		}
		if (std::ranges::find_if(k_ModSdkEventKinds, [&kind](const char* known) { return kind == known; }) ==
		    k_ModSdkEventKinds.end())
		{
			return luaL_error(state, "%s: %s is not a kind of thing (animal, villager, abode, tree, creature)", where.c_str(),
			                  kind.c_str());
		}
		lua_settop(state, 2);
		mod._eventHooks.push_back(
		    {.event = event, .kind = kind, .function = luaL_ref(state, LUA_REGISTRYINDEX), .active = true});
		return 0;
	}
	/// sdk.on.arrived(fn) and sdk.on.lost(fn): fn(thing, turn) for a thing this mod sent, as it got there, the turn the
	/// game marked it, or as it went (died or was taken out) while sent; in the control stage
	static int OnSent(lua_State* state, int event)
	{
		auto& mod = Self(state);
		const std::string where = std::string("sdk.on.") + k_EventNames.at(static_cast<size_t>(event));
		luaL_checktype(state, 1, LUA_TFUNCTION);
		if (mod._phase != Phase::Control)
		{
			return luaL_error(state, "%s: hooks are registered only in the control stage (control.lua)", where.c_str());
		}
		lua_settop(state, 1);
		mod._eventHooks.push_back(
		    {.event = event, .kind = mod._id, .function = luaL_ref(state, LUA_REGISTRYINDEX), .active = true});
		return 0;
	}
	static int OnArrived(lua_State* state) { return OnSent(state, k_ModSdkEventArrived); }
	/// sdk.on.built(fn): fn(building, variant) at the mods' step of the turn after a building of a mod's variant is
	/// built whole (made whole, by sdk.world.make or a load, it is not), in the control stage
	/// sdk.on.ate(fn): fn(villager, food, where) at the mods' step of the turn, for each meal a villager ate at the game's
	/// own eating step since the last, in their order: the food eaten as the town counts it, and where ("home", "held",
	/// "worship"). In the control stage
	/// sdk.on.modify(point, fn): fn(thing, value) at the game's own step of that point gives the value the game uses (a
	/// whole number, kept within the point's bounds), or nil to leave it: "hunger" (a villager's, in thousandths of the
	/// game's own rate) or "meal" (the food a villager eats at a meal). Hooks of several mods run in load order, each
	/// given the value the last gave. In the control stage
	static int OnModify(lua_State* state)
	{
		auto& mod = Self(state);
		const std::string point = luaL_checkstring(state, 1);
		luaL_checktype(state, 2, LUA_TFUNCTION);
		if (mod._phase != Phase::Control)
		{
			return luaL_error(state, "sdk.on.modify: hooks are registered only in the control stage (control.lua)");
		}
		if (std::ranges::find(k_ModSdkModifyPoints, point) == k_ModSdkModifyPoints.end())
		{
			return luaL_error(state, "sdk.on.modify: %s is no modifier point (hunger, meal)", point.c_str());
		}
		lua_settop(state, 2);
		mod._eventHooks.push_back(
		    {.event = k_ModSdkEventModify, .kind = point, .function = luaL_ref(state, LUA_REGISTRYINDEX), .active = true});
		return 0;
	}
	static int OnAte(lua_State* state)
	{
		auto& mod = Self(state);
		luaL_checktype(state, 1, LUA_TFUNCTION);
		if (mod._phase != Phase::Control)
		{
			return luaL_error(state, "sdk.on.ate: hooks are registered only in the control stage (control.lua)");
		}
		lua_settop(state, 1);
		mod._eventHooks.push_back(
		    {.event = k_ModSdkEventAte, .kind = "villager", .function = luaL_ref(state, LUA_REGISTRYINDEX), .active = true});
		return 0;
	}
	static int OnBuilt(lua_State* state)
	{
		auto& mod = Self(state);
		luaL_checktype(state, 1, LUA_TFUNCTION);
		if (mod._phase != Phase::Control)
		{
			return luaL_error(state, "sdk.on.built: hooks are registered only in the control stage (control.lua)");
		}
		lua_settop(state, 1);
		mod._eventHooks.push_back(
		    {.event = k_ModSdkEventBuilt, .kind = "abode", .function = luaL_ref(state, LUA_REGISTRYINDEX), .active = true});
		return 0;
	}
	static int OnLost(lua_State* state) { return OnSent(state, k_ModSdkEventLost); }
	static int OnMade(lua_State* state) { return OnThing(state, k_ModSdkEventMade); }
	static int OnGone(lua_State* state) { return OnThing(state, k_ModSdkEventGone); }

	/// sdk.on.day(fn): fn runs at the mods' step of the turn a day began, given the day's number (the first day the
	/// land began on is 0)
	/// sdk.on.decide("villager", fn): fn(villager) at the game's own decision of what the villager does next, in the
	/// turn; it gives nil (the game decides), { job = "farmer" } (the villager given that job, then doing its work) or
	/// { go = { x, z } } (a walk there, x and z in thousandths, after which it decides again). Hooks of several mods run
	/// in load order; the first choice wins (D23). In the control stage
	static int OnDecide(lua_State* state)
	{
		auto& mod = Self(state);
		const std::string kind = luaL_checkstring(state, 1);
		luaL_checktype(state, 2, LUA_TFUNCTION);
		if (mod._phase != Phase::Control)
		{
			return luaL_error(state, "sdk.on.decide: hooks are registered only in the control stage (control.lua)");
		}
		if (kind != "villager")
		{
			return luaL_error(state, "sdk.on.decide: %s is not a kind that decides (villager)", kind.c_str());
		}
		lua_settop(state, 2);
		mod._eventHooks.push_back(
		    {.event = k_ModSdkEventDecide, .kind = kind, .function = luaL_ref(state, LUA_REGISTRYINDEX), .active = true});
		return 0;
	}

	static int OnDay(lua_State* state)
	{
		auto& mod = Self(state);
		luaL_checktype(state, 1, LUA_TFUNCTION);
		if (mod._phase != Phase::Control)
		{
			return luaL_error(state, "sdk.on.day: hooks are registered only in the control stage (control.lua)");
		}
		lua_settop(state, 1);
		mod._eventHooks.push_back(
		    {.event = k_ModSdkEventDay, .kind = {}, .function = luaL_ref(state, LUA_REGISTRYINDEX), .active = true});
		return 0;
	}

	/// A whole number from 0 to the most given, as the first argument
	static uint32_t RandomRange(lua_State* state, lua_Integer most)
	{
		const lua_Integer range = luaL_checkinteger(state, 1);
		luaL_argcheck(state, range >= 0 && range <= most, 1, "a whole number from 0 is needed");
		return static_cast<uint32_t>(range);
	}

	/// sdk.random.game(n): a number from 0 to n - 1 on the game's synchronised stream, in the turn only
	static int RandomGame(lua_State* state)
	{
		const auto& mod = Self(state);
		if (mod._phase != Phase::Turn)
		{
			return luaL_error(state, "sdk.random.game: the game's random numbers are drawn only in the turn");
		}
		const auto range = RandomRange(state, lua_Integer {UINT32_MAX});
		const uint32_t drawn = mod._host->gameRandom != nullptr ? mod._host->gameRandom(mod._host->context, range) : 0;
		lua_pushinteger(state, static_cast<lua_Integer>(drawn));
		return 1;
	}

	/// sdk.random.hash(key, ...): a number from 0 to 1 (1 left out) that depends only on the mod, the land and the keys
	/// (whole numbers or texts), the same on every machine and at every call: what only shows (where a critter flies,
	/// which way a plant leans) draws on it, never on the game's streams. A counter-based hash (splitmix64's finaliser
	/// over the keys' FNV-1a), 53 bits of it
	static int RandomHash(lua_State* state)
	{
		const auto& mod = Self(state);
		const int count = lua_gettop(state);
		if (count == 0)
		{
			return luaL_error(state, "sdk.random.hash: give it a key (whole numbers or texts)");
		}
		uint64_t hash = 0xCBF29CE484222325ULL;
		const auto mix = [&hash](std::string_view bytes) {
			for (const unsigned char c : bytes)
			{
				hash = (hash ^ c) * 0x100000001B3ULL;
			}
			hash = (hash ^ 0xFFU) * 0x100000001B3ULL;
		};
		mix(mod._id);
		mix(std::to_string(mod._host->landNumber != nullptr ? mod._host->landNumber(mod._host->context) : 0));
		for (int i = 1; i <= count; ++i)
		{
			if (lua_type(state, i) == LUA_TSTRING)
			{
				mix(lua_tostring(state, i));
			}
			else if (lua_isinteger(state, i) != 0)
			{
				mix(std::to_string(lua_tointeger(state, i)));
			}
			else
			{
				return luaL_error(state, "sdk.random.hash: key %d is a %s; keys are whole numbers or texts", i,
				                  luaL_typename(state, i));
			}
		}
		uint64_t z = hash + 0x9E3779B97F4A7C15ULL;
		z = (z ^ (z >> 30U)) * 0xBF58476D1CE4E5B9ULL;
		z = (z ^ (z >> 27U)) * 0x94D049BB133111EBULL;
		z ^= z >> 31U;
		lua_pushnumber(state, static_cast<lua_Number>(z >> 11U) / static_cast<lua_Number>(1ULL << 53U));
		return 1;
	}

	/// sdk.random.local_stream(n): a number from 0 to n - 1 on the game's local stream, for what is only shown
	static int RandomLocal(lua_State* state)
	{
		const auto& mod = Self(state);
		const auto range = RandomRange(state, lua_Integer {INT32_MAX});
		const uint32_t drawn = mod._host->localRandom != nullptr ? mod._host->localRandom(mod._host->context, range) : 0;
		lua_pushinteger(state, static_cast<lua_Integer>(drawn));
		return 1;
	}

	/// The names of a list of texts, one a line: a key of the definition, each text a name
	static std::string NamesOf(lua_State* state, int table, const char* key, const char* where)
	{
		std::string names;
		lua_getfield(state, table, key);
		if (lua_isnil(state, -1))
		{
			lua_pop(state, 1);
			return names;
		}
		if (lua_type(state, -1) != LUA_TTABLE)
		{
			luaL_error(state, "%s: %s is a list of names", where, key);
		}
		for (lua_Integer i = 1;; ++i)
		{
			lua_rawgeti(state, -1, i);
			if (lua_isnil(state, -1))
			{
				lua_pop(state, 1);
				break;
			}
			const char* name = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : nullptr;
			if (name == nullptr || !IsFieldName(name))
			{
				luaL_error(state, "%s: %s is a list of names (lower case letters, digits and _)", where, key);
			}
			names += (names.empty() ? "" : "\n") + std::string(name);
			lua_pop(state, 1);
		}
		lua_pop(state, 1);
		return names;
	}

	/// A plant definition's optional looks and limits (lay, tint, shape, max_slope, on_ground_colour, saturation,
	/// group, near_fresh_water) read into the plant; an error for one that is wrong, as its own key's
	static int ReadPlantOptions(lua_State* state, auto& plant, const std::string& where)
	{
		// how it lies: upright (the default), or flat on the ground for a sprite (footprints, shells, stones)
		lua_getfield(state, 2, "lay");
		const std::string lay = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "upright";
		const bool layGiven = lua_type(state, -1) != LUA_TNIL;
		lua_pop(state, 1);
		if ((layGiven && lay != "upright" && lay != "ground") || (lay == "ground" && plant.texture.empty()))
		{
			return luaL_error(state, "%s: lay is \"upright\" or \"ground\", and only a sprite lies on the ground",
			                  where.c_str());
		}
		plant.flat = lay == "ground";
		// its colour: the sprite's own (the default), or its leaves in the ground's colour at its foot
		lua_getfield(state, 2, "tint");
		const bool tintGiven = lua_type(state, -1) != LUA_TNIL;
		const std::string tint = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : (tintGiven ? "" : "none");
		lua_pop(state, 1);
		if ((tint != "none" && tint != "ground") || (tint == "ground" && plant.texture.empty()))
		{
			return luaL_error(state, "%s: tint is \"none\" or \"ground\", and only a sprite takes the ground's colour",
			                  where.c_str());
		}
		plant.tinted = tint == "ground";
		// its shape, an upright sprite's: a plane turned and leant by its plant (the default), a billboard facing the
		// camera, or two or three planes crossed about its upright; a mesh or a flat sprite has none
		lua_getfield(state, 2, "shape");
		const bool shapeGiven = lua_type(state, -1) != LUA_TNIL;
		const std::string shape = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "";
		lua_pop(state, 1);
		constexpr std::array<std::string_view, 4> k_Shapes = {"plane", "billboard", "cross", "cross3"};
		const auto named = std::ranges::find(k_Shapes, shape);
		if (shapeGiven && (named == k_Shapes.end() || plant.texture.empty() || plant.flat))
		{
			return luaL_error(state, "%s: shape is \"plane\", \"billboard\", \"cross\" or \"cross3\", an upright sprite's only",
			                  where.c_str());
		}
		plant.shape = named != k_Shapes.end() ? named - k_Shapes.begin() : 0;
		// the steepest ground it grows on, in whole degrees (90, any, the default)
		lua_getfield(state, 2, "max_slope");
		if (lua_type(state, -1) != LUA_TNIL)
		{
			if (lua_isinteger(state, -1) == 0 || lua_tointeger(state, -1) < 0 || lua_tointeger(state, -1) > 90)
			{
				return luaL_error(state, "%s: a max_slope is a whole number of degrees, from 0 to 90", where.c_str());
			}
			plant.maxSlope = lua_tointeger(state, -1);
		}
		lua_pop(state, 1);
		// the land's colour it grows on: any (the default), dark ground only at a sprite's foot (grey to black, or
		// brown), or the materials of its grounds whose texture is green
		lua_getfield(state, 2, "on_ground_colour");
		const bool colourGiven = lua_type(state, -1) != LUA_TNIL;
		const std::string colour = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "";
		lua_pop(state, 1);
		if (colourGiven &&
		    ((colour != "any" && colour != "dark" && colour != "green") || (colour == "dark" && plant.texture.empty())))
		{
			return luaL_error(state, "%s: on_ground_colour is \"any\", \"dark\" (a sprite's only) or \"green\"", where.c_str());
		}
		plant.groundColour = colour == "dark" ? 1 : (colour == "green" ? 2 : 0);
		// a sprite's saturation, in percent of its own (100 the default; 0 grey, up to 200)
		lua_getfield(state, 2, "saturation");
		if (lua_type(state, -1) != LUA_TNIL)
		{
			if (lua_isinteger(state, -1) == 0 || lua_tointeger(state, -1) < 0 || lua_tointeger(state, -1) > 200 ||
			    plant.texture.empty())
			{
				return luaL_error(state, "%s: a saturation is a whole percent from 0 to 200, a sprite's only", where.c_str());
			}
			plant.saturation = lua_tointeger(state, -1);
		}
		lua_pop(state, 1);
		// the group of its mod's settings that adjust it (<group>_density and the rest), a name of lower-case letters,
		// digits and _
		lua_getfield(state, 2, "group");
		if (lua_type(state, -1) != LUA_TNIL)
		{
			const std::string group = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "";
			if (group.empty() || !std::ranges::all_of(group, [](char c) {
				    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
			    }))
			{
				return luaL_error(state, "%s: a group is a name of lower-case letters, digits and _", where.c_str());
			}
			plant.group = group;
		}
		lua_pop(state, 1);
		// only within so many metres of fresh water (a lake's or a river's cells), whole metres from 1 to the most
		lua_getfield(state, 2, "near_fresh_water");
		if (lua_type(state, -1) != LUA_TNIL)
		{
			if (lua_isinteger(state, -1) == 0 || lua_tointeger(state, -1) < 1 ||
			    lua_tointeger(state, -1) > k_FarthestFromFreshWater)
			{
				return luaL_error(state, "%s: a near_fresh_water is a whole number of metres, from 1 to %d", where.c_str(),
				                  static_cast<int>(k_FarthestFromFreshWater));
			}
			plant.nearFreshWater = lua_tointeger(state, -1);
		}
		lua_pop(state, 1);
		return 0;
	}

	/// sdk.define.plant(name, {texture | mesh, ground, near, density, size}): a plant kind, drawn by the plants' pass
	/// (docs/wiki/sdk/plants.md); the game checks the grounds and the conditions by their names
	static int DefinePlant(lua_State* state)
	{
		auto& mod = Self(state);
		const std::string name = luaL_checkstring(state, 1);
		luaL_checktype(state, 2, LUA_TTABLE);
		const std::string where = "sdk.define.plant(" + name + ")";
		if (mod._phase != Phase::Data)
		{
			return luaL_error(state, "%s: definitions are made only in the data stage (data.lua)", where.c_str());
		}
		if (!IsFieldName(name) ||
		    std::ranges::any_of(mod._plants, [&name](const PlantDef& plant) { return plant.name == name; }))
		{
			return luaL_error(state, "%s: a plant is named once, by a name (lower case letters, digits and _)", where.c_str());
		}
		for (const auto& key : SortedKeys(state, 2))
		{
			constexpr std::array<std::string_view, 20> k_Keys = {"texture",    "land",       "mesh",
			                                                     "ground",     "near",       "density",
			                                                     "size",       "lay",        "tint",
			                                                     "shape",      "max_slope",  "on_ground_colour",
			                                                     "saturation", "group",      "near_fresh_water",
			                                                     "biomes",     "biome_mode", "words",
			                                                     "patch",      "slope"};
			if (key.kind != TableKey::Kind::Text || std::ranges::find(k_Keys, key.text) == k_Keys.end())
			{
				return luaL_error(state, "%s: unknown key %s", where.c_str(),
				                  key.kind == TableKey::Kind::Text ? key.text.c_str() : "?");
			}
		}
		PlantDef plant {.name = name};
		lua_getfield(state, 2, "texture");
		plant.texture = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "";
		lua_pop(state, 1);
		lua_getfield(state, 2, "mesh");
		plant.mesh = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "";
		lua_pop(state, 1);
		if (plant.texture.empty() == plant.mesh.empty() || (!plant.texture.empty() && !IsAssetFile(plant.texture)) ||
		    (!plant.mesh.empty() && !IsAssetFile(plant.mesh)))
		{
			return luaL_error(state, "%s: a plant has a texture or a mesh of its assets/ (assets/<name>)", where.c_str());
		}
		lua_getfield(state, 2, "land");
		if (lua_type(state, -1) != LUA_TNIL)
		{
			const std::string_view land = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "";
			if (land != "desert" && land != "not_desert")
			{
				return luaL_error(state,
				                  "%s: a plant's land is \"desert\" (it grows only on desert lands) or \"not_desert\" (on "
				                  "the others only)",
				                  where.c_str());
			}
			plant.desertLand = land == "desert";
			plant.notDesertLand = land == "not_desert";
		}
		lua_pop(state, 1);
		plant.grounds = NamesOf(state, 2, "ground", where.c_str());
		plant.near = NamesOf(state, 2, "near", where.c_str());
		// the biomes it grows in, and whether they alone decide (replace) or narrow its grounds (multiply, the default)
		plant.biomes = NamesOf(state, 2, "biomes", where.c_str());
		for (size_t from = 0; from < plant.biomes.size();)
		{
			const auto end = std::min(plant.biomes.find('\n', from), plant.biomes.size());
			const std::string_view biome = std::string_view(plant.biomes).substr(from, end - from);
			from = end + 1;
			if (std::ranges::find(k_ModSdkBiomes, biome) == k_ModSdkBiomes.end())
			{
				return luaL_error(state,
				                  "%s: biomes are water, snow, mountain, beach, desert, forest, meadow, generic or volcanic",
				                  where.c_str());
			}
		}
		lua_getfield(state, 2, "biome_mode");
		if (lua_type(state, -1) != LUA_TNIL)
		{
			const std::string mode = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "";
			if ((mode != "multiply" && mode != "replace") || plant.biomes.empty())
			{
				return luaL_error(state, "%s: a biome_mode is \"multiply\" or \"replace\", for a plant with biomes",
				                  where.c_str());
			}
			plant.biomeReplace = mode == "replace";
		}
		lua_pop(state, 1);
		// its words, patches and slope (PlantWords.h): a plant with words grows by them, its grounds left aside
		if (const auto wrong = ReadPlantWords(state, 2, plant.words); wrong.has_value())
		{
			return luaL_error(state, "%s: %s", where.c_str(), wrong->c_str());
		}
		const bool byWords = plant.words.biomes != 0 || plant.words.grounds != 0;
		if (plant.grounds.empty() && !plant.biomeReplace && !byWords)
		{
			return luaL_error(state,
			                  "%s: a plant grows on some ground, by its words (words = { biomes, grounds }), or in its "
			                  "biomes alone (biome_mode = \"replace\")",
			                  where.c_str());
		}
		// its plants a cell, a fraction allowed (a cell's hash keeps the fraction), kept in thousandths
		lua_getfield(state, 2, "density");
		constexpr double k_Thousand = 1000.0;
		if (lua_type(state, -1) != LUA_TNUMBER || !(lua_tonumber(state, -1) >= 1.0 / k_Thousand) ||
		    lua_tonumber(state, -1) > static_cast<double>(k_MostPlantsInACell))
		{
			return luaL_error(state, "%s: a density is a number of plants a cell, from 0.001 to %d", where.c_str(),
			                  static_cast<int>(k_MostPlantsInACell));
		}
		plant.density = std::max<int64_t>(std::llround(lua_tonumber(state, -1) * k_Thousand), 1);
		lua_pop(state, 1);
		lua_getfield(state, 2, "size");
		bool sized = lua_type(state, -1) == LUA_TTABLE;
		if (sized)
		{
			lua_rawgeti(state, -1, 1);
			lua_rawgeti(state, -2, 2);
			sized = lua_isinteger(state, -2) != 0 && lua_isinteger(state, -1) != 0;
			plant.sizeLeast = sized ? lua_tointeger(state, -2) : 0;
			plant.sizeMost = sized ? lua_tointeger(state, -1) : 0;
			lua_pop(state, 2);
		}
		lua_pop(state, 1);
		if (!sized || plant.sizeLeast < 1 || plant.sizeMost < plant.sizeLeast || plant.sizeMost > k_TallestPlant)
		{
			return luaL_error(state, "%s: a size is { from, to }, whole thousandths of a metre from 1 to %d", where.c_str(),
			                  static_cast<int>(k_TallestPlant));
		}
		ReadPlantOptions(state, plant, where);
		mod._plants.push_back(std::move(plant));
		return 0;
	}

	/// sdk.define.retexture() and sdk.define.display(): the mod takes a role the game reads its settings by, in the data
	/// stage, once. "retexture": its assets/textures/ folders give the game's textures, and its settings lands, meshes,
	/// max_texture_size, tiling and tiling_<land> say which and how (docs/wiki/sdk/land-textures.md). "display": its
	/// settings frame_counter and vsync choose those of the display. Of two mods that take a role, the first in the
	/// load order has it
	/// sdk.define.ground_words(texture, { biome, ground }): what the mods read of a land texture's ground (the world's
	/// reads, the plants, the critters): its biome word (k_ModSdkBiomeWords) and its ground word (k_ModSdkGroundWords),
	/// either left out; `texture` its name in its land's catalog (<Land>_<Kind>_<n>) or its key (the sha1 of its
	/// texels, the same texture on every land). Only in the data stage; the game's own material types and rules stay as
	/// they are
	static int DefineGroundWords(lua_State* state)
	{
		auto& mod = Self(state);
		const std::string texture = luaL_checkstring(state, 1);
		luaL_checktype(state, 2, LUA_TTABLE);
		const std::string where = "sdk.define.ground_words(" + texture + ")";
		if (mod._phase != Phase::Data)
		{
			return luaL_error(state, "%s: definitions are made only in the data stage (data.lua)", where.c_str());
		}
		if (texture.empty() || !std::ranges::all_of(texture, [](char c) {
			    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
		    }))
		{
			return luaL_error(state, "%s: a texture is its name or its key: letters, digits, _ and -", where.c_str());
		}
		constexpr std::array<std::string_view, 2> k_Known = {"biome", "ground"};
		if (const auto unknown = UnknownKey(state, 2, k_Known); unknown.has_value())
		{
			return luaL_error(state, "%s: unknown key %s", where.c_str(), unknown->c_str());
		}
		const auto wordOf = [&](const char* field, std::span<const ModSdkWord> words) {
			lua_getfield(state, 2, field);
			std::string word;
			if (lua_type(state, -1) == LUA_TSTRING)
			{
				word = lua_tostring(state, -1);
				if (std::ranges::none_of(words, [&word](const ModSdkWord& one) { return word == one.word; }))
				{
					luaL_error(state, "%s: %s is not a %s word", where.c_str(), word.c_str(), field);
				}
			}
			lua_pop(state, 1);
			return word;
		};
		GroundWords words {
		    .texture = texture, .biome = wordOf("biome", k_ModSdkBiomeWords), .ground = wordOf("ground", k_ModSdkGroundWords)};
		std::erase_if(mod._groundWords, [&texture](const GroundWords& given) { return given.texture == texture; });
		mod._groundWords.push_back(std::move(words));
		return 0;
	}

	static int DefineRole(lua_State* state)
	{
		auto& mod = Self(state);
		const std::string role = lua_tostring(state, lua_upvalueindex(1));
		if (mod._phase != Phase::Data)
		{
			return luaL_error(state, "sdk.define.%s: a role is taken only in the data stage (data.lua)", role.c_str());
		}
		if (std::ranges::find(mod._roles, role) == mod._roles.end())
		{
			mod._roles.push_back(role);
		}
		return 0;
	}

	/// sdk.define.critter(name, { animation, kind, colour, density, size = { least, most }, loop, when, group }): a
	/// critter kind drawn over the land, drawing only (docs/wiki/sdk/critters.md): its animation (an animated GIF,
	/// `assets/<name>`), its kind (bees, flies, moths, ants, grasshopper, firefly, butterflies, crabs), a
	/// firefly's colour, how many in a hundred cells (0 to 1000), its size in thousandths of a metre (10 to 10000), its
	/// loops' size in thousandths of the fireflies' (0 to 10000; the default 1000), when it shows (day, night or always;
	/// by default its kind's) and its settings' group. Only in the data stage
	static int DefineCritter(lua_State* state)
	{
		auto& mod = Self(state);
		const std::string name = luaL_checkstring(state, 1);
		luaL_checktype(state, 2, LUA_TTABLE);
		const std::string where = "sdk.define.critter(" + name + ")";
		if (mod._phase != Phase::Data)
		{
			return luaL_error(state, "%s: definitions are made only in the data stage (data.lua)", where.c_str());
		}
		if (!IsFieldName(name) ||
		    std::ranges::any_of(mod._critters, [&name](const CritterDef& critter) { return critter.name == name; }))
		{
			return luaL_error(state, "%s: a critter is named once, by a name (lower case letters, digits and _)",
			                  where.c_str());
		}
		for (const auto& key : SortedKeys(state, 2))
		{
			constexpr std::array<std::string_view, 10> k_Keys = {"animation", "kind", "colour", "density", "size",
			                                                     "loop",      "when", "group",  "words",   "movement"};
			if (key.kind != TableKey::Kind::Text || std::ranges::find(k_Keys, key.text) == k_Keys.end())
			{
				return luaL_error(state, "%s: unknown key %s", where.c_str(),
				                  key.kind == TableKey::Kind::Text ? key.text.c_str() : "?");
			}
		}
		const auto text = [state](const char* field) {
			lua_getfield(state, 2, field);
			std::string value = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "";
			lua_pop(state, 1);
			return value;
		};
		CritterDef critter {.name = name, .animation = text("animation"), .kind = text("kind"), .colour = text("colour")};
		critter.group = text("group");
		if (!IsAssetFile(critter.animation))
		{
			return luaL_error(state, "%s: a critter's animation is one of its assets (assets/<name>)", where.c_str());
		}
		constexpr std::array<std::string_view, 8> k_Kinds = {"bees",        "flies",   "moths",       "ants",
		                                                     "grasshopper", "firefly", "butterflies", "crabs"};
		if (std::ranges::find(k_Kinds, critter.kind) == k_Kinds.end())
		{
			return luaL_error(state, "%s: a kind is bees, flies, moths, ants, grasshopper, firefly, butterflies or crabs",
			                  where.c_str());
		}
		constexpr std::array<std::string_view, 4> k_Colours = {"", "blue", "green", "red"};
		if (std::ranges::find(k_Colours, critter.colour) == k_Colours.end() ||
		    (!critter.colour.empty() && critter.kind != "firefly"))
		{
			return luaL_error(state, "%s: a colour is blue, green or red, for a firefly", where.c_str());
		}
		const auto whole = [state, &where](const char* field, int64_t least, int64_t most, int64_t fallback, int64_t& value) {
			lua_getfield(state, 2, field);
			const bool given = lua_type(state, -1) != LUA_TNIL;
			const bool fits = !given || (lua_isinteger(state, -1) != 0 && lua_tointeger(state, -1) >= least &&
			                             lua_tointeger(state, -1) <= most);
			value = given && fits ? lua_tointeger(state, -1) : fallback;
			lua_pop(state, 1);
			if (!fits)
			{
				luaL_error(state, "%s: a %s is a whole number from %d to %d", where.c_str(), field, static_cast<int>(least),
				           static_cast<int>(most));
			}
		};
		whole("density", 0, k_MostCrittersIn100Cells, 10, critter.density);
		whole("loop", 0, 10000, 1000, critter.loop);
		lua_getfield(state, 2, "size");
		bool sized = lua_type(state, -1) == LUA_TTABLE;
		if (sized)
		{
			lua_rawgeti(state, -1, 1);
			lua_rawgeti(state, -2, 2);
			sized = lua_isinteger(state, -2) != 0 && lua_isinteger(state, -1) != 0;
			critter.sizeLeast = sized ? lua_tointeger(state, -2) : 0;
			critter.sizeMost = sized ? lua_tointeger(state, -1) : 0;
			lua_pop(state, 2);
		}
		lua_pop(state, 1);
		if (!sized || critter.sizeLeast < 10 || critter.sizeMost < critter.sizeLeast || critter.sizeMost > 10000)
		{
			return luaL_error(state, "%s: a size is { least, most } in thousandths of a metre, 10 to 10000", where.c_str());
		}
		const auto when = text("when");
		// by default a kind's own time: the moths and the fireflies at night, the rest by day
		const bool night = critter.kind == "moths" || critter.kind == "firefly";
		if (when.empty())
		{
			critter.when = night ? k_ModSdkCritterNight : k_ModSdkCritterDay;
		}
		else if (when == "day" || when == "night" || when == "always")
		{
			critter.when = when == "day" ? k_ModSdkCritterDay : when == "night" ? k_ModSdkCritterNight : k_ModSdkCritterAlways;
		}
		else
		{
			return luaL_error(state, "%s: a when is day, night or always", where.c_str());
		}
		// its words and movement (CritterMovement.h), given apart from its other keys
		if (const auto wrong = ReadCritterMovement(state, 2, critter.movement); wrong.has_value())
		{
			return luaL_error(state, "%s: %s", where.c_str(), wrong->c_str());
		}
		mod._critters.push_back(std::move(critter));
		return 0;
	}

	/// sdk.define.ambience(name, { sound, place, volume }): an ambience, a sound looped quietly where its place's word
	/// says (docs/wiki/sdk/critters.md#the-ambiences): its sound (an MP3, `assets/<name>`), its place
	/// (crickets, frogs, meadow or ambience) and its volume in percent (1 to 100, 50 by default). Listening only, only in
	/// the data stage
	static int DefineAmbience(lua_State* state)
	{
		auto& mod = Self(state);
		const std::string name = luaL_checkstring(state, 1);
		luaL_checktype(state, 2, LUA_TTABLE);
		const std::string where = "sdk.define.ambience(" + name + ")";
		if (mod._phase != Phase::Data)
		{
			return luaL_error(state, "%s: definitions are made only in the data stage (data.lua)", where.c_str());
		}
		if (!IsFieldName(name) ||
		    std::ranges::any_of(mod._ambiences, [&name](const AmbienceDef& ambience) { return ambience.name == name; }))
		{
			return luaL_error(state, "%s: an ambience is named once, by a name (lower case letters, digits and _)",
			                  where.c_str());
		}
		for (const auto& key : SortedKeys(state, 2))
		{
			constexpr std::array<std::string_view, 3> k_Keys = {"sound", "place", "volume"};
			if (key.kind != TableKey::Kind::Text || std::ranges::find(k_Keys, key.text) == k_Keys.end())
			{
				return luaL_error(state, "%s: unknown key %s", where.c_str(),
				                  key.kind == TableKey::Kind::Text ? key.text.c_str() : "?");
			}
		}
		AmbienceDef ambience {.name = name};
		lua_getfield(state, 2, "sound");
		ambience.sound = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "";
		lua_pop(state, 1);
		if (!IsAssetFile(ambience.sound))
		{
			return luaL_error(state, "%s: an ambience's sound is one of its assets (assets/<name>)", where.c_str());
		}
		lua_getfield(state, 2, "place");
		ambience.place = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "";
		lua_pop(state, 1);
		constexpr std::array<std::string_view, 4> k_Places = {"crickets", "frogs", "meadow", "ambience"};
		if (std::ranges::find(k_Places, ambience.place) == k_Places.end())
		{
			return luaL_error(state, "%s: a place is crickets, frogs, meadow or ambience", where.c_str());
		}
		lua_getfield(state, 2, "volume");
		if (lua_type(state, -1) != LUA_TNIL)
		{
			if (lua_isinteger(state, -1) == 0 || lua_tointeger(state, -1) < 1 || lua_tointeger(state, -1) > 100)
			{
				return luaL_error(state, "%s: a volume is a whole number of percent, 1 to 100", where.c_str());
			}
			ambience.volume = lua_tointeger(state, -1);
		}
		lua_pop(state, 1);
		mod._ambiences.push_back(std::move(ambience));
		return 0;
	}

	/// sdk.define.replace_mesh(base, "assets/<name>"[, collision]): one of the original's meshes, by its base id, drawn as
	/// one of the mod's own, its collision the original's ("original", the default) or its model's physics part
	/// ("own"); while the mod loads only (docs/wiki/sdk/models.md)
	static int ReplaceMesh(lua_State* state)
	{
		const auto& mod = Self(state);
		const std::string base(WithoutBaseNamespace(luaL_checkstring(state, 1)));
		const std::string path = luaL_checkstring(state, 2);
		const std::string collision = luaL_optstring(state, 3, "original");
		if (collision != "original" && collision != "own")
		{
			return luaL_error(state, "sdk.define.replace_mesh: collision is \"original\" or \"own\"");
		}
		// a look-only mod's replacement keeps the original's collision: the game's logic then sees the original only
		if (collision == "own" && mod._lookOnly)
		{
			return luaL_error(state, "sdk.define.replace_mesh: the mod says it changes only the look (affects: look), so "
			                         "its collision is the original's");
		}
		if (mod._phase != Phase::Data)
		{
			return luaL_error(state, "sdk.define.replace_mesh: definitions are made only in the data stage (data.lua)");
		}
		if (!IsAssetFile(path))
		{
			return luaL_error(state, "sdk.define.replace_mesh: \"%s\" is not one of the mod's models (assets/<name>)",
			                  path.c_str());
		}
		const std::string modMesh = mod._id + ":" + path;
		const int kept = mod._host->replaceMesh != nullptr
		                     ? mod._host->replaceMesh(mod._host->context, mod._id.c_str(), base.c_str(), modMesh.c_str(),
		                                              collision == "own" ? 1 : 0)
		                     : 1;
		if (kept != 0)
		{
			return luaL_error(state, "sdk.define.replace_mesh: the original has no mesh named %s", base.c_str());
		}
		return 0;
	}

	/// sdk.define.building_look(base, mesh, share): a share (1 to 99 percent) of the buildings drawn with an original
	/// mesh drawn as one of the mod's, each building by a hash of its place, in the data stage; drawing only (the game's
	/// logic keeps the base's mesh). For every building, sdk.define.replace_mesh
	static int BuildingLook(lua_State* state)
	{
		const auto& mod = Self(state);
		const std::string base(WithoutBaseNamespace(luaL_checkstring(state, 1)));
		const std::string path = luaL_checkstring(state, 2);
		const auto share = luaL_checkinteger(state, 3);
		if (mod._phase != Phase::Data)
		{
			return luaL_error(state, "sdk.define.building_look: definitions are made only in the data stage (data.lua)");
		}
		if (!IsAssetFile(path))
		{
			return luaL_error(state, "sdk.define.building_look: \"%s\" is not one of the mod's models (assets/<name>)",
			                  path.c_str());
		}
		if (share < 1 || share > 99)
		{
			return luaL_error(state, "sdk.define.building_look: a share is a whole number of percent from 1 to 99 (for every "
			                         "building, sdk.define.replace_mesh)");
		}
		const std::string modMesh = mod._id + ":" + path;
		const int kept = mod._host->lookMesh != nullptr ? mod._host->lookMesh(mod._host->context, mod._id.c_str(), base.c_str(),
		                                                                      modMesh.c_str(), static_cast<int>(share))
		                                                : 1;
		if (kept != 0)
		{
			return luaL_error(state, "sdk.define.building_look: the original has no mesh named %s", base.c_str());
		}
		return 0;
	}

	/// A whole number field of a setting's table (at `table` on the stack); nothing when it has none
	static std::optional<lua_Integer> WholeField(lua_State* state, int table, const char* field, const std::string& name)
	{
		const int type = lua_getfield(state, table, field);
		std::optional<lua_Integer> number;
		if (type == LUA_TNUMBER && lua_isinteger(state, -1) != 0)
		{
			number = lua_tointeger(state, -1);
		}
		lua_pop(state, 1);
		if (type != LUA_TNIL && !number.has_value())
		{
			luaL_error(state, "setting %s: %s must be a whole number", name.c_str(), field);
		}
		return number;
	}

	/// The names of a table's keys that are not among `known`, the first such one; nothing when every key is known
	static std::optional<std::string> UnknownKey(lua_State* state, int table, std::span<const std::string_view> known)
	{
		lua_pushnil(state);
		while (lua_next(state, table) != 0)
		{
			lua_pop(state, 1);
			if (lua_type(state, -1) != LUA_TSTRING ||
			    std::ranges::find(known, std::string_view(lua_tostring(state, -1))) == known.end())
			{
				std::string key = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "that is not a name";
				lua_pop(state, 1);
				return key;
			}
		}
		return std::nullopt;
	}

	/// The texts of a table field (at `table` on the stack) that is a list of texts, in their order; none when it is
	/// not a table
	static std::vector<std::string> TextList(lua_State* state, int table, const char* field)
	{
		std::vector<std::string> texts;
		lua_getfield(state, table, field);
		if (lua_type(state, -1) == LUA_TTABLE)
		{
			for (lua_Integer i = 1; lua_rawgeti(state, -1, i) == LUA_TSTRING; ++i)
			{
				texts.emplace_back(lua_tostring(state, -1));
				lua_pop(state, 1);
			}
			lua_pop(state, 1);
		}
		lua_pop(state, 1);
		return texts;
	}

	/// A setting's type, range, values and default from its table (at `table` on the stack), into `setting`; a Lua
	/// error naming it when they are not right. `name` names it in the errors
	static void ReadSettingType(lua_State* state, int table, const std::string& name, SettingDef& setting)
	{
		lua_getfield(state, table, "label");
		if (lua_type(state, -1) == LUA_TSTRING)
		{
			setting.label = lua_tostring(state, -1);
		}
		lua_pop(state, 1);
		lua_getfield(state, table, "type");
		const std::string type = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "";
		lua_pop(state, 1);
		const int defaultType = lua_getfield(state, table, "default");
		const int defaultAt = lua_gettop(state);
		if (type == "toggle")
		{
			if (defaultType != LUA_TBOOLEAN)
			{
				luaL_error(state, "setting %s: a toggle's default must be true or false", name.c_str());
			}
			setting.kind = k_ModSdkToggle;
			setting.most = 1;
			setting.defaultValue = lua_toboolean(state, defaultAt) != 0 ? 1 : 0;
		}
		else if (type == "slider")
		{
			const auto least = WholeField(state, table, "min", name);
			const auto most = WholeField(state, table, "max", name);
			const auto step = WholeField(state, table, "step", name).value_or(1);
			if (!least.has_value() || !most.has_value() || *least >= *most || step < 1)
			{
				luaL_error(state, "setting %s: a slider needs whole numbers min below max and a step from 1", name.c_str());
			}
			if (defaultType != LUA_TNUMBER || lua_isinteger(state, defaultAt) == 0)
			{
				luaL_error(state, "setting %s: a slider's default must be a whole number", name.c_str());
			}
			setting.kind = k_ModSdkSlider;
			setting.least = least.value_or(0);
			setting.most = most.value_or(1);
			setting.step = step;
			setting.defaultValue = lua_tointeger(state, defaultAt);
		}
		else if (type == "choice")
		{
			setting.choices = TextList(state, table, "values");
			if (setting.choices.empty())
			{
				luaL_error(state, "setting %s: a choice needs a list of values", name.c_str());
			}
			const std::string chosen = defaultType == LUA_TSTRING ? lua_tostring(state, defaultAt) : "";
			const auto at = std::ranges::find(setting.choices, chosen);
			if (at == setting.choices.end())
			{
				luaL_error(state, "setting %s: a choice's default must be one of its values", name.c_str());
			}
			setting.kind = k_ModSdkChoice;
			setting.most = static_cast<int64_t>(setting.choices.size()) - 1;
			setting.defaultValue = std::distance(setting.choices.begin(), at);
		}
		else if (type == "set")
		{
			setting.choices = TextList(state, table, "values");
			if (setting.choices.empty() || setting.choices.size() > k_ModSdkSetMostValues)
			{
				luaL_error(state, "setting %s: a set needs a list of 1 to 63 values", name.c_str());
			}
			if (defaultType != LUA_TTABLE)
			{
				luaL_error(state, "setting %s: a set's default must be a list of its values", name.c_str());
			}
			for (const auto& chosen : TextList(state, table, "default"))
			{
				const auto at = std::ranges::find(setting.choices, chosen);
				if (at == setting.choices.end())
				{
					luaL_error(state, "setting %s: a set's default must be a list of its values", name.c_str());
				}
				setting.defaultValue |= int64_t {1} << std::distance(setting.choices.begin(), at);
			}
			setting.kind = k_ModSdkSet;
			setting.most = (int64_t {1} << setting.choices.size()) - 1;
		}
		else
		{
			luaL_error(state, "setting %s: type must be \"toggle\", \"slider\", \"choice\", \"set\", \"list\" or \"heading\"",
			           name.c_str());
		}
		lua_settop(state, defaultAt - 1);
		if (setting.defaultValue < setting.least || setting.defaultValue > setting.most ||
		    (setting.defaultValue - setting.least) % setting.step != 0)
		{
			luaL_error(state, "setting %s: its default is not one of its values", name.c_str());
		}
		setting.value = setting.defaultValue;
	}

	/// A list's fields from its `fields` table (at `table` on the stack), each a setting's table by its field's name, in
	/// their names' byte order; each one's name is the field's alone
	static std::vector<SettingDef> ReadListFields(lua_State* state, int table, const std::string& name, bool play, bool hidden)
	{
		constexpr std::array<std::string_view, 7> k_FieldKeys = {"type", "default", "min", "max", "step", "values", "label"};
		std::vector<std::string> names;
		lua_getfield(state, table, "fields");
		const int fields = lua_gettop(state);
		if (lua_type(state, fields) != LUA_TTABLE)
		{
			luaL_error(state, "setting %s: a list needs its fields, a table of settings by name", name.c_str());
		}
		lua_pushnil(state);
		while (lua_next(state, fields) != 0)
		{
			lua_pop(state, 1);
			if (lua_type(state, -1) != LUA_TSTRING || !IsFieldName(lua_tostring(state, -1)))
			{
				luaL_error(state, "setting %s: a field's name must be lower case letters, digits and _", name.c_str());
			}
			names.emplace_back(lua_tostring(state, -1));
		}
		if (names.empty())
		{
			luaL_error(state, "setting %s: a list needs at least one field", name.c_str());
		}
		std::ranges::sort(names);
		std::vector<SettingDef> read;
		for (const auto& field : names)
		{
			const std::string fieldName = name + "." + field;
			lua_getfield(state, fields, field.c_str());
			const int at = lua_gettop(state);
			if (lua_type(state, at) != LUA_TTABLE)
			{
				luaL_error(state, "setting %s: a field must be a table", fieldName.c_str());
			}
			if (const auto unknown = UnknownKey(state, at, k_FieldKeys); unknown.has_value())
			{
				luaL_error(state, "setting %s: unknown key %s", fieldName.c_str(), unknown->c_str());
			}
			SettingDef setting {.name = field, .label = field, .play = play, .hidden = hidden};
			ReadSettingType(state, at, fieldName, setting);
			read.push_back(std::move(setting));
			lua_settop(state, fields);
		}
		lua_settop(state, fields - 1);
		return read;
	}

	/// A list's settings for one of its items: each field as `<list>.<item>.<field>`
	void AddListItem(const std::string& list, const std::string& item, std::span<const SettingDef> fields)
	{
		for (const auto& field : fields)
		{
			auto setting = field;
			setting.name = list + "." + item + "." + field.name;
			_settings.push_back(std::move(setting));
		}
	}

	/// One entry of the list settings.lua returns (the table at `entry`): its `id`, a name given once, and its `type` with
	/// what that type takes; a list declares a setting for each of its items and fields
	static void DeclareSetting(lua_State* state, int entry)
	{
		auto& mod = Self(state);
		lua_getfield(state, entry, "id");
		const std::string name = lua_tostring(state, -1);
		lua_pop(state, 1);
		if (!IsFieldName(name))
		{
			luaL_error(state, "setting: \"%s\" is not a name (lower case letters, digits and _)", name.c_str());
		}
		// a list's settings are named <list>.<item>.<field>
		if (std::ranges::any_of(mod._settings, [&name](const SettingDef& setting) {
			    return setting.name == name || setting.name.starts_with(name + ".");
		    }))
		{
			luaL_error(state, "setting: %s is declared twice", name.c_str());
		}
		lua_getfield(state, entry, "type");
		const bool list = lua_type(state, -1) == LUA_TSTRING && std::string_view(lua_tostring(state, -1)) == "list";
		const bool heading = lua_type(state, -1) == LUA_TSTRING && std::string_view(lua_tostring(state, -1)) == "heading";
		lua_pop(state, 1);
		if (heading)
		{
			// a section's heading on the settings page: its label alone, no value
			constexpr std::array<std::string_view, 3> k_HeadingKnown = {"id", "type", "label"};
			if (const auto unknown = UnknownKey(state, entry, k_HeadingKnown); unknown.has_value())
			{
				luaL_error(state, "setting %s: unknown key %s", name.c_str(), unknown->c_str());
			}
			SettingDef setting {.name = name, .label = name};
			lua_getfield(state, entry, "label");
			if (lua_type(state, -1) == LUA_TSTRING)
			{
				setting.label = lua_tostring(state, -1);
			}
			lua_pop(state, 1);
			setting.kind = k_ModSdkHeading;
			setting.most = 0;
			mod._settings.push_back(std::move(setting));
			return;
		}
		constexpr std::array<std::string_view, 11> k_Known = {"id",     "type",   "default", "min",     "max",    "step",
		                                                      "values", "hidden", "label",   "affects", "presets"};
		constexpr std::array<std::string_view, 14> k_ListKnown = {"id",     "type",     "items",   "fields", "hidden",
		                                                          "label",  "preview",  "affects", "panel",  "groups",
		                                                          "switch", "pictures", "labels",  "strip"};
		if (const auto unknown = list ? UnknownKey(state, entry, k_ListKnown) : UnknownKey(state, entry, k_Known);
		    unknown.has_value())
		{
			luaL_error(state, "setting %s: unknown key %s", name.c_str(), unknown->c_str());
		}
		// what it changes: the look of this machine (the default), or play (`affects = "play"`), which every player of an
		// online game must have alike and which applies from the next land
		lua_getfield(state, entry, "affects");
		const std::string affects = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "look";
		lua_pop(state, 1);
		if (affects != "look" && affects != "play")
		{
			luaL_error(state, "setting %s: affects must be \"look\" or \"play\"", name.c_str());
		}
		const bool play = affects == "play";
		lua_getfield(state, entry, "hidden");
		const bool hidden = lua_toboolean(state, -1) != 0;
		lua_pop(state, 1);
		if (list)
		{
			// a list: each item its own settings of the fields, named <list>.<item>.<field>
			auto fields = ReadListFields(state, entry, name, play, hidden);
			// the preview its page shows of the item picked, by the preview's name the game knows
			const int previewType = lua_getfield(state, entry, "preview");
			if (previewType != LUA_TNIL && (previewType != LUA_TSTRING || !IsFieldName(lua_tostring(state, -1))))
			{
				luaL_error(state, "setting %s: a list's preview is a name", name.c_str());
			}
			if (previewType == LUA_TSTRING)
			{
				mod._listPreviews.emplace_back(name, lua_tostring(state, -1));
			}
			lua_pop(state, 1);
			const auto items = TextList(state, entry, "items");
			if (items.empty() || !std::ranges::all_of(items, [](const std::string& item) { return IsFieldName(item); }))
			{
				luaL_error(state, "setting %s: a list's items must be a list of names", name.c_str());
			}
			for (const auto& item : items)
			{
				mod.AddListItem(name, item, fields);
			}
			ReadObjectsPanel(state, entry, name, items, fields);
			return;
		}
		SettingDef setting {.name = name, .label = name, .play = play, .hidden = hidden};
		ReadSettingType(state, entry, name, setting);
		ReadPresets(state, entry, setting);
		mod._settings.push_back(std::move(setting));
	}

	/// A list's object panel (`panel = "objects"`, the table at `entry`): each item's group (`groups`, item to group
	/// name, none for an item outside the groups), each item's picture (`pictures`, item to a .png or .gif of the mod's
	/// assets/, a GIF played), and the toggle field a group's switch sets for all its items (`switch`)
	static void ReadObjectsPanel(lua_State* state, int entry, const std::string& name, const std::vector<std::string>& items,
	                             std::span<const SettingDef> fields)
	{
		auto& mod = Self(state);
		const int panelType = lua_getfield(state, entry, "panel");
		const std::string panel = panelType == LUA_TSTRING ? lua_tostring(state, -1) : "";
		lua_pop(state, 1);
		const bool objects = panel == "objects";
		if (panelType != LUA_TNIL && !objects)
		{
			luaL_error(state, "setting %s: a list's panel is \"objects\"", name.c_str());
		}
		const auto textsOf = [&](const char* key) {
			std::map<std::string, std::string, std::less<>> byItem;
			const int type = lua_getfield(state, entry, key);
			const int table = lua_gettop(state);
			if (type != LUA_TNIL && (!objects || type != LUA_TTABLE))
			{
				luaL_error(state, "setting %s: %s is a table by item, on an object panel's list", name.c_str(), key);
			}
			if (type == LUA_TTABLE)
			{
				lua_pushnil(state);
				while (lua_next(state, table) != 0)
				{
					if (lua_type(state, -2) != LUA_TSTRING || lua_type(state, -1) != LUA_TSTRING ||
					    std::ranges::find(items, std::string_view(lua_tostring(state, -2))) == items.end())
					{
						luaL_error(state, "setting %s: %s gives a text for each of its items, by the item's name", name.c_str(),
						           key);
					}
					byItem.emplace(lua_tostring(state, -2), lua_tostring(state, -1));
					lua_pop(state, 1);
				}
			}
			lua_settop(state, table - 1);
			return byItem;
		};
		const auto groups = textsOf("groups");
		const auto pictures = textsOf("pictures");
		const auto labels = textsOf("labels");
		// a strip of pictures the engine gives each item: "land_textures", a land's exported textures, the item's
		// label its land's readable name
		const int stripType = lua_getfield(state, entry, "strip");
		const std::string strip = stripType == LUA_TSTRING ? lua_tostring(state, -1) : "";
		lua_pop(state, 1);
		if (stripType != LUA_TNIL && (!objects || strip != "land_textures"))
		{
			luaL_error(state, "setting %s: a list's strip is \"land_textures\", on an object panel", name.c_str());
		}
		const int switchType = lua_getfield(state, entry, "switch");
		const std::string switchField = switchType == LUA_TSTRING ? lua_tostring(state, -1) : "";
		lua_pop(state, 1);
		if (switchType != LUA_TNIL && (!objects || !std::ranges::any_of(fields, [&switchField](const SettingDef& field) {
			    return field.name == switchField && field.kind == k_ModSdkToggle;
		    })))
		{
			luaL_error(state, "setting %s: a list's switch is one of its toggle fields, on an object panel", name.c_str());
		}
		for (const auto& [item, group] : groups)
		{
			if (!IsFieldName(group))
			{
				luaL_error(state, "setting %s: item %s's group is a name (lower case letters, digits and _)", name.c_str(),
				           item.c_str());
			}
		}
		for (const auto& [item, picture] : pictures)
		{
			// a file of the mod's assets/ by the names' rule, with its extension, and there
			const auto dot = picture.rfind('.');
			const auto extension = dot == std::string::npos ? std::string {} : picture.substr(dot);
			std::error_code missing;
			if (dot == std::string::npos || !IsAssetFile(std::string_view(picture).substr(0, dot)) ||
			    (extension != ".png" && extension != ".gif") ||
			    !std::filesystem::is_regular_file(mod._folder / picture, missing))
			{
				luaL_error(state, "setting %s: item %s's picture is a .png or .gif of the mod's assets/ (%s)", name.c_str(),
				           item.c_str(), picture.c_str());
			}
		}
		if (!objects)
		{
			return;
		}
		for (const auto& item : items)
		{
			const auto group = groups.find(item);
			const auto picture = pictures.find(item);
			const auto label = labels.find(item);
			mod._listObjects.push_back({.list = name,
			                            .item = item,
			                            .group = group != groups.end() ? group->second : std::string {},
			                            .picture = picture != pictures.end() ? picture->second : std::string {},
			                            .switchField = switchField,
			                            .label = label != labels.end() ? label->second : std::string {},
			                            .strip = strip});
		}
	}

	/// A choice's `presets` (the table at `entry`): for each of its values that gives one, the other settings it sets,
	/// `presets = { low = { density = 50, wind = false }, ... }`; kept as given until every setting is declared
	/// (ResolvePresets)
	static void ReadPresets(lua_State* state, int entry, const SettingDef& setting)
	{
		auto& mod = Self(state);
		const int type = lua_getfield(state, entry, "presets");
		const int presets = lua_gettop(state);
		if (type == LUA_TNIL)
		{
			lua_pop(state, 1);
			return;
		}
		if (type != LUA_TTABLE || setting.kind != k_ModSdkChoice)
		{
			luaL_error(state, "setting %s: presets are a table, on a choice", setting.name.c_str());
		}
		// in its values' order, so the values come out the same on every machine
		for (size_t choice = 0; choice < setting.choices.size(); ++choice)
		{
			const int valuesType = lua_getfield(state, presets, setting.choices[choice].c_str());
			const int values = lua_gettop(state);
			if (valuesType == LUA_TNIL)
			{
				lua_pop(state, 1);
				continue;
			}
			if (valuesType != LUA_TTABLE)
			{
				luaL_error(state, "setting %s: preset %s is a table of settings and their values", setting.name.c_str(),
				           setting.choices[choice].c_str());
			}
			std::vector<PresetGiven> given;
			lua_pushnil(state);
			while (lua_next(state, values) != 0)
			{
				if (lua_type(state, -2) != LUA_TSTRING)
				{
					luaL_error(state, "setting %s: preset %s names its settings by their ids", setting.name.c_str(),
					           setting.choices[choice].c_str());
				}
				PresetGiven one {.preset = setting.name,
				                 .choice = static_cast<int64_t>(choice),
				                 .setting = lua_tostring(state, -2),
				                 .type = lua_type(state, -1)};
				if (one.type == LUA_TBOOLEAN)
				{
					one.truth = lua_toboolean(state, -1) != 0;
				}
				else if (one.type == LUA_TNUMBER && lua_isinteger(state, -1) != 0)
				{
					one.number = lua_tointeger(state, -1);
				}
				else if (one.type == LUA_TSTRING)
				{
					one.texts.emplace_back(lua_tostring(state, -1));
				}
				else if (one.type == LUA_TTABLE)
				{
					for (lua_Integer i = 1; lua_rawgeti(state, -1, i) == LUA_TSTRING; ++i)
					{
						one.texts.emplace_back(lua_tostring(state, -1));
						lua_pop(state, 1);
					}
					lua_pop(state, 1);
				}
				else
				{
					luaL_error(state, "setting %s: preset %s gives %s a value of no setting's kind", setting.name.c_str(),
					           setting.choices[choice].c_str(), one.setting.c_str());
				}
				given.push_back(std::move(one));
				lua_pop(state, 1);
			}
			// by the settings' names, as the table's own order differs between runs
			std::ranges::sort(given, {}, &PresetGiven::setting);
			std::ranges::move(given, std::back_inserter(mod._presetsGiven));
			lua_settop(state, values - 1);
		}
		// a value no preset is of
		lua_pushnil(state);
		while (lua_next(state, presets) != 0)
		{
			if (lua_type(state, -2) != LUA_TSTRING ||
			    std::ranges::find(setting.choices, std::string_view(lua_tostring(state, -2))) == setting.choices.end())
			{
				luaL_error(state, "setting %s: a preset must be one of its values", setting.name.c_str());
			}
			lua_pop(state, 1);
		}
		lua_settop(state, presets - 1);
	}

	/// Each preset's values as values of the settings they set, once every setting is declared: a toggle's true or
	/// false, a slider's whole number of its range and step, a choice's name, a set's list of names; a Lua error naming
	/// the preset and the setting otherwise. A preset sets no heading, no other preset and not itself
	static void ResolvePresets(lua_State* state)
	{
		auto& mod = Self(state);
		mod._presetValues.clear();
		for (const auto& given : mod._presetsGiven)
		{
			const auto wrong = [&](const char* why) {
				luaL_error(state, "setting %s: preset %s sets %s, %s", given.preset.c_str(),
				           mod.SettingNamed(given.preset)->choices.at(static_cast<size_t>(given.choice)).c_str(),
				           given.setting.c_str(), why);
			};
			const auto* target = mod.SettingNamed(given.setting);
			if (target == nullptr || target->kind == k_ModSdkHeading || given.setting == given.preset ||
			    std::ranges::any_of(mod._presetsGiven,
			                        [&given](const PresetGiven& other) { return other.preset == given.setting; }))
			{
				wrong("which is no setting it may set (a toggle, slider, choice or set of the mod's, not a preset)");
			}
			int64_t value = 0;
			switch (target->kind)
			{
			case k_ModSdkToggle:
				if (given.type != LUA_TBOOLEAN)
				{
					wrong("a toggle: true or false");
				}
				value = given.truth ? 1 : 0;
				break;
			case k_ModSdkSlider:
				if (given.type != LUA_TNUMBER || given.number < target->least || given.number > target->most ||
				    (given.number - target->least) % target->step != 0)
				{
					wrong("a slider: a whole number of its range and step");
				}
				value = given.number;
				break;
			case k_ModSdkChoice:
			{
				const auto at =
				    given.type == LUA_TSTRING ? std::ranges::find(target->choices, given.texts.front()) : target->choices.end();
				if (at == target->choices.end())
				{
					wrong("a choice: one of its values");
				}
				value = std::distance(target->choices.begin(), at);
				break;
			}
			default: // a set
				if (given.type != LUA_TTABLE)
				{
					wrong("a set: a list of its values");
				}
				for (const auto& text : given.texts)
				{
					const auto at = std::ranges::find(target->choices, text);
					if (at == target->choices.end())
					{
						wrong("a set: a list of its values");
					}
					value |= int64_t {1} << std::distance(target->choices.begin(), at);
				}
				break;
			}
			mod._presetValues.push_back(
			    {.preset = given.preset, .choice = given.choice, .setting = given.setting, .value = value});
		}
	}

	/// The setting of that name the mod declared, none without one
	[[nodiscard]] const SettingDef* SettingNamed(std::string_view name) const
	{
		const auto found = std::ranges::find(_settings, name, &SettingDef::name);
		return found != _settings.end() ? &*found : nullptr;
	}

	/// A mod's texts in the game's language (text/<language>.txt) over English's (text/en.txt), read from its folder
	[[nodiscard]] std::map<std::string, std::string, std::less<>> TextsOf(const std::filesystem::path& folder) const
	{
		const char* language = _host->language != nullptr ? _host->language(_host->context) : nullptr;
		const std::string code = language != nullptr && IsLanguageCode(language) ? language : std::string(k_FallbackLanguage);
		const auto textsOf = [&folder](const std::string& file) {
			std::vector<std::string> warnings;
			const auto text = ReadText(folder / k_TextFolder / (file + std::string(k_TextExtension)));
			return ParseModText(text.value_or(std::string {}), warnings);
		};
		return MergeTexts(textsOf(code), textsOf(std::string(k_FallbackLanguage)));
	}

	/// sdk.text.get(key): the mod's own text of that key in the game's language, else in English, else the key itself;
	/// `<id>:<key>` is a text of a mod it requires (`serapeum_library:settings.amount`), for that mod's libraries' words. Each
	/// mod's files are read once, as its first text is asked for. For showing only: the texts differ between players of
	/// different languages, so nothing a mod does in play may depend on them
	static int TextGet(lua_State* state)
	{
		auto& mod = Self(state);
		std::string key = luaL_checkstring(state, 1);
		auto* texts = &mod._texts;
		if (const auto colon = key.find(':'); colon != std::string::npos && mod.Requires(key.substr(0, colon)))
		{
			const auto owner = key.substr(0, colon);
			texts = &mod._requiredTexts[owner];
			if (!texts->has_value())
			{
				*texts = mod.TextsOf(mod._folder.parent_path() / owner);
			}
			key = key.substr(colon + 1);
		}
		if (!texts->has_value())
		{
			*texts = mod.TextsOf(mod._folder);
		}
		const auto found = (*texts)->find(key);
		lua_pushstring(state, found != (*texts)->end() ? found->second.c_str() : key.c_str());
		return 1;
	}

	/// sdk.assets.files{ folder = "<sub-folder>", kinds = { "png", ... } }: the files of the mod's assets/ folder (or
	/// of that folder in it), its sub-folders' too, in the order of their paths byte by byte, so every machine reads them
	/// alike; only those of the kinds given (extensions, case ignored) when it gives any. Each is { path (the file's
	/// path from the mod's folder without its extension, as the definitions name it), file (its name), stem (its name
	/// without the extension), kind (its extension in lower case), folder (its folder below assets/) }. Only the files'
	/// names are read, in the settings and the data stages
	static int AssetsFiles(lua_State* state)
	{
		auto& mod = Self(state);
		if (mod._phase != Phase::Settings && mod._phase != Phase::Data)
		{
			return luaL_error(state, "sdk.assets.files: the files are read only while the mod loads (settings or data)");
		}
		std::string folder;
		std::vector<std::string> kinds;
		if (!lua_isnoneornil(state, 1))
		{
			luaL_checktype(state, 1, LUA_TTABLE);
			if (lua_getfield(state, 1, "folder") == LUA_TSTRING)
			{
				folder = lua_tostring(state, -1);
			}
			lua_pop(state, 1);
			if (!folder.empty() && !IsAssetFile(std::string(k_AssetsFolder) + "/" + folder))
			{
				return luaL_error(state, "sdk.assets.files: %s is not a folder of assets/ (names joined by /)", folder.c_str());
			}
			kinds = TextList(state, 1, "kinds");
		}
		const auto lower = [](std::string text) {
			std::ranges::transform(text, text.begin(),
			                       [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
			return text;
		};
		for (auto& kind : kinds)
		{
			kind = lower(kind);
		}
		const auto assets = mod._folder / k_AssetsFolder;
		std::vector<std::string> files;
		std::error_code error;
		for (std::filesystem::recursive_directory_iterator it(folder.empty() ? assets : assets / folder, error), end;
		     !error && it != end; it.increment(error))
		{
			std::error_code kindError;
			if (it->is_regular_file(kindError))
			{
				files.push_back(it->path().lexically_relative(assets).generic_string());
			}
		}
		std::ranges::sort(files);
		lua_createtable(state, static_cast<int>(files.size()), 0);
		lua_Integer index = 0;
		for (const auto& file : files)
		{
			const std::filesystem::path path(file);
			const auto extension = path.extension().string();
			const auto kind = lower(extension.empty() ? std::string {} : extension.substr(1));
			if (!kinds.empty() && std::ranges::find(kinds, kind) == kinds.end())
			{
				continue;
			}
			const auto sub = path.parent_path().generic_string();
			const auto stem = path.stem().string();
			lua_createtable(state, 0, 5);
			lua_pushstring(state, (std::string(k_AssetsFolder) + "/" + (sub.empty() ? "" : sub + "/") + stem).c_str());
			lua_setfield(state, -2, "path");
			lua_pushstring(state, path.filename().string().c_str());
			lua_setfield(state, -2, "file");
			lua_pushstring(state, stem.c_str());
			lua_setfield(state, -2, "stem");
			lua_pushstring(state, kind.c_str());
			lua_setfield(state, -2, "kind");
			lua_pushstring(state, sub.c_str());
			lua_setfield(state, -2, "folder");
			lua_rawseti(state, -2, ++index);
		}
		return 1;
	}

	/// The list settings.lua returns, each entry a setting the player changes in the Mods tab: its `id`, its `type` and
	/// the rest its type takes (DeclareSetting), declared in their order; serapeum_library.settings's helpers make the entries
	static int DeclareSettings(lua_State* state)
	{
		luaL_checktype(state, 1, LUA_TTABLE);
		const auto count = static_cast<lua_Integer>(lua_rawlen(state, 1));
		for (lua_Integer i = 1; i <= count; ++i)
		{
			lua_rawgeti(state, 1, i);
			const int entry = lua_gettop(state);
			if (lua_type(state, entry) != LUA_TTABLE)
			{
				return luaL_error(state, "settings.lua: entry %d is not a table", static_cast<int>(i));
			}
			const bool named = lua_getfield(state, entry, "id") == LUA_TSTRING;
			lua_pop(state, 1);
			if (!named)
			{
				return luaL_error(state, "settings.lua: entry %d has no id", static_cast<int>(i));
			}
			DeclareSetting(state, entry);
			lua_settop(state, entry - 1);
		}
		ResolvePresets(state);
		return 0;
	}

	/// sdk.settings.get(name): a setting's value, a toggle's a boolean, a slider's a whole number, a choice's its name
	static int SettingsGet(lua_State* state)
	{
		const auto& mod = Self(state);
		const std::string name = luaL_checkstring(state, 1);
		const auto found =
		    std::ranges::find_if(mod._settings, [&name](const SettingDef& setting) { return setting.name == name; });
		if (found == mod._settings.end())
		{
			return luaL_error(state, "sdk.settings.get: the mod declared no setting %s", name.c_str());
		}
		if (found->kind == k_ModSdkHeading)
		{
			return luaL_error(state, "sdk.settings.get: %s is a heading, with no value", name.c_str());
		}
		switch (found->kind)
		{
		case k_ModSdkToggle:
			lua_pushboolean(state, found->value != 0 ? 1 : 0);
			break;
		case k_ModSdkChoice:
			lua_pushstring(state, found->choices.at(static_cast<size_t>(found->value)).c_str());
			break;
		case k_ModSdkSet:
		{
			// the values chosen, in their order
			lua_newtable(state);
			lua_Integer at = 1;
			for (size_t i = 0; i < found->choices.size(); ++i)
			{
				if ((found->value >> i) & 1)
				{
					lua_pushstring(state, found->choices[i].c_str());
					lua_rawseti(state, -2, at++);
				}
			}
			break;
		}
		default:
			lua_pushinteger(state, static_cast<lua_Integer>(found->value));
		}
		return 1;
	}

	/// The `data` table of the data stage (D6): `data.abode`, `data.animal` and `data.tree`, whose `base:<name>`
	/// entries stand for the original's rows (by their names, spaces as `_`) and record each field a mod sets, and
	/// whose `<modid>:<name>` entries, made with data.copy, are the mod's variants. The game applies them to its tables
	/// as it reads info.dat (src/ModData.h)
	static constexpr std::array<const char*, 3> k_DataTables = {"abode", "animal", "tree"};

	/// A field's value as a data entry takes it
	struct DataValueOf
	{
		int64_t number {0};
		std::optional<std::string> text;
	};

	/// The longest text a field takes
	static constexpr size_t k_LongestDataText = 128;

	/// The fields that take a text, a variant's look: its mesh's path and its name; every other takes a number
	static constexpr std::array<std::string_view, 2> k_TextFields = {"mesh", "name"};

	/// A field's value as a data entry takes it: a whole number or a boolean, or, for a field of k_TextFields, a short
	/// text; anything else is an error
	static DataValueOf DataValue(lua_State* state, int index, const char* where, std::string_view field)
	{
		const bool takesText = std::ranges::find(k_TextFields, field) != k_TextFields.end();
		if (lua_type(state, index) == LUA_TBOOLEAN)
		{
			return {.number = lua_toboolean(state, index) != 0 ? 1 : 0};
		}
		if (lua_type(state, index) == LUA_TNUMBER && lua_isinteger(state, index) != 0)
		{
			return {.number = lua_tointeger(state, index)};
		}
		if (takesText && lua_type(state, index) == LUA_TSTRING)
		{
			size_t length = 0;
			const char* text = lua_tolstring(state, index, &length);
			if (length <= k_LongestDataText && std::string_view(text, length).find('\0') == std::string_view::npos)
			{
				return {.text = std::string(text, length)};
			}
		}
		if (takesText)
		{
			luaL_error(state,
			           "%s: a value is a whole number or a boolean (a fraction is in thousandths), or a text of up to %d bytes",
			           where, static_cast<int>(k_LongestDataText));
		}
		luaL_error(state, "%s: a value is a whole number or a boolean (a fraction is in thousandths)", where);
		return {};
	}

	static void InTheDataStage(lua_State* state, const char* what)
	{
		if (Self(state)._phase != Phase::Data)
		{
			luaL_error(state, "%s: the data table is changed only in the data stage (data.lua)", what);
		}
	}

	/// An original row's entry: setting a field records an edit, reading it gives what a mod set, or nil
	static int BaseRowIndex(lua_State* state)
	{
		// upvalue 3: the fields set so far
		lua_pushvalue(state, 2);
		lua_rawget(state, lua_upvalueindex(3));
		return 1;
	}

	static int BaseRowNewIndex(lua_State* state)
	{
		auto& mod = Self(state);
		const std::string table = lua_tostring(state, lua_upvalueindex(1));
		const std::string row = lua_tostring(state, lua_upvalueindex(2));
		const std::string where = "data." + table + "[\"" + row + "\"]";
		InTheDataStage(state, where.c_str());
		const char* field = lua_type(state, 2) == LUA_TSTRING ? lua_tostring(state, 2) : nullptr;
		if (field == nullptr || !IsFieldName(field))
		{
			return luaL_error(state, "%s: a field is a name (lower case letters, digits and _)", where.c_str());
		}
		auto value = DataValue(state, 3, where.c_str(), field);
		mod._data.push_back(
		    {.table = table, .row = row, .base = {}, .field = field, .value = value.number, .text = std::move(value.text)});
		lua_pushvalue(state, 2);
		lua_pushvalue(state, 3);
		lua_rawset(state, lua_upvalueindex(3));
		return 0;
	}

	/// A table's entry by key: a `base:` row's entry made the first time it is asked for
	static int DataTableIndex(lua_State* state)
	{
		if (lua_type(state, 2) != LUA_TSTRING || !std::string_view(lua_tostring(state, 2)).starts_with("base:"))
		{
			return 0;
		}
		lua_settop(state, 2);
		// the fields set so far, which both metamethods share
		lua_newtable(state);
		const int fields = lua_gettop(state);
		lua_newtable(state);
		lua_newtable(state);
		lua_pushvalue(state, lua_upvalueindex(1));
		lua_pushvalue(state, 2);
		lua_pushvalue(state, fields);
		lua_pushcclosure(state, &BaseRowNewIndex, 3);
		lua_setfield(state, -2, "__newindex");
		lua_pushvalue(state, lua_upvalueindex(1));
		lua_pushvalue(state, 2);
		lua_pushvalue(state, fields);
		lua_pushcclosure(state, &BaseRowIndex, 3);
		lua_setfield(state, -2, "__index");
		lua_setmetatable(state, -2);
		// the entry kept in the table for the next ask
		lua_pushvalue(state, 2);
		lua_pushvalue(state, -2);
		lua_rawset(state, 1);
		return 1;
	}

	/// A table's new entry: a variant of the mod's own, `<modid>:<name>`, made with data.copy
	static int DataTableNewIndex(lua_State* state)
	{
		auto& mod = Self(state);
		const std::string table = lua_tostring(state, lua_upvalueindex(1));
		const std::string where = "data." + table;
		InTheDataStage(state, where.c_str());
		if (mod._lookOnly)
		{
			if (mod._refusedCalls.insert(where).second)
			{
				mod.Log("error: " + where +
				        ": the mod says it changes only the look (affects: look), so it may not change play");
			}
			return luaL_error(state, "%s: the mod says it changes only the look (affects: look)", where.c_str());
		}
		const std::string id = lua_type(state, 2) == LUA_TSTRING ? lua_tostring(state, 2) : "";
		const std::string prefix = mod._id + ":";
		if (!id.starts_with(prefix) || !IsFieldName(std::string_view(id).substr(prefix.size())))
		{
			return luaL_error(state, "%s: a new entry is named %s<name> (lower case letters, digits and _)", where.c_str(),
			                  prefix.c_str());
		}
		if (lua_type(state, 3) != LUA_TTABLE || lua_getmetatable(state, 3) == 0)
		{
			return luaL_error(state, "%s[\"%s\"]: a new entry is made with data.copy", where.c_str(), id.c_str());
		}
		lua_getfield(state, LUA_REGISTRYINDEX, k_CopyKey);
		const bool copied = lua_rawequal(state, -1, -2) != 0;
		lua_pop(state, 2);
		if (!copied)
		{
			return luaL_error(state, "%s[\"%s\"]: a new entry is made with data.copy", where.c_str(), id.c_str());
		}
		lua_getfield(state, 3, "base");
		const std::string base = lua_tostring(state, -1);
		lua_pop(state, 1);
		mod._data.push_back({.table = table, .row = id, .base = base, .field = {}, .value = 0});
		lua_getfield(state, 3, "fields");
		for (const auto& key : SortedKeys(state, lua_gettop(state)))
		{
			PushKey(state, key);
			lua_rawget(state, -2);
			auto value = DataValue(state, -1, where.c_str(), key.text);
			mod._data.push_back({.table = table,
			                     .row = id,
			                     .base = base,
			                     .field = key.text,
			                     .value = value.number,
			                     .text = std::move(value.text)});
			lua_pop(state, 1);
		}
		lua_pop(state, 1);
		lua_rawset(state, 1);
		return 0;
	}

	/// data.copy(base, fields): a variant of an original row, with the fields it changes
	static int DataCopy(lua_State* state)
	{
		InTheDataStage(state, "data.copy");
		// its two arguments only, so that what it makes comes after them
		lua_settop(state, 2);
		const std::string base = luaL_checkstring(state, 1);
		if (!base.starts_with("base:"))
		{
			return luaL_error(state, "data.copy: \"%s\" is not a base id (base:<name>)", base.c_str());
		}
		if (!lua_isnoneornil(state, 2))
		{
			luaL_checktype(state, 2, LUA_TTABLE);
		}
		lua_newtable(state);
		lua_pushvalue(state, 1);
		lua_setfield(state, -2, "base");
		lua_newtable(state);
		if (lua_type(state, 2) == LUA_TTABLE)
		{
			for (const auto& key : SortedKeys(state, 2))
			{
				if (key.kind != TableKey::Kind::Text || !IsFieldName(key.text))
				{
					return luaL_error(state, "data.copy: a field is a name (lower case letters, digits and _)");
				}
				PushKey(state, key);
				lua_rawget(state, 2);
				static_cast<void>(DataValue(state, -1, "data.copy", key.text));
				lua_setfield(state, -2, key.text.c_str());
			}
		}
		lua_setfield(state, -2, "fields");
		lua_getfield(state, LUA_REGISTRYINDEX, k_CopyKey);
		lua_setmetatable(state, -2);
		return 1;
	}

	/// sdk.define.component(name, {fields}): a component of whole-number fields the mod keeps on things, saved with the
	/// game; while the mod loads only
	static int DefineComponent(lua_State* state)
	{
		auto& mod = Self(state);
		const std::string name = luaL_checkstring(state, 1);
		luaL_checktype(state, 2, LUA_TTABLE);
		if (mod._phase != Phase::Data)
		{
			return luaL_error(state, "sdk.define.component: definitions are made only in the data stage (data.lua)");
		}
		if (!IsFieldName(name))
		{
			return luaL_error(state, "sdk.define.component: \"%s\" is not a name (lower case letters, digits and _)",
			                  name.c_str());
		}
		if (mod._components.contains(name))
		{
			return luaL_error(state, "sdk.define.component: %s is declared twice", name.c_str());
		}
		ComponentDef def {.id = mod._id + ":" + name, .fields = {}};
		const lua_Integer count = luaL_len(state, 2);
		if (count < 1 || count > k_MostFields)
		{
			return luaL_error(state, "sdk.define.component: %s needs from 1 to 32 fields", name.c_str());
		}
		for (lua_Integer i = 1; i <= count; ++i)
		{
			const bool isText = lua_rawgeti(state, 2, i) == LUA_TSTRING;
			const std::string field = isText ? lua_tostring(state, -1) : std::string {};
			lua_pop(state, 1);
			if (!IsFieldName(field) || std::ranges::find(def.fields, field) != def.fields.end())
			{
				return luaL_error(state, "sdk.define.component: %s's field %d is not a new name", name.c_str(),
				                  static_cast<int>(i));
			}
			def.fields.push_back(field);
		}
		mod._components.emplace(name, static_cast<uint32_t>(mod._allComponents->size()));
		mod._allComponents->push_back(std::move(def));
		return 0;
	}

	/// A component of the mod's own and one of its fields, named by the arguments given
	struct FieldPlace
	{
		uint32_t component {0};
		uint32_t field {0};
		uint32_t fields {0};
	};
	static FieldPlace FieldOf(lua_State* state, int componentArgument, int fieldArgument)
	{
		const auto& mod = Self(state);
		const std::string name = luaL_checkstring(state, componentArgument);
		const auto found = mod._components.find(name);
		if (found == mod._components.end())
		{
			luaL_error(state, "sdk.state: the mod declared no component %s", name.c_str());
			return {};
		}
		const auto& def = mod._allComponents->at(found->second);
		FieldPlace place {.component = found->second, .field = 0, .fields = static_cast<uint32_t>(def.fields.size())};
		if (fieldArgument != 0)
		{
			const std::string field = luaL_checkstring(state, fieldArgument);
			const auto at = std::ranges::find(def.fields, field);
			if (at == def.fields.end())
			{
				luaL_error(state, "sdk.state: %s has no field %s", name.c_str(), field.c_str());
				return {};
			}
			place.field = static_cast<uint32_t>(std::distance(def.fields.begin(), at));
		}
		return place;
	}

	/// A thing's handle, as the first argument
	static uint32_t ThingOf(lua_State* state, int argument)
	{
		const lua_Integer thing = luaL_checkinteger(state, argument);
		luaL_argcheck(state, thing >= 0 && thing <= lua_Integer {UINT32_MAX}, argument, "a thing's handle is needed");
		return static_cast<uint32_t>(thing);
	}

	/// A list of up to k_ModSdkMostInfoLines texts of up to k_ModSdkMostInfoLine bytes at `argument`, one a line; empty
	/// for nil
	static std::string InfoLines(lua_State* state, int argument, const char* where)
	{
		if (lua_isnoneornil(state, argument))
		{
			return {};
		}
		luaL_checktype(state, argument, LUA_TTABLE);
		const auto count = static_cast<size_t>(lua_rawlen(state, argument));
		if (count > k_ModSdkMostInfoLines)
		{
			luaL_error(state, "%s: at most %d lines", where, static_cast<int>(k_ModSdkMostInfoLines));
		}
		std::string lines;
		for (size_t i = 1; i <= count; ++i)
		{
			lua_rawgeti(state, argument, static_cast<lua_Integer>(i));
			size_t length = 0;
			const char* text = lua_type(state, -1) == LUA_TSTRING ? lua_tolstring(state, -1, &length) : nullptr;
			if (text == nullptr || length > k_ModSdkMostInfoLine ||
			    std::string_view(text, length).find('\n') != std::string_view::npos)
			{
				luaL_error(state, "%s: each line a text of up to %d bytes, with no line break", where,
				           static_cast<int>(k_ModSdkMostInfoLine));
			}
			lines += (i > 1 ? "\n" : "") + std::string(text, length);
			lua_pop(state, 1);
		}
		return lines;
	}

	/// sdk.ui.info(lines): the mod's own panel, a list of up to 12 texts shown on its page of the Mods tab (nil takes it
	/// off), in the turn. Drawing only: never saved, hashed or read by the game
	static int UiInfo(lua_State* state)
	{
		InTheTurn(state, "sdk.ui.info");
		const auto& mod = Self(state);
		const auto lines = InfoLines(state, 1, "sdk.ui.info");
		if (mod._host->setInfo != nullptr)
		{
			mod._host->setInfo(mod._host->context, mod._id.c_str(), k_ModSdkNoThing, lines.c_str());
		}
		return 0;
	}

	/// sdk.ui.thing_info(thing, lines): a thing's lines of the mod's, shown while the hand points at it (nil takes them
	/// off), in the turn. Drawing only
	static int UiThingInfo(lua_State* state)
	{
		InTheTurn(state, "sdk.ui.thing_info");
		const auto& mod = Self(state);
		const auto thing = ThingOf(state, 1);
		const auto lines = InfoLines(state, 2, "sdk.ui.thing_info");
		if (mod._host->setInfo != nullptr)
		{
			mod._host->setInfo(mod._host->context, mod._id.c_str(), thing, lines.c_str());
		}
		return 0;
	}

	/// The mod's state of things changes only in the turn, on every machine alike
	static void InTheTurn(lua_State* state, const char* function)
	{
		if (Self(state)._phase != Phase::Turn)
		{
			luaL_error(state, "%s: things are read and changed only in the turn", function);
		}
	}

	/// sdk.state.get(thing, component, field): the field's number, nil when the thing has no such component or is gone
	static int StateGet(lua_State* state)
	{
		InTheTurn(state, "sdk.state.get");
		const auto& mod = Self(state);
		const auto thing = ThingOf(state, 1);
		const auto place = FieldOf(state, 2, 3);
		int64_t value = 0;
		if (mod._host->getField != nullptr &&
		    mod._host->getField(mod._host->context, thing, place.component, place.field, &value) == 1)
		{
			lua_pushinteger(state, static_cast<lua_Integer>(value));
		}
		else
		{
			lua_pushnil(state);
		}
		return 1;
	}

	/// sdk.state.set(thing, component, field, value): a whole number or a boolean; true when kept, false when the
	/// thing is gone
	static int StateSet(lua_State* state)
	{
		InTheTurn(state, "sdk.state.set");
		const auto& mod = Self(state);
		const auto thing = ThingOf(state, 1);
		const auto place = FieldOf(state, 2, 3);
		const int64_t value = lua_type(state, 4) == LUA_TBOOLEAN ? (lua_toboolean(state, 4) != 0 ? 1 : 0)
		                                                         : static_cast<int64_t>(luaL_checkinteger(state, 4));
		const bool kept = mod._host->setField != nullptr && mod._host->setField(mod._host->context, thing, place.component,
		                                                                        place.fields, place.field, value) == 0;
		lua_pushboolean(state, kept ? 1 : 0);
		return 1;
	}

	/// sdk.state.remove(thing, component): true when done, false when the thing is gone
	static int StateRemove(lua_State* state)
	{
		InTheTurn(state, "sdk.state.remove");
		const auto& mod = Self(state);
		const auto thing = ThingOf(state, 1);
		const auto place = FieldOf(state, 2, 0);
		const bool done = mod._host->removeComponent != nullptr &&
		                  mod._host->removeComponent(mod._host->context, thing, place.component) == 0;
		lua_pushboolean(state, done ? 1 : 0);
		return 1;
	}

	/// sdk.world.towns(): the land's towns' handles, in the game's own order
	static int WorldTowns(lua_State* state)
	{
		InTheTurn(state, "sdk.world.towns");
		const auto& mod = Self(state);
		std::vector<uint32_t> towns;
		if (mod._host->towns != nullptr)
		{
			mod._host->towns(
			    mod._host->context,
			    [](uint32_t thing, void* context) { static_cast<std::vector<uint32_t>*>(context)->push_back(thing); }, &towns);
		}
		lua_createtable(state, static_cast<int>(towns.size()), 0);
		for (size_t i = 0; i < towns.size(); ++i)
		{
			lua_pushinteger(state, static_cast<lua_Integer>(towns[i]));
			lua_rawseti(state, -2, static_cast<lua_Integer>(i + 1));
		}
		return 1;
	}

	/// sdk.world.build(variant, x, z[, angle]): a building variant's plan laid at x, z (thousandths of the game's unit)
	/// turned by angle (thousandths of a radian, 0 when not given), of the town nearest it, through the game's own
	/// placement, and its scaffold made for the town's builders; the building being built, or nil and why not
	static int WorldBuild(lua_State* state)
	{
		InTheTurn(state, "sdk.world.build");
		const auto& mod = Self(state);
		const std::string variant = luaL_checkstring(state, 1);
		const auto x = luaL_checkinteger(state, 2);
		const auto z = luaL_checkinteger(state, 3);
		const auto angle = luaL_optinteger(state, 4, 0);
		uint32_t thing = 0;
		const int built = mod._host->buildVariant != nullptr
		                      ? mod._host->buildVariant(mod._host->context, variant.c_str(), x, z, angle, &thing)
		                      : k_ModSdkNotMade;
		if (built == k_ModSdkMade)
		{
			lua_pushinteger(state, static_cast<lua_Integer>(thing));
			return 1;
		}
		lua_pushnil(state);
		switch (built)
		{
		case k_ModSdkNoVariant:
			lua_pushfstring(state, "sdk.world.build: no mod made a variant %s", variant.c_str());
			break;
		case k_ModSdkNotMadeYet:
			lua_pushfstring(state, "sdk.world.build: %s is no building", variant.c_str());
			break;
		default:
			lua_pushfstring(state, "sdk.world.build: %s cannot be built there", variant.c_str());
			break;
		}
		return 2;
	}

	/// sdk.world.make(variant, x, z): a thing of a variant, made on the land at x, z (thousandths of the game's unit);
	/// its handle, or nil and why not
	static int WorldMake(lua_State* state)
	{
		InTheTurn(state, "sdk.world.make");
		const auto& mod = Self(state);
		const std::string variant = luaL_checkstring(state, 1);
		const auto x = luaL_checkinteger(state, 2);
		const auto z = luaL_checkinteger(state, 3);
		uint32_t thing = 0;
		const int made = mod._host->makeVariant != nullptr
		                     ? mod._host->makeVariant(mod._host->context, variant.c_str(), x, z, &thing)
		                     : k_ModSdkNotMade;
		if (made == k_ModSdkMade)
		{
			lua_pushinteger(state, static_cast<lua_Integer>(thing));
			return 1;
		}
		lua_pushnil(state);
		switch (made)
		{
		case k_ModSdkNoVariant:
			lua_pushfstring(state,
			                std::string_view(variant).starts_with("base:") ? "sdk.world.make: the game has no animal %s"
			                                                               : "sdk.world.make: no mod made a variant %s",
			                variant.c_str());
			break;
		case k_ModSdkNotMadeYet:
			lua_pushfstring(state, "sdk.world.make: %s's things are not made for a mod yet (only animals and buildings)",
			                variant.c_str());
			break;
		default:
			lua_pushfstring(state, "sdk.world.make: %s could not be made there", variant.c_str());
			break;
		}
		return 2;
	}

	/// sdk.world.make_flock(variant, x, z, count): a flock of things of a variant made about x, z (thousandths), in the
	/// turn; a list of their handles, or nil and why not
	static int WorldMakeFlock(lua_State* state)
	{
		InTheTurn(state, "sdk.world.make_flock");
		const auto& mod = Self(state);
		const std::string variant = luaL_checkstring(state, 1);
		const auto x = luaL_checkinteger(state, 2);
		const auto z = luaL_checkinteger(state, 3);
		const auto count = luaL_checkinteger(state, 4);
		luaL_argcheck(state, count >= 1 && count <= lua_Integer {k_ModSdkMostInAFlock}, 4, "from 1 to 16 things");
		std::array<uint32_t, k_ModSdkMostInAFlock> things {};
		uint32_t made = 0;
		const int result = mod._host->makeFlock != nullptr
		                       ? mod._host->makeFlock(mod._host->context, variant.c_str(), x, z, static_cast<uint32_t>(count),
		                                              things.data(), &made)
		                       : k_ModSdkNotMade;
		if (result != k_ModSdkMade)
		{
			lua_pushnil(state);
			lua_pushfstring(state, "sdk.world.make_flock: %s could not be made there", variant.c_str());
			return 2;
		}
		lua_createtable(state, static_cast<int>(made), 0);
		for (uint32_t i = 0; i < made; ++i)
		{
			lua_pushinteger(state, static_cast<lua_Integer>(things.at(i)));
			lua_rawseti(state, -2, static_cast<lua_Integer>(i + 1));
		}
		return 1;
	}

	/// sdk.world.join_flock(thing, other): the animal joins the flock the other animal is in, in the turn; true, or
	/// nil and why not
	static int WorldJoinFlock(lua_State* state)
	{
		InTheTurn(state, "sdk.world.join_flock");
		const auto& mod = Self(state);
		const auto thing = luaL_checkinteger(state, 1);
		const auto other = luaL_checkinteger(state, 2);
		const bool handles = thing >= 0 && thing <= lua_Integer {UINT32_MAX} && other >= 0 && other <= lua_Integer {UINT32_MAX};
		const int result =
		    !handles ? 1
		    : mod._host->joinFlock != nullptr
		        ? mod._host->joinFlock(mod._host->context, static_cast<uint32_t>(thing), static_cast<uint32_t>(other))
		        : 1;
		if (result == 0)
		{
			lua_pushboolean(state, 1);
			return 1;
		}
		lua_pushnil(state);
		lua_pushstring(state, result == 2 ? "sdk.world.join_flock: the other animal is in no flock"
		                                  : "sdk.world.join_flock: one of them is gone or is no animal");
		return 2;
	}

	/// sdk.world.flock_of(thing): the flock a living is in, as a handle, in the turn; nil for none
	static int WorldFlockOf(lua_State* state)
	{
		InTheTurn(state, "sdk.world.flock_of");
		const auto& mod = Self(state);
		const auto thing = luaL_checkinteger(state, 1);
		uint32_t flock = 0;
		if (thing >= 0 && thing <= lua_Integer {UINT32_MAX} && mod._host->flockOf != nullptr &&
		    mod._host->flockOf(mod._host->context, static_cast<uint32_t>(thing), &flock) != 0)
		{
			lua_pushinteger(state, static_cast<lua_Integer>(flock));
			return 1;
		}
		lua_pushnil(state);
		return 1;
	}

	/// sdk.world.building_of(thing): a building's state, in the turn: { built = true or false, percent (thousandths
	/// built), town (its town's key, nil for none), food, wood }; nil for a thing gone or no building
	static int WorldBuildingOf(lua_State* state)
	{
		InTheTurn(state, "sdk.world.building_of");
		const auto& mod = Self(state);
		const auto thing = luaL_checkinteger(state, 1);
		ModSdkBuilding building {};
		if (thing < 0 || thing > lua_Integer {UINT32_MAX} || mod._host->buildingOf == nullptr ||
		    mod._host->buildingOf(mod._host->context, static_cast<uint32_t>(thing), &building) == 0)
		{
			lua_pushnil(state);
			return 1;
		}
		lua_createtable(state, 0, 5);
		lua_pushboolean(state, building.built != 0 ? 1 : 0);
		lua_setfield(state, -2, "built");
		lua_pushinteger(state, static_cast<lua_Integer>(building.percent));
		lua_setfield(state, -2, "percent");
		if (building.town != k_ModSdkNoThing)
		{
			lua_pushinteger(state, static_cast<lua_Integer>(building.town));
			lua_setfield(state, -2, "town");
		}
		lua_pushinteger(state, static_cast<lua_Integer>(building.food));
		lua_setfield(state, -2, "food");
		lua_pushinteger(state, static_cast<lua_Integer>(building.wood));
		lua_setfield(state, -2, "wood");
		return 1;
	}

	/// sdk.world.place_of(thing): where a thing is, x and z in thousandths, in the turn; nil for a thing gone
	static int WorldPlaceOf(lua_State* state)
	{
		InTheTurn(state, "sdk.world.place_of");
		const auto& mod = Self(state);
		const auto thing = luaL_checkinteger(state, 1);
		int64_t x = 0;
		int64_t z = 0;
		if (thing >= 0 && thing <= lua_Integer {UINT32_MAX} && mod._host->placeOf != nullptr &&
		    mod._host->placeOf(mod._host->context, static_cast<uint32_t>(thing), &x, &z) != 0)
		{
			lua_pushinteger(state, static_cast<lua_Integer>(x));
			lua_pushinteger(state, static_cast<lua_Integer>(z));
			return 2;
		}
		lua_pushnil(state);
		return 1;
	}

	/// sdk.world.read(x, z): what the land is at x, z (thousandths), in the turn, as serapeum_library.land reads it: a table
	/// of its `biome`, `ground` (the terrain material's name), `water`, `coast`, `ambient`, `slope` (thousandths of a degree),
	/// `altitude` (thousandths of the land's units), `fresh_water` (thousandths of a metre; nil for none within 100 m),
	/// `colour` (`green`, `brown`, `light`, `sand`, `dark`, 0 to 1000, and `near_white`) and `figure` (0 to 1000); nil off
	/// the land. Whole numbers only, so every machine reads the same
	static int WorldRead(lua_State* state)
	{
		InTheTurn(state, "sdk.world.read");
		const auto& mod = Self(state);
		const auto x = luaL_checkinteger(state, 1);
		const auto z = luaL_checkinteger(state, 2);
		ModSdkReading reading {};
		if (mod._host->readAt == nullptr || mod._host->readAt(mod._host->context, x, z, &reading) == 0)
		{
			lua_pushnil(state);
			return 1;
		}
		const auto named = [state](const char* field, const auto& names, uint32_t index) {
			lua_pushstring(state, index < names.size() ? names.at(index) : "none");
			lua_setfield(state, -2, field);
		};
		const auto number = [state](const char* field, int64_t value) {
			lua_pushinteger(state, static_cast<lua_Integer>(value));
			lua_setfield(state, -2, field);
		};
		lua_newtable(state);
		named("biome", k_ModSdkBiomes, reading.biome);
		named("ground", k_ModSdkGrounds, reading.material);
		// the land's words there, themselves (sdk.world.words); none without any
		const auto word = [state](const char* field, std::span<const ModSdkWord> words, uint32_t index) {
			lua_pushstring(state, index > 0 && index <= words.size() ? words[index - 1].word : "none");
			lua_setfield(state, -2, field);
		};
		word("biome_word", k_ModSdkBiomeWords, reading.biomeWord);
		word("ground_word", k_ModSdkGroundWords, reading.groundWord);
		named("ambient", k_ModSdkAmbients, (reading.flags >> k_ModSdkAmbientShift) & 0xFU);
		lua_pushboolean(state, (reading.flags & k_ModSdkGroundWater) != 0 ? 1 : 0);
		lua_setfield(state, -2, "water");
		lua_pushboolean(state, (reading.flags & k_ModSdkGroundCoast) != 0 ? 1 : 0);
		lua_setfield(state, -2, "coast");
		number("slope", reading.slope);
		number("altitude", reading.altitude);
		if (reading.freshWater < k_ModSdkFarFromWater)
		{
			number("fresh_water", reading.freshWater);
		}
		lua_newtable(state);
		number("green", reading.green);
		number("brown", reading.brown);
		number("light", reading.light);
		number("sand", reading.sand);
		number("dark", reading.dark);
		lua_pushboolean(state, reading.nearWhite);
		lua_setfield(state, -2, "near_white");
		lua_setfield(state, -2, "colour");
		number("figure", reading.figure);
		return 1;
	}

	/// sdk.world.ground(x, z): the ground at x, z (thousandths), in the turn: its terrain material's name (`grass`,
	/// `wet_sand`...) and a table of its cell's `water`, `coast` and `ambient` (`sea`, `jungle`...); nil off the land
	static int WorldGround(lua_State* state)
	{
		InTheTurn(state, "sdk.world.ground");
		const auto& mod = Self(state);
		const auto x = luaL_checkinteger(state, 1);
		const auto z = luaL_checkinteger(state, 2);
		uint32_t material = 0;
		uint32_t flags = 0;
		if (mod._host->groundAt == nullptr || mod._host->groundAt(mod._host->context, x, z, &material, &flags) == 0)
		{
			lua_pushnil(state);
			return 1;
		}
		lua_pushstring(state, material < k_ModSdkGrounds.size() ? k_ModSdkGrounds.at(material) : "none");
		lua_createtable(state, 0, 3);
		lua_pushboolean(state, (flags & k_ModSdkGroundWater) != 0 ? 1 : 0);
		lua_setfield(state, -2, "water");
		lua_pushboolean(state, (flags & k_ModSdkGroundCoast) != 0 ? 1 : 0);
		lua_setfield(state, -2, "coast");
		const auto ambient = (flags >> k_ModSdkAmbientShift) & 0xFU;
		lua_pushstring(state, ambient < k_ModSdkAmbients.size() ? k_ModSdkAmbients.at(ambient) : "none");
		lua_setfield(state, -2, "ambient");
		return 2;
	}

	/// A resource's name as the stores take it: "food" or "wood"; raises the error otherwise
	static int ResourceArgument(lua_State* state, int index, const char* where)
	{
		const std::string name = luaL_checkstring(state, index);
		if (name == "food")
		{
			return k_ModSdkFood;
		}
		if (name == "wood")
		{
			return k_ModSdkWood;
		}
		return luaL_error(state, "%s: a resource is \"food\" or \"wood\", not \"%s\"", where, name.c_str());
	}

	/// sdk.world.stores(town): the food and the wood the town's storage pit holds, { food = ..., wood = ... }, in the
	/// turn; nil for a town gone or one with no storage pit
	static int WorldStores(lua_State* state)
	{
		InTheTurn(state, "sdk.world.stores");
		const auto& mod = Self(state);
		const auto town = ThingOf(state, 1);
		uint32_t food = 0;
		uint32_t wood = 0;
		if (mod._host->storesOf == nullptr || mod._host->storesOf(mod._host->context, town, &food, &wood) == 0)
		{
			lua_pushnil(state);
			return 1;
		}
		lua_createtable(state, 0, 2);
		lua_pushinteger(state, food);
		lua_setfield(state, -2, "food");
		lua_pushinteger(state, wood);
		lua_setfield(state, -2, "wood");
		return 1;
	}

	/// sdk.world.change_stores(town, "food" | "wood", amount): the amount put into the town's store (above 0) or taken
	/// from it (below 0), as much as it takes or holds, in the turn; what changed, signed, or nil for no such store
	static int WorldChangeStores(lua_State* state)
	{
		InTheTurn(state, "sdk.world.change_stores");
		const auto& mod = Self(state);
		const auto town = ThingOf(state, 1);
		const int resource = ResourceArgument(state, 2, "sdk.world.change_stores");
		const auto amount = luaL_checkinteger(state, 3);
		int64_t changed = 0;
		if (mod._host->changeStores == nullptr ||
		    mod._host->changeStores(mod._host->context, town, resource, amount, &changed) == 0)
		{
			lua_pushnil(state);
			return 1;
		}
		lua_pushinteger(state, changed);
		return 1;
	}

	/// sdk.world.move_stores(from, to, "food" | "wood", amount): at most the amount moved from one town's store to
	/// another's in one step, as much as the first holds and the second takes, in the turn; what moved, or nil when either
	/// is not a town with a store
	static int WorldMoveStores(lua_State* state)
	{
		InTheTurn(state, "sdk.world.move_stores");
		const auto& mod = Self(state);
		const auto from = ThingOf(state, 1);
		const auto to = ThingOf(state, 2);
		const int resource = ResourceArgument(state, 3, "sdk.world.move_stores");
		const auto amount = luaL_checkinteger(state, 4);
		if (amount < 0 || amount > lua_Integer {UINT32_MAX})
		{
			return luaL_error(state, "sdk.world.move_stores: an amount is a whole number from 0");
		}
		uint32_t moved = 0;
		if (mod._host->moveStores == nullptr ||
		    mod._host->moveStores(mod._host->context, from, to, resource, static_cast<uint32_t>(amount), &moved) == 0)
		{
			lua_pushnil(state);
			return 1;
		}
		lua_pushinteger(state, moved);
		return 1;
	}

	/// sdk.world.send(thing, x, z): a villager or an animal sent to x, z (thousandths) by the game's own walk, in the
	/// turn; true, or nil and why not. Its arrival is sdk.on.arrived's, its going while sent sdk.on.lost's
	static int WorldSend(lua_State* state)
	{
		InTheTurn(state, "sdk.world.send");
		const auto& mod = Self(state);
		const auto thing = ThingOf(state, 1);
		const auto x = luaL_checkinteger(state, 2);
		const auto z = luaL_checkinteger(state, 3);
		const int sent = mod._host->sendThing != nullptr
		                     ? mod._host->sendThing(mod._host->context, mod._id.c_str(), thing, x, z)
		                     : k_ModSdkCannotWalk;
		if (sent == k_ModSdkSent)
		{
			lua_pushboolean(state, 1);
			return 1;
		}
		lua_pushnil(state);
		lua_pushstring(state, sent == k_ModSdkThingGone ? "sdk.world.send: the thing is gone"
		                      : sent == k_ModSdkNotLiving
		                          ? "sdk.world.send: only a villager or an animal walks"
		                          : "sdk.world.send: it cannot walk now (held, flying, drowning or off the land)");
		return 2;
	}

	/// sdk.world.release(thing): a thing this mod sent goes back to its own life, in the turn; true, or nil and why not
	static int WorldRelease(lua_State* state)
	{
		InTheTurn(state, "sdk.world.release");
		const auto& mod = Self(state);
		const auto thing = ThingOf(state, 1);
		const int released = mod._host->releaseThing != nullptr
		                         ? mod._host->releaseThing(mod._host->context, mod._id.c_str(), thing)
		                         : k_ModSdkNotSent;
		if (released == k_ModSdkSent)
		{
			lua_pushboolean(state, 1);
			return 1;
		}
		lua_pushnil(state);
		lua_pushstring(state, released == k_ModSdkThingGone ? "sdk.world.release: the thing is gone"
		                                                    : "sdk.world.release: this mod did not send it, or it flies");
		return 2;
	}

	/// sdk.world.set_drawn_depth(thing, depth): one of this mod's variants drawn `depth` thousandths of a metre lower than
	/// it stands (0 back up), in the turn: drawing only, its place for the game unchanged; true, or nil and why not
	static int WorldSetDrawnDepth(lua_State* state)
	{
		InTheTurn(state, "sdk.world.set_drawn_depth");
		const auto& mod = Self(state);
		const auto thing = ThingOf(state, 1);
		const auto depth = luaL_checkinteger(state, 2);
		constexpr lua_Integer k_DeepestDrawn = 100000;
		if (depth < 0 || depth > k_DeepestDrawn)
		{
			return luaL_error(state, "sdk.world.set_drawn_depth: a depth is 0 to %d thousandths of a metre",
			                  static_cast<int>(k_DeepestDrawn));
		}
		const int set = mod._host->setDrawnDepth != nullptr
		                    ? mod._host->setDrawnDepth(mod._host->context, mod._id.c_str(), thing, depth)
		                    : k_ModSdkNotSent;
		if (set == k_ModSdkSent)
		{
			lua_pushboolean(state, 1);
			return 1;
		}
		lua_pushnil(state);
		lua_pushstring(state, set == k_ModSdkThingGone ? "sdk.world.set_drawn_depth: the thing is gone"
		                                               : "sdk.world.set_drawn_depth: it is not one of this mod's variants");
		return 2;
	}

	/// sdk.world.remove(thing): one of this mod's variants taken off the land, as a land script deletes a thing, in the
	/// turn; true, or nil and why not
	static int WorldRemove(lua_State* state)
	{
		InTheTurn(state, "sdk.world.remove");
		const auto& mod = Self(state);
		const auto thing = ThingOf(state, 1);
		const int removed = mod._host->removeThing != nullptr
		                        ? mod._host->removeThing(mod._host->context, mod._id.c_str(), thing)
		                        : k_ModSdkNotSent;
		if (removed == k_ModSdkSent)
		{
			lua_pushboolean(state, 1);
			return 1;
		}
		lua_pushnil(state);
		lua_pushstring(state, removed == k_ModSdkThingGone ? "sdk.world.remove: the thing is gone"
		                                                   : "sdk.world.remove: it is not one of this mod's variants");
		return 2;
	}

	/// A list of handles the host gives, as a Lua array
	static void PushHandles(lua_State* state, const std::vector<uint32_t>& things)
	{
		lua_createtable(state, static_cast<int>(things.size()), 0);
		for (size_t i = 0; i < things.size(); ++i)
		{
			lua_pushinteger(state, static_cast<lua_Integer>(things[i]));
			lua_rawseti(state, -2, static_cast<lua_Integer>(i + 1));
		}
	}

	/// sdk.world.set_owner(thing, owner): a thing given an owner, another thing (nil takes the owner off), kept through a
	/// save and a load, in the turn; true, or nil and why not. The game's logic never reads it: a house's animals, a
	/// villager's tools
	static int WorldSetOwner(lua_State* state)
	{
		InTheTurn(state, "sdk.world.set_owner");
		const auto& mod = Self(state);
		const auto thing = ThingOf(state, 1);
		const auto owner = lua_isnoneornil(state, 2) ? k_ModSdkNoThing : ThingOf(state, 2);
		const int set = mod._host->setOwner != nullptr ? mod._host->setOwner(mod._host->context, mod._id.c_str(), thing, owner)
		                                               : k_ModSdkThingGone;
		if (set == k_ModSdkSent)
		{
			lua_pushboolean(state, 1);
			return 1;
		}
		lua_pushnil(state);
		lua_pushstring(state, "sdk.world.set_owner: the thing or its owner is gone");
		return 2;
	}

	/// sdk.world.owner_of(thing): its owner, in the turn; nil for none
	static int WorldOwnerOf(lua_State* state)
	{
		InTheTurn(state, "sdk.world.owner_of");
		const auto& mod = Self(state);
		const auto thing = ThingOf(state, 1);
		uint32_t owner = 0;
		if (mod._host->ownerOf == nullptr || mod._host->ownerOf(mod._host->context, thing, &owner) == 0)
		{
			lua_pushnil(state);
			return 1;
		}
		lua_pushinteger(state, static_cast<lua_Integer>(owner));
		return 1;
	}

	/// sdk.world.owned_by(owner): the things whose owner it is, by their handles in increasing order, in the turn
	static int WorldOwnedBy(lua_State* state)
	{
		InTheTurn(state, "sdk.world.owned_by");
		const auto& mod = Self(state);
		const auto owner = ThingOf(state, 1);
		std::vector<uint32_t> owned;
		if (mod._host->eachOwned != nullptr)
		{
			mod._host->eachOwned(
			    mod._host->context, owner,
			    [](uint32_t thing, void* context) { static_cast<std::vector<uint32_t>*>(context)->push_back(thing); }, &owned);
		}
		PushHandles(state, owned);
		return 1;
	}

	/// The villagers a host function gives of a building, as a list of handles; nil for a thing gone or no building
	static int VillagersOfBuilding(lua_State* state, const char* where,
	                               int (*of)(void*, uint32_t, void (*)(uint32_t, void*), void*))
	{
		InTheTurn(state, where);
		const auto& mod = Self(state);
		const auto building = ThingOf(state, 1);
		std::vector<uint32_t> villagers;
		if (of == nullptr ||
		    of(
		        mod._host->context, building,
		        [](uint32_t thing, void* context) { static_cast<std::vector<uint32_t>*>(context)->push_back(thing); },
		        &villagers) == 0)
		{
			lua_pushnil(state);
			return 1;
		}
		PushHandles(state, villagers);
		return 1;
	}

	/// sdk.world.residents_of(building): the villagers whose home it is, by their handles in increasing order, in the
	/// turn; nil for a thing gone or no building
	static int WorldResidentsOf(lua_State* state)
	{
		return VillagersOfBuilding(state, "sdk.world.residents_of", Self(state)._host->residentsOf);
	}

	/// sdk.world.workers_of(building): the villagers working at it (their job's work on it, or building it), by their
	/// handles in increasing order, in the turn; nil for a thing gone or no building
	static int WorldWorkersOf(lua_State* state)
	{
		return VillagersOfBuilding(state, "sdk.world.workers_of", Self(state)._host->workersOf);
	}

	/// sdk.world.make_object(name, x, z[, angle]): a mobile object or mobile static of the game's tables (`base:<name>`,
	/// its info.dat name, spaces as _) made on the land at x, z (thousandths) turned by angle (thousandths of a radian), in the
	/// turn; its handle, or nil and why not
	static int WorldMakeObject(lua_State* state)
	{
		InTheTurn(state, "sdk.world.make_object");
		const auto& mod = Self(state);
		const std::string name = luaL_checkstring(state, 1);
		const auto x = luaL_checkinteger(state, 2);
		const auto z = luaL_checkinteger(state, 3);
		const auto angle = luaL_optinteger(state, 4, 0);
		uint32_t thing = 0;
		const int made = mod._host->makeObject != nullptr
		                     ? mod._host->makeObject(mod._host->context, name.c_str(), x, z, angle, &thing)
		                     : k_ModSdkNotMade;
		if (made == k_ModSdkMade)
		{
			lua_pushinteger(state, static_cast<lua_Integer>(thing));
			return 1;
		}
		lua_pushnil(state);
		lua_pushfstring(state,
		                made == k_ModSdkNoVariant ? "sdk.world.make_object: the game has no mobile object or static %s"
		                                          : "sdk.world.make_object: %s could not be made there",
		                name.c_str());
		return 2;
	}

	/// sdk.world.attach(thing, living, across, ahead): a mobile static or object attached to a villager, an animal or a
	/// creature at that offset in its frame (thousandths), following it at each mods' step until detached or the living
	/// goes, in the turn; true, or nil and why not
	static int WorldAttach(lua_State* state)
	{
		InTheTurn(state, "sdk.world.attach");
		const auto& mod = Self(state);
		const auto thing = ThingOf(state, 1);
		const auto living = ThingOf(state, 2);
		const auto across = luaL_optinteger(state, 3, 0);
		const auto ahead = luaL_optinteger(state, 4, 0);
		const int attached = mod._host->attach != nullptr
		                         ? mod._host->attach(mod._host->context, mod._id.c_str(), thing, living, across, ahead)
		                         : k_ModSdkThingGone;
		if (attached == k_ModSdkSent)
		{
			lua_pushboolean(state, 1);
			return 1;
		}
		lua_pushnil(state);
		lua_pushstring(state, attached == k_ModSdkNotAttachable
		                          ? "sdk.world.attach: a mobile static or object is attached to a villager, an animal or a "
		                            "creature"
		                          : "sdk.world.attach: the thing or the living is gone");
		return 2;
	}

	/// sdk.world.detach(thing): the thing left where it stands, in the turn; true, or nil for one attached to none
	static int WorldDetach(lua_State* state)
	{
		InTheTurn(state, "sdk.world.detach");
		const auto& mod = Self(state);
		const auto thing = ThingOf(state, 1);
		if (mod._host->detach != nullptr && mod._host->detach(mod._host->context, thing) == k_ModSdkSent)
		{
			lua_pushboolean(state, 1);
			return 1;
		}
		lua_pushnil(state);
		return 1;
	}

	/// sdk.world.home_of(villager): the villager's home, in the turn; nil for a thing gone, no villager, or one with none
	static int WorldHomeOf(lua_State* state)
	{
		InTheTurn(state, "sdk.world.home_of");
		const auto& mod = Self(state);
		const auto villager = ThingOf(state, 1);
		uint32_t home = 0;
		if (mod._host->homeOf != nullptr && mod._host->homeOf(mod._host->context, villager, &home) != 0)
		{
			lua_pushinteger(state, static_cast<lua_Integer>(home));
			return 1;
		}
		lua_pushnil(state);
		return 1;
	}

	/// sdk.world.flock_members(flock): the flock's members from its head, in the turn; nil for a thing that is no flock
	static int WorldFlockMembers(lua_State* state)
	{
		InTheTurn(state, "sdk.world.flock_members");
		const auto& mod = Self(state);
		const auto flock = ThingOf(state, 1);
		std::vector<uint32_t> members;
		if (mod._host->flockMembers == nullptr ||
		    mod._host->flockMembers(
		        mod._host->context, flock,
		        [](uint32_t thing, void* context) { static_cast<std::vector<uint32_t>*>(context)->push_back(thing); },
		        &members) == 0)
		{
			lua_pushnil(state);
			return 1;
		}
		PushHandles(state, members);
		return 1;
	}

	/// sdk.world.job_of(villager): its job, by name (`none`, `farmer`, `forester`... k_ModSdkJobs), in the turn; nil for a
	/// thing gone or no villager
	static int WorldJobOf(lua_State* state)
	{
		InTheTurn(state, "sdk.world.job_of");
		const auto& mod = Self(state);
		const auto thing = ThingOf(state, 1);
		uint32_t job = 0;
		if (mod._host->jobOf == nullptr || mod._host->jobOf(mod._host->context, thing, &job) == 0 || job >= k_ModSdkJobs.size())
		{
			lua_pushnil(state);
			return 1;
		}
		lua_pushstring(state, k_ModSdkJobs.at(job));
		return 1;
	}

	/// sdk.world.set_job(villager, job): the villager given a job by name as the land scripts give one (`none` makes it
	/// an ordinary villager again), in the turn; true, or nil and why not
	static int WorldSetJob(lua_State* state)
	{
		InTheTurn(state, "sdk.world.set_job");
		const auto& mod = Self(state);
		const auto thing = ThingOf(state, 1);
		const std::string name = luaL_checkstring(state, 2);
		const auto found = std::find_if(k_ModSdkJobs.begin(), k_ModSdkJobs.begin() + k_ModSdkJobsGiven,
		                                [&name](const char* job) { return name == job; });
		if (found == k_ModSdkJobs.begin() + k_ModSdkJobsGiven)
		{
			return luaL_error(state,
			                  "sdk.world.set_job: %s is not a job a mod gives (none, farmer, forester, fisherman, "
			                  "builder, breeder, protection, missionary, craftsman, trader)",
			                  name.c_str());
		}
		const auto job = static_cast<uint32_t>(std::distance(k_ModSdkJobs.begin(), found));
		const int set = mod._host->setJob != nullptr ? mod._host->setJob(mod._host->context, thing, job) : k_ModSdkNotLiving;
		if (set == k_ModSdkSent)
		{
			lua_pushboolean(state, 1);
			return 1;
		}
		lua_pushnil(state);
		lua_pushstring(state, set == k_ModSdkThingGone ? "sdk.world.set_job: the thing is gone"
		                                               : "sdk.world.set_job: only a villager has a job");
		return 2;
	}

	/// sdk.world.size(): the land's side in thousandths of a metre, from the land itself (a bigger land has a bigger
	/// one), 0 for none; at any time
	static int WorldSize(lua_State* state)
	{
		const auto& mod = Self(state);
		lua_pushinteger(state, mod._host->landSide != nullptr ? mod._host->landSide(mod._host->context) : 0);
		return 1;
	}

	/// sdk.world.lands(): the game's lands, each { file (its file's stem), name (its readable name) }, in the SDK's order
	/// (k_ModSdkLands): the names a retexture mod's folders and settings go by
	static int WorldLands(lua_State* state)
	{
		lua_createtable(state, static_cast<int>(k_ModSdkLands.size()), 0);
		for (size_t i = 0; i < k_ModSdkLands.size(); ++i)
		{
			lua_createtable(state, 0, 2);
			lua_pushstring(state, k_ModSdkLands.at(i).file);
			lua_setfield(state, -2, "file");
			lua_pushstring(state, k_ModSdkLands.at(i).name);
			lua_setfield(state, -2, "name");
			lua_rawseti(state, -2, static_cast<lua_Integer>(i + 1));
		}
		return 1;
	}

	/// sdk.world.words(): the words a name gives a place, { biomes = { word... }, grounds = { word... } }
	/// (k_ModSdkBiomeWords, k_ModSdkGroundWords): the lists serapeum_library.names read
	static int WorldWords(lua_State* state)
	{
		lua_createtable(state, 0, 2);
		const auto list = [state](std::span<const ModSdkWord> words, const char* field) {
			lua_createtable(state, static_cast<int>(words.size()), 0);
			for (size_t i = 0; i < words.size(); ++i)
			{
				lua_pushstring(state, words[i].word);
				lua_rawseti(state, -2, static_cast<lua_Integer>(i + 1));
			}
			lua_setfield(state, -2, field);
		};
		list(k_ModSdkBiomeWords, "biomes");
		list(k_ModSdkGroundWords, "grounds");
		return 1;
	}

	/// sdk.world.land(): the land's number (1 for Land 1), 0 for none
	static int WorldLand(lua_State* state)
	{
		const auto& mod = Self(state);
		lua_pushinteger(state, mod._host->landNumber != nullptr ? mod._host->landNumber(mod._host->context) : 0);
		return 1;
	}

	/// sdk.world.kind_of(thing): a thing's kind as the data stage names it (`base:Cow`, `mymod:boar`), in the turn;
	/// nil for none
	static int WorldKindOf(lua_State* state)
	{
		InTheTurn(state, "sdk.world.kind_of");
		const auto& mod = Self(state);
		const auto thing = luaL_checkinteger(state, 1);
		std::array<char, 128> name {};
		const uint32_t length = thing >= 0 && thing <= lua_Integer {UINT32_MAX} && mod._host->kindOf != nullptr
		                            ? mod._host->kindOf(mod._host->context, static_cast<uint32_t>(thing), name.data(),
		                                                static_cast<uint32_t>(name.size()))
		                            : 0;
		if (length == 0 || length >= name.size())
		{
			lua_pushnil(state);
			return 1;
		}
		lua_pushlstring(state, name.data(), length);
		return 1;
	}

	/// sdk.model.set_slot(thing, slot, choice) and sdk.model.set_material(thing, object, material): a thing's choice of
	/// its modular model, in the turn; true, or nil and why not
	static int ModelChoice(lua_State* state, bool slot)
	{
		const char* where = slot ? "sdk.model.set_slot" : "sdk.model.set_material";
		InTheTurn(state, where);
		const auto& mod = Self(state);
		const auto thing = luaL_checkinteger(state, 1);
		const std::string part = luaL_checkstring(state, 2);
		const std::string choice = slot && lua_isnoneornil(state, 3) ? std::string {} : std::string(luaL_checkstring(state, 3));
		const auto set = slot ? mod._host->setSlot : mod._host->setMaterial;
		const int made = thing < 0 || thing > lua_Integer {UINT32_MAX} ? k_ModSdkThingGone
		                 : set != nullptr ? set(mod._host->context, static_cast<uint32_t>(thing), part.c_str(), choice.c_str())
		                                  : k_ModSdkNoModModel;
		if (made == k_ModSdkChosen)
		{
			lua_pushboolean(state, 1);
			return 1;
		}
		lua_pushnil(state);
		switch (made)
		{
		case k_ModSdkThingGone:
			lua_pushfstring(state, "%s: the thing is gone", where);
			break;
		case k_ModSdkNoModModel:
			lua_pushfstring(state, "%s: the thing is not drawn with a mod's model", where);
			break;
		case k_ModSdkNoSuchPart:
			lua_pushfstring(state, "%s: its model has no %s %s", where, slot ? "slot" : "object", part.c_str());
			break;
		default:
			lua_pushfstring(state, "%s: %s does not take %s", where, part.c_str(), choice.c_str());
			break;
		}
		return 2;
	}
	static int ModelSetSlot(lua_State* state) { return ModelChoice(state, true); }
	static int ModelSetMaterial(lua_State* state) { return ModelChoice(state, false); }

	/// Whether `id` is one of the mods its manifest requires (ParseRequirement: an id, then perhaps a version range)
	[[nodiscard]] bool Requires(std::string_view id) const
	{
		return std::ranges::any_of(_requires, [id](std::string_view entry) {
			const auto required = ParseRequirement(entry);
			return required.has_value() && required->id == id;
		});
	}

	/// A plant kind's definition
	/// a critter kind (sdk.define.critter), drawing only
	struct CritterDef
	{
		std::string name;
		std::string animation;
		std::string kind;
		std::string colour;
		std::string group;
		int64_t density {10};
		int64_t sizeLeast {0};
		int64_t sizeMost {0};
		int64_t loop {1000};
		int64_t when {k_ModSdkCritterDay};
		/// its words and movement (`words`, `movement`; ModLoader_EachCritterMovement)
		ModSdkCritterMovement movement;
	};
	std::vector<CritterDef> _critters;
	/// an ambience (sdk.define.ambience), listening only
	struct AmbienceDef
	{
		std::string name;
		std::string sound;
		std::string place;
		int64_t volume {50};
	};
	std::vector<AmbienceDef> _ambiences;
	/// the roles its data stage took (sdk.define.retexture, sdk.define.display), each once
	std::vector<std::string> _roles;
	/// sdk.define.ground_words's, by texture
	struct GroundWords
	{
		std::string texture;
		std::string biome;
		std::string ground;
	};
	std::vector<GroundWords> _groundWords;

	struct PlantDef
	{
		std::string name;
		std::string texture;
		std::string mesh;
		std::string grounds;
		std::string near;
		int64_t density {0};
		int64_t sizeLeast {0};
		int64_t sizeMost {0};
		/// a sprite lying on the ground (`lay = "ground"`) rather than upright
		bool flat {false};
		/// a sprite whose leaves take the ground's colour (`tint = "ground"`) rather than keeping its own
		bool tinted {false};
		/// an upright sprite's shape (`shape`): 0 a plane of its own turn, 1 a billboard facing the camera, 2 two planes
		/// crossed, 3 three
		int64_t shape {0};
		/// the steepest ground it grows on, in degrees
		int64_t maxSlope {90};
		/// the ground's colour it grows on (`on_ground_colour`): 0 any, 1 dark ground (a sprite's), 2 green materials;
		/// and a sprite's saturation in percent
		int64_t groundColour {0};
		int64_t saturation {100};
		/// the group of its mod's settings that adjust it; none when empty
		std::string group;
		/// the most metres from fresh water it grows (`near_fresh_water`), 0 anywhere
		int64_t nearFreshWater {0};
		/// the biomes it grows in, one a line (`biomes`), and whether they alone decide (`biome_mode = "replace"`)
		std::string biomes;
		bool biomeReplace {false};
		/// it grows only on desert lands (`land = "desert"`), or only on the others (`land = "not_desert"`)
		bool desertLand {false};
		bool notDesertLand {false};
		/// its words, patches and slope (`words`, `patch`, `slope`; ModLoader_EachPlantWords)
		ModSdkPlantWords words;
	};
	/// The most plants of a kind in a cell, and the tallest plant (thousandths of a metre)
	static constexpr int64_t k_MostPlantsInACell = 200;
	static constexpr int64_t k_MostCrittersIn100Cells = 1000;
	static constexpr int64_t k_TallestPlant = 20000;
	/// The farthest from fresh water a plant may ask to grow, in metres
	static constexpr int64_t k_FarthestFromFreshWater = 50;

	struct DataEntry
	{
		std::string table;
		std::string row;
		std::string base;
		std::string field;
		int64_t value {0};
		std::optional<std::string> text;
	};

	/// the mod says it changes only the look (affects: look): its play calls refuse (RefusePlayCalls)
	bool _lookOnly {false};
	/// the play calls it made, each logged once
	std::set<std::string, std::less<>> _refusedCalls;
	std::string _id;
	std::string _version;
	std::vector<SettingDef> _settings;

	/// Its texts in the game's language with English after (sdk.text), read as the first is asked for
	std::optional<std::map<std::string, std::string, std::less<>>> _texts;
	/// the texts of the mods it requires that its libraries asked for (`<id>:<key>`), by that mod's id
	std::map<std::string, std::optional<std::map<std::string, std::string, std::less<>>>, std::less<>> _requiredTexts;
	/// The host's count of its scripts' time (microseconds): this turn's so far, and the last k_StatsTurns turns'
	double _turnMicros {0.0};
	std::array<double, k_StatsTurns> _history {};
	size_t _historyAt {0};
	size_t _historyCount {0};
	/// The lists that name a preview: the list's name and the preview's
	std::vector<std::pair<std::string, std::string>> _listPreviews;
	/// What each preset's values set, as its table gave them (PresetGiven), and as values of their settings once every
	/// setting is declared (ResolvePresets)
	struct PresetGiven
	{
		std::string preset;
		int64_t choice {0};
		std::string setting;
		int type {LUA_TNIL};
		bool truth {false};
		lua_Integer number {0};
		std::vector<std::string> texts;
	};
	std::vector<PresetGiven> _presetsGiven;
	/// The object panels' items in their lists' order: each its list, its name, its group, its picture and the switch
	/// field of its list
	struct ListObject
	{
		std::string list;
		std::string item;
		std::string group;
		std::string picture;
		std::string switchField;
		std::string label;
		std::string strip;
	};
	std::vector<ListObject> _listObjects;
	struct PresetValue
	{
		std::string preset;
		int64_t choice {0};
		std::string setting;
		int64_t value {0};
	};
	std::vector<PresetValue> _presetValues;
	std::vector<DataEntry> _data;
	std::vector<PlantDef> _plants;
	std::filesystem::path _folder;
	const ModSdkHost* _host;
	std::vector<ComponentDef>* _allComponents;
	/// The mods its manifest requires, whose modules and texts it reaches (require, sdk.text.get)
	std::vector<std::string> _requires;
	/// whether it was refused in its control stage
	bool _refused {false};
	/// whether its code is running, the game's call into it, timed once however it nests
	bool _running {false};
	/// The mod's own components, by name, with their index among every mod's
	std::map<std::string, uint32_t> _components;
	lua_State* _state {nullptr};
	size_t _memory {0};
	int64_t _instructions {k_InstructionBudget};
	/// whether the call running spent its budget: every instruction raises the error until it returns
	bool _spent {false};
	Phase _phase {Phase::Idle};
	uint32_t _turn {0};
	std::vector<Hook> _turnHooks;
	std::vector<EventHook> _eventHooks;
	std::vector<LoadStepHook> _loadSteps;
};

void ScriptModDeleter::operator()(ScriptMod* mod) const noexcept
{
	std::default_delete<ScriptMod>()(mod);
}

ScriptModPtr LoadScriptMod(const std::string& id, const std::string& version, const std::filesystem::path& folder,
                           const ModSdkHost& host, std::vector<ComponentDef>& components, std::vector<std::string> required,
                           bool lookOnly)
{
	// a refused mod's components are taken back, so that the indices stay those of the mods that run
	const auto declared = components.size();
	ScriptModPtr mod(
	    std::make_unique<ScriptMod>(id, version, folder, host, components, std::move(required), lookOnly).release());
	if (!mod->Load())
	{
		components.resize(declared);
		return nullptr;
	}
	return mod;
}

int RunTurn(ScriptMod& mod, uint32_t turn)
{
	return mod.Turn(turn);
}

bool WantsEvent(const ScriptMod& mod, int event, const char* kind)
{
	return mod.WantsEvent(event, kind);
}

bool Decide(ScriptMod& mod, const char* kind, uint32_t thing, ModSdkChoice& choice)
{
	return mod.Decide(kind, thing, choice);
}

bool Modify(ScriptMod& mod, const char* point, uint32_t thing, int64_t& value)
{
	return mod.Modify(point, thing, value);
}

int RunTests(const ScriptMod& mod, ModLoaderTestFn each, void* context)
{
	return mod.RunTestsFresh(each, context);
}

int EachLoadStep(const ScriptMod& mod, ModLoaderLoadStepFn each, void* context)
{
	return mod.EachLoadStep(each, context);
}

int RunLoadStep(ScriptMod& mod, int step, uint32_t& done, uint32_t& total)
{
	return mod.RunLoadStep(step, done, total);
}

int RunEvent(ScriptMod& mod, int event, const char* kind, uint32_t thing, int64_t value, const char* why)
{
	return mod.Event(event, kind, thing, value, why);
}

bool RunControl(ScriptMod& mod)
{
	return mod.Control();
}

const std::string& IdOf(const ScriptMod& mod)
{
	return mod.Id();
}

const std::string& VersionOf(const ScriptMod& mod)
{
	return mod.Version();
}

int SaveRecord(ScriptMod& mod, ModLoaderRecordFn each, void* context)
{
	return mod.SaveRecord(each, context);
}

void ClearRecord(ScriptMod& mod)
{
	mod.ClearRecord();
}

void LoadRecord(ScriptMod& mod, const char* key, int kind, int64_t number, const char* text)
{
	mod.LoadRecord(key, kind, number, text);
}

int EachData(const ScriptMod& mod, ModLoaderDataFn each, void* context)
{
	return mod.EachData(each, context);
}

int EachPlant(const ScriptMod& mod, ModLoaderPlantFn each, void* context)
{
	return mod.EachPlant(each, context);
}

int EachPlantWords(const ScriptMod& mod, ModLoaderPlantWordsFn each, void* context)
{
	return mod.EachPlantWords(each, context);
}

int EachCritterMovement(const ScriptMod& mod, ModLoaderCritterMovementFn each, void* context)
{
	return mod.EachCritterMovement(each, context);
}

int EachCritter(const ScriptMod& mod, ModLoaderCritterFn each, void* context)
{
	return mod.EachCritter(each, context);
}

int EachAmbience(const ScriptMod& mod, ModLoaderAmbienceFn each, void* context)
{
	return mod.EachAmbience(each, context);
}

int EachGroundWords(const ScriptMod& mod, ModLoaderGroundWordsFn each, void* context)
{
	return mod.EachGroundWords(each, context);
}

int EachRole(const ScriptMod& mod, ModLoaderRoleFn each, void* context)
{
	return mod.EachRole(each, context);
}

void EndTurnStats(ScriptMod& mod)
{
	mod.EndTurnStats();
}

ModStats StatsOf(const ScriptMod& mod)
{
	return mod.Stats();
}

int EachListPreview(const ScriptMod& mod, ModLoaderListPreviewFn each, void* context)
{
	return mod.EachListPreview(each, context);
}

int EachListObject(const ScriptMod& mod, ModLoaderListObjectFn each, void* context)
{
	return mod.EachListObject(each, context);
}

int EachPresetValue(const ScriptMod& mod, ModLoaderPresetValueFn each, void* context)
{
	return mod.EachPresetValue(each, context);
}

int EachSetting(const ScriptMod& mod, ModLoaderSettingFn each, void* context)
{
	return mod.EachSetting(each, context);
}

int SetSetting(ScriptMod& mod, const char* name, int64_t value)
{
	return mod.SetSetting(name, value);
}

} // namespace mod_loader
