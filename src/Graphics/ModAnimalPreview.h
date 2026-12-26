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

#include <glm/vec3.hpp>

#include "ECS/Systems/ModPreviewsInterface.h"

/// The animals' preview (a list's `preview = "animal"`, docs/wiki/sdk/mods.md#settings-d22): a mod's variant drawn with
/// its own model on its base's skeleton, playing its base's stand clip, looped, turned by the mouse. It reads no game
/// state and writes none: no thing is made, the pose is the clip's at the page's time
namespace openblack::graphics
{

namespace animal_preview
{
/// The clip's place at `seconds` since the page opened, looped over its length (thousandths of a second); 0 for a
/// clip with none
[[nodiscard]] float LoopedMilliseconds(float seconds, uint32_t playTime) noexcept;

/// The camera about a model of that box, standing on the ground at its middle: its target the box's middle, its eye
/// back far enough that the box's largest side fills 60% of the view, 20 degrees up, turned by `yaw`
struct Frame
{
	glm::vec3 eye {0.0f};
	glm::vec3 target {0.0f};
};
[[nodiscard]] Frame FrameOf(glm::vec3 minimum, glm::vec3 maximum, float yaw);
} // namespace animal_preview

class ModAnimalPreview final: public ecs::systems::ModPreviewProviderInterface
{
public:
	void Draw(RenderPass view, const ecs::systems::ModPreviewRequest& request) override;
};

} // namespace openblack::graphics
