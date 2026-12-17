/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "TownStats.h"

#include <charconv>

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

#include <entt/core/hashed_string.hpp>

#include "ECS/BuildingSites.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/Mesh.h"
#include "ECS/MemberLists.h"
#include "ECS/ObjectCreationIndex.h"
#include "ECS/Registry.h"
#include "ECS/Villager/VillagerCore.h"
#include "InfoConstants.h"
#include "Locator.h"

// The town's statistics (TownStats.h)

namespace openblack::ecs::town_stats
{
using namespace components;

namespace
{
Registry& Entities()
{
	return Locator::entitiesRegistry::value();
}

} // namespace

bool IsCivic(AbodeType type)
{
	switch (static_cast<uint32_t>(type))
	{
	case 0x14:   // Totem
	case 0x24:   // StoragePit
	case 0x44:   // Creche
	case 0x84:   // Workshop
	case 0x100:  // Wonder
	case 0x204:  // Graveyard
	case 0x404:  // TownCentre
	case 0x1004: // FootballPitch
	case 0x2004: // SpellDispenser
		return true;
	default:
		return false;
	}
}

const GAbodeInfo* FindAbodeInfo(Tribe tribe, AbodeNumber number)
{
	// The abode info records in order: the first match of tribe and number
	for (const auto& info : Locator::infoConstants::value().abode)
	{
		if ((info.tribeType == tribe || info.tribeType == Tribe::NONE) && info.abodeNumber == number)
		{
			return &info;
		}
	}
	return nullptr;
}

const GAbodeInfo* AbodeInfoOf(entt::entity abode, Tribe tribe)
{
	auto& registry = Entities();
	const auto* component = registry.TryGet<const Abode>(abode);
	if (component == nullptr)
	{
		return nullptr;
	}
	const auto* mesh = registry.TryGet<const Mesh>(abode);
	const auto meshId = mesh != nullptr ? mesh->id : 0;
	const GAbodeInfo* byTribe = nullptr;
	for (const auto& info : Locator::infoConstants::value().abode)
	{
		if (info.abodeNumber != component->type)
		{
			continue;
		}
		if (MeshIdHash(info.meshId) == meshId)
		{
			return &info;
		}
		if (byTribe == nullptr && info.tribeType == tribe)
		{
			byTribe = &info;
		}
	}
	return byTribe;
}

entt::id_type MeshIdHash(MeshId mesh)
{
	// the decimal text HashIdentifier formats, hashed over its length
	std::array<char, 16> text {};
	const auto written = std::to_chars(text.data(), text.data() + text.size(), static_cast<uint32_t>(mesh));
	return entt::hashed_string::value(text.data(), static_cast<size_t>(written.ptr - text.data()));
}

std::vector<entt::entity> AbodesOf(entt::entity town)
{
	auto& registry = Entities();
	std::vector<entt::entity> abodes;
	const auto* t = registry.TryGet<const Town>(town);
	if (t == nullptr)
	{
		return abodes;
	}
	// each abode's creation index read once, then the same comparisons on it (so the same order, ties included)
	// (the town's abodes come in the walk's order, so ties keep theirs)
	std::vector<std::pair<int64_t, entt::entity>> found;
	for (const auto entity : town_census::AbodesOf(registry, t->id))
	{
		found.emplace_back(object_index::Of(entity), entity);
	}
	std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
	abodes.reserve(found.size());
	for (const auto& [index, entity] : found)
	{
		abodes.push_back(entity);
	}
	return abodes;
}

TownRoom AddAbodeRoom(TownRoom room, uint32_t maxVillagers, uint32_t maxChildren, uint32_t adultsHoused)
{
	// The free adult places: the max villagers less the adults housed (signed: an over-full home takes from the others)
	room.freeAdultPlaces += static_cast<int32_t>(maxVillagers) - static_cast<int32_t>(adultsHoused);
	// With places: its adult and child places
	if (maxVillagers + maxChildren != 0)
	{
		room.adultPlaces += maxVillagers;
		room.childPlaces += maxChildren;
	}
	return room;
}

int32_t AddAbodeSpaceLeft(int32_t spaceLeft, uint32_t maxVillagers, uint32_t maxChildren, uint32_t adultsHoused,
                          uint32_t childrenHoused)
{
	// The original adds both places as the abode is made functional and moves the sum by one as each villager moves into
	// or out of one of the town's homes
	return spaceLeft + static_cast<int32_t>(maxVillagers + maxChildren) - static_cast<int32_t>(adultsHoused) -
	       static_cast<int32_t>(childrenHoused);
}

TownRoom RoomOf(entt::entity town)
{
	const auto* t = Entities().TryGet<const Town>(town);
	if (t == nullptr)
	{
		return {};
	}
	// The town's running counts
	return {.adultPlaces = t->stats.adultPlaces,
	        .childPlaces = t->stats.childPlaces,
	        .freeAdultPlaces = t->stats.freeAdultPlaces,
	        .spaceLeft = t->stats.totalSpaceLeft};
}

TownBuildings AddAbodeBuildings(TownBuildings buildings, uint32_t maxVillagers, uint32_t maxChildren, bool civic,
                                AbodeNumber number)
{
	// With places: one more abode with places
	if (maxVillagers + maxChildren != 0)
	{
		++buildings.abodesWithPlaces;
	}
	// A civic building
	if (civic)
	{
		++buildings.civicBuildings;
	}
	// The count of its abode number (a byte)
	if (const auto n = static_cast<size_t>(static_cast<int32_t>(number)); n < buildings.abodesByNumber.size())
	{
		auto& count = buildings.abodesByNumber.at(n);
		count = static_cast<uint8_t>(count + 1);
	}
	return buildings;
}

TownBuildings BuildingsOf(entt::entity town)
{
	const auto* t = Entities().TryGet<const Town>(town);
	if (t == nullptr)
	{
		return {};
	}
	// The town's running counts
	return {.abodesWithPlaces = t->stats.abodesWithPlaces,
	        .civicBuildings = t->stats.civicBuildings,
	        .abodesByNumber = t->stats.abodesByNumber};
}

TownStats AsTheyStand(TownStats stats, entt::entity town)
{
	auto& registry = Entities();
	if (!registry.Valid(town) || !registry.AllOf<Town>(town))
	{
		return stats;
	}
	const auto buildings = BuildingsOf(town);
	stats.abodesWithPlaces = buildings.abodesWithPlaces;
	stats.civicBuildings = buildings.civicBuildings;
	stats.abodesByNumber = buildings.abodesByNumber;
	const auto room = RoomOf(town);
	stats.adultPlaces = room.adultPlaces;
	stats.childPlaces = room.childPlaces;
	stats.freeAdultPlaces = room.freeAdultPlaces;
	stats.totalSpaceLeft = room.spaceLeft;
	const auto& kept = registry.Get<const Town>(town).stats;
	stats.freeChildPlaces = kept.freeChildPlaces;
	stats.abodesAdded = kept.abodesAdded;
	stats.wonders = kept.wonders;
	stats.plans = kept.plans;
	stats.sites = kept.sites;
	stats.civicSites = kept.civicSites;
	stats.civicPlans = kept.civicPlans;
	stats.plannedWonders = kept.plannedWonders;
	stats.wonderSites = kept.wonderSites;
	stats.woodAtSites = WoodAtSites(town);
	return stats;
}

TownStats Compute(entt::entity town)
{
	auto& registry = Entities();
	if (!registry.Valid(town) || !registry.AllOf<Town>(town))
	{
		return {};
	}
	// The counts as they stand: kept running, never counted again
	auto stats = registry.Get<const Town>(town).stats;
	// The wood at the sites whose town is this town
	stats.woodAtSites = WoodAtSites(town);
	return stats;
}

TownStats WithAbode(TownStats stats, const CountedAbode& abode)
{
	// Its places free and its space left, with nobody in it yet: the moves into it take them
	const auto room = AddAbodeRoom(
	    {.adultPlaces = stats.adultPlaces, .childPlaces = stats.childPlaces, .freeAdultPlaces = stats.freeAdultPlaces},
	    abode.maxVillagers, abode.maxChildren, 0);
	stats.adultPlaces = room.adultPlaces;
	stats.childPlaces = room.childPlaces;
	stats.freeAdultPlaces = room.freeAdultPlaces;
	stats.freeChildPlaces += abode.maxChildren;
	stats.totalSpaceLeft = AddAbodeSpaceLeft(stats.totalSpaceLeft, abode.maxVillagers, abode.maxChildren, 0, 0);
	// One more abode added, and a wonder
	++stats.abodesAdded;
	if (abode.wonder)
	{
		++stats.wonders;
	}
	// With places, a civic building, its abode number
	const auto buildings = AddAbodeBuildings({.abodesWithPlaces = stats.abodesWithPlaces,
	                                          .civicBuildings = stats.civicBuildings,
	                                          .abodesByNumber = stats.abodesByNumber},
	                                         abode.maxVillagers, abode.maxChildren, abode.civic, abode.number);
	stats.abodesWithPlaces = buildings.abodesWithPlaces;
	stats.civicBuildings = buildings.civicBuildings;
	stats.abodesByNumber = buildings.abodesByNumber;
	return stats;
}

TownStats WithoutAbode(TownStats stats, const CountedAbode& abode)
{
	// Both its places off the space left, and off the free places, whoever lives in it (unsigned, as the original's)
	stats.totalSpaceLeft -= static_cast<int32_t>(abode.maxVillagers + abode.maxChildren);
	stats.freeAdultPlaces -= static_cast<int32_t>(abode.maxVillagers);
	stats.freeChildPlaces -= abode.maxChildren;
	if (abode.wonder)
	{
		--stats.wonders;
	}
	// With places: one abode with places less, and its places
	if (abode.maxVillagers + abode.maxChildren != 0)
	{
		--stats.abodesWithPlaces;
		stats.adultPlaces -= abode.maxVillagers;
		stats.childPlaces -= abode.maxChildren;
	}
	if (abode.civic)
	{
		--stats.civicBuildings;
	}
	// One less of its abode number (a byte)
	if (const auto n = static_cast<size_t>(static_cast<int32_t>(abode.number)); n < stats.abodesByNumber.size())
	{
		auto& count = stats.abodesByNumber.at(n);
		count = static_cast<uint8_t>(count - 1);
	}
	return stats;
}

TownStats WithPlan(TownStats stats, CountedPlan plan)
{
	++stats.plans;
	if (plan.civic)
	{
		++stats.civicPlans;
	}
	if (plan.wonder)
	{
		++stats.plannedWonders;
	}
	return stats;
}

TownStats WithoutPlan(TownStats stats, CountedPlan plan)
{
	--stats.plans;
	if (plan.civic)
	{
		--stats.civicPlans;
	}
	if (plan.wonder)
	{
		--stats.plannedWonders;
	}
	return stats;
}

TownStats WithSite(TownStats stats, CountedPlan site)
{
	++stats.sites;
	if (site.civic)
	{
		++stats.civicSites;
	}
	if (site.wonder)
	{
		++stats.wonderSites;
	}
	return stats;
}

TownStats WithoutSite(TownStats stats, CountedPlan site)
{
	--stats.sites;
	if (site.civic)
	{
		--stats.civicSites;
	}
	if (site.wonder)
	{
		--stats.wonderSites;
	}
	return stats;
}

TownStats WithVillagerMovedIn(TownStats stats, bool child)
{
	if (child)
	{
		--stats.freeChildPlaces;
	}
	else
	{
		--stats.freeAdultPlaces;
	}
	--stats.totalSpaceLeft;
	return stats;
}

TownStats WithVillagerMovedOut(TownStats stats, bool child)
{
	if (child)
	{
		++stats.freeChildPlaces;
	}
	else
	{
		++stats.freeAdultPlaces;
	}
	++stats.totalSpaceLeft;
	return stats;
}

TownStats WithHousedChildGrownUp(TownStats stats)
{
	--stats.freeAdultPlaces;
	++stats.freeChildPlaces;
	return stats;
}

CountedAbode CountedOf(entt::entity abode, Tribe townTribe)
{
	const auto* component = Entities().TryGet<const Abode>(abode);
	const auto* info = AbodeInfoOf(abode, townTribe);
	if (info == nullptr)
	{
		// (openblack) an abode without an info record counts with no places and no type, by its own abode number
		return {.number = component != nullptr ? component->type : AbodeNumber {}};
	}
	return {.maxVillagers = info->maxVillagersInAbode,
	        .maxChildren = info->maxChildrenInAbode,
	        .civic = IsCivic(info->abodeType),
	        .wonder = info->abodeType == AbodeType::Wonder,
	        .number = info->abodeNumber};
}

namespace
{
/// The town's tribe, as the abode info lookups take it
Tribe TribeOf(entt::entity town)
{
	const auto* tribe = Entities().TryGet<const Tribe>(town);
	return tribe != nullptr ? *tribe : Tribe::CELTIC; // (openblack, guard) as GatherInputs
}
} // namespace

void AddAbodeToTownStats(entt::entity town, entt::entity abode)
{
	if (auto* t = Entities().TryGet<Town>(town); t != nullptr)
	{
		t->stats = WithAbode(t->stats, CountedOf(abode, TribeOf(town)));
	}
}

void RemoveAbodeFromTownStats(entt::entity town, entt::entity abode)
{
	if (auto* t = Entities().TryGet<Town>(town); t != nullptr)
	{
		t->stats = WithoutAbode(t->stats, CountedOf(abode, TribeOf(town)));
	}
}

void VillagerMoveIntoAbode(entt::entity town, entt::entity villager)
{
	if (auto* t = Entities().TryGet<Town>(town); t != nullptr)
	{
		t->stats = WithVillagerMovedIn(t->stats, villager::IsChild(villager));
	}
}

void VillagerMoveOutOfAbode(entt::entity town, entt::entity villager)
{
	if (auto* t = Entities().TryGet<Town>(town); t != nullptr)
	{
		t->stats = WithVillagerMovedOut(t->stats, villager::IsChild(villager));
	}
}

float AddFoodForDinnerChange(float total, uint32_t oldFood, uint32_t newFood)
{
	// the difference of the two foods as floats, then added to the total
	const float change = static_cast<float>(newFood) - static_cast<float>(oldFood);
	return change + total;
}

float WoodAtSites(entt::entity town)
{
	// The wood at the sites (GetWoodForStats) whose town is this town; the original also follows the sites' resources
	// as they change (the same piles). (approximate) summed in list order, the original in the order of the changes
	float wood = 0.0f;
	for (const auto site : building_sites::SitesOf(town))
	{
		if (building_sites::GetTown(site) == town)
		{
			wood = wood + static_cast<float>(building_sites::GetWoodForStats(site));
		}
	}
	return wood;
}
} // namespace openblack::ecs::town_stats
