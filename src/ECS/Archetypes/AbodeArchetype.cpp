/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "AbodeArchetype.h"

#include <algorithm>
#include <array>
#include <stdexcept>

#include <glm/gtx/euler_angles.hpp>
#include <spdlog/spdlog.h>

#include "3D/L3DMesh.h"
#include "3D/LandIslandInterface.h"
#include "3D/LandMorph.h"
#include "3D/ObjectMatrix.h"
#include "ECS/Abodes.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/Fixed.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/MorphWithTerrain.h"
#include "ECS/Components/Pot.h"
#include "ECS/Components/StoragePit.h"
#include "ECS/Components/Town.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/VillageTotem.h"
#include "ECS/Components/Workshop.h"
#include "ECS/CreationDraws.h"
#include "ECS/MapCells.h"
#include "ECS/MapPlace.h"
#include "ECS/ObjectCreationIndex.h"
#include "ECS/ObjectMetrics.h"
#include "ECS/ObjectPlacement.h"
#include "ECS/ObjectResources.h"
#include "ECS/PlacedTurn.h"
#include "ECS/Registry.h"
#include "ECS/RegistryContext.h"
#include "ECS/StoragePitStore.h"
#include "ECS/Systems/AbodeSounds.h"
#include "ECS/Systems/ChimneySmokeSystemInterface.h"
#include "ECS/Systems/TownDesireSystemInterface.h"
#include "ECS/Systems/TownSystemInterface.h"
#include "ECS/Town/Football.h"
#include "ECS/Town/Graveyard.h"
#include "ECS/Town/TownPlacement.h"
#include "ECS/Town/TownQueries.h"
#include "ECS/Town/TownStats.h"
#include "ECS/Town/TownStores.h"
#include "ECS/Town/Wonders.h"
#include "ECS/Town/Workshops.h"
#include "ECS/WaterQueries.h"
#include "FieldArchetype.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "Particles/TownBelief.h"
#include "PotArchetype.h"
#include "Resources/ResourcesInterface.h"
#include "Utils.h"
#include "VillageTotemArchetype.h"
#include "Worship/LeashPosts.h"
#include "Worship/TownCentreSpellIcon.h"

using namespace openblack;
using namespace openblack::ecs::archetypes;
using namespace openblack::ecs::components;
using namespace openblack::ecs::systems;

void AddStoragePitComponents(entt::entity entity, const Mesh& pitMesh, const GAbodeInfo& info, const glm::vec3& position,
                             float yAngleRadians, float scale, const AbodeArchetype::StoragePitPiles* piles)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (piles != nullptr)
	{
		// piles that are there already, with their own amounts
		auto& pit = registry.Assign<StoragePit>(entity);
		pit.woodPiles = piles->wood;
		pit.foodPile = piles->food;
		return;
	}
	const auto& potInfoConstants = Locator::infoConstants::value().pot;

	const auto l3dMesh = Locator::resources::value().GetMeshes().Handle(pitMesh.id);
	const auto& extraMetrics = l3dMesh->GetExtraMetrics();

	auto& pit = registry.Assign<StoragePit>(entity);

	// each pile stands at its point of the store's mesh through the store's whole matrix (its place, its turn and its
	// size), every product and sum a float one in the original's order, lifted by the land's rise to it and kept in map
	// units over the land; the store's own place when its mesh has no such point
	const auto matrix = affine::PlacementMatrix(position, yAngleRadians, scale);
	const auto pointOnStore = [&matrix, &extraMetrics](size_t point) {
		return worship::leash_posts::PileSpotOnTheLand(matrix, extraMetrics, point);
	};
	// the food pile first, at the mesh's sixth point, then the wood piles in turn at the first five: the food pile takes
	// the first creation index after the store's
	// each pile keeps the map units it is put at, its height its sink's
	const auto keepUnits = [&registry, &matrix, &extraMetrics](entt::entity pile, size_t point) {
		ecs::map_place::Keep(registry, pile, worship::leash_posts::PileUnits(matrix, extraMetrics, point), false);
	};
	pit.foodPile = PotArchetype::Create(pointOnStore(5), yAngleRadians, info.potForResourceFood, 0, true);
	keepUnits(pit.foodPile, 5);
	size_t i = 0;
	for (auto type = info.potForResourceWood; type != PotInfo::_COUNT;
	     type = potInfoConstants.at(static_cast<size_t>(type)).nextPotForResource)
	{
		pit.woodPiles.at(i) = PotArchetype::Create(pointOnStore(i), yAngleRadians, type, 0, true);
		keepUnits(pit.woodPiles.at(i), i);
		++i;
	}
	assert(i == pit.woodPiles.size());
	// part of the store, each answers with the store's player as it is made: its town's owner, the neutral player without
	// one
	const auto made = registry.Get<const StoragePit>(entity);
	for (const auto pile :
	     {made.foodPile, made.woodPiles[0], made.woodPiles[1], made.woodPiles[2], made.woodPiles[3], made.woodPiles[4]})
	{
		if (auto* pot = pile != entt::null ? registry.TryGet<Pot>(pile) : nullptr; pot != nullptr)
		{
			pot->playerWhenMade = ecs::object_resources::PlayerOfPile(pile);
		}
	}
}

void AbodeArchetype::MakeTownCentreFunctional(entt::entity townCentre, const GAbodeInfo& info, float yAngleRadians, float scale)
{
	auto& registry = Locator::entitiesRegistry::value();
	// only when the centre has no totem yet (a repaired centre is made functional again)
	bool hasTotem = false;
	registry.Each<const VillageTotem>(
	    [&](const VillageTotem& totem) { hasTotem = hasTotem || totem.townCentre == townCentre; });
	if (!hasTotem)
	{
		VillageTotemArchetype::Create(townCentre, info, yAngleRadians, scale);
	}
	// the town's centre = this when still null (as CREATE_TOWN_CENTRE)
	const auto townId = registry.Get<Abode>(townCentre).townId;
	if (const auto town = ecs::town_queries::TownByKey(townId); town != entt::null)
	{
		if (auto& component = registry.Get<Town>(town); component.centre == entt::null)
		{
			component.centre = townCentre;
		}
	}
	// then one spell icon per spell seed the town already has (at most 6). Their creation indexes are taken once, when
	// the centre is first made functional (its totem made now): a repaired centre or CHL 22 >= 1 again makes no new icon
	// (AddSpell), so the indexes do not move
	if (!hasTotem)
	{
		ecs::object_index::OnTownCentre(townId);
	}
	// the spell part (Worship/TownCentreSpellIcon.cpp): those icons and the town's worship site. Each icon takes, as
	// it is made, the next of the numbers counted for the town's icons above
	worship::town_centre::MakeFunctional(townCentre);
	// last, with a town: the centre's belief symbols' effect (Particles/TownBelief.h)
	if (ecs::town_queries::TownByKey(townId) != entt::null)
	{
		openblack::particles::town_belief::MakeEffect(townCentre);
	}
}

float AbodeArchetype::SunkFoundationHeight(float ground, const std::array<float, 4>& cornerGrounds, float radius2D)
{
	// the lowest of the corners' ground below the origin's (0 when none is lower), held to max(0.2 x radius, 0.8)
	float lowest = 0.0f;
	for (const float corner : cornerGrounds)
	{
		lowest = std::min(lowest, corner - ground);
	}
	return ground + std::max(lowest, -std::max(0.2f * radius2D, 0.8f));
}

bool AbodeArchetype::MorphsWithTerrain(AbodeType type, Tribe tribe)
{
	bool morphsWithTerrain = false;
	morphsWithTerrain |= type == AbodeType::Graveyard;
	morphsWithTerrain |= type == AbodeType::StoragePit;
	if (type == AbodeType::Wonder)
	{
		// only the African, Aztec, Egyptian and Greek wonders stand on the land; every other tribe's, a wonder of no tribe
		// included, drapes over it
		morphsWithTerrain |=
		    tribe != Tribe::AFRICAN && tribe != Tribe::AZTEC && tribe != Tribe::EGYPTIAN && tribe != Tribe::GREEK;
	}
	morphsWithTerrain |= type == AbodeType::Workshop;
	morphsWithTerrain |= type == AbodeType::Citadel;
	morphsWithTerrain |= type == AbodeType::Creche;
	morphsWithTerrain |= type == AbodeType::FootballPitch;
	morphsWithTerrain |= type == AbodeType::TownCentre;
	morphsWithTerrain |= type == AbodeType::Field;
	return morphsWithTerrain;
}

entt::entity AbodeArchetype::Create(uint32_t townId, const glm::vec3& position, AbodeInfo type, float yAngleRadians,
                                    float scale, uint32_t foodAmount, uint32_t woodAmount, bool underConstruction,
                                    bool nearestTownWhenNone, const StoragePitPiles* piles, bool ownParts)
{
	auto& registry = Locator::entitiesRegistry::value();

	// If there is no town, assign to closest (unless it is to stay of no town)
	if (!nearestTownWhenNone && ecs::town_queries::TownByKey(townId) == entt::null)
	{
		townId = Abode::k_NoTown;
	}
	else if (ecs::town_queries::TownByKey(townId) == entt::null)
	{
		SPDLOG_LOGGER_WARN(spdlog::get("scripting"), "Function {} has invalid Town ({}).", __func__, townId);
		// the land script's CREATE_ABODE / CREATE_TOWN_CENTRE without their town: the global town list, the first
		// always taken, then GetDistanceInMetres < best. MapCoords x, z only (FromMetres: the altitude is not read)
		const auto town = ecs::map_cells::FindNearestTownInList(map_coords::FromMetres(glm::vec2(position.x, position.z)));
		if (town != entt::null)
		{
			townId = registry.Get<Town>(town).id;
		}
		else
		{
			SPDLOG_LOGGER_ERROR(spdlog::get("scripting"), "Function {} could not find the closest town.", __func__);
			return entt::null;
		}
	}

	// a field's row is made by the field's maker, as a wheat field with a fence of the town's tribe, whatever crop the
	// row was of: it keeps the angle and whether it is being built, and takes neither the scale, the food and wood
	// amounts nor the surrounding objects of the other abodes. A loaded one (not its own parts) stays a plain abode of
	// the row, as its load makes its field from its record
	if (ownParts && Locator::infoConstants::value().abode.at(static_cast<size_t>(type)).abodeType == AbodeType::Field)
	{
		return FieldArchetype::Create(static_cast<int>(townId), position, FieldTypeInfo::WheatWithFence, yAngleRadians,
		                              underConstruction);
	}
	return CreatePlain(townId, position, type, yAngleRadians, scale, foodAmount, woodAmount, underConstruction, piles,
	                   ownParts);
}

entt::entity AbodeArchetype::CreatePlain(uint32_t townId, const glm::vec3& position, AbodeInfo type, float yAngleRadians,
                                         float scale, uint32_t foodAmount, uint32_t woodAmount, bool underConstruction,
                                         const StoragePitPiles* piles, bool ownParts)
{
	auto& registry = Locator::entitiesRegistry::value();
	abodes::ConnectDrawMeshListener();

	const auto entity = registry.Create();
	ecs::object_index::Assign(entity);

	const auto& info = Locator::infoConstants::value().abode.at(static_cast<size_t>(type));
	const bool morphsWithTerrain = MorphsWithTerrain(info.abodeType, info.tribeType);

	const auto& transform = registry.Assign<Transform>(entity, position, affine::AngleY(yAngleRadians), glm::vec3(scale));
	auto& abode = registry.Assign<Abode>(entity, info.abodeNumber, townId, foodAmount, woodAmount);
	abode.info = type;
	abode.yAngle = yAngleRadians;
	// the nearest drinking water within 200 m of where it is made, kept for its shepherds' flocks
	auto& water = registry.Assign<ecs::water_queries::DrinkingWater>(entity);
	// (only with an island loaded: the placeholder UnloadedIsland throws)
	if (Locator::terrainSystem::has_value() && !Locator::terrainSystem::value().GetMaterialInfo().empty())
	{
		ecs::water_queries::FindNearestDrinkingWater(Locator::terrainSystem::value(), water,
		                                             glm::vec3(position.x, 0.0f, position.z),
		                                             ecs::water_queries::k_AbodeDrinkingWaterRadius);
	}
	// the thing keeps the angle it was placed at
	placed_turn::KeepAngles(registry, entity, glm::vec3(0.0f, yAngleRadians, 0.0f));
	// the abode joins its town (at the head of its structures, then the town's area)
	town_placement::SetTownArea(ecs::town_queries::TownByKey(townId), entity);
	if (underConstruction)
	{
		// a plan: built 0% and not yet complete (the percent argument is not used); the life stays the new object's
		// 1.0. TownStats counts it from its MakeFunctional
		abode.buildFlags = Abode::k_UnderConstruction;
		abode.percentBuilt = 0.0f;
		abode.addedToTownStats = false;
	}
	auto resourceId = resources::HashIdentifier(info.meshId);
	const auto& mesh = registry.Assign<Mesh>(entity, resourceId, static_cast<int8_t>(0), static_cast<int8_t>(0));
	if (morphsWithTerrain)
	{
		registry.Assign<MorphWithTerrain>(entity);
	}
	// (only with an island loaded: the placeholder UnloadedIsland throws, and has no materials)
	else if (Locator::terrainSystem::has_value() && !Locator::terrainSystem::value().GetMaterialInfo().empty() &&
	         Locator::resources::value().GetMeshes().Contains(resourceId))
	{
		// an abode that doesn't follow the land sinks to the lowest ground under the corners of its mesh box (never
		// above the origin's), but by at most max(0.2 x its 2D radius, 0.8) (Get2DRadius: scale x the larger half-extent
		// in x or z). It replaces the script's altitude.
		const auto& island = Locator::terrainSystem::value();
		const auto box = Locator::resources::value().GetMeshes().Handle(resourceId)->GetBoundingBox();
		const glm::vec2 origin(position.x, position.z);
		const float ground = island.GetHeightAt(origin);
		const std::array corners {glm::vec3(box.minima.x, 0.0f, box.minima.z), glm::vec3(box.maxima.x, 0.0f, box.minima.z),
		                          glm::vec3(box.minima.x, 0.0f, box.maxima.z), glm::vec3(box.maxima.x, 0.0f, box.maxima.z)};
		std::array<float, 4> cornerGrounds {};
		for (size_t i = 0; i < corners.size(); ++i)
		{
			const glm::vec3 world = position + transform.rotation * (corners.at(i) * transform.scale);
			cornerGrounds.at(i) = island.GetHeightAt(glm::vec2(world.x, world.z));
		}
		const float radius = ecs::object::Get2DRadius(entity);
		registry.Get<Transform>(entity).position.y = SunkFoundationHeight(ground, cornerGrounds, radius);
	}

	// its model's own placement, made upright at its final place (after the sink) as the game makes it at the creation
	// (ECS/ObjectPlacement.h)
	ecs::object_placement::PlaceYaw(registry, entity, registry.Get<Transform>(entity).position, yAngleRadians, scale);

	// the smoke of a mesh with a chimney, at its final place: a creation draw, which a load takes at its end
	// (ecs::creation_draws)
	if (const auto& meshes = Locator::resources::value().GetMeshes(); meshes.Contains(resourceId))
	{
		ecs::creation_draws::Run(registry.Context().creationDraws, entity,
		                         [entity, mesh = meshes.Handle(resourceId), transform = registry.Get<Transform>(entity),
		                          workshop = info.abodeType == AbodeType::Workshop]() {
			                         Locator::chimneySmokeSystem::value().Attach(entity, *mesh, transform, workshop);
		                         });
	}
	// a windmill hums from the moment it is made, right after its smoke (a building just made is never unavailable)
	if (AbodeSounds::HasWindmillHum(info.abodeType, false))
	{
		if (!Locator::soundTagSystem::has_value())
		{
			throw std::logic_error("AbodeArchetype: no sound tag system for the windmill's hum");
		}
		AbodeSounds::StartWindmillHum(Locator::soundTagSystem::value(), entity);
	}

	// Create Fixed component with a 2d bounding circle
	const auto [point, radius] = GetFixedObstacleBoundingCircle(info.meshId, transform);
	registry.Assign<Fixed>(entity, point, radius);

	switch (info.abodeType)
	{
	case AbodeType::StoragePit:
		// its piles, empty; the script's food and wood go in once the store is made (below)
		AddStoragePitComponents(entity, mesh, info, position, yAngleRadians, scale, piles);
		break;
	case AbodeType::Creche:
		// a whole one (the script's) is made functional: the town's creche = this when it is still null (the first one
		// wins); a plan's at Built
		if (const auto town = ecs::town_queries::TownByKey(townId); !underConstruction && town != entt::null)
		{
			auto& component = registry.Get<Town>(town);
			if (component.creche == entt::null)
			{
				component.creche = entity;
			}
		}
		break;
	case AbodeType::TownCentre:
		// a whole one is made functional, unless a load makes its parts; a plan's at Built (abodes::MakeFunctional)
		if (!underConstruction && ownParts)
		{
			MakeTownCentreFunctional(entity, info, yAngleRadians, scale);
		}
		break;
	case AbodeType::Graveyard:
		// the Graveyard component (its dead); a whole one's MakeFunctional (one dead); a plan's at Built
		registry.Assign<Graveyard>(entity);
		if (!underConstruction)
		{
			ecs::graveyard::MakeFunctional(entity);
		}
		break;
	case AbodeType::Workshop:
		// the Workshop part, its ShowNeedsVisuals' creation index ((not ported) the object) then its wood pile, in that
		// order. A whole one's MakeFunctional (the town's list); a plan's at Built. A loaded one only takes its part:
		// its load gives it its sign, its pile and its place in its town's list from their records
		if (!ownParts)
		{
			registry.AssignOrReplace<Workshop>(entity);
			break;
		}
		ecs::workshops::Create(entity);
		if (!underConstruction)
		{
			ecs::workshops::MakeFunctional(entity);
		}
		break;
	case AbodeType::Totem:
		// a whole one (not a load's) is the town's totem when the town has none yet, and the town moves to it; a plan's
		// at Built (abodes::MakeFunctional)
		if (const auto town = ecs::town_queries::TownByKey(townId); !underConstruction && ownParts && town != entt::null)
		{
			ecs::abodes::SetTownTotem(town, entity);
		}
		break;
	case AbodeType::Wonder:
		// SetPower(scale) and, built, the wonder added to its player
		ecs::wonders::Create(entity, scale);
		break;
	case AbodeType::FootballPitch:
		// its game, at its start; a whole one's MakeFunctional (its town's pitch and its ball), but a load's, which takes
		// up its saved match and ball; a plan's at Built
		ecs::football::Create(entity);
		if (!underConstruction && ownParts)
		{
			ecs::football::MakeFunctional(entity);
		}
		break;
	default:
		break;
	}
	// InsertMapObject: the head of every cell of its collide descriptor. (inferred) After the store's piles, the totem
	// and the spell icons made above: their order against it is not read
	ecs::map_cells::InsertMapObject(entity);
	// then, not built, its footprint goes into the land's textures from now on: the insert above marked the blocks under
	// it with its box, as every fixed object's shadow is on until this point
	if (underConstruction)
	{
		registry.Get<Abode>(entity).footprintOnTexture = true;
	}
	// the workshop's insert above runs before its wood pile's: the pile goes into the cells after the workshop (its
	// creation index stays before the highlight's)
	if (info.abodeType == AbodeType::Workshop)
	{
		ecs::workshops::OnInsertedInMap(entity);
	}
	// a storage pit, a plan's or a whole one, takes its town's desire flags to their places on it as it is made
	if (info.abodeType == AbodeType::StoragePit && Locator::townDesireSystem::has_value())
	{
		if (const auto town = ecs::town_queries::TownByKey(townId); town != entt::null)
		{
			Locator::townDesireSystem::value().OnStoragePitMade(town, entity);
		}
	}
	// the store made, in the map and with its town's flags on it: the script's food and then its wood are spread over
	// its new piles as StoragePitStore::AddResource does, with no one giving them (piles already there keep their own
	// amounts), and then a whole one (the script's) is made functional: the town's storage pit = this (the last one
	// wins; the temporary pots). A plan's at Built
	if (info.abodeType == AbodeType::StoragePit)
	{
		if (piles == nullptr)
		{
			ecs::StoragePitStore::AddResource(entity, ResourceType::Food, foodAmount);
			ecs::StoragePitStore::AddResource(entity, ResourceType::Wood, woodAmount);
		}
		if (const auto town = ecs::town_queries::TownByKey(townId); !underConstruction && town != entt::null)
		{
			ecs::town_stores::SetStoragePit(town, entity);
		}
	}
	// a whole one of a town (not a load's, which keeps its town's saved totals) is counted in its town's statistics, as
	// the game's making of a built abode makes it functional
	if (const auto town = ecs::town_queries::TownByKey(townId); !underConstruction && ownParts && town != entt::null)
	{
		ecs::town_stats::AddAbodeToTownStats(town, entity);
	}
	// last: the did-you-know sign (its creation index after everything above) and the street lantern, as the game's
	// making of a new abode does; a saved game's load makes neither, as its sign and its lantern are objects of the save
	// made again with the rest
	if (ownParts)
	{
		ecs::abodes::CreateAbodeSurroundingObjects(entity);
	}
	return entity;
}
