/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The temple's insides. While the player is inside the temple every pass draws it in place of the world: its rooms,
// lit by their lightmaps and the temple's light, the main room mirrored in its floor, the pool, the map and its markers,
// the player's hand, the beams of light, the rooms' writing and the lights' glows. Outside the temple nothing here is
// called but InTemple and the map pass's first test.

#define LOCATOR_IMPLEMENTATIONS

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <bgfx/bgfx.h>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/transform.hpp>
#include <spdlog/spdlog.h>

#include "3D/L3DAnim.h"
#include "3D/L3DMesh.h"
#include "3D/L3DSubMesh.h"
#include "3D/LandBlock.h"
#include "3D/LandIslandInterface.h"
#include "3D/LandLight.h"
#include "3D/LandMorph.h"
#include "3D/OceanInterface.h"
#include "3D/OrientedText.h"
#include "3D/SkeletalPose.h"
#include "3D/SkyDome.h"
#include "3D/TempleDoors.h"
#include "3D/TempleInteriorInterface.h"
#include "3D/TempleLight.h"
#include "3D/TempleMap.h"
#include "3D/TemplePool.h"
#include "Camera/Camera.h"
#include "Debug/DebugEnv.h"
#include "ECS/Animations.h"
#include "ECS/Components/CreatureCopy.h"
#include "ECS/Components/Hand.h"
#include "ECS/Components/LightBeam.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/MistDome.h"
#include "ECS/Components/Sprite.h"
#include "ECS/Components/Temple.h"
#include "ECS/Components/Transform.h"
#include "ECS/Registry.h"
#include "ECS/Systems/DebugHooksInterface.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "ECS/Systems/RenderingSystemInterface.h"
#include "ECS/Systems/SkySystemInterface.h"
#include "ECS/Systems/TempleDrawPlan.h"
#include "EngineConfig.h"
#include "Graphics/Argb4444.h"
#include "Graphics/ArgbColour.h"
#include "Graphics/FrameBuffer.h"
#include "Graphics/GraphicsHandleBgfx.h"
#include "Graphics/IndexBuffer.h"
#include "Graphics/InstanceDesc.h"
#include "Graphics/MaterialStages.h"
#include "Graphics/Mists.h"
#include "Graphics/ModelLight.h"
#include "Graphics/OverlayFrame.h"
#include "Graphics/SeaPass.h"
#include "Graphics/ShaderManager.h"
#include "Graphics/ShaderProgram.h"
#include "Graphics/SkyStage.h"
#include "Graphics/TempleExitGlow.h"
#include "Graphics/TempleHand.h"
#include "Graphics/TempleMeshPasses.h"
#include "Graphics/Texture2D.h"
#include "Graphics/TribalPower.h"
#include "Graphics/VertexBuffer.h"
#include "Graphics/WorldTriangles.h"
#include "Gui/GameFont.h"
#include "Help/SpeedIndicator.h"
#include "Help/TextSplitter.h"
#include "Locator.h"
#include "Renderer.h"
#include "Resources/ResourcesInterface.h"
#include "Temple/TempleControlDraw.h"
#include "Temple/TemplePeople.h"
#include "Visual/DetailLevel.h"
#include "Visual/LightBeams.h"
#include "Visual/RenderModes.h"

using namespace openblack;
using namespace openblack::graphics;
using namespace openblack::ecs::systems;

namespace
{
/// How far back, as a fraction of their depth, the temple's rooms the player isn't in are drawn: a few millimetres at the
/// doorways, where the rooms' copies of the arches meet, and the player's room's is seen
constexpr float k_OtherTempleRoomDepthBias = 5e-5f;

/// The glows are the atmosphere texture's cell 22 of 8 by 8
constexpr glm::vec2 k_GlowUvMin {6.0f / 8.0f, 2.0f / 8.0f};
constexpr glm::vec2 k_GlowUvExtent {1.0f / 8.0f, 1.0f / 8.0f};
constexpr entt::id_type k_Atmos = entt::hashed_string("raw/ATMOS").value();
constexpr entt::id_type k_AtmosAlpha = entt::hashed_string("raw/ATMOSA").value();

/// Added by alpha, without writing depth
constexpr uint64_t k_AdditiveState = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_MSAA |
                                     BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_ONE);

/// The bgfx cull of a pass's cull of a face
uint64_t CullState(render_modes::Cull cull)
{
	switch (cull)
	{
	case render_modes::Cull::Ccw:
		return BGFX_STATE_CULL_CCW;
	case render_modes::Cull::Cw:
		return BGFX_STATE_CULL_CW;
	case render_modes::Cull::None:
		break;
	}
	return 0;
}

bgfx::VertexLayout BeamLayout()
{
	bgfx::VertexLayout layout;
	layout.begin()
	    .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
	    .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
	    .end();
	return layout;
}

bgfx::VertexLayout OrientedTextLayout()
{
	bgfx::VertexLayout layout;
	layout.begin()
	    .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
	    .end();
	return layout;
}

/// Triangles laid out in the temple, as its text and map are, into a transient buffer of the frame; false when the
/// frame has no room left for them
bool AllocOrientedText(std::span<const OrientedTextVertex> vertices, bgfx::TransientVertexBuffer& buffer)
{
	static_assert(sizeof(OrientedTextVertex) == (3 + 2 + 1) * sizeof(float));
	const auto layout = OrientedTextLayout();
	const auto count = static_cast<uint32_t>(vertices.size());
	if (count == 0 || bgfx::getAvailTransientVertexBuffer(count, layout) < count)
	{
		return false;
	}
	bgfx::allocTransientVertexBuffer(&buffer, count, layout);
	std::memcpy(buffer.data, vertices.data(), count * sizeof(OrientedTextVertex));
	return true;
}

/// The rotation that turns a quad to face a pass's camera, which undoes the camera's own
glm::mat3 FacingCamera(const Camera& camera)
{
	return glm::mat3(glm::inverse(camera.GetViewMatrix(Camera::Interpolation::Current)));
}

/// A colour of 0 to 1 per channel in whole bytes
glm::vec3 Bytes(glm::vec3 colour)
{
	return glm::floor(colour * 255.0f + 0.5f);
}

/// Where a submesh is fogged once when nothing else says: the first vertex of its first primitive, as the file has it
glm::vec3 FirstVertex(const L3DSubMesh& subMesh)
{
	const auto& ranges = subMesh.GetCollisionVertexRanges();
	const auto& positions = subMesh.GetSkinLocalPositions();
	if (ranges.empty() || ranges.front().first >= positions.size())
	{
		return glm::vec3(0.0f);
	}
	return positions[ranges.front().first];
}

/// OPENBLACK_HAND_TRACE's last count of the tribes' names queued inside the temple, in the debug hooks' store
/// (Locator::debugHooks)
struct TempleTribalPowerTraceState
{
	size_t lastQueued {0};
};

/// (debug, OPENBLACK_HAND_TRACE) one line each time the count of the tribes' names queued inside the temple changes
void TraceTempleTribalPower(size_t queued)
{
	static const bool k_Trace = debug_env::HandTrace();
	if (!k_Trace)
	{
		return;
	}
	if (!Locator::debugHooks::has_value())
	{
		std::fputs("renderer temple: no debug hooks in the locator (Locator::debugHooks)\n", stderr);
		std::abort();
	}
	auto& last = Locator::debugHooks::value().Get<TempleTribalPowerTraceState>().lastQueued;
	if (std::exchange(last, queued) != queued)
	{
		if (auto logger = spdlog::get("game"); logger != nullptr)
		{
			logger->info("Tribal power: {} queued in the temple", queued);
		}
	}
}
} // namespace

bool Renderer::InTemple()
{
	return Locator::temple::has_value() && Locator::temple::value().Active();
}

void Renderer::SubmitBeamMesh(RenderPass viewId, const ShaderProgram* shader, const BeamMesh& mesh, const glm::mat4& model,
                              const TextureHandle& texture, std::optional<TextureHandle> alpha, uint64_t state) const
{
	static_assert(sizeof(BeamVertex) == 6 * sizeof(float));
	const auto layout = BeamLayout();
	const auto vertexCount = static_cast<uint32_t>(mesh.vertices.size());
	const auto indexCount = static_cast<uint32_t>(mesh.indices.size());
	if (vertexCount == 0 || indexCount == 0 || bgfx::getAvailTransientVertexBuffer(vertexCount, layout) < vertexCount ||
	    bgfx::getAvailTransientIndexBuffer(indexCount) < indexCount)
	{
		return;
	}
	bgfx::TransientVertexBuffer vertices;
	bgfx::TransientIndexBuffer indices;
	bgfx::allocTransientVertexBuffer(&vertices, vertexCount, layout);
	bgfx::allocTransientIndexBuffer(&indices, indexCount);
	std::memcpy(vertices.data, mesh.vertices.data(), vertexCount * sizeof(BeamVertex));
	std::memcpy(indices.data, mesh.indices.data(), indexCount * sizeof(uint16_t));

	const glm::vec4 u_beamParams {alpha.has_value() ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f};
	shader->SetTextureSampler("s_diffuse", 0, texture);
	shader->SetTextureSampler("s_alpha", 1, alpha.value_or(texture));
	shader->SetUniformValue("u_beamParams", &u_beamParams);
	bgfx::setTransform(glm::value_ptr(model));
	bgfx::setVertexBuffer(0, &vertices);
	bgfx::setIndexBuffer(&indices);
	bgfx::setState(state);
	shader->Submit(static_cast<bgfx::ViewId>(viewId));
}

std::optional<Renderer::TempleLook::Fog> Renderer::TempleFogOf(const DrawSceneDesc& desc)
{
	// The debug window's switch turns it off, to see the rooms as they were drawn without it
	if (!InTemple() || desc.camera == nullptr || (Locator::config::has_value() && !Locator::config::value().drawTempleFog))
	{
		return std::nullopt;
	}
	const auto& temple = Locator::temple::value();
	const auto& light = temple.GetLight();
	return TempleLook::Fog {
	    .fade = light.fade,
	    .endColour = temple_fade::EndColour(light.multiply),
	    .view = desc.camera->GetViewMatrix(Camera::Interpolation::Current),
	    .origin = temple.GetPosition(),
	    .mirrored = desc.viewId == RenderPass::Reflection,
	};
}

void Renderer::DrawTempleMesh(const L3DMesh& mesh, const L3DMeshSubmitDesc& desc, const TempleLook& look,
                              const TemplePrograms& programs) const
{
	const auto& subMeshes = mesh.GetSubMeshes();
	const auto rectOf = [&look](uint32_t index) {
		const auto rect = std::ranges::find(look.subMeshUvRects, index, &std::pair<uint32_t, glm::vec4>::first);
		return rect != look.subMeshUvRects.end() ? rect->second : glm::vec4(0.0f, 0.0f, 1.0f, 1.0f);
	};
	const auto textureOf = [&look](uint32_t index) -> const TextureHandle* {
		const auto texture = std::ranges::find(look.subMeshTextures, index, &std::pair<uint32_t, TextureHandle>::first);
		return texture != look.subMeshTextures.end() ? &texture->second : nullptr;
	};
	// The submeshes in the mesh draw's passes: those with a lightmap, then the others, and with a picture a third pass
	// over the pictures and those others again (temple_mesh_passes)
	std::vector<uint32_t> shown;
	std::vector<temple_mesh_passes::SubMesh> passes;
	for (uint32_t index = 0; index < subMeshes.size(); ++index)
	{
		if (std::ranges::find(look.hiddenSubMeshes, index) != look.hiddenSubMeshes.end())
		{
			continue;
		}
		const auto rect = rectOf(index);
		const auto lightmapSkin = subMeshes[index]->GetLightmapSkinID();
		const bool unlit = DrawnUnlit(rect);
		shown.push_back(index);
		passes.push_back({
		    .lightmapped = desc.lightmapProgram != nullptr && lightmapSkin.has_value() &&
		                   world_triangles::PrimitiveTexture(mesh, *lightmapSkin) != nullptr && !unlit,
		    .picture = unlit && textureOf(index) != nullptr,
		});
	}
	for (const auto position : temple_mesh_passes::Order(passes))
	{
		const auto index = shown[position];
		const auto glow = std::ranges::find(look.subMeshGlows, index, &std::pair<uint32_t, glm::vec3>::first);
		DrawTempleSubMesh(mesh, *subMeshes[index], desc, look, programs, textureOf(index),
		                  glow != look.subMeshGlows.end() ? glow->second : glm::vec3(0.0f), rectOf(index),
		                  std::ranges::find(look.controlSubMeshes, index) != look.controlSubMeshes.end(),
		                  std::ranges::find(look.heldButtonSubMeshes, index) != look.heldButtonSubMeshes.end());
	}
}

void Renderer::DrawTempleSubMesh(const L3DMesh& mesh, const L3DSubMesh& subMesh, const L3DMeshSubmitDesc& desc,
                                 const TempleLook& look, const TemplePrograms& programs, const TextureHandle* subMeshTexture,
                                 glm::vec3 glow, glm::vec4 uvRect, bool control, bool heldButton) const
{
	// As the world's models: no physics meshes, statuses or lower levels of detail
	const auto& flags = subMesh.GetFlags();
	if (subMesh.IsPhysics() || flags.status != 0 || ((flags.lodMask & 1) != 1 && !flags.isWindow))
	{
		return;
	}
	// The main room's doors seen from the other rooms are its submeshes with joints, and the side rooms' own copies of
	// them are drawn only while they turn
	const auto& joint = subMesh.GetJoint();
	if (look.onlyJoints && !joint.has_value())
	{
		return;
	}
	if (look.hideShutJoints && joint.has_value() &&
	    (joint->index >= desc.joints.size() || desc.joints[joint->index] == glm::mat4(1.0f)))
	{
		return;
	}
	if (!subMesh.GetMesh().GetVertexBuffer().IsValid() ||
	    (subMesh.GetMesh().IsIndexed() && !subMesh.GetMesh().GetIndexBuffer().IsValid()))
	{
		return;
	}

	// The game draws the submeshes with a lightmap through it and the others as they are
	const auto lightmapSkin = subMesh.GetLightmapSkinID();
	const Texture2D* lightmap = lightmapSkin.has_value() ? world_triangles::PrimitiveTexture(mesh, *lightmapSkin) : nullptr;
	// A submesh drawn through a rectangle of its sheet is drawn unlit, as the game draws it
	const bool unlit = DrawnUnlit(uvRect);
	const bool lightmapped = desc.lightmapProgram != nullptr && lightmap != nullptr && !unlit;
	const auto* program = lightmapped ? desc.lightmapProgram : desc.program;
	// The floor over the main room's reflection and the pool's reflection take no alpha test; the reflection alone
	// takes nothing but the reflection
	const bool reflectionOnly = program == programs.reflection;
	const bool overReflection = reflectionOnly || program == programs.reflective || program == programs.reflectiveUnlit;

	// A submesh with a joint turns about its pivot by its matrix of the table, before the mesh's own matrix
	glm::mat4 model = desc.modelMatrices != nullptr ? *desc.modelMatrices : glm::mat4(1.0f);
	if (joint.has_value() && joint->index < desc.joints.size())
	{
		model = temple_draw::JointModel(model, joint->pivot, desc.joints[joint->index]);
	}
	// A button held down sinks into its panel, moved in its mesh by its draw data's matrix
	if (heldButton)
	{
		model = glm::translate(model, temple::control_draw::HeldButtonOffset(subMesh.GetFrame().toMesh));
	}

	const auto pass = sea_pass::ForPass(desc.viewId);
	const glm::vec4 u_depthBias {desc.depthBias, 0.0f, 0.0f, 0.0f};
	// The texture's coordinates: the submesh's own put into the rectangle (low corner, size), then slid by the look's
	const glm::vec4 u_uvOffset {glm::vec2(uvRect.x, uvRect.y) + look.uvOffset, uvRect.z - uvRect.x, uvRect.w - uvRect.y};
	// A control's sub-mesh takes the light's colour times its draw data's white, before the fog
	glm::vec3 lightMultiply = control ? temple::control_draw::TimesWhite(desc.lightMultiply) : desc.lightMultiply;
	// A control's glow is added to the light's colour added, a byte a channel saturating, as the game adds its draw
	// data's colour
	glm::vec3 lightAdd = temple_light::AddGlow(desc.lightAdd, glow);
	// The temple's depth fog: x, y where it starts and ends, z its steps in a unit of depth, w 1 for a submesh fogged at
	// each vertex (a lightmapped one, from the colours above), 2 for one fogged once here, whose colour in the temple's
	// light and added colour come in whole bytes and are shaded by the model light after; 0 unfogged
	glm::vec4 u_templeFog {0.0f};
	glm::vec4 u_templeFogColour {0.0f};
	if (look.fog.has_value() && !look.unshaded && !reflectionOnly)
	{
		const auto& fog = *look.fog;
		if (lightmapped)
		{
			u_templeFog = glm::vec4(fog.fade.from, fog.fade.to, temple_fade::StepsPerUnit(fog.fade), 1.0f);
			u_templeFogColour = glm::vec4(fog.endColour, 0.0f);
		}
		else
		{
			auto point = fog.at.value_or(fog.origin + FirstVertex(subMesh));
			// The reflection's camera is mirrored through y = 0: the point mirrored with it keeps the depth the room's
			// own camera sees it at
			if (fog.mirrored)
			{
				point.y = -point.y;
			}
			const auto fogged = temple_fade::Once(Bytes(lightMultiply), Bytes(lightAdd), temple_fade::Depth(fog.view, point),
			                                      fog.fade, fog.endColour);
			lightMultiply = fogged.colour / 255.0f;
			lightAdd = fogged.added / 255.0f;
			// unlit, the fogged colours are the draw's own: the fragment takes them from the uniforms
			u_templeFog.w = unlit ? 0.0f : 2.0f;
		}
	}
	const glm::vec4 u_templeLight {lightMultiply, 1.0f};
	const glm::vec4 u_glow {lightAdd, 0.0f};
	const glm::vec4 u_templeDraw {look.unshaded || unlit ? 1.0f : 0.0f, look.opacity, 0.0f, 0.0f};
	const auto u_modelLight = model_light::Uniform();
	for (const auto& prim : subMesh.GetPrimitives())
	{
		// A submesh drawn with a texture of its own, like the citadel's leash collars, never samples its primitives'
		// skins, which its mesh may not even have
		const Texture2D* texture = subMeshTexture == nullptr ? world_triangles::PrimitiveTexture(mesh, prim.skinID) : nullptr;
		bgfx::setTransform(glm::value_ptr(model));
		if (!reflectionOnly)
		{
			// A primitive without a skin is drawn in its material's colour
			if (subMeshTexture != nullptr)
			{
				program->SetTextureSampler("s_diffuse", 0, *subMeshTexture);
			}
			else
			{
				program->SetTextureSampler("s_diffuse", 0, texture != nullptr ? *texture : RevolvedSurfaceWhiteTexture());
			}
			const glm::vec4 u_materialColour {glm::vec3(prim.colour),
			                                  texture == nullptr && subMeshTexture == nullptr ? 1.0f : 0.0f};
			program->SetUniformValue("u_materialColour", &u_materialColour);
			if (look.environment != nullptr)
			{
				program->SetTextureSampler("s_environment", 5, *look.environment);
				const auto stage = look.environmentStage.value_or(material_stages::EnvironmentStageOf(prim.materialFlags));
				const glm::vec4 u_environmentStage {static_cast<float>(stage), 0.0f, 0.0f, 0.0f};
				program->SetUniformValue("u_environmentStage", &u_environmentStage);
			}
			program->SetUniformValue("u_templeLight", &u_templeLight);
			program->SetUniformValue("u_glow", &u_glow);
			program->SetUniformValue("u_templeFog", &u_templeFog);
		}
		if (lightmapped)
		{
			program->SetTextureSampler("s_lightmap", 3, *lightmap);
			if (!reflectionOnly)
			{
				program->SetUniformValue("u_templeFogColour", &u_templeFogColour);
			}
		}
		else
		{
			program->SetUniformValue("u_modelLight", &u_modelLight);
		}
		if (overReflection && look.reflection != nullptr)
		{
			program->SetTextureSampler("s_reflection", 4, *look.reflection);
			// y: the floor's opacity over the reflection
			const glm::vec4 u_floorDraw {0.0f, look.floorOpacity, 0.0f, 0.0f};
			program->SetUniformValue("u_templeDraw", &u_floorDraw);
		}
		program->SetUniformValue("u_depthBias", &u_depthBias);
		program->SetUniformValue("u_uvOffset", &u_uvOffset);

		// Each primitive as its material says: its mode's blending, depth and alpha test, culled unless two-sided; a
		// submesh drawn through a rectangle of its sheet takes the sheet's material
		const auto table = look.globalAlpha ? render_modes::Table::GlobalAlpha : render_modes::Table::Normal;
		const auto drawn =
		    render_modes::Select(static_cast<render_modes::Mode>(unlit ? k_SheetMaterialMode : prim.materialType), table);
		if (!overReflection)
		{
			const auto alpha = render_modes::PrimitiveAlpha(
			    drawn, table, static_cast<uint8_t>(std::lround(prim.alphaCutoutThreshold * 255.0f)),
			    render_modes::AlphaByte(look.opacity));
			const glm::vec4 u_skyAlphaThreshold {0.0f, alpha.ref, 0.0f, static_cast<float>(alpha.source)};
			program->SetUniformValue("u_skyAlphaThreshold", &u_skyAlphaThreshold);
			program->SetUniformValue("u_templeDraw", &u_templeDraw);
		}
		const auto cull = pass.FaceCull(sea_pass::Surface::Model, prim.twoSided, false);
		const bool blended = prim.blend != L3DSubMesh::Primitive::BlendMode::Disabled && !prim.thresholdAlpha;
		const uint64_t state =
		    look.state.has_value()
		        ? *look.state | CullState(cull)
		        : render_modes::PrimitiveState(drawn, {.cull = cull, .writeAlpha = true, .msaa = true}, blended);

		if (look.instances != nullptr)
		{
			bgfx::setInstanceDataBuffer(look.instances);
		}
		else if (desc.instanceDesc != nullptr)
		{
			bgfx::setInstanceDataBuffer(toBgfx(desc.instanceDesc->GetRawHandle()), desc.instanceDesc->GetStart(),
			                            desc.instanceDesc->GetCount());
		}
		if (subMesh.GetMesh().IsIndexed())
		{
			subMesh.GetMesh().GetIndexBuffer().Bind(prim.indicesCount, prim.indicesOffset);
		}
		subMesh.GetMesh().GetVertexBuffer().Bind();
		bgfx::setState(state);
		program->Submit(static_cast<bgfx::ViewId>(desc.viewId), 0, BGFX_DISCARD_ALL);
	}
}

void Renderer::DrawTempleReflection(const DrawSceneDesc& drawDesc) const
{
	// The main room is mirrored for its floor to show it through
	const auto& descs = Locator::rendereringSystem::value().GetContext().instancedDrawDescs;
	if (!drawDesc.drawEntities || std::ranges::none_of(descs, [](const auto& entry) { return entry.second.showsReflection; }))
	{
		return;
	}
	UpdateReflectionTarget();
	DrawSceneDesc drawPassDesc = drawDesc;
	const auto& frameBuffer = Locator::oceanSystem::value().GetReflectionFramebuffer();
	// Mirrored through the plane of the temple's origin, the sea's level, where the temple stands
	auto reflectionCamera = drawDesc.camera->Reflect();
	drawPassDesc.viewId = RenderPass::Reflection;
	drawPassDesc.camera = reflectionCamera.get();
	drawPassDesc.frameBuffer = &frameBuffer;
	drawPassDesc.drawWater = false;
	drawPassDesc.drawBoundingBoxes = false;
	DrawTemplePass(drawPassDesc);
}

void Renderer::DrawTemplePass(const DrawSceneDesc& desc) const
{
	const auto& meshManager = Locator::resources::value().GetMeshes();
	const auto view = static_cast<bgfx::ViewId>(desc.viewId);
	const bool reflection = desc.viewId == RenderPass::Reflection;
	// The game lights everything it draws inside the temple, the hand too, from a light of the temple's own, and puts
	// the light back once the temple is drawn
	const model_light::ScopedLight templeLight(model_light::InsideTemple(Locator::temple::value().GetPosition()));

	if (desc.frameBuffer != nullptr)
	{
		desc.frameBuffer->Bind(desc.viewId);
	}
	bgfx::touch(view);
	_shaderManager->SetCamera(desc.viewId, *desc.camera);
	// The hand's blended primitives go to the blended view after the main one, as they do outside
	if (desc.viewId == RenderPass::Main)
	{
		_shaderManager->SetCamera(RenderPass::MainBlended, *desc.camera);
	}
	const TemplePrograms programs {
	    .temple = _shaderManager->GetShader("ObjectTempleInstanced"),
	    .lightmap = _shaderManager->GetShader("ObjectLightmapInstanced"),
	    .reflective = _shaderManager->GetShader("ObjectReflectiveLightmapInstanced"),
	    .reflectiveUnlit = _shaderManager->GetShader("ObjectReflectiveInstanced"),
	    .reflection = _shaderManager->GetShader("Reflection"),
	    .textured = _shaderManager->GetShader("Textured3D"),
	    .beam = _shaderManager->GetShader("Beam"),
	};

	// The sky behind the temple, which shows through the cracks between its rooms, as the world's pass draws it but
	// without the sun: inside the temple the original draws the dome and the moon only (sky_stage::TempleParts)
	if (desc.drawSky)
	{
		for (const auto part : sky_stage::TempleParts())
		{
			switch (part)
			{
			case sky_stage::Part::Dome:
			{
				const auto* skyShader = _shaderManager->GetShader("Sky");
				// the world's dome, where it stands round the map (sky_dome::Placement)
				const auto modelMatrix = sky_dome::Placement();
				SetSkyUniforms(*skyShader);
				L3DMeshSubmitDesc submitDesc = {};
				submitDesc.viewId = desc.viewId;
				submitDesc.program = skyShader;
				submitDesc.options = {.cull = sea_pass::ForPass(desc.viewId).FaceCull(sea_pass::Surface::Sky, false, false),
				                      .writeAlpha = true,
				                      .msaa = true};
				submitDesc.modelMatrices = &modelMatrix;
				submitDesc.matrixCount = 1;
				submitDesc.isSky = true;
				DrawMesh(Locator::skySystem::value().GetMesh(), submitDesc, 0);
				break;
			}
			case sky_stage::Part::Moon:
				DrawMoon(desc.viewId, *desc.camera);
				break;
			case sky_stage::Part::Sun:
			case sky_stage::Part::Clouds:
				// not inside the temple
				break;
			}
		}
	}

	if (desc.drawEntities)
	{
		const auto& renderCtx = Locator::rendereringSystem::value().GetContext();
		const auto& temple = Locator::temple::value();
		const auto& light = temple.GetLight();
		const auto* reflectionTarget = &Locator::oceanSystem::value().GetReflectionFramebuffer().GetColorAttachment();
		// The rooms fade with the temple's depth fog: their lightmapped walls at each vertex, the rest at each
		// submesh's first vertex
		const auto fog = TempleFogOf(desc);
		const auto drawInstances = [&](entt::id_type meshId, const RenderContext::InstancedDrawDesc& placers, uint32_t first,
		                               uint32_t count) {
			if (!meshManager.Contains(meshId))
			{
				return;
			}
			const auto mesh = meshManager.Handle(meshId);
			L3DMeshSubmitDesc submitDesc = {};
			submitDesc.viewId = desc.viewId;
			// a floor over its room's reflection takes it through its submeshes with or without a lightmap
			submitDesc.program = placers.showsReflection ? programs.reflectiveUnlit : programs.temple;
			submitDesc.instanceDesc = std::make_unique<InstanceDesc>(renderCtx.instanceUniformBuffer, first, count);
			const auto identity = glm::mat4(1.0f);
			submitDesc.modelMatrices = &identity;
			submitDesc.matrixCount = 1;
			// The game gives the rooms the temple's light
			submitDesc.lightMultiply = light.multiply;
			submitDesc.lightAdd = light.add;
			// The rooms meet at their doorways, whose arches each room has a copy of: the player's room's is seen
			submitDesc.depthBias = placers.behindCurrentRoom ? k_OtherTempleRoomDepthBias : 0.0f;
			submitDesc.joints = temple.GetDoors().GetJoints();
			// Only the temple's meshes have lightmaps; the main room's floor shows the room's reflection through it
			submitDesc.lightmapProgram = placers.showsReflection ? programs.reflective : programs.lightmap;
			const TempleLook look {
			    .uvOffset = placers.uvOffset,
			    .subMeshTextures = placers.subMeshTextures,
			    .subMeshUvRects = placers.subMeshUvRects,
			    .subMeshGlows = placers.subMeshGlows,
			    .hiddenSubMeshes = placers.hiddenSubMeshes,
			    .controlSubMeshes = placers.controlSubMeshes,
			    .heldButtonSubMeshes = placers.heldButtonSubMeshes,
			    .onlyJoints = placers.onlyJoints,
			    .hideShutJoints = placers.hideShutJoints,
			    .reflection = placers.showsReflection ? reflectionTarget : nullptr,
			    .floorOpacity = placers.floorOpacity,
			    .fog = fog,
			};
			DrawTempleMesh(*mesh, submitDesc, look, programs);
		};
		// (the creature's room's copy of the creature has a row of its own, drawn as a creature below)
		const auto drawn = [this, reflection](entt::id_type meshId, const RenderContext::InstancedDrawDesc& placers) {
			return meshId != ecs::components::Hand::k_MeshId && !(reflection && placers.hiddenFromReflection) &&
			       !HasCreature(placers.offset, placers.count);
		};

		// The rooms' solid meshes, then those of nothing but blended primitives over them, one instance at a time
		for (const auto& [meshId, placers] : renderCtx.instancedDrawDescs)
		{
			if (drawn(meshId, placers) && !placers.translucent)
			{
				drawInstances(meshId, placers, placers.offset, placers.count);
			}
		}
		DrawTempleUnderside(desc, programs);
		for (const auto& [meshId, placers] : renderCtx.instancedDrawDescs)
		{
			if (drawn(meshId, placers) && placers.translucent)
			{
				for (uint32_t instance = placers.offset; instance < placers.offset + placers.count; ++instance)
				{
					drawInstances(meshId, placers, instance, 1);
				}
			}
		}
		// The main room's pool, the map over it and its markers, ahead of the hand, whose faded wrist they show through
		DrawTemplePool(desc, programs);
		DrawTempleMap(desc, programs);
		DrawTempleMapMarkers(desc, programs);
		// The player's worshippers walking about the temple, as the rooms' extra draw draws them after the map's markers,
		// in the rooms and in the reflection under their floors
		DrawTemplePeople(desc);

		// The creature's room's copy of the creature, as a creature is drawn: its shape, its pose and its creature's
		// painted skins, then its eyes, with the game's one light moved to the room's fire for it. The game draws it only
		// in the room's own pass, not in the main room's reflection, and before the room's belts and medals
		if (desc.viewId == RenderPass::Main)
		{
			const auto& registry = std::as_const(Locator::entitiesRegistry::value());
			for (const auto& body : _frameCreatures)
			{
				const auto* copy = registry.TryGet<const ecs::components::CreatureCopy>(body.entity);
				if (copy == nullptr || !meshManager.Contains(body.mesh))
				{
					continue;
				}
				const auto mesh = meshManager.Handle(body.mesh);
				L3DMeshSubmitDesc submitDesc = {};
				submitDesc.viewId = desc.viewId;
				submitDesc.program = land_morph::ObjectProgram(*_shaderManager, false);
				submitDesc.options = render_modes::k_ModelPass;
				submitDesc.instanceDesc = std::make_unique<InstanceDesc>(renderCtx.instanceUniformBuffer, body.instance, 1);
				// its pose, else its mesh's rest pose
				const auto identity = glm::mat4(1.0f);
				const auto bones = !mesh->IsBoned()      ? std::span<const glm::mat4>(&identity, 1)
				                   : !body.bones.empty() ? body.bones
				                                         : std::span<const glm::mat4>(mesh->GetBoneMatrices());
				submitDesc.modelMatrices = bones.data();
				submitDesc.matrixCount = static_cast<uint8_t>(bones.size());
				submitDesc.isSky = false;
				UseCreatureBody(body, submitDesc);
				const model_light::ScopedLight fireLight(copy->fire);
				DrawMesh(*mesh, submitDesc, std::numeric_limits<uint8_t>::max());
				DrawCreatureParts(desc.viewId, *desc.camera, renderCtx, body);
			}
		}
		DrawTempleCaveTrophies(desc, programs);
		if (desc.viewId == RenderPass::Main)
		{
			DrawTempleSeeds(desc, programs, Locator::temple::value().GetCaveSeeds());
		}

		// The physics' dust puffs, the cave copy's sparkles among them, drawn after the temple as the temple's draw draws
		// its particles once it has drawn the rooms; its reflection of the main room has none
		if (desc.viewId == RenderPass::Main && Locator::dynamicsSystem::has_value())
		{
			static_cast<void>(Locator::dynamicsSystem::value().SnapshotDust(_frameDust));
			const auto frame = billboard::CameraFrame::From(*desc.camera);
			for (const auto& puff : _frameDust)
			{
				DrawDustPuff(frame, puff, desc.viewId);
			}
		}

		// The player's hand, drawn as it is drawn on the land; the game's reflection of the main room has no hand in it
		if (const auto hand = renderCtx.instancedDrawDescs.find(ecs::components::Hand::k_MeshId);
		    hand != renderCtx.instancedDrawDescs.end() && !(reflection && hand->second.hiddenFromReflection) &&
		    meshManager.Contains(ecs::components::Hand::k_MeshId))
		{
			const auto mesh = meshManager.Handle(ecs::components::Hand::k_MeshId);
			L3DMeshSubmitDesc submitDesc = {};
			submitDesc.viewId = desc.viewId;
			submitDesc.program = land_morph::ObjectProgram(*_shaderManager, false);
			submitDesc.options = render_modes::k_ModelPass;
			submitDesc.instanceDesc =
			    std::make_unique<InstanceDesc>(renderCtx.instanceUniformBuffer, hand->second.offset, hand->second.count);
			// the hand's bones in the world: its rows go up with the identity (RenderingSystemCommon::UploadInstances)
			const auto* bones =
			    Locator::handSystem::has_value() ? Locator::handSystem::value().GetWorldBoneMatrices() : nullptr;
			const auto identity = glm::mat4(1.0f);
			if (mesh->IsBoned() && bones != nullptr && bones->size() == mesh->GetBoneMatrices().size())
			{
				submitDesc.modelMatrices = bones->data();
				submitDesc.matrixCount = static_cast<uint8_t>(bones->size());
			}
			else if (mesh->IsBoned())
			{
				submitDesc.modelMatrices = mesh->GetBoneMatrices().data();
				submitDesc.matrixCount = static_cast<uint8_t>(mesh->GetBoneMatrices().size());
			}
			else
			{
				submitDesc.modelMatrices = &identity;
				submitDesc.matrixCount = 1;
			}
			submitDesc.isSky = false;
			submitDesc.noHaze = true;
			// the temple sets the hand's colour to a pale grey with no specular before it draws it, instead of the land's
			// light at its place and the land draw's half again (graphics::temple_hand): a row of its own with that colour
			constexpr auto k_Stride = static_cast<uint16_t>(sizeof(std::array<glm::vec4, 5>));
			bgfx::InstanceDataBuffer handRow {};
			if (hand->second.count == 1 && hand->second.offset < renderCtx.instanceColours.size() &&
			    bgfx::getAvailInstanceDataBuffer(1, k_Stride) >= 1)
			{
				bgfx::allocInstanceDataBuffer(&handRow, 1, k_Stride);
				const bool worldBones = mesh->IsBoned() && bones != nullptr && bones->size() == mesh->GetBoneMatrices().size();
				const auto row = temple_hand::Row(renderCtx.instanceUniforms[hand->second.offset],
				                                  renderCtx.instanceColours[hand->second.offset], worldBones);
				std::memcpy(handRow.data, row.data(), sizeof(row));
				submitDesc.transientInstance = &handRow;
			}
			else
			{
				// (openblack guard) no room for its row this frame: its land light at its own place, as the land draws it
				submitDesc.lightBoost = 1.5f;
				submitDesc.landLightOrigin = land_light::LandLightOrigin(renderCtx.instanceUniforms[hand->second.offset], true);
			}
			// the mirrored hand keeps its own faces towards the camera, as the original's turned triangles do
			submitDesc.trianglesTurnedRound =
			    glm::determinant(glm::mat3(renderCtx.instanceUniforms[hand->second.offset])) < 0.0f;
			DrawMesh(*mesh, submitDesc, std::numeric_limits<uint8_t>::max());
		}

		DrawTempleLightBeams(desc, programs);
		DrawTempleExitGlow(desc, programs);
		DrawTempleMists(desc);
		DrawTempleText(desc);

		// Debug
		if (desc.viewId == RenderPass::Main && renderCtx.boundingBox)
		{
			const auto boundBoxOffset = static_cast<uint32_t>(renderCtx.instanceUniforms.size() / 2);
			const auto boundBoxCount = static_cast<uint32_t>(renderCtx.instanceUniforms.size() / 2);
			renderCtx.boundingBox->GetVertexBuffer().Bind();
			bgfx::setInstanceDataBuffer(toBgfx(renderCtx.instanceUniformBuffer), boundBoxOffset, boundBoxCount);
			bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_CULL_CW |
			               BGFX_STATE_DEPTH_TEST_GREATER | BGFX_STATE_MSAA | BGFX_STATE_PT_LINES);
			_shaderManager->GetShader("DebugLineInstanced")->Submit(view);
		}
	}

	if (desc.drawSprites)
	{
		DrawTempleGlows(desc, programs);
	}

	// The players' influence circles over the main room's map: last, once, not in the main room's reflection
	if (desc.viewId == RenderPass::Main)
	{
		DrawInfluenceCircles(desc.viewId);
	}

	// The tribes' names, inside the temple as in the world: each ring or column a Z object of its own keyed at its
	// centre, queued after the influence circles and drained far to near at the frame's end, in the blended view after
	// the main one. Not in the main room's reflection
	if (desc.viewId == RenderPass::Main)
	{
		zsort::Queue<int> sorted;
		sorted.Begin();
		const auto runners =
		    tribal_power::Submit(tribal_power::Source(), sorted, desc.camera->GetOrigin(), [](int i) { return i; });
		TraceTempleTribalPower(runners.size());
		for (const auto& entry : sorted.Drain())
		{
			DrawTribalPower(RenderPass::MainBlended, *runners[static_cast<size_t>(*entry.item)]);
		}
	}

	// Enable stats or debug text.
	auto debugMode = BGFX_DEBUG_NONE;
	if (_bgfxDebug)
	{
		debugMode |= BGFX_DEBUG_STATS;
	}
	if (desc.wireframe)
	{
		debugMode |= BGFX_DEBUG_WIREFRAME;
	}
	if (_bgfxProfile)
	{
		debugMode |= BGFX_DEBUG_PROFILER;
	}
	bgfx::setDebug(debugMode);
}

void Renderer::DrawTempleUnderside(const DrawSceneDesc& desc, const TemplePrograms& programs) const
{
	// The rooms' meshes don't quite meet everywhere: the sills of the main room's doorways stand a hundredth of a unit off
	// their doors' frames, and their edges have vertices of others part way along them. The game draws the sky behind
	// the temple, so it shows through the cracks there too, as specks of the outside. Looking down through them, this
	// shows black instead. The creature's room goes deepest, to 70.5 below the temple.
	constexpr float k_Depth = -75.0f;
	constexpr float k_Extent = 10000.0f;
	if (desc.viewId != RenderPass::Main)
	{
		return;
	}
	constexpr uint32_t k_Black = 0xFF000000;
	const std::array<OrientedTextVertex, 6> vertices {{
	    {{-k_Extent, k_Depth, -k_Extent}, {0.0f, 0.0f}, k_Black},
	    {{k_Extent, k_Depth, -k_Extent}, {1.0f, 0.0f}, k_Black},
	    {{k_Extent, k_Depth, k_Extent}, {1.0f, 1.0f}, k_Black},
	    {{-k_Extent, k_Depth, -k_Extent}, {0.0f, 0.0f}, k_Black},
	    {{k_Extent, k_Depth, k_Extent}, {1.0f, 1.0f}, k_Black},
	    {{-k_Extent, k_Depth, k_Extent}, {0.0f, 1.0f}, k_Black},
	}};
	bgfx::TransientVertexBuffer buffer;
	if (!AllocOrientedText(vertices, buffer))
	{
		return;
	}
	const auto* shader = programs.textured;
	const auto model = glm::translate(Locator::temple::value().GetPosition());
	bgfx::setTransform(glm::value_ptr(model));
	bgfx::setVertexBuffer(0, &buffer);
	shader->SetTextureSampler("s_texture", 0, RevolvedSurfaceWhiteTexture());
	bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_GEQUAL |
	               BGFX_STATE_MSAA);
	shader->Submit(static_cast<bgfx::ViewId>(desc.viewId));
}

void Renderer::DrawTemplePool(const DrawSceneDesc& desc, const TemplePrograms& programs) const
{
	const auto& temple = Locator::temple::value();
	constexpr entt::id_type k_Pool = entt::hashed_string("temple/interior/mainwater_l3d").value();
	const auto& meshes = Locator::resources::value().GetMeshes();
	if (desc.viewId != RenderPass::Main || !temple.IsRoomDrawn(TempleRoom::Main) || !meshes.Contains(k_Pool))
	{
		return;
	}
	const auto& mesh = *meshes.Handle(k_Pool);
	// The water's alpha swells and ebbs with the sine of the pool's clock, and the second layer's is what the first's
	// lacks
	const auto layers = temple_pool::Layers(temple.GetPoolTime());
	const auto& light = temple.GetLight();
	// Each draw is of one instance the renderer places itself
	const auto instanceAt = [](const glm::mat4& model, bgfx::InstanceDataBuffer& buffer) {
		constexpr uint16_t k_Stride = sizeof(glm::mat4);
		if (bgfx::getAvailInstanceDataBuffer(1, k_Stride) < 1)
		{
			return false;
		}
		bgfx::allocInstanceDataBuffer(&buffer, 1, k_Stride);
		std::memcpy(buffer.data, glm::value_ptr(model), sizeof(glm::mat4));
		return true;
	};
	const auto identity = glm::mat4(1.0f);

	// Under the water the room's reflection shows, where the floor leaves it uncovered: beneath the first layer, at its
	// height, so it leaves the depth to the layers
	{
		bgfx::InstanceDataBuffer instances;
		if (instanceAt(glm::translate(temple.GetPosition()), instances))
		{
			L3DMeshSubmitDesc submitDesc = {};
			submitDesc.viewId = desc.viewId;
			submitDesc.program = programs.reflection;
			submitDesc.modelMatrices = &identity;
			submitDesc.matrixCount = 1;
			const TempleLook look {
			    .reflection = &Locator::oceanSystem::value().GetReflectionFramebuffer().GetColorAttachment(),
			    .instances = &instances,
			    .state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_DEPTH_TEST_GEQUAL | BGFX_STATE_MSAA,
			};
			DrawTempleMesh(mesh, submitDesc, look, programs);
		}
	}
	for (const auto& layer : layers)
	{
		bgfx::InstanceDataBuffer instances;
		const auto model =
		    glm::translate(temple.GetPosition() + layer.position) * glm::rotate(layer.yaw, glm::vec3(0.0f, 1.0f, 0.0f));
		if (!instanceAt(model, instances))
		{
			continue;
		}
		// Shaded by the model light as an object is, in the water's colour (the temple's light darkened), with the
		// temple's colour added as it is; without the pool's lightmap and unfogged, as the game draws it. Each primitive
		// blended, culled and writing depth as its material says, as the room's meshes are.
		L3DMeshSubmitDesc submitDesc = {};
		submitDesc.viewId = desc.viewId;
		submitDesc.program = programs.temple;
		submitDesc.modelMatrices = &identity;
		submitDesc.matrixCount = 1;
		submitDesc.lightMultiply = temple_pool::WaterColour(Bytes(light.multiply)) / 255.0f;
		submitDesc.lightAdd = light.add;
		const TempleLook look {
		    .uvOffset = layer.uvOffset,
		    .globalAlpha = true,
		    .opacity = static_cast<float>(layer.alpha) / 255.0f,
		    .instances = &instances,
		};
		DrawTempleMesh(mesh, submitDesc, look, programs);
	}
}

void Renderer::UpdateTempleMapTexture() const
{
	if (!InTemple())
	{
		return;
	}
	// The temple makes the map's texture as the player comes in, so it is only sent again for a new visit
	const auto& temple = Locator::temple::value();
	const auto visit = temple.GetVisits();
	const auto texels = temple.GetMapTexture();
	constexpr auto k_Size = static_cast<uint16_t>(TempleMap::k_TextureSize);
	if (_templeMapVisit == visit || texels.size() != static_cast<size_t>(k_Size) * k_Size)
	{
		return;
	}
	_templeMapVisit = visit;
	if (!_templeMapTexture)
	{
		_templeMapTexture = std::make_unique<Texture2D>("Temple Map");
		_templeMapTexture->Create(k_Size, k_Size, 1, TextureFormat::RGBA8, Wrapping::ClampEdge, Filter::Linear, nullptr);
	}
	// its ARGB 4444 texels widened as the land's pages are, each nibble times 17
	std::vector<uint8_t> rgba(texels.size() * 4);
	for (size_t t = 0; t < texels.size(); ++t)
	{
		const auto texel = argb4444::Unpack(texels[t]);
		std::ranges::copy(texel, rgba.begin() + static_cast<std::ptrdiff_t>(t * 4));
	}
	_templeMapTexture->UpdateRegion(glm::u16vec2(0, 0), glm::u16vec2(k_Size, k_Size), rgba.data(),
	                                static_cast<uint32_t>(rgba.size()));
}

void Renderer::DrawTempleMap(const DrawSceneDesc& desc, const TemplePrograms& programs) const
{
	if (desc.viewId != RenderPass::Main || !_templeMapTexture || !_templeMapTexture->IsValid())
	{
		return;
	}
	const auto& temple = Locator::temple::value();
	bgfx::TransientVertexBuffer buffer;
	if (!AllocOrientedText(temple.GetMap(), buffer))
	{
		return;
	}
	// The map's texture by the vertices' colours, blended by their alpha
	const auto* shader = programs.textured;
	const auto model = glm::translate(temple.GetPosition());
	bgfx::setTransform(glm::value_ptr(model));
	bgfx::setVertexBuffer(0, &buffer);
	shader->SetTextureSampler("s_texture", 0, *_templeMapTexture);
	// one-sided, as the models with their two-sided bit clear: the faces turned away are not drawn
	bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_GEQUAL |
	               BGFX_STATE_MSAA | BGFX_STATE_BLEND_ALPHA | CullState(render_modes::CullFor(false, false)));
	shader->Submit(static_cast<bgfx::ViewId>(desc.viewId));
}

void Renderer::DrawTempleMapMarkers(const DrawSceneDesc& desc, const TemplePrograms& programs) const
{
	if (desc.viewId != RenderPass::Main)
	{
		return;
	}
	const auto& temple = Locator::temple::value();
	const auto& markers = temple.GetMapMarkers();
	const auto spells = temple.GetMapSpells();
	if (markers.empty() && spells.empty())
	{
		return;
	}
	const auto origin = temple.GetPosition();

	// First a glow under each marker, the room's light glow drawn over everything: 1.3 across, a tenth above the marker
	const auto& textures = Locator::resources::value().GetTextures();
	if (textures.Contains(k_Atmos) && textures.Contains(k_AtmosAlpha))
	{
		constexpr float k_GlowSize = 1.3f;
		const glm::vec4 glowColour {glm::vec3(TempleMap::k_MarkerGlow) / 255.0f, 1.0f};
		const auto facing = FacingCamera(*desc.camera);
		BeamMesh glows;
		for (const auto& marker : markers)
		{
			const auto glow = marker.glow.value_or(marker.position + glm::vec3(0.0f, 0.1f, 0.0f));
			AppendGlowQuad(glows, origin + glow, facing, glm::vec2(k_GlowSize), k_GlowUvMin, k_GlowUvExtent, glowColour);
		}
		SubmitBeamMesh(desc.viewId, programs.beam, glows, glm::mat4(1.0f), textures.Handle(k_Atmos)->GetNativeHandle(),
		               textures.Handle(k_AtmosAlpha)->GetNativeHandle(), k_AdditiveState);
	}

	// Then the seeds of the miracles being cast
	DrawTempleSeeds(desc, programs, spells);

	const auto& meshes = Locator::resources::value().GetMeshes();
	const auto identity = glm::mat4(1.0f);

	// Then the markers, a twentieth of their size, turning, in their colours in the temple's light
	constexpr std::array<entt::id_type, 3> k_Icons = {
	    entt::hashed_string("temple/icons/I_citadel_on_map"),
	    entt::hashed_string("temple/icons/I_creature_on_map"),
	    entt::hashed_string("temple/icons/I_challenge_on_map"),
	};
	constexpr float k_MarkerScale = 0.05f;
	// turned about the up axis the way the game's yaw turns its objects: x towards z
	const auto turn = glm::rotate(-temple.GetMapMarkerTurn(), glm::vec3(0.0f, 1.0f, 0.0f));
	for (const auto& marker : markers)
	{
		const auto icon = k_Icons.at(static_cast<size_t>(marker.kind));
		if (!meshes.Contains(icon))
		{
			continue;
		}
		const auto model = glm::translate(origin + marker.position) * turn * glm::scale(glm::vec3(k_MarkerScale));
		bgfx::InstanceDataBuffer instances;
		constexpr uint16_t k_Stride = sizeof(glm::mat4);
		if (bgfx::getAvailInstanceDataBuffer(1, k_Stride) < 1)
		{
			return;
		}
		bgfx::allocInstanceDataBuffer(&instances, 1, k_Stride);
		std::memcpy(instances.data, glm::value_ptr(model), sizeof(glm::mat4));
		L3DMeshSubmitDesc submitDesc = {};
		submitDesc.viewId = desc.viewId;
		submitDesc.program = programs.temple;
		submitDesc.modelMatrices = &identity;
		submitDesc.matrixCount = 1;
		submitDesc.lightMultiply = temple.GetLight().Colour(glm::vec3(marker.colour) / 255.0f);
		submitDesc.lightAdd = temple.GetLight().add;
		// drawn as the room's other objects are, shaded by the model light over their own normals, in the colour above
		const TempleLook look {
		    .instances = &instances,
		    .state =
		        BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_GEQUAL | BGFX_STATE_MSAA,
		};
		DrawTempleMesh(*meshes.Handle(icon), submitDesc, look, programs);
	}
}

void Renderer::DrawTempleSeeds(const DrawSceneDesc& desc, const TemplePrograms& programs,
                               std::span<const TempleMapSpellDraw> seeds) const
{
	const auto& meshes = Locator::resources::value().GetMeshes();
	const auto origin = Locator::temple::value().GetPosition();
	const auto identity = glm::mat4(1.0f);
	for (const auto& seed : seeds)
	{
		if (!meshes.Contains(seed.mesh) || bgfx::getAvailInstanceDataBuffer(1, sizeof(glm::mat4)) < 1)
		{
			continue;
		}
		const auto model = glm::translate(origin) * seed.matrix;
		bgfx::InstanceDataBuffer instances;
		bgfx::allocInstanceDataBuffer(&instances, 1, sizeof(glm::mat4));
		std::memcpy(instances.data, glm::value_ptr(model), sizeof(glm::mat4));
		L3DMeshSubmitDesc submitDesc = {};
		submitDesc.viewId = desc.viewId;
		submitDesc.program = programs.temple;
		submitDesc.modelMatrices = &identity;
		submitDesc.matrixCount = 1;
		submitDesc.lightMultiply =
		    glm::vec3(static_cast<float>((seed.colour >> 16u) & 0xFFu), static_cast<float>((seed.colour >> 8u) & 0xFFu),
		              static_cast<float>(seed.colour & 0xFFu)) /
		    255.0f;
		submitDesc.lightAdd = glm::vec3(0.0f);
		// in their materials' own modes, a phial's frame by the texture's offset
		const TempleLook look {.uvOffset = seed.uv, .instances = &instances};
		DrawTempleMesh(*meshes.Handle(seed.mesh), submitDesc, look, programs);
	}
}

void Renderer::DrawTempleCaveTrophies(const DrawSceneDesc& desc, const TemplePrograms& programs) const
{
	if (desc.viewId != RenderPass::Main)
	{
		return;
	}
	const auto& temple = Locator::temple::value();
	const auto& trophies = temple.GetCaveTrophies();
	const auto& textures = Locator::resources::value().GetTextures();
	// the readout, the first three draws of the cave: what it has to draw and how each shining trophy takes the map
	const bool readout = _trophyReadouts < 3;
	if (readout)
	{
		++_trophyReadouts;
		SPDLOG_LOGGER_INFO(spdlog::get("graphics"), "Cave trophies: {} to draw, their texture {}", trophies.size(),
		                   textures.Contains(TempleCaveTrophy::k_Texture));
	}
	if (trophies.empty() || !textures.Contains(TempleCaveTrophy::k_Texture))
	{
		return;
	}
	// The game gives every material of the icons the one texture, with the alpha read from beside it; the belts and the
	// medals past wood take the game's first environment map too, each primitive as its material says
	const auto icons = textures.Handle(TempleCaveTrophy::k_Texture)->GetNativeHandle();
	static constexpr auto k_EnvironmentMap = entt::hashed_string("raw/envmap").value();
	const Texture2D* environment = textures.Contains(k_EnvironmentMap) ? &*textures.Handle(k_EnvironmentMap) : nullptr;
	const auto* shining = _shaderManager->GetShader("ObjectTempleEnvironmentInstanced");
	const auto& meshes = Locator::resources::value().GetMeshes();
	const auto identity = glm::mat4(1.0f);
	for (const auto& trophy : trophies)
	{
		if (!meshes.Contains(trophy.mesh))
		{
			continue;
		}
		const auto mesh = meshes.Handle(trophy.mesh);
		bgfx::InstanceDataBuffer instances;
		constexpr uint16_t k_Stride = sizeof(glm::mat4);
		if (bgfx::getAvailInstanceDataBuffer(1, k_Stride) < 1)
		{
			return;
		}
		bgfx::allocInstanceDataBuffer(&instances, 1, k_Stride);
		std::memcpy(instances.data, glm::value_ptr(trophy.model), sizeof(glm::mat4));
		std::vector<std::pair<uint32_t, TextureHandle>> skins;
		skins.reserve(mesh->GetSubMeshes().size());
		for (uint32_t subMesh = 0; subMesh < mesh->GetSubMeshes().size(); ++subMesh)
		{
			skins.emplace_back(subMesh, icons);
		}
		const bool shines = trophy.environmentMapped && environment != nullptr && shining != nullptr;
		if (readout)
		{
			std::string stages;
			for (const auto& subMesh : mesh->GetSubMeshes())
			{
				for (const auto& prim : subMesh->GetPrimitives())
				{
					stages += fmt::format(" 0x{:02X}:{}", prim.materialFlags,
					                      static_cast<int>(material_stages::EnvironmentStageOf(prim.materialFlags)));
				}
			}
			SPDLOG_LOGGER_INFO(spdlog::get("graphics"),
			                   "Cave trophy: mesh {}, environment-mapped {}, the map {}, the program {}, drawn "
			                   "shining {}; its primitives' material flags and stages:{}",
			                   trophy.mesh, trophy.environmentMapped, environment != nullptr, shining != nullptr, shines,
			                   stages);
		}
		L3DMeshSubmitDesc submitDesc = {};
		submitDesc.viewId = desc.viewId;
		submitDesc.program = shines ? shining : programs.temple;
		submitDesc.modelMatrices = &identity;
		submitDesc.matrixCount = 1;
		// The colour multiplies what lights them: the medals come out the mid grey of the game's at 0x80. The game puts
		// them in the temple's light.
		const auto colour = glm::vec3((trophy.colour >> 16) & 0xFF, (trophy.colour >> 8) & 0xFF, trophy.colour & 0xFF);
		submitDesc.lightMultiply = temple.GetLight().Colour(colour / 255.0f);
		submitDesc.lightAdd = temple.GetLight().add;
		// Each is fogged once where it stands, and the fog's colour added takes the place of the light's
		auto fog = TempleFogOf(desc);
		if (fog.has_value())
		{
			fog->at = glm::vec3(trophy.model[3]);
			submitDesc.lightAdd = glm::vec3(0.0f);
		}
		const TempleLook look {
		    .subMeshTextures = skins,
		    .environment = shines ? environment : nullptr,
		    // the creature's room draws a shining trophy with the global environment mode 2, which adds the map to every
		    // primitive, whatever its material says
		    .environmentStage = shines ? std::optional(material_stages::EnvironmentStage::Added) : std::nullopt,
		    .instances = &instances,
		    .fog = fog,
		};
		DrawTempleMesh(*mesh, submitDesc, look, programs);
	}
}

void Renderer::DrawTemplePeople(const DrawSceneDesc& desc) const
{
	const auto& people = Locator::temple::value().GetSeenPeople();
	if (people.empty() || (Locator::config::has_value() && !Locator::config::value().drawTemplePeople))
	{
		return;
	}
	const bool reflection = desc.viewId == RenderPass::Reflection;
	const auto pass = reflection ? temple_people::Pass::Reflection : temple_people::Pass::Room;
	const auto& meshes = Locator::resources::value().GetMeshes();
	const auto& animations = Locator::resources::value().GetAnimations();
	const auto fog = TempleFogOf(desc);
	constexpr auto k_Stride = static_cast<uint16_t>(sizeof(std::array<glm::vec4, 5>));
	const auto identity = glm::mat4(1.0f);
	std::vector<glm::mat4> pose;
	for (const auto& person : people)
	{
		if (!meshes.Contains(person.mesh))
		{
			continue;
		}
		const auto mesh = meshes.Handle(person.mesh);
		const auto clipId = ecs::ClipId(static_cast<uint32_t>(person.clip));
		const bool posed = mesh->IsBoned() && animations.Contains(clipId);

		// Its grey, faded once at its feet, at the depth the room's own camera sees them at
		std::optional<temple_people::FadeAtFeet> fade;
		if (fog.has_value())
		{
			auto feet = person.feet;
			if (fog->mirrored)
			{
				feet.y = -feet.y;
			}
			fade = temple_people::FadeAtFeet {
			    .depth = temple_fade::Depth(fog->view, feet), .fade = fog->fade, .endColour = fog->endColour};
		}
		const auto look = temple_people::LookOf(pass, fade);
		// Its row: where it is placed, with its colour and specular set on it instead of the land's light
		std::array<glm::vec4, 5> row {person.model[0], person.model[1], person.model[2], person.model[3], glm::vec4(0.0f)};
		argb_colour::PackInstanceColour(row[4], look.colour);
		argb_colour::PackInstanceSpecular(row[4], look.specular);

		// Each of this pass's draws of it this frame, in its clip at the place that draw had, in the game's order: the
		// game's rooms each draw it over the last at equal depth (the depth test lets an equal depth pass)
		const auto& places = reflection ? person.reflectionClipPlaces : person.roomClipPlaces;
		for (const auto place : places)
		{
			if (bgfx::getAvailInstanceDataBuffer(1, k_Stride) < 1)
			{
				return; // (openblack guard) no room left this frame
			}
			std::span<const glm::mat4> bones(&identity, 1);
			if (posed)
			{
				ComputePose(*mesh, *animations.Handle(clipId), static_cast<float>(place), pose);
				bones = pose;
			}
			else if (mesh->IsBoned())
			{
				bones = mesh->GetBoneMatrices();
			}
			bgfx::InstanceDataBuffer instance {};
			bgfx::allocInstanceDataBuffer(&instance, 1, k_Stride);
			std::memcpy(instance.data, row.data(), sizeof(row));

			L3DMeshSubmitDesc submitDesc = {};
			submitDesc.viewId = desc.viewId;
			submitDesc.program = land_morph::ObjectProgram(*_shaderManager, false);
			submitDesc.options = render_modes::k_ModelPass;
			submitDesc.modelMatrices = bones.data();
			submitDesc.matrixCount = static_cast<uint8_t>(bones.size());
			submitDesc.isSky = false;
			submitDesc.noHaze = true;
			submitDesc.transientInstance = &instance;
			// In the reflection, drawn as a thing under the water: unlit, in its colour and specular alone, the part
			// above the floor's plane kept
			if (reflection)
			{
				submitDesc.sea = sea_pass::UnderWater(look.colour, look.specular);
			}
			DrawMesh(*mesh, submitDesc, std::numeric_limits<uint8_t>::max());
		}
	}
}

void Renderer::DrawTempleMists(const DrawSceneDesc& desc) const
{
	if (desc.viewId == RenderPass::Reflection)
	{
		return;
	}
	using namespace ecs::components;
	const auto& temple = Locator::temple::value();
	// Read through the const registry, which makes no storage of mists while there are none
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	registry.Each<const MistDome, const Transform, const TempleInteriorPart>(
	    [&](const MistDome& mist, const Transform& transform, const TempleInteriorPart& part) {
		    if (!temple.IsRoomDrawn(part.room))
		    {
			    return;
		    }
		    // The game's mist object, drawn as the island's mists are: lit by the land at its place, which inside the
		    // temple lies off the map and so takes the default light
		    DrawMist(desc.viewId, *desc.camera,
		             mists::MistDesc {
		                 .position = transform.position,
		                 .size = mist.size,
		                 .colour = mist.colour,
		                 .edgeShrink = false,
		                 .k = 1.0f,
		                 .counter = mist.clock.counter,
		             });
	    });
}

void Renderer::DrawTempleText(const DrawSceneDesc& desc) const
{
	if (desc.viewId != RenderPass::Main)
	{
		return;
	}
	const auto& temple = Locator::temple::value();
	const auto* texture = temple.GetTextTexture();
	bgfx::TransientVertexBuffer buffer;
	if (texture == nullptr || !AllocOrientedText(temple.GetText(), buffer))
	{
		return;
	}
	// The game draws the glyphs blended by their coverage, tested against the room's depth
	const auto* shader = _shaderManager->GetShader("Text3D");
	const auto model = glm::translate(temple.GetPosition());
	bgfx::setTransform(glm::value_ptr(model));
	bgfx::setVertexBuffer(0, &buffer);
	shader->SetTextureSampler("s_diffuse", 0, *texture);
	bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_DEPTH_TEST_GEQUAL | BGFX_STATE_MSAA |
	               BGFX_STATE_BLEND_ALPHA);
	shader->Submit(static_cast<bgfx::ViewId>(desc.viewId));
}

void Renderer::DrawTribalPower(graphics::RenderPass viewId, const magic::tribal_spin::Runner& runner) const
{
	const auto& source = tribal_power::Source();
	const auto* texture = source.GetTextTexture();
	if (texture == nullptr)
	{
		return;
	}
	const auto vertices = source.GetTribalPowerText(runner);
	bgfx::TransientVertexBuffer buffer;
	if (!AllocOrientedText(vertices, buffer))
	{
		return;
	}
	// Written in the world as the temple's text is: the glyphs blended by their coverage, tested against the depth of
	// what is drawn, seen from both sides
	const auto* shader = _shaderManager->GetShader("Text3D");
	const auto model = glm::mat4(1.0f);
	bgfx::setTransform(glm::value_ptr(model));
	bgfx::setVertexBuffer(0, &buffer);
	shader->SetTextureSampler("s_diffuse", 0, *texture);
	bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_DEPTH_TEST_GEQUAL | BGFX_STATE_MSAA |
	               BGFX_STATE_BLEND_ALPHA);
	shader->Submit(static_cast<bgfx::ViewId>(viewId));
}

void Renderer::DrawSpeedIndicator(const OverlayFrame& overlay, const Camera* camera) const
{
	const auto& indicator = overlay.speedIndicator;
	if (indicator.letters.empty() || camera == nullptr || GameFontAt(help::TextFont::J0) == nullptr)
	{
		return;
	}
	const auto font = gui::GameFont::From(_fonts.at(static_cast<size_t>(help::TextFont::J0)));
	if (!font.has_value())
	{
		return;
	}
	// Each letter a quad centred on its frame's origin, as wide as the letter and two units high, in white
	std::vector<OrientedTextVertex> vertices;
	for (const auto& letter : indicator.letters)
	{
		AppendOrientedText(vertices, *font, letter.frame, 0, 1, std::u16string_view(&letter.character, 1),
		                   {letter.offsetX, -1.0f, 0.0f}, help::k_SpeedLetterSize, 1.0f, {255, 255, 255, indicator.alpha});
	}
	bgfx::TransientVertexBuffer buffer;
	if (!AllocOrientedText(vertices, buffer))
	{
		return;
	}
	// After the end of the frame's Z reset, which is the depth clear of the view of its 3D: that view is touched so that
	// it clears even when nothing else is drawn in it this frame
	bgfx::touch(static_cast<bgfx::ViewId>(RenderPass::FinishFrame3D));
	// Written in the world as the temple's text is, in the screen's view, which has no camera of its own: the camera's
	// whole transform is the model's. The glyphs blended by their coverage, tested against the depth, seen from both
	// sides
	const auto* shader = _shaderManager->GetShader("Text3D");
	const auto transform = camera->GetProjectionMatrix() * camera->GetViewMatrix(Camera::Interpolation::Current);
	bgfx::setTransform(glm::value_ptr(transform));
	bgfx::setVertexBuffer(0, &buffer);
	shader->SetTextureSampler("s_diffuse", 0, font->GetTexture());
	bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_DEPTH_TEST_GEQUAL | BGFX_STATE_MSAA |
	               BGFX_STATE_BLEND_ALPHA);
	shader->Submit(static_cast<bgfx::ViewId>(RenderPass::ScreenOverlay));
}

void Renderer::DrawTempleExitGlow(const DrawSceneDesc& desc, const TemplePrograms& programs) const
{
	if (desc.viewId == RenderPass::Reflection || !Locator::temple::has_value())
	{
		return;
	}
	const auto& temple = Locator::temple::value();
	const auto seconds = temple.GetWayOutSeconds();
	if (!seconds.has_value() || !temple.IsRoomDrawn(TempleRoom::Main))
	{
		return;
	}
	const auto sheet = temple_exit_glow::At(*seconds);
	if (!sheet.has_value())
	{
		return;
	}
	using namespace ecs::components;
	const auto& registry = Locator::entitiesRegistry::value();
	// The sheet is in the main room's space. Its texture drifts with the main room's spot lights' textures, as far as
	// their cones have moved the drift on this frame (only where the detail level draws them)
	glm::mat4 model {1.0f};
	registry.Each<const TempleInteriorPart, const Transform>(
	    [&model](const TempleInteriorPart& part, const Transform& transform) {
		    if (part.room == TempleRoom::Main && part.mesh == TempleInteriorMesh::Room)
		    {
			    model = glm::translate(transform.position) * glm::mat4(transform.rotation) * glm::scale(transform.scale);
		    }
	    });
	const float phase = _templeConePhases.at(static_cast<size_t>(TempleRoom::Main)) * k_ConePhaseShare;
	BeamMesh mesh;
	temple_exit_glow::Append(*sheet, phase, mesh);
	const auto& textures = Locator::resources::value().GetTextures();
	// the readout, once a run: the way out's white glow is drawn, with how long the walk out has gone on
	if (!_exitGlowReadout)
	{
		_exitGlowReadout = true;
		SPDLOG_LOGGER_INFO(spdlog::get("graphics"),
		                   "Temple: the way out's white glow is drawn, {:.2f} s into the walk out, its texture {}", *seconds,
		                   textures.Contains(k_Atmos) && textures.Contains(k_AtmosAlpha));
	}
	if (textures.Contains(k_Atmos) && textures.Contains(k_AtmosAlpha))
	{
		// Added by alpha over all of the room: the game draws it with no depth test and writes no depth
		SubmitBeamMesh(desc.viewId, programs.beam, mesh, model, textures.Handle(k_Atmos)->GetNativeHandle(),
		               textures.Handle(k_AtmosAlpha)->GetNativeHandle(), k_AdditiveState);
	}
}

void Renderer::DrawTempleLightBeams(const DrawSceneDesc& desc, const TemplePrograms& programs) const
{
	if (desc.viewId == RenderPass::Reflection)
	{
		return;
	}
	// The lower detail levels draw no light shafts
	if (Locator::config::has_value() && !detail_level::TempleLightShafts(Locator::config::value().detailLevel))
	{
		return;
	}
	using namespace ecs::components;
	const auto& temple = Locator::temple::value();
	const auto& registry = Locator::entitiesRegistry::value();
	auto& resources = Locator::resources::value();
	// Added by alpha, without writing depth, from both sides
	constexpr uint64_t k_State = k_AdditiveState | BGFX_STATE_DEPTH_TEST_GEQUAL;

	// The spot lights' cones, with the atmosphere texture. Each room's lights drift on together: each cone drawn moves
	// its room's drift on by the frame's game time before it takes it, so a room of more cones drifts faster, and in a
	// pause (the temple's) nothing drifts
	static_assert(static_cast<size_t>(TempleRoom::Unknown) + 1 <= std::tuple_size_v<decltype(_templeConePhases)>);
	auto& cones = _templeCones;
	cones.vertices.clear();
	cones.indices.clear();
	auto& phases = _templeConePhases;
	const uint32_t frameGameMs = desc.clock.frameGameMs;
	registry.Each<const LightBeam, const TempleInteriorPart>(
	    [&cones, &phases, &temple, frameGameMs](const LightBeam& beam, const TempleInteriorPart& part) {
		    if (temple.IsRoomDrawn(part.room))
		    {
			    auto& phase = phases.at(static_cast<size_t>(part.room));
			    phase = ConePhaseStep(phase, frameGameMs);
			    AppendCone(beam.cone, phase * k_ConePhaseShare, cones);
		    }
	    });
	const auto& textures = resources.GetTextures();
	if (textures.Contains(k_Atmos) && textures.Contains(k_AtmosAlpha))
	{
		SubmitBeamMesh(desc.viewId, programs.beam, cones, glm::mat4(1.0f), textures.Handle(k_Atmos)->GetNativeHandle(),
		               textures.Handle(k_AtmosAlpha)->GetNativeHandle(), k_State);
	}

	// The light the rooms' windows shed, with the windows' textures
	registry.Each<const ecs::components::Mesh, const Transform, const TempleInteriorPart>(
	    [&](const ecs::components::Mesh& mesh, const Transform& transform, const TempleInteriorPart& part) {
		    if (part.mesh != TempleInteriorMesh::Room || !temple.IsRoomDrawn(part.room) ||
		        !resources.GetMeshes().Contains(mesh.id))
		    {
			    return;
		    }
		    const auto l3dMesh = resources.GetMeshes().Handle(mesh.id);
		    const auto model = glm::translate(transform.position) * glm::mat4(transform.rotation) * glm::scale(transform.scale);
		    for (const auto& volumeLight : l3dMesh->GetVolumeLights())
		    {
			    if (const auto* texture = world_triangles::PrimitiveTexture(*l3dMesh, volumeLight.skinID); texture != nullptr)
			    {
				    SubmitBeamMesh(desc.viewId, programs.beam, volumeLight.mesh, model, texture->GetNativeHandle(),
				                   std::nullopt, k_State);
			    }
		    }
	    });
}

void Renderer::DrawTempleGlows(const DrawSceneDesc& desc, const TemplePrograms& programs) const
{
	using namespace ecs::components;
	const auto& temple = Locator::temple::value();
	const auto& registry = Locator::entitiesRegistry::value();
	const bool reflection = desc.viewId == RenderPass::Reflection;
	// The lower detail levels draw no glows, and the room itself shows them only with its light shafts
	if (Locator::config::has_value() && !detail_level::TempleGlowsShown(Locator::config::value().detailLevel, reflection))
	{
		return;
	}
	const auto facing = FacingCamera(*desc.camera);

	registry.Each<const Sprite, const Transform, const TempleInteriorPart>(
	    [&](const Sprite& sprite, const Transform& transform, const TempleInteriorPart& part) {
		    // The temple draws the glows of the rooms it draws whole, and each mirrored room reflects its own glows under
		    // its floor
		    if (!temple_draw::GlowsDrawn(part.room, temple.IsRoomDrawn(part.room), reflection))
		    {
			    return;
		    }
		    BeamMesh glow;
		    AppendGlowQuad(glow, transform.position, sprite.facesCamera ? facing : transform.rotation,
		                   glm::vec2(transform.scale), sprite.uvMin, sprite.uvExtent, sprite.tint);
		    // Added to what is behind by alpha, or blended over it, tested against the rooms' depth
		    const uint64_t blend = sprite.additive ? BGFX_STATE_BLEND_FUNC(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_ONE)
		                                           : BGFX_STATE_BLEND_ALPHA;
		    // the glows name their textures by their ids in the cache
		    const auto& spriteTextures = Locator::resources::value().GetTextures();
		    const std::optional<TextureHandle> alpha =
		        sprite.alpha.has_value() ? std::optional(spriteTextures.Handle(*sprite.alpha)->GetNativeHandle())
		                                 : std::nullopt;
		    SubmitBeamMesh(desc.viewId, programs.beam, glow, glm::mat4(1.0f),
		                   spriteTextures.Handle(sprite.texture)->GetNativeHandle(), alpha,
		                   BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | BGFX_STATE_MSAA | BGFX_STATE_DEPTH_TEST_GEQUAL | blend);
	    });
}
