/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

// The map's mist banks (CREATE_MIST -> Mist, a mist object drawn as a camera-facing smoke dome)

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include <algorithm>
#include <chrono>
#include <optional>
#include <utility>
#include <vector>

#include <LNDFile.h>
#include <bgfx/bgfx.h>
#include <entt/core/hashed_string.hpp>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/transform.hpp>
#include <glm/matrix.hpp>
#include <spdlog/spdlog.h>

#include "3D/Billboard.h"
#include "3D/FrameAnim.h"
#include "3D/L3DMesh.h"
#include "3D/L3DSubMesh.h"
#include "3D/LandIslandInterface.h"
#include "3D/LandLight.h"
#include "3D/LandLightTable.h"
#include "Camera/Camera.h"
#include "Camera/FieldOfView.h"
#include "ECS/Components/Mist.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/Registry.h"
#include "ECS/Systems/MistSystemInterface.h"
#include "ECS/Systems/RenderFrameSystemInterface.h"
#include "ECS/Systems/SkySystemInterface.h"
#include "Game.h"
#include "Graphics/ArgbColour.h"
#include "Graphics/GraphicsHandleBgfx.h"
#include "Graphics/IndexBuffer.h"
#include "Graphics/Mists.h"
#include "Graphics/ModelLight.h"
#include "Graphics/RegionOnScreen.h"
#include "Graphics/ShaderManager.h"
#include "Graphics/Texture2D.h"
#include "Graphics/VertexBuffer.h"
#include "Graphics/ZSort.h"
#include "Locator.h"
#include "Renderer.h"
#include "Resources/ResourcesInterface.h"
#include "Visual/RenderModes.h"

using namespace openblack;
using namespace openblack::graphics;

namespace
{
constexpr float k_MistSphereScale = 0.55f; ///< the visibility sphere's share of the mesh radius


/// The radius of the sphere sent to the on-screen test: the mesh's radius x the size x 0.55. (approximate) the radius
/// taken as the bounding box's half diagonal (what the original's bounding box leaves there; 29.3 for the 20-unit dome
/// of mist.l3d)
float MistSphereRadius(const L3DMesh& mesh, float size)
{
	return glm::length(mesh.GetBoundingBox().Size()) * 0.5f * size * k_MistSphereScale;
}

/// The mists' animation (Locator::mistSystem)
ecs::systems::MistSystemInterface& Mists()
{
	if (!Locator::mistSystem::has_value())
	{
		std::fputs("mists: no mist system in the locator (Locator::mistSystem)\n", stderr);
		std::abort();
	}
	return Locator::mistSystem::value();
}

/// The game camera's view for the mists' on-screen test (field_of_view::CurrentView); none without a camera or a window
std::optional<field_of_view::View> GameView()
{
	field_of_view::View view;
	if (!field_of_view::CurrentView(view))
	{
		return std::nullopt;
	}
	return view;
}

/// mists::OnScreen on the view, true without one
bool MistOnScreen(const std::optional<field_of_view::View>& view, const glm::vec3& position, float sphereRadius)
{
	return !view.has_value() || mists::OnScreen(*view, position, sphereRadius);
}
} // namespace

void mists::Submit(const MistDesc& mist)
{
	Locator::renderFrameSystem::value().SubmitMist(mist);
}

std::optional<graphics::region_on_screen::ScreenView> mists::ViewNow()
{
	return GameView();
}

bool mists::InView(const glm::vec3& position, float size)
{
	if (!Locator::camera::has_value() || !Locator::skySystem::has_value())
	{
		return true;
	}
	return InView(ViewNow(), position, size);
}

bool mists::InView(const std::optional<graphics::region_on_screen::ScreenView>& view, const glm::vec3& position, float size)
{
	if (!Locator::camera::has_value() || !Locator::skySystem::has_value())
	{
		return true;
	}
	return MistOnScreen(view, position, MistSphereRadius(Locator::skySystem::value().GetCloudMesh(), size));
}

mists::LandLit mists::LitByLand(uint32_t colour, uint32_t landLight, uint32_t cellsColour, const haze::Params& hazeParams,
                                float depth)
{
	// graphics::haze::ApplyObject (at the origin) darkens that light and adds the haze colour to the cells' colour, the
	// object's specular
	uint32_t diffuse = landLight;
	const uint32_t hazed = haze::ApplyObject(hazeParams, depth, cellsColour, &diffuse);
	LandLit out {};
	out.specular = glm::vec3(static_cast<float>((hazed >> 16u) & 0xFFu), static_cast<float>((hazed >> 8u) & 0xFFu),
	                         static_cast<float>(hazed & 0xFFu));
	const glm::vec3 light(static_cast<float>((diffuse >> 16u) & 0xFFu), static_cast<float>((diffuse >> 8u) & 0xFFu),
	                      static_cast<float>(diffuse & 0xFFu));
	// the colour times that light, byte by byte (c l / 255, the colour's alpha kept)
	const uint32_t lit = argb_colour::MultiplyRgbKeepAlpha(
	    colour,
	    argb_colour::Argb(static_cast<uint32_t>(light.r), static_cast<uint32_t>(light.g), static_cast<uint32_t>(light.b)));
	out.rgb = glm::vec3(static_cast<float>(argb_colour::Red(lit)), static_cast<float>(argb_colour::Green(lit)),
	                    static_cast<float>(argb_colour::Blue(lit)));
	return out;
}

std::vector<std::pair<float, uint32_t>> Renderer::CollectMists(const Camera& camera) const
{
	const auto& registry = Locator::entitiesRegistry::value();
	// the frame's game time step (game_clock::FrameGameMs): game time, whole ms, 0 while paused, so the animation stops
	// while the game is paused. Collected once a frame for the main view (PreDraw)
	const bool paused = !Locator::time::has_value() || game_clock::IsPaused();
	const float milliseconds = paused ? 0.0f : static_cast<float>(game_clock::FrameGameMs());

	std::vector<std::pair<float, uint32_t>> order;
	_frameMists.clear();
	_preMapMists = 0;
	const auto submitted = Locator::renderFrameSystem::value().TakeSubmittedMists();
	const auto& mesh = Locator::skySystem::value().GetCloudMesh();
	const auto& textures = Locator::resources::value().GetTextures();
	constexpr entt::id_type k_Smoke = entt::hashed_string("raw/smoke").value();
	constexpr entt::id_type k_SmokeAlpha = entt::hashed_string("raw/smokea").value();
	if (mesh.GetNumSubMeshes() == 0 || !textures.Contains(k_Smoke) || !textures.Contains(k_SmokeAlpha))
	{
		return order;
	}
	const auto origin = camera.GetOrigin();
	// The mists on screen move their animation on first (Locator::mistSystem, with the same on-screen test on the game
	// camera, which the draw's camera copies)
	Mists().Update(std::chrono::duration<float, std::milli>(milliseconds));
	// only a mist the game's on-screen test finds goes to the Z-sorter, so only that one is drawn. The test is centred on
	// the object's position, of radius MistSphereRadius (mists::OnScreen)
	const auto view = GameView();
	registry.Each<const ecs::components::Mist, const ecs::components::Transform>(
	    [&](const ecs::components::Mist& mist, const ecs::components::Transform& transform) {
		    if (!MistOnScreen(view, transform.position, MistSphereRadius(mesh, mist.size)))
		    {
			    return;
		    }
		    // the Z-sorter key: |position - camera|^2, (x^2 + y^2) + z^2
		    order.emplace_back(zsort::Key(transform.position, origin), static_cast<uint32_t>(_frameMists.size()));
		    _frameMists.push_back({transform.position, mist.size, mist.colour, mist.edgeShrink, mist.k, mist.counter});
	    },
	    entt::exclude<ecs::components::Unavailable>);
	// the map's mists first, then those of mists::Submit: the frame queues them apart
	_preMapMists = order.size();
	for (const auto& mist : submitted)
	{
		if (MistOnScreen(view, mist.position, MistSphereRadius(mesh, mist.size)))
		{
			order.emplace_back(zsort::Key(mist.position, origin), static_cast<uint32_t>(_frameMists.size()));
			_frameMists.push_back(mist);
		}
	}
	return order;
}

void Renderer::DrawEffectMist(graphics::RenderPass viewId, const Camera& camera, const mists::MistDesc& mist,
                              const MistIconCamera* icon) const
{
	const auto& mesh = Locator::skySystem::value().GetCloudMesh();
	if (mesh.GetNumSubMeshes() == 0)
	{
		return;
	}
	// a mist drawn at once: the same sphere (mesh radius x size x 0.55) through the game's region test on the drawing
	// camera (an icon's own frame inside a gesture icon), then the Draw. Its animation counter was advanced by
	// mist_atoms::SubmitFrame with the same test on the game's camera (mists::InView)
	if (Locator::windowing::has_value())
	{
		const auto frame = icon != nullptr ? icon->frame : billboard::CameraFrame::From(camera);
		const auto view =
		    field_of_view::ViewOf(frame, camera.GetHorizontalFieldOfView(), Locator::windowing::value().GetSize());
		const bool onScreen = mists::OnScreen(view, mist.position, MistSphereRadius(mesh, mist.size));
		// OPENBLACK_ICON_MIST_TRACE=1 (openblack only, log lines only): every 60th mist drawn inside a gesture icon, its
		// place, size and colour and whether it passed its on-screen test
		static const bool k_IconMistTrace = std::getenv("OPENBLACK_ICON_MIST_TRACE") != nullptr;
		static uint32_t iconMistDraws = 0;
		if (k_IconMistTrace && icon != nullptr && (iconMistDraws++ % 60) == 0)
		{
			SPDLOG_LOGGER_INFO(
			    spdlog::get("graphics"),
			    "Icon mist: at ({:.2f}, {:.2f}, {:.2f}), size {:.3f}, colour {:#010x}, on screen {}, the icon's eye "
			    "({:.2f}, {:.2f}, {:.2f})",
			    mist.position.x, mist.position.y, mist.position.z, mist.size, mist.colour, onScreen, icon->frame.eye.x,
			    icon->frame.eye.y, icon->frame.eye.z);
		}
		if (!onScreen)
		{
			return;
		}
	}
	DrawMist(viewId, camera, mist, icon);
}

void Renderer::DrawMist(graphics::RenderPass viewId, const Camera& camera, uint32_t index) const
{
	if (index >= _frameMists.size())
	{
		return;
	}
	DrawMist(viewId, camera, _frameMists[index]);
}

void Renderer::DrawMist(graphics::RenderPass viewId, const Camera& camera, const mists::MistDesc& mist,
                        const MistIconCamera* icon) const
{
	const auto& mesh = Locator::skySystem::value().GetCloudMesh();
	const auto& textures = Locator::resources::value().GetTextures();
	constexpr entt::id_type k_Smoke = entt::hashed_string("raw/smoke").value();
	constexpr entt::id_type k_SmokeAlpha = entt::hashed_string("raw/smokea").value();
	if (mesh.GetNumSubMeshes() == 0 || !textures.Contains(k_Smoke) || !textures.Contains(k_SmokeAlpha))
	{
		return;
	}
	const auto origin = icon != nullptr ? icon->frame.eye : camera.GetOrigin();

	// Every mist object shares one matrix, built by the camera update from the world-to-camera matrix A with its columns
	// swizzled (row i = (A[3i], -A[3i+2], A[3i+1])) and then inverted in place (on both camera paths). The inverse of
	// that orthonormal matrix is its transpose, whose rows are right, -forward and up; with row vectors
	// (x' = m0 x + m3 y + m6 z) row k is the image of local axis k, so in glm it is mat3(right, -forward, up): a
	// billboard. Local X = screen right, local Y (the dome's axis) towards the camera, local Z = screen up, so the dome
	// always shows face-on as a disc of the smoke frame and is never seen edge-on (checked by emulation for several
	// cameras): billboard::MistBasis
	const auto cameraFrame = icon != nullptr ? icon->frame : billboard::CameraFrame::From(camera);
	const auto& rotation = billboard::MistBasis(cameraFrame);
	const bool landLight = IsLandLit() && Locator::terrainSystem::has_value();
	const auto view = camera.GetViewMatrix(Camera::Interpolation::Current);
	const auto alpha = static_cast<float>(mist.colour >> 24u);
	if (alpha <= 0.0f)
	{
		return;
	}
	glm::vec3 rgb(static_cast<float>((mist.colour >> 16u) & 0xFFu), static_cast<float>((mist.colour >> 8u) & 0xFFu),
	              static_cast<float>(mist.colour & 0xFFu));
	glm::vec3 specular(0.0f);
	// the matrix cells are scaled by the size, except that with the effect flag only row 0
	// (the image of local X) keeps the size and rows 1 and 2 (local Y and Z) take the shrunk one, so the dome is
	// squashed along its own axis (depth) and screen height, not uniformly: it keeps its width
	glm::vec3 scale(mist.size);
	// the normal branch lights with whatever light is current (the frame light) and the current ambient; the effect
	// branch moves both for its draw (model_light::ScopedLight / ScopedAmbient)
	std::optional<model_light::ScopedLight> effectLight;
	std::optional<model_light::ScopedAmbient> effectAmbient;
	const auto lighting = mists::LightOf(mist.edgeShrink, landLight);
	if (lighting == mists::Light::FromAbove)
	{
		// effect branch: round seen from straight below or above, k times wider than tall near the horizon; lit from
		// straight above with ambient 210, no land light, and the atlas rows 2-3 (V + 0.25, frame_anim::MistCellUv; the
		// normal branch has no such offset, so it uses rows 0-1)
		scale.y = scale.z = billboard::MistShrunkSize(mist.size, mist.k, mist.position - origin);
		// saves the current light and sets one at (0, 500000, 0), ambient 210; both go back after the draw
		effectLight.emplace(mists::k_LightFromAbove);
		effectAmbient.emplace(model_light::k_MistAmbient);
		// the effect branch leaves the object's specular as its colour was set: the draw uses it as the vertices'
		// specular, added after the texture stage (the storm clouds' glow)
		specular = glm::vec3(static_cast<float>((mist.specular >> 16u) & 0xFFu),
		                     static_cast<float>((mist.specular >> 8u) & 0xFFu), static_cast<float>(mist.specular & 0xFFu));
	}
	else if (lighting == mists::Light::Land)
	{
		// land_light::At gives the land light and the cells' colour; the haze darkens that light and adds its colour to
		// the cells', the object's specular, and the colour is multiplied by the light (mists::LitByLand), then the
		// models' light and ambient 90
		const auto sample = land_light::At(*_landLight, glm::vec2(mist.position.x, mist.position.z));
		const auto lit =
		    mists::LitByLand(mist.colour, sample.diffuse, sample.specular, _haze, haze::Depth(view, mist.position));
		specular = lit.specular;
		rgb = lit.rgb;
	}
	// one whole cell, no blend (frame_anim::MistCell, MistCellUv)
	const auto cell = frame_anim::MistCellUv(frame_anim::MistCell(mist.counter), mist.edgeShrink);
	const glm::vec4 u_cloud(cell.x, cell.y, static_cast<float>(model_light::Ambient()) / 256.0f, 0.0f);
	const glm::vec4 u_cloudColour(rgb / 255.0f, alpha / 255.0f);
	const glm::vec4 u_cloudSpecular(specular / 255.0f, 0.0f);
	const auto model = glm::translate(mist.position) * glm::mat4(rotation) * glm::scale(scale);
	// model_light::LightInMeshSpace: the light of a vertex is the local normal against the light's
	// position brought into the mesh's own space, so a non-uniform scale tilts it
	const glm::vec4 u_cloudLight(model_light::LightInMeshSpace(model), 0.0f);
	const MistDraw draw {.rotation = rotation,
	                     .scale = glm::vec2(scale.x, scale.y),
	                     .position = mist.position,
	                     .cloud = u_cloud,
	                     .light = u_cloudLight,
	                     .colour = u_cloudColour,
	                     .specular = u_cloudSpecular,
	                     .viewId = viewId};
	if (icon != nullptr || !_mistBatching)
	{
		SubmitMist(draw, icon);
		return;
	}
	// a run goes on while the mists share their turn
	if (!_mistBatch.empty() && (_mistBatch.back().rotation != rotation || _mistBatch.back().viewId != viewId))
	{
		FlushMists();
	}
	_mistBatch.push_back(draw);
}

void Renderer::SubmitMist(const MistDraw& draw, const MistIconCamera* icon) const
{
	const auto& mesh = Locator::skySystem::value().GetCloudMesh();
	const auto& textures = Locator::resources::value().GetTextures();
	constexpr entt::id_type k_Smoke = entt::hashed_string("raw/smoke").value();
	constexpr entt::id_type k_SmokeAlpha = entt::hashed_string("raw/smokea").value();
	const auto& smoke = *textures.Handle(k_Smoke);
	const auto& smokeAlpha = *textures.Handle(k_SmokeAlpha);
	// inside a gesture icon: the models' camera and its program, which moves the mist on the screen to the icon's box
	const auto* program = _shaderManager->GetShader(icon != nullptr ? "CloudIcon" : "Cloud");
	const auto& u_cloud = draw.cloud;
	const auto& u_cloudColour = draw.colour;
	const auto& u_cloudLight = draw.light;
	const auto& u_cloudSpecular = draw.specular;
	const auto model = glm::translate(draw.position) * glm::mat4(draw.rotation) *
	                   glm::scale(glm::vec3(draw.scale.x, draw.scale.y, draw.scale.y));
	const auto viewId = draw.viewId;
	for (const auto& subMesh : mesh.GetSubMeshes())
	{
		for (const auto& prim : subMesh->GetPrimitives())
		{
			bgfx::setTransform(&model);
			program->SetTextureSampler("s_diffuse", 0, smoke);
			program->SetTextureSampler("s_alpha", 1, smokeAlpha);
			program->SetUniformValue("u_cloud", &u_cloud);
			program->SetUniformValue("u_cloudColour", &u_cloudColour);
			program->SetUniformValue("u_cloudLight", &u_cloudLight);
			program->SetUniformValue("u_cloudSpecular", &u_cloudSpecular);
			if (icon != nullptr)
			{
				program->SetUniformValue("u_drawViewProj", glm::value_ptr(icon->viewProjection));
				const glm::vec4 offset(icon->screenOffset, 0.0f, 0.0f);
				program->SetUniformValue("u_drawScreenOffset", glm::value_ptr(offset));
			}
			if (subMesh->GetMesh().IsIndexed())
			{
				subMesh->GetMesh().GetIndexBuffer().Bind(prim.indicesCount, prim.indicesOffset);
			}
			subMesh->GetMesh().GetVertexBuffer().Bind();
			// the smoke material: mode 6, two-sided
			bgfx::setState(render_modes::State(render_modes::materials::k_Smoke));
			program->Submit(static_cast<bgfx::ViewId>(viewId));
		}
	}
}

void Renderer::FlushMists() const
{
	if (_mistBatch.empty())
	{
		return;
	}
	const auto& mesh = Locator::skySystem::value().GetCloudMesh();
	const auto count = static_cast<uint32_t>(_mistBatch.size());
	// the instance: the position and the size along local x, the light and the size along local y and z, the atlas
	// offset, the ambient and the specular's red, the colour, the specular's green and blue; all in full floats as the
	// uniforms give them
	constexpr uint16_t k_MistInstanceStride = 5 * sizeof(glm::vec4);
	// OPENBLACK_MISTS_ONE_BY_ONE=1 draws them each on its own for a whole run, as before they were drawn several at once;
	// the same picture either way (a check comparing the two on one exe)
	static const bool k_OneByOneRun = [] {
		const char* oneByOne = std::getenv("OPENBLACK_MISTS_ONE_BY_ONE");
		return oneByOne != nullptr && oneByOne[0] == '1';
	}();
	size_t primitives = 0;
	const L3DSubMesh* only = nullptr;
	for (const auto& subMesh : mesh.GetSubMeshes())
	{
		primitives += subMesh->GetPrimitives().size();
		if (!subMesh->GetPrimitives().empty())
		{
			only = subMesh.get();
		}
	}
	// several primitives would be drawn primitive by primitive for all the mists, not mist by mist
	const bool oneByOne =
	    count == 1 || primitives != 1 || k_OneByOneRun || bgfx::getAvailInstanceDataBuffer(count, k_MistInstanceStride) < count;
	if (oneByOne)
	{
		for (const auto& draw : _mistBatch)
		{
			SubmitMist(draw, nullptr);
		}
	}
	else
	{
		bgfx::InstanceDataBuffer instances;
		bgfx::allocInstanceDataBuffer(&instances, count, k_MistInstanceStride);
		auto* out = reinterpret_cast<glm::vec4*>(instances.data);
		for (const auto& draw : _mistBatch)
		{
			*out++ = glm::vec4(draw.position, draw.scale.x);
			*out++ = glm::vec4(glm::vec3(draw.light), draw.scale.y);
			*out++ = glm::vec4(draw.cloud.x, draw.cloud.y, draw.cloud.z, draw.specular.x);
			*out++ = draw.colour;
			*out++ = glm::vec4(draw.specular.y, draw.specular.z, 0.0f, 0.0f);
		}
		const auto& first = _mistBatch.front();
		const auto& textures = Locator::resources::value().GetTextures();
		constexpr entt::id_type k_Smoke = entt::hashed_string("raw/smoke").value();
		constexpr entt::id_type k_SmokeAlpha = entt::hashed_string("raw/smokea").value();
		const auto* program = _shaderManager->GetShader("MistInstanced");
		const glm::vec4 right(first.rotation[0], 0.0f);
		const glm::vec4 axis(first.rotation[1], 0.0f);
		const glm::vec4 up(first.rotation[2], 0.0f);
		program->SetTextureSampler("s_diffuse", 0, *textures.Handle(k_Smoke));
		program->SetTextureSampler("s_alpha", 1, *textures.Handle(k_SmokeAlpha));
		program->SetUniformValue("u_mistRight", &right);
		program->SetUniformValue("u_mistAxis", &axis);
		program->SetUniformValue("u_mistUp", &up);
		const auto& prim = only->GetPrimitives().front();
		if (only->GetMesh().IsIndexed())
		{
			only->GetMesh().GetIndexBuffer().Bind(prim.indicesCount, prim.indicesOffset);
		}
		only->GetMesh().GetVertexBuffer().Bind();
		bgfx::setInstanceDataBuffer(&instances);
		// the smoke material: mode 6, two-sided
		bgfx::setState(render_modes::State(render_modes::materials::k_Smoke));
		program->Submit(static_cast<bgfx::ViewId>(first.viewId));
	}
	_mistBatchCounts[0] += count;
	_mistBatchCounts[1] += oneByOne ? count : 1;
	_mistBatch.clear();
}
