/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "FireEffect.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <memory>
#include <ranges>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

#include <LNDFile.h>
#include <glm/geometric.hpp>
#include <spdlog/spdlog.h>

#include "3D/LandIslandInterface.h"
#include "3D/MapCoords.h"
#include "Common/GameDistance.h"
#include "Common/GameRandom.h"
#include "Creature/CreatureEffectCut.h"
#include "Debug/TraceLog.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/Influence.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Villager.h"
#include "ECS/CreaturePose.h"
#include "ECS/CreatureSkin.h"
#include "ECS/Effects/EffectValues.h"
#include "ECS/Effects/Reactions.h"
#include "ECS/Influence/Influence.h"
#include "ECS/Life.h"
#include "ECS/Map.h"
#include "ECS/MapCells.h"
#include "ECS/Registry.h"
#include "ECS/SeaCells.h"
#include "ECS/Systems/CreatureSkinSystemInterface.h"
#include "ECS/Systems/DebugHooksInterface.h"
#include "ECS/Systems/DynamicsSystemInterface.h"
#include "ECS/Systems/FireSystemInterface.h"
#include "ECS/Systems/Implementations/VillagerFire.h"
#include "ECS/ToBeDeleted.h"
#include "ECS/Weather/Weather.h"
#include "Fire/FireGraphic.h"
#include "Fire/FireModel.h"
#include "FireObjectTraits.h"
#include "FireSound.h"
#include "Locator.h"
#include "Magic/Spells/SpellStormAndTornado.h"
#include "Profiler.h"

using namespace openblack;
using namespace openblack::ecs;
using namespace openblack::ecs::fire;

namespace
{
/// The pure fire formulas. Our fire keeps its own namespace name, so these are reached through an alias
namespace model = ::openblack::fire;

// The flags a turn sets are the same bits in both
static_assert(FireEffect::k_JustIgnited == std::to_underlying(model::Flag::JustIgnited) &&
              FireEffect::k_VeryHot == std::to_underlying(model::Flag::VeryHot) &&
              FireEffect::k_Cooling == std::to_underlying(model::Flag::Cooling) &&
              FireEffect::k_JustExtinguished == std::to_underlying(model::Flag::JustExtinguished));
static_assert(model::k_TurnFlags == 0x0F);

/// The game's fires; stops with a message when there are none (before the game or after it has gone)
systems::FireSystemInterface& Fires()
{
	if (!Locator::fireSystem::has_value())
	{
		std::fputs("ecs::fire: no fires in the locator (Locator::fireSystem)\n", stderr);
		std::abort();
	}
	return Locator::fireSystem::value();
}

bool Trace()
{
	return debug_env::TraceLogs(TraceEnabled(), "game");
}

float LandAt(float x, float z)
{
	return Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetHeightAt(glm::vec2(x, z)) : 0.0f;
}

/// GetDistanceInMetres: x, z only, through the table hypotenuse
float Distance2D(const glm::vec3& a, const glm::vec3& b)
{
	return game_math::GetDistanceInMetres(a, b);
}

/// InBounds: the 10 m cell inside the map
bool InBounds(const glm::vec3& position)
{
	if (!Locator::terrainSystem::has_value())
	{
		std::fputs("ecs::fire: no terrain in the locator (Locator::terrainSystem)\n", stderr);
		std::abort();
	}
	const uint16_t side = Locator::terrainSystem::value().GetCellsPerSide();
	return map_coords::InBounds(position, side); // the position is truncated to fixed point, then the cells compared unsigned
}

/// The cell's hasWater bit; 1 outside the map or without a block (ecs::sea_cells)
bool IsWater(const glm::vec3& position)
{
	return sea_cells::IsWater(position);
}

/// No water in the cell but the coast line bit (ecs::sea_cells)
bool IsCoastal(const glm::vec3& position)
{
	return sea_cells::IsCoastal(position);
}

/// The rain or snow at the fire centre (the land plus its height):
/// max(rain, snow) of the weather there (0..127, ECS/Weather)
float MaxRainingOrSnowing(const glm::vec3& centre)
{
	return weather::GetMaxRainingOrSnowingAt(glm::vec3(centre.x, LandAt(centre.x, centre.z) + centre.y, centre.z));
}

/// Removes every reaction of a type the object started
void RemoveReactions(entt::entity object, Reaction type)
{
	// each reaction is shut down, which first takes every follower out (they stop reacting): the villagers in 215 and
	// the fire fighters of this fire
	std::vector<uint32_t> ids;
	for (const auto& reaction : effects::reactions::All())
	{
		if (reaction.initiator == object && reaction.type == type)
		{
			ids.push_back(reaction.id);
		}
	}
	for (const auto id : ids)
	{
		villager_fire::ShutDownReaction(id);
	}
	effects::reactions::RemoveAllReactionsOfTypeInitiatedBy(object, type);
}

/// The objects of the 10 m map cell in the order FindType(ANY) walks them (then with the previous one): the fixed
/// list, then the mobile one only when the last fixed one's type counts as fixed (ecs::map_cells::FindType), as a
/// snapshot. The held object is out of the
/// map (the module skips it, with the flying ones)
void CellObjects(const glm::ivec2& cell, std::vector<entt::entity>& out)
{
	// nothing off the map (InBounds: the cell unsigned against 512)
	out.clear();
	const map_cells::ReadBatch batch;
	for (auto object = map_cells::FindType(cell, ObjectType::Any); object != entt::null;
	     object = map_cells::FindType(cell, ObjectType::Any, object))
	{
		out.push_back(object);
	}
}

/// The cells' walks one turn of the fires reads, each made once and kept while no object enters or leaves a cell
/// (map_cells::Generation), every fire then reading the same walk filtered as FindType(ANY) filters it, at its own
/// time: the same objects in the same order as walking the cell anew (openblack's cost only). The filtered walk is
/// kept too, while nothing the filter reads has changed (map_cells::ReadableKeyNow: an object deleted, taken out of the
/// map or carried, the hand's or the flights' lists): an object deleted or taken out of the map during the fire step
/// still drops out at the next read. In a debug build each read checks the kept walk against the cell walked anew and
/// the kept filtered one against the filter asked anew, so a writer that does not count its change is caught
/// OPENBLACK_FIRE_WALK_VERIFY=1's totals, in the debug hooks' store (Locator::debugHooks): every read of a kept walk,
/// in any build, compared with the cell walked and filtered anew
struct FireWalkVerifyDebugHooksState
{
	uint64_t checked {0};
	uint64_t mismatched {0};
};
/// OPENBLACK_FIRE_FACTS_VERIFY=1's totals: every read of a villager's kept facts, compared with the facts worked out
/// anew
struct FireFactsVerifyDebugHooksState
{
	uint64_t checked {0};
	uint64_t mismatched {0};
};

[[nodiscard]] bool FireWalkVerify()
{
	static const bool enabled = [] {
		const char* value = std::getenv("OPENBLACK_FIRE_WALK_VERIFY");
		return value != nullptr && std::string_view(value) == "1";
	}();
	return enabled && Locator::debugHooks::has_value();
}

class TurnCells
{
public:
	/// (debug, OPENBLACK_PROFILE) the cells walked this turn and the objects they gave
	size_t cellsWalked {0};
	size_t objectsGiven {0};

	void Objects(const glm::ivec2& cell, std::vector<entt::entity>& out)
	{
		out.clear();
		++cellsWalked;
		if (const auto now = map_cells::Generation(); now != _generation)
		{
			_walks.clear();
			_readable.clear();
			_generation = now;
		}
		const auto key = (static_cast<uint32_t>(cell.x) << 16) | static_cast<uint32_t>(cell.y & 0xFFFF);
		auto found = _walks.find(key);
		if (found == _walks.end())
		{
			found = _walks.emplace(key, map_cells::AnyWalk(cell)).first;
		}
#if !defined(NDEBUG)
		assert(found->second == map_cells::AnyWalk(cell) && "a cell's list changed without map_cells::Generation");
#endif
		const map_cells::ReadBatch batch;
		if (auto filter = map_cells::ReadableKeyNow(); filter != _key)
		{
			_readable.clear();
			_key = std::move(filter);
		}
		auto readable = _readable.find(key);
		if (readable == _readable.end())
		{
			std::vector<entt::entity> kept;
			for (const auto object : found->second)
			{
				if (map_cells::IsReadable(object))
				{
					kept.push_back(object);
				}
			}
			readable = _readable.emplace(key, std::move(kept)).first;
		}
#if !defined(NDEBUG)
		assert(std::ranges::equal(readable->second, found->second | std::views::filter(map_cells::IsReadable)) &&
		       "a change of what the map cells' filter reads was not counted");
#endif
		if (FireWalkVerify())
		{
			Verify(cell, readable->second);
		}
		out = readable->second;
		objectsGiven += out.size();
	}

private:
	/// The kept filtered walk against the cell walked and filtered anew; a mismatch is logged, and the totals at the
	/// first read and every 10000
	static void Verify(const glm::ivec2& cell, const std::vector<entt::entity>& kept)
	{
		auto& totals = Locator::debugHooks::value().Get<FireWalkVerifyDebugHooksState>();
		std::vector<entt::entity> fresh;
		for (const auto object : map_cells::AnyWalk(cell))
		{
			if (map_cells::IsReadable(object))
			{
				fresh.push_back(object);
			}
		}
		++totals.checked;
		auto logger = spdlog::get("game");
		if (fresh != kept)
		{
			++totals.mismatched;
			if (logger)
			{
				SPDLOG_LOGGER_WARN(logger, "Fire walk verify: cell ({}, {}): kept {} objects, fresh {}", cell.x, cell.y,
				                   kept.size(), fresh.size());
			}
		}
		if (logger && (totals.checked == 1 || totals.checked % 10000 == 0))
		{
			SPDLOG_LOGGER_INFO(logger, "Fire walk verify: {} reads, {} with a mismatch", totals.checked, totals.mismatched);
		}
	}

	uint64_t _generation {0};
	std::unordered_map<uint32_t, std::vector<entt::entity>> _walks;
	/// each cell's walk filtered under _key
	std::unordered_map<uint32_t, std::vector<entt::entity>> _readable;
	map_cells::ReadableKey _key;
};

// ---- fire groups (the root / next chain and the root's firemen list) ----

/// Whether both fires are in the same group
bool IsInSameFireGroupAs(const FireEffect& self, const FireEffect* other)
{
	if (other == nullptr)
	{
		return false;
	}
	if (other->root == self.root)
	{
		return true;
	}
	for (const auto* member = self.root; member != nullptr; member = member->next)
	{
		if (member == other)
		{
			return true;
		}
	}
	return false;
}

/// The firemen list of `from`'s root appended to `to`'s
void MoveFiremen(FireEffect& from, FireEffect& to)
{
	to.firemen.insert(to.firemen.end(), from.firemen.begin(), from.firemen.end());
	from.firemen.clear();
}

/// The other fire (with the rest of its group) goes right after this one
void AddToMyFireGroup(FireEffect& self, FireEffect& other)
{
	if (IsInSameFireGroupAs(self, &other))
	{
		return;
	}
	FireEffect* otherRoot = other.root;
	FireEffect* myRoot = self.root;
	if (otherRoot != nullptr && !(otherRoot == &other && other.next == nullptr))
	{
		MoveFiremen(*otherRoot, *myRoot);
		FireEffect* member = otherRoot;
		while (member->next != nullptr)
		{
			member->root = myRoot;
			member = member->next;
		}
		member->root = myRoot;
		member->next = self.next;
		self.next = otherRoot;
		return;
	}
	MoveFiremen(other, *myRoot);
	other.next = self.next;
	self.next = &other;
	other.root = myRoot;
}

/// This root hands the group over to `newRoot` (a member), which goes first
void HandRootTo(FireEffect& self, FireEffect& newRoot)
{
	if (self.root != &self)
	{
		return;
	}
	MoveFiremen(self, newRoot);
	FireEffect* oldRoot = self.root;
	for (FireEffect* member = oldRoot; member != nullptr; member = member->next)
	{
		if (member->next == &newRoot)
		{
			member->next = newRoot.next;
			newRoot.root = &newRoot;
			newRoot.next = oldRoot;
		}
		member->root = &newRoot;
	}
}

/// The group's firemen stop (all of them, or those fighting this fire)
void StopFiremen(FireEffect& self, bool onlyThisFire)
{
	auto* root = self.root;
	if (root == nullptr)
	{
		return;
	}
	const auto firemen = root->firemen; // StopFireFighting takes them off the list
	for (const auto villager : firemen)
	{
		if (!onlyThisFire || villager_fire::FireOf(villager) == self.id)
		{
			villager_fire::StopFireFighting(villager);
		}
	}
}

/// The fire leaves its group
void RemoveFromFireGroup(FireEffect& self)
{
	FireEffect* root = self.root;
	if (root == &self)
	{
		if (self.next == nullptr)
		{
			StopFiremen(self, false);
			return;
		}
		StopFiremen(self, true);
		HandRootTo(self, *self.next);
		self.root->next = self.next;
		self.root = &self;
		self.next = nullptr;
		return;
	}
	if (root == nullptr)
	{
		return;
	}
	StopFiremen(self, true);
	for (FireEffect* member = root; member != nullptr && member->next != nullptr; member = member->next)
	{
		if (member->next == &self)
		{
			member->next = self.next;
			self.root = &self;
			self.next = nullptr;
			if (member->next == nullptr)
			{
				break;
			}
		}
	}
}

// ---- heat ----

/// What HeatTransfer reads of the source's object, the same for every object one fire's spread heats: whether it is
/// in the map, its centre, its combustion temperature and heat capacity, its life, its default fire radius and its
/// height. Read once for the spread, after the fire's own turn; nothing the spread does to the objects it heats
/// changes them (openblack's cost only). Only the source's temperature changes as it heats, so its fire's radius, its
/// flames' height and whether it burns are worked out from these and the temperature at each object, with the same
/// arithmetic as FireEffect::FireRadius, FlameHeight and IsOnFire
struct SourceFacts
{
	bool inMap {false};
	glm::vec3 centre {0.0f};
	float combustion {0.0f};
	float capacity {0.0f};
	float life {0.0f};
	float defaultRadius {0.0f};
	float height {0.0f};

	[[nodiscard]] bool IsOnFire(float temperature) const { return model::IsOnFire(temperature, {.combustion = combustion}); }
	[[nodiscard]] float FireRadius(float temperature) const
	{
		const float fraction = model::FireFraction(temperature, {.combustion = combustion}, life);
		return model::FireRadius({.fireRadius = defaultRadius}, fraction);
	}
	[[nodiscard]] float FlameHeight(float temperature) const
	{
		return model::FlameHeight(temperature, {.combustion = combustion, .height = height});
	}
};

SourceFacts FactsOf(const FireEffect& source)
{
	return {.inMap = traits::IsObjectInMap(source.object),
	        .centre = traits::FireCentre(source.object),
	        .combustion = traits::CombustionTemperature(source.object),
	        .capacity = traits::HeatCapacity(source.object),
	        .life = life::ClassLifeOf(source.object),
	        .defaultRadius = traits::DefaultFireRadius(source.object),
	        .height = traits::Height(source.object)};
}

/// (openblack's cost only) A villager's facts as a heat transfer reads them (its combustion temperature, fire centre,
/// default fire radius and height), worked out once in a turn's fires and kept while its mesh and its Transform stay
/// as they were: for a villager they are worked out from its class, its mesh, its Transform and the land alone, and
/// nothing in the fire step changes its class or the land. Any other thing's are read anew each time.
/// OPENBLACK_FIRE_FACTS_VERIFY=1 works every kept read out anew too and logs a mismatch, with the totals at the first
/// read and every 100000
class TargetFacts
{
public:
	struct Facts
	{
		float combustion {0.0f};
		glm::vec3 centre {0.0f};
		float defaultRadius {0.0f};
		float height {0.0f};

		bool operator==(const Facts&) const = default;
	};

	/// The target's facts kept for a villager; none for any other thing, whose facts are read anew where they are needed
	const Facts* Of(entt::entity target)
	{
		const auto& registry = std::as_const(Locator::entitiesRegistry::value());
		const auto* villager = registry.TryGet<const components::Villager>(target);
		const auto* transform = villager != nullptr ? registry.TryGet<const components::Transform>(target) : nullptr;
		const auto* mesh = transform != nullptr ? registry.TryGet<const components::Mesh>(target) : nullptr;
		if (mesh == nullptr)
		{
			return nullptr;
		}
		const auto index = static_cast<size_t>(entt::to_entity(target));
		if (index >= _entries.size())
		{
			_entries.resize(index + 1);
		}
		auto& entry = _entries[index];
		if (entry.target != target || entry.mesh != mesh->id || entry.position != transform->position ||
		    entry.rotation != transform->rotation || entry.scale != transform->scale)
		{
			entry = {.target = target,
			         .mesh = mesh->id,
			         .position = transform->position,
			         .rotation = transform->rotation,
			         .scale = transform->scale,
			         .facts = Fresh(target)};
		}
		else if (Verify())
		{
			Check(target, entry.facts);
		}
		return &entry.facts;
	}

private:
	struct Entry
	{
		entt::entity target {entt::null};
		entt::id_type mesh {0};
		glm::vec3 position {0.0f};
		glm::mat3 rotation {1.0f};
		glm::vec3 scale {1.0f};
		Facts facts;
	};

	[[nodiscard]] static Facts Fresh(entt::entity target)
	{
		return {.combustion = traits::CombustionTemperature(target),
		        .centre = traits::FireCentre(target),
		        .defaultRadius = traits::DefaultFireRadius(target),
		        .height = traits::Height(target)};
	}

	[[nodiscard]] static bool Verify()
	{
		static const bool enabled = [] {
			const char* value = std::getenv("OPENBLACK_FIRE_FACTS_VERIFY");
			return value != nullptr && std::string_view(value) == "1";
		}();
		return enabled && Locator::debugHooks::has_value();
	}

	static void Check(entt::entity target, const Facts& kept)
	{
		auto& totals = Locator::debugHooks::value().Get<FireFactsVerifyDebugHooksState>();
		++totals.checked;
		auto logger = spdlog::get("game");
		if (const auto fresh = Fresh(target); !(fresh == kept))
		{
			++totals.mismatched;
			if (logger)
			{
				SPDLOG_LOGGER_WARN(logger, "Fire facts verify: villager {}: kept facts differ from those worked out anew",
				                   static_cast<uint32_t>(entt::to_integral(target)));
			}
		}
		if (logger && (totals.checked == 1 || totals.checked % 100000 == 0))
		{
			SPDLOG_LOGGER_INFO(logger, "Fire facts verify: {} reads, {} with a mismatch", totals.checked, totals.mismatched);
		}
	}

	std::vector<Entry> _entries;
};

/// This fire heats the object `target`, its facts read through `targets` when given
void HeatTransfer(FireEffect& source, const SourceFacts& facts, entt::entity target, TargetFacts* targets = nullptr)
{
	if (source.source != entt::null && source.source == target)
	{
		return;
	}
	const float radius = facts.FireRadius(source.temperature);
	if (radius == 0.0f)
	{
		return;
	}
	// the target's facts, which only read: a villager's kept (TargetFacts), any other thing's read where needed
	const auto* kept = targets != nullptr ? targets->Of(target) : nullptr;
	// a hot object that doesn't burn only heats what catches fire below its temperature
	if (!facts.IsOnFire(source.temperature) &&
	    !((kept != nullptr ? kept->combustion : traits::CombustionTemperature(target)) <= source.temperature))
	{
		return;
	}
	const auto targetCentre = kept != nullptr ? kept->centre : traits::FireCentre(target);
	const auto& sourceCentre = facts.centre;
	const float distance = Distance2D(targetCentre, sourceCentre);
	if (!model::Reaches(distance, kept != nullptr ? kept->defaultRadius : traits::DefaultFireRadius(target), radius))
	{
		return;
	}
	// heights above the land: the source far above the target (a fireball, a held tree) misses it
	if (!model::ReachesHeight(sourceCentre.y, targetCentre.y, kept != nullptr ? kept->height : traits::Height(target),
	                          facts.FlameHeight(source.temperature)))
	{
		return;
	}
	// villagers fighting a fire (on the ground) are immune to it. Asked after the tests above, which only read, as it
	// only reads too (the villager's state): the same objects heated, fewer questions asked (openblack's cost only)
	if (facts.inMap && villager_fire::IsFireMan(target))
	{
		return;
	}
	// what takes the heat: the object itself, or for a temple's heart or a part of its temple what the heart passes it
	// on to, beamed at
	const entt::entity actual = effects::ActualObjectToEffect(target, true);
	if (!ecs::IsAvailable(actual))
	{
		return;
	}
	// its fire, found once for its temperature (GetTemperature's: the fire's, else the ambient at its place) and the
	// transfer
	FireEffect* fire = Find(actual);
	const float difference = source.temperature - (fire != nullptr ? fire->temperature : AmbientAt(actual));
	if (!(difference > 0.0f))
	{
		return;
	}
	if (fire == nullptr)
	{
		fire = Create(actual, source.player, entt::null);
		if (fire == nullptr)
		{
			return;
		}
	}
	// the heat passed and, for a source that doesn't burn, what it loses
	const auto transfer = model::HeatTransfer(source.temperature, {.combustion = facts.combustion, .capacity = facts.capacity},
	                                          fire->temperature, {.capacity = traits::HeatCapacity(actual)});
	fire->temperature = transfer.targetTemperature;
	source.temperature = transfer.sourceTemperature;
	if (!traits::InHand(actual) && fire->root != source.root)
	{
		AddToMyFireGroup(source, *fire);
	}
	if (traits::IsVillager(actual) && !villager_fire::IsRunningOnFire(actual))
	{
		villager_fire::SetupOnFire(actual, source.id);
	}
}

/// One fire's Process, once per turn
/// The burn marks a creature that has just caught takes: each cut about its groin, in the size it is drawn at, wounds
/// the first triangle of its skin the line meets
void CutCreatureThatCaught(entt::entity object)
{
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	if (!registry.Valid(object) || !registry.AllOf<components::Creature>(object) || !Locator::creatureSkinSystem::has_value())
	{
		return;
	}
	const auto groin = creature_pose::GroinOf(object);
	if (!groin.has_value())
	{
		return;
	}
	const creature_effect_cut::Random random {
	    .integer = [](uint32_t n) { return game_random::GameRand(n); },
	    .real = [](float x) { return game_random::GameFloatRand(x); },
	};
	for (const auto& cut : creature_effect_cut::CaughtFire(*groin, creature_pose::DrawnSize(registry, object), random))
	{
		if (const auto place = creature_skin::CutPlace(registry, object, cut.from, cut.direction); place.has_value())
		{
			Locator::creatureSkinSystem::value().AddWound(
			    object, {.u = place->u, .v = place->v, .skin = place->skin, .age = 0, .type = cut.type, .column = cut.column});
		}
	}
}
void Process(FireEffect& fire, TurnCells& cells, TargetFacts& targets)
{
	auto& registry = Locator::entitiesRegistry::value();
	// (the port) the object was deleted by something else: its deletion takes its fire with it
	if (!ecs::IsAvailable(fire.object))
	{
		ToBeDeleted(fire);
		return;
	}
	// fully cooled with no charring left
	if (fire.temperature - fire.Ambient() < 0.1f && fire.charring == 0.0f)
	{
		ToBeDeleted(fire);
		return;
	}
	if (fire.source != entt::null && !registry.Valid(fire.source))
	{
		fire.source = entt::null;
	}
	const float tc = fire.CombustionThreshold();
	const auto centre = traits::FireCentre(fire.object);
	// what is round it: the water first, and the rain only out of the water
	model::Surroundings surroundings;
	surroundings.inWater = (IsCoastal(centre) || IsWater(centre)) && centre.y < 2.0f;
	if (!surroundings.inWater)
	{
		surroundings.rain = MaxRainingOrSnowing(centre);
	}
	// the life as the object's class gives it: a pile's is its amount
	surroundings.life = life::ClassLifeOf(fire.object);
	const model::Material material {
	    .combustion = traits::CombustionTemperature(fire.object),
	    .capacity = traits::HeatCapacity(fire.object),
	    .defence = traits::DefenceMultiplierBurn(fire.object),
	    .rainCooling = traits::RainCoolingMultiplier(fire.object),
	    .radius = traits::Radius(fire.object),
	    .height = traits::Height(fire.object),
	};
	// the turn's flags, the water or rain cooling it, burning heating it, cooling otherwise, and the charring
	model::State state {
	    .temperature = fire.temperature, .previous = fire.previous, .charring = fire.charring, .flags = fire.flags};
	const auto outcome = model::Step(state, material, surroundings);
	fire.temperature = state.temperature;
	fire.charring = state.charring;
	fire.flags = state.flags;
	// A creature that has just caught is cut three times about its groin: burn marks on its skin, before anything else
	// of the turn
	if ((fire.flags & FireEffect::k_JustIgnited) != 0)
	{
		CutCreatureThatCaught(fire.object);
	}
	if (outcome.rainedOn)
	{
		// the storm spell whose radius covers the object's position gets
		// REACT_TO_MAGIC_WATER_PUTTING_OUT_FIRE (Magic/Spells/SpellStormAndTornado)
		if (const auto* transform = Locator::entitiesRegistry::value().TryGet<const components::Transform>(fire.object))
		{
			magic::spell_storm::ReactToRainOnFire(transform->position);
		}
	}
	if (fire.temperature >= tc && surroundings.life > 0.0f)
	{
		// burning: the turn's damage
		traits::ReduceLifeDueToBurning(fire.object, outcome.damage, fire.player);
		if (!ecs::IsAvailable(fire.object))
		{
			return;
		}
		if (!traits::IsAvailable(fire.object) || life::ClassLifeOf(fire.object) <= 0.0f)
		{
			if (!traits::IsCreature(fire.object))
			{
				if (Trace())
				{
					SPDLOG_LOGGER_INFO(spdlog::get("game"), "Fire: object {} burnt down (T {:.0f})",
					                   static_cast<int>(fire.object), fire.temperature);
				}
				// destroyed by the effect with the fire's player and 0: not the burn damage
				traits::DestroyedByEffect(fire.object, fire.player, 0.0f);
				if (!ecs::IsAvailable(fire.object))
				{
					ToBeDeleted(fire); // the object's deletion took the fire with it
				}
			}
			if ((fire.flags & FireEffect::k_Deleted) != 0)
			{
				return;
			}
		}
	}
	// spread: every object in the spiral of cells within R + 10 m of the fire centre. (The wind is
	// computed there but its result is overwritten: it doesn't move the search.)
	const float radius = fire.FireRadius();
	if (InBounds(centre))
	{
		bool search = true;
		if (traits::InHand(fire.object))
		{
			// held: only inside the holder's influence. (inferred: one local hand, PLAYER_ONE; openblack has no
			// holder-player accessor)
			search = influence::CalculatePlayerInfluence(PlayerNames::PLAYER_ONE, glm::vec3(centre.x, 0.0f, centre.z)) > 0.0f;
		}
		if (search)
		{
			const float reach = radius + 10.0f;
			// the spiral walks a copy of the fire's own MapCoords: the distance is GetDistanceInMetres between it and
			// the centre, and each step only adds whole cells: the fraction is the same in both, so the difference is a
			// whole number of 10 m cells, and the 16-bit add wraps at the edge
			const auto start = map_coords::FromMetres(glm::vec2(centre.x, centre.z));
			auto coords = start;
			map_coords::Spiral spiral; // from dir = count = 1
			std::vector<entt::entity> objects;
			const auto facts = FactsOf(fire);
			for (int steps = 99999; steps != 0; --steps)
			{
				const auto cell = map_coords::Cell(coords);
				// GetDistanceInMetres (the table hypotenuse)
				if (!(game_math::GetDistanceInMetres(coords, start) <= reach))
				{
					break;
				}
				cells.Objects(glm::ivec2(cell), objects);
				// FindType(ANY): every object of the cell but the fire's own;
				// no "done" set, so an object in several cells of the spiral is heated once per cell (as in the original)
				for (const auto object : objects)
				{
					if (object != fire.object)
					{
						HeatTransfer(fire, facts, object, &targets);
						if ((fire.flags & FireEffect::k_Deleted) != 0)
						{
							return;
						}
					}
				}
				map_coords::AddCells(coords, spiral.Next());
			}
		}
	}
	// the group root that no longer burns hands the group to the first member that does
	if (fire.root == &fire && !fire.IsAboveReactionTemperature() && fire.next != nullptr)
	{
		for (FireEffect* member = &fire; member != nullptr; member = member->next)
		{
			if (member->IsAboveReactionTemperature())
			{
				HandRootTo(fire, *member);
				break;
			}
		}
	}
	// the fire's reaction (not for objects in the hand or flying. inferred: DynamicsSystem::IsFlying stands for the
	// flying flag)
	if (!traits::InHand(fire.object) && !Locator::dynamicsSystem::value().IsFlying(fire.object))
	{
		// a reaction removed with the rest of its object's (a pot's removal takes them all): the id is
		// forgotten, and a new one made while it burns (inferred: the original keeps a pointer there)
		if (fire.reaction != 0 && effects::reactions::Find(fire.reaction) == nullptr)
		{
			fire.reaction = 0;
		}
		if (fire.reaction == 0)
		{
			if (fire.IsAboveReactionTemperature() && !traits::IsVillager(fire.object))
			{
				fire.reaction = effects::reactions::CreateReaction(fire.object, Reaction::ReactToFire, fire.player, true);
			}
		}
		else if (!fire.IsAboveReactionTemperature())
		{
			fire.reaction = 0;
			RemoveReactions(fire.object, Reaction::ReactToFire);
			RemoveReactions(fire.object, Reaction::ReactToBurningObjectInHand);
		}
	}
	// the fire sound: the 2 fires nearest the camera with a fraction above 0.1
	sound::Consider(fire, fire.FireFraction() > 0.1f);
	fire.previous = fire.temperature;
}
} // namespace

bool ecs::fire::TraceEnabled()
{
	static const bool enabled = [] {
		const char* value = std::getenv("OPENBLACK_FIRE_TRACE");
		return value != nullptr && value[0] != '\0' && value[0] != '0';
	}();
	return enabled;
}

float FireEffect::CombustionThreshold() const
{
	if (object == entt::null)
	{
		return 0.0f;
	}
	return model::CombustionTemperature({.combustion = traits::CombustionTemperature(object)});
}

float FireEffect::Ambient() const
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto* transform = registry.TryGet<const components::Transform>(object);
	return AmbientTemperature(transform != nullptr ? transform->position : glm::vec3(0.0f));
}

float FireEffect::Capacity() const
{
	return model::Capacity({.capacity = traits::HeatCapacity(object)});
}

bool FireEffect::IsOnFire() const
{
	return model::IsOnFire(temperature, {.combustion = traits::CombustionTemperature(object)});
}

bool FireEffect::IsAboveReactionTemperature() const
{
	return model::IsAboveReactionTemperature(temperature, {.combustion = traits::CombustionTemperature(object)});
}

float FireEffect::FireFraction() const
{
	return model::FireFraction(temperature, {.combustion = traits::CombustionTemperature(object)}, life::ClassLifeOf(object));
}

float FireEffect::FireRadius() const
{
	const float fraction = FireFraction();
	return model::FireRadius({.fireRadius = traits::DefaultFireRadius(object)}, fraction);
}

float FireEffect::MaxFireRadius() const
{
	return object != entt::null ? model::MaxFireRadius({.fireRadius = traits::DefaultFireRadius(object)}) : 0.0f;
}

float FireEffect::SafeFireRadius() const
{
	if (object == entt::null)
	{
		return 0.0f;
	}
	const float maximum = MaxFireRadius();
	const float radius = FireRadius();
	return model::SafeFireRadius(radius, maximum);
}

float FireEffect::FlameHeight() const
{
	return model::FlameHeight(temperature,
	                          {.combustion = traits::CombustionTemperature(object), .height = traits::Height(object)});
}

float FireEffect::HeatContent() const
{
	return model::HeatContent(temperature, {.capacity = traits::HeatCapacity(object)});
}

void FireEffect::AddHeat(float heat, float maxChange)
{
	temperature = model::AddHeat(temperature, {.capacity = traits::HeatCapacity(object)}, heat, maxChange);
}

float FireEffect::GroupBurningRadius() const
{
	float sum = 0.0f;
	for (const auto* member = root; member != nullptr; member = member->next)
	{
		if (member->IsOnFire())
		{
			sum += traits::Radius(member->object);
		}
	}
	return sum;
}

float FireEffect::GroupBurningPriority() const
{
	float highest = 0.0f;
	for (const auto* member = root; member != nullptr; member = member->next)
	{
		if (member->object != entt::null)
		{
			const float priority = traits::BurningPriority(member->object);
			if (priority > highest)
			{
				highest = priority;
			}
		}
	}
	return highest;
}

FireEffect* FireEffect::NearestFireToFight(const glm::vec3& position) const
{
	if (root == nullptr)
	{
		return nullptr;
	}
	FireEffect* best = nullptr;
	float bestDistance = 1e7f;
	for (FireEffect* member = root; member != nullptr; member = member->next)
	{
		if (member->object == entt::null)
		{
			continue;
		}
		const auto centre = traits::FireCentre(member->object);
		const float objectRadius = traits::DefaultFireRadius(member->object);
		const float safe = member->SafeFireRadius();
		const float keep = safe < objectRadius ? objectRadius : safe;
		// the distance from the position to the fire centre, the 16.16 x/z delta converted to metres
		const float distance = Distance2D(position, centre) - keep;
		if (distance < bestDistance && member->IsAboveReactionTemperature())
		{
			bestDistance = distance;
			best = member;
		}
	}
	return best;
}

void ecs::fire::AddToFireGroup(FireEffect& self, FireEffect& other)
{
	AddToMyFireGroup(self, other);
}

FireEffect* ecs::fire::Find(entt::entity object)
{
	return Fires().FindByObject(object);
}

FireEffect* ecs::fire::Get(uint32_t id)
{
	return Fires().FindById(id);
}

float ecs::fire::AmbientTemperature([[maybe_unused]] const glm::vec3& position)
{
	return model::k_AmbientTemperature;
}

float ecs::fire::GetTemperature(entt::entity object)
{
	if (const auto* fire = Find(object))
	{
		return fire->temperature;
	}
	return AmbientAt(object);
}

float ecs::fire::AmbientAt(entt::entity object)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto* transform = registry.TryGet<const components::Transform>(object);
	return AmbientTemperature(transform != nullptr ? transform->position : glm::vec3(0.0f));
}

bool ecs::fire::IsOnFire(entt::entity object)
{
	const auto* fire = Find(object);
	return fire != nullptr && fire->IsOnFire();
}

FireEffect* ecs::fire::Restore(const SavedFire& saved)
{
	if (saved.object == entt::null || Find(saved.object) != nullptr)
	{
		return nullptr;
	}
	auto owned = std::make_unique<FireEffect>();
	auto* fire = owned.get();
	fire->id = Fires().TakeId();
	fire->tag = saved.tag;
	fire->object = saved.object;
	fire->source = saved.source;
	fire->player = saved.player;
	fire->temperature = saved.temperature;
	fire->previous = saved.previous;
	fire->charring = saved.charring;
	fire->flags = saved.flags;
	Fires().Insert(std::move(owned));
	graphic::Create(*fire); // its sprites
	fire->root = fire;
	fire->next = nullptr;
	return fire;
}

FireEffect* ecs::fire::Create(entt::entity object, std::optional<PlayerNames> player, entt::entity source)
{
	// the original's "being deleted" test: ecs::IsAvailable
	if (!ecs::IsAvailable(object) || !traits::IsBurnReceiver(object, 100.0f) || traits::CannotBeSetOnFire(object) ||
	    traits::CombustionTemperature(object) == 0.0f)
	{
		return nullptr;
	}
	if (auto* existing = Find(object))
	{
		return existing; // (the port) one fire per object, as in the original
	}
	// a new fire
	auto owned = std::make_unique<FireEffect>();
	auto* fire = owned.get();
	fire->id = Fires().TakeId();
	fire->tag = Fires().TakeCreateTag();
	fire->object = object;
	fire->source = source;
	fire->player = player;
	fire->temperature = GetTemperature(object);
	fire->previous = fire->temperature;
	Fires().Insert(std::move(owned));
	graphic::Create(*fire); // its sprites
	fire->root = fire;
	fire->next = nullptr;
	traits::StartOnFire(object);
	if (Trace())
	{
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "Fire: new fire {} on object {} (T {:.1f}, Tc {:.0f}, cap {:.1f})", fire->id,
		                   static_cast<int>(object), fire->temperature, fire->CombustionThreshold(), fire->Capacity());
	}
	return fire;
}

void ecs::fire::ToBeDeleted(FireEffect& fire)
{
	if ((fire.flags & FireEffect::k_Deleted) != 0)
	{
		return;
	}
	Fires().Unlist(fire);
	RemoveFromFireGroup(fire);
	fire.flags |= FireEffect::k_Deleted;
	if (fire.object != entt::null)
	{
		auto& registry = Locator::entitiesRegistry::value();
		if (registry.Valid(fire.object))
		{
			traits::EndOnFire(fire.object);
			if (fire.reaction != 0) // only with a reaction
			{
				fire.reaction = 0;
				RemoveReactions(fire.object, Reaction::ReactToFire);
				RemoveReactions(fire.object, Reaction::ReactToBurningObjectInHand);
			}
		}
		Fires().ForgetObject(fire.object);
		fire.object = entt::null;
	}
	graphic::Destroy(fire);
	sound::Free(fire);
	Fires().ForgetId(fire.id);
	if (Trace())
	{
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "Fire: fire {} deleted", fire.id);
	}
}

void ecs::fire::SetTemperature(entt::entity object, float temperature, entt::entity source)
{
	FireEffect* fire = Find(object);
	if (fire == nullptr)
	{
		if (!(GetTemperature(object) < temperature))
		{
			return;
		}
		fire = Create(object, traits::PlayerOf(object), source);
		if (fire == nullptr)
		{
			return;
		}
	}
	fire->temperature = temperature;
}

void ecs::fire::SetOnFire(entt::entity object, float speed)
{
	FireEffect* fire = Find(object);
	if (fire == nullptr)
	{
		fire = Create(object, traits::PlayerOf(object), entt::null);
		if (fire == nullptr)
		{
			return;
		}
	}
	fire->temperature = model::SetOnFireTemperature({.combustion = traits::CombustionTemperature(fire->object)}, speed);
}

void ecs::fire::ApplyEffectToFireEffectIfNecessary(entt::entity object, const effects::EffectValues& values)
{
	// what takes the effect's heat: the object itself, or for a temple's heart or a part of its temple what the heart
	// passes it on to, beamed at
	const entt::entity target = effects::ActualObjectToEffect(object, true);
	if (!ecs::IsAvailable(target))
	{
		return;
	}
	const float burn = values.numbers[static_cast<size_t>(effects::EffectValues::Number::Burn)];
	if (burn == 0.0f)
	{
		return;
	}
	FireEffect* fire = Find(target);
	if (fire == nullptr)
	{
		if (!(burn > 0.0f))
		{
			return;
		}
		fire = Create(target, values.player, values.appliedBy);
		if (fire == nullptr)
		{
			return;
		}
	}
	fire->temperature = model::ApplyBurn(fire->temperature, {.capacity = traits::HeatCapacity(target)}, burn);
	if (traits::IsVillager(target) && !villager_fire::IsRunningOnFire(target))
	{
		villager_fire::SetupOnFire(target, 0);
	}
}

void ecs::fire::CheckToSeeIfObjectIsNearOnFireObject(entt::entity object)
{
	if (!traits::IsBurnReceiver(object, 100.0f))
	{
		return;
	}
	const auto centre = traits::FireCentre(object);
	if (!InBounds(centre))
	{
		return;
	}
	std::vector<entt::entity> objects;
	CellObjects(map_coords::CellOf(glm::vec2(centre.x, centre.z)), objects); // FindType(ANY)
	for (const auto other : objects)
	{
		if (other == object)
		{
			continue;
		}
		if (auto* fire = Find(other); fire != nullptr)
		{
			HeatTransfer(*fire, FactsOf(*fire), object);
		}
	}
}

void ecs::fire::CopyFire(entt::entity from, entt::entity to)
{
	auto* source = Find(from);
	if (source == nullptr || to == entt::null)
	{
		return;
	}
	FireEffect* fire = Find(to);
	if (fire == nullptr)
	{
		fire = Create(to, source->player, source->source);
		if (fire == nullptr)
		{
			return;
		}
	}
	AddToMyFireGroup(*source, *fire);
	const float temperature = fire->temperature > source->temperature ? fire->temperature : source->temperature;
	fire->previous = temperature;
	fire->temperature = temperature;
	if (Trace())
	{
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "Fire: fire {} on object {} joins the blaze of fire {} (T {:.1f})", fire->id,
		                   static_cast<int>(to), fire->root->id, fire->temperature);
	}
}

void ecs::fire::MoveFire(entt::entity from, entt::entity to)
{
	auto* fire = Find(from);
	if (fire == nullptr || to == entt::null)
	{
		return;
	}
	Fires().MoveObject(from, to, *fire);
	if (fire->reaction != 0)
	{
		// the reaction's initiator becomes the new object
		effects::reactions::SetInitiator(fire->reaction, to);
	}
	fire->object = to;
}

void ecs::fire::StartedMoving(entt::entity object, bool inHand)
{
	auto* fire = Find(object);
	if (fire == nullptr)
	{
		return;
	}
	if (Trace() && (fire->root != fire || fire->next != nullptr))
	{
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "Fire: fire {} on object {} leaves the blaze of fire {} as it moves", fire->id,
		                   static_cast<int>(object), fire->root->id);
	}
	RemoveFromFireGroup(*fire);
	if (fire->reaction != 0)
	{
		fire->reaction = 0;
		RemoveReactions(object, Reaction::ReactToFire);
	}
	if (inHand)
	{
		fire->reaction = effects::reactions::CreateReaction(object, Reaction::ReactToBurningObjectInHand, fire->player, true);
	}
}

void ecs::fire::SetOutMagicHand(entt::entity object)
{
	auto* fire = Find(object);
	if (fire == nullptr)
	{
		return;
	}
	fire->reaction = 0;
	RemoveReactions(object, Reaction::ReactToBurningObjectInHand);
}

void ecs::fire::ProcessList()
{
	Fires().SetProcessTag(0);
	{
		const Profiler::TimedSection reach(Profiler::Timed::MagicFireSoundReach);
		sound::RefreshDistances();
	}
	// the list as it is now: the fires this turn creates join the head and wait for the next turn
	const std::vector<FireEffect*> list = Fires().List();
	TurnCells cells;
	TargetFacts targets;
	size_t processed = 0;
	{
		const Profiler::TimedSection fires(Profiler::Timed::MagicFireList);
		for (auto* fire : list)
		{
			if ((fire->flags & FireEffect::k_Deleted) != 0 || fire->tag != Fires().ProcessTag())
			{
				continue;
			}
			Process(*fire, cells, targets);
			++processed;
		}
	}
	// (debug, OPENBLACK_PROFILE) the turn's fires, those it made (they joined the list; the deleted ones are freed
	// below), the cells their spirals walked and the objects those gave
	if (Locator::profiler::has_value())
	{
		const auto now = Fires().List().size();
		Locator::profiler::value().CountFireTurn(processed, now > list.size() ? now - list.size() : 0, cells.cellsWalked,
		                                         cells.objectsGiven);
	}
	const Profiler::TimedSection end(Profiler::Timed::MagicFireEnd);
	sound::StartSlots();
	// the deleted ones are freed (deletion is deferred in the original too)
	Fires().FreeDeleted();
}

const std::vector<FireEffect*>& ecs::fire::All()
{
	return Fires().List();
}

void ecs::fire::Clear()
{
	for (auto* fire : Fires().List())
	{
		graphic::Destroy(*fire);
	}
	sound::Clear();
	Fires().ClearFires();
	traits::Clear();
}
