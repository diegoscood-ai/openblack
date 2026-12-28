/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ParticleManager.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>

#include <algorithm>
#include <array>
#include <chrono>
#include <deque>
#include <functional>
#include <iterator>
#include <list>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include <spdlog/spdlog.h>

#include "3D/LandIslandInterface.h"
#include "3D/MapCoords.h"
#include "Audio/Services/SpellSounds.h"
#include "Camera/Camera.h"
#include "Common/ChunkedCollect.h"
#include "Common/WorkerPool.h"
#include "Common/WorkerPools.h"
#include "Debug/TraceLog.h"
#include "ECS/Components/ParticleContainer.h"
#include "ECS/Components/Transform.h"
#include "ECS/Registry.h"
#include "ECS/ScriptHighlight.h"
#include "ECS/Systems/DebugHooksInterface.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "ECS/Systems/ParticleSystemInterface.h"
#include "ECS/Systems/WorldEffectsInterface.h"
#include "ECS/ToBeDeleted.h"
#include "ECS/Town/TownBelief.h"
#include "GameClock.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "Particles/CollectPoolCost.h"
#include "Particles/Creators/Mist.h"
#include "Particles/ParticleManagerState.h"
#include "Particles/PlayerSymbol.h"
#include "Profiler.h"
#include "TownBelief.h"

using namespace openblack;
using namespace openblack::particles;

namespace
{
/// The spot visual info (info.dat DETAIL_SPOT_VISUAL) -> PARTICLE_TYPE -> spell file, and the default life in turns.
/// Empty: no spell file (the effect is drawn by other code or not at all).
struct SpotVisual
{
	std::string_view file;
	int life;
};
constexpr std::array<SpotVisual, 50> k_SpotVisuals = {{
    {"", 0},                            // 0 NONE
    {"", 100},                          // 1 APPLY_SPELL_EFFECT
    {"SF_GripLandscape", 100},          // 2 GRIP_LANDSCAPE
    {"", 100},                          // 3 SUCEED_CAST
    {"SF_FailedApply", 100},            // 4 FAIL_CAST
    {"", 200},                          // 5 FIREWORK_SINGLE
    {"SF_FireWorks", 200},              // 6 FIREWORKS
    {"SF_FireWorks", 200},              // 7 FIREWORKS_PU1
    {"SF_FireWorks", 200},              // 8 FIREWORKS_PU2
    {"SF_MagicObjectCreated", 100},     // 9 MAGIC_OBJECT_CREATED
    {"SF_CreatureTarget", 100},         // 10 COMMAND_SUCCEED
    {"SF_MagicObjectCreated", 100},     // 11 COMMAND_FAIL
    {"SF_CreatureTarget", -1},          // 12 CREATURE_TARGET
    {"SF_SimpleBeamCreatureCast", -1},  // 13 CREATURE_CAST_VISUAL
    {"SF_TeleportVillager", 30},        // 14 VILLAGER_TELEPORT
    {"", 30},                           // 15 FIRE_FX
    {"", 30},                           // 16 FIRE_FX_ON_OBJECT
    {"SF_VolFX", 30},                   // 17 MAGIC_FX
    {"SF_VolFXArtifact", -1},           // 18 MAGIC_FX_ON_OBJECT
    {"SF_VolFXCitadel", -1},            // 19 MAGIC_FX_ON_CITADEL
    {"SF_SimpleBeam", 30},              // 20 MAGIC_BEAM
    {"SF_SimpleBeamCitadel", -1},       // 21 MAGIC_BEAM_ON_CITADEL
    {"SF_Steam", 30},                   // 22 STEAM
    {"SF_Smoke", 30},                   // 23 SMOKE
    {"", 30},                           // 24 DUST
    {"SF_Bonfire", 30},                 // 25 BONFIRE
    {"SF_EvilSmoke", 30},               // 26 EVIL_SMOKE
    {"SF_MagicObjectCreated2", 30},     // 27 OBJECT_APPEAR
    {"", 30},                           // 28 OBJECT_DISAPPEAR
    {"SF_SmokeExplode", 30},            // 29 BANG
    {"", 30},                           // 30 SING_STONES_GLOW
    {"SF_PlayerIconFountain", 60},      // 31 PLAYER_ICON_FOUNTAIN
    {"SF_BeamExplosionCitadel", -1},    // 32 EXPLOSION_CITADEL
    {"SF_HealChakra", 60},              // 33 HEAL_FX
    {"SF_HighlightOnObject", -1},       // 34 HIGHLIGHT_ON_OBJECT
    {"SF_LightningSingleStrike", 40},   // 35 LIGHTNING_STRIKE
    {"SF_BeamExplosionFX", 60},         // 36 BEAM_EXPLOSION_FX
    {"SF_Butterflies", 200},            // 37 BUTTERFLIES
    {"SF_ButterfliesOnObject", 200},    // 38 BUTTERFLIES_ON_OBJECT
    {"SF_Flies", 200},                  // 39 FLIES
    {"SF_FliesOnObject", 200},          // 40 FLIES_ON_OBJECT
    {"SF_SimpleBeamCreatureSwap", 200}, // 41 MAGIC_BEAM_CREATURE_SWAP
    {"SF_Flash", 50},                   // 42 FLASH
    {"SF_TickerTape", 100},             // 43 TICKER_TAPE
    {"SF_ForestCreated", 50},           // 44 FOREST_CREATED
    {"SF_SingingStonesHeal", 100},      // 45 SINGING_STONES_HEAL
    {"SF_SparklesFromObject", 100},     // 46 PILEFOOD_SPEEDUP
    {"SF_SeeThisBeam", 100},            // 47 SEE_THIS_BEAM
    {"", 100},                          // 48 SEE_THIS_BEAM2
    {"", 100},                          // 49 TEST
}};
/// The entries whose TargetOwnerObject is set in info.dat (HEAL_FX, HIGHLIGHT_ON_OBJECT, BUTTERFLIES_ON_OBJECT,
/// FLIES_ON_OBJECT, PILEFOOD_SPEEDUP), read when there is no info block
constexpr std::array<int, 5> k_OwnerTargetSpotVisuals = {33, 34, 38, 40, 46};

using manager::Container;
using manager::EffectList;
using manager::Running;

/// The particle system's state (Locator::particleSystem)
manager::State& ManagerState()
{
	return Locator::particleSystem::value().GetState();
}

/// OPENBLACK_PSYS_TRACE's turn count, in the debug hooks' store (Locator::debugHooks)
struct ManagerDebugHooks
{
	uint32_t turn {0};
};

ManagerDebugHooks& ManagerDebugHooksData()
{
	if (!Locator::debugHooks::has_value())
	{
		std::fputs("psys manager: no debug hooks in the locator (Locator::debugHooks)\n", stderr);
		std::abort();
	}
	return Locator::debugHooks::value().Get<ManagerDebugHooks>();
}
} // namespace

uint32_t manager::Start(const std::string& file, glm::vec3 origin, float magnitude, game_random::particles::NetGameType type)
{
	return Start(File::Load(file), origin, magnitude, type);
}

uint32_t manager::Start(std::shared_ptr<const File> data, glm::vec3 origin, float magnitude,
                        game_random::particles::NetGameType type)
{
	if (!data)
	{
		return 0;
	}
	const uint32_t id = ManagerState().nextId++;
	ManagerState().effects[id].effect = std::make_unique<Effect>(std::move(data), origin, magnitude, type);
	return id;
}

uint32_t manager::StartForSpell(const std::string& file, glm::vec3 origin, glm::vec3 direction, float magnitude,
                                SpellSink* sink, game_random::particles::NetGameType type)
{
	const uint32_t id = Start(file, origin, magnitude, type);
	if (id == 0)
	{
		return 0;
	}
	auto& running = ManagerState().effects[id];
	running.ownedBySpell = true;
	running.effect->SetDirection(direction);
	running.effect->SetSink(sink);
	return id;
}

namespace
{
/// (debug) OPENBLACK_PSYS_TRACE: an effect a spell or the hand steps itself, each step while some of its atoms are drawn
/// away from their place (from the hand, as their offset decays), and once more on the step where the last of them is
/// back at its place while the effect still runs; the per-turn trace above does not see these effects
void TraceSpellStep(uint32_t id, const Effect& effect, const char* how)
{
	static const bool trace = std::getenv("OPENBLACK_PSYS_TRACE") != nullptr;
	if (!debug_env::TraceLogs(trace))
	{
		return;
	}
	// the effects that had atoms drawn away at their last traced step
	static std::unordered_map<uint32_t, size_t> drawnAway;
	const auto handDrawn = effect.HandDrawnAtomCount();
	const auto last = drawnAway.find(id);
	if (handDrawn == 0 && last == drawnAway.end())
	{
		return;
	}
	SPDLOG_LOGGER_INFO(spdlog::get("game"), "PSys trace: {} effect {} {} age {:.2f} atoms {} hand-drawn {}{}", how, id,
	                   effect.GetFile().name, effect.GetAge(), effect.AtomCount(), handDrawn,
	                   handDrawn == 0 ? " (every atom back at its place)" : "");
	if (handDrawn == 0)
	{
		drawnAway.erase(last);
	}
	else
	{
		drawnAway[id] = handDrawn;
	}
}
} // namespace

bool manager::ProcessForSpell(uint32_t id, const ProcessInfo& info, float dt)
{
	const auto it = ManagerState().effects.find(id);
	if (it == ManagerState().effects.end())
	{
		return false;
	}
	auto& effect = *it->second.effect;
	effect.SetProcessInfo(info);
	// paused from the debug window: still running, not stepped
	if (ManagerState().paused)
	{
		return true;
	}
	effect.Process(dt);
	TraceSpellStep(id, effect, "spell");
	if (effect.Finished() || (effect.Closing() && effect.DeleteOnCloseDown()))
	{
		ManagerState().effects.erase(it);
		return false;
	}
	return true;
}

bool manager::ProcessByFrame(uint32_t id, float dt)
{
	const auto it = ManagerState().effects.find(id);
	if (it == ManagerState().effects.end())
	{
		return false;
	}
	it->second.ownedBySpell = true;
	it->second.perFrame = true;
	// paused from the debug window: still running, not stepped
	if (ManagerState().paused)
	{
		return true;
	}
	auto& effect = *it->second.effect;
	effect.Process(dt);
	TraceSpellStep(id, effect, "frame");
	if (effect.Finished() || (effect.Closing() && effect.DeleteOnCloseDown()))
	{
		ManagerState().effects.erase(it);
		return false;
	}
	return true;
}

void manager::Delete(uint32_t id)
{
	ManagerState().effects.erase(id);
}

void manager::SetPerFrame(uint32_t id)
{
	if (const auto it = ManagerState().effects.find(id); it != ManagerState().effects.end())
	{
		it->second.perFrame = true;
	}
}

void manager::SetDrawn(uint32_t id, bool drawn)
{
	if (const auto it = ManagerState().effects.find(id); it != ManagerState().effects.end())
	{
		it->second.drawn = drawn;
	}
}

void manager::SetInTemple(uint32_t id)
{
	if (const auto it = ManagerState().effects.find(id); it != ManagerState().effects.end())
	{
		it->second.inTemple = true;
	}
}

void manager::SetDrawnBySpell(uint32_t id)
{
	if (const auto it = ManagerState().effects.find(id); it != ManagerState().effects.end())
	{
		it->second.drawnBySpell = true;
	}
}

bool manager::DrawnBySpell(uint32_t id)
{
	const auto it = ManagerState().effects.find(id);
	return it != ManagerState().effects.end() && it->second.drawnBySpell;
}

void manager::SetDrawPath(uint32_t id, DrawPath path)
{
	if (const auto it = ManagerState().effects.find(id); it != ManagerState().effects.end())
	{
		it->second.path = path;
	}
}

manager::DrawPath manager::GetDrawPath(uint32_t id)
{
	const auto it = ManagerState().effects.find(id);
	return it == ManagerState().effects.end() ? DrawPath::Sorted : it->second.path;
}

void manager::SetDrawOffset(uint32_t id, glm::vec3 offset)
{
	if (const auto it = ManagerState().effects.find(id); it != ManagerState().effects.end())
	{
		it->second.drawOffset = offset;
	}
}

manager::DrawPath manager::SpotVisualDrawPath(uint32_t singleZSort)
{
	// SingleZSort == 1: the whole effect as one Z object
	return singleZSort == 1 ? DrawPath::Queued : DrawPath::Sorted;
}

Effect* manager::Find(uint32_t id)
{
	const auto it = ManagerState().effects.find(id);
	return it == ManagerState().effects.end() ? nullptr : it->second.effect.get();
}

uint32_t manager::IdOf(const Effect* effect)
{
	for (const auto& [id, running] : ManagerState().effects)
	{
		if (running.effect.get() == effect)
		{
			return id;
		}
	}
	return 0;
}

void manager::CloseDown(uint32_t id)
{
	if (const auto it = ManagerState().effects.find(id); it != ManagerState().effects.end())
	{
		it->second.effect->CloseDown();
	}
}

void manager::SetProcessInfo(uint32_t id, const ProcessInfo& info)
{
	if (const auto it = ManagerState().effects.find(id); it != ManagerState().effects.end())
	{
		it->second.effect->SetProcessInfo(info);
	}
}

void manager::SetMagnitude(uint32_t id, float magnitude)
{
	if (const auto it = ManagerState().effects.find(id); it != ManagerState().effects.end())
	{
		it->second.effect->SetMagnitude(magnitude);
	}
}

void manager::SetOrigin(uint32_t id, glm::vec3 origin)
{
	if (const auto it = ManagerState().effects.find(id); it != ManagerState().effects.end())
	{
		it->second.effect->SetOrigin(origin);
	}
}

entt::entity manager::StartSpotVisual(int spotVisual, glm::vec3 position, std::optional<int> turns, entt::entity owner,
                                      float magnitude)
{
	// the turns go straight to the container. Each Process: < 0 forever, else decremented and closed when <= 0, so 0
	// closes it at its first Process (not the entry's life)
	if (turns.has_value() && *turns < 0)
	{
		turns = -1;
	}
	if (spotVisual < 0 || spotVisual >= static_cast<int>(k_SpotVisuals.size()))
	{
		return entt::null;
	}
	const auto& info = k_SpotVisuals[static_cast<size_t>(spotVisual)];
	if (info.file.empty())
	{
		SPDLOG_LOGGER_DEBUG(spdlog::get("game"), "PSys: spot visual {} has no spell file", spotVisual);
		return entt::null;
	}
	// a synced effect (NET_GAME_TYPE 1), at the point of the map coordinates the container keeps
	const auto coords = map_coords::FromWorld(position);
	const uint32_t id = manager::Start(std::string(info.file), map_coords::ToWorld(coords), magnitude,
	                                   game_random::particles::NetGameType::Synced);
	if (id == 0)
	{
		return entt::null;
	}
	// the container draws its effect by the entry's SingleZSort.
	// (inferred) without the info block, 1: every entry of info.dat that has a spell file has SingleZSort 1
	const auto* entry = Locator::infoConstants::has_value()
	                        ? &Locator::infoConstants::value().spotVisual.at(static_cast<size_t>(spotVisual))
	                        : nullptr;
	const uint32_t singleZSort = entry != nullptr ? entry->singleZSort : 1u;
	manager::SetDrawPath(id, manager::SpotVisualDrawPath(singleZSort));
	// an entry with TargetOwnerObject gives its effect the owner as a target once the effect is made, as the original's
	// container does; without the info block, the entries info.dat flags
	const bool flagged = std::ranges::find(k_OwnerTargetSpotVisuals, spotVisual) != k_OwnerTargetSpotVisuals.end();
	const bool targetsOwner = entry != nullptr ? entry->targetOwnerObject != 0 : flagged;
	if (owner != entt::null && targetsOwner)
	{
		if (auto* effect = manager::Find(id); effect != nullptr)
		{
			effect->AddTarget(owner);
		}
	}
	auto& registry = Locator::entitiesRegistry::value();
	const auto object = registry.Create();
	registry.Assign<ecs::components::Transform>(object, position, glm::mat3(1.0f), glm::vec3(1.0f));
	registry.AssignState<ecs::components::ParticleContainer>(object);
	const int life = turns.value_or(info.life);
	ManagerState().effects[id].inContainer = true;
	ManagerState().containers.push_front({id, object, owner, life, owner != entt::null, coords, position});
	if (entry != nullptr)
	{
		ManagerState().containers.front().particleType = entry->particleType;
	}
	SPDLOG_LOGGER_INFO(spdlog::get("game"), "PSys: spot visual {} ({}) at ({:.1f}, {:.1f}, {:.1f}) for {} turns", spotVisual,
	                   info.file, position.x, position.y, position.z, life);
	return object;
}

uint32_t manager::Adopt(std::unique_ptr<Effect> effect)
{
	if (effect == nullptr)
	{
		return 0;
	}
	const uint32_t id = ManagerState().nextId++;
	ManagerState().effects[id].effect = std::move(effect);
	return id;
}

uint32_t manager::AdoptForSpell(std::unique_ptr<Effect> effect, SpellSink* sink)
{
	const auto id = Adopt(std::move(effect));
	if (id != 0)
	{
		auto& running = ManagerState().effects[id];
		running.ownedBySpell = true;
		running.effect->SetSink(sink);
	}
	return id;
}

entt::entity manager::RestoreContainer(uint32_t effect, const map_coords::MapCoords& coords, entt::entity owner, bool hadOwner,
                                       int turns, float strength, ParticleType particleType, uint32_t singleZSort)
{
	const auto found = ManagerState().effects.find(effect);
	if (found == ManagerState().effects.end() || found->second.effect == nullptr)
	{
		return entt::null;
	}
	found->second.inContainer = true;
	found->second.path = manager::SpotVisualDrawPath(singleZSort);
	const auto position = map_coords::ToWorld(coords);
	auto& registry = Locator::entitiesRegistry::value();
	const auto object = registry.Create();
	registry.Assign<ecs::components::Transform>(object, position, glm::mat3(1.0f), glm::vec3(1.0f));
	registry.AssignState<ecs::components::ParticleContainer>(object);
	ManagerState().containers.push_front({effect, object, owner, turns, hadOwner, coords, position});
	ManagerState().containers.front().strength = strength;
	ManagerState().containers.front().particleType = particleType;
	return object;
}

void manager::CloseSpotVisual(entt::entity object)
{
	// the container's effect closes down on the next turn, as when a script deletes it (ProcessTurn)
	auto& registry = Locator::entitiesRegistry::value();
	if (object != entt::null && registry.Valid(object))
	{
		registry.Destroy(object);
	}
}

void manager::CloseDownSpotVisual(entt::entity object)
{
	// only the effect closes: the container stays, so its turn still places the effect, and goes once the effect is done
	if (object == entt::null)
	{
		return;
	}
	const auto& containers = ManagerState().containers;
	if (const auto it = std::ranges::find(containers, object, &Container::object); it != containers.end())
	{
		manager::CloseDown(it->effect);
	}
}

void manager::DeleteSpotVisual(entt::entity object)
{
	if (object == entt::null)
	{
		return;
	}
	auto& containers = ManagerState().containers;
	const auto it = std::ranges::find(containers, object, &Container::object);
	if (it == containers.end())
	{
		return;
	}
	// the effect goes with it, at once
	ManagerState().effects.erase(it->effect);
	containers.erase(it);
	if (auto& registry = Locator::entitiesRegistry::value(); registry.Valid(object))
	{
		registry.Destroy(object);
	}
}

void manager::StepPlayerSymbols(float milliseconds)
{
	const std::function<void(const Collection&)> step = [&](const Collection& collection) {
		for (const auto& atom : collection.atoms)
		{
			if (atom->playerSymbol != nullptr)
			{
				player_symbol::Step(*atom->playerSymbol, milliseconds);
			}
			for (const auto& sub : atom->subCollections)
			{
				step(*sub);
			}
		}
	};
	for (const auto& [id, running] : ManagerState().effects)
	{
		if (!running.drawn || running.effect == nullptr)
		{
			continue;
		}
		for (const auto& root : running.effect->GetRoots())
		{
			step(*root);
		}
	}
}

void manager::StepDrawOffsets(uint32_t frameMs)
{
	for (auto& [id, running] : ManagerState().effects)
	{
		if (running.effect != nullptr)
		{
			running.effect->StepDecayingOffsets(frameMs);
		}
	}
}

void manager::ProcessTurn(float turnSeconds)
{
	// paused from the debug window: nothing counts down or steps
	if (ManagerState().paused)
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	static const bool trace = std::getenv("OPENBLACK_PSYS_TRACE") != nullptr;
	// the turn count is only read by the trace
	const uint32_t turn = trace ? ++ManagerDebugHooksData().turn : 0;
	// an effect is deleted when finished, or at once on close-down with DeleteOnCloseDown
	const auto step = [turnSeconds, turn](uint32_t id, Effect& effect) {
		effect.Process(turnSeconds);
		// (debug) every 20 turns, and every turn while some of its atoms are drawn away from their place (from the hand,
		// as their offset decays)
		if (debug_env::TraceLogs(trace && (turn % 20 == 0 || effect.HandDrawnAtomCount() > 0)))
		{
			SPDLOG_LOGGER_INFO(spdlog::get("game"), "PSys trace: effect {} {} age {:.1f} atoms {} hand-drawn {} closing {}", id,
			                   effect.GetFile().name, effect.GetAge(), effect.AtomCount(), effect.HandDrawnAtomCount(),
			                   effect.Closing());
		}
		return effect.Finished() || (effect.Closing() && effect.DeleteOnCloseDown());
	};
	// the containers from the head (the newest), the next taken first; each closes its effect when its owner has gone
	// or its turns are over, sets its origin and steps it; a finished effect deletes the container with it
	for (auto it = ManagerState().containers.begin(); it != ManagerState().containers.end();)
	{
		const auto effect = ManagerState().effects.find(it->effect);
		if (effect == ManagerState().effects.end())
		{
			if (registry.Valid(it->object))
			{
				registry.Destroy(it->object);
			}
			it = ManagerState().containers.erase(it);
			continue;
		}
		const bool ownerGone = it->hadOwner && !ecs::IsAvailable(it->owner);
		const bool deleted = !registry.Valid(it->object);
		if (ownerGone || deleted)
		{
			effect->second.effect->CloseDown();
		}
		else if (it->turns >= 0 && --it->turns <= 0)
		{
			effect->second.effect->CloseDown();
		}
		// the effect at the container's own map coordinates, the y read from the land again; the owner is only tested
		// for its availability above. Nothing moves the coordinates, so the effect does not follow its owner
		if (!deleted)
		{
			if (const auto* transform = registry.TryGet<const ecs::components::Transform>(it->object);
			    transform != nullptr && transform->position != it->placed)
			{
				it->coords = map_coords::FromWorld(transform->position); // the container was moved (SetPos)
				it->placed = transform->position;
			}
			effect->second.effect->SetOrigin(map_coords::ToWorld(it->coords));
		}
		// the container's strength is the only value it gives its effect; every other one is zero
		effect->second.effect->SetProcessInfo({.power = it->strength});
		if (step(effect->first, *effect->second.effect))
		{
			ManagerState().effects.erase(effect);
			if (registry.Valid(it->object))
			{
				registry.Destroy(it->object);
			}
			it = ManagerState().containers.erase(it);
			continue;
		}
		++it;
	}
	// The effects of no container and no spell (the spell dispensers', the flying flock's cast, a test effect): stepped
	// here once a turn, newest first. (pending) the original steps those two when their owner draws, with the frame's
	// ms
	for (auto it = ManagerState().effects.begin(); it != ManagerState().effects.end();)
	{
		if (it->second.ownedBySpell || it->second.inContainer)
		{
			++it;
			continue;
		}
		if (step(it->first, *it->second.effect))
		{
			it = ManagerState().effects.erase(it);
			continue;
		}
		++it;
	}
}

void manager::RunDebugHooks()
{
	// OPENBLACK_TEST_PSYS="SF_Name,x,z[,height[,magnitude[,seconds]]]": that spell file at (x, ground + height, z);
	// seconds > 0 closes it down after that long
	if (ManagerState().debugDone || !Locator::terrainSystem::has_value())
	{
		return;
	}
	ManagerState().debugDone = true;
	const char* test = std::getenv("OPENBLACK_TEST_PSYS");
	if (test == nullptr)
	{
		return;
	}
	std::array<char, 64> name = {};
	float x = 0.0f, z = 0.0f, height = 0.0f, magnitude = 1.0f, seconds = -1.0f;
	if (std::sscanf(test, "%63[^,],%f,%f,%f,%f,%f", name.data(), &x, &z, &height, &magnitude, &seconds) >= 3)
	{
		const float ground = Locator::terrainSystem::value().GetHeightAt(glm::vec2(x, z));
		const auto id = Start(name.data(), glm::vec3(x, ground + height, z), magnitude);
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "PSys test: {} at ({}, {}, {}) -> effect {}", name.data(), x, ground + height,
		                   z, id);
		if (id != 0 && seconds > 0.0f)
		{
			auto& registry = Locator::entitiesRegistry::value();
			const auto object = registry.Create();
			registry.Assign<ecs::components::Transform>(object, glm::vec3(x, ground + height, z), glm::mat3(1.0f),
			                                            glm::vec3(1.0f));
			registry.AssignState<ecs::components::ParticleContainer>(object);
			ManagerState().effects[id].inContainer = true;
			ManagerState().containers.push_front({id, object, entt::null, game_clock::TicksForSeconds(seconds), false});
		}
	}
}

void manager::Clear()
{
	ManagerState().effects.clear();
	ManagerState().containers.clear();
	ManagerState().lightSheets.clear();
	ManagerState().ownedLightSheets.clear();
	ManagerState().debugDone = false;
	town_belief::Clear();
	// the towns' queue of belief sprites, as the particles' clear empties it
	ecs::town_belief::ClearBeliefSprites();
	audio::spell_sounds::Clear();
}

namespace
{
std::vector<manager::DrawableSource>& DrawableSources()
{
	return ManagerState().drawableSources;
}

// An effect's draw offset (SetDrawOffset) on what a collect gives for it: each atom and joint takes the offset times
// its atom's draw weight (Atom::drawWeight, 1 unless a rule says otherwise). The collects only call these for an effect
// with an offset, so the others' positions are left exactly as they were

void ShiftAtom(Effect::DrawAtom& drawn, glm::vec3 offset)
{
	drawn.position += offset * (drawn.atom != nullptr ? drawn.atom->drawWeight : 1.0f);
}

void ShiftAtoms(std::span<Effect::DrawAtom> atoms, glm::vec3 offset)
{
	for (auto& atom : atoms)
	{
		ShiftAtom(atom, offset);
	}
}

void ShiftChains(std::span<Effect::DrawChain> chains, glm::vec3 offset)
{
	for (auto& chain : chains)
	{
		ShiftAtoms(chain.joints, offset);
	}
}

/// A chain's item is its joint n / 2, which moves with the chain
void ShiftItems(std::span<Effect::OrderedItem> items, glm::vec3 offset)
{
	for (auto& item : items)
	{
		ShiftAtom(item.atom, offset);
	}
}

[[nodiscard]] bool HasDrawOffset(const manager::Running& running)
{
	return running.drawOffset != glm::vec3(0.0f);
}
} // namespace

manager::FrameInputs manager::LiveInputs()
{
	FrameInputs inputs;
	inputs.turnFraction = game_clock::TurnFraction();
	if (Locator::camera::has_value())
	{
		inputs.camera = Locator::camera::value().GetOrigin();
	}
	if (Locator::handSystem::has_value())
	{
		inputs.hand = glm::vec3(Locator::handSystem::value().GetHandMatrix()[3]);
	}
	return inputs;
}

std::vector<manager::Drawable> manager::CollectOf(Creator::Kind kind, bool (*accepts)(const Creator*),
                                                  const FrameInputs& inputs)
{
	assert(kind != Creator::Kind::Sprite);
	// Collect's walk, each effect making only the atoms taken; the sources' drawables keep only theirs
	const float t = inputs.turnFraction;
	std::vector<Drawable> result;
	for (const auto& [id, running] : ManagerState().effects)
	{
		if (!running.drawn || running.inTemple != inputs.inTemple)
		{
			continue;
		}
		Drawable drawable {running.effect->GetOrigin(), {}, running.perFrame ? 1.0f : t, running.path, id};
		running.effect->Collect(drawable.t, drawable.atoms, kind, &inputs.hand, accepts);
		if (HasDrawOffset(running))
		{
			ShiftAtoms(drawable.atoms, running.drawOffset);
		}
		if (!drawable.atoms.empty())
		{
			result.push_back(std::move(drawable));
		}
	}
	std::vector<Drawable> sources;
	for (const auto source : DrawableSources())
	{
		source(sources);
	}
	for (auto& drawable : sources)
	{
		std::erase_if(drawable.atoms, [accepts](const Effect::DrawAtom& atom) { return !accepts(atom.creator); });
		if (!drawable.atoms.empty())
		{
			result.push_back(std::move(drawable));
		}
	}
	return result;
}

std::vector<manager::Drawable> manager::Collect(Creator::Kind kind, const FrameInputs& inputs)
{
	// the fraction of the game turn the effects are drawn at
	const float t = inputs.turnFraction;
	std::vector<Drawable> result;
	for (const auto& [id, running] : ManagerState().effects)
	{
		if (!running.drawn || running.inTemple != inputs.inTemple)
		{
			continue;
		}
		Drawable drawable {running.effect->GetOrigin(), {}, running.perFrame ? 1.0f : t, running.path, id};
		running.effect->Collect(drawable.t, drawable.atoms, kind, &inputs.hand);
		if (HasDrawOffset(running))
		{
			ShiftAtoms(drawable.atoms, running.drawOffset);
		}
		if (!drawable.atoms.empty())
		{
			result.push_back(std::move(drawable));
		}
	}
	if (kind == Creator::Kind::Sprite && inputs.camera.has_value() && Locator::entitiesRegistry::has_value())
	{
		town_belief::Collect(*inputs.camera, result);
	}
	for (const auto source : DrawableSources())
	{
		source(result);
	}
	return result;
}

bool manager::AnyCollected(Creator::Kind kind, bool (*accepts)(const Creator*), const FrameInputs& inputs)
{
	const auto anyIn = [accepts](const std::vector<Drawable>& drawables) {
		return std::ranges::any_of(drawables, [accepts](const Drawable& drawable) {
			return std::ranges::any_of(drawable.atoms,
			                           [accepts](const Effect::DrawAtom& atom) { return accepts(atom.creator); });
		});
	};
	if (kind == Creator::Kind::Sprite)
	{
		return anyIn(Collect(kind, inputs));
	}
	// Collect's effects, with its tests (the draw offset moves atoms, it adds none)
	const float t = inputs.turnFraction;
	for (const auto& [id, running] : ManagerState().effects)
	{
		if (running.drawn && running.inTemple == inputs.inTemple &&
		    running.effect->AnyCollected(running.perFrame ? 1.0f : t, kind, accepts))
		{
			return true;
		}
	}
	std::vector<Drawable> sources;
	for (const auto source : DrawableSources())
	{
		source(sources);
	}
	return anyIn(sources);
}

std::vector<Effect::DrawChain> manager::CollectChains(const FrameInputs& inputs)
{
	// the fraction of the game turn the effects are drawn at
	const float t = inputs.turnFraction;
	std::vector<Effect::DrawChain> result;
	for (const auto& [id, running] : ManagerState().effects)
	{
		if (!running.drawn || running.inTemple != inputs.inTemple)
		{
			continue;
		}
		const size_t first = result.size();
		running.effect->CollectChains(running.perFrame ? 1.0f : t, result, &inputs.hand);
		for (size_t i = first; i < result.size(); ++i)
		{
			result[i].path = running.path;
			result[i].effect = id;
			if (HasDrawOffset(running))
			{
				ShiftAtoms(result[i].joints, running.drawOffset);
			}
		}
	}
	return result;
}

void manager::KeepDrawnJoints(const FrameInputs& inputs)
{
	// the effects CollectChains draws, each at its own fraction of the turn
	for (const auto& [id, running] : ManagerState().effects)
	{
		if (running.drawn && running.inTemple == inputs.inTemple && running.effect != nullptr)
		{
			running.effect->KeepDrawnJoints(running.perFrame ? 1.0f : inputs.turnFraction, &inputs.hand);
		}
	}
}

namespace
{
/// (openblack engine) The worker pool the frame's effects are collected on, kept with the world's effects
/// (Locator::worldEffects): made once, on the threads every pool shares; none without that store (a test), which
/// collects them in one pass
struct CollectPoolState
{
	std::unique_ptr<WorkerPool> pool;
};

WorkerPool* CollectPool()
{
	if (!Locator::worldEffects::has_value())
	{
		return nullptr;
	}
	auto& state = Locator::worldEffects::value().Get<CollectPoolState>();
	if (state.pool == nullptr)
	{
		state.pool = MakeWorkerPool();
	}
	return state.pool.get();
}

/// The effects a collect walks, in the list's order: each one's collect reads only its own effect and writes only its
/// own slot, so they are worked out on the pool in chunks of k_EffectsAChunk and read back in that order
constexpr size_t k_EffectsAChunk = 8;

/// (debug, OPENBLACK_PROFILE) a collect's work: the effects it walks and their atoms, `ordered` for the ordered walks,
/// else the showers' (Profiler::CountParticleWork)
void CountWork(size_t effects, uint64_t atoms, bool ordered)
{
	if (Locator::profiler::has_value() && Locator::profiler::value().Counting())
	{
		Locator::profiler::value().CountParticleWork(ordered, effects, atoms);
	}
}

/// The atoms of the effects a collect walks
template <typename Picked>
[[nodiscard]] uint64_t AtomsOf(const Picked& picked)
{
	uint64_t atoms = 0;
	for (const auto* entry : picked)
	{
		atoms += entry->second.effect->AtomCount();
	}
	return atoms;
}

template <typename Visit>
void ForEachEffect(size_t count, uint64_t atoms, const collect_pool::Cost& cost, Visit&& visit)
{
	auto* pool = count > k_EffectsAChunk ? CollectPool() : nullptr;
	if (pool != nullptr && !collect_pool::WorthPooling(atoms, pool->GetLaneCount(), cost))
	{
		pool = nullptr;
	}
	chunked::ForEachInChunks(count, k_EffectsAChunk, pool, std::forward<Visit>(visit));
}
} // namespace

void manager::QueueShowers(const FrameInputs& inputs)
{
	if (!inputs.camera.has_value())
	{
		return;
	}
	// each drawn effect's showers collected on the pool into its own list, then queued in the effects' order
	std::vector<const std::remove_reference_t<decltype(*ManagerState().effects.begin())>*> picked;
	for (const auto& entry : ManagerState().effects)
	{
		if (entry.second.drawn && entry.second.inTemple == inputs.inTemple)
		{
			picked.push_back(&entry);
		}
	}
	const auto showerAtoms = AtomsOf(picked);
	CountWork(picked.size(), showerAtoms, false);
	std::vector<std::vector<Effect::DrawShower>> showers(picked.size());
	ForEachEffect(picked.size(), showerAtoms, collect_pool::k_ShowersCost, [&](size_t i) {
		const auto& running = picked[i]->second;
		running.effect->CollectShowers(running.perFrame ? 1.0f : inputs.turnFraction, showers[i]);
	});
	for (size_t i = 0; i < picked.size(); ++i)
	{
		const auto& running = picked[i]->second;
		for (const auto& drawn : showers[i])
		{
			ecs::script_highlight::QueueShower(drawn.shower, drawn.alpha, running.path == DrawPath::Sorted,
			                                   running.effect->GetOrigin(), *inputs.camera);
		}
	}
}

void manager::AddDrawableSource(DrawableSource source)
{
	// once each: a source added again is not collected twice
	if (std::ranges::find(DrawableSources(), source) == DrawableSources().end())
	{
		DrawableSources().push_back(source);
	}
}

namespace
{
/// The town belief and the DrawableSources, as Collect appends them to the sprites
std::vector<manager::Drawable> CollectSources(const manager::FrameInputs& inputs)
{
	std::vector<manager::Drawable> result;
	if (inputs.camera.has_value() && Locator::entitiesRegistry::has_value())
	{
		town_belief::Collect(*inputs.camera, result);
	}
	for (const auto source : DrawableSources())
	{
		source(result);
	}
	return result;
}

/// The ordered walk (Effect::CollectOrdered) of every effect of one path, each effect's walk on the pool and the
/// effects kept in the list's order
std::vector<manager::OrderedEffect> CollectOrderedOf(manager::DrawPath path, const manager::FrameInputs& inputs)
{
	// the fraction of the game turn the effects are drawn at
	const float t = inputs.turnFraction;
	std::vector<const std::remove_reference_t<decltype(*ManagerState().effects.begin())>*> picked;
	for (const auto& entry : ManagerState().effects)
	{
		const auto& running = entry.second;
		if (running.drawn && running.inTemple == inputs.inTemple && running.path == path)
		{
			picked.push_back(&entry);
		}
	}
	const auto orderedAtoms = AtomsOf(picked);
	CountWork(picked.size(), orderedAtoms, true);
	std::vector<std::optional<manager::OrderedEffect>> slots(picked.size());
	ForEachEffect(picked.size(), orderedAtoms, collect_pool::k_OrderedCost, [&](size_t i) {
		const auto& [id, running] = *picked[i];
		manager::OrderedEffect effect {id, path, running.effect->GetOrigin(), running.perFrame ? 1.0f : t,
		                               {}, {},   running.drawnBySpell};
		running.effect->CollectOrdered(effect.t, effect.items, effect.chains, &inputs.hand);
		if (HasDrawOffset(running))
		{
			ShiftItems(effect.items, running.drawOffset);
			ShiftChains(effect.chains, running.drawOffset);
		}
		for (auto& chain : effect.chains)
		{
			chain.path = path;
			chain.effect = id;
		}
		if (!effect.items.empty())
		{
			slots[i] = std::move(effect);
		}
	});
	std::vector<manager::OrderedEffect> result;
	for (auto& slot : slots)
	{
		if (slot.has_value())
		{
			result.push_back(std::move(*slot));
		}
	}
	return result;
}
} // namespace

manager::SortedList manager::SortedListOf(Creator::Kind kind, bool mist, std::string_view className)
{
	if (kind == Creator::Kind::Sprite)
	{
		return SortedList::Sprites;
	}
	if (kind == Creator::Kind::Mesh)
	{
		return SortedList::Meshes;
	}
	if (kind == Creator::Kind::MeshPiece)
	{
		return SortedList::AtOnceOnly;
	}
	if (mist)
	{
		return SortedList::Mists;
	}
	return className == "ZR_SurfRevol" ? SortedList::Surfaces : SortedList::Others;
}

bool manager::DrawnAtOnce(Creator::Kind kind, std::string_view className)
{
	return kind == Creator::Kind::MeshPiece || className == "ZR_SurfRevol";
}

manager::SortedFrame manager::CollectSorted(const FrameInputs& inputs)
{
	// the fraction of the game turn the effects are drawn at
	const float t = inputs.turnFraction;
	SortedFrame frame;
	// every Z object's place in the walk, whatever list it goes in
	uint32_t walk = 0;
	// whether the effect being walked is drawn by its spell
	bool bySpell = false;
	const auto add = [&frame, &walk, &bySpell](const Effect::DrawAtom& atom, uint32_t effect, float drawT) {
		const auto* creator = atom.creator;
		if (atom.objectGlow.has_value())
		{
			frame.shells.push_back({atom.position, atom, effect, drawT, walk++, bySpell});
			return;
		}
		if (atom.atom != nullptr && DrawnAtOnce(creator->kind, creator->className))
		{
			frame.atOnce.push_back(atom.atom);
		}
		const auto list = SortedListOf(creator->kind, dynamic_cast<const MistCreator*>(creator) != nullptr, creator->className);
		if (list == SortedList::AtOnceOnly)
		{
			return;
		}
		if (list == SortedList::Sprites)
		{
			// the sprite's position is the atom's, raised by the height x the size x 0.5 with CentreAtBase; the size is
			// the scale, at least 0.0001, the height the stretch
			glm::vec3 key = atom.position;
			if (creator->centreAtBase)
			{
				key.y += atom.stretch * std::max(atom.scale, 1e-4f) * 0.5f;
			}
			frame.sprites.push_back({key, atom, effect, drawT, walk++, bySpell});
		}
		else if (list == SortedList::Meshes)
		{
			frame.meshes.push_back({atom.position, atom, effect, drawT, walk++, bySpell});
		}
		else if (list == SortedList::Mists)
		{
			frame.mists.push_back({atom.position, atom, effect, drawT, walk++, bySpell});
		}
		else if (list == SortedList::Surfaces)
		{
			frame.surfaces.push_back({atom.position, atom, effect, drawT});
		}
		else
		{
			frame.others.push_back({atom.position, atom, effect, drawT});
		}
	};
	for (const auto& [id, running] : ManagerState().effects)
	{
		if (!running.drawn || running.inTemple != inputs.inTemple || running.path != DrawPath::Sorted)
		{
			continue;
		}
		const float drawT = running.perFrame ? 1.0f : t;
		bySpell = running.drawnBySpell;
		std::vector<Effect::OrderedItem> items;
		std::vector<Effect::DrawChain> chains;
		running.effect->CollectOrdered(drawT, items, chains, &inputs.hand);
		if (HasDrawOffset(running))
		{
			// before the keys are taken, so that each Z object is sorted where it is drawn
			ShiftItems(items, running.drawOffset);
			ShiftChains(chains, running.drawOffset);
		}
		for (const auto& item : items)
		{
			if (item.chain >= 0)
			{
				// the joint n / 2 (the item's atom, Effect::CollectOrdered)
				auto& chain = chains[static_cast<size_t>(item.chain)];
				chain.path = DrawPath::Sorted;
				chain.effect = id;
				frame.chains.push_back({item.atom.position, std::move(chain), id, drawT, walk++, bySpell});
				continue;
			}
			add(item.atom, id, drawT);
		}
	}
	bySpell = false;
	for (const auto& drawable : CollectSources(inputs))
	{
		if (drawable.path != DrawPath::Sorted)
		{
			continue;
		}
		for (const auto& atom : drawable.atoms)
		{
			add(atom, drawable.effect, drawable.t);
		}
	}
	return frame;
}

std::vector<manager::OrderedEffect> manager::CollectQueued(const FrameInputs& inputs)
{
	auto result = CollectOrderedOf(DrawPath::Queued, inputs);
	for (auto& drawable : CollectSources(inputs))
	{
		if (drawable.path != DrawPath::Queued || drawable.atoms.empty())
		{
			continue;
		}
		OrderedEffect effect {drawable.effect, DrawPath::Queued, drawable.origin, drawable.t, {}, {}};
		for (auto& atom : drawable.atoms)
		{
			effect.items.push_back({atom, -1});
		}
		result.push_back(std::move(effect));
	}
	return result;
}

std::vector<manager::OrderedEffect> manager::HandEffects(const FrameInputs& inputs)
{
	return CollectOrderedOf(DrawPath::Immediate, inputs);
}
