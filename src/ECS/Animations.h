/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <span>
#include <unordered_map>
#include <vector>

#include <entt/core/fwd.hpp>
#include <entt/entity/fwd.hpp>
#include <glm/mat4x4.hpp>

#include "ECS/Components/SkeletalAnimation.h"
#include "ECS/Systems/RenderingSystemInterface.h"

namespace openblack::graphics
{
class L3DMesh;
}

namespace openblack::ecs
{

/// Skeletal animation of boned meshes (components::SkeletalAnimation): AllAnims.anm clips played on villagers and
/// animals (docs/wiki/beings/animation.md#summary).

/// The animation manager's id of the clip with that index in AllAnims.anm (the ANM_ enum of Data\AllMeshes.h)
entt::id_type ClipId(uint32_t index);

/// Advances every playing clip by that many milliseconds of game time and recomputes the poses.
void UpdateAnimations(float milliseconds);

/// A SuperVillager's fade state (SkeletalAnimation::crossFade) once a frame: the first clip is only kept; another clip
/// starts a fade from the one drawn last (old clip, its last time, fadeMs left, weight 1); the same clip counts the
/// fade down by the frame's ms (below 0: 0, else weight = left / fadeMs). True while there is fade left (the blend is
/// drawn)
bool StepCrossFade(components::SkeletalAnimation::CrossFade& fade, entt::id_type clip, int32_t milliseconds, int32_t fadeMs);

/// The plain pose of the animation's inputs this frame (SkeletalAnimation::wantedInputs): made from them on its first
/// read after the animation step, exactly as the step would have made it at once, then kept
[[nodiscard]] const std::vector<glm::mat4>& PoseBones(const components::SkeletalAnimation& animation);
/// The same pose's local matrices (made with it)
[[nodiscard]] const std::vector<glm::mat4>& LocalsOf(const components::SkeletalAnimation& animation);
/// Whether the animation has a pose this frame (as an eager step would have left one): a clip and a mesh, or one set
[[nodiscard]] bool HasPoseNow(const components::SkeletalAnimation& animation);
/// A pose made from inputs of its own (the animated statics', the villagers' souls'): kept as the pose until the next
/// animation step, as a pose written at once is
void SetPoseInputs(components::SkeletalAnimation& animation, const components::SkeletalAnimation::PoseInputs& inputs);

/// The bones the body is drawn with (RenderingSystem's instance poses, the SuperVillagers' eyes): a SuperVillager's
/// cross-faded pose while its fade is drawn (SkeletalAnimation::drawnPose), else the plain pose
[[nodiscard]] const std::vector<glm::mat4>& DrawnPose(const components::SkeletalAnimation& animation);

/// One instance's pose for the renderer: bones of their own, or an animation's drawn pose, made on first use (PoseBones)
struct PoseRef
{
	const std::vector<glm::mat4>* bones {nullptr};
	const components::SkeletalAnimation* animation {nullptr};
	[[nodiscard]] const std::vector<glm::mat4>& Bones() const;
};
/// The renderer's view of the poses: instance index -> the bones' model matrices.
using PoseMap = std::unordered_map<uint32_t, PoseRef>;
/// The poses of the rows the frame's draw reads, made now (at the end of the draw's preparation, on the logic thread)
/// so the draw only reads them: every posed entity with a drawn row
void MakeDrawnPoses(const systems::RenderContext& context, std::span<const uint8_t> drawnRows);
PoseMap PosesByInstance(const std::unordered_map<entt::entity, systems::RenderContext::EntityInstance>& entityInstances);
/// The same, with the poses of the instances that are not entities (RenderContext::instancePoses, the PSys mesh atoms)
PoseMap PosesByInstance(const systems::RenderContext& context);
/// whether any instance in [offset, offset + count) has its own pose
bool HasPose(const PoseMap& poses, uint32_t offset, uint32_t count);
/// points matrices / count at the instance's pose if it has one that fits the mesh (else leaves them)
void UsePose(const PoseMap& poses, uint32_t instance, const graphics::L3DMesh& mesh, const glm::mat4*& matrices,
             uint8_t& count);

} // namespace openblack::ecs
