/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "VillagerSoul.h"

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "3D/AllMeshes.h"
#include "3D/L3DAnim.h"
#include "3D/L3DMesh.h"
#include "3D/ObjectMatrix.h"
#include "3D/SkeletalPose.h"
#include "Common/GameRandom.h"
#include "ECS/Animations.h"
#include "ECS/Components/Alpha.h"
#include "ECS/Components/DrawPosition.h"
#include "ECS/Components/LastDrawnMatrix.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/ObjectColour.h"
#include "ECS/Components/SkeletalAnimation.h"
#include "ECS/Components/Transform.h"
#include "ECS/ObjectPlacement.h"
#include "ECS/Registry.h"
#include "ECS/Systems/WorldEffectsInterface.h"
#include "Locator.h"
#include "Resources/ResourcesInterface.h"

namespace openblack::ecs::villager_soul
{
using namespace components;

namespace
{
constexpr int32_t k_Dead1GotoHeaven = 244; ///< P_DEAD1_GOTO_HEAVEN
constexpr int32_t k_Dead1GotoHell = 245;   ///< P_DEAD1_GOTO_HELL
constexpr int32_t k_Dead2GotoHeaven = 247; ///< P_DEAD2_GOTO_HEAVEN
constexpr int32_t k_Dead2GotoHell = 248;   ///< P_DEAD2_GOTO_HELL
constexpr uint8_t k_Alpha = 105;           ///< The soul's alpha before the fade

Registry& Entities()
{
	return Locator::entitiesRegistry::value();
}

/// What this module keeps between calls (Locator::worldEffects): the souls, the newest first
struct VillagerSoulState
{
	std::vector<entt::entity> souls {};
};

VillagerSoulState* SoulsData()
{
	return Locator::worldEffects::has_value() ? &Locator::worldEffects::value().Get<VillagerSoulState>() : nullptr;
}

/// The source's current clip name is "M_P_DEAD1"
bool SourceClipIsDead1(entt::entity source)
{
	const auto* animation = Entities().TryGet<const SkeletalAnimation>(source);
	if (animation == nullptr || !animation->hasClip || !Locator::resources::has_value())
	{
		return false;
	}
	const auto& animations = Locator::resources::value().GetAnimations();
	if (!animations.Contains(animation->clip))
	{
		return false;
	}
	return animations.Handle(animation->clip)->GetName() == "M_P_DEAD1";
}

uint32_t ClipDuration(entt::id_type clip)
{
	if (!Locator::resources::has_value())
	{
		return 0;
	}
	const auto& animations = Locator::resources::value().GetAnimations();
	if (!animations.Contains(clip))
	{
		return 0;
	}
	return animations.Handle(clip)->GetPlayTime();
}
} // namespace

// ---- the pure layer ----------------------------------------------------------------------------------------------

int32_t SoulClip(bool sourceIsDead1Name, bool heavenForced, float roll)
{
	// The pair by the name, heaven when roll < 50
	const bool heaven = roll < 50.0f;
	int32_t clip =
	    sourceIsDead1Name ? (heaven ? k_Dead2GotoHeaven : k_Dead2GotoHell) : (heaven ? k_Dead1GotoHeaven : k_Dead1GotoHell);
	// heavenForced -> the heaven clip after all
	if (heavenForced)
	{
		clip = sourceIsDead1Name ? k_Dead2GotoHeaven : k_Dead1GotoHeaven;
	}
	return clip;
}

uint8_t SoulAlpha(uint32_t elapsed, uint32_t duration)
{
	// The fade starts 500 ms before the end (signed comparison)
	const auto start = static_cast<int32_t>(duration) - 500;
	const auto now = static_cast<int32_t>(elapsed);
	if (now <= start)
	{
		return k_Alpha;
	}
	// Linear from 105 to 0 over the 500 ms, each step rounded to float as in the original, then truncated
	const float x = (1.0f - static_cast<float>(now - start) * 0.002f) * 105.0f;
	return static_cast<uint8_t>(static_cast<int32_t>(x));
}

bool SoulExpired(uint32_t elapsed, uint32_t duration)
{
	// Freed 110 ms before the clip ends (signed comparison)
	return static_cast<int32_t>(elapsed) + 110 > static_cast<int32_t>(duration);
}

SoulStep StepSoul(uint32_t elapsed, uint32_t duration, uint32_t frameMilliseconds)
{
	const uint32_t now = elapsed + frameMilliseconds;
	if (SoulExpired(now, duration))
	{
		return {.elapsedMs = now, .expired = true, .alpha = 0};
	}
	return {.elapsedMs = now, .expired = false, .alpha = SoulAlpha(now, duration)};
}

// ---- the souls ---------------------------------------------------------------------------------------------------

int32_t Create(entt::entity source, MeshId mesh, bool heavenForced)
{
	auto& registry = Entities();
	const auto* transform = registry.TryGet<const Transform>(source);
	if (transform == nullptr)
	{
		return -1;
	}
	// The soul's own entity
	const auto soul = registry.Create();
	// Placed upright where the source's model was last placed, at the angle and the scale it was placed with (its last
	// draw's, or its setter's since: components::LastDrawnMatrix); a source never placed: where it is drawn
	// (DrawPosition), else its Transform, at scale 1
	if (const auto* placed = std::as_const(registry).TryGet<const LastDrawnMatrix>(source); placed != nullptr)
	{
		const glm::vec3 position(placed->cells[3]);
		registry.Assign<Transform>(soul, position, affine::AngleY(placed->yAngle), glm::vec3(placed->scale));
		object_placement::PlaceYaw(registry, soul, position, placed->yAngle, placed->scale);
	}
	else
	{
		const auto* draw = registry.TryGet<const DrawPosition>(source);
		const glm::vec3 position = draw != nullptr && draw->started ? draw->position : transform->position;
		const glm::mat3 rotation = draw != nullptr && draw->started ? draw->rotation : transform->rotation;
		registry.Assign<Transform>(soul, position, rotation, glm::vec3(1.0f));
	}
	// mesh = MeshPack[mesh] (0 out of range)
	registry.Assign<Mesh>(soul, resources::HashIdentifier(mesh), static_cast<int8_t>(0), static_cast<int8_t>(0));
	// The clip; Random(0, 100) (the CRT stream) drawn always, before the name test is used
	const bool dead1 = SourceClipIsDead1(source);
	const float roll = game_random::crt::Random(0.0f, 100.0f);
	const int32_t clip = SoulClip(dead1, heavenForced, roll);
	auto& animation = registry.Assign<SkeletalAnimation>(soul);
	animation.clip = ClipId(static_cast<uint32_t>(clip));
	animation.clipIndex = clip;
	animation.hasClip = true;
	animation.time = 0.0f;
	// White, alpha 105 / 255 in the translucent pass. (inferred) the original puts the alpha in the object colour; here
	// it goes through components::Alpha (render_modes' GlobalAlpha, the shared translucent path), ObjectColour stays white
	registry.Assign<ObjectColour>(soul);
	registry.Assign<Alpha>(soul, static_cast<float>(k_Alpha) / 255.0f);
	registry.Assign<VillagerSoul>(soul, 0u, ClipDuration(animation.clip));
	if (auto* state = SoulsData(); state != nullptr)
	{
		state->souls.insert(state->souls.begin(), soul);
	}
	return clip;
}

void Update(uint32_t frameMilliseconds)
{
	auto& registry = Entities();
	auto* resources = Locator::resources::has_value() ? &Locator::resources::value() : nullptr;
	std::vector<entt::entity> gone;
	// the souls whose drawn alpha this step moved, whose rows are written again
	std::vector<entt::entity> faded;
	registry.Each<VillagerSoul, SkeletalAnimation, Alpha, const Mesh>(
	    [&gone, &faded, frameMilliseconds, resources](entt::entity soul, VillagerSoul& record, SkeletalAnimation& animation,
	                                                  Alpha& alpha, const Mesh& mesh) {
		    const auto step = StepSoul(record.elapsedMs, record.durationMs, frameMilliseconds);
		    record.elapsedMs = step.elapsedMs;
		    if (step.expired)
		    {
			    gone.push_back(soul);
			    return;
		    }
		    // The clip's time is the soul's own, and it is posed there for this frame's draw
		    animation.time = static_cast<float>(record.elapsedMs);
		    const float drawn = static_cast<float>(step.alpha) / 255.0f;
		    if (alpha.value != drawn)
		    {
			    alpha.value = drawn;
			    faded.push_back(soul);
		    }
		    if (resources != nullptr && animation.hasClip)
		    {
			    const auto& animations = resources->GetAnimations();
			    const auto& meshes = resources->GetMeshes();
			    if (animations.Contains(animation.clip) && meshes.Contains(mesh.id))
			    {
				    const auto model = meshes.Handle(mesh.id);
				    const auto clip = animations.Handle(animation.clip);
				    graphics::ComputePoseInto(*model, *clip, animation.time, animation.pose, animation.locals);
				    // made here from its own inputs: kept as the pose until the next animation step, as it was written
				    SetPoseInputs(animation, {.mesh = &*model,
				                              .clip = &*clip,
				                              .meshId = mesh.id,
				                              .clipId = animation.clip,
				                              .milliseconds = static_cast<int32_t>(std::max(0.0f, animation.time))});
			    }
		    }
	    });
	registry.SetDirty(faded);
	for (const auto soul : gone)
	{
		registry.Destroy(soul);
	}
	// freed, it leaves the list with it; one gone some other way (the map's reset) goes too
	if (auto* state = SoulsData(); state != nullptr)
	{
		std::erase_if(state->souls, [&registry](entt::entity soul) { return !registry.Valid(soul); });
	}
	// (each soul gone was destroyed, which marks the layout itself)
}

void Clear()
{
	if (auto* state = SoulsData(); state != nullptr)
	{
		state->souls.clear();
	}
}

std::vector<entt::entity> NewestFirst()
{
	const auto* state = SoulsData();
	if (state == nullptr || !Locator::entitiesRegistry::has_value())
	{
		return {};
	}
	const auto& registry = std::as_const(Entities());
	std::vector<entt::entity> souls;
	std::ranges::copy_if(state->souls, std::back_inserter(souls),
	                     [&registry](entt::entity soul) { return registry.Valid(soul); });
	return souls;
}
} // namespace openblack::ecs::villager_soul
