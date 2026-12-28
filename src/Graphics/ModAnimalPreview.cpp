/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModAnimalPreview.h"

#include <cmath>

#include <algorithm>
#include <string>
#include <vector>

#include <bgfx/bgfx.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "3D/L3DAnim.h"
#include "3D/L3DMesh.h"
#include "3D/SkeletalPose.h"
#include "ECS/AnimalAnimations.h"
#include "ECS/Animations.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "Graphics/RendererInterface.h"
#include "Graphics/ShaderManager.h"
#include "Locator.h"
#include "Resources/ResourcesInterface.h"

namespace openblack::graphics
{

float animal_preview::LoopedMilliseconds(float seconds, uint32_t playTime) noexcept
{
	if (playTime == 0 || !(seconds > 0.0f))
	{
		return 0.0f;
	}
	return std::fmod(seconds * 1000.0f, static_cast<float>(playTime));
}

animal_preview::Frame animal_preview::FrameOf(glm::vec3 minimum, glm::vec3 maximum, float yaw)
{
	constexpr float k_HalfView = 0.392699081699f; // 22.5 degrees: half the preview's 45
	constexpr float k_Fill = 0.6f;
	const auto size = maximum - minimum;
	const float subject = std::max({size.x, size.y, size.z, 0.05f});
	const float distance = subject / (k_Fill * 2.0f * std::tan(k_HalfView));
	const float elevation = glm::radians(20.0f);
	Frame frame;
	frame.target = (minimum + maximum) * 0.5f;
	frame.eye =
	    frame.target +
	    (glm::vec3(std::cos(elevation) * std::sin(yaw), std::sin(elevation), std::cos(elevation) * std::cos(yaw)) * distance);
	return frame;
}

void ModAnimalPreview::Draw(RenderPass view, const ecs::systems::ModPreviewRequest& request)
{
	if (!Locator::modScripts::has_value() || !Locator::resources::has_value() || !Locator::rendererInterface::has_value())
	{
		return;
	}
	// the item's variant, `<mod>:<item>`, with its own model on its base's skeleton
	const auto model = Locator::modScripts::value().VariantModel(std::string(request.mod) + ":" + std::string(request.item));
	auto& resources = Locator::resources::value();
	const auto& meshes = resources.GetMeshes();
	if (!model.has_value() || !meshes.Contains(model->mesh))
	{
		return;
	}
	const auto& mesh = *meshes.Handle(model->mesh);
	// the base's stand clip, looped at the page's time: the pose of the model's bones (none for a model with none)
	std::vector<glm::mat4> bones;
	std::vector<glm::mat4> locals;
	const auto& animations = resources.GetAnimations();
	if (const auto clip = ecs::AnimalStandClip(static_cast<AnimalInfo>(model->baseRow)); mesh.IsBoned() && clip >= 0)
	{
		if (const auto id = ecs::ClipId(static_cast<uint32_t>(clip)); animations.Contains(id))
		{
			const auto& anim = *animations.Handle(id);
			ComputePoseInto(mesh, anim, animal_preview::LoopedMilliseconds(request.seconds, anim.GetPlayTime()), bones, locals);
		}
	}
	if (bones.empty())
	{
		bones = mesh.IsBoned() ? mesh.GetBoneMatrices() : std::vector<glm::mat4> {glm::mat4(1.0f)};
	}
	// the camera framed to its box, turning with the previews' turn
	const auto box = mesh.GetBoundingBox();
	const auto frame = animal_preview::FrameOf(box.minima, box.maxima, request.yaw);
	const auto cameraView = glm::lookAt(frame.eye, frame.target, glm::vec3(0.0f, 1.0f, 0.0f));
	const auto projection = ecs::systems::PreviewProjection();
	bgfx::setViewTransform(static_cast<bgfx::ViewId>(view), glm::value_ptr(cameraView), glm::value_ptr(projection));
	// every submesh drawn as the mesh viewer draws a boned mesh, with the model pass's states and a plain depth test
	auto& renderer = Locator::rendererInterface::value();
	const auto* program = renderer.GetShaderManager().GetShader("Object");
	if (program == nullptr)
	{
		return;
	}
	RendererInterface::L3DMeshSubmitDesc desc = {};
	desc.viewId = view;
	desc.program = program;
	desc.options = {.zFunc = render_modes::ZFunc::Always,
	                .cull = render_modes::Cull::Ccw,
	                .writeAlpha = true,
	                .msaa = false,
	                .extra = BGFX_STATE_DEPTH_TEST_LESS};
	desc.modelMatrices = bones.data();
	desc.matrixCount = static_cast<uint8_t>(std::min<size_t>(bones.size(), 255));
	desc.drawAll = true;
	desc.rgba = 0xFFFFFFFF;
	for (uint8_t s = 0; s < mesh.GetNumSubMeshes(); ++s)
	{
		if (!mesh.GetSubMeshes()[s]->IsPhysics())
		{
			renderer.DrawMesh(mesh, desc, s);
		}
	}
}

} // namespace openblack::graphics
