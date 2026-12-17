/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "PlantWords.h"

#include <cmath>

#include <algorithm>
#include <array>
#include <iterator>
#include <span>
#include <string>
#include <string_view>

#include <lauxlib.h>
#include <lua.h>

namespace mod_loader
{

namespace
{
constexpr double k_Thousand = 1000.0;
} // namespace

std::optional<std::string> UnknownIn(lua_State* state, int table, std::span<const std::string_view> known)
{
	std::optional<std::string> unknown;
	lua_pushnil(state);
	while (lua_next(state, table) != 0)
	{
		lua_pop(state, 1);
		if (!unknown.has_value() && (lua_type(state, -1) != LUA_TSTRING ||
		                             std::ranges::find(known, std::string_view(lua_tostring(state, -1))) == known.end()))
		{
			unknown = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "?";
		}
	}
	return unknown;
}

std::optional<std::string> WordBits(lua_State* state, int table, const char* field, std::span<const ModSdkWord> words,
                                    uint32_t& bits)
{
	lua_getfield(state, table, field);
	std::optional<std::string> error;
	if (lua_type(state, -1) == LUA_TTABLE)
	{
		const auto length = static_cast<lua_Integer>(lua_rawlen(state, -1));
		for (lua_Integer i = 1; i <= length && !error.has_value(); ++i)
		{
			lua_rawgeti(state, -1, i);
			const std::string_view word = lua_type(state, -1) == LUA_TSTRING ? lua_tostring(state, -1) : "";
			const auto found = std::ranges::find_if(words, [word](const ModSdkWord& one) { return word == one.word; });
			if (found == words.end())
			{
				error = std::string(word.empty() ? "?" : word) + " is not one of the " + field + " words";
			}
			else
			{
				bits |= 1U << static_cast<uint32_t>(std::distance(words.begin(), found));
			}
			lua_pop(state, 1);
		}
	}
	else if (lua_type(state, -1) != LUA_TNIL)
	{
		error = std::string(field) + " is a list of words";
	}
	lua_pop(state, 1);
	return error;
}

std::optional<std::string> Thousandths(lua_State* state, int table, const char* field, double least, double most, int64_t& into)
{
	lua_getfield(state, table, field);
	std::optional<std::string> error;
	if (lua_type(state, -1) == LUA_TNUMBER)
	{
		const double value = lua_tonumber(state, -1);
		if (!(value >= least && value <= most))
		{
			error = std::string(field) + " is a number from " + std::to_string(least) + " to " + std::to_string(most);
		}
		else
		{
			into = std::llround(value * k_Thousand);
		}
	}
	else if (lua_type(state, -1) != LUA_TNIL)
	{
		error = std::string(field) + " is a number";
	}
	lua_pop(state, 1);
	return error;
}

std::optional<std::string> ReadPlantWords(lua_State* state, int table, ModSdkPlantWords& into)
{
	table = lua_absindex(state, table);
	// the words
	lua_getfield(state, table, "words");
	if (lua_type(state, -1) == LUA_TTABLE)
	{
		constexpr std::array<std::string_view, 2> k_Keys = {"biomes", "grounds"};
		if (auto unknown = UnknownIn(state, lua_absindex(state, -1), k_Keys); unknown.has_value())
		{
			lua_pop(state, 1);
			return "words has no key " + *unknown;
		}
		const int words = lua_absindex(state, -1);
		auto error = WordBits(state, words, "biomes", k_ModSdkBiomeWords, into.biomes);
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
	// the patches: metres across, and the share of the ground they cover
	lua_getfield(state, table, "patch");
	if (lua_type(state, -1) == LUA_TTABLE)
	{
		const int patch = lua_absindex(state, -1);
		constexpr std::array<std::string_view, 2> k_Keys = {"metres", "mean"};
		auto error =
		    UnknownIn(state, patch, k_Keys).transform([](const std::string& key) { return "patch has no key " + key; });
		constexpr double k_WidestPatch = 200.0;
		if (!error.has_value())
		{
			error = Thousandths(state, patch, "metres", 1.0, k_WidestPatch, into.patchMetres);
		}
		if (!error.has_value())
		{
			error = Thousandths(state, patch, "mean", 0.05, 0.95, into.patchMean);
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
		return "patch is a table { metres, mean }";
	}
	lua_pop(state, 1);
	// the slope: all plants up to `full` degrees, none from `none`
	lua_getfield(state, table, "slope");
	if (lua_type(state, -1) == LUA_TTABLE)
	{
		const int slope = lua_absindex(state, -1);
		constexpr std::array<std::string_view, 2> k_Keys = {"full", "none"};
		auto error =
		    UnknownIn(state, slope, k_Keys).transform([](const std::string& key) { return "slope has no key " + key; });
		if (!error.has_value())
		{
			error = Thousandths(state, slope, "full", 0.0, 90.0, into.slopeFull);
		}
		if (!error.has_value())
		{
			error = Thousandths(state, slope, "none", 0.0, 90.0, into.slopeNone);
		}
		if (!error.has_value() && (into.slopeFull < 0 || into.slopeNone < 0 || into.slopeFull > into.slopeNone))
		{
			error = "slope is { full, none }, both given, full at most none";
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
		return "slope is a table { full, none }";
	}
	lua_pop(state, 1);
	return std::nullopt;
}

} // namespace mod_loader
