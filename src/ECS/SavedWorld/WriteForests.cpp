/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The forests', the trees' and the big forests' records of a saved game's world file, in the original's order
// (docs/wiki/engine/saved-games.md#openblack, the forests and trees).

#include <cstdint>

#include <algorithm>
#include <bit>
#include <optional>
#include <ranges>
#include <variant>
#include <vector>

#include <ForestRecords.h>
#include <SavedRecords.h>

#include "3D/MapCoords.h"
#include "Common/GameDistance.h"
#include "ECS/Components/Forest.h"
#include "ECS/Components/ForestMember.h"
#include "ECS/Components/LoadedRecord.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/MapPlace.h"
#include "ECS/Registry.h"
#include "ECS/SavedWorld/GameWriters.h"
#include "ECS/SavedWorld/WriteObjectParts.h"
#include "ECS/SavedWorldLoad.h"
#include "ECS/Systems/ForestSystemInterface.h"
#include "Locator.h"

using namespace openblack;
using namespace openblack::ecs::saved_world_write;
using gamesave::BigForestRecord;
using gamesave::ForestRecord;
using gamesave::TreeRecord;

namespace
{
template <typename Record>
[[nodiscard]] std::optional<Record> KeptAs(const WriteContext& context, entt::entity entity)
{
	if (auto kept = context.KeptRecordOf(entity, Record::k_Type); kept.has_value())
	{
		return std::get<Record>(std::move(*kept));
	}
	return std::nullopt;
}

[[nodiscard]] gamesave::ObjectNumber ForestReference(WriteContext& context, uint32_t forestKey)
{
	return forestKey != 0 ? context.Reference(SourceKey {.type = ForestRecord::k_Type, .id = forestKey}) : 0;
}

/// A tree: its fixed object's parts, its turns to its next growth step, the size it grows to, its forest and its flags
/// word (the low half the game writes: kept as loaded; for a tree made since its wind slot in bits 2 to 5, the bend slot
/// of bits 6 to 9 being 0 for a tree drawn since it was last marked)
std::optional<gamesave::SavedRecord> WriteTree(WriteContext& context, entt::entity entity)
{
	const auto& tree = context.GetRegistry().Get<const ecs::components::Tree>(entity);
	const auto kept = KeptAs<TreeRecord>(context, entity);
	TreeRecord record = kept.value_or(TreeRecord {});
	record.base = FixedFieldsOf(context, entity, kept.has_value() ? &kept->base : nullptr,
	                            ecs::saved_world_load::TreeInfoRowOf(tree.type));
	record.firstValue = static_cast<int16_t>(tree.growCounter);
	record.secondValue = tree.maxSize;
	record.forest.number = ForestReference(context, tree.forestId);
	if (!kept.has_value())
	{
		record.thirdValue = static_cast<uint16_t>(tree.windSlot << 2);
	}
	return record;
}

/// A big forest: its object of several cells' parts, its forest and the wood it holds
std::optional<gamesave::SavedRecord> WriteBigForest(WriteContext& context, entt::entity entity)
{
	const auto& bigForest = context.GetRegistry().Get<const ecs::components::BigForest>(entity);
	const auto kept = KeptAs<BigForestRecord>(context, entity);
	BigForestRecord record = kept.value_or(BigForestRecord {});
	record.base = MultiMapFixedFieldsOf(context, entity, kept.has_value() ? &kept->base : nullptr,
	                                    ecs::saved_world_load::BigForestInfoRowOf(static_cast<BigForestInfo>(bigForest.type)));
	record.forest.number = ForestReference(context, bigForest.forestId);
	record.word = std::bit_cast<uint32_t>(bigForest.wood);
	// one waiting on the dead list is written with its thing's unavailable mark, as every game thing's flags are
	if (context.GetRegistry().AllOf<ecs::components::Unavailable>(entity))
	{
		constexpr uint8_t k_Unavailable = 0x01;
		record.thing.flags = static_cast<uint8_t>(record.thing.flags | k_Unavailable);
	}
	return record;
}

/// The forests' keys in the game's list order: the newest first; none in a world with no forests' service
std::vector<uint64_t> ForestKeys(const ecs::Registry& /*registry*/)
{
	std::vector<std::pair<uint32_t, uint32_t>> made; // creation order, key
	if (!Locator::forestSystem::has_value())
	{
		return {};
	}
	for (const auto& [key, forest] : Locator::forestSystem::value().All())
	{
		made.emplace_back(forest.created, key);
	}
	std::ranges::sort(made, std::ranges::greater {});
	std::vector<uint64_t> keys;
	keys.reserve(made.size());
	for (const auto& [created, key] : made)
	{
		keys.push_back(key);
	}
	return keys;
}

/// A tree's place in map coordinates, as its record writes it
gamesave::MapCoords TreeCoords(const WriteContext& context, entt::entity entity)
{
	const auto kept = KeptAs<TreeRecord>(context, entity);
	return PositionPartOf(context, entity, kept.has_value() ? &kept->base.position : nullptr).position;
}

/// The record of a forest made in play, as the game makes one: its container at its centre in map units with no
/// height and no place flags, of no row and of its player (a forest miracle's caster, none for the land's), and no
/// footpath link, as every forest of the original's new Land 1 save has them
ForestRecord NewForest(WriteContext& context, const ecs::Registry& registry, const ecs::ForestData& forest)
{
	constexpr uint32_t k_NoRow = 0xFFFFFFFF;
	ForestRecord record;
	// a forest the land script put at an exact map position, that position while it stays there
	const auto kept = ecs::map_place::KeptOf(registry, forest.entity);
	record.container.position.position = {.x = kept.has_value() ? kept->x : map_coords::ToFixed(forest.centre.x),
	                                      .z = kept.has_value() ? kept->z : map_coords::ToFixed(forest.centre.z),
	                                      .altitude = 0.0f};
	record.container.info = k_NoRow;
	const auto* own = registry.Valid(forest.entity) ? registry.TryGet<const ecs::components::Forest>(forest.entity) : nullptr;
	if (own != nullptr && own->player.has_value())
	{
		record.container.owner.number = PlayerReference(context, *own->player);
	}
	return record;
}

/// A forest: its container's parts (its place, its row and its owner, as loaded), whether it is a town's scenic forest,
/// its footpath link (as loaded), its id, its trees in two lists, the grown ones and the growing ones, each nearest
/// its centre first, a tree after those as near as it, its big forest, and the whole game's turn of the last tree a
/// forest planted and the id the next forest takes. Each tree is in the list it is on and in the order it joined it
/// (ECS/Trees.h JoinForestList; a load puts the loaded trees back as their record had them)
std::optional<gamesave::SavedRecord> WriteForest(WriteContext& context, uint64_t id)
{
	if (!Locator::forestSystem::has_value())
	{
		context.Fail("forest " + std::to_string(static_cast<uint32_t>(id)) + " has no forests' service to be written from");
		return std::nullopt;
	}
	auto& forests = Locator::forestSystem::value();
	const auto key = static_cast<uint32_t>(id);
	const auto found = forests.All().find(key);
	if (found == forests.All().end())
	{
		context.Fail("forest " + std::to_string(key) + " is gone");
		return std::nullopt;
	}
	const auto& forest = found->second;
	// a loaded forest's record as its load kept it; one made in play as the game makes it
	const ForestRecord base = forest.saved.has_value() ? *forest.saved : NewForest(context, context.GetRegistry(), forest);
	ForestRecord record = base;
	record.isScenic = forest.scenic ? 1 : 0;
	record.id = forest.id;
	record.bigForest.number = context.Reference(forest.bigForest);
	record.firstGameWord = forests.LastTreeCreatedTurn();
	record.secondGameWord = forests.NextId();

	// the trees of the forest, each with the list it is on and when it joined it
	const auto& registry = context.GetRegistry();
	struct Member
	{
		entt::entity entity;
		bool growing;
		uint32_t rank;
		float distance;
	};
	std::vector<Member> members;
	const auto& centre = base.container.position.position;
	const auto centreCoords = map_coords::MapCoords {.x = centre.x, .z = centre.z, .altitude = centre.altitude};
	registry.Each<const ecs::components::Tree, const ecs::components::Transform>(
	    [&](entt::entity entity, const ecs::components::Tree& tree, const ecs::components::Transform& transform) {
		    if (tree.forestId != key)
		    {
			    return;
		    }
		    // a tree that never joined a list (made outside the game's makers) counts as joining first, in the list its
		    // growth says
		    const auto* listed = registry.TryGet<const ecs::components::ForestMember>(entity);
		    Member member {
		        .entity = entity,
		        .growing = listed != nullptr ? listed->growing : tree.growing && transform.scale.x < tree.maxSize,
		        .rank = listed != nullptr ? listed->listed : 0,
		    };
		    const auto at = TreeCoords(context, entity);
		    member.distance = game_math::GetDistanceInMetres(
		        map_coords::MapCoords {.x = at.x, .z = at.z, .altitude = at.altitude}, centreCoords);
		    members.push_back(member);
	    });
	std::ranges::sort(members, {}, &Member::rank);
	std::ranges::stable_sort(members, {}, &Member::distance);
	record.trees.numbers.clear();
	record.otherTrees.numbers.clear();
	for (const auto& member : members)
	{
		(member.growing ? record.otherTrees : record.trees).numbers.push_back(context.Reference(member.entity));
	}
	return record;
}
} // namespace

void openblack::ecs::saved_world_write::RegisterForestWriters(ClassWriters& writers)
{
	writers.Register(
	    TreeRecord::k_Type,
	    [](const Registry& registry, entt::entity entity) { return registry.AllOf<components::Tree>(entity); },
	    MarkedWhenUnavailable(WriteTree));
	writers.Register(
	    BigForestRecord::k_Type,
	    [](const Registry& registry, entt::entity entity) { return registry.AllOf<components::BigForest>(entity); },
	    WriteBigForest);
	// a forest's own entity is the forest: a reference to it is to the forest's record
	writers.RegisterSource(
	    ForestRecord::k_Type, ForestKeys, WriteForest,
	    [](const Registry& registry, entt::entity entity) -> std::optional<uint64_t> {
		    const auto* forest = registry.Valid(entity) ? registry.TryGet<const components::Forest>(entity) : nullptr;
		    if (forest == nullptr || registry.AllOf<components::BigForest>(entity) || !Locator::forestSystem::has_value())
		    {
			    return std::nullopt;
		    }
		    const auto& all = Locator::forestSystem::value().All();
		    const auto found = all.find(forest->key);
		    if (found == all.end() || found->second.entity != entity)
		    {
			    return std::nullopt;
		    }
		    return forest->key;
	    });
	writers.RegisterList(GlobalList::Forests, [](WriteContext& context) {
		std::vector<gamesave::ObjectNumber> numbers;
		for (const auto id : context.Keys(ForestRecord::k_Type))
		{
			numbers.push_back(context.Reference(SourceKey {.type = ForestRecord::k_Type, .id = id}));
		}
		return numbers;
	});
}
