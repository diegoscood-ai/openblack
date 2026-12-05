/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The hand's side of the physics system: what thrown trees, pots and wood do when they hit a store or come to rest
// (their physics impact and end of physics, which the game's physics class hooks call), and the hand's hooks of
// ecs::physics::from_hand

#define LOCATOR_IMPLEMENTATIONS

#include <array>

#include <spdlog/spdlog.h>

#include "Debug/DebugEnv.h"
#include "ECS/AnimalAI.h"
#include "ECS/Components/MagicTree.h"
#include "ECS/Components/Pot.h"
#include "ECS/Components/StoragePit.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Effects/Reactions.h"
#include "ECS/Fire/FireEffect.h"
#include "ECS/HeldApply.h"
#include "ECS/Physics/DynamicsState.h"
#include "ECS/Physics/FromHand.h"
#include "ECS/Physics/Hitter.h"
#include "ECS/Registry.h"
#include "ECS/ResourceStores.h"
#include "ECS/Systems/DynamicsSystemInterface.h"
#include "ECS/ToBeDeleted.h"
#include "ECS/TreeReplant.h"
#include "Hand/HandSoundRules.h"
#include "HandSystem.h"
#include "HandSystemDetail.h"
#include "Locator.h"

using namespace openblack;
using namespace openblack::ecs::components;
using namespace openblack::ecs::systems;
using namespace openblack::ecs::systems::hand_detail;

std::vector<entt::entity> HandSystem::GetThrownObjects() const noexcept
{
	// everything the hand throws is a physics object: there is no other flight
	return {};
}

bool HandSystem::TreeReactToImpact(entt::entity entity, ecs::PhysicsEntry& po)
{
	// a tree or dead tree hitting any store of wood turns into wood (deleted, its resource taken, its ghost left)
	auto& registry = Locator::entitiesRegistry::value();
	const auto* hitBy = ecs::physics::hitter::HitterEntry(Locator::dynamicsSystem::value().GetState().objects, po);
	const bool hitValid = hitBy != nullptr && registry.Valid(hitBy->entity);
	if (!ecs::held_apply::TreeImpactTakes(hitValid,
	                                      hitValid && ecs::resource_stores::IsResourceStore(hitBy->entity, ResourceType::Wood)))
	{
		return true;
	}
	// the store takes the tree's resource with the PhysicsEntry still alive (the store's Supply help trigger reads
	// it), the thrower's interface as `is`
	const auto dropper = ThrowerStatus(po.throwerPlayer);
	// openblack's roots of an uprooted tree go first (they are not part of the original's tree), as DepositInStore
	DropRoots(entity, false);
	// a building without a site already answers no to wood above, so a store that answered yes takes it; the bounce
	// below is only a guard
	if (!ecs::resource_stores::DeleteObjectAndTakeResource(hitBy->entity, entity, dropper))
	{
		return true;
	}
	registry.SetDirty();
	Locator::dynamicsSystem::value().RemoveObject(entity);
	return false;
}

entt::entity HandSystem::TreeEndPhysics(entt::entity entity, ecs::PhysicsEntry& po)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto position = registry.Get<const Transform>(entity).position;
	{
		// LANDED (only a gentle release sets it) on land and with no fire (hot or burning, ECS/Fire) -> planted again
		// (altitude 0, smoke, the forest, SPOT_VISUAL 0x2C, alignment: Replant); otherwise it becomes a DeadTree (the
		// same entity keeps its fire). A forest miracle's tree put down gently only stops where it fell, neither
		// replanted nor dead, and goes back into its map cell with the physics' own end
		const auto end =
		    tree_replant::EndOfFlight((po.flags & ecs::PhysicsEntry::k_Landed) != 0, registry.AllOf<MagicTree>(entity),
		                              IsLand(position), fire::Find(entity) != nullptr);
		switch (end)
		{
		case tree_replant::End::StaysWhereItFell:
			if (auto logger = spdlog::get("game"); logger != nullptr && debug_env::HandTrace())
			{
				SPDLOG_LOGGER_INFO(logger,
				                   "Hand trace: forest miracle tree {} put down gently stays where it fell ({:.1f}, {:.1f})",
				                   entt::to_integral(entity), position.x, position.z);
			}
			break;
		case tree_replant::End::Replanted:
			// the body's player: whoever threw it, or threw what hit it; none otherwise
			Replant(entity, po.throwerPlayer);
			break;
		case tree_replant::End::Dead:
			UpdateRoots(entity, true);
			// the dead tree is the player's who threw it, or threw what hit it, else the neutral player's
			MakeDeadTree(entity, po.body.velocity, false, po.throwerPlayer.value_or(PlayerNames::NEUTRAL));
			break;
		}
		return entity;
	}
}

void HandSystem::TreeMoved(entt::entity entity)
{
	UpdateRoots(entity);
}

void HandSystem::TreeDropSound(entt::entity entity)
{
	// the drop sound (LANDED on land, still a tree after its end of physics): bank InGame, owned by the tree, 3D, not
	// tracked, sample 83 G_PlantTree_01 + tick count % 3, at the tree's point
	audio::PlayOptions options;
	options.sample = {audio::Bank(audio::SfxBank::InGame), hand_sounds::PlantTreeSample(audio::TickCount())};
	options.owner = audio::Owner::Thing(entity);
	options.is3D = true;
	options.track = false;
	options.position = Locator::entitiesRegistry::value().Get<const Transform>(entity).position;
	audio::PlaySoundEffect(options);
}

bool HandSystem::PotReactToImpact(entt::entity entity, ecs::PhysicsEntry& po, const ecs::ImpactInfo& impact)
{
	// a thrown pot or pile that hits a store of its type, or a pot of its type, goes into it (the delivery, the
	// thrower's interface as `is`); else nothing happens to it
	const auto hit = impact.hitBy;
	const auto facts = ecs::held_apply::FactsFor(entity, hit);
	if (!ecs::held_apply::PotImpactTakes(ecs::IsAvailable(hit), ecs::IsAvailable(entity), facts))
	{
		return true;
	}
	if (!ecs::resource_stores::DeleteObjectAndTakeResource(hit, entity, ThrowerStatus(po.throwerPlayer)))
	{
		return true;
	}
	Locator::dynamicsSystem::value().RemoveObject(entity);
	return false;
}

ecs::pot_resource::Dropper HandSystem::ThrowerStatus(std::optional<PlayerNames> throwerPlayer) const
{
	if (!throwerPlayer.has_value())
	{
		return {};
	}
	const auto own = InterfaceStatus();
	return *throwerPlayer == own.player ? own : pot_resource::DropperOf(throwerPlayer);
}

entt::entity HandSystem::PotEndPhysics(entt::entity entity, std::optional<PlayerNames> throwerPlayer)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto position = registry.Get<const Transform>(entity).position;
	if (HandPotBecomesPile(PotInfoOf(entity), IsLand(position)))
	{
		// a hand pot out of the water first raises its own reaction where it lands, then becomes a pile
		// (AddResourceToPos), and as it goes the reactions it started go with it, after the pile's own
		ecs::animal_ai::SetupPotReaction(entity);
		const auto* pot = registry.TryGet<const Pot>(entity);
		const bool reacting = pot != nullptr && pot->reactionStarted;
		PutDownHandPot(entity, ThrowerStatus(throwerPlayer));
		if (reacting)
		{
			ecs::effects::reactions::RemoveAllReactionsInitiatedByObject(entity);
		}
		return registry.Valid(entity) ? entity : entt::entity {entt::null};
	}
	return entity;
}

void HandSystem::RegisterPhysicsHandlers() noexcept
{
	ecs::physics::from_hand::HandHooks hooks;
	hooks.putDownHandPot = [this](entt::entity entity, std::optional<PlayerNames> throwerPlayer) {
		// let go gently by the local hand, its pieces are seen put down first (the original's StartMultiPutdown, for
		// the local interface's status only)
		if (throwerPlayer == InterfaceStatus().player)
		{
			StartPutdownPieces(entity);
		}
		PutDownHandPot(entity);
	};
	// every pot class: the original's InitialisePhysicsFromHand is every pot's own
	hooks.isPot = [](entt::entity entity) { return Locator::entitiesRegistry::value().AllOf<Pot>(entity); };
	ecs::physics::from_hand::SetHandHooks(std::move(hooks));
	Locator::dynamicsSystem::value().LoadConstants();
}
