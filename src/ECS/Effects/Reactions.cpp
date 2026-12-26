/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "Reactions.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include <algorithm>
#include <array>
#include <iterator>
#include <limits>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <spdlog/spdlog.h>

#include "3D/LandIslandInterface.h"
#include "3D/MapCoords.h"
#include "Common/GameDistance.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/HandSyncedPlace.h"
#include "ECS/Components/MapSimData.h"
#include "ECS/Components/ReactionRecords.h"
#include "ECS/Components/Spell.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/Villager.h"
#include "ECS/Effects/ReactionTurnRules.h"
#include "ECS/Life.h"
#include "ECS/Map.h"
#include "ECS/MapCells.h"
#include "ECS/Registry.h"
#include "ECS/Systems/MagicShieldSystemInterface.h"
#include "ECS/Systems/ReactionSystemInterface.h"
#include "ECS/ToBeDeleted.h"
#include "GameClock.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "Magic/Core/Spell.h"

using namespace openblack;
using namespace openblack::ecs::effects;
using openblack::ecs::components::ReactionRecords;

namespace
{
/// The game's reactions; stops with a message when there are none (before the game or after it has gone)
ecs::systems::ReactionSystemInterface& ReactionList()
{
	if (!Locator::reactionSystem::has_value())
	{
		std::fputs("ecs::effects::reactions: no reactions in the locator (Locator::reactionSystem)\n", stderr);
		std::abort();
	}
	return Locator::reactionSystem::value();
}

/// The shields, which keep reactions off those under them (Locator::magicShieldSystem)
const ecs::systems::MagicShieldSystemInterface& TheMagicShieldSystem()
{
	if (!Locator::magicShieldSystem::has_value())
	{
		std::fputs("ecs::effects::reactions: no shield service in the locator (Locator::magicShieldSystem)\n", stderr);
		std::abort();
	}
	return Locator::magicShieldSystem::value();
}

reactions::Reaction* FindMutable(uint32_t id)
{
	return ReactionList().Find(id);
}

/// The cell's unsigned high words inside the map (the island's cells per side,
/// as ecs::sea_cells; out without a land)
bool InMap(const map_coords::MapCoords& coords)
{
	return Locator::terrainSystem::has_value() &&
	       map_coords::InBounds(coords, Locator::terrainSystem::value().GetCellsPerSide());
}

glm::vec2 PosOf(entt::entity entity)
{
	const auto& position = Locator::entitiesRegistry::value().Get<const ecs::components::Transform>(entity).position;
	return {position.x, position.z};
}

/// The reaction's position = its initiator's, as MapCoords in metres (x, z and the altitude above the land in y).
/// Most initiators are objects with a Transform (a world point); a Spell has no Transform in openblack and keeps its
/// own position (components::Spell), and a spell IS the initiator of the shield reactions (REACTION 13 / 35 / 36,
/// Magic/Spells/SpellShield) and of the spell's own reaction. False: no position at all
bool MapPosOf(entt::entity entity, glm::vec3& out)
{
	auto& registry = Locator::entitiesRegistry::value();
	// the player's hand starts its reactions at the place its last hand sync gave, not where it is drawn
	if (const auto* hand = registry.TryGet<const ecs::components::HandSyncedPlace>(entity); hand != nullptr)
	{
		out = {map_coords::ToMetres(hand->at.x), hand->at.altitude, map_coords::ToMetres(hand->at.z)};
		return true;
	}
	if (const auto* transform = registry.TryGet<const ecs::components::Transform>(entity); transform != nullptr)
	{
		out = magic::ToMap(transform->position);
		return true;
	}
	if (const auto* spell = registry.TryGet<const ecs::components::Spell>(entity); spell != nullptr)
	{
		out = spell->position;
		return true;
	}
	// a script's arena keeps its place on itself, with no Transform (its map units: MapCoordsOf)
	if (const auto* arena = registry.TryGet<const ecs::components::Arena>(entity); arena != nullptr)
	{
		out = {map_coords::ToMetres(arena->at.x), arena->at.altitude, map_coords::ToMetres(arena->at.z)};
		return true;
	}
	return false;
}

/// The map coordinates the spread works in, of an initiator whose MapPosOf gave `metres`: a script's arena's own map
/// units as the script gave them (metres and back can be a unit off them), the hand's synced place, else those of the
/// metres
map_coords::MapCoords MapCoordsOf(entt::entity entity, const glm::vec3& metres)
{
	if (const auto* arena = Locator::entitiesRegistry::value().TryGet<const ecs::components::Arena>(entity); arena != nullptr)
	{
		return {.x = arena->at.x, .z = arena->at.z, .altitude = 0.0f};
	}
	if (const auto* hand = Locator::entitiesRegistry::value().TryGet<const ecs::components::HandSyncedPlace>(entity);
	    hand != nullptr)
	{
		return {.x = hand->at.x, .z = hand->at.z, .altitude = 0.0f};
	}
	return map_coords::FromMetres(glm::vec2(metres.x, metres.z));
}

/// The ids of the reactions that `remove` selects, in list order
template <typename Predicate>
std::vector<uint32_t> Matching(const Predicate& remove)
{
	std::vector<uint32_t> ids;
	for (const auto& reaction : ReactionList().GetReactions())
	{
		if (remove(reaction))
		{
			ids.push_back(reaction.id);
		}
	}
	return ids;
}

/// The Living class of an object of a cell's list (-1: not a Living)
int ClassOf(entt::entity entity)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (registry.AllOf<ecs::components::Villager>(entity))
	{
		return static_cast<int>(reactions::LivingClass::Villager);
	}
	if (registry.AllOf<ecs::components::Animal>(entity))
	{
		return static_cast<int>(reactions::LivingClass::Animal);
	}
	if (registry.AllOf<ecs::components::Creature>(entity))
	{
		return static_cast<int>(reactions::LivingClass::Creature);
	}
	return -1;
}

/// ClassOf and the Transform for a spread over many Livings: the storages looked up once, a missing one again at each
/// question (one a handler makes is found at the next Living), read as the registry reads them
class SpreadLookups
{
public:
	explicit SpreadLookups(const ecs::Registry& registry)
	    : _registry(registry)
	{
	}
	/// The entity's Transform, null without one
	[[nodiscard]] const ecs::components::Transform* TransformOf(entt::entity entity) const
	{
		const auto* found = ecs::Registry::TryGetIn<ecs::components::Transform>(Storage<ecs::components::Transform>(0), entity);
		assert(found == _registry.TryGet<const ecs::components::Transform>(entity));
		return found;
	}
	/// ClassOf
	[[nodiscard]] int ClassOf(entt::entity entity) const
	{
		const auto has = [entity](const entt::sparse_set* storage) { return storage != nullptr && storage->contains(entity); };
		const int living = has(Storage<ecs::components::Villager>(1))   ? static_cast<int>(reactions::LivingClass::Villager)
		                   : has(Storage<ecs::components::Animal>(2))   ? static_cast<int>(reactions::LivingClass::Animal)
		                   : has(Storage<ecs::components::Creature>(3)) ? static_cast<int>(reactions::LivingClass::Creature)
		                                                                : -1;
		assert(living == ::ClassOf(entity));
		return living;
	}

private:
	template <typename Component>
	[[nodiscard]] const entt::sparse_set* Storage(size_t slot) const
	{
		auto& storage = _storages.at(slot);
		if (storage == nullptr)
		{
			storage = _registry.StorageIfAny<Component>();
		}
		return storage;
	}
	const ecs::Registry& _registry;
	mutable std::array<const entt::sparse_set*, 4> _storages {};
};

/// How far the initiator's reactions spread, as a factor of their cell count: a spell's strength, a tree's life (a
/// magic tree is a tree), 1 for anything else
float ReactionPowerOf(entt::entity initiator)
{
	const auto& registry = Locator::entitiesRegistry::value();
	if (registry.AllOf<ecs::components::Spell>(initiator))
	{
		return magic::GetSpellStrength(initiator);
	}
	if (registry.AllOf<ecs::components::Tree>(initiator))
	{
		return ecs::life::LifeOf(initiator);
	}
	return 1.0f;
}
} // namespace

void reactions::SetLivingReactionHandler(LivingClass living, LivingReactionHandler handler)
{
	ReactionList().SetReactionHandler(living, handler);
}

void reactions::SetLivingShutDownHandler(LivingClass living, LivingShutDownHandler handler)
{
	ReactionList().SetShutDownHandler(living, handler);
}

namespace openblack::ecs::effects::reactions
{
namespace
{
void Spread(uint32_t id, entt::entity unfiled);

/// A new reaction, spread at once; `unfiled`, a thing not in its map cell yet, is not reached by that spread
uint32_t Create(entt::entity initiator, openblack::Reaction type, std::optional<PlayerNames> player, bool stamp,
                entt::entity unfiled, entt::entity only = entt::null)
{
	// (type & 0xFF) == -1 never holds for the byte, but the callers check reactionType != -1 first
	if (type == openblack::Reaction::None)
	{
		return 0;
	}
	Reaction reaction {
	    .initiator = initiator,
	    .type = type,
	    .player = player,
	    .turnCreated = stamp ? game_clock::Turn() : 0,
	    .only = only,
	};
	// radius = whetherReactionGrows ? 1 : maxReactionDistance
	if (Locator::infoConstants::has_value())
	{
		const auto& table = Locator::infoConstants::value().reaction;
		if (const auto index = static_cast<size_t>(type); index < table.size())
		{
			reaction.radius = table[index].whetherReactionGrows != 0 ? 1.0f : table[index].maxReactionDistance;
		}
	}
	reaction.id = ReactionList().Add(reaction);
	SPDLOG_LOGGER_DEBUG(spdlog::get("game"), "Reaction {}: type {} by entity {}, radius {:.1f}", reaction.id,
	                    static_cast<int>(type), static_cast<uint32_t>(initiator), reaction.radius);
	// spread from its position over the spiral size of its radius
	Spread(reaction.id, unfiled);
	return reaction.id;
}

void Spread(uint32_t id, entt::entity unfiled)
{
	if (!Locator::entitiesRegistry::has_value() || !Locator::entitiesMap::has_value())
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	const auto* found = Find(id);
	glm::vec3 initiator(0.0f);
	if (found == nullptr || !ecs::IsAvailable(found->initiator) || !MapPosOf(found->initiator, initiator))
	{
		return;
	}
	const Reaction reaction = *found;
	// outside the turn (the map script at load, the debug hooks) the cells are rebuilt first; inside it they are the
	// turn's (the game turn rebuilds them before the Living)
	if (!ReactionList().InTurn())
	{
		Locator::entitiesMap::value().Sync();
	}
	const glm::vec2 at(initiator.x, initiator.z); // MapPosOf: a Spell initiator has no Transform
	// a mod's trait's reaction reaches its one living, wherever it is, and no other
	if (reaction.only != entt::null)
	{
		const int living =
		    registry.Valid(reaction.only) && registry.AllOf<components::Transform>(reaction.only) ? ClassOf(reaction.only) : -1;
		const auto handler = living < 0 ? nullptr : ReactionList().ReactionHandler(static_cast<LivingClass>(living));
		if (handler != nullptr)
		{
			const glm::vec2 p = PosOf(reaction.only);
			handler(reaction.only, reaction, (std::abs(p.y - at.y) + std::abs(p.x - at.x)) * 0.5f);
		}
		return;
	}
	// the radius's cell count scaled by the initiator's power, read at each spread
	const int cells =
	    reaction_turn::SpreadCellCount(ReactionPowerOf(reaction.initiator), map_coords::CellSpiralSize(reaction.radius));
	const auto atCoords = MapCoordsOf(reaction.initiator, initiator);
	auto coords = atCoords;
	map_coords::Spiral spiral; // dir = count = 1
	// the reaction as last found, and the list's changes then
	const Reaction* current = nullptr;
	std::optional<uint64_t> foundAt;
	const SpreadLookups lookups(std::as_const(registry));
	for (int i = 0; i < cells; ++i)
	{
		// the distance in metres from the reaction to the cell: the cell is kept while radius >= d
		if (InMap(coords) && game_math::GetDistanceInMetres(atCoords, coords) <= reaction.radius)
		{
			// the cell's mobile list, from its head (ecs::map_cells): every Living of it,
			// whatever its class, in that order
			const auto livings = ecs::map_cells::MobileInCell(map_coords::Cell(coords));
			for (const auto entity : livings)
			{
				// the handlers may create or remove reactions: this one is looked up again for each Living, once the
				// list has changed since it was last found (ReactionSystemInterface::Changes). The Living that started
				// it is offered it like the others
				if (const auto now = ReactionList().Changes(); !now.has_value() || !foundAt.has_value() || *now != *foundAt)
				{
					current = Find(reaction.id);
					foundAt = now;
				}
				const auto* transform = current != nullptr && registry.Valid(entity) ? lookups.TransformOf(entity) : nullptr;
				if (transform == nullptr || entity == unfiled)
				{
					continue;
				}
				const int living = lookups.ClassOf(entity);
				const auto handler = living < 0 ? nullptr : ReactionList().ReactionHandler(static_cast<LivingClass>(living));
				if (handler == nullptr)
				{
					continue;
				}
				// (after the class's own test, before the distance) a Living under a shield the
				// reaction's source is not definitely inside ignores it, villagers and animals alike
				// (with no shield at all, none keeps it off: the map position is not worked out)
				if (TheMagicShieldSystem().MayKeepReactionsOff() &&
				    TheMagicShieldSystem().KeepsReactionOff(magic::ToMap(transform->position), initiator))
				{
					continue;
				}
				const glm::vec2 p(transform->position.x, transform->position.z);
				const float d = (std::abs(p.y - at.y) + std::abs(p.x - at.x)) * 0.5f;
				const Reaction copy = *current;
				// a Living that ends the cell: the rest of the cell is not offered the reaction
				if (handler(entity, copy, d) == CellWalk::Leave)
				{
					break;
				}
			}
		}
		map_coords::AddCells(coords, spiral.Next()); // one cell along the spiral: the fraction stays
	}
}
} // namespace
} // namespace openblack::ecs::effects::reactions

uint32_t reactions::CreateReaction(entt::entity initiator, openblack::Reaction type, std::optional<PlayerNames> player,
                                   bool stamp)
{
	return Create(initiator, type, player, stamp, entt::null);
}

uint32_t reactions::CreateReactionFor(entt::entity initiator, openblack::Reaction type, entt::entity only)
{
	return Create(initiator, type, std::nullopt, false, entt::null, only);
}

uint32_t reactions::CreateReactionBeforeFiling(entt::entity initiator, openblack::Reaction type,
                                               std::optional<PlayerNames> player, bool stamp)
{
	return Create(initiator, type, player, stamp, initiator);
}

void reactions::SpreadReaction(uint32_t id)
{
	Spread(id, entt::null);
}

void reactions::RemoveAllReactionsInitiatedByObject(entt::entity initiator)
{
	// the shut-down of each one the object started (the shut-down handlers, then erased)
	ReactionList().RemoveFrom(initiator);
}

void reactions::SetAvailable(entt::entity initiator, bool available)
{
	for (auto& reaction : ReactionList().List())
	{
		if (reaction.initiator == initiator)
		{
			reaction.available = available;
		}
	}
}

void reactions::SetUnavailableInHand(entt::entity initiator)
{
	if (!Locator::infoConstants::has_value())
	{
		return;
	}
	const auto& table = Locator::infoConstants::value().reaction;
	for (auto& reaction : ReactionList().List())
	{
		// the reaction info of its type: whetherReactionFinishesIfInitiatorInHand
		const auto type = static_cast<size_t>(reaction.type);
		if (reaction.initiator == initiator && type < table.size() && table[type].whetherReactionFinishesIfInitiatorInHand != 0)
		{
			reaction.available = false;
		}
	}
}

void reactions::RemoveAllReactionsOfTypeInitiatedBy(entt::entity initiator, openblack::Reaction type)
{
	// the shut-down of each one of that type the object started
	ReactionList().RemoveFrom(initiator, type);
}

void reactions::Prune()
{
	if (!Locator::entitiesRegistry::has_value())
	{
		return;
	}
	// Every reaction whose initiator is gone or no longer available is deleted, with no shut-down, as the game's turn of
	// the reactions does before it offers the next one: its followers are not stopped and keep their states (they find
	// it gone as they next look at it). A miracle that started it forgets it
	const auto ids = Matching([](const Reaction& reaction) { return !ecs::IsAvailable(reaction.initiator); });
	ReactionList().Delete(ids);
}

void reactions::Stamp(uint32_t reaction)
{
	if (auto* entry = FindMutable(reaction); entry != nullptr)
	{
		entry->turnCreated = game_clock::Turn();
	}
}

void reactions::MarkStarted(uint32_t reaction, uint32_t turn)
{
	if (auto* entry = FindMutable(reaction); entry != nullptr && entry->turnCreated == 0)
	{
		entry->turnCreated = turn;
	}
}

uint32_t reactions::NextJoinOrder()
{
	return Locator::reactionSystem::has_value() ? Locator::reactionSystem::value().NextJoinOrder() : 0;
}

void reactions::SetRadius(uint32_t reaction, float radius)
{
	if (auto* entry = FindMutable(reaction); entry != nullptr)
	{
		entry->radius = radius;
	}
}

void reactions::SetInitiator(uint32_t reaction, entt::entity initiator)
{
	if (auto* entry = FindMutable(reaction); entry != nullptr)
	{
		entry->initiator = initiator;
	}
}

uint32_t reactions::GetReactionInitiatedBy(entt::entity initiator)
{
	// the original's list starts at the newest: ours is in creation order, so it is searched from the back
	const auto& list = ReactionList().List();
	const auto it = std::find_if(list.rbegin(), list.rend(),
	                             [initiator](const Reaction& reaction) { return reaction.initiator == initiator; });
	return it == list.rend() ? 0 : it->id;
}

uint32_t reactions::GetReactionOfTypeInitiatedBy(entt::entity initiator, openblack::Reaction type)
{
	const auto& list = ReactionList().List();
	const auto it = std::find_if(list.begin(), list.end(), [initiator, type](const Reaction& reaction) {
		return reaction.initiator == initiator && reaction.type == type && reaction.available;
	});
	return it == list.end() ? 0 : it->id;
}

const std::vector<reactions::Reaction>& reactions::All()
{
	return ReactionList().List();
}

const reactions::Reaction* reactions::Find(uint32_t id)
{
	return FindMutable(id);
}

bool reactions::IsAvailable(const Reaction* reaction)
{
	return reaction != nullptr && reaction->available && ecs::IsAvailable(reaction->initiator);
}

bool reactions::Records(entt::entity living, uint8_t type, uint32_t again, uint32_t now)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto& memory = registry.AllOf<ReactionRecords>(living) ? registry.Get<ReactionRecords>(living)
	                                                       : registry.Assign<ReactionRecords>(living);
	for (uint8_t i = 0; i < memory.count;)
	{
		auto& record = memory.records[i];
		if (record.type == type)
		{
			if (now - record.turn > again)
			{
				record.turn = now;
				return true;
			}
			return false;
		}
		if (now - record.turn > 1800)
		{
			std::copy(memory.records.begin() + i + 1, memory.records.begin() + memory.count, memory.records.begin() + i);
			--memory.count;
			continue;
		}
		++i;
	}
	if (memory.count >= memory.records.size())
	{
		std::copy(memory.records.begin() + 1, memory.records.end(), memory.records.begin());
		--memory.count;
	}
	memory.records[memory.count++] = {type, now};
	return true;
}

uint32_t reactions::RecordTurn(entt::entity living, uint8_t type)
{
	const auto* memory = Locator::entitiesRegistry::value().TryGet<const ReactionRecords>(living);
	if (memory == nullptr)
	{
		return 0;
	}
	for (uint8_t i = 0; i < memory->count; ++i)
	{
		if (memory->records[i].type == type)
		{
			return memory->records[i].turn;
		}
	}
	return 0;
}

void reactions::RefreshRecord(entt::entity living, uint8_t type, uint32_t now)
{
	auto* memory = Locator::entitiesRegistry::value().TryGet<ReactionRecords>(living);
	if (memory == nullptr)
	{
		return;
	}
	for (uint8_t i = 0; i < memory->count; ++i)
	{
		if (memory->records[i].type == type)
		{
			memory->records[i].turn = now;
		}
	}
}

uint32_t reactions::Score(uint8_t type, bool reactsToType, uint32_t priority, float distance)
{
	const auto& reaction = Locator::infoConstants::value().reaction.at(type);
	if (!reactsToType || distance > reaction.maxReactionDistance)
	{
		return 0;
	}
	const float max = reaction.maxReactionDistance;
	// std::max(max, 0.0001f): openblack's divide-by-zero guard, not in the original
	const float score = static_cast<float>(priority) *
	                    (1.0f + 0.5f * reaction.howImportantIsDistance * (max - distance) / std::max(max, 0.0001f));
	return static_cast<uint32_t>(std::trunc(std::min(255.0f, score)));
}

void reactions::SetReactionDoneWhen(entt::entity living, uint8_t type, uint32_t now)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto& memory = registry.AllOf<ReactionRecords>(living) ? registry.Get<ReactionRecords>(living)
	                                                       : registry.Assign<ReactionRecords>(living);
	// the type's record -> its turn = now
	for (uint8_t i = 0; i < memory.count; ++i)
	{
		if (memory.records[i].type == type)
		{
			memory.records[i].turn = now;
			return;
		}
	}
	// a new record {type, now}; 3 or more records -> the head (the oldest) dropped
	if (memory.count >= memory.records.size())
	{
		std::copy(memory.records.begin() + 1, memory.records.end(), memory.records.begin());
		--memory.count;
	}
	memory.records[memory.count++] = {type, now};
}

float reactions::DistanceToReactionCell(entt::entity living, const Reaction& reaction)
{
	auto& registry = Locator::entitiesRegistry::value();
	glm::vec3 initiator(0.0f);
	if (!registry.Valid(reaction.initiator) || !MapPosOf(reaction.initiator, initiator) ||
	    !registry.AllOf<ecs::components::Transform>(living))
	{
		return 0.0f;
	}
	// the reaction's position, its cell (the high words), then the distance from the Living's MapCoords to the cell
	const auto at = MapCoordsOf(reaction.initiator, initiator);
	const map_coords::CellStep cell {map_coords::SignedCellOf(at.x), map_coords::SignedCellOf(at.z)};
	return game_math::GetDistanceInMetresToCell(map_coords::FromMetres(PosOf(living)), cell);
}

namespace
{
/// R = 10 + max; ((R - d) / R x distImp x 0.5 + 1) x turns, truncated, every step rounded to a float as in the
/// original
uint32_t StandardTurns(uint8_t type, float distance, uint32_t turns)
{
	const auto& info = Locator::infoConstants::value().reaction.at(type);
	const float r = 10.0f + info.maxReactionDistance;
	float f = (r - distance) / r;
	f = f * info.howImportantIsDistance;
	f = f * 0.5f;
	f = f + 1.0f;
	f = f * static_cast<float>(static_cast<int32_t>(turns));
	return static_cast<uint32_t>(static_cast<int32_t>(std::trunc(f)));
}
} // namespace

uint32_t reactions::StandardTurnsToReact(uint8_t type, float distance)
{
	// the info's numGameTurnsForNormalThingsToReact
	return StandardTurns(type, distance, Locator::infoConstants::value().reaction.at(type).numGameTurnsForNormalThingsToReact);
}

uint32_t reactions::StandardTurnsBeforeReactingAgain(uint8_t type, float distance)
{
	// the info's numGameTurnsForNormalThingsBeforeReactingAgain
	return StandardTurns(type, distance,
	                     Locator::infoConstants::value().reaction.at(type).numGameTurnsForNormalThingsBeforeReactingAgain);
}

bool reactions::SameTypeSwitch(uint8_t type)
{
	// the type table's flag: 10 REACT_TO_FIRE, 28, 35
	return type == 10 || type == 28 || type == 35;
}

bool reactions::BeliefButNotReaction(uint8_t type)
{
	// the type table's flag: 34 REACT_TO_MAGIC_WATER_PUTTING_OUT_FIRE, 39 REACT_TO_MISSIONARY, 40 REACT_TO_FIGHT_WON
	return type == 34 || type == 39 || type == 40;
}

bool reactions::MaySwitch(float currentScore, float newScore, float seconds, uint8_t currentType)
{
	constexpr uint8_t k_ReactToHandPickUp = 16;
	if (!(currentScore < newScore))
	{
		return false;
	}
	const float h = std::max(10.0f, currentScore / newScore * 20.0f - 10.0f);
	return !(seconds < h && (seconds < 1.0f || currentType != k_ReactToHandPickUp));
}

uint32_t reactions::Turn()
{
	return game_clock::Turn();
}

void reactions::BeginTurn()
{
	ReactionList().SetInTurn(true);
}

void reactions::ProcessTurn()
{
	// the reactions whose initiator went first, then the next one offered
	Prune();
	auto& list = ReactionList();
	std::vector<uint32_t> ids;
	ids.reserve(list.GetReactions().size());
	std::ranges::transform(list.GetReactions(), std::back_inserter(ids), &Reaction::id);
	const uint32_t id = reaction_turn::NextCursor(ids, list.Cursor());
	list.SetCursor(id);
	const auto* reaction = Find(id);
	if (reaction == nullptr)
	{
		return;
	}
	const auto type = static_cast<uint8_t>(reaction->type);
	reaction_turn::StepFacts facts {
	    .initiatorAvailable = ecs::IsAvailable(reaction->initiator),
	    .timeLimited = reaction_turn::IsTimeLimited(type),
	    .turnStarted = reaction->turnCreated,
	    .turn = game_clock::Turn(),
	    // without info.dat (openblack's guard) nothing grows and nothing runs out
	    .turnsToReact = std::numeric_limits<uint32_t>::max(),
	    .active = reaction->available,
	    .radius = reaction->radius,
	};
	if (Locator::infoConstants::has_value())
	{
		const auto& table = Locator::infoConstants::value().reaction;
		if (type < table.size())
		{
			facts.grows = table[type].whetherReactionGrows != 0;
			facts.growth = table[type].reactionGrowthPerGameTurn;
			facts.turnsToReact = table[type].numGameTurnsForNormalThingsToReact;
		}
	}
	const auto initiator = reaction->initiator;
	const auto step = reaction_turn::Decide(facts);
	switch (step.action)
	{
	case reaction_turn::StepAction::RemoveAllOfInitiator:
		RemoveAllReactionsInitiatedByObject(initiator);
		return;
	case reaction_turn::StepAction::ShutDown:
		SetRadius(id, step.radius);
		// the shut-down handlers of every class, then it leaves the list
		list.Remove(id);
		return;
	case reaction_turn::StepAction::Spread:
		SetRadius(id, step.radius);
		SpreadReaction(id);
		return;
	case reaction_turn::StepAction::Nothing:
		SetRadius(id, step.radius);
		return;
	}
}

void reactions::EndTurn()
{
	ReactionList().SetInTurn(false);
}

void reactions::Clear()
{
	ReactionList().Reset();
}
