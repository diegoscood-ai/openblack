/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "SpellFlock.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include <algorithm>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <spdlog/spdlog.h>

#include "3D/LandIslandInterface.h"
#include "3D/MapCoords.h"
#include "Common/GameAngle.h"
#include "Common/GameDistance.h"
#include "Common/GameRandom.h"
#include "ECS/AnimalAI.h"
#include "ECS/AnimalAIDetail.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/AnimalBrain.h"
#include "ECS/Components/Flock.h"
#include "ECS/Components/FlockSpell.h"
#include "ECS/Components/Spell.h"
#include "ECS/Components/Transform.h"
#include "ECS/Effects/Alignment.h"
#include "ECS/Effects/EffectValues.h"
#include "ECS/Events/DrawListEvents.h"
#include "ECS/Events/Publish.h"
#include "ECS/ObjectMetrics.h"
#include "ECS/Registry.h"
#include "ECS/RegistryContext.h"
#include "ECS/Systems/DebugHooksInterface.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "ECS/Systems/MagicSystemInterface.h"
#include "ECS/Systems/ParticleSystemInterface.h"
#include "ECS/Systems/ScreenshotRequestSystemInterface.h"
#include "ECS/ToBeDeleted.h"
#include "ECS/WalkGoal.h"
#include "Game.h"
#include "Graphics/ArgbColour.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "Magic/Core/Spell.h"
#include "Magic/Core/SpellEvent.h"
#include "Magic/Core/SpellWithObjects.h"
#include "Magic/FlockMiracle.h"
#include "Magic/MagicTables.h"
#include "Magic/MagicWorldInterface.h"
#include "Particles/ParticleEffect.h"
#include "Particles/ParticleManager.h"
#include "Particles/ParticleTypes.h"
#include "Particles/Rules/Shield.h"
#include "SpellClasses.h"

using namespace openblack;
using namespace openblack::magic;
using namespace openblack::ecs::components;
namespace animal_ai = openblack::ecs::animal_ai;

namespace
{
/// The id the flock spell gives its Flock
constexpr int32_t k_FlockId = 0xABA52;
/// A new Flock's domain radius (80 m; its 30 m flock distance is then set to the radius by the spell)
constexpr uint16_t k_FlockDomainRadius = 0x50;

Spell& SpellOf(entt::entity spell)
{
	return Locator::entitiesRegistry::value().Get<Spell>(spell);
}

/// The flock miracles, as the miracles' service holds them (Locator::magicSystem)
FlockMiracleInterface& TheFlocks()
{
	auto* flocks = Locator::magicSystem::has_value() ? Locator::magicSystem::value().Flocks() : nullptr;
	if (flocks == nullptr)
	{
		std::fputs("magic::spell_flock: no flock miracles in the locator (Locator::magicSystem Flocks)\n", stderr);
		std::abort();
	}
	return *flocks;
}

/// OPENBLACK_TEST_FLOCK_SHOT="<turns>,<path.png>[;...]": a screenshot that many game turns after a flock spell's cast
struct Shot
{
	unsigned int turns;
	std::string path;
	bool done {false};
};

/// What the flock hook keeps between calls, in the debug hooks' store (Locator::debugHooks)
struct SpellFlockDebugHooksState
{
	std::optional<std::vector<Shot>> shots; // parsed on first use
};

SpellFlockDebugHooksState& SpellFlockDebugHooksData()
{
	if (!Locator::debugHooks::has_value())
	{
		std::fputs("magic::spell_flock: no debug hooks in the locator (Locator::debugHooks)\n", stderr);
		std::abort();
	}
	return Locator::debugHooks::value().Get<SpellFlockDebugHooksState>();
}

std::vector<Shot>& Shots()
{
	auto& shots = SpellFlockDebugHooksData().shots;
	if (shots.has_value())
	{
		return *shots;
	}
	shots = [] {
		std::vector<Shot> list;
		const char* value = std::getenv("OPENBLACK_TEST_FLOCK_SHOT");
		if (value == nullptr)
		{
			return list;
		}
		std::stringstream stream(value);
		std::string item;
		while (std::getline(stream, item, ';'))
		{
			const auto comma = item.find(',');
			if (comma != std::string::npos)
			{
				list.push_back({static_cast<unsigned int>(std::atoi(item.substr(0, comma).c_str())), item.substr(comma + 1)});
			}
		}
		return list;
	}();
	return *shots;
}

void TestShots(unsigned int castTurn)
{
	if (!Locator::screenshotRequest::has_value())
	{
		return;
	}
	for (auto& shot : Shots())
	{
		if (!shot.done && CurrentTurn() >= castTurn + shot.turns)
		{
			shot.done = true;
			Locator::screenshotRequest::value().Request(shot.path);
			SPDLOG_LOGGER_INFO(spdlog::get("game"), "Flock test: screenshot {} turns after the cast (turn {}) -> {}",
			                   shot.turns, CurrentTurn(), shot.path);
			return; // one request per frame
		}
	}
}

FlockSpell& DataOf(entt::entity spell)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (auto* data = registry.TryGet<FlockSpell>(spell); data != nullptr)
	{
		return *data;
	}
	return registry.Assign<FlockSpell>(spell);
}

/// The magic info fields both classes read: numberToCreate, alignmentSwitch, distanceToTravel and huntingRadius
/// (ground only)
struct FlockInfo
{
	uint32_t numberToCreate {0};
	float alignmentSwitch {0.0f};
	float distanceToTravel {0.0f};
	float huntingRadius {0.0f};
};

FlockInfo InfoOf(entt::entity spell)
{
	const auto& tables = Locator::infoConstants::value();
	const auto type = SpellOf(spell).magicType;
	FlockInfo out;
	if (const auto* flying = GetMagicInfoAs<GMagicFlockFlyingInfo>(tables, type); flying != nullptr)
	{
		out = {flying->numberToCreate, flying->alignmentSwitch, flying->distanceToTravel, 0.0f};
	}
	else if (const auto* ground = GetMagicInfoAs<GMagicFlockGroundInfo>(tables, type); ground != nullptr)
	{
		out = {ground->numberToCreate, ground->alignmentSwitch, ground->distanceToTravel, ground->huntingRadius};
	}
	return out;
}

/// How many animals the spell makes
int NumberToCreate(entt::entity spell)
{
	return spell_flock::NumberToCreate(InfoOf(spell).numberToCreate, GetTribalPower(spell));
}

/// The casting player's alignment
float PlayerAlignment(entt::entity spell)
{
	return ecs::effects::alignment::Get(SpellOf(spell).player);
}

/// The land's height, as the miracles' world has it
float LandHeight(glm::vec2 metres)
{
	return TheWorld().LandHeight(metres);
}

/// The map's bounds test: the high words (10 m cells) unsigned below the land's cells per side (512 without a land, the
/// fallback of Magic/CastRules)
bool InBoundsMapCoords(glm::ivec2 p)
{
	const uint32_t side = Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetCellsPerSide() : 512;
	return map_coords::InBounds(map_coords::MapCoords {p.x, p.y, 0.0f}, side);
}

/// MapCoords (x, z with a height above the land) -> the world point
glm::vec3 WorldOf(glm::ivec2 mapCoords, float height)
{
	const auto xz = spell_flock::ToMetres(mapCoords);
	return {xz.x, LandHeight(xz) + height, xz.y};
}

/// GameFloatRand(max), the game's random
using game_random::GameFloatRand;

/// The spawn loop's jitter of one coordinate: a draw of GameFloatRand(0.2), x then z
int32_t Jitter(int32_t mapCoord)
{
	return spell_flock::Jittered(mapCoord, GameFloatRand(spell_flock::k_SpawnJitter + spell_flock::k_SpawnJitter));
}

/// The leader of a flock: its first member
entt::entity LeaderOf(entt::entity flockEntity)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (flockEntity == entt::null || !registry.Valid(flockEntity) || !registry.AllOf<Flock>(flockEntity))
	{
		return entt::null;
	}
	const auto& members = registry.Get<const Flock>(flockEntity).members;
	return members.empty() ? entt::null : members.front();
}

/// Sets the animal's scale, its game angle (and the Y rotation) and its position with the height above the land, before
/// the animal's AI state exists (it takes the altitude from the drawn position)
void PlaceAnimal(entt::entity animal, const glm::vec3& world, float scale, uint16_t angle)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto& transform = registry.Get<Transform>(animal);
	transform.position = world;
	transform.scale = glm::vec3(scale);
	animal_ai::detail::FaceAngle(transform, angle);
	if (auto* brain = animal_ai::detail::BrainOf(animal); brain != nullptr)
	{
		brain->angle = angle;
	}
}

/// SpellEvent{2 (point), the leader's position, its movement (zero before its first move), 1.0, no shield test}: the
/// reaction (37 for the flying flock)
void LeaderEvent(entt::entity spell, entt::entity leader)
{
	const particles::SpellEventInfo event {.type = particles::SpellEventInfo::Type::Point,
	                                       .position = Locator::entitiesRegistry::value().Get<const Transform>(leader).position,
	                                       .velocity = glm::vec3(0.0f),
	                                       .strength = 1.0f,
	                                       .checkShields = false};
	OpsOf(SpellOf(spell).spellClass).spellEvent(spell, event);
}

/// The per-animal spell data of a new dove, bat or wolf
SpellFlockAnimal& AddAnimal(entt::entity spell, entt::entity animal, bool wolf, const glm::vec3& world)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto& data = registry.AssignOrReplace<SpellFlockAnimal>(animal);
	data.spell = spell;
	data.wolf = wolf;
	data.fade.SetPosition(spell_flock::k_FullAlpha);
	data.stored = world; // where it is born
	return data;
}

/// The part of both classes' Process before their loops: the spell is where the leader is; true while animals are
/// still to be made (created < NumberToCreate), with the emit accumulator advanced and the spawn segment (old -> new
/// hand position) in `from` / `fromHeight`
bool StartSpawnTurn(entt::entity spell, float& previousEmitted, glm::ivec2& from, float& fromHeight)
{
	auto& data = DataOf(spell);
	auto& component = SpellOf(spell);
	auto& registry = Locator::entitiesRegistry::value();
	if (const auto leader = LeaderOf(data.flock); leader != entt::null && registry.AllOf<Transform>(leader))
	{
		component.position = ToMap(registry.Get<const Transform>(leader).position);
	}
	if (data.created >= NumberToCreate(spell))
	{
		return false;
	}
	previousEmitted = data.emitted;
	// emit += the animals per second (12) x the turn length in ms x 0.001, in floats
	data.emitted = spell_flock::NextEmitted(data.emitted, game_clock::MsPerTurn());
	from = data.lastSpawn;
	fromHeight = data.lastSpawnHeight;
	// the new end of the segment: the hand, its height above the land
	const auto& hand = component.processInfo.handPos;
	data.lastSpawn = spell_flock::ToMapCoords(glm::vec2(hand.x, hand.z));
	data.lastSpawnHeight = hand.y - LandHeight(glm::vec2(hand.x, hand.z));
	return true;
}

/// One animal of the loop: its spawn point S (unjittered, for the destination) and the created point (jittered)
struct Spawn
{
	glm::ivec2 point; ///< S
	float height;
	glm::ivec2 created; ///< S + the jitter
	glm::ivec2 target;  ///< T
};

/// The loop's common checks: the jittered point on the map, a human caster's influence at the spell (the leader's
/// position) and the destination
bool SpawnAllowed(entt::entity spell, Spawn& spawn)
{
	if (!InBoundsMapCoords(spawn.created))
	{
		return false;
	}
	const auto& component = SpellOf(spell);
	if (component.isHumanPlayerCasting && !TheWorld().InInfluence(component.player, component.position))
	{
		return false; // no influence there
	}
	// the destination: the flight direction, fanned out by the animal's side and angle
	const auto& data = DataOf(spell);
	const bool human = component.isHumanPlayerCasting;
	const auto direction = spell_flock::Direction(human, component.processInfo.cameraForward, ToWorld(component.castPos),
	                                              component.processInfo.handPos);
	const auto spawnMetres = spell_flock::ToMetres(spawn.point);
	const float side =
	    spell_flock::Side(human, direction, spawnMetres, glm::vec2(component.castPos.x, component.castPos.z), data.created);
	const float angle = spell_flock::Angle(data.created, side, NumberToCreate(spell));
	const auto rotated = spell_flock::Rotate(direction, angle);
	return spell_flock::Destination(spawn.point, rotated, InfoOf(spell).distanceToTravel, InBoundsMapCoords, spawn.target);
}

/// The interpolation and the jitter of the `created`-th animal
Spawn MakeSpawn(float created, float previousEmitted, float emitted, glm::ivec2 from, float fromHeight, glm::ivec2 to,
                float toHeight)
{
	// (created - prev) / (emit - prev) in double, stored as a float
	const auto f = static_cast<float>((static_cast<double>(created) - static_cast<double>(previousEmitted)) /
	                                  (static_cast<double>(emitted) - static_cast<double>(previousEmitted)));
	Spawn spawn {};
	spawn.point = spell_flock::SpawnPoint(from, to, f);
	spawn.height = spell_flock::EasedHeight(fromHeight, toHeight, f);
	// `created` != 0 always holds after the increment: every animal is jittered, x first
	spawn.created.x = Jitter(spawn.point.x);
	spawn.created.y = Jitter(spawn.point.y);
	return spawn;
}

void TraceAnimal(entt::entity spell, const char* kind, entt::entity animal, const Spawn& spawn, float height, bool leader)
{
	if (!TraceEnabled())
	{
		return;
	}
	const auto s = spell_flock::ToMetres(spawn.created);
	const auto t = spell_flock::ToMetres(spawn.target);
	SPDLOG_LOGGER_INFO(spdlog::get("game"),
	                   "Spell trace: spell {} {} {} #{} entity {} at ({:.1f}, {:.1f}) +{:.1f} m -> ({:.1f}, {:.1f}){}",
	                   static_cast<uint32_t>(spell), kind, DataOf(spell).created, NumberToCreate(spell),
	                   animal == entt::null ? -1 : static_cast<int>(static_cast<uint32_t>(animal)), s.x, s.y, height, t.x, t.y,
	                   leader ? " (leader)" : "");
}

// ---- SpellFlock ----

/// SpellFlock's InitWithPos
int FlockInitWithPos(entt::entity spell, const glm::vec3& position, SpellCastData* castData, const particles::ProcessInfo& info)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto& data = DataOf(spell);
	data = {}; // everything zeroed, as at construction
	// the last spawn point: the hand as MapCoords, its height above the land
	data.lastSpawn = spell_flock::ToMapCoords(glm::vec2(info.handPos.x, info.handPos.z));
	data.lastSpawnHeight = info.handPos.y - LandHeight(glm::vec2(info.handPos.x, info.handPos.z));
	// a new Flock at the cast point, the caster's, its flock distance set to its domain radius
	const auto flockEntity = registry.Create();
	auto& flock = registry.Assign<Flock>(flockEntity);
	flock.creationStamp = ++registry.Context().flockCreationCounter;
	flock.id = k_FlockId;
	flock.player = SpellOf(spell).player;
	flock.domainCentre = ToWorld(position);
	flock.savedDomainCentre = flock.domainCentre;
	flock.domainRadius = k_FlockDomainRadius;
	flock.flockDistance = flock.domainRadius;
	data.flock = flockEntity;
	data.castTurn = CurrentTurn();
	return base::InitWithPos(spell, position, castData, info);
}

/// SpellFlock's Process (the end of both classes' Process)
int FlockProcess(entt::entity spell)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto& component = SpellOf(spell);
	TestShots(DataOf(spell).castTurn); // OPENBLACK_TEST_FLOCK_SHOT
	if (!component.closedDown)
	{
		for (const auto member : std::vector<entt::entity>(spell_objects::Objects(spell)))
		{
			if (!ecs::IsAvailable(member) || !registry.AllOf<Transform>(member))
			{
				continue;
			}
			auto* animal = registry.TryGet<SpellFlockAnimal>(member);
			const auto position = registry.Get<const Transform>(member).position;
			// the first shield it crossed into on the way from its stored point (its 2D radius); a flying bird's stored
			// point stays where it was born, so it is tested on that whole way every turn
			const auto* hit = particles::shields::FindShieldCrossedInto(spell_flock::ShieldTestStart(animal, position),
			                                                            position, ecs::object::GetRadius(member));
			if (hit != nullptr)
			{
				// SpellEvent{4, its position, no movement, 1.0, target = the shield's spell}; costPerShieldCollide
				const particles::SpellEventInfo event {.type = particles::SpellEventInfo::Type::HitSpell,
				                                       .position = position,
				                                       .velocity = glm::vec3(0.0f),
				                                       .strength = 1.0f,
				                                       .checkShields = false,
				                                       .target = particles::shields::SpellOf(*hit)};
				const bool shieldBroke = OpsOf(component.spellClass).spellEvent(spell, event) != 0;
				if (const auto logger = spdlog::get("game"))
				{
					logger->info("Flock animal {} strikes the shield {} at ({:.1f}, {:.1f}, {:.1f}): {}",
					             entt::to_integral(member), entt::to_integral(particles::shields::SpellOf(*hit)), position.x,
					             position.y, position.z,
					             shieldBroke ? "the shield broke, it goes on" : "the shield held, it fades");
				}
				spell_flock::MeetShield(animal, shieldBroke, game_clock::MsPerTurn());
				particles::shields::AddImpactTarget(*hit, position); // a spark on the shield there
			}
		}
	}
	// as a spell with objects: CoreProcess, then each object's turn (for these animals, the fade) and the dead ones
	// removed
	base::CoreProcess(spell);
	bool any = false;
	for (const auto member : std::vector<entt::entity>(spell_objects::Objects(spell)))
	{
		if (!ecs::IsAvailable(member))
		{
			spell_objects::Remove(spell, member); // no longer available: off the list
			continue;
		}
		any = true;
		if (auto* animal = registry.TryGet<SpellFlockAnimal>(member); animal != nullptr)
		{
			// (the wolves' hunt and their end within 30 m are their own MOVE_TO_POS state: ECS/AnimalPredators.cpp
			// SpellWolfMoveToPos, in the animals' turn)
			if (spell_flock::ProcessFade(*animal, game_clock::MsPerTurn()))
			{
				animal_ai::Remove(member); // ToBeDeleted(0) at alpha 0
				continue;
			}
			// colour = round(alpha) << 24 | 0xFFFFFF, and the mesh translucent while that is not 255 (done per game
			// turn: the alpha only changes in the turn)
			// drawn at the tint's alpha, (0xFF a) >> 8, translucent while a is not 255
			const float alpha = std::nearbyint(animal->fade.value);
			animal_ai::SetAlpha(
			    member, argb_colour::TintedOpacity(static_cast<uint8_t>(std::clamp(alpha, 0.0f, spell_flock::k_FullAlpha))));
		}
	}
	int result = any ? 1 : (component.effect != 0 ? 1 : 5);
	if (TraceEnabled() && (CurrentTurn() - DataOf(spell).castTurn) % 10 == 0)
	{
		for (const auto member : spell_objects::Objects(spell))
		{
			if (ecs::IsAvailable(member) && registry.AllOf<Transform, SpellFlockAnimal>(member))
			{
				const auto& p = registry.Get<const Transform>(member).position;
				const auto* brain = registry.TryGet<const AnimalBrain>(member);
				const auto target = brain != nullptr ? brain->target : entt::null;
				const bool hunting = target != entt::null && registry.Valid(target) && registry.AllOf<Transform>(target);
				const auto at = hunting ? registry.Get<const Transform>(target).position : p;
				SPDLOG_LOGGER_INFO(
				    spdlog::get("game"),
				    "Spell trace: spell {} flock member {} at ({:.1f}, {:.1f}, {:.1f}) state {} alpha {:.0f} target {} "
				    "at {:.1f} m speed {}",
				    static_cast<uint32_t>(spell), static_cast<uint32_t>(member), p.x, p.y, p.z,
				    static_cast<int>(animal_ai::TopState(member)), registry.Get<const SpellFlockAnimal>(member).fade.value,
				    hunting ? static_cast<int>(static_cast<uint32_t>(target)) : -1,
				    glm::distance(glm::vec2(p.x, p.z), glm::vec2(at.x, at.z)), brain != nullptr ? brain->speed : 0);
			}
		}
	}
	// the Flock gone: forgotten; else the FLOCK (its domain centre, not the spell) is where its leader is. The spell
	// itself follows the leader only at the start of the class Process
	auto& data = DataOf(spell);
	if (data.flock != entt::null && (!registry.Valid(data.flock) || !registry.AllOf<Flock>(data.flock)))
	{
		data.flock = entt::null;
		return result;
	}
	if (const auto leader = LeaderOf(data.flock); leader != entt::null && registry.AllOf<Transform>(leader))
	{
		registry.Get<Flock>(data.flock).domainCentre = registry.Get<const Transform>(leader).position;
	}
	return result;
}

/// The cost to maintain: the number of objects x costPerEvent + costPerGameTurn
float FlockCostToMaintain(entt::entity spell)
{
	const auto& effect = EffectInfoOf(spell);
	const auto count = static_cast<double>(spell_objects::Objects(spell).size());
	return static_cast<float>(count * static_cast<double>(effect.costPerEvent) + static_cast<double>(effect.costPerGameTurn));
}

/// CloseDown as a spell with objects: CoreCloseDown, then (its objects die on close down) SetDying on every object not
/// already ToBeDeleted: the animals fade
void FlockCloseDown(entt::entity spell)
{
	base::CloseDown(spell);
	auto& registry = Locator::entitiesRegistry::value();
	for (const auto member : spell_objects::Objects(spell))
	{
		if (!ecs::IsAvailable(member))
		{
			continue;
		}
		if (auto* animal = registry.TryGet<SpellFlockAnimal>(member); animal != nullptr)
		{
			spell_flock::StartFade(*animal, game_clock::MsPerTurn());
		}
	}
}

/// ToBeDeleted as a spell with objects (CloseDown first, then the list goes), and the flying class's cast PSys deleted
void FlockToBeDeleted(entt::entity spell)
{
	FlockCloseDown(spell);
	auto& data = DataOf(spell);
	if (data.castEffect != 0)
	{
		Locator::particleSystem::value().Delete(data.castEffect);
		data.castEffect = 0;
	}
	for (const auto member : std::vector<entt::entity>(spell_objects::Objects(spell)))
	{
		spell_objects::Remove(spell, member);
	}
}

// ---- SpellFlockFlying ----

/// The rain effect: 124 + evil
ParticleType FlyingParticleType(entt::entity spell)
{
	return spell_flock::IsEvil(PlayerAlignment(spell), InfoOf(spell).alignmentSwitch) ? ParticleType::FlockFlyingRainEvil
	                                                                                  : ParticleType::FlockFlyingRainGood;
}

/// SpellFlockFlying's InitWithPos
int FlyingInitWithPos(entt::entity spell, const glm::vec3& position, SpellCastData* castData,
                      const particles::ProcessInfo& info)
{
	const int result = FlockInitWithPos(spell, position, castData, info);
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(spell) || !registry.AllOf<Spell>(spell))
	{
		return result;
	}
	const bool evil = spell_flock::IsEvil(PlayerAlignment(spell), InfoOf(spell).alignmentSwitch);
	// this computer's interface casts it: the cast effect (122 + evil) at the cast point, a PSys without a spell
	// (no movement, strength 1.0) owned by the player. It follows the local hand and is stepped
	// every frame.
	if (SpellOf(spell).isMyInterfaceCasting)
	{
		const auto type = evil ? ParticleType::FlockFlyingCastEvil : ParticleType::FlockFlyingCastGood;
		const auto file = particles::ParticleTypeFile(type);
		if (!file.empty())
		{
			auto& data = DataOf(spell);
			// owned by the spell: its draw steps it every frame (spell_flock::StepCastEffects), no turn does
			data.castEffect =
			    Locator::particleSystem::value().StartForSpell(file, ToWorld(position), glm::vec3(0.0f), 1.0f, nullptr, false);
			// drawn by the flying flock's own draw, among the spells'
			Locator::particleSystem::value().SetDrawnBySpell(data.castEffect);
			if (data.castEffect != 0)
			{
				particles::manager::SetPerFrame(data.castEffect);
				if (auto* effect = Locator::particleSystem::value().Find(data.castEffect); effect != nullptr)
				{
					effect->SetPlayer(static_cast<int>(SpellOf(spell).player));
				}
			}
		}
	}
	return result;
}

/// SpellFlockFlying's Process
int FlyingProcess(entt::entity spell)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto& data = DataOf(spell);
	float previousEmitted = 0.0f;
	glm::ivec2 from {0};
	float fromHeight = 0.0f;
	if (!StartSpawnTurn(spell, previousEmitted, from, fromHeight))
	{
		// every animal made: the cast effect closes
		if (data.castEffect != 0)
		{
			Locator::particleSystem::value().CloseDown(data.castEffect);
		}
		return FlockProcess(spell);
	}
	const auto info = InfoOf(spell);
	while (static_cast<float>(data.created) < data.emitted)
	{
		++data.created;
		const auto type = spell_flock::FlyingAnimal(PlayerAlignment(spell), info.alignmentSwitch);
		const auto& animalInfo = Locator::infoConstants::value().animal.at(static_cast<size_t>(type));
		auto spawn = MakeSpawn(static_cast<float>(data.created), previousEmitted, data.emitted, from, fromHeight,
		                       data.lastSpawn, data.lastSpawnHeight);
		if (!SpawnAllowed(spell, spawn))
		{
			continue;
		}
		const float targetAltitude = animalInfo.altitudeNormal; // T's height: the animal's normal altitude
		// a new animal at S: no town, in the flock, age 0
		const auto world = WorldOf(spawn.created, spawn.height);
		const auto animal = animal_ai::CreateAnimal(world, type, data.flock, 0, -1);
		if (animal != entt::null)
		{
			// scale = GetScale() (1) x 2.8 + GameFloatRand(3 - 2.8), the random first
			const float random = GameFloatRand(spell_flock::k_FlyingScaleTop - spell_flock::k_FlyingScale);
			const float scale = 1.0f * spell_flock::k_FlyingScale + random;
			const auto angle = game_math::GetAngleFromXZ(spawn.created, spawn.target);
			PlaceAnimal(animal, world, scale, angle);
			AddAnimal(spell, animal, false, world);
			spell_objects::Add(spell, animal);
			// a new animal: the draw list is rebuilt on the next drawn frame
			ecs::events::Publish(ecs::events::DrawListRebuildRequested {1});
			// every bird (one in every 1) is a target of the rain effect
			Locator::particleSystem::value().AddTarget(SpellOf(spell).effect, animal);
		}
		const auto leader = LeaderOf(data.flock);
		if (leader == entt::null || animal == entt::null)
		{
			TraceAnimal(spell, "SpellFlockFlying", animal, spawn, spawn.height, false);
			continue; // (the original would call through a null animal here; it only happens when no animal was made)
		}
		if (leader == animal)
		{
			LeaderEvent(spell, leader);
			// move to T, then START_WANDER, in SPECIAL_MOVE_TO_POS; the flock follows in formation: FOLLOW_FLOCK, mode 3,
			// then DECIDE_WHAT_TO_DO
			animal_ai::MoveTo(animal, spell_flock::ToMetres(spawn.target), targetAltitude, animal_ai::AnimalState::StartWander);
			animal_ai::SetStateRaw(animal, animal_ai::AnimalState::SpecialMoveToPos);
			if (auto* flock = registry.TryGet<Flock>(data.flock); flock != nullptr)
			{
				flock->followState = static_cast<uint8_t>(animal_ai::AnimalState::FollowFlock);
				flock->followMode = 3;
				flock->afterMove = static_cast<uint8_t>(animal_ai::AnimalState::DecideWhatToDo);
			}
		}
		else
		{
			// move to the leader's destination, then START_WANDER, in SPECIAL_MOVE_TO_POS
			const auto destination = animal_ai::Destination(leader).value_or(glm::vec3(0.0f));
			animal_ai::MoveTo(animal, glm::vec2(destination.x, destination.z), destination.y,
			                  animal_ai::AnimalState::StartWander);
			animal_ai::SetStateRaw(animal, animal_ai::AnimalState::SpecialMoveToPos);
		}
		TraceAnimal(spell, "SpellFlockFlying", animal, spawn, spawn.height, leader == animal);
	}
	return FlockProcess(spell);
}

// ---- SpellFlockGround ----

ParticleType GroundParticleType(entt::entity /*spell*/)
{
	return ParticleType::FlockGroundDust; // 126
}

/// SpellFlockGround's InitWithPos is SpellFlock's
int GroundInitWithPos(entt::entity spell, const glm::vec3& position, SpellCastData* castData,
                      const particles::ProcessInfo& info)
{
	return FlockInitWithPos(spell, position, castData, info);
}

/// A new wolf's run: the corridor, the move goal and the final destination both = the destination, then
/// SetRunToFinalDest (speed = scale x info.speed4 x 1.1, move to the final destination, then SET_DYING), in the spell's
/// turn: the wolf runs from its first turn
void SetupWolf(entt::entity wolf, glm::vec2 start, glm::ivec2 destinationUnits, const map_coords::MapCoords& finalDestination,
               float halfWidth)
{
	const glm::vec2 destination {map_coords::ToMetres(destinationUnits.x), map_coords::ToMetres(destinationUnits.y)};
	auto& registry = Locator::entitiesRegistry::value();
	auto* data = registry.TryGet<SpellFlockAnimal>(wolf);
	auto* brain = animal_ai::detail::BrainOf(wolf);
	if (data == nullptr || brain == nullptr)
	{
		return;
	}
	spell_flock::SetupCorridor(*data, start, destination, halfWidth);
	data->destination = destination;
	data->finalDestination = finalDestination;
	brain->finalDestination = destinationUnits;
	auto& animal = registry.Get<Animal>(wolf);
	animal_ai::detail::Context ctx {wolf, animal, *brain, registry.Get<Transform>(wolf), animal_ai::detail::InfoOf(animal)};
	animal_ai::detail::SetGoalUnits(ctx, destinationUnits);
	animal_ai::detail::SetRunToFinalDest(ctx);
}

/// The leader's destination in whole map units, as a follower copies its goal: its final destination since
/// SetRunToFinalDest, or the prey it chases while it hunts (the followers' corridor then points at it, as in the original)
glm::ivec2 WolfDestination(entt::entity leader)
{
	const auto destination = animal_ai::DestinationUnits(leader).value_or(map_coords::MapCoords {});
	return {destination.x, destination.z};
}

/// The leader's destination in map coordinates, with the altitude its goal holds, as a follower copies it
map_coords::MapCoords WolfFinalDestination(entt::entity leader)
{
	return animal_ai::DestinationUnits(leader).value_or(map_coords::MapCoords {});
}

/// SpellFlockGround's Process
int GroundProcess(entt::entity spell)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto& data = DataOf(spell);
	float previousEmitted = 0.0f;
	glm::ivec2 from {0};
	float fromHeight = 0.0f;
	if (!StartSpawnTurn(spell, previousEmitted, from, fromHeight))
	{
		return FlockProcess(spell);
	}
	const auto info = InfoOf(spell);
	while (static_cast<float>(data.created) < data.emitted)
	{
		++data.created;
		auto spawn = MakeSpawn(static_cast<float>(data.created), previousEmitted, data.emitted, from, fromHeight,
		                       data.lastSpawn, data.lastSpawnHeight);
		if (!SpawnAllowed(spell, spawn))
		{
			continue;
		}
		// on the ground: the created point's height 0, T's 0; a new SpellWolf (GAnimalInfo 22) at S: no town, in the
		// flock, age 0
		const auto world = WorldOf(spawn.created, 0.0f);
		const auto animal = animal_ai::CreateAnimal(world, AnimalInfo::SpellWolf, data.flock, 0,
		                                            static_cast<int32_t>(SpellOf(spell).player)); // owned by the caster
		if (animal == entt::null)
		{
			continue;
		}
		// a spell wolf ignores that age: it is made an adult (info.grownUpAge + 1), and its hunger = info.hunger: it is
		// hungry from birth. The age is set before the brain exists (its birth turn comes from it)
		const auto& wolfInfo = Locator::infoConstants::value().animal.at(static_cast<size_t>(AnimalInfo::SpellWolf));
		registry.Get<Animal>(animal).age = wolfInfo.grownUpAge + 1;
		if (auto* brain = animal_ai::detail::BrainOf(animal); brain != nullptr)
		{
			brain->hunger = static_cast<int16_t>(wolfInfo.hunger);
		}
		// scale = GetScale() x 1.5 + GameFloatRand(2 - 1.5), the random first; the game angle (and the Y rotation) from
		// the jittered point to T, the arc tangent of T - S
		const float random = GameFloatRand(spell_flock::k_GroundScaleTop - spell_flock::k_GroundScale);
		const float scale = 1.0f * spell_flock::k_GroundScale + random;
		const auto angle = game_math::GetAngleFromXZ(spawn.created, spawn.target);
		PlaceAnimal(animal, world, scale, angle);
		AddAnimal(spell, animal, true, world);
		spell_objects::Add(spell, animal);
		// a spot visual at S (MAGIC_OBJECT_CREATED 9, 1.0, no owner): the entry's own life
		Locator::particleSystem::value().StartSpotVisual(spell_flock::k_MagicObjectCreated, world, std::nullopt, entt::null);
		// a new animal: the draw list is rebuilt on the next drawn frame
		ecs::events::Publish(ecs::events::DrawListRebuildRequested {1});
		Locator::particleSystem::value().AddTarget(SpellOf(spell).effect, animal); // every wolf
		const auto leader = LeaderOf(data.flock);
		if (leader != entt::null)
		{
			const auto start = spell_flock::ToMetres(spawn.point); // the unjittered S
			if (leader == animal)
			{
				LeaderEvent(spell, leader);
				// T on the ground: its altitude 0
				SetupWolf(animal, start, glm::ivec2(spawn.target.x, spawn.target.y),
				          {.x = spawn.target.x, .z = spawn.target.y, .altitude = 0.0f}, info.huntingRadius);
			}
			else
			{
				SetupWolf(animal, start, WolfDestination(leader), WolfFinalDestination(leader), info.huntingRadius);
			}
		}
		TraceAnimal(spell, "SpellFlockGround", animal, spawn, 0.0f, leader == animal);
	}
	return FlockProcess(spell);
}

/// SetDying of the flock miracles' animals, instead of the normal one (animal_ai::SetSpeciesDying): the doves, bats
/// and wolves only start the fade (no dying states, no corpse) and return 1
void SpellAnimalSetDying(entt::entity animal)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (auto* data = registry.TryGet<SpellFlockAnimal>(animal); data != nullptr)
	{
		if (TraceEnabled() && data->fade.destination != 0.0f)
		{
			const auto* brain = registry.TryGet<const AnimalBrain>(animal);
			SPDLOG_LOGGER_INFO(spdlog::get("game"), "Spell trace: flock member {} SetDying (state {}, final {})",
			                   static_cast<uint32_t>(animal), brain != nullptr ? brain->topState : 0,
			                   brain != nullptr ? brain->finalState : 0);
		}
		spell_flock::StartFade(*data, game_clock::MsPerTurn());
	}
}

/// While the flock still has animals to make, a human caster's own interface sends its hand every turn, wherever the
/// miracle was cast from and though it is over; then the plain spell's rule
bool FlockNeedsContinualPackets(entt::entity spell, PlayerNames player)
{
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	const auto* data = registry.TryGet<const FlockSpell>(spell);
	const int created = data != nullptr ? data->created : 0;
	const auto& component = SpellOf(spell);
	if (created < NumberToCreate(spell) && component.isHumanPlayerCasting && component.player == player)
	{
		return true;
	}
	return base::NeedsContinualPackets(spell, player);
}

SpellOps CommonOps()
{
	const SpellOps ops {.initWithObject = base::InitWithObject,
	                    .spellEvent = spell_event::SpellEvent,
	                    .costToMaintain = FlockCostToMaintain,
	                    .closeDown = FlockCloseDown, // (not "CloseDown": inside magic:: that is the dispatching one)
	                    .toBeDeleted = FlockToBeDeleted,
	                    .hasEnoughChantsForRecast = base::HasEnoughChantsAndLifeForRecast,
	                    .needsContinualPackets = FlockNeedsContinualPackets};
	return ops;
}
} // namespace

// ---- the flock miracles behind the miracles' service: each class's own step ----

ParticleType FlockMiracle::ParticleTypeOf(entt::entity spell) const
{
	return ::SpellOf(spell).spellClass == SpellClass::FlockGround ? ::GroundParticleType(spell) : ::FlyingParticleType(spell);
}

int FlockMiracle::Start(entt::entity spell, const glm::vec3& position, SpellCastData* castData,
                        const particles::ProcessInfo& info)
{
	return ::SpellOf(spell).spellClass == SpellClass::FlockGround ? ::GroundInitWithPos(spell, position, castData, info)
	                                                              : ::FlyingInitWithPos(spell, position, castData, info);
}

int FlockMiracle::ProcessTurn(entt::entity spell)
{
	return ::SpellOf(spell).spellClass == SpellClass::FlockGround ? ::GroundProcess(spell) : ::FlyingProcess(spell);
}

// ---- the formulas ----

int spell_flock::NumberToCreate(uint32_t numberToCreate, float tribalPower)
{
	// the product stored as a float, then rounded to nearest
	const auto product =
	    static_cast<float>(static_cast<double>(static_cast<float>(numberToCreate)) * static_cast<double>(tribalPower));
	return static_cast<int>(std::nearbyint(product));
}

float spell_flock::NextEmitted(float emitted, uint32_t msPerTurn)
{
	// each step rounded to a float: 12 x 100 = 1200, x 0.001 = 1.2000000477, then the sum
	const float perSecondByMs = k_EmitPerSecond * static_cast<float>(msPerTurn);
	const float perTurn = perSecondByMs * 0.001f;
	return emitted + perTurn;
}

bool spell_flock::IsEvil(float alignment, float alignmentSwitch)
{
	return alignment < alignmentSwitch;
}

AnimalInfo spell_flock::FlyingAnimal(float alignment, float alignmentSwitch)
{
	return IsEvil(alignment, alignmentSwitch) ? AnimalInfo::SpellBat : AnimalInfo::SpellDove;
}

glm::vec2 spell_flock::Direction(bool human, glm::vec3 cameraForward, glm::vec3 castPos, glm::vec3 handPos)
{
	glm::vec2 d = human ? glm::vec2(cameraForward.x, cameraForward.z) : glm::vec2(castPos.x - handPos.x, castPos.z - handPos.z);
	if (d.x * d.x + d.y * d.y < 0.0001f)
	{
		d = glm::vec2(1.0f, 0.0f);
	}
	return d;
}

float spell_flock::Side(bool human, glm::vec2 direction, glm::vec2 spawn, glm::vec2 castPos, int created)
{
	if (human)
	{
		glm::vec2 v = spawn - castPos;
		if (v.x * v.x + v.y * v.y < 0.0001f)
		{
			v = glm::vec2(1.0f, 0.0f);
		}
		// both normalised
		v *= 1.0f / std::sqrt(v.x * v.x + v.y * v.y);
		const glm::vec2 d = direction * (1.0f / std::sqrt(direction.x * direction.x + direction.y * direction.y));
		const float cross = v.y * d.x - v.x * d.y;
		if (cross > 0.1f)
		{
			return 1.0f;
		}
		if (cross < -0.1f)
		{
			return -1.0f;
		}
	}
	return created % 2 == 0 ? 1.0f : -1.0f;
}

float spell_flock::Angle(int created, float side, int numberToCreate)
{
	// variation x created x side stored as a float, then divided by N
	const auto top = static_cast<float>(static_cast<double>(k_AngleVariation) * created * static_cast<double>(side));
	return numberToCreate != 0 ? static_cast<float>(static_cast<double>(top) / numberToCreate) : 0.0f;
}

glm::vec2 spell_flock::Rotate(glm::vec2 d, float angle)
{
	const float c = std::cos(angle);
	const float s = std::sin(angle);
	return {d.x * c - d.y * s, d.x * s + d.y * c};
}

glm::ivec2 spell_flock::DestinationAt(glm::ivec2 spawn, glm::vec2 direction, float distance)
{
	// d x (distance / |d|); the zero vector stays 0
	glm::vec2 d = direction;
	const float length = std::sqrt(d.x * d.x + d.y * d.y);
	if (length != 0.0f)
	{
		d *= distance / length;
	}
	const auto move = [](int32_t coordinate, float delta) {
		// the high word read unsigned (map_coords::CellOf), x 10, + d, / 10, truncated, and the word stored back. All
		// of it in float precision
		const auto cell = map_coords::CellOf(coordinate);
		const auto moved = static_cast<int32_t>((static_cast<float>(cell) * 10.0f + delta) / 10.0f);
		const uint32_t low = static_cast<uint32_t>(coordinate) & 0xFFFFu;
		return static_cast<int32_t>((static_cast<uint32_t>(static_cast<uint16_t>(moved)) << 16) | low);
	};
	return {move(spawn.x, d.x), move(spawn.y, d.y)};
}

int32_t spell_flock::Jittered(int32_t mapCoord, float draw)
{
	// each step a float, as the game's FPU rounds it: the draw less 0.1; the coordinate x 10 (the whole product
	// rounded once), / 65536 into metres, plus the offset; x 65536, / 10, truncated
	const float offset = draw - k_SpawnJitter;
	const auto tens = static_cast<float>(static_cast<double>(mapCoord) * 10.0);
	const float metres = tens * (1.0f / 65536.0f);
	const float moved = metres + offset;
	const float back = moved * 65536.0f / 10.0f;
	return static_cast<int32_t>(back);
}

float spell_flock::EasedHeight(float from, float to, float f)
{
	// (to - from) x f + from, each step a float
	const float rise = to - from;
	const float part = rise * f;
	return part + from;
}

glm::ivec2 spell_flock::SpawnPoint(glm::ivec2 from, glm::ivec2 to, float f)
{
	// (new - old) x f stored as a float, then rounded to nearest
	const auto x = static_cast<float>(static_cast<double>(to.x - from.x) * static_cast<double>(f));
	const auto z = static_cast<float>(static_cast<double>(to.y - from.y) * static_cast<double>(f));
	return {from.x + static_cast<int32_t>(std::nearbyint(x)), from.y + static_cast<int32_t>(std::nearbyint(z))};
}

glm::ivec2 spell_flock::ToMapCoords(glm::vec2 metres)
{
	// x x 6553.6 (a float), truncated
	return {map_coords::ToFixed(metres.x), map_coords::ToFixed(metres.y)};
}

glm::vec2 spell_flock::ToMetres(glm::ivec2 mapCoords)
{
	// x 10 / 65536
	return {map_coords::ToMetres(mapCoords.x), map_coords::ToMetres(mapCoords.y)};
}

void spell_flock::SetupCorridor(SpellFlockAnimal& wolf, glm::vec2 start, glm::vec2 destination, float halfWidth)
{
	// (a, b) = (-(dest.x - start.x), dest.z - start.z); normal = (b, a), normalised when not zero
	float a = -(destination.x - start.x);
	float b = destination.y - start.y;
	if (a * a + b * b < 0.0001f)
	{
		a = 0.0f;
		b = 1.0f;
	}
	else if (b != 0.0f || a != 0.0f)
	{
		const float inverse = 1.0f / std::sqrt(a * a + b * b);
		a *= inverse;
		b *= inverse;
	}
	wolf.normal = glm::vec2(b, a);
	wolf.offset = -(start.x * wolf.normal.x + start.y * wolf.normal.y);
	wolf.halfWidth = halfWidth;
}

bool spell_flock::WolfArrived(const SpellFlockAnimal& wolf, glm::vec2 position)
{
	// the table hypotenuse on the two MapCoords, strictly below 30 m
	return game_math::GetDistanceInMetres(position, wolf.destination) < k_WolfArrive;
}

bool spell_flock::IsPosOnCorridor(const SpellFlockAnimal& wolf, glm::vec2 wolfPosition, glm::vec2 point)
{
	// the distance to the line
	const float across = std::abs(point.y * wolf.normal.y + point.x * wolf.normal.x + wolf.offset);
	if (across > wolf.halfWidth)
	{
		return false;
	}
	// along the corridor (u = (-normal.z, normal.x)) from the wolf's cell corner: the high words read unsigned
	// (map_coords::CellOf) x 10
	const auto coords = ToMapCoords(wolfPosition);
	const glm::vec2 corner(static_cast<float>(map_coords::CellOf(coords.x)) * 10.0f,
	                       static_cast<float>(map_coords::CellOf(coords.y)) * 10.0f);
	const float ux = -wolf.normal.y;
	const float uz = wolf.normal.x;
	const float along = (ux * point.x + uz * point.y) - (ux * corner.x + uz * corner.y);
	return -wolf.halfWidth <= along;
}

glm::vec3 spell_flock::ShieldTestStart(const SpellFlockAnimal* animal, const glm::vec3& position)
{
	return animal != nullptr ? animal->stored : position;
}

void spell_flock::FlightEnded(SpellFlockAnimal& animal, const glm::vec3& position)
{
	animal.stored = position;
}

void spell_flock::TurnStarted(SpellFlockAnimal& animal, const glm::vec3& position)
{
	animal.stored = position;
}

void spell_flock::StartFade(SpellFlockAnimal& animal, uint32_t msPerTurn)
{
	// only while the fade's destination is not 0, the fade to 0 over the turns to die over (20) x the ms per turn x
	// 0.001 s: once started it is never restarted (a second SetDying, the shield or the CloseDown, does nothing)
	if (animal.fade.destination == 0.0f)
	{
		return;
	}
	const float seconds = static_cast<float>(k_TurnsToDieOver * static_cast<int>(msPerTurn)) * 0.001f;
	animal.fade.SetDestinationWithSpeedAndTime(0.0f, 0.0f, seconds);
}

void spell_flock::MeetShield(SpellFlockAnimal* animal, bool shieldBroke, uint32_t msPerTurn)
{
	// the shield held: the animal's SetDying, the fade; when the shield broke (the event answered 1) the animal goes on
	if (!shieldBroke && animal != nullptr)
	{
		StartFade(*animal, msPerTurn);
	}
}

bool spell_flock::ProcessFade(SpellFlockAnimal& animal, uint32_t msPerTurn)
{
	animal.fade.Update(static_cast<float>(msPerTurn) * 0.001f);
	return animal.fade.value == 0.0f;
}

const SpellFlockAnimal* spell_flock::AnimalOf(entt::entity animal)
{
	if (!Locator::entitiesRegistry::has_value())
	{
		return nullptr;
	}
	auto& registry = Locator::entitiesRegistry::value();
	return registry.Valid(animal) ? registry.TryGet<const SpellFlockAnimal>(animal) : nullptr;
}

bool spell_flock::IsOnCorridor(entt::entity wolf, glm::vec2 point)
{
	const auto* data = AnimalOf(wolf);
	if (data == nullptr || !data->wolf)
	{
		return false;
	}
	const auto& position = Locator::entitiesRegistry::value().Get<const Transform>(wolf).position;
	return IsPosOnCorridor(*data, glm::vec2(position.x, position.z), point);
}

void openblack::magic::RegisterFlockSpells()
{
	// both classes' own steps go through the flock miracles (FlockMiracleInterface), which tell the two apart by the
	// spell's class
	auto flocks = CommonOps();
	flocks.initWithPos = [](entt::entity spell, const glm::vec3& position, SpellCastData* castData,
	                        const particles::ProcessInfo& info) { return TheFlocks().Start(spell, position, castData, info); };
	flocks.process = [](entt::entity spell) { return TheFlocks().ProcessTurn(spell); };
	flocks.particleType = [](entt::entity spell) { return TheFlocks().ParticleTypeOf(spell); };
	RegisterOps(SpellClass::FlockFlying, flocks);
	RegisterOps(SpellClass::FlockGround, flocks);

	RegisterFlockSpeciesDying();
}

void openblack::magic::RegisterFlockSpeciesDying()
{
	// the doves, bats (the same SetDying as the doves) and wolves fade instead of dying
	animal_ai::SetSpeciesDying(AnimalInfo::SpellDove, SpellAnimalSetDying);
	animal_ai::SetSpeciesDying(AnimalInfo::SpellBat, SpellAnimalSetDying);
	animal_ai::SetSpeciesDying(AnimalInfo::SpellWolf, SpellAnimalSetDying);
}

void spell_flock::StepCastEffects(uint32_t frameMs)
{
	if (!Locator::entitiesRegistry::has_value() || !Locator::particleSystem::has_value())
	{
		return;
	}
	auto& particles = Locator::particleSystem::value();
	const float handScale = Locator::handSystem::has_value() ? Locator::handSystem::value().GetHandScale() : 1.0f;
	const float seconds = static_cast<float>(CastStepMs(frameMs)) * 0.001f;
	Locator::entitiesRegistry::value().Each<ecs::components::FlockSpell>(
	    [&](entt::entity /*spell*/, ecs::components::FlockSpell& data) {
		    if (data.castEffect == 0)
		    {
			    return;
		    }
		    particles.SetMagnitude(data.castEffect, handScale);
		    if (!particles.ProcessForSpell(data.castEffect, {}, seconds))
		    {
			    data.castEffect = 0;
		    }
	    });
}
