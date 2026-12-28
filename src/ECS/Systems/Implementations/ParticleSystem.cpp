/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "ParticleSystem.h"

#include <cstdint>

#include <algorithm>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>

#include "Audio/Services/SpellSounds.h"
#include "ECS/Systems/DebugHooksInterface.h"
#include "ECS/Systems/TimeSystemInterface.h"
#include "ECS/Town/TownBelief.h"
#include "GameClock.h"
#include "Locator.h"
#include "Magic/Gestures/GestureShapes.h"
#include "Particles/Creators/LightMap.h"
#include "Particles/Creators/Mist.h"
#include "Particles/ParticleDrawFrame.h"
#include "Particles/ParticleEffect.h"
#include "Particles/ParticleTypes.h"
#include "Particles/Rules/ExplodeObject.h"
#include "Particles/Rules/Shield.h"
#include "Particles/Rules/SurfRevol.h"
#include "Particles/Utility.h"
#include "Particles/VolumeGlow.h"
#include "Profiler.h"
#include "Resources/Loaders.h"

using namespace openblack;
using namespace openblack::ecs::systems;

namespace
{
[[nodiscard]] game_random::particles::NetGameType ToNetGameType(bool synced)
{
	return synced ? game_random::particles::NetGameType::Synced : game_random::particles::NetGameType::Local;
}
} // namespace

ParticleSystem::EffectId ParticleSystem::Start(std::string_view file, glm::vec3 origin, float magnitude, bool synced)
{
	return particles::manager::Start(std::string(file), origin, magnitude, ToNetGameType(synced));
}

ParticleSystem::EffectId ParticleSystem::Start(ParticleType type, glm::vec3 origin, float magnitude, bool synced)
{
	const auto file = particles::ParticleTypeFile(type);
	return file.empty() ? k_NoEffect : Start(file, origin, magnitude, synced);
}

ParticleSystem::EffectId ParticleSystem::StartForSpell(std::string_view file, glm::vec3 origin, glm::vec3 direction,
                                                       float magnitude, particles::SpellSink* sink, bool synced)
{
	return particles::manager::StartForSpell(std::string(file), origin, direction, magnitude, sink, ToNetGameType(synced));
}

bool ParticleSystem::ProcessForSpell(EffectId id, const particles::ProcessInfo& info, float seconds)
{
	return particles::manager::ProcessForSpell(id, info, seconds);
}

entt::entity ParticleSystem::StartSpotVisual(SpotVisualType type, glm::vec3 position, std::optional<int> turns,
                                             entt::entity owner, float magnitude)
{
	return particles::manager::StartSpotVisual(static_cast<int>(type), position, turns, owner, magnitude);
}

void ParticleSystem::SetPlayer(EffectId id, int player)
{
	if (auto* effect = particles::manager::Find(id); effect != nullptr)
	{
		effect->SetPlayer(player);
	}
}

const particles::ShieldSphere* ParticleSystem::FindShield(glm::vec3 point, float margin) const
{
	return particles::shields::FindShieldContainingPoint(point, margin);
}

size_t ParticleSystem::GetSoundCount() const
{
	return audio::spell_sounds::Count();
}

void ParticleSystem::AddTarget(EffectId id, entt::entity target)
{
	if (auto* effect = particles::manager::Find(id); effect != nullptr)
	{
		effect->AddTarget(target);
	}
}

void ParticleSystem::AddTargetPosition(EffectId id, glm::vec3 position)
{
	if (auto* effect = particles::manager::Find(id); effect != nullptr)
	{
		effect->AddTargetPoint(position);
	}
}

void ParticleSystem::AddPlasma(EffectId id, const particles::PlasmaCommand& command)
{
	if (auto* effect = particles::manager::Find(id); effect != nullptr)
	{
		effect->AddPlasma(command);
	}
}

void ParticleSystem::StartMultiPickup(ParticleType type)
{
	particles::utility::StartPickup(type);
}

void ParticleSystem::StopMultiPickup()
{
	particles::utility::StopPickup();
}

void ParticleSystem::StartMultiPutdown(ParticleType type, float lifeSeconds)
{
	particles::utility::StartPutdown(type, lifeSeconds);
}

void ParticleSystem::AddSpotVisualTarget(entt::entity visual, glm::vec3 position)
{
	if (visual == entt::null)
	{
		return;
	}
	const auto container = std::ranges::find(_state.containers, visual, &particles::manager::Container::object);
	if (container != _state.containers.end())
	{
		AddTargetPosition(container->effect, position);
	}
}

void ParticleSystem::AddSpotVisualPlasma(entt::entity visual, const particles::PlasmaCommand& command)
{
	if (visual == entt::null)
	{
		return;
	}
	const auto container = std::ranges::find(_state.containers, visual, &particles::manager::Container::object);
	if (container != _state.containers.end())
	{
		AddPlasma(container->effect, command);
	}
}

void ParticleSystem::AddSpotVisualTargetObject(entt::entity visual, entt::entity target)
{
	if (visual == entt::null)
	{
		return;
	}
	const auto container = std::ranges::find(_state.containers, visual, &particles::manager::Container::object);
	if (container != _state.containers.end())
	{
		AddTarget(container->effect, target);
	}
}

void ParticleSystem::SetSpotVisualPlayer(entt::entity visual, int player)
{
	if (visual == entt::null)
	{
		return;
	}
	const auto container = std::ranges::find(_state.containers, visual, &particles::manager::Container::object);
	if (container != _state.containers.end())
	{
		SetPlayer(container->effect, player);
	}
}

void ParticleSystem::SetSpotVisualStrength(entt::entity visual, float strength)
{
	if (visual == entt::null)
	{
		return;
	}
	const auto container = std::ranges::find(_state.containers, visual, &particles::manager::Container::object);
	if (container != _state.containers.end())
	{
		container->strength = strength;
	}
}

std::optional<float> ParticleSystem::GetSpotVisualStrength(entt::entity visual) const
{
	if (visual == entt::null)
	{
		return std::nullopt;
	}
	const auto container = std::ranges::find(_state.containers, visual, &particles::manager::Container::object);
	if (container == _state.containers.end())
	{
		return std::nullopt;
	}
	return container->strength;
}

bool ParticleSystem::SetSpotVisualMagnitude(entt::entity visual, float magnitude)
{
	if (visual == entt::null)
	{
		return false;
	}
	const auto container = std::ranges::find(_state.containers, visual, &particles::manager::Container::object);
	if (container == _state.containers.end())
	{
		return false;
	}
	if (auto* effect = particles::manager::Find(container->effect); effect != nullptr)
	{
		effect->SetMagnitude(magnitude);
	}
	return true;
}

void ParticleSystem::AddBeliefSprite(const particles::BeliefSprite& sprite)
{
	ecs::town_belief::QueueBeliefSprite(sprite.position, sprite.amount, sprite.colour);
}

void ParticleSystem::AddHandManaPathSpark(const particles::mana_path::Spark& spark)
{
	particles::utility::AddHandManaPathSpark(spark);
}

void ParticleSystem::AddGestureTrail(std::shared_ptr<particles::GestureTrail> trail)
{
	if (trail != nullptr)
	{
		// moved out only when nobody else holds it
		_state.pendingGestures.push_back(trail.use_count() == 1 ? std::move(*trail) : *trail);
	}
}

void ParticleSystem::UpdateFrame(float gameSeconds, const HandFrame& hand)
{
	for (const auto& sheet : LightSheets())
	{
		sheet->Update(gameSeconds);
	}
	particles::utility::Update(gameSeconds, hand.position, hand.size, glm::distance(hand.cameraPosition, hand.position));
}

std::vector<std::shared_ptr<particles::LightSheet>> ParticleSystem::LightSheets()
{
	std::erase_if(_state.lightSheets, [](const auto& sheet) { return sheet.expired(); });
	std::vector<std::shared_ptr<particles::LightSheet>> sheets;
	sheets.reserve(_state.lightSheets.size());
	for (const auto& sheet : _state.lightSheets)
	{
		sheets.push_back(sheet.lock());
	}
	return sheets;
}

void ParticleSystem::AddOwnedLightSheet(const std::shared_ptr<particles::LightSheet>& sheet)
{
	std::erase_if(_state.ownedLightSheets, [](const auto& owned) { return owned.expired(); });
	_state.ownedLightSheets.push_back(sheet);
}

std::vector<std::shared_ptr<particles::LightSheet>> ParticleSystem::StandingSheets() const
{
	std::vector<std::shared_ptr<particles::LightSheet>> sheets;
	sheets.reserve(_state.lightSheets.size() + _state.ownedLightSheets.size());
	for (const auto& sheet : _state.lightSheets)
	{
		if (auto standing = sheet.lock())
		{
			sheets.push_back(std::move(standing));
		}
	}
	for (const auto& sheet : _state.ownedLightSheets)
	{
		if (auto standing = sheet.lock())
		{
			sheets.push_back(std::move(standing));
		}
	}
	return sheets;
}

namespace
{
/// What a frame's effects drew: the sorted ones' things, and the items of the queued ones and of those drawn after the
/// hand by their creator's kind; one effect for each distinct sorted effect, each queued or hand effect and each sheet
/// of light
ParticleSystemInterface::DrawStats CountDrawn(const particles::draw::Frame& frame)
{
	ParticleSystemInterface::DrawStats stats {
	    .sprites = frame.sorted.sprites.size(),
	    .chains = frame.sorted.chains.size(),
	    .meshes = frame.sorted.meshes.size(),
	    .mists = frame.sorted.mists.size(),
	    .lightStamps = static_cast<size_t>(particles::light_map_atoms::LastStamped()),
	    .effects = frame.queued.size() + frame.hand.size() + frame.lightSheets.size(),
	};
	std::vector<uint32_t> sorted;
	for (const auto* list :
	     {&frame.sorted.sprites, &frame.sorted.meshes, &frame.sorted.mists, &frame.sorted.surfaces, &frame.sorted.others})
	{
		for (const auto& atom : *list)
		{
			sorted.push_back(atom.effect);
		}
	}
	for (const auto& chain : frame.sorted.chains)
	{
		sorted.push_back(chain.effect);
	}
	std::ranges::sort(sorted);
	stats.effects += static_cast<size_t>(std::distance(sorted.begin(), std::unique(sorted.begin(), sorted.end())));
	for (const auto* groups : {&frame.queued, &frame.hand})
	{
		for (const auto& group : *groups)
		{
			stats.chains += group.chains.size();
			for (const auto& item : group.items)
			{
				if (item.chain >= 0 || item.atom.creator == nullptr)
				{
					continue;
				}
				if (dynamic_cast<const particles::MistCreator*>(item.atom.creator) != nullptr)
				{
					++stats.mists;
				}
				else if (item.atom.creator->kind == particles::Creator::Kind::Sprite)
				{
					++stats.sprites;
				}
				else if (item.atom.creator->kind == particles::Creator::Kind::Mesh)
				{
					++stats.meshes;
				}
			}
		}
	}
	return stats;
}
} // namespace

void ParticleSystem::CollectDrawFrame(float turnFraction, particles::draw::Frame& frame, bool inTemple) const
{
	frame.Clear();
	// (debug, OPENBLACK_PROFILE) each part's time, summed over the frame, when a profiler is there
	auto* profiler = Locator::profiler::has_value() ? &Locator::profiler::value() : nullptr;
	std::optional<Profiler::Stage> part;
	const auto timePart = [profiler, &part](std::optional<Profiler::Stage> next) {
		if (profiler == nullptr)
		{
			return;
		}
		if (part.has_value())
		{
			profiler->EndSummed(*part);
		}
		part = next;
		if (part.has_value())
		{
			profiler->BeginSummed(*part);
		}
	};
	// the frame's camera origin and hand, as the draw's copy of them has them, at the frame's share of the turn, and
	// the temple's effects or the world's
	auto inputs = particles::manager::LiveInputs();
	inputs.turnFraction = turnFraction;
	inputs.inTemple = inTemple;
	// the draw's order: the Sorted pieces (the exploded pieces' block), then the effects by path, the surfaces, the Queued
	// and Immediate pieces
	timePart(Profiler::Stage::PreParticlesPieces);
	particles::mesh_pieces::Build(frame.sortedPieces, particles::DrawPath::Sorted, inputs);
	timePart(Profiler::Stage::PreParticlesSorted);
	frame.sorted = particles::manager::CollectSorted(inputs);
	timePart(Profiler::Stage::PreParticlesQueued);
	frame.queued = particles::manager::CollectQueued(inputs);
	timePart(Profiler::Stage::PreParticlesHand);
	frame.hand = particles::manager::HandEffects(inputs);
	timePart(Profiler::Stage::PreParticlesSurfaces);
	frame.surfaces = particles::surf_revol::Collect(inputs);
	timePart(Profiler::Stage::PreParticlesPieces);
	particles::mesh_pieces::Build(frame.orderedPieces, particles::DrawPath::Queued, inputs);
	particles::mesh_pieces::Build(frame.orderedPieces, particles::DrawPath::Immediate, inputs);
	// the sheets of light (the recognised gestures'), each built once a frame here
	particles::draw::AddLightSheets(frame, StandingSheets());
	// the chains keep their joints as this frame draws them, for a save: only on a frame that draws the world's effects,
	// which the game does in its world sequence mode alone (not inside the citadel nor in the falling spell video; under
	// the full screen film no frame is collected)
	const bool world = !Locator::time::has_value() || game_clock::SequenceMode() == game_clock::k_SequenceModeNone;
	timePart(Profiler::Stage::PreParticlesJoints);
	if (!inTemple && world)
	{
		particles::manager::KeepDrawnJoints(inputs);
	}
	// the glowing shells over objects' models (a worthy artefact's aura), their textures slid on by the game's time at
	// the frame's share of the turn; none while the debug bar hides them
	timePart(Profiler::Stage::PreParticlesShells);
	const bool shellsHidden =
	    Locator::debugHooks::has_value() && Locator::debugHooks::value().Get<particles::draw::ShellDebug>().hidden;
	if (!shellsHidden)
	{
		const uint32_t turn = Locator::time::has_value() ? Locator::time::value().GetTurn() : 0;
		particles::draw::AddShells(frame, particles::volume_glow::GameMilliseconds(turn, turnFraction));
	}
	timePart(std::nullopt);
	_drawStats = CountDrawn(frame);
	for (const auto& shell : frame.shells)
	{
		_drawStats.glowing.push_back(shell.object);
	}
}

std::vector<ParticleSystem::EffectInfo> ParticleSystem::GetEffects() const
{
	// the turns left of each spot visual's effect
	std::unordered_map<uint32_t, int> turnsLeft;
	for (const auto& container : _state.containers)
	{
		turnsLeft.try_emplace(container.effect, container.turns);
	}
	std::vector<EffectInfo> result;
	for (const auto& [id, running] : _state.effects)
	{
		const auto& effect = *running.effect;
		std::optional<float> secondsLeft;
		if (const auto turns = turnsLeft.find(id); turns != turnsLeft.end() && turns->second >= 0)
		{
			secondsLeft = static_cast<float>(turns->second) * game_clock::k_TurnSeconds;
		}
		result.push_back({
		    .id = id,
		    .file = effect.GetFile().name,
		    .origin = effect.GetOrigin(),
		    .age = effect.GetAge(),
		    .atoms = effect.AtomCount(),
		    .collections = effect.CollectionCount(),
		    .handDrawn = effect.HandDrawnAtomCount(),
		    .closing = effect.Closing(),
		    .ownedBySpell = running.ownedBySpell,
		    .path = running.path,
		    .targets = effect.GetTargets().size() + effect.TargetPointCount(),
		    .secondsLeft = secondsLeft,
		    .unportedClasses = effect.UnportedClasses(),
		});
	}
	return result;
}

std::vector<std::string> ParticleSystem::GetFileNames() const
{
	return resources::ParticleFileNames();
}
