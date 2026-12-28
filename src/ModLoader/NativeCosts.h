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
#include <array>
#include <string_view>
#include <utility>

/// The game's natives' charges to a mod's instruction budget, by class and by name, and the natives charged nothing:
/// header only, so the mod loader's tests read the same tables the loader charges by
namespace mod_loader
{

/// What the game's natives cost a mod's instruction budget, which no instruction count sees: the instructions each class
/// of native is charged as it is called, and each item a native's list gives, so a call that asks the game for much
/// is stopped as one that runs long is (docs/wiki/sdk/sandbox-and-determinism.md#cost-limits). Fixed numbers, the same
/// on every machine, never changed while the game runs (MEASURED: see the commit that sets them)
enum class NativeCost : uint8_t
{
	/// a lookup of one thing's or place's data
	Read,
	/// a change to one thing or a mark
	Write,
	/// a thing, a flock or a building made
	Make,
	/// a reading of the land at a point (its maps made again once a land)
	LandRead,
	/// a change to a town's stores, which may make or take away one of its piles
	Stores,
};
// (each class's median time a call over the bench run's loads, in the instructions as long a time runs, rounded up;
// the stores' over the loads where each change cost a pile's making or taking away, steady there: the commit that sets
// them gives the measure and its sources)
inline constexpr std::array<int64_t, 5> k_NativeCosts {1, 2, 120, 2, 171};
inline constexpr int64_t k_ListItemCost = 3;
static_assert(std::ranges::all_of(k_NativeCosts, [](int64_t cost) { return cost > 0; }) && k_ListItemCost > 0,
              "the natives' charges are measured, never a guess");
/// A reading of the land that asks for its fresh water (sdk.world.read's metres): its search for the waterline costs by
/// what it looked at, which the reading counts (the shore's squares looked up, the pieces and the river beds' triangles
/// measured), the same on every machine. Fitted on the bench's poses (the commit that sets them gives the fit): the read
/// with its search, and each square and each piece, the last two in hundredths of an instruction
inline constexpr int64_t k_FreshWaterReadCost = 33;
inline constexpr int64_t k_FreshWaterSquareCentiCost = 12;
inline constexpr int64_t k_FreshWaterPieceCentiCost = 107;
static_assert(k_FreshWaterReadCost > 0 && k_FreshWaterSquareCentiCost > 0 && k_FreshWaterPieceCentiCost > 0,
              "the fresh water search's charges are measured, never a guess");
/// A fresh water reading's whole charge: the read with its search, and its squares and pieces in hundredths, rounded
/// up as a whole
[[nodiscard]] constexpr int64_t FreshWaterReadCharge(uint32_t squares, uint32_t pieces) noexcept
{
	const int64_t centi = (static_cast<int64_t>(squares) * k_FreshWaterSquareCentiCost) +
	                      (static_cast<int64_t>(pieces) * k_FreshWaterPieceCentiCost);
	return k_FreshWaterReadCost + ((centi + 99) / 100);
}
static_assert(FreshWaterReadCharge(0, 0) == k_FreshWaterReadCost && FreshWaterReadCharge(1, 0) == k_FreshWaterReadCost + 1 &&
                  FreshWaterReadCharge(441, 52) == k_FreshWaterReadCost + 109,
              "a fresh water reading's charge is its read and its search's hundredths, rounded up once");
/// Each native the turn's calls reach, by its name, and its class
inline constexpr std::array<std::pair<std::string_view, NativeCost>, 48> k_NativeClasses {{
    {"sdk.habitat.at", NativeCost::Read},
    {"sdk.model.set_material", NativeCost::Write},
    {"sdk.model.set_slot", NativeCost::Write},
    {"sdk.random.game", NativeCost::Read},
    {"sdk.random.hash", NativeCost::Read},
    {"sdk.random.local_stream", NativeCost::Read},
    {"sdk.settings.get", NativeCost::Read},
    {"sdk.state.get", NativeCost::Read},
    {"sdk.state.remove", NativeCost::Write},
    {"sdk.state.set", NativeCost::Write},
    {"sdk.text.get", NativeCost::Read},
    {"sdk.turn", NativeCost::Read},
    {"sdk.ui.info", NativeCost::Write},
    {"sdk.ui.thing_info", NativeCost::Write},
    {"sdk.world.attach", NativeCost::Write},
    {"sdk.world.build", NativeCost::Make},
    {"sdk.world.building_of", NativeCost::Read},
    {"sdk.world.change_stores", NativeCost::Stores},
    {"sdk.world.detach", NativeCost::Write},
    {"sdk.world.flock_members", NativeCost::Read},
    {"sdk.world.flock_of", NativeCost::Read},
    {"sdk.world.ground", NativeCost::Read},
    {"sdk.world.home_of", NativeCost::Read},
    {"sdk.world.job_of", NativeCost::Read},
    {"sdk.world.join_flock", NativeCost::Write},
    {"sdk.world.kind_of", NativeCost::Read},
    {"sdk.world.land", NativeCost::Read},
    {"sdk.world.lands", NativeCost::Read},
    {"sdk.world.make", NativeCost::Make},
    {"sdk.world.make_flock", NativeCost::Make},
    {"sdk.world.make_object", NativeCost::Make},
    {"sdk.world.move_stores", NativeCost::Stores},
    {"sdk.world.owned_by", NativeCost::Read},
    {"sdk.world.owner_of", NativeCost::Read},
    {"sdk.world.place_of", NativeCost::Read},
    {"sdk.world.read", NativeCost::LandRead},
    {"sdk.world.release", NativeCost::Write},
    {"sdk.world.remove", NativeCost::Write},
    {"sdk.world.residents_of", NativeCost::Read},
    {"sdk.world.send", NativeCost::Write},
    {"sdk.world.set_drawn_depth", NativeCost::Write},
    {"sdk.world.set_job", NativeCost::Write},
    {"sdk.world.set_owner", NativeCost::Write},
    {"sdk.world.size", NativeCost::Read},
    {"sdk.world.stores", NativeCost::Read},
    {"sdk.world.towns", NativeCost::Read},
    {"sdk.world.words", NativeCost::Read},
    {"sdk.world.workers_of", NativeCost::Read},
}};
static_assert(std::ranges::is_sorted(k_NativeClasses, {}, &std::pair<std::string_view, NativeCost>::first) &&
                  std::ranges::adjacent_find(k_NativeClasses, {}, &std::pair<std::string_view, NativeCost>::first) ==
                      k_NativeClasses.end(),
              "the natives' classes listed once each, by name");
/// A native's cost by its name, found as the game is built: a native not in k_NativeClasses does not build (the throw
/// is no constant expression), so no native is ever charged a class it was not given
consteval int64_t CostOfNative(std::string_view name)
{
	for (const auto& [native, cost] : k_NativeClasses)
	{
		if (native == name)
		{
			return k_NativeCosts.at(static_cast<size_t>(cost));
		}
	}
	throw "a native the turn's calls reach is missing from k_NativeClasses";
}
/// The natives charged nothing: the stages' own (the handlers', the definitions', the assets' and the load steps'
/// registrars, refused in the turn) and the test runs'; every function of the sdk table is in k_NativeClasses or here
/// (test_mod_scripts)
inline constexpr std::array<std::string_view, 22> k_UnchargedNatives {
    "sdk.assets.files",
    "sdk.define.ambience",
    "sdk.define.building_look",
    "sdk.define.component",
    "sdk.define.display",
    "sdk.define.ground_words",
    "sdk.define.replace_mesh",
    "sdk.define.retexture",
    "sdk.on.arrived",
    "sdk.on.ate",
    "sdk.on.built",
    "sdk.on.day",
    "sdk.on.decide",
    "sdk.on.gone",
    "sdk.on.land",
    "sdk.on.lost",
    "sdk.on.made",
    "sdk.on.modify",
    "sdk.on.nth_turn",
    "sdk.on.turn",
    "sdk.test.equal",
    "sdk.ui.load_step",
};

} // namespace mod_loader
