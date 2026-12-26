/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "Animations.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <map>
#include <memory>
#include <ranges>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <fmt/format.h>
#include <glm/geometric.hpp>
#include <spdlog/spdlog.h>

#include "3D/L3DAnim.h"
#include "3D/L3DMesh.h"
#include "3D/MapCoords.h"
#include "3D/SkeletalPose.h"
#include "Audio/Services/AnimationSounds.h"
#include "Common/ChunkedCollect.h"
#include "Common/WorkerPool.h"
#include "Common/WorkerPools.h"
#include "Creature/CreatureTurnPose.h"
#include "ECS/AnimalAnimations.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/CreatureBody.h"
#include "ECS/Components/DrawPosition.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/SkeletalAnimation.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/Components/Villager.h"
#include "ECS/Registry.h"
#include "ECS/Systems/DebugHooksInterface.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "ECS/Systems/WorldEffectsInterface.h"
#include "ECS/VillagerClips.h"
#include "Graphics/PoseFit.h"
#include "Locator.h"
#include "Resources/ResourceManager.h"
#include "Resources/ResourcesInterface.h"

namespace openblack::ecs
{

using components::Mesh;
using components::SkeletalAnimation;

namespace
{
/// What the animation trace keeps between calls, in the debug hooks' store (Locator::debugHooks)
struct AnimationsDebugHooksState
{
	float traceClock {0.0f}; // OPENBLACK_ANIM_TRACE: game milliseconds since the last line
};

AnimationsDebugHooksState& AnimationsDebugHooksData()
{
	if (!Locator::debugHooks::has_value())
	{
		std::fputs("ecs::animations: no debug hooks in the locator (Locator::debugHooks)\n", stderr);
		std::abort();
	}
	return Locator::debugHooks::value().Get<AnimationsDebugHooksState>();
}

/// The worker pool the frame's clip steps are worked out on, kept with the world's effects (Locator::worldEffects): made
/// once, on the threads every pool shares; none without that store (a test), which steps them in one pass
struct AnimationsPoolState
{
	std::unique_ptr<WorkerPool> pool;
};

WorkerPool* AnimationsPool()
{
	if (!Locator::worldEffects::has_value())
	{
		return nullptr;
	}
	auto& state = Locator::worldEffects::value().Get<AnimationsPoolState>();
	if (state.pool == nullptr)
	{
		state.pool = MakeWorkerPool();
	}
	return state.pool.get();
}
} // namespace

entt::id_type ClipId(uint32_t index)
{
	return resources::HashIdentifier(index);
}

void UpdateAnimations(float milliseconds)
{
	// OPENBLACK_ANIM_TRACE=1: every 2 s of game time, how many play each clip (and at what walk speed)
	auto& traceClock = AnimationsDebugHooksData().traceClock;
	traceClock += milliseconds;
	const bool trace = traceClock >= 2000.0f && std::getenv("OPENBLACK_ANIM_TRACE") != nullptr;
	if (trace)
	{
		traceClock = 0.0f;
		std::map<int32_t, std::pair<int, float>> clips;
		Locator::entitiesRegistry::value().Each<const SkeletalAnimation>([&clips](const SkeletalAnimation& animation) {
			auto& entry = clips[animation.clipIndex];
			++entry.first;
			const float speed = animation.groundSpeed.has_value()
			                        ? map_coords::ToMetres(static_cast<int32_t>(*animation.groundSpeed)) * 10.0f
			                        : 0.0f;
			entry.second = std::max(entry.second, speed);
		});
		std::string line;
		for (const auto& [clip, entry] : clips)
		{
			line += fmt::format(" {}x{} ({:.2f} m/s)", clip, entry.first, entry.second);
		}
		if (auto logger = spdlog::get("game"); logger != nullptr)
		{
			SPDLOG_LOGGER_INFO(logger, "Anim trace:{}", line);
		}
	}

	audio::AnimationSounds::Update();
	auto& registry = Locator::entitiesRegistry::value();
	auto& resources = Locator::resources::value();
	const auto& animations = resources.GetAnimations();
	const auto& meshes = resources.GetMeshes();
	// the thing the player's hand holds, drawn in the hand
	const auto inHand = Locator::handSystem::has_value() ? Locator::handSystem::value().GetRenderHandObject() : std::nullopt;
	// the last clip's, mesh's and faded-from clip's handles, taken again only for another id (the entities of a kind
	// come together), kept by each chunk of the walk; each entity reads them through plain pointers, so the chunks on
	// the pool never share a handle's count
	struct ChunkLooks
	{
		decltype(animations.Handle(0)) clip {};
		entt::id_type clipId {0};
		decltype(meshes.Handle(0)) model {};
		entt::id_type modelId {0};
		decltype(animations.Handle(0)) oldClip {};
		entt::id_type oldClipId {0};
	};
	// a clip's sound events over a stretch it played, fired after the walk in its order
	struct SoundSpan
	{
		entt::entity entity;
		int32_t clip;
		int32_t from;
		int32_t to;
	};
	static const bool k_PoseVerify = [] {
		const char* verify = std::getenv("OPENBLACK_POSE_VERIFY");
		return verify != nullptr && verify[0] == '1';
	}();
	const auto stepOne =
	    [&](entt::entity entity, SkeletalAnimation& animation, const Mesh& mesh, ChunkLooks& looks,
	        std::vector<SoundSpan>& sounds) {
		    auto& lastClip = looks.clip;
		    auto& lastClipId = looks.clipId;
		    auto& lastModel = looks.model;
		    auto& lastModelId = looks.modelId;
		    // one lookup of each (an empty handle when the cache has none), kept for the next entity of the same ids
		    if (animation.hasClip && (!lastClip || lastClipId != animation.clip))
		    {
			    lastClip = animations.Handle(animation.clip);
			    lastClipId = animation.clip;
		    }
		    const auto* clip = animation.hasClip && lastClip ? &*lastClip : nullptr;
		    if (clip != nullptr && (!lastModel || lastModelId != mesh.id))
		    {
			    lastModel = meshes.Handle(mesh.id);
			    lastModelId = mesh.id;
		    }
		    const auto* model = clip != nullptr && lastModel ? &*lastModel : nullptr;
		    if (clip == nullptr || model == nullptr)
		    {
			    animation.pose.clear();
			    animation.locals.clear();
			    animation.poseInputs = {};
			    animation.wantedInputs = {};
			    animation.drawnPose.clear();
			    return;
		    }
		    const auto duration = static_cast<float>(clip->GetPlayTime());
		    const bool byGround =
		        animation.groundSpeed.has_value() && villager_clips::PlaysByGround(clip->GetCycleDistance(), clip->GetFlags());
		    // a villager's or an animal's clip that the test hook holds still (speed 0) stays out of the livings' play;
		    // looked up through the const registry, which makes no storage
		    const bool living = byGround || (animation.speed > 0.0f &&
		                                     std::as_const(registry).AnyOf<components::Villager, components::Animal>(entity));
		    const auto* animal = inHand == entity ? std::as_const(registry).TryGet<const components::Animal>(entity) : nullptr;
		    if (animal != nullptr && AnimalClipHeldStill(animal->type, true))
		    {
			    // an animal the player's hand holds keeps its clip where it is, and plays none of its sounds
		    }
		    else if (living)
		    {
			    // a villager's or an animal's clip plays in whole milliseconds: a villager in a moving state, or an animal
			    // that moved during the last turn, by the ground its whole speed covers, whether or not that is what it
			    // moved; otherwise by the frame's milliseconds. The clip's sound events fire over the stretches played,
			    // a held one-shot clip's every frame
			    const auto* transform = std::as_const(registry).TryGet<const components::Transform>(entity);
			    const float scale = transform != nullptr ? transform->scale.x : 1.0f;
			    const auto playTime = static_cast<int32_t>(clip->GetPlayTime());
			    const auto played = villager_clips::FramePlay(animation.groundSpeed, static_cast<uint32_t>(milliseconds), scale,
			                                                  clip->GetCycleDistance(), clip->GetFlags(), playTime);
			    const auto step =
			        villager_clips::AdvanceClip(static_cast<int32_t>(animation.time), played, playTime, clip->IsLooping());
			    for (const auto& span : step.played)
			    {
				    sounds.push_back({entity, animation.clipIndex, span.from, span.to});
			    }
			    animation.time = static_cast<float>(step.place);
		    }
		    else
		    {
			    // the other boned meshes: the time advances by the frame's milliseconds; looping clips wrap, one-shot ones
			    // stop at the end
			    const float advance = milliseconds * animation.speed;
			    const float before = animation.time;
			    animation.time += advance;
			    // the clip's sound events crossed this frame, both sides of a wrap
			    if (advance > 0.0f)
			    {
				    const auto from = static_cast<int32_t>(before);
				    const auto to = static_cast<int32_t>(animation.time);
				    if (clip->IsLooping() && duration > 0.0f && animation.time >= duration)
				    {
					    sounds.push_back({entity, animation.clipIndex, from, static_cast<int32_t>(duration)});
					    sounds.push_back(
					        {entity, animation.clipIndex, 0, static_cast<int32_t>(std::fmod(animation.time, duration))});
				    }
				    else
				    {
					    sounds.push_back({entity, animation.clipIndex, from, to});
				    }
			    }
			    if (duration > 0.0f)
			    {
				    animation.time =
				        clip->IsLooping() ? std::fmod(animation.time, duration) : std::min(animation.time, duration);
			    }
		    }
		    // the bones of the clip at this whole millisecond, unless they were last made from the same mesh, clip and
		    // millisecond (graphics::ComputePoseInto reads nothing else)
		    const SkeletalAnimation::PoseInputs inputs {
		        .mesh = &*model,
		        .clip = &*clip,
		        .meshId = mesh.id,
		        .clipId = animation.clip,
		        .milliseconds = static_cast<int32_t>(std::max(0.0f, animation.time)),
		    };
		    // made on its first read (PoseBones): an entity whose bones nothing reads this frame (off the screen, casting no
		    // shadow seen, carrying nothing) is not posed
		    animation.wantedInputs = inputs;
		    if (k_PoseVerify)
		    {
			    std::vector<glm::mat4> locals;
			    graphics::ComputePoseInto(*model, *clip, animation.time, animation.verifyPose, locals);
		    }
		    // a SuperVillager (ECS/SuperVillager.h): the clip drawn before a change is blended in for crossFadeMs, into its own
		    // bone buffer only (drawnPose); `pose` above stays the plain one
		    if (animation.crossFadeMs > 0)
		    {
			    animation.drawnPose.clear();
			    if (animation.crossFadeFrozen)
			    {
				    return; // no fade step this frame
			    }
			    auto& fade = animation.crossFade;
			    const bool fading =
			        StepCrossFade(fade, animation.clip, static_cast<int32_t>(milliseconds), animation.crossFadeMs);
			    // while there is fade left and no snap (DrawPosition::followSnap, the same flag as the yaw stage's).
			    // (openblack) a fade from a clip that is not loaded draws the plain pose
			    const auto* draw = std::as_const(registry).TryGet<const components::DrawPosition>(entity);
			    const bool snap = draw != nullptr && draw->followSnap;
			    if (fading && !snap && (!looks.oldClip || looks.oldClipId != fade.oldClip))
			    {
				    looks.oldClip =
				        animations.Contains(fade.oldClip) ? animations.Handle(fade.oldClip) : decltype(animations.Handle(0)) {};
				    looks.oldClipId = fade.oldClip;
			    }
			    if (fading && !snap && looks.oldClip)
			    {
				    graphics::ComputeBlendedPose(*model, *clip, animation.time, *looks.oldClip, fade.oldTime, fade.weight,
				                                 animation.drawnPose);
			    }
			    fade.lastTime = animation.time;
		    }
	    };
	// (openblack engine) each one's clip steps on its own: worked out on the worker pool in chunks of the storage's order,
	// the clips' sound events listed by chunk in that order and fired after, in it (their plays draw the sound library's
	// own random, in call order)
	std::vector<std::tuple<entt::entity, SkeletalAnimation*, const Mesh*>> animated;
	registry.Each<SkeletalAnimation, const Mesh>(
	    [&animated](entt::entity entity, SkeletalAnimation& animation, const Mesh& mesh) {
		    animated.emplace_back(entity, &animation, &mesh);
	    },
	    entt::exclude<components::Unavailable>);
	constexpr size_t k_Chunk = 256;
	const auto sounds = chunked::Collect<SoundSpan>(animated.size(), k_Chunk, AnimationsPool(),
	                                                [&](size_t first, size_t end, std::vector<SoundSpan>& out) {
		                                                ChunkLooks looks;
		                                                for (size_t i = first; i < end; ++i)
		                                                {
			                                                const auto& [entity, animation, mesh] = animated[i];
			                                                stepOne(entity, *animation, *mesh, looks, out);
		                                                }
	                                                });
	for (const auto& sound : sounds)
	{
		audio::AnimationSounds::Fire(sound.entity, sound.clip, sound.from, sound.to);
	}
}

const std::vector<glm::mat4>& PoseBones(const SkeletalAnimation& animation)
{
	const auto& wanted = animation.wantedInputs;
	if (wanted.mesh != nullptr && !(wanted == animation.poseInputs))
	{
		graphics::ComputePoseInto(*static_cast<const graphics::L3DMesh*>(wanted.mesh),
		                          *static_cast<const L3DAnim*>(wanted.clip), static_cast<float>(wanted.milliseconds),
		                          animation.pose, animation.locals);
		animation.poseInputs = wanted;
		// OPENBLACK_POSE_VERIFY=1: the bones made on read are the step's own, bit for bit
		if (!animation.verifyPose.empty() &&
		    (animation.verifyPose.size() != animation.pose.size() ||
		     std::memcmp(animation.verifyPose.data(), animation.pose.data(), animation.pose.size() * sizeof(glm::mat4)) != 0))
		{
			SPDLOG_LOGGER_WARN(spdlog::get("game"), "Pose verify: clip {} at {} ms: the pose made on read differs",
			                   wanted.clipId, wanted.milliseconds);
		}
	}
	return animation.pose;
}

const std::vector<glm::mat4>& LocalsOf(const SkeletalAnimation& animation)
{
	(void)PoseBones(animation);
	return animation.locals;
}

bool HasPoseNow(const SkeletalAnimation& animation)
{
	return animation.wantedInputs.mesh != nullptr || !animation.pose.empty();
}

void SetPoseInputs(SkeletalAnimation& animation, const SkeletalAnimation::PoseInputs& inputs)
{
	animation.poseInputs = inputs;
	animation.wantedInputs = inputs;
}

const std::vector<glm::mat4>& PoseRef::Bones() const
{
	return animation != nullptr ? DrawnPose(*animation) : *bones;
}

void MakeDrawnPoses(const systems::RenderContext& context, std::span<const uint8_t> drawnRows)
{
	// every drawn instance's entity with an animation: walked from the animated ones (far fewer than the instances, most
	// of which are trees), each found in the instances. The same poses are made: each is the entity's own, whatever
	// the order
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	registry.Each<const SkeletalAnimation>([&context, drawnRows](entt::entity entity, const SkeletalAnimation& animation) {
		const auto found = context.entityInstances.find(entity);
		if (found == context.entityInstances.end())
		{
			return;
		}
		const auto& instance = found->second;
		if (instance.index < drawnRows.size() && drawnRows[instance.index] == 0)
		{
			return;
		}
		(void)PoseBones(animation);
	});
}

const std::vector<glm::mat4>& DrawnPose(const SkeletalAnimation& animation)
{
	return animation.drawnPose.empty() ? PoseBones(animation) : animation.drawnPose;
}

bool StepCrossFade(components::SkeletalAnimation::CrossFade& fade, entt::id_type clip, int32_t milliseconds, int32_t fadeMs)
{
	if (!fade.hasLast)
	{
		// the first clip is only kept
		fade.hasLast = true;
		fade.lastClip = clip;
	}
	else if (fade.lastClip != clip)
	{
		// another clip: a fade from the clip and time drawn last
		fade.oldClip = fade.lastClip;
		fade.oldTime = fade.lastTime;
		fade.leftMs = fadeMs;
		fade.lastClip = clip;
		fade.weight = 1.0f;
	}
	else
	{
		// the same clip: the fade counts down
		fade.leftMs -= milliseconds;
		if (fade.leftMs < 0)
		{
			fade.leftMs = 0;
		}
		else
		{
			fade.weight = static_cast<float>(fade.leftMs) / static_cast<float>(fadeMs);
		}
	}
	return fade.leftMs != 0;
}

PoseMap PosesByInstance(const std::unordered_map<entt::entity, systems::RenderContext::EntityInstance>& entityInstances)
{
	PoseMap poses;
	Locator::entitiesRegistry::value().Each<const SkeletalAnimation>(
	    [&](entt::entity entity, const SkeletalAnimation& animation) {
		    // (made on first use: an instance not drawn is not posed)
		    if (!HasPoseNow(animation))
		    {
			    return;
		    }
		    if (const auto instance = entityInstances.find(entity); instance != entityInstances.end())
		    {
			    poses.emplace(instance->second.index, PoseRef {.animation = &animation});
		    }
	    });
	// a creature is posed by its own animations, and drawn between its last two turn poses when it has them; looked up
	// through the const registry, which makes no storage on a land without a creature (the state hash counts the
	// storages)
	std::as_const(Locator::entitiesRegistry::value())
	    .Each<const components::CreatureAnimation>([&](entt::entity entity, const components::CreatureAnimation& animation) {
		    // a body not posed yet has no drawn bones either: they are only made from a posed body
		    if (animation.boneMatrices.empty())
		    {
			    return;
		    }
		    if (const auto instance = entityInstances.find(entity); instance != entityInstances.end())
		    {
			    poses.emplace(instance->second.index, PoseRef {.bones = &creature_turn_pose::BonesDrawn(animation)});
		    }
	    });
	return poses;
}

PoseMap PosesByInstance(const systems::RenderContext& context)
{
	auto poses = PosesByInstance(context.entityInstances);
	for (const auto& [index, pose] : context.instancePoses)
	{
		poses.emplace(index, PoseRef {.bones = &pose});
	}
	return poses;
}

bool HasPose(const PoseMap& poses, uint32_t offset, uint32_t count)
{
	if (poses.empty())
	{
		return false;
	}
	return std::ranges::any_of(std::views::iota(0u, count),
	                           [&poses, offset](uint32_t i) { return poses.contains(offset + i); });
}

void UsePose(const PoseMap& poses, uint32_t instance, const graphics::L3DMesh& mesh, const glm::mat4*& matrices, uint8_t& count)
{
	const auto pose = poses.find(instance);
	// the pose is the object's own (std) mesh's; a finer drawn mesh takes its matrices by bone index, as long as it uses
	// none past them
	if (pose == poses.end())
	{
		return;
	}
	const auto& bones = pose->second.Bones();
	if (!graphics::pose_fit::PoseFits(bones.size(), mesh.GetHighestSkinnedBone()))
	{
		return;
	}
	matrices = bones.data();
	count = static_cast<uint8_t>(bones.size());
}

} // namespace openblack::ecs
