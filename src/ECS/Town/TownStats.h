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
#include <optional>
#include <vector>

#include <entt/core/fwd.hpp>
#include <entt/entity/entity.hpp>

#include "ECS/Components/Town.h"
#include "Enums.h"

// The town's TownStats. The villagers' counts are kept as running counts, as the original's: moved when a villager
// joins or leaves the town, grows up, picks up or drops food and wood, changes its disciple type or its tribe's info
// (town_villagers, villager resources, disciples, VillagerHome). The abodes' part is kept running too: moved when an
// abode is first made functional (AddAbodeToTownStats) or leaves its town built (RemoveAbodeFromTownStats), and when a
// villager moves into or out of one of the town's homes or grows up in one; a load keeps the totals as they were
// saved. The plans and the building sites are kept running as they join or leave the town's lists. Only the wood at
// the sites is counted again, at the town's turn and between turns (AsTheyStand): a sum of whole numbers, the same as
// the original's running one.

namespace openblack
{
struct GAbodeInfo;
enum class MeshId : uint32_t;
} // namespace openblack

namespace openblack::ecs::town_stats
{
/// The town turn's stats: the town's running counts as they stand, with the wood at the town's building sites counted
/// again
[[nodiscard]] components::TownStats Compute(entt::entity town);
/// One abode as the town's stats count it: its places, whether it is a civic building or a wonder, and its abode number
struct CountedAbode
{
	uint32_t maxVillagers {0};
	uint32_t maxChildren {0};
	bool civic {false};
	bool wonder {false};
	AbodeNumber number {};
};
/// The stats with one more abode counted, as it is first made functional: its places are free places and space left,
/// one more abode added, a wonder counted; with places, one more abode with places and its adult and child places; a
/// civic building counted; one more of its abode number
[[nodiscard]] components::TownStats WithAbode(components::TownStats stats, const CountedAbode& abode);
/// The stats with an abode taken off as it leaves its town built: the inverse of WithAbode, but the abodes added stay
/// and the space left loses both its places, whoever still lives in it
[[nodiscard]] components::TownStats WithoutAbode(components::TownStats stats, const CountedAbode& abode);
/// The stats after a villager moves into one of the town's homes (one place less, of a child's or an adult's kind, and
/// one less space left), or out of one (the inverse)
[[nodiscard]] components::TownStats WithVillagerMovedIn(components::TownStats stats, bool child);
[[nodiscard]] components::TownStats WithVillagerMovedOut(components::TownStats stats, bool child);
/// The stats after a child housed in one of the town's homes grows up: one adult place less free, one child place more
[[nodiscard]] components::TownStats WithHousedChildGrownUp(components::TownStats stats);
/// The abode as its town's stats count it, by its info record (its town's tribe's when it has no record of its own);
/// an abode with no record counts with no places, of its own abode number
[[nodiscard]] CountedAbode CountedOf(entt::entity abode, Tribe townTribe);
/// A plan or a building site as the town's stats count it: whether it is of a civic building or of a wonder
struct CountedPlan
{
	bool civic {false};
	bool wonder {false};
};
/// The stats with one more plan (one more plan, a civic plan, a planned wonder) or one plan less
[[nodiscard]] components::TownStats WithPlan(components::TownStats stats, CountedPlan plan);
[[nodiscard]] components::TownStats WithoutPlan(components::TownStats stats, CountedPlan plan);
/// The stats with one more building site of the town (one more site, a civic site, a wonder site) or one site less
[[nodiscard]] components::TownStats WithSite(components::TownStats stats, CountedPlan site);
[[nodiscard]] components::TownStats WithoutSite(components::TownStats stats, CountedPlan site);
/// The abode counted in its town's stats, as it is first made functional (or made whole by a land script)
void AddAbodeToTownStats(entt::entity town, entt::entity abode);
/// The abode taken off its town's stats, as it leaves the town built
void RemoveAbodeFromTownStats(entt::entity town, entt::entity abode);
/// The villager's move into or out of one of the town's homes, in the town's stats
void VillagerMoveIntoAbode(entt::entity town, entt::entity villager);
void VillagerMoveOutOfAbode(entt::entity town, entt::entity villager);
/// The food for dinner after a villager of the town changes to an info of another tribe: the total plus the new info's
/// food less the old's, both made floats first
[[nodiscard]] float AddFoodForDinnerChange(float total, uint32_t oldFood, uint32_t newFood);
/// A town's room for villagers: the places of its counted abodes and the places still free in them
struct TownRoom
{
	uint32_t adultPlaces {0};    ///< Max villagers of the counted abodes with places
	uint32_t childPlaces {0};    ///< Max children of the counted abodes with places
	int32_t freeAdultPlaces {0}; ///< Max villagers of the counted abodes less the adults housed in them
	int32_t spaceLeft {0};       ///< Max villagers and max children of the counted abodes less everyone housed in them
};
/// The room with one more counted abode: its max villagers less its adults are free; its max villagers and max children
/// are places when it has any
[[nodiscard]] TownRoom AddAbodeRoom(TownRoom room, uint32_t maxVillagers, uint32_t maxChildren, uint32_t adultsHoused);
/// The space left with one more counted abode: its max villagers and max children less the adults and children housed
/// in it (signed: an over-full home takes from the others)
[[nodiscard]] int32_t AddAbodeSpaceLeft(int32_t spaceLeft, uint32_t maxVillagers, uint32_t maxChildren, uint32_t adultsHoused,
                                        uint32_t childrenHoused);
/// The town's room as it stands now: its running counts, moved at once when an abode is first made functional or leaves
/// the town and when a villager moves into or out of a home or grows up in one
[[nodiscard]] TownRoom RoomOf(entt::entity town);
/// A town's buildings as its stats count them: the abodes with places, the civic ones and how many of each abode number
struct TownBuildings
{
	uint32_t abodesWithPlaces {0};             ///< Counted abodes with max villagers + max children != 0
	uint32_t civicBuildings {0};               ///< Counted abodes of a civic type
	std::array<uint8_t, 16> abodesByNumber {}; ///< Counted abodes per abode number (bytes, as the original's)
};
/// The buildings with one more counted abode: one with places when it has any, one civic building when it is civic,
/// and one more of its abode number (a number out of the table counts nowhere)
[[nodiscard]] TownBuildings AddAbodeBuildings(TownBuildings buildings, uint32_t maxVillagers, uint32_t maxChildren, bool civic,
                                              AbodeNumber number);
/// The town's buildings as they stand now: its running counts, moved at once when an abode is first made functional or
/// leaves the town
[[nodiscard]] TownBuildings BuildingsOf(entt::entity town);
/// The town turn's stats with the counts the original keeps running put back as they stand now: the buildings and the
/// room (the town's running counts) and the wood at the sites (WoodAtSites, which openblack counts at the town's turn)
[[nodiscard]] components::TownStats AsTheyStand(components::TownStats stats, entt::entity town);
/// The wood at the town's building sites as it stands now: each site's wood for the stats, for the sites whose town is
/// this town. The original keeps it as a running sum, moved as sites join or leave the town and as wood is added to or
/// taken from them
[[nodiscard]] float WoodAtSites(entt::entity town);
/// The abodes of the town: Abode::townId == Town::id, newest first (the creation index from high to low, as
/// town_queries' congregation point: an abode joining the town goes to the head)
[[nodiscard]] std::vector<entt::entity> AbodesOf(entt::entity town);
/// The abode's GAbodeInfo: the record of its abode number and mesh, else its tribe's (as influence::AbodeInfoOf;
/// (inferred) openblack keeps no info pointer); nullptr when none
[[nodiscard]] const GAbodeInfo* AbodeInfoOf(entt::entity abode, Tribe tribe);
/// The resource id of an info record's mesh, as resources::HashIdentifier gives it (the hashed text of the mesh's
/// number), without making the text a string: the abode info lookups compare it with each record they read
[[nodiscard]] entt::id_type MeshIdHash(MeshId mesh);
/// (TRIBE_TYPE, ABODE_NUMBER): the FIRST record whose tribe is the given one or Tribe::NONE and whose number matches;
/// null when none. (GAbodeInfo::Find of InfoConstants.cpp keeps the last match and throws without one: this one is the
/// original's)
[[nodiscard]] const GAbodeInfo* FindAbodeInfo(Tribe tribe, AbodeNumber number);
/// The civic ABODE_TYPEs: Totem 0x14, StoragePit 0x24, Creche 0x44, Workshop 0x84, Wonder 0x100, Graveyard 0x204,
/// TownCentre 0x404, FootballPitch 0x1004, SpellDispenser 0x2004; not Field 0x4004 nor Citadel 0x804
[[nodiscard]] bool IsCivic(AbodeType type);
} // namespace openblack::ecs::town_stats
