/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModPlantPreview.h"

#include <cstring>

#include <algorithm>
#include <vector>

#include <entt/core/hashed_string.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include "ECS/Systems/ModPreviewsInterface.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "Graphics/GraphicsHandleBgfx.h"
#include "Graphics/RendererInterface.h"
#include "Graphics/ShaderManager.h"
#include "Graphics/ShaderProgram.h"
#include "Graphics/Texture2D.h"
#include "Locator.h"
#include "ModPlants.h"
#include "Resources/ResourcesInterface.h"

using namespace openblack;
using namespace openblack::graphics;

void ModPlantPreview::Draw(RenderPass view, const ecs::systems::ModPreviewRequest& request)
{
	if (!Locator::modScripts::has_value() || !Locator::rendererInterface::has_value() || !Locator::resources::has_value())
	{
		return;
	}
	const auto* program = Locator::rendererInterface::value().GetShaderManager().LoadOnDemand("PlantPreview");
	if (program == nullptr)
	{
		return;
	}
	// the kind picked, with its own settings as the page has them now
	const std::string id = std::string(request.mod) + ":" + std::string(request.item);
	const auto plants = Locator::modScripts::value().Plants();
	const auto found = std::ranges::find_if(plants, [&id](const mod_plants::Kind& kind) { return kind.id == id; });
	if (found == plants.end())
	{
		return;
	}
	const auto kind = mod_plants::WithKindSettings(*found, mod_plants::KindSettingsOf(request.values));
	if (!_quad.IsValid())
	{
		bgfx::VertexLayout layout;
		layout.begin().add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float).end();
		static constexpr std::array<float, 12> k_Corners = {-1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
		                                                    -1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f};
		static constexpr std::array<uint16_t, 6> k_Triangles = {0, 1, 2, 2, 1, 3};
		_quad.Reset(bgfx::createVertexBuffer(bgfx::makeRef(k_Corners.data(), sizeof(k_Corners)), layout));
		_quadIndices.Reset(bgfx::createIndexBuffer(bgfx::makeRef(k_Triangles.data(), sizeof(k_Triangles))));
		constexpr std::array<uint8_t, 4> k_White = {255, 255, 255, 255};
		_white.Reset(
		    bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RGBA8, 0, bgfx::copy(k_White.data(), sizeof(k_White))));
	}
	// its sprite, and its width for its height
	const auto& textures = Locator::resources::value().GetTextures();
	const Texture2D* sprite = nullptr;
	float aspect = 1.0f;
	if (!kind.texture.empty())
	{
		const auto textureId = entt::hashed_string((kind.mod + ":" + kind.texture).c_str()).value();
		if (textures.Contains(textureId))
		{
			sprite = &*textures.Handle(textureId);
			const auto size = sprite->GetResolution();
			aspect = size.y > 0 ? static_cast<float>(size.x) / static_cast<float>(size.y) : 1.0f;
		}
	}
	// a gentle wind along x, 4 m/s as the land's would lean it
	const glm::vec4 u_previewWind = {1.0f, 0.0f, std::min(0.03f * 4.0f, 0.35f), request.seconds};
	// reversed Z, as the previews' projection and the land's plant meshes draw (ecs::systems::PreviewProjection)
	constexpr uint64_t k_State = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_GREATER | BGFX_STATE_MSAA;
	constexpr uint16_t k_Stride = sizeof(mod_plants::PreviewPlant);
	const auto submit = [&](std::span<const mod_plants::PreviewPlant> rows, const bgfx::TextureHandle& texture,
	                        const Texture2D* image) {
		const auto count = static_cast<uint32_t>(rows.size());
		if (count == 0 || bgfx::getAvailInstanceDataBuffer(count, k_Stride) < count)
		{
			return;
		}
		bgfx::InstanceDataBuffer instances;
		bgfx::allocInstanceDataBuffer(&instances, count, k_Stride);
		std::memcpy(instances.data, rows.data(), static_cast<size_t>(count) * k_Stride);
		if (image != nullptr)
		{
			program->SetTextureSampler("s_diffuse", 0, *image);
		}
		else
		{
			program->SetTextureSampler("s_diffuse", 0, fromBgfx(texture));
		}
		program->SetUniformValue("u_previewWind", &u_previewWind);
		bgfx::setVertexBuffer(0, _quad.Get());
		bgfx::setIndexBuffer(_quadIndices.Get());
		bgfx::setInstanceDataBuffer(&instances);
		bgfx::setState(k_State);
		program->Submit(static_cast<bgfx::ViewId>(view));
	};
	// the camera framed to the kind's size, turning with the previews' turn (mod_plants::PreviewFrameOf)
	const auto frame = mod_plants::PreviewFrameOf(kind, request.yaw);
	const auto cameraView = glm::lookAt(frame.eye, frame.target, glm::vec3(0.0f, 1.0f, 0.0f));
	const auto projection = ecs::systems::PreviewProjection();
	bgfx::setViewTransform(static_cast<bgfx::ViewId>(view), glm::value_ptr(cameraView), glm::value_ptr(projection));
	// the ground's patch, lying flat in its biome's colour
	const auto ground = mod_plants::BiomeColour(mod_plants::PreviewBiomeOf(kind));
	const std::array<mod_plants::PreviewPlant, 1> patch = {mod_plants::PreviewPlant {
	    .foot = {0.0f, 0.0f, 0.0f, frame.patch}, .shape = {frame.patch, 1.0f, 0.0f, 1.0f}, .colour = {ground, 0.0f}}};
	submit(patch, _white.Get(), nullptr);
	// the kind's plants on it: a sprite kind's through the preview's own program, a mesh kind's models as the land's
	// plant meshes are drawn (RendererInterface::DrawModPlantMeshPreview), on the same places
	if (sprite != nullptr)
	{
		const auto rows = mod_plants::PreviewPlantsOf(kind, aspect, frame.patch);
		submit(rows, _white.Get(), sprite);
	}
	else if (!kind.mesh.empty())
	{
		const auto plants = mod_plants::PreviewPlantsOf(kind, 1.0f, frame.patch);
		std::vector<glm::vec4> feet;
		std::vector<glm::vec2> turns;
		feet.reserve(plants.size());
		turns.reserve(plants.size());
		for (const auto& plant : plants)
		{
			feet.push_back(plant.foot);
			turns.emplace_back(plant.shape.y, plant.shape.z);
		}
		Locator::rendererInterface::value().DrawModPlantMeshPreview(view, kind.mod + ":" + kind.mesh, feet, turns, frame.eye);
	}
}
