/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "ModPreviews.h"

#include <cmath>

#include <bgfx/bgfx.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Graphics/FrameBuffer.h"
#include "Graphics/Texture2D.h"

using namespace openblack::ecs::systems;

glm::vec3 openblack::ecs::systems::PreviewEye(float yaw)
{
	constexpr float k_Elevation = glm::radians(30.0f);
	const float across = k_PreviewDistance * std::cos(k_Elevation);
	return {across * std::sin(yaw), 0.5f + (k_PreviewDistance * std::sin(k_Elevation)), across * std::cos(yaw)};
}

glm::mat4 openblack::ecs::systems::PreviewView(float yaw)
{
	return glm::lookAt(PreviewEye(yaw), glm::vec3(0.0f, 0.5f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
}

glm::mat4 openblack::ecs::systems::PreviewProjection()
{
	// reversed Z, as the land's view draws (Camera's k_ReverseZMatrix): depth' = (1 - depth) / 2, the near plane at 1,
	// so the models drawn through the objects' states (their inverted depth test) show
	constexpr auto k_ReverseZ = glm::mat4(1.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 0.f, -0.5f, 0.f, 0.f, 0.f, 0.5f, 1.f);
	return k_ReverseZ * glm::perspective(glm::radians(45.0f), 1.0f, 0.1f, 100.0f);
}

ModPreviews::ModPreviews() = default;
ModPreviews::~ModPreviews() = default;

void ModPreviews::Register(std::string name, std::unique_ptr<ModPreviewProviderInterface> provider)
{
	_providers.insert_or_assign(std::move(name), std::move(provider));
}

bool ModPreviews::Has(std::string_view name) const
{
	return _providers.contains(name);
}

std::shared_ptr<const openblack::graphics::Texture2D> ModPreviews::Draw(std::string_view name, const ModPreviewRequest& request)
{
	const auto found = _providers.find(name);
	if (found == _providers.end())
	{
		return nullptr;
	}
	if (!_target)
	{
		_target = std::make_shared<graphics::FrameBuffer>("ModPreview", k_Side, k_Side, graphics::TextureFormat::RGBA8,
		                                                  graphics::TextureFormat::Depth24Stencil8);
	}
	constexpr auto k_View = graphics::k_ModPreviewPass;
	constexpr uint32_t k_ClearColour = 0x30303aff;
	const auto view = PreviewView(request.yaw);
	const auto projection = PreviewProjection();
	_target->Bind(k_View);
	// the depth cleared to the far plane's, 0 in reversed Z
	bgfx::setViewClear(static_cast<bgfx::ViewId>(k_View), BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, k_ClearColour, 0.0f, 0);
	bgfx::setViewRect(static_cast<bgfx::ViewId>(k_View), 0, 0, k_Side, k_Side);
	bgfx::setViewTransform(static_cast<bgfx::ViewId>(k_View), glm::value_ptr(view), glm::value_ptr(projection));
	bgfx::touch(static_cast<bgfx::ViewId>(k_View));
	found->second->Draw(k_View, request);
	// the colour attachment, kept alive by the target
	return {_target, &_target->GetColorAttachment()};
}
