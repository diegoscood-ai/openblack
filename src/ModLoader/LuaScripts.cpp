/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "LuaScripts.h"

#include <cstdlib>

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <string_view>
#include <system_error>
#include <utility>

// Lua is built as C++ (vcpkg's lua with its cpp feature), so its headers are included as they are, with C++ names, and
// its errors unwind as C++ exceptions through the functions below
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>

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
/// The registry's place of the table the mod exports to the mods that require it (sdk.export)
constexpr const char* k_ExportKey = "openblack.export";
/// The most fields a mod component may have
constexpr lua_Integer k_MostFields = 32;

/// When a mod's code is running: what it may do depends on it
enum class Phase
{
	Idle,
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
public:
	ScriptMod(std::string id, std::string version, std::filesystem::path folder, const ModSdkHost& host,
	          std::vector<ComponentDef>& components, std::vector<std::string> required, const std::vector<ScriptModPtr>& mods)
	    : _id(std::move(id))
	    , _version(std::move(version))
	    , _folder(std::move(folder))
	    , _host(&host)
	    , _allComponents(&components)
	    , _requires(std::move(required))
	    , _allMods(&mods)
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
		return RunStage("data.lua", Phase::Data);
	}

	/// The control stage; a mod refused in it is no longer reached by the others' sdk.mods.get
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

	/// Runs one of the mod's stage files, when it has it; false, with a log line, when it fails and the mod is refused
	bool RunStage(std::string_view file, Phase phase)
	{
		std::error_code error;
		if (!std::filesystem::is_regular_file(_folder / file, error))
		{
			return true;
		}
		const auto source = ReadText(_folder / file);
		if (!source.has_value())
		{
			Log("refused: " + std::string(file) + " cannot be read");
			return false;
		}
		if (const auto line = FirstPowerOperator(*source); line.has_value())
		{
			Log("refused: " + std::string(file) + ":" + std::to_string(*line) +
			    " uses the ^ operator, which is left out of the sandbox");
			return false;
		}
		const std::string chunk = "@" + _id + ":" + std::string(file);
		if (luaL_loadbufferx(_state, source->data(), source->size(), chunk.c_str(), "t") != LUA_OK)
		{
			LogError();
			Log("refused");
			return false;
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

	int EachPlant(ModLoaderPlantFn each, void* context) const
	{
		for (const auto& plant : _plants)
		{
			if (each != nullptr)
			{
				each(_id.c_str(), plant.name.c_str(), plant.texture.c_str(), plant.mesh.c_str(), plant.grounds.c_str(),
				     plant.near.c_str(), plant.density, plant.sizeLeast, plant.sizeMost, plant.flat ? 1 : 0, context);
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

	int SetSetting(const char* name, int64_t value)
	{
		const auto found = std::ranges::find_if(
		    _settings, [name](const SettingDef& setting) { return name != nullptr && setting.name == name; });
		if (found == _settings.end())
		{
			return 1;
		}
		if (value < found->least || value > found->most || (value - found->least) % found->step != 0)
		{
			return 2;
		}
		found->value = value;
		return 0;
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

	/// A handler of one of the game's events (k_ModSdkEventMade...), for a thing's of one kind
	struct EventHook
	{
		int event;
		std::string kind;
		int function;
		bool active;
	};
	static constexpr std::array<const char*, 6> k_EventNames = {"made", "gone", "day", "arrived", "lost", "decide"};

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
		const bool ran = lua_pcall(_state, arguments, results, 0) == LUA_OK;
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
		const bool ran = lua_pcall(_state, arguments, 0, 0) == LUA_OK;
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
		lua_register(state, "setting", &Setting);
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
		lua_setfield(state, -2, "on");
		lua_newtable(state);
		lua_pushcfunction(state, &RandomGame);
		lua_setfield(state, -2, "game");
		lua_pushcfunction(state, &RandomLocal);
		lua_setfield(state, -2, "local_stream");
		lua_setfield(state, -2, "random");
		lua_newtable(state);
		lua_pushcfunction(state, &ReplaceMesh);
		lua_setfield(state, -2, "replace_mesh");
		lua_pushcfunction(state, &DefinePlant);
		lua_setfield(state, -2, "plant");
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
		lua_pushcfunction(state, &WorldTowns);
		lua_setfield(state, -2, "towns");
		lua_pushcfunction(state, &WorldMake);
		lua_setfield(state, -2, "make");
		lua_pushcfunction(state, &WorldMakeFlock);
		lua_setfield(state, -2, "make_flock");
		lua_pushcfunction(state, &WorldJoinFlock);
		lua_setfield(state, -2, "join_flock");
		lua_pushcfunction(state, &WorldLand);
		lua_setfield(state, -2, "land");
		lua_pushcfunction(state, &WorldKindOf);
		lua_setfield(state, -2, "kind_of");
		lua_pushcfunction(state, &WorldFlockOf);
		lua_setfield(state, -2, "flock_of");
		lua_pushcfunction(state, &WorldPlaceOf);
		lua_setfield(state, -2, "place_of");
		lua_pushcfunction(state, &WorldGround);
		lua_setfield(state, -2, "ground");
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
		lua_pushcfunction(state, &WorldSetJob);
		lua_setfield(state, -2, "set_job");
		lua_setfield(state, -2, "world");
		lua_newtable(state);
		lua_pushcfunction(state, &ModelSetSlot);
		lua_setfield(state, -2, "set_slot");
		lua_pushcfunction(state, &ModelSetMaterial);
		lua_setfield(state, -2, "set_material");
		lua_setfield(state, -2, "model");
		lua_pushcfunction(state, &Export);
		lua_setfield(state, -2, "export");
		lua_newtable(state);
		lua_pushcfunction(state, &ModsGet);
		lua_setfield(state, -2, "get");
		lua_setfield(state, -2, "mods");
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

	/// setmetatable, refusing a metatable with __gc or __mode; the library's own is its upvalue
	static int SetMetatable(lua_State* state)
	{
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
		}
		lua_pushvalue(state, lua_upvalueindex(1));
		lua_insert(state, 1);
		lua_call(state, lua_gettop(state) - 1, 1);
		return 1;
	}

	/// require, of a module of the mod's own scripts/ folder, only while the mod loads (once loaded, any time)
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
		lua_settop(state, 1);
		lua_getfield(state, LUA_REGISTRYINDEX, k_LoadedKey);
		if (lua_getfield(state, 2, name.c_str()) != LUA_TNIL)
		{
			return 1;
		}
		lua_pop(state, 1);
		if (mod._phase != Phase::Data && mod._phase != Phase::Control)
		{
			return luaL_error(state, "require: a module is first required in the data or the control stage (%s)", name.c_str());
		}
		const auto file = ModuleFile(name);
		const auto source = ReadText(mod._folder / file);
		if (!source.has_value())
		{
			return luaL_error(state, "require: %s:%s cannot be read", mod._id.c_str(), file.c_str());
		}
		if (const auto line = FirstPowerOperator(*source); line.has_value())
		{
			return luaL_error(state, "require: %s:%d uses the ^ operator, which is left out of the sandbox", file.c_str(),
			                  *line);
		}
		const std::string chunk = "@" + mod._id + ":" + file;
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
		lua_setfield(state, 2, name.c_str());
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

	/// sdk.random.local_stream(n): a number from 0 to n - 1 on the game's local stream, for what is only shown
	static int RandomLocal(lua_State* state)
	{
		const auto& mod = Self(state);
		const auto range = RandomRange(state, lua_Integer {INT32_MAX});
		const uint32_t drawn = mod._host->localRandom != nullptr ? mod._host->localRandom(mod._host->context, range) : 0;
		lua_pushinteger(state, static_cast<lua_Integer>(drawn));
		return 1;
	}

	/// sdk.define.replace_mesh(base, "meshes/<name>", inPlay): one of the original's meshes, by its base id, drawn as
	/// one of the mod's own; while the mod loads only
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
			constexpr std::array<std::string_view, 7> k_Keys = {"texture", "mesh", "ground", "near", "density", "size", "lay"};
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
		if (plant.texture.empty() == plant.mesh.empty() ||
		    (!plant.texture.empty() && !IsAssetPath(plant.texture, "textures")) ||
		    (!plant.mesh.empty() && !IsAssetPath(plant.mesh, "meshes")))
		{
			return luaL_error(state, "%s: a plant has a texture (textures/<name>) or a mesh (meshes/<name>)", where.c_str());
		}
		plant.grounds = NamesOf(state, 2, "ground", where.c_str());
		plant.near = NamesOf(state, 2, "near", where.c_str());
		if (plant.grounds.empty())
		{
			return luaL_error(state, "%s: a plant grows on some ground", where.c_str());
		}
		lua_getfield(state, 2, "density");
		if (lua_isinteger(state, -1) == 0 || lua_tointeger(state, -1) < 1 || lua_tointeger(state, -1) > k_MostPlantsInACell)
		{
			return luaL_error(state, "%s: a density is a whole number of plants a cell, from 1 to %d", where.c_str(),
			                  static_cast<int>(k_MostPlantsInACell));
		}
		plant.density = lua_tointeger(state, -1);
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
		mod._plants.push_back(std::move(plant));
		return 0;
	}

	static int ReplaceMesh(lua_State* state)
	{
		const auto& mod = Self(state);
		const std::string base(WithoutBaseNamespace(luaL_checkstring(state, 1)));
		const std::string path = luaL_checkstring(state, 2);
		const bool inPlay = lua_toboolean(state, 3) != 0;
		if (mod._phase != Phase::Data)
		{
			return luaL_error(state, "sdk.define.replace_mesh: definitions are made only in the data stage (data.lua)");
		}
		if (!IsAssetPath(path, "meshes"))
		{
			return luaL_error(state, "sdk.define.replace_mesh: \"%s\" is not one of the mod's meshes (meshes/<name>)",
			                  path.c_str());
		}
		const std::string modMesh = mod._id + ":" + path;
		const int kept =
		    mod._host->replaceMesh != nullptr
		        ? mod._host->replaceMesh(mod._host->context, mod._id.c_str(), base.c_str(), modMesh.c_str(), inPlay ? 1 : 0)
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
		if (!IsAssetPath(path, "meshes"))
		{
			return luaL_error(state, "sdk.define.building_look: \"%s\" is not one of the mod's meshes (meshes/<name>)",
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

	/// setting "name" { type = ..., default = ..., kind = "local" or "play", ... }: a setting the player changes in the
	/// Mods tab; in the data stage only. The name's call gives the function that takes the table
	static int Setting(lua_State* state)
	{
		const auto& mod = Self(state);
		const std::string name = luaL_checkstring(state, 1);
		if (!IsFieldName(name))
		{
			return luaL_error(state, "setting: \"%s\" is not a name (lower case letters, digits and _)", name.c_str());
		}
		if (std::ranges::any_of(mod._settings, [&name](const SettingDef& setting) { return setting.name == name; }))
		{
			return luaL_error(state, "setting: %s is declared twice", name.c_str());
		}
		lua_settop(state, 1);
		lua_pushcclosure(state, &SettingBody, 1);
		return 1;
	}

	/// A whole number field of a setting's table; nothing when it has none
	static std::optional<lua_Integer> WholeField(lua_State* state, const char* field, const std::string& name)
	{
		const int type = lua_getfield(state, 1, field);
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

	static int SettingBody(lua_State* state)
	{
		auto& mod = Self(state);
		const std::string name = lua_tostring(state, lua_upvalueindex(1));
		if (mod._phase != Phase::Data)
		{
			return luaL_error(state, "setting %s: settings are declared only in the data stage (data.lua)", name.c_str());
		}
		luaL_checktype(state, 1, LUA_TTABLE);
		constexpr std::array<std::string_view, 9> k_Known = {"type",   "default", "min",    "max",  "step",
		                                                     "values", "kind",    "hidden", "label"};
		lua_pushnil(state);
		while (lua_next(state, 1) != 0)
		{
			lua_pop(state, 1);
			if (lua_type(state, -1) != LUA_TSTRING ||
			    std::ranges::find(k_Known, std::string_view(lua_tostring(state, -1))) == k_Known.end())
			{
				const std::string key = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "that is not a name";
				return luaL_error(state, "setting %s: unknown key %s", name.c_str(), key.c_str());
			}
		}
		SettingDef setting {.name = name, .label = name};
		lua_getfield(state, 1, "type");
		const std::string type = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "";
		lua_pop(state, 1);
		lua_getfield(state, 1, "kind");
		const std::string kind = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "local";
		lua_pop(state, 1);
		if (kind != "local" && kind != "play")
		{
			return luaL_error(state, "setting %s: kind must be \"local\" or \"play\"", name.c_str());
		}
		setting.play = kind == "play";
		lua_getfield(state, 1, "hidden");
		setting.hidden = lua_toboolean(state, -1) != 0;
		lua_pop(state, 1);
		lua_getfield(state, 1, "label");
		if (lua_type(state, -1) == LUA_TSTRING)
		{
			setting.label = lua_tostring(state, -1);
		}
		lua_pop(state, 1);
		const int defaultType = lua_getfield(state, 1, "default");
		if (type == "toggle")
		{
			if (defaultType != LUA_TBOOLEAN)
			{
				return luaL_error(state, "setting %s: a toggle's default must be true or false", name.c_str());
			}
			setting.kind = k_ModSdkToggle;
			setting.most = 1;
			setting.defaultValue = lua_toboolean(state, -1) != 0 ? 1 : 0;
		}
		else if (type == "slider")
		{
			const auto least = WholeField(state, "min", name);
			const auto most = WholeField(state, "max", name);
			const auto step = WholeField(state, "step", name).value_or(1);
			if (!least.has_value() || !most.has_value() || *least >= *most || step < 1)
			{
				return luaL_error(state, "setting %s: a slider needs whole numbers min below max and a step from 1",
				                  name.c_str());
			}
			if (defaultType != LUA_TNUMBER || lua_isinteger(state, -1) == 0)
			{
				return luaL_error(state, "setting %s: a slider's default must be a whole number", name.c_str());
			}
			setting.kind = k_ModSdkSlider;
			setting.least = *least;
			setting.most = *most;
			setting.step = step;
			setting.defaultValue = lua_tointeger(state, -1);
		}
		else if (type == "choice")
		{
			lua_getfield(state, 1, "values");
			if (lua_type(state, -1) == LUA_TTABLE)
			{
				for (lua_Integer i = 1; lua_rawgeti(state, -1, i) == LUA_TSTRING; ++i)
				{
					setting.choices.emplace_back(lua_tostring(state, -1));
					lua_pop(state, 1);
				}
				lua_pop(state, 1);
			}
			lua_pop(state, 1);
			if (setting.choices.empty())
			{
				return luaL_error(state, "setting %s: a choice needs a list of values", name.c_str());
			}
			const std::string chosen = defaultType == LUA_TSTRING ? lua_tostring(state, -1) : "";
			const auto at = std::ranges::find(setting.choices, chosen);
			if (at == setting.choices.end())
			{
				return luaL_error(state, "setting %s: a choice's default must be one of its values", name.c_str());
			}
			setting.kind = k_ModSdkChoice;
			setting.most = static_cast<int64_t>(setting.choices.size()) - 1;
			setting.defaultValue = std::distance(setting.choices.begin(), at);
		}
		else
		{
			return luaL_error(state, "setting %s: type must be \"toggle\", \"slider\" or \"choice\"", name.c_str());
		}
		lua_pop(state, 1);
		if (setting.defaultValue < setting.least || setting.defaultValue > setting.most ||
		    (setting.defaultValue - setting.least) % setting.step != 0)
		{
			return luaL_error(state, "setting %s: its default is not one of its values", name.c_str());
		}
		setting.value = setting.defaultValue;
		mod._settings.push_back(std::move(setting));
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
		switch (found->kind)
		{
		case k_ModSdkToggle:
			lua_pushboolean(state, found->value != 0 ? 1 : 0);
			break;
		case k_ModSdkChoice:
			lua_pushstring(state, found->choices.at(static_cast<size_t>(found->value)).c_str());
			break;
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
			lua_pushfstring(state, "sdk.world.make: no mod made a variant %s", variant.c_str());
			break;
		case k_ModSdkNotMadeYet:
			lua_pushfstring(state, "sdk.world.make: %s's things are not made for a mod yet (only animals)", variant.c_str());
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

	/// A value crossing from one mod's state into another's: plain data only, copied, a table's keys in their sorted
	/// order so that the copy is made the same on every machine
	struct Crossed
	{
		int type {LUA_TNIL};
		bool boolean {false};
		bool integral {false};
		lua_Integer integer {0};
		lua_Number number {0};
		std::string text;
		std::vector<Crossed> keys;
		std::vector<Crossed> values;
	};

	/// What one crossing into another mod asks for and gives back: a field of its export read, or one of its
	/// functions called
	struct Crossing
	{
		std::string field;
		bool call {false};
		std::vector<Crossed> arguments;
		/// a field read that is a function: the proxy gives a function that calls it
		bool function {false};
		std::vector<Crossed> results;
	};

	/// Reads the value at the index into a crossing value, raising the error in that state when it is not plain data
	/// (a function, a userdata, a thread), a table that holds itself, or too many values or too deep
	static void ReadCrossed(lua_State* state, int index, Crossed& out, std::vector<const void*>& path, size_t& count)
	{
		index = lua_absindex(state, index);
		if (++count > k_MostCrossed)
		{
			luaL_error(state, "between mods: more than %d values cross at once", static_cast<int>(k_MostCrossed));
		}
		out.type = lua_type(state, index);
		switch (out.type)
		{
		case LUA_TNIL:
			return;
		case LUA_TBOOLEAN:
			out.boolean = lua_toboolean(state, index) != 0;
			return;
		case LUA_TNUMBER:
			out.integral = lua_isinteger(state, index) != 0;
			if (out.integral)
			{
				out.integer = lua_tointeger(state, index);
			}
			else
			{
				out.number = lua_tonumber(state, index);
			}
			return;
		case LUA_TSTRING:
		{
			size_t size = 0;
			const char* text = lua_tolstring(state, index, &size);
			out.text.assign(text, size);
			return;
		}
		case LUA_TTABLE:
			break;
		default:
			luaL_error(state, "between mods only numbers, strings, booleans and tables of those cross, not a %s",
			           luaL_typename(state, index));
			return;
		}
		// the table's identity, compared only, never shown
		const void* table = lua_topointer(state, index);
		if (std::ranges::find(path, table) != path.end())
		{
			luaL_error(state, "between mods a table that holds itself does not cross");
		}
		if (static_cast<int>(path.size()) >= k_DeepestCrossed)
		{
			luaL_error(state, "between mods tables more than %d deep do not cross", k_DeepestCrossed);
		}
		luaL_checkstack(state, 3, "between mods: the tables are too deep");
		path.push_back(table);
		for (const auto& key : SortedKeys(state, index))
		{
			Crossed& keyOut = out.keys.emplace_back();
			keyOut.type = key.IsNumber() ? LUA_TNUMBER : LUA_TSTRING;
			keyOut.integral = key.kind == TableKey::Kind::Integer;
			keyOut.integer = key.integer;
			keyOut.number = key.number;
			keyOut.text = key.text;
			PushKey(state, key);
			lua_rawget(state, index);
			ReadCrossed(state, -1, out.values.emplace_back(), path, count);
			lua_pop(state, 1);
		}
		path.pop_back();
	}

	/// Pushes a crossing value as a new value of the state, a table made with its keys in their sorted order
	static void PushCrossed(lua_State* state, const Crossed& value)
	{
		luaL_checkstack(state, 3, "between mods: the tables are too deep");
		switch (value.type)
		{
		case LUA_TBOOLEAN:
			lua_pushboolean(state, value.boolean ? 1 : 0);
			return;
		case LUA_TNUMBER:
			if (value.integral)
			{
				lua_pushinteger(state, value.integer);
			}
			else
			{
				lua_pushnumber(state, value.number);
			}
			return;
		case LUA_TSTRING:
			lua_pushlstring(state, value.text.data(), value.text.size());
			return;
		case LUA_TTABLE:
			lua_createtable(state, 0, static_cast<int>(value.keys.size()));
			for (size_t i = 0; i < value.keys.size(); ++i)
			{
				PushCrossed(state, value.keys[i]);
				PushCrossed(state, value.values[i]);
				lua_rawset(state, -3);
			}
			return;
		default:
			lua_pushnil(state);
			return;
		}
	}

	/// The mod `id` among the running mods, when it is loaded and not refused
	[[nodiscard]] ScriptMod* Running(std::string_view id) const
	{
		for (const auto& mod : *_allMods)
		{
			if (mod != nullptr && !mod->_refused && mod->_id == id)
			{
				return mod.get();
			}
		}
		return nullptr;
	}

	/// Whether `id` is one of the mods its manifest requires (an entry is an id, then perhaps a version range)
	[[nodiscard]] bool Requires(std::string_view id) const
	{
		return std::ranges::any_of(
		    _requires, [id](std::string_view entry) { return entry.substr(0, entry.find_first_of(" \t<>=~^")) == id; });
	}

	/// sdk.export(t): the table the mod gives the mods that require it, once, in the data or the control stage. It is
	/// kept as it is: what the mod changes in it later, the others read
	static int Export(lua_State* state)
	{
		auto& mod = Self(state);
		if (mod._phase != Phase::Data && mod._phase != Phase::Control)
		{
			return luaL_error(state, "sdk.export: a mod exports its table in the data or the control stage");
		}
		luaL_checktype(state, 1, LUA_TTABLE);
		if (mod._exported)
		{
			return luaL_error(state, "sdk.export: a mod exports one table, once");
		}
		lua_pushvalue(state, 1);
		lua_setfield(state, LUA_REGISTRYINDEX, k_ExportKey);
		mod._exported = true;
		return 0;
	}

	/// The crossing's work in the mod that exports, in a protected call of its own state: the field read, or the
	/// function called with the arguments copied in and its results copied out
	static int RunCrossing(lua_State* state)
	{
		auto& crossing = *static_cast<Crossing*>(lua_touserdata(state, 1));
		lua_getfield(state, LUA_REGISTRYINDEX, k_ExportKey);
		lua_pushlstring(state, crossing.field.data(), crossing.field.size());
		lua_rawget(state, 2);
		std::vector<const void*> path;
		size_t count = 0;
		if (!crossing.call)
		{
			crossing.function = lua_type(state, 3) == LUA_TFUNCTION;
			if (!crossing.function)
			{
				ReadCrossed(state, 3, crossing.results.emplace_back(), path, count);
			}
			return 0;
		}
		if (lua_type(state, 3) != LUA_TFUNCTION)
		{
			return luaL_error(state, "between mods: %s is not a function it exports", crossing.field.c_str());
		}
		luaL_checkstack(state, static_cast<int>(crossing.arguments.size()) + 3, "between mods: too many arguments");
		for (const auto& argument : crossing.arguments)
		{
			PushCrossed(state, argument);
		}
		lua_call(state, static_cast<int>(crossing.arguments.size()), LUA_MULTRET);
		for (int i = 3; i <= lua_gettop(state); ++i)
		{
			ReadCrossed(state, i, crossing.results.emplace_back(), path, count);
		}
		return 0;
	}

	/// Runs a crossing into the mod `ownerId` from the mod whose state is `state`: in the owner's state, in the caller's
	/// stage and turn, on what is left of the caller's instruction budget. A mod already running (a call coming back)
	/// is not called; an error in the owner is logged in its log and raised in the caller
	static void Cross(lua_State* state, const std::string& ownerId, Crossing& crossing)
	{
		auto& caller = Self(state);
		ScriptMod* found = caller.Running(ownerId);
		if (found == nullptr || !found->_exported)
		{
			luaL_error(state, "between mods: %s is not loaded", ownerId.c_str());
			return;
		}
		auto& owner = *found;
		if (owner._running)
		{
			luaL_error(state, "between mods: a call cannot come back into %s, which is running", ownerId.c_str());
			return;
		}
		if (lua_checkstack(owner._state, 2) == 0)
		{
			luaL_error(state, "between mods: %s has no room for the call", ownerId.c_str());
			return;
		}
		const auto phase = std::exchange(owner._phase, caller._phase);
		const auto turn = std::exchange(owner._turn, caller._turn);
		owner._instructions = caller._instructions;
		owner._spent = false;
		owner._running = true;
		lua_pushcfunction(owner._state, &RunCrossing);
		lua_pushlightuserdata(owner._state, &crossing);
		const bool ran = lua_pcall(owner._state, 1, 0, 0) == LUA_OK;
		if (!ran)
		{
			owner.LogError();
		}
		lua_sethook(owner._state, &CountHook, LUA_MASKCOUNT, k_HookStride);
		const bool spent = std::exchange(owner._spent, false);
		caller._instructions = owner._instructions;
		owner._instructions = k_InstructionBudget;
		owner._running = false;
		owner._phase = phase;
		owner._turn = turn;
		if (spent || caller._instructions < 0)
		{
			caller._spent = true;
			lua_sethook(state, &CountHook, LUA_MASKCOUNT, 1);
			luaL_error(state, "the instruction budget of one call is spent");
			return;
		}
		if (!ran)
		{
			luaL_error(state, "between mods: %s's %s failed", ownerId.c_str(), crossing.field.c_str());
		}
	}

	/// A proxy's field: a function of the owner's export as a function that calls it, plain data as a copy
	static int ProxyIndex(lua_State* state)
	{
		if (lua_type(state, 2) != LUA_TSTRING)
		{
			lua_pushnil(state);
			return 1;
		}
		const std::string owner = lua_tostring(state, lua_upvalueindex(1));
		Crossing crossing {.field = lua_tostring(state, 2)};
		Cross(state, owner, crossing);
		if (crossing.function)
		{
			lua_pushvalue(state, lua_upvalueindex(1));
			lua_pushvalue(state, 2);
			lua_pushcclosure(state, &ProxyCall, 2);
			return 1;
		}
		PushCrossed(state, crossing.results.front());
		return 1;
	}

	/// One of the owner's exported functions called: the arguments copied into its state, its results copied back
	static int ProxyCall(lua_State* state)
	{
		const std::string owner = lua_tostring(state, lua_upvalueindex(1));
		Crossing crossing {.field = lua_tostring(state, lua_upvalueindex(2)), .call = true};
		std::vector<const void*> path;
		size_t count = 0;
		for (int i = 1; i <= lua_gettop(state); ++i)
		{
			ReadCrossed(state, i, crossing.arguments.emplace_back(), path, count);
		}
		Cross(state, owner, crossing);
		luaL_checkstack(state, static_cast<int>(crossing.results.size()) + 3, "between mods: too many results");
		for (const auto& result : crossing.results)
		{
			PushCrossed(state, result);
		}
		return static_cast<int>(crossing.results.size());
	}

	static int ProxyNewIndex(lua_State* state) { return luaL_error(state, "between mods: another mod's export is read only"); }

	/// sdk.mods.get(id): a read only proxy of the table a mod this one requires exports, its functions run in that
	/// mod's state; nil, with one log line, when the mod is not one it requires, is not loaded, or exports nothing
	static int ModsGet(lua_State* state)
	{
		const auto& mod = Self(state);
		const std::string id = luaL_checkstring(state, 1);
		const ScriptMod* owner = mod.Requires(id) ? mod.Running(id) : nullptr;
		if (owner == nullptr || !owner->_exported)
		{
			mod.Log("sdk.mods.get: " + id +
			        (!mod.Requires(id)  ? " is not one of the mods it requires"
			         : owner == nullptr ? " is not loaded"
			                            : " exports nothing") +
			        ": nil");
			lua_pushnil(state);
			return 1;
		}
		lua_newtable(state);
		lua_createtable(state, 0, 3);
		lua_pushvalue(state, 1);
		lua_pushcclosure(state, &ProxyIndex, 1);
		lua_setfield(state, -2, "__index");
		lua_pushcfunction(state, &ProxyNewIndex);
		lua_setfield(state, -2, "__newindex");
		lua_pushboolean(state, 0);
		lua_setfield(state, -2, "__metatable");
		lua_setmetatable(state, -2);
		return 1;
	}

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

	/// A plant kind's definition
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
	};
	/// The most plants of a kind in a cell, and the tallest plant (thousandths of a metre)
	static constexpr int64_t k_MostPlantsInACell = 200;
	static constexpr int64_t k_TallestPlant = 20000;

	struct DataEntry
	{
		std::string table;
		std::string row;
		std::string base;
		std::string field;
		int64_t value {0};
		std::optional<std::string> text;
	};

	std::string _id;
	std::string _version;
	std::vector<SettingDef> _settings;
	std::vector<DataEntry> _data;
	std::vector<PlantDef> _plants;
	std::filesystem::path _folder;
	const ModSdkHost* _host;
	std::vector<ComponentDef>* _allComponents;
	/// The mods its manifest requires, and every running mod, which sdk.mods.get reaches by id
	std::vector<std::string> _requires;
	const std::vector<ScriptModPtr>* _allMods;
	/// whether it exported a table (sdk.export), and whether it was refused in its control stage
	bool _exported {false};
	bool _refused {false};
	/// whether its code is running, by the game's call or by another mod's: a call between mods never comes back into it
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
};

void ScriptModDeleter::operator()(ScriptMod* mod) const noexcept
{
	std::default_delete<ScriptMod>()(mod);
}

ScriptModPtr LoadScriptMod(const std::string& id, const std::string& version, const std::filesystem::path& folder,
                           const ModSdkHost& host, std::vector<ComponentDef>& components, std::vector<std::string> required,
                           const std::vector<ScriptModPtr>& mods)
{
	// a refused mod's components are taken back, so that the indices stay those of the mods that run
	const auto declared = components.size();
	ScriptModPtr mod(std::make_unique<ScriptMod>(id, version, folder, host, components, std::move(required), mods).release());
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

int RunEvent(ScriptMod& mod, int event, const char* kind, uint32_t thing, int64_t value, const char* why)
{
	return mod.Event(event, kind, thing, value, why);
}

bool RunControl(ScriptMod& mod)
{
	return mod.Control();
}

namespace
{
/// The manifest's own small budgets: a manifest is a table, not a program
constexpr size_t k_ManifestMemory = size_t {1024} * 1024;
constexpr int k_ManifestInstructions = 100'000;

struct ManifestBudget
{
	size_t memory {0};
	int instructions {k_ManifestInstructions};
};

void* ManifestAllocate(void* context, void* block, size_t oldSize, size_t newSize)
{
	auto& budget = *static_cast<ManifestBudget*>(context);
	const size_t held = block != nullptr ? oldSize : 0;
	if (newSize == 0)
	{
		std::free(block); // NOLINT(cppcoreguidelines-no-malloc): Lua's allocator contract is realloc and free
		budget.memory -= held;
		return nullptr;
	}
	if (newSize > held && budget.memory - held + newSize > k_ManifestMemory)
	{
		return nullptr;
	}
	void* grown = std::realloc(block, newSize); // NOLINT(cppcoreguidelines-no-malloc)
	if (grown != nullptr)
	{
		budget.memory = budget.memory - held + newSize;
	}
	return grown;
}

void ManifestHook(lua_State* state, lua_Debug* /*debug*/)
{
	auto& budget = **static_cast<ManifestBudget**>(lua_getextraspace(state));
	budget.instructions -= k_HookStride;
	if (budget.instructions < 0)
	{
		luaL_error(state, "mod.lua runs too long for a table");
	}
}

/// The texts of an array field; nothing, with the reason, when it is not an array of texts
std::optional<std::vector<std::string>> TextsOf(lua_State* state, const char* field, std::string& error)
{
	std::vector<std::string> texts;
	const int type = lua_getfield(state, -1, field);
	if (type == LUA_TNIL)
	{
		lua_pop(state, 1);
		return texts;
	}
	if (type != LUA_TTABLE)
	{
		lua_pop(state, 1);
		error = std::string("mod.lua: ") + field + " must be a list of mod ids";
		return std::nullopt;
	}
	for (lua_Integer i = 1;; ++i)
	{
		const int item = lua_rawgeti(state, -1, i);
		if (item == LUA_TNIL)
		{
			lua_pop(state, 1);
			break;
		}
		if (item != LUA_TSTRING)
		{
			lua_pop(state, 2);
			error = std::string("mod.lua: ") + field + " must be a list of mod ids";
			return std::nullopt;
		}
		texts.emplace_back(lua_tostring(state, -1));
		lua_pop(state, 1);
	}
	lua_pop(state, 1);
	return texts;
}
} // namespace

std::optional<Manifest> ReadLuaManifest(std::string_view source, std::string& error)
{
	ManifestBudget budget;
	const std::unique_ptr<lua_State, decltype(&lua_close)> owned(lua_newstate(&ManifestAllocate, &budget), &lua_close);
	lua_State* state = owned.get();
	if (state == nullptr)
	{
		error = "mod.lua: no Lua state could be made";
		return std::nullopt;
	}
	*static_cast<ManifestBudget**>(lua_getextraspace(state)) = &budget;
	lua_sethook(state, &ManifestHook, LUA_MASKCOUNT, k_HookStride);
	if (luaL_loadbufferx(state, source.data(), source.size(), "@mod.lua", "t") != LUA_OK)
	{
		const char* message = lua_tostring(state, -1);
		error = message != nullptr ? message : "mod.lua does not load";
		return std::nullopt;
	}
	// no globals at all: a manifest is a table of texts, numbers and lists
	lua_newtable(state);
	lua_setupvalue(state, -2, 1);
	if (lua_pcall(state, 0, 1, 0) != LUA_OK)
	{
		const char* message = lua_tostring(state, -1);
		error = message != nullptr ? message : "mod.lua fails";
		return std::nullopt;
	}
	if (lua_type(state, -1) != LUA_TTABLE)
	{
		error = "mod.lua: it returns no table";
		return std::nullopt;
	}
	Manifest manifest {.format = k_ManifestFormat};
	// the text fields
	const std::array<std::pair<const char*, std::string*>, 5> k_Texts = {{{"id", &manifest.id},
	                                                                      {"name", &manifest.name},
	                                                                      {"version", &manifest.version},
	                                                                      {"author", &manifest.author},
	                                                                      {"description", &manifest.description}}};
	for (const auto& [field, value] : k_Texts)
	{
		const int type = lua_getfield(state, -1, field);
		if (type == LUA_TSTRING)
		{
			*value = lua_tostring(state, -1);
		}
		lua_pop(state, 1);
		if (type != LUA_TSTRING && type != LUA_TNIL)
		{
			error = std::string("mod.lua: ") + field + " must be a text";
			return std::nullopt;
		}
	}
	if (!IsModId(manifest.id))
	{
		error = "mod.lua: id \"" + manifest.id + "\" is not a mod id (lower case letters, digits and _)";
		return std::nullopt;
	}
	if (manifest.name.empty())
	{
		error = "mod.lua: the mod has no name";
		return std::nullopt;
	}
	const int api = lua_getfield(state, -1, "api");
	if (api == LUA_TNUMBER && lua_isinteger(state, -1) != 0 && lua_tointeger(state, -1) >= 0)
	{
		manifest.api = static_cast<int>(lua_tointeger(state, -1));
	}
	lua_pop(state, 1);
	if (api != LUA_TNIL && manifest.api == 0)
	{
		error = "mod.lua: api must be a whole number from 1";
		return std::nullopt;
	}
	const int changes = lua_getfield(state, -1, "changes_play");
	if (changes == LUA_TBOOLEAN)
	{
		manifest.changesPlay = lua_toboolean(state, -1) != 0;
	}
	lua_pop(state, 1);
	if (changes != LUA_TBOOLEAN && changes != LUA_TNIL)
	{
		error = "mod.lua: changes_play must be true or false";
		return std::nullopt;
	}
	const int online = lua_getfield(state, -1, "online");
	if (online == LUA_TSTRING)
	{
		const auto role = OnlineRoleNamed(lua_tostring(state, -1));
		lua_pop(state, 1);
		if (!role.has_value())
		{
			error = "mod.lua: online must be \"required\", \"client\" or \"offline\"";
			return std::nullopt;
		}
		manifest.online = *role;
	}
	else
	{
		lua_pop(state, 1);
		if (online != LUA_TNIL)
		{
			error = "mod.lua: online must be \"required\", \"client\" or \"offline\"";
			return std::nullopt;
		}
	}
	const std::array<std::pair<const char*, std::vector<std::string>*>, 3> k_Lists = {
	    {{"requires", &manifest.requiredMods}, {"load_after", &manifest.loadAfter}, {"load_before", &manifest.loadBefore}}};
	for (const auto& [field, value] : k_Lists)
	{
		auto texts = TextsOf(state, field, error);
		if (!texts.has_value())
		{
			return std::nullopt;
		}
		*value = std::move(*texts);
	}
	// what else it holds, which the loader does not read
	constexpr std::array<std::string_view, 12> k_Known = {"id",          "name",         "version",  "author",
	                                                      "description", "api",          "requires", "load_after",
	                                                      "load_before", "changes_play", "format",   "online"};
	lua_pushnil(state);
	while (lua_next(state, -2) != 0)
	{
		if (lua_type(state, -2) != LUA_TSTRING)
		{
			manifest.warnings.emplace_back("mod.lua: a key that is not a name, ignored");
		}
		else if (const std::string key = lua_tostring(state, -2);
		         std::ranges::find(k_Known, std::string_view(key)) == k_Known.end())
		{
			manifest.warnings.push_back("mod.lua: unknown key " + key + ", ignored");
		}
		lua_pop(state, 1);
	}
	std::ranges::sort(manifest.warnings);
	return manifest;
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

int EachSetting(const ScriptMod& mod, ModLoaderSettingFn each, void* context)
{
	return mod.EachSetting(each, context);
}

int SetSetting(ScriptMod& mod, const char* name, int64_t value)
{
	return mod.SetSetting(name, value);
}

} // namespace mod_loader
