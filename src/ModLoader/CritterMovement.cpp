/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "CritterMovement.h"

#include <cmath>

#include <algorithm>
#include <array>
#include <iterator>
#include <string>
#include <string_view>

#include <lauxlib.h>
#include <lua.h>

#include "PlantWords.h"

namespace mod_loader
{

namespace
{
/// A pair { least, most } at the table's `field`, each from `least` to `most`, in thousandths; why not
std::optional<std::string> PairOf(lua_State* state, int table, const char* field, double least, double most, int64_t& first,
                                  int64_t& second)
{
	lua_getfield(state, table, field);
	std::optional<std::string> error;
	if (lua_type(state, -1) == LUA_TTABLE)
	{
		const int pair = lua_absindex(state, -1);
		lua_rawgeti(state, pair, 1);
		lua_rawgeti(state, pair, 2);
		const bool numbers = lua_type(state, -2) == LUA_TNUMBER && lua_type(state, -1) == LUA_TNUMBER;
		const double a = numbers ? lua_tonumber(state, -2) : 0.0;
		const double b = numbers ? lua_tonumber(state, -1) : 0.0;
		lua_pop(state, 2);
		if (!numbers || !(a >= least && b <= most && a <= b))
		{
			error = std::string(field) + " is { least, most }, from " + std::to_string(least) + " to " + std::to_string(most);
		}
		else
		{
			constexpr double k_Thousand = 1000.0;
			first = std::llround(a * k_Thousand);
			second = std::llround(b * k_Thousand);
		}
	}
	else if (lua_type(state, -1) != LUA_TNIL)
	{
		error = std::string(field) + " is { least, most }";
	}
	lua_pop(state, 1);
	return error;
}
} // namespace

std::optional<std::string> ReadCritterMovement(lua_State* state, int table, ModSdkCritterMovement& into)
{
	table = lua_absindex(state, table);
	lua_getfield(state, table, "words");
	if (lua_type(state, -1) == LUA_TTABLE)
	{
		const int words = lua_absindex(state, -1);
		constexpr std::array<std::string_view, 2> k_Keys = {"biomes", "grounds"};
		std::optional<std::string> error;
		if (const auto unknown = UnknownIn(state, words, k_Keys); unknown.has_value())
		{
			error = "words has no key " + *unknown;
		}
		if (!error.has_value())
		{
			error = WordBits(state, words, "biomes", k_ModSdkBiomeWords, into.biomes);
		}
		if (!error.has_value())
		{
			error = WordBits(state, words, "grounds", k_ModSdkGroundWords, into.grounds);
		}
		if (!error.has_value() && into.biomes == 0 && into.grounds == 0)
		{
			error = "words names some biomes or grounds";
		}
		if (error.has_value())
		{
			lua_pop(state, 1);
			return error;
		}
	}
	else if (lua_type(state, -1) != LUA_TNIL)
	{
		lua_pop(state, 1);
		return "words is a table { biomes = {...}, grounds = {...} }";
	}
	lua_pop(state, 1);
	lua_getfield(state, table, "movement");
	if (lua_type(state, -1) == LUA_TTABLE)
	{
		const int movement = lua_absindex(state, -1);
		constexpr std::array<std::string_view, 7> k_Keys = {"routine", "speed", "loop", "rest", "reach", "flee", "sideways"};
		std::optional<std::string> error;
		if (const auto unknown = UnknownIn(state, movement, k_Keys); unknown.has_value())
		{
			error = "movement has no key " + *unknown;
		}
		if (!error.has_value())
		{
			lua_getfield(state, movement, "routine");
			const std::string_view routine = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "own";
			constexpr std::array<std::string_view, 4> k_Routines = {"own", "swim", "hover", "walk"};
			const auto found = std::ranges::find(k_Routines, routine);
			if (found == k_Routines.end() || (lua_type(state, -1) != LUA_TSTRING && lua_type(state, -1) != LUA_TNIL))
			{
				error = "a movement's routine is own, swim, hover or walk";
			}
			else
			{
				into.routine = static_cast<int>(std::distance(k_Routines.begin(), found));
			}
			lua_pop(state, 1);
		}
		constexpr double k_Fastest = 20.0;
		constexpr double k_Farthest = 100.0;
		constexpr double k_Longest = 60.0;
		if (!error.has_value())
		{
			error = PairOf(state, movement, "speed", 0.0, k_Fastest, into.speedLeast, into.speedMost);
		}
		if (!error.has_value())
		{
			error = Thousandths(state, movement, "loop", 0.0, 10.0, into.loop);
		}
		if (!error.has_value())
		{
			error = PairOf(state, movement, "rest", 0.0, k_Longest, into.restLeast, into.restMost);
		}
		if (!error.has_value())
		{
			error = Thousandths(state, movement, "reach", 0.0, k_Farthest, into.reach);
		}
		if (!error.has_value())
		{
			error = Thousandths(state, movement, "flee", 0.0, k_Farthest, into.flee);
		}
		if (!error.has_value())
		{
			lua_getfield(state, movement, "sideways");
			if (lua_type(state, -1) == LUA_TBOOLEAN)
			{
				into.sideways = lua_toboolean(state, -1) != 0 ? 1 : 0;
			}
			else if (lua_type(state, -1) != LUA_TNIL)
			{
				error = "a movement's sideways is true or false";
			}
			lua_pop(state, 1);
		}
		if (error.has_value())
		{
			lua_pop(state, 1);
			return error;
		}
	}
	else if (lua_type(state, -1) != LUA_TNIL)
	{
		lua_pop(state, 1);
		return "movement is a table { routine, speed, loop, rest, reach, flee, sideways }";
	}
	lua_pop(state, 1);
	return std::nullopt;
}

} // namespace mod_loader
