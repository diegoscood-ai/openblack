/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "CreatureAnimationSystem.h"

#include <cmath>
#include <cstdint>
#include <cstdlib>

#include <algorithm>
#include <chrono>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <glm/gtx/transform.hpp>
#include <glm/trigonometric.hpp>
#include <spdlog/spdlog.h>

#include "3D/CreatureBody.h"
#include "3D/L3DMesh.h"
#include "3D/LandIslandInterface.h"
#include "3D/LandLight.h"
#include "3D/MapCoords.h"
#include "3D/ObjectMatrix.h"
#include "Audio/Audio.h"
#include "Camera/Camera.h"
#include "Common/GameRandom.h"
#include "Creature/CreatureAlignmentMotes.h"
#include "Creature/CreatureAnimation.h"
#include "Creature/CreatureCastGesture.h"
#include "Creature/CreatureEyes.h"
#include "Creature/CreatureFart.h"
#include "Creature/CreatureHair.h"
#include "Creature/CreatureHandGlow.h"
#include "Creature/CreatureHold.h"
#include "Creature/CreatureLayers.h"
#include "Creature/CreatureLook.h"
#include "Creature/CreatureMorph.h"
#include "Creature/CreaturePuke.h"
#include "Creature/CreatureRig.h"
#include "Creature/CreatureSway.h"
#include "Creature/CreatureTurnPose.h"
#include "Creature/TattooEditor.h"
#include "Debug/DebugEnv.h"
#include "ECS/Archetypes/CreatureArchetype.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureBody.h"
#include "ECS/Components/CreatureCasting.h"
#include "ECS/Components/CreatureCopy.h"
#include "ECS/Components/CreatureFight.h"
#include "ECS/Components/CreatureHandGlows.h"
#include "ECS/Components/CreatureLocomotion.h"
#include "ECS/Components/CreatureMind.h"
#include "ECS/Components/CreatureObjectAction.h"
#include "ECS/Components/CreatureTurnPose.h"
#include "ECS/Components/FallingCreature.h"
#include "ECS/Components/HandDrawPose.h"
#include "ECS/Components/Physics.h"
#include "ECS/Components/TattooMenuCreature.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/CreatureFightLook.h"
#include "ECS/CreatureHoldPose.h"
#include "ECS/CreaturePose.h"
#include "ECS/MobileDrawing.h"
#include "ECS/ObjectMetrics.h"
#include "ECS/Registry.h"
#include "ECS/Systems/CreatureAudioSystemInterface.h"
#include "ECS/Systems/CreatureHairSystemInterface.h"
#include "ECS/Systems/CreatureLocomotionSystemInterface.h"
#include "ECS/Systems/CreatureMindSystemInterface.h"
#include "ECS/Systems/CreatureSkinSystemInterface.h"
#include "ECS/Systems/DynamicsSystemInterface.h"
#include "ECS/Systems/FallingSpellSystemInterface.h"
#include "ECS/Systems/MagicSystemInterface.h"
#include "ECS/Systems/ParticleSystemInterface.h"
#include "ECS/Systems/SoundTagSystemInterface.h"
#include "GameClock.h"
#include "Graphics/Haze.h"
#include "Locator.h"
#include "Magic/Objects/FallingSpell.h"
#include "Magic/Objects/FallingSpellCreature.h"
#include "Physics/LivingRules.h"
#include "Physics/TurnRules.h"
#include "Resources/ResourcesInterface.h"

using namespace openblack;
using namespace openblack::ecs::systems;
using namespace openblack::ecs::components;
using openblack::creature::CreatureRig;
using openblack::skeletal_animation::Animation;

namespace
{
/// The meshes look back along their z axis, so the eyes look ahead along -z when the creature looks nowhere in
/// particular
constexpr glm::vec3 k_MeshBack {0.0f, 0.0f, 1.0f};
/// The head is turned when more than this far round, in radians
constexpr float k_LookSettled = 1e-4f;

CreatureRig::Mesh EvilGoodMesh(float value)
{
	return value < 0.0f ? CreatureRig::Mesh::Evil : CreatureRig::Mesh::Good;
}

CreatureRig::Mesh ThinFatMesh(float value)
{
	return value < 0.0f ? CreatureRig::Mesh::Thin : CreatureRig::Mesh::Fat;
}

/// A variant's animation, the base's adjusted to the variant's stand where the variant has none of its own, and the
/// variant's stand
struct VariantAnimation
{
	std::optional<Animation> adjusted;
	const Animation* animation {nullptr};
	const Animation* stand {nullptr};
};

VariantAnimation VariantOf(const CreatureRig& rig, CreatureRig::Mesh mesh, size_t index)
{
	VariantAnimation variant;
	const auto slot = static_cast<size_t>(mesh);
	if (!rig.hasMesh.at(slot) || slot >= rig.animations.size())
	{
		return variant;
	}
	const auto* base = rig.GetAnimation(CreatureRig::Mesh::Base, index);
	const auto* baseStand = rig.GetAnimation(CreatureRig::Mesh::Base, creature_animation::k_StandAnimation);
	variant.stand = rig.GetAnimation(mesh, creature_animation::k_StandAnimation);
	const auto& own = rig.animations.at(slot);
	if (index < own.size() && own[index].has_value())
	{
		variant.animation = &*own[index];
	}
	else if (index == creature_animation::k_StandAnimation)
	{
		variant.animation = variant.stand;
	}
	else if (base != nullptr && baseStand != nullptr && variant.stand != nullptr)
	{
		variant.adjusted = creature_animation::AdjustFromStand(*base, *baseStand, *variant.stand);
		variant.animation = &*variant.adjusted;
	}
	return variant;
}

/// The species' animation blended as the body is drawn
std::optional<Animation> BlendAnimation(const CreatureRig& rig, const creature_morph::Morph& morph, size_t index)
{
	const auto* base = rig.GetAnimation(CreatureRig::Mesh::Base, index);
	if (base == nullptr)
	{
		return std::nullopt;
	}
	const auto evilGood = VariantOf(rig, EvilGoodMesh(morph.evilGood), index);
	const auto thinFat = VariantOf(rig, ThinFatMesh(morph.thinFat), index);
	return creature_animation::Blend(*base,
	                                 {.animation = evilGood.animation,
	                                  .stand = evilGood.stand,
	                                  .weight = evilGood.animation != nullptr ? std::abs(morph.evilGood) : 0.0f},
	                                 {.animation = thinFat.animation,
	                                  .stand = thinFat.stand,
	                                  .weight = thinFat.animation != nullptr ? std::abs(morph.thinFat) : 0.0f},
	                                 rig.GetAnimation(CreatureRig::Mesh::Base, creature_animation::k_StandAnimation));
}

/// An eye's point on the body as drawn: each vertex blended as the body is, placed by its bone, in the world
std::optional<creature_eyes::SurfacePoint> EyePointOf(const CreatureRig::EyePoint& point, const creature_morph::Morph& morph,
                                                      const std::vector<glm::mat4>& bones, const glm::mat4& model)
{
	if (!point.enabled)
	{
		return std::nullopt;
	}
	const auto world = creature::PosedTriangle(point.vertices, point.bones, morph, bones, model);
	return creature_eyes::PointOnTriangle(world[0], world[1], world[2], point.u, point.v);
}

/// The eyes on a body placed by `model`, turned by `rotation`, drawn at `size`: the eyes are sized by the size the body
/// is drawn at, and sit as deep in it at every size
void EyesOnModel(CreatureEyes& eyes, const CreatureRig::Eyes& rig, const creature_morph::Morph& morph,
                 const std::vector<glm::mat4>& bones, const glm::mat4& model, const glm::mat3& rotation, float size,
                 float seconds)
{
	const auto eyeSize = creature_eyes::EyeSize(size, rig.scale, morph.evilGood, eyes.mode);
	const auto ahead = glm::normalize(rotation * k_MeshBack);
	bool lidColourSet = false;
	for (size_t i = 0; i < eyes.drawn.size(); ++i)
	{
		auto& drawn = eyes.drawn.at(i);
		drawn = {};
		const auto point = EyePointOf(rig.points.at(i), morph, bones, model);
		if (!point || glm::length(point->normal) <= 0.0f)
		{
			continue;
		}
		const auto normal = glm::normalize(point->normal);
		const auto centre = point->position - (rig.points.at(i).depth * normal);

		const bool looksAtPoint =
		    eyes.lookAt.has_value() && eyes.mode != creature_eyes::Mode::Ahead && glm::length(centre - *eyes.lookAt) > 0.0f;
		const auto away = creature_eyes::ClampLook(looksAtPoint ? glm::normalize(centre - *eyes.lookAt) : ahead, normal);
		auto& look = eyes.look.at(i);
		if (!eyes.lookStarted.at(i))
		{
			look.SetPosition(away);
			eyes.lookStarted.at(i) = true;
		}
		look.SetDestinationWithTime(away, creature_eyes::LookSeconds(eyes.openness, eyes.mode));
		look.Update(seconds);
		const auto eyeball = creature_eyes::EyeballFrame(centre, look.GetCurrentValue());
		drawn.eyeball = creature_eyes::ToMatrix(eyeball, eyeSize);

		const auto anchor = EyePointOf(rig.points.at(i + 2), morph, bones, model);
		if (!anchor)
		{
			continue;
		}
		// Both lids take the skin's colour under the first one drawn
		if (!lidColourSet)
		{
			eyes.lidColour = rig.points.at(i + 2).skinColour;
			lidColourSet = true;
		}
		const auto lid = creature_eyes::EyelidFrame(centre, normal, anchor->position, i == 1);
		const auto angle = creature_eyes::EyelidAngle(eyes.mode, rig.lidAngles, eyes.openness,
		                                              creature_eyes::LidPitch(lid, eyeball), eyes.blink);
		drawn.eyelid = creature_eyes::ToMatrix(creature_eyes::Turned(lid, angle), eyeSize);
	}
}
/// A blended animation of the creature's, blended the first time it is wanted, or nothing when the species has none
const Animation* AnimationOf(CreatureAnimation& animation, const CreatureRig& rig, const creature_morph::Morph& morph,
                             size_t index)
{
	auto found = animation.animations.find(index);
	if (found == animation.animations.end())
	{
		// A species without the animation keeps an empty one, so as not to look for it again
		auto blended = BlendAnimation(rig, morph, index).value_or(Animation {});
		found = animation.animations.emplace(index, std::move(blended)).first;
	}
	return found->second.frames.empty() ? nullptr : &found->second;
}

/// The one animation a turn's or a step's two make together (skeletal_animation::BlendPair, with the stand's first frame
/// for the bones either leaves alone), made again only when the pair, its weight or its length changes; nothing when
/// the species lacks either of the two
const Animation* PairAnimationOf(CreatureAnimation& animation, const CreatureRig& rig, const creature_morph::Morph& morph,
                                 const CreatureAnimation::Slot& slot, const Animation& stand)
{
	const auto& pair = *slot.pair;
	auto& kept = animation.pairBlend;
	if (kept.has_value() && kept->from == slot.animation && kept->to == pair.to && kept->weight == pair.weight &&
	    kept->durationMs == pair.durationMs)
	{
		return &kept->animation;
	}
	const auto* from = AnimationOf(animation, rig, morph, slot.animation);
	const auto* to = AnimationOf(animation, rig, morph, pair.to);
	if (from == nullptr || to == nullptr)
	{
		return nullptr;
	}
	kept = CreatureAnimation::PairBlend {
	    .from = slot.animation,
	    .to = pair.to,
	    .weight = pair.weight,
	    .durationMs = pair.durationMs,
	    .animation =
	        skeletal_animation::BlendPair(*from, *to, stand, pair.weight, pair.durationMs, animation.skeleton.parents.size()),
	};
	return &kept->animation;
}

std::optional<uint32_t> DurationOf(const Animation* animation)
{
	return animation != nullptr ? std::optional(animation->duration) : std::nullopt;
}

/// Plays a head turning animation on top of the pose for how far the head is turned, unless it looks straight on
void AddLook(std::vector<skeletal_animation::Pose>& poses, const Animation* look, float angle, float limit,
             const CreatureAnimation& animation, std::span<const uint32_t> mirror)
{
	if (look == nullptr || std::abs(angle) <= k_LookSettled)
	{
		return;
	}
	const auto reference = (look->frames.size() - 1) / 2;
	skeletal_animation::AddLayer(poses, *look, creature_layers::LookTime(angle, limit, look->duration), reference,
	                             animation.skeleton, mirror, animation.bear);
}

/// The swaying body leaning on top of the pose, the lower body then the upper: its offset along the body's own
/// sideways and front to back axes (the columns of its rotation) picks how far through each lean to draw, relative to
/// the lean's middle frame. A lean is drawn as the body faces, whichever way round its action plays
void AddSway(std::vector<skeletal_animation::Pose>& poses, const CreatureAnimation& animation, const glm::mat3& rotation,
             const auto& animationOf)
{
	if (!animation.sway.active)
	{
		return;
	}
	const auto lean = [&](size_t clip, float amount) {
		if (std::abs(amount) <= creature_sway::k_DrawnLean)
		{
			return;
		}
		if (const auto* played = animationOf(clip))
		{
			skeletal_animation::AddLayer(poses, *played, creature_sway::LeanTime(amount, played->duration),
			                             (played->frames.size() - 1) / 2, animation.skeleton);
		}
	};
	for (const auto& [offset, sideClip, frontClip] :
	     {std::tuple {animation.sway.lowerOffset, creature_sway::k_LowerSide, creature_sway::k_LowerFrontBack},
	      std::tuple {animation.sway.upperOffset, creature_sway::k_UpperSide, creature_sway::k_UpperFrontBack}})
	{
		lean(sideClip, (offset.x * rotation[0].x) + (offset.z * rotation[0].z));
		lean(frontClip, (offset.x * rotation[2].x) + (offset.z * rotation[2].z));
	}
}

/// How heavy a creature is to the sway, as to a strike: by the size it is drawn at and the shape it is to become
float SwayMass(const ecs::Registry& registry, entt::entity creature)
{
	const auto target = ecs::creature_pose::TargetMorph(registry, creature);
	return physics::living::CreatureMass(ecs::creature_pose::DrawnSize(registry, creature), target.thinFat, target.weakStrong);
}

/// The arm that holds a thing takes the last frame of the hold animation over the body, on the side of the hand that
/// holds it: each bone the animation moves (its mirror bone in the left hand) takes its pose there, and the hand that
/// holds grows by the drawn size again
void HoldTheArm(std::vector<skeletal_animation::Pose>& poses, const CreatureAnimation& animation, const CreatureRig& rig,
                const skeletal_animation::Animation& stand, const skeletal_animation::Animation& hold,
                const CreatureAnimationSystem::HoldingHand& holding, float drawnSize)
{
	if (hold.frames.empty())
	{
		return;
	}
	const std::span<const uint32_t> mirror =
	    holding.leftHand ? std::span<const uint32_t>(animation.mirror) : std::span<const uint32_t> {};
	const auto held = skeletal_animation::SampleCycle(hold, stand, hold.duration > 0 ? hold.duration - 1 : 0,
	                                                  animation.skeleton, mirror, animation.bear);
	const auto count = std::min(poses.size(), held.size());
	const auto side = [&mirror](uint32_t joint) { return joint < mirror.size() ? mirror[joint] : joint; };
	for (const auto* joints : {&hold.rotatedJoints, &hold.translatedJoints})
	{
		for (const auto joint : *joints)
		{
			if (const auto bone = side(joint); bone < count)
			{
				poses[bone] = held[bone];
			}
		}
	}
	for (const auto& [joint, scale] : creature::GrownJoints(rig, poses.size(), drawnSize))
	{
		if (joint == holding.bone)
		{
			skeletal_animation::ScaleJoint(poses, joint, scale);
		}
	}
}

/// Where a creature in a duel looks: in its stance at its opponent's head, from that creature's eyes' height at its drawn
/// size; in any other move of the fight ahead, whatever else it had in mind. In the fight's set-up, where its step has
/// it look (ecs::fight_look::SetUpLookOf): at the top of the other creature, the height of the land where it stands
/// plus its height, not while it walks within 10 m of it. None when it is not in a duel and its step has no look
std::optional<std::optional<glm::vec3>> FightLookOf(const ecs::Registry& registry, entt::entity creature)
{
	const auto* fighting = registry.TryGet<const CreatureFighting>(creature);
	if (const auto setUp = ecs::fight_look::SetUpLookOf(registry, creature);
	    fighting != nullptr && setUp != creature_fight::SetUpLook::About)
	{
		const auto* opponent =
		    registry.Valid(fighting->opponent) ? registry.TryGet<const Transform>(fighting->opponent) : nullptr;
		const auto* self = registry.TryGet<const Transform>(creature);
		if (opponent == nullptr || self == nullptr)
		{
			return std::nullopt;
		}
		const glm::vec2 at {opponent->position.x, opponent->position.z};
		if (setUp == creature_fight::SetUpLook::Other)
		{
			const bool moving =
			    Locator::creatureLocomotionSystem::has_value() && Locator::creatureLocomotionSystem::value().IsMoving(creature);
			// measured to where it takes the other to be, where it saw it last
			auto believed = at;
			if (const auto* mind = registry.TryGet<const CreatureMindState>(creature); mind != nullptr)
			{
				if (const auto* belief = mind->beliefs.Find(fighting->opponent); belief != nullptr && belief->place.has_value())
				{
					believed = {map_coords::ToMetres(belief->place->x), map_coords::ToMetres(belief->place->z)};
				}
			}
			if (!creature_fight::LooksAtThing(moving, glm::distance(glm::vec2 {self->position.x, self->position.z}, believed)))
			{
				return std::nullopt;
			}
		}
		const auto ground =
		    Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetHeightAt(at) : opponent->position.y;
		return std::optional(creature_fight::ApproachLook(true, at, ground, ecs::object::GetHeight(fighting->opponent)));
	}
	if (fighting == nullptr || fighting->stage != CreatureFighting::Stage::Duel ||
	    fighting->fighter.state == creature_fight::State::Idle)
	{
		return std::nullopt;
	}
	const auto* opponent = registry.Valid(fighting->opponent) ? registry.TryGet<const Transform>(fighting->opponent) : nullptr;
	if (opponent == nullptr)
	{
		return std::optional<glm::vec3> {};
	}
	const auto height = creature_look::k_HeadHeight * ecs::creature_pose::DrawnSize(registry, fighting->opponent);
	return creature_fight::LookAt(fighting->fighter.state, opponent->position + glm::vec3(0.0f, height, 0.0f));
}

/// OPENBLACK_MIRROR_POSE_TRACE=<bone>: for every animation the body samples played mirrored, one line with that bone's
/// pose (its rotation's rows and its translation, relative to its parent, before the parts grow), to read against the
/// original's mirrored fill of the same animation and time
void TraceMirroredBone(const std::vector<skeletal_animation::Pose>& poses, size_t animation, uint32_t timeMs)
{
	static const debug_env::Variable s_Trace("OPENBLACK_MIRROR_POSE_TRACE");
	const char* value = s_Trace.Get();
	if (value == nullptr)
	{
		return;
	}
	const auto bone = static_cast<size_t>(std::strtoul(value, nullptr, 10));
	const auto logger = spdlog::get("game");
	if (bone >= poses.size() || logger == nullptr)
	{
		return;
	}
	const auto& pose = poses[bone];
	const auto& r = pose.rotation;
	logger->info("Mirror pose: animation {} at {} ms, bone {}: rows ({:.6f}, {:.6f}, {:.6f}) ({:.6f}, {:.6f}, {:.6f}) "
	             "({:.6f}, {:.6f}, {:.6f}), translation ({:.6f}, {:.6f}, {:.6f})",
	             animation, timeMs, bone, r[0][0], r[0][1], r[0][2], r[1][0], r[1][1], r[1][2], r[2][0], r[2][1], r[2][2],
	             pose.translation.x, pose.translation.y, pose.translation.z);
}
} // namespace

void CreatureAnimationSystem::PoseBody(CreatureAnimation& animation, const CreatureRig& rig, const creature_morph::Morph& morph,
                                       const Transform& transform, float drawnSize, std::optional<HoldingHand> holding)
{
	if (AnimationOf(animation, rig, morph, creature_layers::animations::k_Stand) == nullptr)
	{
		return;
	}
	animation.boneMatrices =
	    SampleBody(animation, rig, morph, animation.body, animation.slots, drawnSize, transform.rotation, holding);
}

CreatureAnimationSystem::TurnPassed CreatureAnimationSystem::AdvanceTurnLayers(
    CreatureAnimation& animation, const CreatureRig& rig, const creature_morph::Morph& morph, const Transform& transform,
    float size, const creature_turn_pose::TurnClock& clock, std::optional<std::optional<glm::vec3>> fightLook)
{
	TurnPassed passed;
	if (AnimationOf(animation, rig, morph, creature_layers::animations::k_Stand) == nullptr)
	{
		return passed;
	}
	const auto lengthOf = [&](std::optional<size_t> index) -> std::optional<int32_t> {
		const auto* played = index.has_value() ? AnimationOf(animation, rig, morph, *index) : nullptr;
		return played != nullptr ? std::optional(static_cast<int32_t>(played->duration)) : std::nullopt;
	};
	const auto keep = [&passed](const std::optional<creature_layers::PassedAnimation>& layer) {
		if (layer.has_value())
		{
			passed.overlays.push_back(*layer);
		}
	};

	// The face by the turn's own milliseconds
	auto face = creature_layers::AdvanceFaceLayerByTurn(animation.face, clock.ms, lengthOf(animation.face.current));
	animation.face = face.layer;
	keep(face.passed);
	// The gesture by the step
	auto gesture = creature_layers::AdvanceGestureByTurn(animation.gesture, clock.step, lengthOf(animation.gesture.animation));
	animation.gesture = gesture.layer;
	keep(gesture.passed);
	// The breath by the seconds, then the body's action by the step
	animation.breathPhase = creature_animation::AdvanceBreath(animation.breathPhase, clock.seconds, animation.breathPeriod);
	// A species without the start, the first move or the finish of the dance does not dance
	if (animation.body.kind == creature_layers::BodyAction::Kind::Dance &&
	    (!lengthOf(creature_layers::animations::k_DanceStart).has_value() ||
	     !lengthOf(creature_layers::animations::k_FirstDanceMove).has_value() ||
	     !lengthOf(creature_layers::animations::k_DanceFinish).has_value()))
	{
		animation.body = {};
	}
	// a dance's moves last by the species' speeds for them
	if (animation.body.kind == creature_layers::BodyAction::Kind::Dance)
	{
		animation.body.danceSpeeds = rig.danceSpeeds;
	}
	const auto parts = animation.body.animations;
	auto body = creature_layers::AdvanceBodyByTurn(animation.body, clock.step,
	                                               {lengthOf(parts[0]), lengthOf(parts[1]), lengthOf(parts[2])}, clock.ms);
	// The step past the middle of an action played once is its telling moment, which the web page's pictures wait for
	animation.actionMoment =
	    animation.actionMoment || creature_layers::PassesActionMiddle(animation.body, body.passed, lengthOf(parts[0]));
	animation.body = body.layer;
	passed.action = body.passed;
	passed.nextAction = body.then;
	// A dance that wants its next move draws one of the moves the species has, by the game's random numbers
	if (animation.body.chooseDanceMove)
	{
		const auto move = creature_layers::ChooseDanceMove(
		    animation.body.firstDanceMove, [](uint32_t range) { return game_random::GameRand(range); },
		    [&](size_t index) { return lengthOf(index).has_value(); });
		animation.body.animations[1] = move.value_or(creature_layers::animations::k_Stand);
		animation.body.chooseDanceMove = false;
	}

	// Last, the head turns towards where the creature looks, from its eyes' height, by the seconds; in a fight, where
	// the fight has it look
	const auto ahead = -(transform.rotation * k_MeshBack);
	const auto head = transform.position + glm::vec3(0.0f, creature_look::k_HeadHeight * size, 0.0f);
	const auto lookAt = fightLook.has_value() ? *fightLook : animation.lookAt;
	const auto angles = lookAt.has_value() ? creature_layers::AnglesTowards(head, ahead, *lookAt)
	                                       : creature_layers::LookAngles {.yaw = 0.0f, .pitch = 0.0f};
	// at the look rate of the size the body is given
	const auto acceleration = creature_layers::HeadLookAcceleration(size);
	animation.yaw =
	    creature_layers::TurnHead(animation.yaw, angles.yaw, acceleration, clock.seconds, creature_layers::k_YawLimit);
	animation.pitch =
	    creature_layers::TurnHead(animation.pitch, angles.pitch, acceleration, clock.seconds, creature_layers::k_PitchLimit);
	return passed;
}

CreatureAnimationSystem::LayerClock CreatureAnimationSystem::FrameClock(float drawnSize, float milliseconds, float seconds)
{
	return {
	    .milliseconds = milliseconds,
	    .seconds = seconds,
	    .playbackMs = milliseconds * creature_layers::PlaybackRate(drawnSize),
	};
}

void CreatureAnimationSystem::AdvanceLayers(CreatureAnimation& animation, const CreatureRig& rig,
                                            const creature_morph::Morph& morph, const Transform& transform, float size,
                                            const LayerClock& clock)
{
	const auto& [milliseconds, seconds, playbackMs] = clock;
	const auto animationOf = [&](size_t index) { return AnimationOf(animation, rig, morph, index); };

	const auto parts = animation.body.animations;
	animation.body = creature_layers::AdvanceBody(
	    animation.body, playbackMs,
	    {DurationOf(animationOf(parts[0])), DurationOf(animationOf(parts[1])), DurationOf(animationOf(parts[2]))});
	animation.face = creature_layers::AdvanceFace(
	    animation.face, milliseconds,
	    DurationOf(animation.face.current.has_value() ? animationOf(*animation.face.current) : nullptr));
	animation.gesture = creature_layers::AdvanceGesture(
	    animation.gesture, playbackMs,
	    DurationOf(animation.gesture.animation.has_value() ? animationOf(*animation.gesture.animation) : nullptr));

	// The head turns towards where the creature looks, from its eyes' height
	const auto ahead = -(transform.rotation * k_MeshBack);
	const auto head = transform.position + glm::vec3(0.0f, creature_look::k_HeadHeight * size, 0.0f);
	const auto angles = animation.lookAt.has_value() ? creature_layers::AnglesTowards(head, ahead, *animation.lookAt)
	                                                 : creature_layers::LookAngles {.yaw = 0.0f, .pitch = 0.0f};
	const auto acceleration = creature_layers::HeadLookAcceleration(size);
	animation.yaw = creature_layers::TurnHead(animation.yaw, angles.yaw, acceleration, seconds, creature_layers::k_YawLimit);
	animation.pitch =
	    creature_layers::TurnHead(animation.pitch, angles.pitch, acceleration, seconds, creature_layers::k_PitchLimit);
}

std::vector<glm::mat4> CreatureAnimationSystem::SampleBody(CreatureAnimation& animation, const CreatureRig& rig,
                                                           const creature_morph::Morph& morph,
                                                           const creature_layers::BodyAction& body,
                                                           std::span<const CreatureAnimation::Slot> slots, float drawnSize,
                                                           const glm::mat3& rotation, std::optional<HoldingHand> holding)
{
	const auto* stand = AnimationOf(animation, rig, morph, creature_layers::animations::k_Stand);
	if (stand == nullptr)
	{
		return {};
	}
	const auto animationOf = [&](size_t index) { return AnimationOf(animation, rig, morph, index); };

	const std::span<const uint32_t> mirror = body.mirrored ? animation.mirror : std::span<const uint32_t> {};
	std::vector<skeletal_animation::Pose> poses;
	// Each animation sampled has the head, hands, feet and eyes grown by the drawn size before anything is added to it
	if (!slots.empty())
	{
		std::vector<std::vector<skeletal_animation::Pose>> sampled;
		std::vector<float> weights;
		for (size_t i = 0; i < slots.size(); ++i)
		{
			const auto& slot = slots[i];
			const auto* played = animationOf(slot.animation);
			auto timeMs = slot.timeMs;
			auto weight = slot.weight;
			// A turn's or a step's two animations play as the one they make together, in place of both slots
			if (const auto* blended = slot.pair.has_value() && i + 1 < slots.size()
			                              ? PairAnimationOf(animation, rig, morph, slot, *stand)
			                              : nullptr;
			    blended != nullptr)
			{
				played = blended;
				timeMs = slot.pair->timeMs;
				weight = 1.0f;
				++i;
			}
			sampled.push_back(skeletal_animation::SampleCycle(
			    played != nullptr ? *played : *stand, *stand, static_cast<uint32_t>(std::max(timeMs, 0.0f)), animation.skeleton,
			    slot.mirrored ? animation.mirror : std::span<const uint32_t> {}, animation.bear));
			if (slot.mirrored)
			{
				TraceMirroredBone(sampled.back(), slot.animation, static_cast<uint32_t>(std::max(timeMs, 0.0f)));
			}
			creature::GrowParts(sampled.back(), rig, drawnSize);
			weights.push_back(weight);
		}
		// One animation alone plays as it is; animations played together are blended in the mesh's space, as the game
		// blends them
		poses = sampled.size() == 1 && weights.front() == 1.0f
		            ? std::move(sampled.front())
		            : skeletal_animation::BlendInMeshSpace(sampled, weights, animation.skeleton.parents);
	}
	else if (const auto* played =
	             creature_layers::IsPlaying(body) ? animationOf(creature_layers::CurrentAnimation(body)) : nullptr;
	         played != nullptr)
	{
		// a dance move's animation stretched over the move's length
		const auto time = creature_layers::DanceMoveTime(body, played->duration);
		poses = skeletal_animation::SampleCycle(*played, *stand, static_cast<uint32_t>(std::max(time, 0.0f)),
		                                        animation.skeleton, mirror, animation.bear);
		if (!mirror.empty())
		{
			TraceMirroredBone(poses, creature_layers::CurrentAnimation(body), static_cast<uint32_t>(std::max(time, 0.0f)));
		}
		creature::GrowParts(poses, rig, drawnSize);
	}
	else
	{
		const auto time = creature_animation::BreathTime(animation.breathPhase, stand->duration);
		poses = skeletal_animation::SampleCycle(*stand, *stand, time, animation.skeleton);
		creature::GrowParts(poses, rig, drawnSize);
	}

	// Holding a thing, the arm that holds it takes the hold pose over the body, before the head turns
	if (const auto* hold = holding.has_value() ? animationOf(creature_layers::animations::k_PickUpHold) : nullptr;
	    hold != nullptr)
	{
		HoldTheArm(poses, animation, rig, *stand, *hold, *holding, drawnSize);
	}

	// Sitting, the head turns by the sitting versions. The head turns the other way when the body plays mirrored.
	const auto looks = creature_layers::LookAnimationsOf(body);
	AddLook(poses, animationOf(looks.downUp), animation.pitch.angle, creature_layers::k_PitchLimit, animation, mirror);
	AddLook(poses, animationOf(looks.rightLeft), mirror.empty() ? animation.yaw.angle : -animation.yaw.angle,
	        creature_layers::k_YawLimit, animation, mirror);
	// The sway leans the body between the head's turning and the face
	AddSway(poses, animation, rotation, animationOf);
	// The face and gestures, relative to their first frames
	if (animation.face.current.has_value())
	{
		if (const auto* face = animationOf(*animation.face.current))
		{
			skeletal_animation::AddLayer(poses, *face, static_cast<uint32_t>(std::max(animation.face.timeMs, 0.0f)), 0,
			                             animation.skeleton);
		}
	}
	if (animation.gesture.animation.has_value())
	{
		if (const auto* gesture = animationOf(*animation.gesture.animation))
		{
			skeletal_animation::AddLayer(poses, *gesture, static_cast<uint32_t>(std::max(animation.gesture.timeMs, 0.0f)), 0,
			                             animation.skeleton);
		}
	}
	return skeletal_animation::ComposeBoneMatrices(poses, animation.skeleton.parents);
}

void CreatureAnimationSystem::PlaceEyes(const ecs::Registry& registry, entt::entity entity, CreatureEyes& eyes,
                                        const CreatureRig::Eyes& rig, const creature_morph::Morph& morph,
                                        const std::vector<glm::mat4>& bones, float size, float seconds)
{
	// the body's own drawn matrix, so that the eyes sit on the body wherever and however it is drawn this frame
	const auto model = ecs::DrawnBodyModel(registry, entity);
	const auto rotation = ecs::creature_pose::DrawnPlacementOf(registry, entity).rotation;
	EyesOnModel(eyes, rig, morph, bones, model, rotation, size, seconds);
}

std::vector<glm::mat4> CreatureAnimationSystem::DrawnInWorld(const ecs::Registry& registry, entt::entity entity,
                                                             size_t boneCount, float turnFraction)
{
	const auto* pose = registry.TryGet<const CreatureTurnPose>(entity);
	if (pose == nullptr || !creature_turn_pose::HasPose(*pose) || pose->current.size() != boneCount ||
	    pose->previous.size() != boneCount || registry.AnyOf<HandDrawPose, PhysicsDrawPose>(entity))
	{
		return {};
	}
	// the drawing reads the live turn poses, also while the hand keeps a copy for the game
	return creature_turn_pose::Drawn(*pose, turnFraction);
}

std::vector<glm::mat4> CreatureAnimationSystem::DrawnBones(const ecs::Registry& registry, entt::entity entity, size_t boneCount,
                                                           float turnFraction)
{
	const auto world = DrawnInWorld(registry, entity, boneCount, turnFraction);
	return world.empty() ? world : creature_turn_pose::RelativeTo(ecs::DrawnBodyModel(registry, entity), world);
}

void CreatureAnimationSystem::ProcessTurn()
{
	// The creatures are found through the const registry, which makes no storage when there is none
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	// Breathing is at its size's resting period, by the size it is drawn at: the body is given its size each turn, which
	// sets the period it breathes at and the one it eases to together, both to the resting one. A walk it sets off on
	// later in the turn asks for a faster one, which it eases a step towards as its animations move on
	std::vector<entt::entity> creatures;
	lookup.Each<const Creature, const CreatureAnimation>(
	    [&creatures](entt::entity entity, const Creature&, const CreatureAnimation&) { creatures.push_back(entity); },
	    entt::exclude<Unavailable>);
	BeginCreatureTurns();
	for (const auto entity : creatures)
	{
		ProcessCreatureTurn(entity);
	}
	EndCreatureTurns();
}

void CreatureAnimationSystem::BeginCreatureTurns() {}

void CreatureAnimationSystem::ProcessCreatureTurn(entt::entity creature)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto* animation = registry.TryGet<CreatureAnimation>(creature);
	if (animation == nullptr || !registry.AllOf<Creature>(creature))
	{
		return;
	}
	animation->breathPeriod =
	    creature_animation::BreathPeriod(ecs::creature_pose::DrawnSize(std::as_const(registry), creature));
	animation->breathTarget = animation->breathPeriod;
}

void CreatureAnimationSystem::EndCreatureTurns() {}

void CreatureAnimationSystem::Update(float turnFraction, std::chrono::duration<float, std::milli> gameTime)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto& resources = Locator::resources::value();
	const auto& meshes = resources.GetMeshes();
	const auto& rigs = resources.GetCreatureRigs();
	const auto seconds = std::chrono::duration<float>(gameTime).count();

	std::as_const(registry).Each<const Creature, const CreatureMorph, const CreatureAnimation, const Transform>(
	    [&](entt::entity entity, const Creature& creature, const CreatureMorph&, const CreatureAnimation&,
	        const Transform& transform) {
		    auto& morph = registry.Get<CreatureMorph>(entity);
		    auto& animation = registry.Get<CreatureAnimation>(entity);

		    // The rest pose and the animations, built again when the body has changed
		    if (!EnsurePosed(entity))
		    {
			    return;
		    }
		    const auto bodyMeshes = creature_morph::MeshesOf(creature.species, morph.drawn,
		                                                     [&meshes](entt::id_type id) { return meshes.Contains(id); });
		    const auto base = meshes.Handle(bodyMeshes.base);
		    const auto rigId = creature::GetRigId(creature.species);
		    const CreatureRig* rig = rigs.Contains(rigId) ? &*rigs.Handle(rigId) : nullptr;

		    // Standing, the creature breathes in and out over its stand animation, from its first frame at its resting
		    // period. Its breath and its layers move on once a turn (AdvanceTurn): the frame only poses them as they stand
		    if (animation.breathPeriod <= 0.0f)
		    {
			    animation.breathPeriod =
			        creature_animation::BreathPeriod(ecs::creature_pose::DrawnSize(std::as_const(registry), entity));
		    }
		    if (rig != nullptr)
		    {
			    PoseBody(animation, *rig, morph.drawn, transform,
			             ecs::creature_pose::DrawnSize(std::as_const(registry), entity),
			             ecs::creature_hold_pose::HoldingHandOf(std::as_const(registry), entity));
		    }
		    if (animation.boneMatrices.size() != base->GetBoneMatrices().size())
		    {
			    animation.boneMatrices = base->GetBoneMatrices();
		    }
		    // The body is drawn between its last two turn poses, one turn behind the game, as far through as the turn is;
		    // the blend in the world is kept for the footsteps the next drawing reaches
		    animation.drawnInWorld = DrawnInWorld(registry, entity, base->GetBoneMatrices().size(), turnFraction);
		    animation.drawnBones =
		        animation.drawnInWorld.empty()
		            ? std::vector<glm::mat4> {}
		            : creature_turn_pose::RelativeTo(ecs::DrawnBodyModel(registry, entity), animation.drawnInWorld);

		    auto* eyes = registry.TryGet<CreatureEyes>(entity);
		    if (eyes == nullptr)
		    {
			    return;
		    }
		    eyes->drawn = {};
		    if (rig != nullptr && rig->eyes.has_value())
		    {
			    // The eyes sit on the body as it is drawn this frame. The look of the head above stays on the
			    // Transform: the turn reads those bones for what the hand holds. Each drawn frame moves them towards where
			    // they look by the milliseconds of the creature's last turn, not by the frame's time, as the game does.
			    const auto turnMs = eyes->turnMs.value_or(static_cast<int32_t>(game_clock::MsPerTurn()));
			    PlaceEyes(registry, entity, *eyes, *rig->eyes, morph.drawn, creature_turn_pose::BonesDrawn(animation),
			              ecs::creature_pose::DrawnSize(std::as_const(registry), entity), static_cast<float>(turnMs) * 0.001f);
		    }
	    },
	    entt::exclude<Unavailable>);

	// A creature's gesture chain is stepped as its body is drawn, by the frame's game time; one closing goes on until its
	// effect has gone. Each step first takes the size the creature has grown to as the chain's magnitude
	if (seconds > 0.0f && Locator::particleSystem::has_value())
	{
		std::vector<entt::entity> chained;
		std::as_const(registry).Each<const CreatureCasting>([&chained](entt::entity entity, const CreatureCasting& casting) {
			if (casting.gestureChain != 0)
			{
				chained.push_back(entity);
			}
		});
		for (const auto entity : chained)
		{
			auto& casting = registry.Get<CreatureCasting>(entity);
			auto& effects = Locator::particleSystem::value();
			if (const auto* body = std::as_const(registry).TryGet<const Creature>(entity); body != nullptr)
			{
				effects.SetMagnitude(casting.gestureChain, creature_cast_gesture::ChainMagnitude(body->size));
			}
			if (!effects.ProcessByFrame(casting.gestureChain, seconds))
			{
				casting.gestureChain = 0;
				casting.gestureChainClosing = false;
			}
		}
	}

	// The glows are placed by the draws of this frame alone (PlaceHandGlows): a body not drawn has none placed, and its
	// glows do not move on
	std::vector<entt::entity> glowing;
	std::as_const(registry).Each<const CreatureHandGlows>(
	    [&glowing](entt::entity entity, const CreatureHandGlows&) { glowing.push_back(entity); });
	for (const auto entity : glowing)
	{
		registry.Get<CreatureHandGlows>(entity).placed = {};
	}
}

void CreatureAnimationSystem::PlaceHandGlows(entt::entity body, uint32_t realMs, uint32_t gameMs)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	if (!registry.Valid(body) || !lookup.AllOf<CreatureHandGlows, CreatureAnimation, Transform>(body) ||
	    !Locator::resources::has_value())
	{
		return;
	}
	// A creature, or the falling film's copy of one, which is not a creature
	const auto* living = lookup.TryGet<const Creature>(body);
	const auto* copy = lookup.TryGet<const FallingCreature>(body);
	if (living == nullptr && copy == nullptr)
	{
		return;
	}
	const auto& rigs = Locator::resources::value().GetCreatureRigs();
	const auto rigId = creature::GetRigId(living != nullptr ? living->species : copy->species);
	if (!rigs.Contains(rigId))
	{
		return;
	}
	const auto& animation = lookup.Get<const CreatureAnimation>(body);
	// The body's bones in the world as it is drawn: between its turn poses, else as it is drawn against its drawn matrix
	std::vector<glm::mat4> placedBones;
	std::span<const glm::mat4> bones = animation.drawnInWorld;
	if (bones.empty())
	{
		const auto model = ecs::DrawnBodyModel(lookup, body);
		const auto& drawn = creature_turn_pose::BonesDrawn(animation);
		placedBones.reserve(drawn.size());
		for (uint32_t bone = 0; bone < drawn.size(); ++bone)
		{
			placedBones.push_back(creature::PosedBone(bone, drawn, model));
		}
		bones = placedBones;
	}
	const float size = living != nullptr ? ecs::creature_pose::DrawnSize(lookup, body) : copy->size;
	PlaceGlows(registry.Get<CreatureHandGlows>(body), animation, *rigs.Handle(rigId), bones, ecs::DrawnPosition(lookup, body),
	           ecs::creature_pose::DrawnScale(lookup, body).x, size, realMs, gameMs);
}

void CreatureAnimationSystem::PlaceGlows(CreatureHandGlows& glows, const CreatureAnimation& animation,
                                         const creature::CreatureRig& rig, std::span<const glm::mat4> bonesInWorld,
                                         glm::vec3 origin, float scale, float size, uint32_t realMs, uint32_t gameMs)
{
	const auto& points = rig.actionPoints;
	// (openblack guard) a species without its action points has only the circling glow
	const auto none = static_cast<uint32_t>(bonesInWorld.size());
	const creature_hand_glow::Body body {
	    .bones = bonesInWorld,
	    .parents = animation.skeleton.parents,
	    .mirror = animation.mirror,
	    .rightHand = points.has_value() ? points->rightHand : none,
	    .belly = points.has_value() ? points->belly : none,
	    .origin = origin,
	    .scale = scale,
	    .size = size,
	};
	for (size_t place = 0; place < creature_hand_glow::k_PlaceCount; ++place)
	{
		if (auto& glow = glows.glows.at(place); glow.has_value())
		{
			glows.placed.at(place) =
			    creature_hand_glow::PlaceOn(*glow, static_cast<creature_hand_glow::Place>(place), body, realMs, gameMs);
		}
	}
}

namespace
{
/// While the falling film plays, the creature it shows is the only one to sparkle, so the game's own creatures make no
/// motes or smoke
bool AnotherBodySparkles()
{
	if (!Locator::magicSystem::has_value())
	{
		return false;
	}
	const auto& spell = Locator::magicSystem::value().FallingSpellStore().Spell();
	return spell.has_value() && spell->IsActive();
}

/// Each creature whose body is to look good or evil makes its motes or its smoke for the turn, near the bones of the pose
/// it was given the turn before, on the game's local random numbers. They go into the physics' pool of puffs; without
/// a physics (a test's world) the numbers are drawn all the same
void MotesOf(const ecs::Registry& lookup, entt::entity entity);
void PukeOf(const ecs::Registry& lookup, entt::entity entity);
std::optional<glm::vec3> SquatTurnOf(ecs::Registry& registry, entt::entity entity);

void AddAlignmentMotes(const ecs::Registry& lookup)
{
	if (AnotherBodySparkles())
	{
		return;
	}
	lookup.Each<const Creature, const CreatureTurnPose>(
	    [&lookup](entt::entity entity, const Creature&, const CreatureTurnPose&) { MotesOf(lookup, entity); },
	    entt::exclude<Unavailable>);
}

/// One creature's motes or smoke for the turn, as AddAlignmentMotes makes each
void MotesOf(const ecs::Registry& lookup, entt::entity entity)
{
	if (AnotherBodySparkles() || !lookup.Valid(entity) || !lookup.AllOf<Creature, CreatureTurnPose>(entity) ||
	    lookup.AllOf<Unavailable>(entity))
	{
		return;
	}
	const creature_alignment_motes::LocalRandom random = [](int32_t n) { return game_random::LocalRand(n); };
	auto* dynamics = Locator::dynamicsSystem::has_value() ? &Locator::dynamicsSystem::value() : nullptr;
	const auto& pose = lookup.Get<const CreatureTurnPose>(entity);
	[&]() {
		const float alignment = ecs::creature_pose::TargetMorph(lookup, entity).evilGood;
		if (!creature_alignment_motes::MakesAny(alignment))
		{
			return;
		}
		const auto& bones = pose.current;
		const creature_alignment_motes::BonePoint bonePoint = [&bones](uint32_t bone) { return glm::vec3(bones.at(bone)[3]); };
		const auto size = ecs::creature_pose::DrawnSize(lookup, entity);
		const auto puffs =
		    creature_alignment_motes::PuffsOf(alignment, size, static_cast<uint32_t>(bones.size()), bonePoint, random);
		for (const auto& puff : puffs)
		{
			if (dynamics != nullptr)
			{
				dynamics->AddPuff(puff.position, puff.velocity, puff.size, puff.argb, puff.kind);
			}
		}
	}();
}
/// The land's light where a creature stands, hazed by its depth from the camera as an object there is: what its sick is
/// tinted with
uint32_t LightAt(const glm::vec3& position)
{
	auto sample = land_light::At(land_light::CurrentTable(), glm::vec2(position.x, position.z));
	if (Locator::camera::has_value())
	{
		const auto depth =
		    graphics::haze::Depth(Locator::camera::value().GetViewMatrix(Camera::Interpolation::Current), position);
		std::ignore = graphics::haze::ApplyObject(graphics::haze::Frame(), depth, sample.specular, &sample.diffuse);
	}
	return sample.diffuse;
}

/// Each creature whose body plays its puke throws the turn's twelve drops of sick from its head, as it was posed the
/// turn before, on the game's local random numbers, into the physics' pool of puffs
void AddPukeDrops(const ecs::Registry& lookup)
{
	lookup.Each<const Creature, const CreatureAnimation, const CreatureTurnPose, const Transform>(
	    [&lookup](entt::entity entity, const auto&...) { PukeOf(lookup, entity); }, entt::exclude<Unavailable>);
}

/// One creature's drops of sick for the turn, as AddPukeDrops throws each
void PukeOf(const ecs::Registry& lookup, entt::entity entity)
{
	if (!lookup.Valid(entity) || !lookup.AllOf<Creature, CreatureAnimation, CreatureTurnPose, Transform>(entity) ||
	    lookup.AllOf<Unavailable>(entity))
	{
		return;
	}
	auto* dynamics = Locator::dynamicsSystem::has_value() ? &Locator::dynamicsSystem::value() : nullptr;
	const auto& rigs = Locator::resources::value().GetCreatureRigs();
	const auto& creature = lookup.Get<const Creature>(entity);
	const auto& played = lookup.Get<const CreatureAnimation>(entity);
	const auto& pose = lookup.Get<const CreatureTurnPose>(entity);
	const auto& transform = lookup.Get<const Transform>(entity);
	[&]() {
		const auto& body = played.body;
		const bool puking = body.kind == creature_layers::BodyAction::Kind::Sequence &&
		                    body.phase == creature_layers::BodyAction::Phase::Loop &&
		                    body.animations[1] == creature_layers::animations::k_Puke;
		const auto rigId = creature::GetRigId(creature.species);
		if (!puking || !rigs.Contains(rigId) || !rigs.Handle(rigId)->actionPoints.has_value())
		{
			return;
		}
		const auto head = rigs.Handle(rigId)->actionPoints->head;
		if (head >= pose.current.size())
		{
			return;
		}
		const auto mouth = glm::vec3(pose.current.at(head)[3]);
		const creature_puke::LocalRandom random = [](int32_t n) { return game_random::LocalRand(n); };
		const auto drops =
		    creature_puke::DropsOf(mouth, ecs::creature_pose::DrawnSize(lookup, entity), LightAt(transform.position), random);
		for (const auto& drop : drops)
		{
			if (dynamics != nullptr)
			{
				dynamics->AddPuff(drop.position, drop.velocity, drop.size, drop.argb, openblack::physics::turn::PuffKind::Drop);
			}
		}
	}();
}
/// Each creature whose body plays its squat's loop counts the turn; every fifth its mind lets out a lump or a fart from
/// its bottom (its groin bone, as it was posed the turn before)
void CountSquatTurns(ecs::Registry& registry)
{
	std::vector<std::pair<entt::entity, glm::vec3>> fired;
	registry.Each<const Creature, CreatureAnimation, const CreatureTurnPose, const Transform>(
	    [&registry, &fired](entt::entity entity, const auto&...) {
		    if (const auto bottom = SquatTurnOf(registry, entity))
		    {
			    fired.emplace_back(entity, *bottom);
		    }
	    },
	    entt::exclude<Unavailable>);
	if (!Locator::creatureMindSystem::has_value())
	{
		return;
	}
	for (const auto& [entity, bottom] : fired)
	{
		Locator::creatureMindSystem::value().SquatFires(entity, bottom);
	}
}

/// One creature's squat turn counted: where its bottom is when a lump or a fart comes this turn
std::optional<glm::vec3> SquatTurnOf(ecs::Registry& registry, entt::entity entity)
{
	const auto& lookup = std::as_const(registry);
	if (!lookup.Valid(entity) || !lookup.AllOf<Creature, CreatureAnimation, CreatureTurnPose, Transform>(entity) ||
	    lookup.AllOf<Unavailable>(entity))
	{
		return std::nullopt;
	}
	const auto& rigs = Locator::resources::value().GetCreatureRigs();
	const auto& creature = lookup.Get<const Creature>(entity);
	auto& played = registry.Get<CreatureAnimation>(entity);
	const auto& pose = lookup.Get<const CreatureTurnPose>(entity);
	const auto& transform = lookup.Get<const Transform>(entity);
	std::optional<glm::vec3> fired;
	[&]() {
		const auto& body = played.body;
		if (body.kind != creature_layers::BodyAction::Kind::Sequence ||
		    body.phase != creature_layers::BodyAction::Phase::Loop || body.animations[1] != creature_layers::animations::k_Poo)
		{
			return;
		}
		if (++played.squatTurns < creature_fart::k_SquatTurnsPerLump)
		{
			return;
		}
		played.squatTurns = 0;
		const auto rigId = creature::GetRigId(creature.species);
		auto bottom = transform.position;
		if (rigs.Contains(rigId) && rigs.Handle(rigId)->actionPoints.has_value() &&
		    rigs.Handle(rigId)->actionPoints->groin < pose.current.size())
		{
			bottom = glm::vec3(pose.current.at(rigs.Handle(rigId)->actionPoints->groin)[3]);
		}
		fired = bottom;
	}();
	return fired;
}

/// One creature's squat counted, and the lump or fart it lets out when one comes
void SquatOf(ecs::Registry& registry, entt::entity entity)
{
	if (const auto bottom = SquatTurnOf(registry, entity); bottom.has_value() && Locator::creatureMindSystem::has_value())
	{
		Locator::creatureMindSystem::value().SquatFires(entity, *bottom);
	}
}
} // namespace

void CreatureAnimationSystem::TraceClip(entt::entity creature, CreatureAnimation& animation, const creature::CreatureRig& rig,
                                        const creature_morph::Morph& morph)
{
	// The body action as the turn starts, with what was asked of it since the last turn, against how it was left
	const auto now = creature_layers::CurrentAnimation(animation.body);
	const auto found = _tracedClips.find(creature);
	if (found == _tracedClips.end() || (found->second.animation == now && animation.body.timeMs >= found->second.timeMs))
	{
		return;
	}
	const auto* was = AnimationOf(animation, rig, morph, found->second.animation);
	const auto length = was != nullptr ? static_cast<float>(was->duration) : 0.0f;
	if (const auto logger = spdlog::get("game"))
	{
		logger->info(
		    "Creature clip: creature {} turn {}: animation {} at {:.0f} of {:.0f} ms, then animation {} at {:.0f} ms{}",
		    entt::to_integral(creature), game_clock::Turn(), found->second.animation, found->second.timeMs, length, now,
		    animation.body.timeMs, found->second.timeMs + 1.0f < length ? " (cut)" : "");
	}
}

CreatureAnimationSystem::TurnMoments CreatureAnimationSystem::AdvanceTurn()
{
	const auto& lookup = std::as_const(Locator::entitiesRegistry::value());
	// Each body moves on by the whole milliseconds it lives this turn, its animations at the rate of the size it is
	// drawn at (the pen's in its pen). What each layer passed is where the turn's sounds are to be found
	TurnMoments moments;
	lookup.Each<const Creature, const CreatureMorph, const CreatureAnimation, const Transform>(
	    [this, &moments](entt::entity entity, const auto&...) {
		    if (auto passed = AdvanceTurnOf(entity))
		    {
			    moments.emplace_back(entity, std::move(*passed));
		    }
	    },
	    entt::exclude<Unavailable>);
	return moments;
}

std::optional<creature_layers::TurnPassed> CreatureAnimationSystem::AdvanceTurnOf(entt::entity entity)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	if (!registry.Valid(entity) || !lookup.AllOf<Creature, CreatureMorph, CreatureAnimation, Transform>(entity) ||
	    lookup.AllOf<Unavailable>(entity))
	{
		return std::nullopt;
	}
	const auto& rigs = Locator::resources::value().GetCreatureRigs();
	const auto msPerTurn = static_cast<int32_t>(game_clock::MsPerTurn());
	const bool traceClips = debug_env::CreatureClipTrace();
	const auto& creature = lookup.Get<const Creature>(entity);
	const auto& morph = lookup.Get<const CreatureMorph>(entity);
	const auto& played = lookup.Get<const CreatureAnimation>(entity);
	const auto& transform = lookup.Get<const Transform>(entity);
	std::optional<creature_layers::TurnPassed> passed;
	[&]() {
		// First its breath goes a step of the way to the one it is to come to
		if (played.breathTarget > 0.0f)
		{
			auto& breathing = registry.Get<CreatureAnimation>(entity);
			const auto resting = creature_animation::BreathPeriod(ecs::creature_pose::DrawnSize(lookup, entity));
			breathing.breathPeriod = creature_animation::EaseBreath(
			    breathing.breathPeriod, breathing.breathTarget,
			    game_clock::TicksForSeconds(creature_animation::BreathEaseSeconds(breathing.breathTarget, resting)));
		}
		const auto rigId = creature::GetRigId(creature.species);
		if (RestIsStale(played, morph.revision) || !rigs.Contains(rigId))
		{
			return;
		}
		const auto clock = creature_turn_pose::ClockOfTurn(
		    played.playbackScale, msPerTurn, ecs::creature_pose::DrawnSize(lookup, entity), played.realSpeed, false);
		const auto before = played.body;
		auto& animation = registry.Get<CreatureAnimation>(entity);
		if (traceClips)
		{
			TraceClip(entity, animation, *rigs.Handle(rigId), morph.drawn);
		}
		passed = AdvanceTurnLayers(animation, *rigs.Handle(rigId), morph.drawn, transform, creature.size, clock,
		                           FightLookOf(lookup, entity));
		// A readout at run time, off by default (OPENBLACK_CREATURE_LOOK_TRACE): where the head looks, every 10 turns
		if (static const bool traceLook = debug_env::CreatureLookTrace(); traceLook && game_clock::Turn() % 10 == 0)
		{
			if (auto logger = spdlog::get("game"); logger != nullptr)
			{
				const auto& at = animation.lookAt;
				SPDLOG_LOGGER_INFO(
				    logger, "Creature {} looks at {}, head turn {:.1f} tilt {:.1f}, turn {}", entt::to_integral(entity),
				    at.has_value() ? fmt::format("({:.1f}, {:.1f}, {:.1f})", at->x, at->y, at->z) : std::string("nothing"),
				    glm::degrees(animation.yaw.angle), glm::degrees(animation.pitch.angle), game_clock::Turn());
			}
		}
		if (traceClips)
		{
			_tracedClips[entity] = {.animation = creature_layers::CurrentAnimation(animation.body),
			                        .timeMs = animation.body.timeMs};
		}
		// A sleep's body closes the eyes as it starts to loop and opens them as its end starts
		if (const auto eyes = creature_layers::SleepEyes(before, animation.body);
		    eyes.has_value() && lookup.AllOf<CreatureEyes>(entity))
		{
			registry.Get<CreatureEyes>(entity).mode = *eyes;
		}
	}();
	return passed;
}

void CreatureAnimationSystem::PoseTurnOf(std::span<const entt::entity> creatures, const TurnInputs& inputs)
{
	// PoseTurn's parts as it orders them, each part one creature at a time in the turn's order (issue #6)
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	const auto available = [&lookup](entt::entity entity) {
		return lookup.Valid(entity) && !lookup.AllOf<Unavailable>(entity);
	};
	for (const auto entity : creatures)
	{
		if (available(entity) && lookup.AllOf<Creature, CreatureMorph>(entity))
		{
			RefreshDrawnOf(registry, entity);
		}
	}
	const auto msPerTurn = static_cast<int32_t>(game_clock::MsPerTurn());
	for (const auto entity : creatures)
	{
		if (lookup.Valid(entity) && lookup.AllOf<CreatureEyes>(entity))
		{
			BlinkOf(registry, entity, msPerTurn);
		}
	}
	// the eyes of what is no creature (a falling creature's copy) after, in the registry's order
	lookup.Each<const CreatureEyes>([&registry, &lookup, msPerTurn](entt::entity entity, const CreatureEyes&) {
		if (!lookup.AllOf<Creature>(entity))
		{
			BlinkOf(registry, entity, msPerTurn);
		}
	});
	for (const auto entity : creatures)
	{
		if (available(entity) && lookup.AllOf<Creature, CreatureAnimation>(entity))
		{
			SwayOf(registry, entity, msPerTurn);
		}
	}
	if (_sparklesShown)
	{
		AddAlignmentMotes(lookup);
	}
	if (Locator::creatureSkinSystem::has_value())
	{
		Locator::creatureSkinSystem::value().BleedTurn();
	}
	AddPukeDrops(lookup);
	CountSquatTurns(Locator::entitiesRegistry::value());
	std::vector<std::pair<entt::entity, std::vector<glm::mat4>>> posed;
	for (const auto entity : creatures)
	{
		if (available(entity) && lookup.AllOf<Creature, CreatureAnimation, Transform>(entity))
		{
			if (auto bones = PosedAtEnd(registry, entity, inputs))
			{
				posed.emplace_back(entity, std::move(*bones));
			}
		}
	}
	for (auto& [entity, bones] : posed)
	{
		auto* pose = registry.TryGet<CreatureTurnPose>(entity);
		creature_turn_pose::Advance(pose != nullptr ? *pose : registry.AssignState<CreatureTurnPose>(entity), std::move(bones));
	}
	PlaceCarriedCreatures(inputs);
}

void CreatureAnimationSystem::RefreshDrawnOf(ecs::Registry& registry, entt::entity entity)
{
	const auto& lookup = std::as_const(registry);
	auto& morph = registry.Get<CreatureMorph>(entity);
	// the turn writes its weak to strong target from its strength again, over the one it was made with
	if (lookup.AllOf<CreatureMadeWeakStrong>(entity))
	{
		registry.RemoveState<CreatureMadeWeakStrong>(entity);
	}
	const auto target = ecs::creature_pose::TargetMorph(lookup, entity);
	const auto refresh = creature_morph::RefreshDrawn(morph.drawn, target);
	morph.drawn = refresh.drawn;
	if (refresh.animations)
	{
		++morph.revision;
	}
}

void CreatureAnimationSystem::BlinkOf(ecs::Registry& registry, entt::entity entity, int32_t msPerTurn)
{
	const auto& lookup = std::as_const(registry);
	const auto* played = lookup.TryGet<const CreatureAnimation>(entity);
	const auto livedMs = creature_turn_pose::LivedMs(played != nullptr ? played->playbackScale : 1.0f, msPerTurn);
	auto& eyes = registry.Get<CreatureEyes>(entity);
	eyes.turnMs = livedMs;
	eyes.blink = creature_eyes::AdvanceBlink(
	    eyes.blink, livedMs, [](uint32_t range) { return game_random::LocalRand(static_cast<int32_t>(range)); });
}

void CreatureAnimationSystem::SwayOf(ecs::Registry& registry, entt::entity entity, int32_t msPerTurn)
{
	const auto& lookup = std::as_const(registry);
	const auto& played = lookup.Get<const CreatureAnimation>(entity);
	auto& sway = registry.Get<CreatureAnimation>(entity).sway;
	sway.frameSeconds = static_cast<float>(creature_turn_pose::LivedMs(played.playbackScale, msPerTurn)) * 0.001f;
	if (sway.active)
	{
		creature_sway::Step(sway, glm::vec3(0.0f), sway.frameSeconds, SwayMass(lookup, entity));
	}
}

std::optional<std::vector<glm::mat4>> CreatureAnimationSystem::PosedAtEnd(ecs::Registry& registry, entt::entity entity,
                                                                          const TurnInputs& inputs)
{
	const auto& played = std::as_const(registry).Get<const CreatureAnimation>(entity);
	const auto found = std::ranges::find(inputs, entity, &TurnInputs::value_type::first);
	const auto& atEnd =
	    found != inputs.end() ? found->second : CreatureAnimationInputs {.body = played.body, .slots = played.slots};
	return PosedInWorld(registry, entity, atEnd);
}

void CreatureAnimationSystem::PoseTurn(const TurnInputs& inputs)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	// First the shape the body is drawn with takes the attributes the turn has left it, once a turn and before the
	// pose: an axis is redrawn when it is 0.03 or more from what is drawn, and is drawn as it is until then
	lookup.Each<const Creature, const CreatureMorph>(
	    [&registry, &lookup](entt::entity entity, const Creature&, const CreatureMorph&) {
		    auto& morph = registry.Get<CreatureMorph>(entity);
		    // the turn writes its weak to strong target from its strength again, over the one it was made with
		    if (lookup.AllOf<CreatureMadeWeakStrong>(entity))
		    {
			    registry.RemoveState<CreatureMadeWeakStrong>(entity);
		    }
		    const auto target = ecs::creature_pose::TargetMorph(lookup, entity);
		    const auto refresh = creature_morph::RefreshDrawn(morph.drawn, target);
		    morph.drawn = refresh.drawn;
		    if (refresh.animations)
		    {
			    ++morph.revision;
		    }
	    },
	    entt::exclude<Unavailable>);
	// Then the eyes blink by the milliseconds the creature lives this turn, after its mind has set how slowly they blink:
	// the wait until the next blink is drawn from the game's local stream
	const auto msPerTurn = static_cast<int32_t>(game_clock::MsPerTurn());
	lookup.Each<const CreatureEyes>([&registry, &lookup, msPerTurn](entt::entity entity, const CreatureEyes&) {
		const auto* played = lookup.TryGet<const CreatureAnimation>(entity);
		const auto livedMs = creature_turn_pose::LivedMs(played != nullptr ? played->playbackScale : 1.0f, msPerTurn);
		auto& eyes = registry.Get<CreatureEyes>(entity);
		eyes.turnMs = livedMs;
		eyes.blink = creature_eyes::AdvanceBlink(
		    eyes.blink, livedMs, [](uint32_t range) { return game_random::LocalRand(static_cast<int32_t>(range)); });
	});
	// The sway's spring takes the seconds the creature lives this turn, which a kick later in the turn reads, and while
	// it sways is stepped once before the pose. Nothing in the game drags it by the leash, so nothing pushes it here
	lookup.Each<const Creature, const CreatureAnimation>(
	    [&registry, &lookup, msPerTurn](entt::entity entity, const Creature&, const CreatureAnimation& played) {
		    auto& sway = registry.Get<CreatureAnimation>(entity).sway;
		    sway.frameSeconds = static_cast<float>(creature_turn_pose::LivedMs(played.playbackScale, msPerTurn)) * 0.001f;
		    if (sway.active)
		    {
			    creature_sway::Step(sway, glm::vec3(0.0f), sway.frameSeconds, SwayMass(lookup, entity));
		    }
	    },
	    entt::exclude<Unavailable>);
	// Then, before the new pose, the motes or the smoke of the creatures that look good or evil, unless turned off
	if (_sparklesShown)
	{
		AddAlignmentMotes(lookup);
	}
	// then the trails of blood the bleeding wounds run take their step down the skin
	if (Locator::creatureSkinSystem::has_value())
	{
		Locator::creatureSkinSystem::value().BleedTurn();
	}
	// and the sick of the creatures being sick, and the lumps of those squatting
	AddPukeDrops(lookup);
	CountSquatTurns(Locator::entitiesRegistry::value());
	// The body as it plays at the turn's end, placed in the world where the turn leaves it, at the scale it is drawn at,
	// leaned onto the land there.
	// The pose is sampled, not advanced: the turn's advance has just moved the animations on. A body that can't be
	// sampled (no rig, no skeleton yet, or a different number of bones) keeps the pose the frames last gave it
	std::vector<std::pair<entt::entity, std::vector<glm::mat4>>> posed;
	lookup.Each<const Creature, const CreatureAnimation, const Transform>(
	    [&registry, &inputs, &posed](entt::entity entity, const Creature&, const CreatureAnimation& played, const Transform&) {
		    const auto found = std::ranges::find(inputs, entity, &TurnInputs::value_type::first);
		    const auto& atEnd =
		        found != inputs.end() ? found->second : CreatureAnimationInputs {.body = played.body, .slots = played.slots};
		    if (auto bones = PosedInWorld(registry, entity, atEnd))
		    {
			    posed.emplace_back(entity, std::move(*bones));
		    }
	    },
	    entt::exclude<Unavailable>);
	// Written once the walk is done, so that the first pose's new storage is not made while the creatures are walked
	for (auto& [entity, bones] : posed)
	{
		auto* pose = registry.TryGet<CreatureTurnPose>(entity);
		creature_turn_pose::Advance(pose != nullptr ? *pose : registry.AssignState<CreatureTurnPose>(entity), std::move(bones));
	}
	PlaceCarriedCreatures(inputs);
}

void CreatureAnimationSystem::PlaceCarriedCreatures(const TurnInputs& inputs)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	// A creature another one holds is placed once its holder has its pose for the turn: its own origin at the grasp
	// point of the holder's hand in that pose (the mean of the ends under the hand), its own heading kept; then it is
	// posed there itself, in place of the pose it took where it was
	std::vector<entt::entity> carried;
	lookup.Each<const HeldByCreature, const Creature>(
	    [&carried](entt::entity entity, const HeldByCreature&, const Creature&) { carried.push_back(entity); });
	for (const auto entity : carried)
	{
		PlaceCarriedOne(entity, inputs);
	}
}

void CreatureAnimationSystem::PlaceCarriedOne(entt::entity entity, const TurnInputs& inputs)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	if (!registry.Valid(entity) || !lookup.AllOf<HeldByCreature, Creature>(entity))
	{
		return;
	}
	{
		const auto holder = lookup.Get<const HeldByCreature>(entity).creature;
		const auto* grip = registry.Valid(holder) ? lookup.TryGet<const CreatureHeldObject>(holder) : nullptr;
		const auto* holderPose = registry.Valid(holder) ? lookup.TryGet<const CreatureTurnPose>(holder) : nullptr;
		const auto* holderBody = registry.Valid(holder) ? lookup.TryGet<const CreatureAnimation>(holder) : nullptr;
		auto* transform = registry.TryGet<Transform>(entity);
		if (grip == nullptr || grip->object != entity || holderPose == nullptr || !creature_turn_pose::HasPose(*holderPose) ||
		    holderBody == nullptr || transform == nullptr)
		{
			return;
		}
		const auto grasp = creature_hold::CarriedCreatureOrigin(holderBody->skeleton.parents,
		                                                        creature_turn_pose::Safe(*holderPose), grip->bone);
		if (!grasp.has_value())
		{
			return;
		}
		transform->position = *grasp;
		const auto* played = lookup.TryGet<const CreatureAnimation>(entity);
		auto* pose = registry.TryGet<CreatureTurnPose>(entity);
		if (played == nullptr || pose == nullptr)
		{
			return;
		}
		const auto found = std::ranges::find(inputs, entity, &TurnInputs::value_type::first);
		const auto& atEnd =
		    found != inputs.end() ? found->second : CreatureAnimationInputs {.body = played->body, .slots = played->slots};
		if (auto bones = PosedInWorld(registry, entity, atEnd))
		{
			pose->current = std::move(*bones);
		}
	}
}

void CreatureAnimationSystem::PoseCreature(entt::entity creature, const TurnInputs& inputs)
{
	// One creature's pose for the turn, in its own body's update: its drawn shape takes the turn's attributes, its eyes
	// blink, it sways, it is posed as it plays at the turn's end, and then a creature it holds is placed at its grasp
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	if (!registry.Valid(creature) || lookup.AllOf<Unavailable>(creature) || !lookup.AllOf<Creature>(creature))
	{
		return;
	}
	if (lookup.AllOf<CreatureMorph>(creature))
	{
		RefreshDrawnOf(registry, creature);
	}
	const auto msPerTurn = static_cast<int32_t>(game_clock::MsPerTurn());
	if (lookup.AllOf<CreatureEyes>(creature))
	{
		BlinkOf(registry, creature, msPerTurn);
	}
	if (lookup.AllOf<CreatureAnimation>(creature))
	{
		SwayOf(registry, creature, msPerTurn);
	}
	// then, before its new pose, from the one it was given the turn before: its motes or smoke, unless turned off, its
	// trails of blood, its sick and its squat
	if (_sparklesShown)
	{
		MotesOf(lookup, creature);
	}
	if (Locator::creatureSkinSystem::has_value())
	{
		Locator::creatureSkinSystem::value().BleedTurnOf(creature);
	}
	PukeOf(lookup, creature);
	SquatOf(registry, creature);
	if (lookup.AllOf<CreatureAnimation, Transform>(creature))
	{
		if (auto bones = PosedAtEnd(registry, creature, inputs))
		{
			auto* pose = registry.TryGet<CreatureTurnPose>(creature);
			creature_turn_pose::Advance(pose != nullptr ? *pose : registry.AssignState<CreatureTurnPose>(creature),
			                            std::move(*bones));
		}
	}
	std::vector<entt::entity> carried;
	lookup.Each<const HeldByCreature, const Creature>(
	    [&carried, creature](entt::entity entity, const HeldByCreature& by, const Creature&) {
		    if (by.creature == creature)
		    {
			    carried.push_back(entity);
		    }
	    });
	for (const auto entity : carried)
	{
		PlaceCarriedOne(entity, inputs);
	}
}

void CreatureAnimationSystem::PoseTurnShared()
{
	// What PoseTurn does once for every creature: the eyes of what is no creature (a falling creature's copy)
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	const auto msPerTurn = static_cast<int32_t>(game_clock::MsPerTurn());
	lookup.Each<const CreatureEyes>([&registry, &lookup, msPerTurn](entt::entity entity, const CreatureEyes&) {
		if (!lookup.AllOf<Creature>(entity))
		{
			BlinkOf(registry, entity, msPerTurn);
		}
	});
}

std::optional<std::vector<glm::mat4>> CreatureAnimationSystem::PosedInWorld(ecs::Registry& registry, entt::entity entity,
                                                                            const components::CreatureAnimationInputs& atEnd)
{
	const auto& lookup = std::as_const(registry);
	const auto* creature = lookup.TryGet<const Creature>(entity);
	const auto* played = lookup.TryGet<const CreatureAnimation>(entity);
	const auto* transform = lookup.TryGet<const Transform>(entity);
	if (creature == nullptr || played == nullptr || transform == nullptr || played->boneMatrices.empty())
	{
		return std::nullopt;
	}
	// The body as it plays, placed in the world where it stands, at the scale it is drawn at, leaned onto the land there.
	// A body that can't be sampled (no rig, no skeleton yet, or a different number of bones) keeps the pose the frames
	// last gave it
	const auto& rigs = Locator::resources::value().GetCreatureRigs();
	auto bones = played->boneMatrices;
	const auto rigId = creature::GetRigId(creature->species);
	const auto* morph = lookup.TryGet<const CreatureMorph>(entity);
	if (morph != nullptr && !played->skeleton.Empty() && rigs.Contains(rigId))
	{
		auto sampled = SampleBody(registry.Get<CreatureAnimation>(entity), *rigs.Handle(rigId), morph->drawn, atEnd.body,
		                          atEnd.slots, ecs::creature_pose::DrawnSize(lookup, entity), transform->rotation,
		                          ecs::creature_hold_pose::HoldingHandOf(lookup, entity));
		if (sampled.size() == bones.size())
		{
			bones = std::move(sampled);
		}
	}
	const auto world = ecs::creature_pose::LeanedModel(lookup, entity, transform->position, transform->rotation,
	                                                   ecs::creature_pose::DrawnScale(lookup, entity));
	return creature_turn_pose::InWorld(bones, world);
}

void CreatureAnimationSystem::PoseNow(entt::entity creature)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(creature))
	{
		return;
	}
	const auto* played = std::as_const(registry).TryGet<const CreatureAnimation>(creature);
	if (played == nullptr)
	{
		return;
	}
	auto bones = PosedInWorld(registry, creature, CreatureAnimationInputs {.body = played->body, .slots = played->slots});
	if (!bones.has_value())
	{
		return;
	}
	auto* pose = registry.TryGet<CreatureTurnPose>(creature);
	creature_turn_pose::Advance(pose != nullptr ? *pose : registry.AssignState<CreatureTurnPose>(creature), std::move(*bones));
}

bool CreatureAnimationSystem::IgnoresKick(const creature_layers::BodyAction& body, std::optional<creature_fight::State> fight,
                                          bool turningOrSteppingOff)
{
	using creature_fight::State;
	if (fight == State::Faint || fight == State::Lying || fight == State::GetUp)
	{
		return true;
	}
	// A held action plays a start, a loop and an end; a fight shows its moves the same way, timed by the fight
	const bool held = body.kind == creature_layers::BodyAction::Kind::Sequence && !body.timedByPlayer;
	return held || turningOrSteppingOff;
}

void CreatureAnimationSystem::KickSway(entt::entity creature, glm::vec3 force, glm::vec3 point)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	if (!lookup.Valid(creature) || !lookup.AllOf<Creature, CreatureAnimation>(creature))
	{
		return;
	}
	const auto* fighting = lookup.TryGet<const CreatureFighting>(creature);
	const auto* locomotion = lookup.TryGet<const CreatureLocomotion>(creature);
	const bool turning = locomotion != nullptr && (locomotion->motion == CreatureLocomotion::Motion::Turning ||
	                                               locomotion->motion == CreatureLocomotion::Motion::Stepping);
	auto& animation = registry.Get<CreatureAnimation>(creature);
	if (IgnoresKick(animation.body, fighting != nullptr ? std::optional(fighting->fighter.state) : std::nullopt, turning))
	{
		return;
	}
	// The height of the point above the land under it picks the upper or the lower body
	const float ground =
	    Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetHeightAt(glm::vec2(point.x, point.z)) : 0.0f;
	creature_sway::Kick(animation.sway, force, point.y - ground,
	                    creature_sway::k_UpperHeightPerSize * ecs::creature_pose::DrawnSize(lookup, creature),
	                    SwayMass(lookup, creature));
}

namespace
{
/// A creature's animation blended as its body is drawn, if it has the animation and has been posed
const Animation* PosedAnimationOf(entt::entity creature, size_t index)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto* body = registry.TryGet<const Creature>(creature);
	const auto* morph = registry.TryGet<const CreatureMorph>(creature);
	auto* animation = registry.TryGet<CreatureAnimation>(creature);
	if (body == nullptr || morph == nullptr || animation == nullptr || animation->skeleton.Empty())
	{
		return nullptr;
	}
	const auto& rigs = Locator::resources::value().GetCreatureRigs();
	const auto rigId = creature::GetRigId(body->species);
	if (!rigs.Contains(rigId))
	{
		return nullptr;
	}
	return AnimationOf(*animation, *rigs.Handle(rigId), morph->drawn, index);
}
} // namespace

std::optional<glm::vec3> CreatureAnimationSystem::BoneInAnimation(entt::entity creature, size_t animation, float timeMs,
                                                                  uint32_t bone, bool mirrored)
{
	const auto* played = PosedAnimationOf(creature, animation);
	const auto* stand = PosedAnimationOf(creature, creature_layers::animations::k_Stand);
	if (played == nullptr || stand == nullptr)
	{
		return std::nullopt;
	}
	const auto& body = Locator::entitiesRegistry::value().Get<CreatureAnimation>(creature);
	if (bone >= body.skeleton.parents.size())
	{
		return std::nullopt;
	}
	const auto time = static_cast<uint32_t>(std::clamp(timeMs, 0.0f, static_cast<float>(std::max(played->duration, 1u) - 1)));
	const auto poses = skeletal_animation::SampleCycle(
	    *played, *stand, time, body.skeleton, mirrored ? std::span<const uint32_t>(body.mirror) : std::span<const uint32_t> {},
	    body.bear);
	const auto matrices = skeletal_animation::ComposeBoneMatrices(poses, body.skeleton.parents);
	return bone < matrices.size() ? std::optional(glm::vec3(matrices[bone][3])) : std::nullopt;
}

bool CreatureAnimationSystem::RestIsStale(const CreatureAnimation& animation, uint32_t revision)
{
	return animation.builtRevision != revision || animation.skeleton.Empty();
}

bool CreatureAnimationSystem::EnsurePosed(entt::entity entity)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(entity))
	{
		return false;
	}
	const auto* creature = registry.TryGet<const Creature>(entity);
	return creature != nullptr && EnsurePosedAs(entity, creature->species);
}

bool CreatureAnimationSystem::EnsurePosedAs(entt::entity entity, CreatureType species)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto* morph = registry.TryGet<const CreatureMorph>(entity);
	auto* animation = registry.TryGet<CreatureAnimation>(entity);
	if (morph == nullptr || animation == nullptr)
	{
		return false;
	}
	auto& resources = Locator::resources::value();
	const auto& meshes = resources.GetMeshes();
	const auto& rigs = resources.GetCreatureRigs();
	const auto bodyMeshes =
	    creature_morph::MeshesOf(species, morph->drawn, [&meshes](entt::id_type id) { return meshes.Contains(id); });
	if (!meshes.Contains(bodyMeshes.base))
	{
		return false;
	}
	if (!RestIsStale(*animation, morph->revision))
	{
		return true;
	}
	// The rest pose and the animations follow the evil to good and thin to fat axes
	const auto base = meshes.Handle(bodyMeshes.base);
	const auto rigId = creature::GetRigId(species);
	const CreatureRig* rig = rigs.Contains(rigId) ? &*rigs.Handle(rigId) : nullptr;
	const auto evilGood = meshes.Handle(bodyMeshes.evilGood);
	const auto thinFat = meshes.Handle(bodyMeshes.thinFat);
	const auto rest =
	    creature_animation::BlendRest(base->GetBoneMatrices(), evilGood->GetBoneMatrices(), std::abs(morph->drawn.evilGood),
	                                  thinFat->GetBoneMatrices(), std::abs(morph->drawn.thinFat));
	animation->skeleton = skeletal_animation::Skeleton::FromRestMatrices(base->GetBoneParents(), rest);
	animation->animations.clear();
	animation->pairBlend.reset();
	animation->builtRevision = morph->revision;
	animation->boneMatrices = rest;
	// Each bone's mirror as the species' file has it, else as the rest pose pairs the bones
	auto fromFile = rig != nullptr ? rig->MirrorBones(rest.size()) : std::nullopt;
	animation->mirror = fromFile.has_value() ? std::move(*fromFile) : skeletal_animation::MirrorJoints(rest);
	animation->bear =
	    rig != nullptr && rig->IsBear(rest.size(), species == CreatureType::BrownBear || species == CreatureType::PolarBear);
	return true;
}

std::optional<float> CreatureAnimationSystem::AnimationDuration(entt::entity creature, size_t animation)
{
	const auto* played = PosedAnimationOf(creature, animation);
	return played != nullptr ? std::optional(static_cast<float>(played->duration)) : std::nullopt;
}

namespace
{
/// A moment of the copy's time adds its sparkles to the physics' pool of puffs, as a creature's turn adds its own: its
/// alignment held between -1 and 1 (one that is not a number as -1), at its bones as it was last posed in the room
void AddCopySparkles(const ecs::Registry& registry, entt::entity entity, const CreatureCopy& copy,
                     const CreatureAnimation& animation, int32_t bones)
{
	auto alignment = copy.alignment;
	if (!(alignment > -1.0f))
	{
		alignment = -1.0f;
	}
	else if (!(alignment < 1.0f))
	{
		alignment = 1.0f;
	}
	const auto placement = ecs::DrawnBodyModel(registry, entity);
	const creature_alignment_motes::BonePoint bonePoint = [&animation, &placement](uint32_t bone) {
		return glm::vec3(creature::PosedBone(bone, animation.boneMatrices, placement)[3]);
	};
	const creature_alignment_motes::LocalRandom random = [](int32_t n) { return game_random::LocalRand(n); };
	auto* dynamics = Locator::dynamicsSystem::has_value() ? &Locator::dynamicsSystem::value() : nullptr;
	for (const auto& puff :
	     creature_alignment_motes::PuffsOf(alignment, copy.size, static_cast<uint32_t>(std::max(bones, 0)), bonePoint, random))
	{
		if (dynamics != nullptr)
		{
			dynamics->AddPuff(puff.position, puff.velocity, puff.size, puff.argb, puff.kind);
		}
	}
}

/// One of the two moments the copy makes as it is set up adds its sparkles, drawn then, each at its bone's place as the
/// moment found it
void AddStartSparkles(CreatureCopy& copy, size_t moment, const std::function<glm::vec3(uint32_t)>& bonePlace)
{
	auto* dynamics = Locator::dynamicsSystem::has_value() ? &Locator::dynamicsSystem::value() : nullptr;
	const auto& sparkles = copy.startSparkles.at(moment);
	const auto& bones = copy.startSparkleBones.at(moment);
	for (size_t i = 0; dynamics != nullptr && i < sparkles.size() && i < bones.size(); ++i)
	{
		const auto& sparkle = sparkles[i];
		dynamics->AddPuff(bonePlace(bones[i]) + sparkle.position, sparkle.velocity, sparkle.size, sparkle.argb, sparkle.kind);
	}
	copy.startSparkles.at(moment).clear();
	copy.startSparkleBones.at(moment).clear();
}
} // namespace

void CreatureAnimationSystem::UpdateCopies(uint32_t frameMs)
{
	StepCopies(frameMs, false);
}

void CreatureAnimationSystem::StartCopies()
{
	StepCopies(0, true);
}

void CreatureAnimationSystem::StepCopies(uint32_t frameMs, bool startOnly)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto& resources = Locator::resources::value();
	const auto& meshes = resources.GetMeshes();
	const auto& rigs = resources.GetCreatureRigs();
	const auto localRand = [](int32_t range) { return game_random::LocalRand(range); };
	// The copy's own hair moves on each time it is made ready to draw, by the frame's real time as inside the temple
	const auto hairSeconds = creature_hair::RealFrameSeconds(game_clock::FrameRealMs());
	const auto prepareHair = [hairSeconds](entt::entity copy) {
		if (Locator::creatureHairSystem::has_value())
		{
			Locator::creatureHairSystem::value().UpdateCaveCopy(copy, hairSeconds);
		}
	};

	registry.Each<CreatureCopy, const CreatureMorph, CreatureAnimation, Transform>([&](entt::entity entity, CreatureCopy& copy,
	                                                                                   const CreatureMorph& shape,
	                                                                                   CreatureAnimation& animation,
	                                                                                   Transform& transform) {
		if (!EnsurePosedAs(entity, copy.species))
		{
			return;
		}
		const auto& morph = shape.drawn;
		auto* eyes = registry.TryGet<CreatureEyes>(entity);
		const auto base = meshes.Handle(
		    creature_morph::MeshesOf(copy.species, morph, [&meshes](entt::id_type id) { return meshes.Contains(id); }).base);
		const auto rigId = creature::GetRigId(copy.species);
		const CreatureRig* rig = rigs.Contains(rigId) ? &*rigs.Handle(rigId) : nullptr;
		const auto bones = static_cast<int32_t>(animation.skeleton.parents.size());
		const auto lengthOf = [&](size_t index) -> std::optional<int32_t> {
			const auto* played = rig != nullptr ? AnimationOf(animation, *rig, morph, index) : nullptr;
			return played != nullptr ? std::optional(static_cast<int32_t>(played->duration)) : std::nullopt;
		};

		// A moment of its time, in the original's order: its sparkles' draws (unless the room's start has made them),
		// its blink on the local stream, the sounds the moment before left, then its layers at its own size's rate,
		// by the frame's real time as a creature's turn moves them on by its milliseconds (its breath among them),
		// and the moments they passed are queued
		// Turning, it plays its two spins blended at the turn's time. Its rest and yawn play on the body and gesture
		// layers, and nothing else gives the copy a slot, so they are only the turn's
		const auto spinSlots = [&]() {
			animation.slots.clear();
			if (copy.turn.has_value() && copy.turn->spins.has_value())
			{
				const auto& spins = *copy.turn->spins;
				const auto time = static_cast<float>(copy.turn->timeMs);
				animation.slots.push_back({.animation = spins.from,
				                           .timeMs = time,
				                           .weight = 1.0f - spins.weight,
				                           .mirrored = false,
				                           .pair = CreatureAnimation::Slot::Pair {
				                               .to = spins.to,
				                               .weight = spins.weight,
				                               .timeMs = time,
				                               .durationMs = static_cast<uint32_t>(std::max(spins.durationMs, 0))}});
				animation.slots.push_back({.animation = spins.to, .timeMs = time, .weight = spins.weight, .mirrored = false});
			}
		};
		auto* audio = Locator::creatureAudioSystem::has_value() ? &Locator::creatureAudioSystem::value() : nullptr;
		const auto moment = [&](uint32_t milliseconds, bool sparkles) {
			if (animation.breathPeriod <= 0.0f)
			{
				animation.breathPeriod = creature_animation::BreathPeriod(copy.size);
			}
			if (sparkles)
			{
				AddCopySparkles(registry, entity, copy, animation, bones);
			}
			if (eyes != nullptr)
			{
				eyes->blink = creature_eyes::AdvanceBlink(eyes->blink, static_cast<int32_t>(milliseconds), [](uint32_t range) {
					return game_random::LocalRand(static_cast<int32_t>(range));
				});
			}
			if (audio != nullptr)
			{
				audio->PlayCopyQueued(entity, std::nullopt);
			}
			TurnPassed passed;
			if (rig != nullptr && AnimationOf(animation, *rig, morph, creature_layers::animations::k_Stand) != nullptr)
			{
				passed = AdvanceTurnLayers(
				    animation, *rig, morph, transform, copy.size,
				    creature_turn_pose::ClockFor(static_cast<int32_t>(milliseconds), copy.size, false, false), std::nullopt);
			}
			// and its turn on the spot, by its animations' whole milliseconds, its spins played as the turn leaves them
			creature_tattoo_editor::StepCopyTurn(copy.turn, copy.heading,
			                                     creature_tattoo_editor::CopyAnimationStep(copy.size, milliseconds),
			                                     lengthOf(creature_layers::animations::k_Stand).value_or(0));
			spinSlots();
			if (audio != nullptr)
			{
				audio->QueueCopyMoment(entity, passed);
			}
		};

		// Made ready to draw, the copy plays the sounds queued that lie before the game's turn fraction (taken as at
		// most 2); the rest play as its next moment starts
		const auto playDrawn = [&]() {
			if (audio != nullptr)
			{
				audio->PlayCopyQueued(entity, game_clock::TurnFraction());
			}
		};

		// Posed as it plays: its species' body, else its base mesh's rest
		const auto pose = [&]() {
			if (rig != nullptr)
			{
				animation.boneMatrices = SampleBody(animation, *rig, morph, animation.body, animation.slots, copy.size);
			}
			if (animation.boneMatrices.size() != base->GetBoneMatrices().size())
			{
				animation.boneMatrices = base->GetBoneMatrices();
			}
		};

		// The room's start: a millisecond standing, then its rest, sitting looking at the fire or asleep, and another
		// millisecond. Their draws were made as the copy was
		if (!copy.started)
		{
			moment(1, false);
			// The first moment's sparkles gather about the world's origin, every bone still at its place before the body
			// was first posed; that moment then poses it, at its place and facing the way it faced before it turned to
			// the fire, and the second moment's sparkles are at the bones of that pose
			AddStartSparkles(copy, 0, [](uint32_t) { return glm::vec3(0.0f); });
			pose();
			const auto firstPlacement = creature::PlacementMatrix(transform.position, glm::mat3(1.0f), transform.scale);
			AddStartSparkles(copy, 1, [&animation, &firstPlacement](uint32_t bone) {
				return glm::vec3(creature::PosedBone(bone, animation.boneMatrices, firstPlacement)[3]);
			});
			const auto rest = creature_tattoo_editor::CopyRestAnimations(copy.sleeping);
			if (const auto resting = creature_layers::PlaySequence(animation.body, rest[0], rest[1], rest[2]))
			{
				animation.body = *resting;
			}
			animation.lookAt = copy.sleeping ? std::nullopt : std::optional(copy.fire);
			if (eyes != nullptr)
			{
				eyes->lookAt = animation.lookAt;
			}
			moment(1, false);
			copy.started = true;
			// then made ready to draw as it rests: the sounds the drawing has reached play, then its hair is rooted on
			// that pose
			pose();
			playDrawn();
			prepareHair(entity);
		}
		if (startOnly)
		{
			return;
		}
		// A turn asked for after the room was last drawn starts now, by the lengths of the species' spins
		if (copy.turnRequested.has_value())
		{
			copy.turn = creature_tattoo_editor::StartCopyTurn(copy.heading, *copy.turnRequested, lengthOf);
			copy.turnRequested.reset();
		}
		// Each frame the room is drawn: sitting, a yawn one time in a thousand, played on top of the rest when the
		// species has it and none plays yet; then it moves on by the frame
		if (creature_tattoo_editor::CopyStartsYawn(copy.sleeping, false, localRand) && rig != nullptr &&
		    AnimationOf(animation, *rig, morph, creature_layers::animations::k_Yawn) != nullptr)
		{
			if (const auto yawn = creature_layers::PlayGesture(animation.gesture, creature_layers::animations::k_Yawn))
			{
				animation.gesture = *yawn;
			}
		}
		moment(frameMs, true);
		// Turning, it plays its two spins blended at the turn's time; it faces its heading
		spinSlots();
		transform.rotation = affine::AngleY(copy.heading);

		// Posed as it plays, drawn as posed: it has no turn poses
		pose();
		animation.drawnBones.clear();
		animation.drawnInWorld.clear();
		if (eyes != nullptr)
		{
			eyes->drawn = {};
			if (rig != nullptr && rig->eyes.has_value())
			{
				PlaceEyes(registry, entity, *eyes, *rig->eyes, morph, animation.boneMatrices, copy.size,
				          static_cast<float>(frameMs) * 0.001f);
			}
		}
		// and made ready to draw: the sounds the drawing has reached play, then its hair on the pose just made
		playDrawn();
		prepareHair(entity);
	});
}

void CreatureAnimationSystem::PoseMenuCreature(entt::entity body, uint32_t frameMs)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(body))
	{
		return;
	}
	const auto* menu = registry.TryGet<const TattooMenuCreature>(body);
	auto* animation = registry.TryGet<CreatureAnimation>(body);
	const auto* shape = registry.TryGet<const CreatureMorph>(body);
	if (menu == nullptr || animation == nullptr || shape == nullptr || !EnsurePosedAs(body, menu->shown.species))
	{
		return;
	}
	auto& resources = Locator::resources::value();
	const auto& meshes = resources.GetMeshes();
	const auto& rigs = resources.GetCreatureRigs();
	const auto species = menu->shown.species;
	const auto& morph = shape->drawn;
	const auto base = meshes.Handle(
	    creature_morph::MeshesOf(species, morph, [&meshes](entt::id_type id) { return meshes.Contains(id); }).base);
	const auto rigId = creature::GetRigId(species);
	const CreatureRig* rig = rigs.Contains(rigId) ? &*rigs.Handle(rigId) : nullptr;
	auto* eyes = registry.TryGet<CreatureEyes>(body);
	const auto size = tattoo_menu::k_Size;
	const auto ms = static_cast<float>(frameMs);
	const auto localRand = [](int32_t range) { return game_random::LocalRand(range); };

	// A moment of its time, as the cave's copy's: its breath, its sparkles' draws, its blink on the local stream, then
	// its layers at its size's rate, both of their clocks the frame's real time
	if (animation->breathPeriod <= 0.0f)
	{
		animation->breathPeriod = creature_animation::BreathPeriod(size);
	}
	animation->breathPhase = creature_animation::AdvanceBreath(animation->breathPhase, ms * 0.001f, animation->breathPeriod);
	creature_tattoo_editor::DrawCopyMoment(morph.evilGood, static_cast<int32_t>(animation->skeleton.parents.size()), localRand);
	if (eyes != nullptr)
	{
		eyes->blink = creature_eyes::AdvanceBlink(eyes->blink, static_cast<int32_t>(frameMs), [](uint32_t range) {
			return game_random::LocalRand(static_cast<int32_t>(range));
		});
	}
	// it stands at the world's origin facing as its mesh does
	const Transform transform {
	    .position = glm::vec3(menu->model[3]),
	    .rotation = glm::mat3(1.0f),
	    .scale = glm::vec3(menu->model[0][0]),
	};
	if (rig != nullptr && AnimationOf(*animation, *rig, morph, creature_layers::animations::k_Stand) != nullptr)
	{
		AdvanceLayers(*animation, *rig, morph, transform, size, FrameClock(size, ms, ms * 0.001f));
	}

	// Posed as it plays, drawn as posed: its species' body, else its base mesh's rest
	if (rig != nullptr)
	{
		animation->boneMatrices = SampleBody(*animation, *rig, morph, animation->body, animation->slots, size);
	}
	if (animation->boneMatrices.size() != base->GetBoneMatrices().size())
	{
		animation->boneMatrices = base->GetBoneMatrices();
	}
	animation->drawnBones.clear();
	animation->drawnInWorld.clear();
	if (eyes != nullptr)
	{
		eyes->drawn = {};
		if (rig != nullptr && rig->eyes.has_value())
		{
			EyesOnModel(*eyes, *rig->eyes, morph, animation->boneMatrices, menu->model, transform.rotation, size, ms * 0.001f);
		}
	}
}

void CreatureAnimationSystem::FallingCopyStep(CreatureAnimation& animation, CreatureEyes* eyes, const CreatureRig* rig,
                                              const creature_morph::Morph& morph, const Transform& transform,
                                              FallingCreature& copy, uint32_t milliseconds, const LocalRandom& localRand,
                                              CreatureTurnPose* turnPose, const glm::mat4& model)
{
	const auto ms = static_cast<float>(milliseconds);
	// the step's milliseconds, which the eyes' look moves on by while it is drawn
	copy.lastStepMs = milliseconds;
	// its breath
	if (animation.breathPeriod <= 0.0f)
	{
		animation.breathPeriod = creature_animation::BreathPeriod(copy.size);
	}
	animation.breathPhase = creature_animation::AdvanceBreath(animation.breathPhase, ms * 0.001f, animation.breathPeriod);
	// its sparkles' draws, while it is the body that sparkles, one of them picking from its body's bones
	if (copy.sparkling)
	{
		creature_tattoo_editor::DrawCopyMoment(copy.alignment, static_cast<int32_t>(animation.skeleton.parents.size()),
		                                       localRand);
	}
	// its blink
	if (eyes != nullptr)
	{
		const auto blinkRand = [&localRand](uint32_t range) { return localRand(static_cast<int32_t>(range)); };
		eyes->blink = creature_eyes::AdvanceBlink(eyes->blink, static_cast<int32_t>(milliseconds), blinkRand);
	}
	// then what it plays: its action and gesture by its animations' milliseconds, its face and head by the step's
	if (rig != nullptr && AnimationOf(animation, *rig, morph, creature_layers::animations::k_Stand) != nullptr)
	{
		const auto played =
		    magic::falling_spell::CreatureAnimationMs(static_cast<int32_t>(milliseconds), copy.size, copy.filmTimed);
		AdvanceLayers(animation, *rig, morph, transform, copy.size,
		              {.milliseconds = ms, .seconds = ms * 0.001f, .playbackMs = static_cast<float>(played)});
	}
	// and it is posed as it now plays
	if (rig != nullptr && turnPose != nullptr)
	{
		FallingCopyPose(animation, *rig, morph, transform, copy.size, model, *turnPose);
	}
}

void CreatureAnimationSystem::FallingCopyStart(CreatureAnimation& animation, CreatureEyes* eyes, const CreatureRig* rig,
                                               const creature_morph::Morph& morph, const Transform& transform,
                                               FallingCreature& copy, const LocalRandom& localRand, CreatureTurnPose* turnPose,
                                               const glm::mat4& model)
{
	// a first step of its time, at its size's rate, which poses it; from now on its time is the film's
	FallingCopyStep(animation, eyes, rig, morph, transform, copy,
	                static_cast<uint32_t>(magic::falling_spell::k_CreatureFirstStepMs), localRand, turnPose, model);
	copy.filmTimed = true;
	// its look reset: the head straight and still, looking nowhere, the face relaxed, and the body standing from the
	// start
	animation.yaw = {};
	animation.pitch = {};
	animation.lookAt.reset();
	animation.face = {};
	animation.body = {};
	if (eyes != nullptr)
	{
		eyes->lookAt.reset();
	}
	// the reset poses it again
	if (rig != nullptr && turnPose != nullptr)
	{
		FallingCopyPose(animation, *rig, morph, transform, copy.size, model, *turnPose);
	}
	// then the falling action, once and not mirrored, when its species has it
	const auto action = static_cast<size_t>(magic::falling_spell::k_CreatureAction);
	if (rig != nullptr && AnimationOf(animation, *rig, morph, action) != nullptr)
	{
		if (const auto once = creature_layers::PlayOnce(animation.body, action, false))
		{
			animation.body = *once;
		}
	}
}

void CreatureAnimationSystem::FallingCopyPose(CreatureAnimation& animation, const CreatureRig& rig,
                                              const creature_morph::Morph& morph, const Transform& transform, float drawnSize,
                                              const glm::mat4& model, CreatureTurnPose& turnPose)
{
	auto sampled = SampleBody(animation, rig, morph, animation.body, animation.slots, drawnSize, transform.rotation);
	if (sampled.empty())
	{
		return;
	}
	animation.boneMatrices = std::move(sampled);
	creature_turn_pose::Advance(turnPose, creature_turn_pose::InWorld(animation.boneMatrices, model));
}

std::vector<glm::mat4> CreatureAnimationSystem::FallingCopyDrawnBones(const CreatureTurnPose& turnPose, const glm::mat4& model,
                                                                      size_t boneCount, float turnFraction)
{
	if (!creature_turn_pose::HasPose(turnPose) || turnPose.current.size() != boneCount || turnPose.previous.size() != boneCount)
	{
		return {};
	}
	return creature_turn_pose::RelativeTo(model, creature_turn_pose::Drawn(turnPose, turnFraction));
}

namespace
{
/// The falling film's copy's body and its species' rig, once its rest pose and animations are built: nothing when it is
/// not a copy or its species' body is not loaded
struct FallingCopyBody
{
	FallingCreature& copy;
	CreatureAnimation& animation;
	const CreatureMorph& shape;
	const Transform& transform;
	CreatureEyes* eyes;
	const CreatureRig* rig;
};
std::optional<FallingCopyBody> FallingCopyBodyOf(entt::entity entity)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto& lookup = std::as_const(registry);
	if (!registry.Valid(entity) || !lookup.AllOf<FallingCreature, CreatureMorph, CreatureAnimation, Transform>(entity))
	{
		return std::nullopt;
	}
	const auto species = lookup.Get<const FallingCreature>(entity).species;
	if (!CreatureAnimationSystem::EnsurePosedAs(entity, species))
	{
		return std::nullopt;
	}
	const auto& rigs = Locator::resources::value().GetCreatureRigs();
	const auto rigId = creature::GetRigId(species);
	return FallingCopyBody {
	    .copy = registry.Get<FallingCreature>(entity),
	    .animation = registry.Get<CreatureAnimation>(entity),
	    .shape = lookup.Get<const CreatureMorph>(entity),
	    .transform = lookup.Get<const Transform>(entity),
	    .eyes = registry.TryGet<CreatureEyes>(entity),
	    .rig = rigs.Contains(rigId) ? &*rigs.Handle(rigId) : nullptr,
	};
}

uint32_t FallingCopyRand(int32_t range)
{
	return game_random::LocalRand(range);
}

/// The poses the falling film's copy is drawn between, made the first time it is posed
CreatureTurnPose& FallingCopyPoses(entt::entity entity)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto* poses = registry.TryGet<CreatureTurnPose>(entity);
	return poses != nullptr ? *poses : registry.AssignState<CreatureTurnPose>(entity);
}
} // namespace

void CreatureAnimationSystem::StartFallingCopy(entt::entity copy)
{
	if (const auto body = FallingCopyBodyOf(copy))
	{
		auto& poses = FallingCopyPoses(copy);
		FallingCopyStart(body->animation, body->eyes, body->rig, body->shape.drawn, body->transform, body->copy,
		                 FallingCopyRand, &poses, ecs::DrawnBodyModel(std::as_const(Locator::entitiesRegistry::value()), copy));
	}
}

void CreatureAnimationSystem::AdvanceFallingCopy(entt::entity copy, uint32_t milliseconds)
{
	if (const auto body = FallingCopyBodyOf(copy))
	{
		auto& poses = FallingCopyPoses(copy);
		FallingCopyStep(body->animation, body->eyes, body->rig, body->shape.drawn, body->transform, body->copy, milliseconds,
		                FallingCopyRand, &poses, ecs::DrawnBodyModel(std::as_const(Locator::entitiesRegistry::value()), copy));
	}
}

void CreatureAnimationSystem::PrepareFallingCopy(entt::entity copy)
{
	if (const auto body = FallingCopyBodyOf(copy))
	{
		// drawn between its last two poses, as far through as the turn the film paused (the share is kept in pause)
		const auto& registry = std::as_const(Locator::entitiesRegistry::value());
		const auto* poses = registry.TryGet<const CreatureTurnPose>(copy);
		body->animation.drawnBones =
		    poses != nullptr ? FallingCopyDrawnBones(*poses, ecs::DrawnBodyModel(registry, copy),
		                                             body->animation.boneMatrices.size(), game_clock::TurnFraction())
		                     : std::vector<glm::mat4> {};
	}
}

void CreatureAnimationSystem::PlaceFallingCopyEyes(entt::entity copy)
{
	const auto body = FallingCopyBodyOf(copy);
	if (!body || body->eyes == nullptr)
	{
		return;
	}
	body->eyes->drawn = {};
	if (body->rig != nullptr && body->rig->eyes.has_value())
	{
		PlaceEyes(std::as_const(Locator::entitiesRegistry::value()), copy, *body->eyes, *body->rig->eyes, body->shape.drawn,
		          creature_turn_pose::BonesDrawn(body->animation), body->copy.size,
		          static_cast<float>(body->copy.lastStepMs) * 0.001f);
	}
}

void CreatureAnimationSystem::SetCreedPower(entt::entity creature, creature_hand_glow::Place place, float scale, float power)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(creature))
	{
		return;
	}
	auto* glows = registry.TryGet<CreatureHandGlows>(creature);
	if (glows == nullptr)
	{
		glows = &registry.Assign<CreatureHandGlows>(creature);
	}
	ApplyCreedHum(creature, creature_hand_glow::SetCreedPower(glows->glows, place, scale, power));
}

void CreatureAnimationSystem::LoadCreedPowers(
    entt::entity creature, std::span<const creature_hand_glow::SavedPower, creature_hand_glow::k_PlaceCount> powers)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(creature))
	{
		return;
	}
	auto* glows = registry.TryGet<CreatureHandGlows>(creature);
	if (glows == nullptr)
	{
		glows = &registry.Assign<CreatureHandGlows>(creature);
	}
	ApplyCreedHum(creature, creature_hand_glow::LoadCreedPowers(glows->glows, powers));
}

void CreatureAnimationSystem::ApplyCreedHum(entt::entity creature, creature_hand_glow::Hum hum)
{
	if (hum == creature_hand_glow::Hum::Unchanged || !Locator::soundTagSystem::has_value())
	{
		return;
	}
	// The creed hum: a looping 3D sound kept up at the creature while its glows have power. When they lose it, the
	// creature's hum tags go and the sound finishes the loop it is in
	constexpr int k_CreedHumSample = 166;
	if (hum == creature_hand_glow::Hum::Start)
	{
		audio::tags::Create(creature, k_CreedHumSample, true, 2, -1, false, true, audio::SfxBank::InGame, 0);
	}
	else
	{
		audio::tags::Remove(creature, k_CreedHumSample, audio::SfxBank::InGame);
	}
}

void CreatureAnimationSystem::PlayCreedEvent(entt::entity creature, int32_t event)
{
	const auto glow = creature_hand_glow::CreedEventOf(event);
	auto& registry = Locator::entitiesRegistry::value();
	if (!glow.has_value() || !registry.Valid(creature))
	{
		return;
	}
	// The glows are made on the first moment, even one that puts a glow out; the glow is set with no hum
	auto* glows = registry.TryGet<CreatureHandGlows>(creature);
	if (glows == nullptr)
	{
		glows = &registry.Assign<CreatureHandGlows>(creature);
	}
	creature_hand_glow::Set(glows->glows, glow->place, creature_hand_glow::k_CreedEventScale, glow->power);
}

std::optional<glm::vec3> CreatureAnimationSystem::AnimationTravel(entt::entity creature, size_t animation)
{
	const auto* played = PosedAnimationOf(creature, animation);
	return played != nullptr ? std::optional(played->displacement) : std::nullopt;
}

std::optional<creature_kiss::KissPoints> CreatureAnimationSystem::KissPointsOf(entt::entity creature)
{
	const auto& registry = Locator::entitiesRegistry::value();
	const auto* kind = registry.TryGet<const Creature>(creature);
	const auto* stand = PosedAnimationOf(creature, creature_layers::animations::k_Stand);
	if (kind == nullptr || stand == nullptr || !Locator::resources::has_value())
	{
		return std::nullopt;
	}
	const auto& rigs = Locator::resources::value().GetCreatureRigs();
	const auto rigId = creature::GetRigId(kind->species);
	if (!rigs.Contains(rigId) || !rigs.Handle(rigId)->actionPoints.has_value())
	{
		return std::nullopt;
	}
	const auto& rig = *rigs.Handle(rigId);
	const auto& body = registry.Get<CreatureAnimation>(creature);
	// The point it kisses with at the file's kissing moment of an animation: its lips' point on its body as it is morphed
	// and drawn, posed by the bones that move its triangle, else its head
	const auto* shape = registry.TryGet<const CreatureMorph>(creature);
	const auto morph = shape != nullptr ? shape->drawn : creature_morph::Morph {};
	const auto pointIn = [&](size_t clip) {
		const auto* played = PosedAnimationOf(creature, clip);
		if (played == nullptr)
		{
			return glm::vec3(0.0f);
		}
		const auto time =
		    static_cast<uint32_t>(std::clamp(rig.kissTimeMs, 0, static_cast<int32_t>(std::max(played->duration, 1u)) - 1));
		const auto poses = skeletal_animation::SampleCycle(*played, *stand, time, body.skeleton, {});
		const auto matrices = skeletal_animation::ComposeBoneMatrices(poses, body.skeleton.parents);
		if (rig.lip.has_value())
		{
			const auto& lip = *rig.lip;
			const auto corners = creature::PosedTriangle(lip.vertices, lip.bones, morph, matrices, glm::mat4(1.0f));
			return corners[0] + ((corners[1] - corners[0]) * lip.u) + ((corners[2] - corners[0]) * lip.v);
		}
		const auto head = rig.actionPoints->head;
		return head < matrices.size() ? glm::vec3(matrices[head][3]) : glm::vec3(0.0f);
	};
	return creature_kiss::KissPoints {.high = pointIn(creature_kiss::k_KissHigh), .low = pointIn(creature_kiss::k_KissLow)};
}

std::optional<glm::vec3> CreatureAnimationSystem::GraspInAnimation(entt::entity creature, size_t animation, float timeMs,
                                                                   uint32_t hand)
{
	const auto* played = PosedAnimationOf(creature, animation);
	const auto* stand = PosedAnimationOf(creature, creature_layers::animations::k_Stand);
	if (played == nullptr || stand == nullptr)
	{
		return std::nullopt;
	}
	const auto& body = Locator::entitiesRegistry::value().Get<CreatureAnimation>(creature);
	if (hand >= body.skeleton.parents.size())
	{
		return std::nullopt;
	}
	const auto time = static_cast<uint32_t>(std::clamp(timeMs, 0.0f, static_cast<float>(std::max(played->duration, 1u) - 1)));
	const auto poses = skeletal_animation::SampleCycle(*played, *stand, time, body.skeleton, {});
	const auto matrices = skeletal_animation::ComposeBoneMatrices(poses, body.skeleton.parents);
	return creature_turn_pose::LeafMean(body.skeleton.parents, matrices, hand);
}
