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

#include <algorithm>

/// What the mods' modifier points (sdk.on.modify, docs/wiki/sdk/api.md) may make of the game's values: each kept
/// within bounds whatever a mod gives, so that no mod breaks a villager's needs. Pure
namespace openblack::mod_needs
{

/// The most a mod's hunger share may be, in thousandths of the game's own (ten times)
inline constexpr int64_t k_MostHunger = 10000;
/// The most times its own a mod's meal may be
inline constexpr int64_t k_MostMealTimes = 10;

/// How fast a villager grows hungry, as a share of the game's own rate, from the thousandths a mod gave: 0 to 10
[[nodiscard]] constexpr float HungerShare(int64_t thousandths)
{
	return static_cast<float>(std::clamp<int64_t>(thousandths, 0, k_MostHunger)) / 1000.0f;
}

/// The food a villager eats at a meal, from the game's own amount and what a mod gave: 0 to ten times its own
[[nodiscard]] constexpr uint32_t Meal(uint32_t own, int64_t given)
{
	return static_cast<uint32_t>(std::clamp<int64_t>(given, 0, static_cast<int64_t>(own) * k_MostMealTimes));
}

} // namespace openblack::mod_needs
