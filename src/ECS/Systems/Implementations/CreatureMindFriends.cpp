/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The joint actions of two creatures: the asker asks the other creature to be its partner, gives it orders, and makes
// its mind stand still or go free; the joint action stops for both when either creature stops what it does.

#define LOCATOR_IMPLEMENTATIONS

#include <algorithm>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include <spdlog/spdlog.h>

#include "3D/LandIslandInterface.h"
#include "3D/MapCoords.h"
#include "Common/GameDistance.h"
#include "Creature/CreatureFriendship.h"
#include "Creature/CreatureHelp.h"
#include "Creature/CreatureKiss.h"
#include "Creature/CreatureLearning.h"
#include "Creature/CreatureMindModel.h"
#include "Creature/CreatureMindTables.h"
#include "Creature/CreatureMorph.h"
#include "Creature/CreaturePlanner.h"
#include "Creature/CreatureReactionRules.h"
#include "Creature/CreatureSize.h"
#include "CreatureMindSystem.h"
#include "CreatureMindSystemDetail.h"
#include "CreatureReactions.h"
#include "ECS/Components/AtHome.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureFight.h"
#include "ECS/Components/CreatureLeash.h"
#include "ECS/Components/CreatureMind.h"
#include "ECS/Components/CreatureObjectAction.h"
#include "ECS/Components/CreaturePartner.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/FireImmunity.h"
#include "ECS/Components/Fixed.h"
#include "ECS/Components/LandscapeVortex.h"
#include "ECS/Components/ScriptHighlight.h"
#include "ECS/Components/TeleportStone.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Villager.h"
#include "ECS/CreatureExplorationLand.h"
#include "ECS/CreaturePose.h"
#include "ECS/MapCells.h"
#include "ECS/ObjectFlags.h"
#include "ECS/ObjectMetrics.h"
#include "ECS/Registry.h"
#include "ECS/RegistryContext.h"
#include "ECS/ScriptHeld.h"
#include "ECS/ScriptTypes.h"
#include "ECS/Systems/CreatureAnimationSystemInterface.h"
#include "ECS/Systems/CreatureHelpSystemInterface.h"
#include "ECS/Town/TownQueries.h"
#include "Locator.h"
#include "ObjectMeasures.h"

using namespace openblack;
using namespace openblack::ecs::systems;
using namespace openblack::ecs::components;
using creature_desires::Desire;
namespace land = openblack::ecs::creature_exploration_land;

namespace
{
/// The action of the plan that a partner carries out the orders of the asker in
constexpr std::string_view k_ObeyCreatureAction = "ObeyCreature";
/// The priority of the plan of a partner that obeys the asker, in the planner's units
constexpr float k_ObeyPriority = 1.0f * creature_planner::k_PriorityScale;

/// The agenda of a creature, and whether it has steps left
bool AgendaRunning(const CreatureMindState& mind)
{
	return mind.idle.step < mind.idle.agenda.size();
}

void Note(CreaturePartner& link, const CreatureMindState& mind)
{
	link.agenda = mind.idle.serial;
	link.agendaRunning = AgendaRunning(mind);
}

/// The size a creature is shown at, which its height goes by
float ShownSize(const ecs::Registry& registry, entt::entity creature)
{
	return creature_morph::ClampScale(ecs::creature_pose::DrawnSize(registry, creature));
}

/// A thing a creature can set on fire to show a friend: a fixed thing that is not fireproof (a teleport stone, a
/// vortex or a script's highlight never)
bool CanBeSetOnFire(const ecs::Registry& registry, entt::entity thing)
{
	return registry.AllOf<Fixed>(thing) &&
	       !registry.AnyOf<CannotBeSetOnFire, TeleportStone, LandscapeVortex, ScriptHighlight>(thing);
}

/// A thing a creature can help (mind_detail::HelpableBy)
bool CanBeHelpedByCreature(const ecs::Registry& registry, entt::entity thing)
{
	return mind_detail::HelpableBy(registry, thing);
}

/// The nearest thing the creature believes in that passes the test, by the map distance from where it stands; of
/// equals the first in the order of its beliefs
template <typename Test>
std::optional<uint32_t> NearestBelief(const ecs::Registry& registry, entt::entity creature, Test test)
{
	const auto* mind = registry.TryGet<const CreatureMindState>(creature);
	if (mind == nullptr)
	{
		return std::nullopt;
	}
	const auto from = ecs::object::MapCoordsOf(creature);
	std::optional<uint32_t> best;
	float bestDistance = std::numeric_limits<float>::max();
	mind->beliefs.ForEach([&](const creature_object_beliefs::Belief& belief) {
		if (!registry.Valid(belief.thing) || !test(registry, belief.thing))
		{
			return;
		}
		const float distance = game_math::GetDistanceInMetres(from, ecs::object::MapCoordsOf(belief.thing));
		if (distance < bestDistance)
		{
			bestDistance = distance;
			best = entt::to_integral(belief.thing);
		}
	});
	return best;
}
} // namespace

bool CreatureMindSystem::RequestPartner(entt::entity asker, entt::entity asked, creature_friendship::RequestKind kind)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	const auto* tables = GetTables();
	auto* askedMind = registry.Valid(asked) ? registry.TryGet<CreatureMindState>(asked) : nullptr;
	auto* askerMind = registry.Valid(asker) ? registry.TryGet<CreatureMindState>(asker) : nullptr;
	const bool bodies =
	    askedMind != nullptr && askerMind != nullptr && lookup.AllOf<Creature>(asked) && lookup.AllOf<Creature>(asker);
	if (tables == nullptr || !bodies || !askedMind->desires.has_value())
	{
		return false;
	}
	// A creature knocked out, or whose current plan is to die or to lie dead for good, refuses
	const auto action =
	    askedMind->planner.current.has_value() ? std::optional(askedMind->planner.current->action) : std::nullopt;
	const auto actionName = action.has_value() && *action < tables->actions.size()
	                            ? std::string_view(tables->actions[*action].name)
	                            : std::string_view {};
	const bool dead = creature_friendship::LiesDead(lookup.AllOf<CreatureKnockedOut>(asked), actionName);
	const auto* askedLink = lookup.TryGet<const CreaturePartner>(asked);
	const auto availability = creature_friendship::AvailabilityOf({
	    .dead = dead,
	    .scriptControlled = ecs::script_held::IsControlledByScript(asked),
	    .askerScriptControlled = ecs::script_held::IsControlledByScript(asker),
	    .partner = askedLink != nullptr ? std::optional(entt::to_integral(askedLink->partner)) : std::nullopt,
	    .asker = entt::to_integral(asker),
	});
	// The asked creature weighs each desire about the asker as it comes across it: the asker seen where it stands now,
	// its distance from where the asked creature believes it to be to the asked creature, or to the thing the asked
	// creature's leash is tied to
	const auto worthAbout = [&](Desire desire) {
		if (!lookup.AllOf<Transform>(asked) || !lookup.AllOf<Transform>(asker) || !askedMind->learnt.has_value())
		{
			return 0.0f;
		}
		ComeAcross(asked, *askedMind, asker);
		const auto believed = mind_detail::BelievedPlaceOf(lookup, asked, asker);
		if (!believed.has_value())
		{
			return 0.0f;
		}
		auto from = ecs::object::MapCoordsOf(asked);
		if (const auto* leash = lookup.TryGet<const CreatureLeash>(asked);
		    leash != nullptr && leash->worn.has_value() && leash->worn->tiedTo.has_value() &&
		    lookup.Valid(*leash->worn->tiedTo) && lookup.AllOf<Transform>(*leash->worn->tiedTo))
		{
			from = ecs::object::MapCoordsOf(*leash->worn->tiedTo);
		}
		const auto d = static_cast<size_t>(desire);
		const auto usefulness = mind_detail::GoalUsefulnessOf(lookup, asked, *askedMind, *tables, desire, asker);
		const auto nearness = creature_planner::DistancePriority(false, game_math::GetDistanceInMetres(*believed, from),
		                                                         tables->rules.at(d).distanceWeight);
		return creature_reaction_rules::WorthAbout((*askedMind->desires)[desire].value, usefulness, nearness);
	};
	const auto answer = creature_friendship::AnswerOf({
	    .kind = kind,
	    .availability = availability,
	    .alwaysAgree = lookup.Context().partnersAlwaysAgree,
	    .heightRatio = ShownSize(lookup, asked) / std::max(ShownSize(lookup, asker), std::numeric_limits<float>::min()),
	    .worthAbout = worthAbout,
	});
	if (!answer.agrees)
	{
		// The asked creature tells its player why it refused, as a failure explanation, when its answer gives one
		if (const auto told = creature_help::RefusalMessage(answer.explanation);
		    told.has_value() && Locator::creatureHelpSystem::has_value())
		{
			Locator::creatureHelpSystem::value().Raise(asked, *told);
		}
		SPDLOG_LOGGER_DEBUG(spdlog::get("game"), "Creature {} stops because creature {} refused its request {}",
		                    entt::to_integral(asker), entt::to_integral(asked), static_cast<int>(kind));
		return false;
	}
	auto& askerLink = registry.AssignOrReplaceState<CreaturePartner>(asker, CreaturePartner {.partner = asked});
	Note(askerLink, *askerMind);
	auto& otherLink = registry.AssignOrReplaceState<CreaturePartner>(asked, CreaturePartner {.partner = asker});
	Note(otherLink, *askedMind);
	SPDLOG_LOGGER_DEBUG(spdlog::get("game"), "Creature {} is the partner of creature {}", entt::to_integral(asked),
	                    entt::to_integral(asker));
	return true;
}

void CreatureMindSystem::TakeOrder(entt::entity partner, entt::entity asker, const creature_mind::Step& ordered)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto* mind = registry.Valid(partner) ? registry.TryGet<CreatureMindState>(partner) : nullptr;
	auto* link = registry.TryGet<CreaturePartner>(partner);
	if (mind == nullptr || link == nullptr || link->partner != asker)
	{
		return;
	}
	// It does the order, then waits for ever, watching the asker
	const auto self = entt::to_integral(asker);
	if (!Obey(partner, asker,
	          {
	              ordered,
	              creature_mind::Step {.kind = creature_mind::Step::Kind::Wait,
	                                   .seconds = std::numeric_limits<float>::infinity(),
	                                   .gaze = creature_mind::Gaze {.object = self}},
	          }))
	{
		return;
	}
	// (openblack, a readout at debug, logged at run time as release builds keep it) the order taken, so that a run's log
	// shows the partner obeying
	if (const auto log = spdlog::get("game"); log != nullptr && log->should_log(spdlog::level::debug))
	{
		log->debug("Creature {} obeys creature {}'s order: step {}", entt::to_integral(partner), self,
		           static_cast<int>(ordered.kind));
	}
	// The new agenda is the joint action's own, so the joint action goes on
	Note(*link, *mind);
}

bool CreatureMindSystem::Obey(entt::entity partner, entt::entity asker, std::vector<creature_mind::Step> agenda)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto* mind = registry.Valid(partner) ? registry.TryGet<CreatureMindState>(partner) : nullptr;
	const auto* tables = GetTables();
	if (mind == nullptr || tables == nullptr || !mind->desires.has_value())
	{
		return false;
	}
	// It stops what it does, without the stop of the joint action
	creature_reactions::StopReacting(partner);
	const auto self = entt::to_integral(asker);
	if (!Replan(partner, creature_mind::Activity::Told, std::move(agenda)))
	{
		return false;
	}
	const auto action = creature_mind_tables::FindAction(*tables, k_ObeyCreatureAction);
	if (action.has_value())
	{
		mind->planner.current = creature_planner::Plan {
		    .desire = Desire::ObeyCreature,
		    .action = *action,
		    .object = self,
		    .priority = k_ObeyPriority,
		    .activityObject = self,
		};
		mind->planActive = true;
		mind->planSerial = mind->idle.serial;
		mind->agendaSeen = mind->idle.serial;
		mind->satisfiedByEffect = false;
		mind->completedByStep = false;
		// It is remembered for the player's feedback as what it did
		if (mind->learnt.has_value())
		{
			const auto& info = tables->actions[*action];
			creature_learning::Remember(mind->learnt->contexts,
			                            {
			                                .action = *action,
			                                .desire = Desire::ObeyCreature,
			                                .object = self,
			                                .belief = mind_detail::BeliefOf(std::as_const(registry), asker, partner),
			                                .about = self,
			                                .aboutBelief = mind_detail::BeliefOf(std::as_const(registry), asker, partner),
			                                .learnable = info.learnable,
			                                .windowSeconds = info.learningWindowSeconds,
			                            });
		}
	}
	return true;
}

void CreatureMindSystem::FightOrdered(entt::entity creature, entt::entity asker)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(creature) || !registry.AllOf<CreatureFighting>(creature))
	{
		return;
	}
	// The order stops what it did, and it obeys the creature that asked as any creature told what to do by another: its
	// agenda is the fight, already under way, which moves its body until the fight is over. With the asker for its partner
	// in a joint action, it then waits for ever, watching the asker, until the joint action ends, as every order does
	const auto self = entt::to_integral(asker);
	auto* link = registry.TryGet<CreaturePartner>(creature);
	const bool partnered = link != nullptr && link->partner == asker;
	std::vector agenda {creature_mind::Step {.kind = creature_mind::Step::Kind::Fight, .object = self}};
	if (partnered)
	{
		agenda.push_back(creature_mind::Step {.kind = creature_mind::Step::Kind::Wait,
		                                      .seconds = std::numeric_limits<float>::infinity(),
		                                      .gaze = creature_mind::Gaze {.object = self}});
	}
	// The fight it is told to obey is the asker's, not one it set out on: ending what it did must not call this fight off,
	// even when its own plan was to fight the same creature and had not reached its fight yet
	if (auto* before = registry.TryGet<CreatureMindState>(creature); before != nullptr)
	{
		before->fightStarted = false;
	}
	if (!Obey(creature, asker, std::move(agenda)))
	{
		return;
	}
	auto& mind = registry.Get<CreatureMindState>(creature);
	// The fight has started already, so its step does not start one, and the creature did not set out on the fight itself
	mind.idle.stepStarted = true;
	mind.fightStarted = false;
	if (auto* joint = registry.TryGet<CreaturePartner>(creature); partnered && joint != nullptr)
	{
		Note(*joint, mind);
	}
}

void CreatureMindSystem::SetDemobilised(entt::entity partner, bool demobilised)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(partner))
	{
		return;
	}
	if (demobilised)
	{
		registry.AssignOrReplaceState<CreatureDemobilised>(partner);
	}
	else
	{
		registry.RemoveState<CreatureDemobilised>(partner);
	}
}

void CreatureMindSystem::EndJointAction(entt::entity creature)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto* link = std::as_const(registry).TryGet<const CreaturePartner>(creature);
	if (link == nullptr)
	{
		return;
	}
	const auto partner = link->partner;
	registry.RemoveState<CreaturePartner>(creature);
	registry.RemoveState<CreatureDemobilised>(creature);
	const auto* other = registry.Valid(partner) ? std::as_const(registry).TryGet<const CreaturePartner>(partner) : nullptr;
	if (other == nullptr || other->partner != creature)
	{
		return;
	}
	const auto partnerAgenda = other->agenda;
	registry.RemoveState<CreaturePartner>(partner);
	registry.RemoveState<CreatureDemobilised>(partner);
	// The partner stops what it does for the joint action as a failure, and decides afresh. An agenda that it took up
	// of its own accord goes on.
	auto* mind = registry.TryGet<CreatureMindState>(partner);
	if (mind == nullptr || mind->idle.serial != partnerAgenda)
	{
		return;
	}
	AbandonAction(partner);
	if (AgendaRunning(*mind))
	{
		creature_mind::Plan(mind->idle, creature_mind::Activity::None, {});
	}
	SPDLOG_LOGGER_DEBUG(spdlog::get("game"), "Creature {} stops because its partner {} told it to", entt::to_integral(partner),
	                    entt::to_integral(creature));
}

void CreatureMindSystem::KeepJointActions(std::optional<entt::entity> only)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	std::vector<entt::entity> ended;
	std::vector<entt::entity> endsNextTurn;
	lookup.Each<const CreaturePartner>([&](entt::entity creature, const CreaturePartner& link) {
		// one creature's own joint action, or every creature's
		if (only.has_value() && creature != *only)
		{
			return;
		}
		const auto* mind = lookup.TryGet<const CreatureMindState>(creature);
		if (mind == nullptr || !lookup.Valid(link.partner))
		{
			ended.push_back(creature);
			return;
		}
		// The joint action stops when the creature took up another agenda, or its agenda came to an end; an agenda that
		// ended with an order to the partner stops it on the next turn, so the partner starts that order first
		const auto& idle = mind->idle;
		const auto turn = creature_friendship::JointTurnOf({
		    .otherAgenda = idle.serial != link.agenda,
		    .hadStepsLeft = link.agendaRunning,
		    .hasStepsLeft = AgendaRunning(*mind),
		    .endedWithOrder =
		        !idle.gaveUp && !idle.agenda.empty() && idle.agenda.back().kind == creature_mind::Step::Kind::Order,
		    .endSeen = link.endSeen,
		});
		if (turn == creature_friendship::JointTurn::EndsNextTurn)
		{
			endsNextTurn.push_back(creature);
		}
		else if (turn == creature_friendship::JointTurn::Ends)
		{
			ended.push_back(creature);
		}
	});
	// Read through a view that makes no store when no creature has a partner, then marked
	for (const auto creature : endsNextTurn)
	{
		registry.Get<CreaturePartner>(creature).endSeen = true;
	}
	for (const auto creature : ended)
	{
		EndJointAction(creature);
	}
}

void CreatureMindSystem::SituateFriends(entt::entity creature, creature_plan_actions::Situation& situation)
{
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	const auto* mind = registry.TryGet<const CreatureMindState>(creature);
	const auto* transform = registry.TryGet<const Transform>(creature);
	if (mind == nullptr || transform == nullptr || !mind->desires.has_value())
	{
		return;
	}
	const auto& desires = *mind->desires;
	situation.waterDesire = desires.desires.at(static_cast<size_t>(Desire::Water)).value;
	situation.pooDesire = desires.desires.at(static_cast<size_t>(Desire::Poo)).value;
	situation.tiredness = desires.desires.at(static_cast<size_t>(Desire::Tiredness)).value;
	const auto sadDesire = creature_desires::DesireOfSource(desires, creature_desires::sources::k_Sadness);
	situation.sadness = sadDesire.has_value()
	                        ? creature_desires::SourceValue(desires.desires.at(static_cast<size_t>(*sadDesire)),
	                                                        creature_desires::sources::k_Sadness)
	                              .value_or(0.0f)
	                        : 0.0f;
	// The nearest town at any distance, when the creature believes something about it. It wants to attack it when the
	// town is more useful to its anger than to its compassion.
	const auto town = ecs::map_cells::GetNearestTown(ecs::object::MapCoordsOf(creature), std::numeric_limits<float>::max());
	if (town == entt::null || mind->beliefs.Find(town) == nullptr || !mind->learnt.has_value())
	{
		return;
	}
	const auto* tables = GetTables();
	if (tables == nullptr)
	{
		return;
	}
	situation.attackNearestTown = mind_detail::GoalUsefulnessOf(registry, creature, *mind, *tables, Desire::Compassion, town) <
	                              mind_detail::GoalUsefulnessOf(registry, creature, *mind, *tables, Desire::Anger, town);
}

void CreatureMindSystem::SituateFriend(entt::entity creature, const creature_plan_actions::Executor& executor,
                                       entt::entity friendly, creature_plan_actions::Situation& situation)
{
	using creature_plan_actions::Build;
	switch (executor.build)
	{
	case Build::BeHappyWithFriend:
	case Build::PooWithFriend:
	case Build::SitWithFriend:
	case Build::SleepWithFriend:
	case Build::DrinkWithFriend:
	case Build::EatFromFieldWithFriend:
	case Build::HelpTownWithFriend:
	case Build::AttackTownWithFriend:
	case Build::TalkToFriend:
	case Build::TellFriendAJoke:
	case Build::DanceWithFriend:
	case Build::ArgueWithFriend:
	case Build::MopeAboutWithFriend:
	case Build::ShowOffToFriend:
	case Build::ConfuseFriend:
	case Build::KissFriend:
	case Build::ExamineOtherCreatureWithFriend:
	case Build::SitOnTopOfHillWithFriend:
	case Build::PlayThrowingGameWithFriend:
	case Build::GiveFriendToy:
	case Build::ShowFriendCitadel:
	case Build::ShowFriendDestructiveSpell:
	case Build::ShowFriendCreationSpell:
		break;
	default:
		return;
	}
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	const auto* body = registry.Valid(friendly) ? registry.TryGet<const Creature>(friendly) : nullptr;
	const auto* at = body != nullptr ? registry.TryGet<const Transform>(friendly) : nullptr;
	const auto* self = registry.TryGet<const Transform>(creature);
	if (at == nullptr || self == nullptr)
	{
		return;
	}
	// What lets it start, read again for an action that no pass over the desires came before, as a script's
	SituateFriends(creature, situation);
	// Where it stands and how tall it is, and the same of the friend
	situation.self = entt::to_integral(creature);
	situation.standing = self->position;
	situation.height = object_measures::Height(registry, creature);
	situation.friendly = creature_plan_actions::Situation::Friend {
	    .point = glm::vec2(at->position.x, at->position.z),
	    .height = creature_size::k_HeightOfSizeOne * ShownSize(registry, friendly),
	    .radius = ecs::object::Get2DRadius(friendly),
	};
	// It sees the friend when the friend is near, or near for the friend's height
	situation.seesFriend = creature_mind::CanSee(glm::distance(self->position, at->position), situation.friendly->height);
	const auto selfPoint = glm::vec2(self->position.x, self->position.z);
	switch (executor.build)
	{
	case Build::SitWithFriend:
		// A clear place about the point halfway between the two, with nothing standing in it
		situation.clearArea =
		    mind_detail::FindClearArea(registry, creature, selfPoint + (situation.friendly->point - selfPoint) * 0.5f,
		                               creature_mind::SitTogetherRadius(situation.height, situation.friendly->height));
		break;
	case Build::SleepWithFriend:
		// A clear place about the creature itself
		situation.clearArea = mind_detail::FindClearArea(
		    registry, creature, selfPoint, creature_mind::SleepTogetherRadius(situation.height, situation.friendly->height));
		break;
	case Build::EatFromFieldWithFriend:
		// The field nearest the creature of those it knows, at its place on the map
		if (const auto field = NearestBelief(
		        registry, creature, [](const ecs::Registry& lookup, entt::entity thing) { return lookup.AllOf<Field>(thing); });
		    field.has_value())
		{
			situation.friendsField = creature_plan_actions::Situation::FriendsField {
			    .field = *field, .point = map_coords::ToMetres(ecs::object::MapCoordsOf(static_cast<entt::entity>(*field)))};
		}
		break;
	case Build::DrinkWithFriend:
		// The coast nearest the creature, and the sea nearest that coast, by its map of the land
		situation.explorePlace = land::FindPlace(creature, creature_exploration::Kind::Coast, selfPoint, false);
		situation.exploreSea = situation.explorePlace.has_value()
		                           ? land::FindPlace(creature, creature_exploration::Kind::Sea, *situation.explorePlace, false)
		                           : std::nullopt;
		break;
	case Build::SitOnTopOfHillWithFriend:
	{
		// A clear place about the hill nearest the creature, by its map of the land, four times as wide as the two
		// together on the ground, things living in it or not
		situation.radius = ecs::object::Get2DRadius(creature);
		const auto hill = land::FindPlace(creature, creature_exploration::Kind::Hill, selfPoint, false);
		situation.clearArea = hill.has_value()
		                          ? mind_detail::FindClearArea(
		                                registry, creature, *hill,
		                                creature_mind::HillTogetherRadius(situation.radius, situation.friendly->radius), false)
		                          : std::nullopt;
		break;
	}
	case Build::GiveFriendToy:
		// Whether its hand holds something
		situation.handFull = registry.AllOf<CreatureHeldObject>(creature);
		break;
	case Build::ShowFriendDestructiveSpell:
	case Build::ShowFriendCreationSpell:
		// Where its head is, which the friend turns to, and the nearest thing it knows to cast at
		situation.head = mind_detail::HeadPosition(registry, creature);
		situation.flammableNearby = NearestBelief(registry, creature, CanBeSetOnFire);
		situation.helpableNearby = NearestBelief(registry, creature, CanBeHelpedByCreature);
		break;
	case Build::ShowFriendCitadel:
		// Its radius on the ground, and where its head is, which the friend turns to face
		situation.radius = ecs::object::Get2DRadius(creature);
		situation.head = mind_detail::HeadPosition(registry, creature);
		break;
	case Build::KissFriend:
		// Each of the two stands the mean of their kissing distances from the point halfway between them, at their drawn
		// sizes
		if (Locator::creatureAnimationSystem::has_value())
		{
			auto& bodies = Locator::creatureAnimationSystem::value();
			const auto lips = bodies.KissPointsOf(creature);
			const auto friendLips = bodies.KissPointsOf(friendly);
			if (lips.has_value() && friendLips.has_value())
			{
				situation.kissingDistance = creature_kiss::MeanKissingDistance(*lips, ShownSize(registry, creature),
				                                                               *friendLips, ShownSize(registry, friendly));
			}
		}
		break;
	case Build::PlayThrowingGameWithFriend:
		// Whether its hand holds something, and where each of the two is thrown at, from where it stands and its drawn
		// size
		situation.handFull = registry.AllOf<CreatureHeldObject>(creature);
		situation.throwPoints =
		    std::pair {creature_mind::OwnThrowPointAt(self->position, ecs::creature_pose::DrawnSize(registry, creature)),
		               creature_mind::ThrowPointAt(at->position, ecs::creature_pose::DrawnSize(registry, friendly))};
		break;
	case Build::ShowOffToFriend:
	case Build::ConfuseFriend:
		// Its home, on the ground, as the original points at the landscape point of its home
		if (situation.home.has_value())
		{
			const float ground = Locator::terrainSystem::has_value()
			                         ? Locator::terrainSystem::value().GetHeightAt(*situation.home)
			                         : self->position.y;
			situation.homePlace = glm::vec3(situation.home->x, ground, situation.home->y);
		}
		break;
	case Build::HelpTownWithFriend:
	case Build::AttackTownWithFriend:
	{
		// The nearest town at any distance, with a storage pit, when the creature believes something about the town
		const auto* mind = registry.TryGet<const CreatureMindState>(creature);
		const auto town = ecs::map_cells::GetNearestTown(ecs::object::MapCoordsOf(creature), std::numeric_limits<float>::max());
		const auto pit = town != entt::null ? ecs::town_queries::GetStoragePit(town) : entt::null;
		const auto* townAt = town != entt::null ? registry.TryGet<const Transform>(town) : nullptr;
		if (mind == nullptr || pit == entt::null || townAt == nullptr || mind->beliefs.Find(town) == nullptr)
		{
			break;
		}
		situation.friendsTown = creature_mind::FriendsTown {
		    .town = entt::to_integral(town),
		    .pit = entt::to_integral(pit),
		    .townPoint = glm::vec2(townAt->position.x, townAt->position.z),
		    .pitRadius = object_measures::TwoDRadius(registry, pit),
		};
		break;
	}
	default:
		break;
	}
}
