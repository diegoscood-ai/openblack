/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ObjectGhosts.h"

#include <algorithm>
#include <exception>
#include <utility>

#include <entt/core/hashed_string.hpp>
#include <glm/mat4x4.hpp>
#include <spdlog/spdlog.h>

#include "3D/FrameAnim.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/Transform.h"
#include "ECS/MobileDrawing.h"
#include "ECS/Registry.h"
#include "ECS/Systems/RenderingSystemInterface.h"
#include "ECS/Systems/WorldEffectsInterface.h"
#include "FileSystem/FileSystemInterface.h"
#include "Graphics/ArgbColour.h"
#include "Locator.h"
#include "Resources/Loaders.h"
#include "Resources/ResourcesInterface.h"
#include "Visual/RenderModes.h"

namespace openblack::ecs::object_ghosts
{
namespace
{
/// The second pass's forced ALPHAREF: the model's own materials, cut off at 10
constexpr uint8_t k_SecondPassAlphaRef = 10;

struct Ghost
{
	entt::id_type meshId;
	glm::mat4 model;
	float remainingMs;
	/// the land light its object's row was drawn with (land_light::RowLightCode; 0: none drawn)
	uint32_t light {0};
	/// Drawn at least once: its time falls after each draw
	bool drawn {false};
};

/// What this module keeps between calls (Locator::worldEffects)
struct ObjectGhostsState
{
	std::vector<Ghost> ghosts {};
	/// The object a KeepDrawnPose holds, and the matrix it was drawn with then
	std::optional<std::pair<entt::entity, glm::mat4>> kept {};
	/// The game ms of the frame the ghosts were last drawn in, which their time falls by after that draw
	float lastFrameMs {0.0f};
};

ObjectGhostsState& ObjectGhostsData()
{
	return openblack::Locator::worldEffects::value().Get<ObjectGhostsState>();
}
} // namespace

void Add(entt::entity object)
{
	if (!Locator::entitiesRegistry::has_value() || !Locator::worldEffects::has_value())
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(object))
	{
		return;
	}
	const auto* mesh = registry.TryGet<const components::Mesh>(object);
	const auto* transform = registry.TryGet<const components::Transform>(object);
	if (mesh == nullptr || transform == nullptr)
	{
		return;
	}
	// the matrix it is drawn with now, as the original copies its model's: in the hand, in flight between two physics
	// turns, or on the ground
	auto& data = ObjectGhostsData();
	const auto model =
	    data.kept.has_value() && data.kept->first == object ? data.kept->second : DrawnBodyModel(registry, object);
	// the land light its object was last drawn with, which the ghost keeps ((inferred) the ghost's draw samples no
	// light of its own, docs/wiki/world/haze-and-mist.md)
	uint32_t light = 0;
	if (Locator::rendereringSystem::has_value())
	{
		const auto& context = Locator::rendereringSystem::value().GetContext();
		if (const auto drawn = context.entityInstances.find(object);
		    drawn != context.entityInstances.end() && drawn->second.index < context.instanceColours.size())
		{
			light = argb_colour::InstanceLandLight(context.instanceColours[drawn->second.index]);
		}
	}
	data.ghosts.push_back({.meshId = mesh->id, .model = model, .remainingMs = graphics::frame_anim::k_GhostMs, .light = light});
}

KeepDrawnPose::KeepDrawnPose(entt::entity object)
{
	if (!Locator::entitiesRegistry::has_value() || !Locator::worldEffects::has_value())
	{
		return;
	}
	const auto& registry = Locator::entitiesRegistry::value();
	if (registry.Valid(object) && registry.AllOf<components::Transform>(object))
	{
		ObjectGhostsData().kept = std::pair(object, DrawnBodyModel(registry, object));
	}
}

KeepDrawnPose::~KeepDrawnPose()
{
	if (Locator::worldEffects::has_value())
	{
		ObjectGhostsData().kept.reset();
	}
}

void Update(float frameMs)
{
	if (!Locator::worldEffects::has_value())
	{
		return;
	}
	// The game draws each ghost at its time, then lowers it by that frame's game ms, at least 0, and lets go of a ghost
	// at 0 as the next frame lists them, before drawing: so here, at the frame's start, each ghost drawn last frame
	// takes last frame's step, and the ones that ran out go undrawn
	auto& data = ObjectGhostsData();
	for (auto& ghost : data.ghosts)
	{
		if (ghost.drawn)
		{
			const auto step = graphics::frame_anim::GhostStep(ghost.remainingMs, data.lastFrameMs);
			ghost.remainingMs = step.expired ? -1.0f : step.remainingMs;
			ghost.drawn = false;
		}
	}
	std::erase_if(data.ghosts, [](const Ghost& ghost) { return ghost.remainingMs < 0.0f; });
	data.lastFrameMs = frameMs;
}

size_t Count()
{
	return Locator::worldEffects::has_value() ? ObjectGhostsData().ghosts.size() : 0;
}

std::array<Pass, 2> Passes(float t) noexcept
{
	const auto frame = graphics::frame_anim::GhostFrame(t);
	return {{{.uv = frame.uv,
	          .mode = graphics::render_modes::Mode::ChromaDepthOnly,
	          .mask = true,
	          .alphaRef = frame.materialByte,
	          .depthEqual = false},
	         {.uv = {0.0f, 0.0f}, .mode = std::nullopt, .mask = false, .alphaRef = k_SecondPassAlphaRef, .depthEqual = true}}};
}

entt::id_type MaskTexture() noexcept
{
	return entt::hashed_string("effects/cool_effect").value();
}

void LoadMaskTexture()
{
	if (!Locator::resources::has_value() || !Locator::filesystem::has_value())
	{
		return;
	}
	auto& textures = Locator::resources::value().GetTextures();
	if (textures.Contains(MaskTexture()))
	{
		return;
	}
	// the game makes cool_effect one texture of its colour file and its alpha file, cut to four bits a channel, and the
	// mask's holes are its alpha
	auto& fileSystem = Locator::filesystem::value();
	const auto directory = fileSystem.GetPath<filesystem::Path::Textures>();
	try
	{
		textures.Load(MaskTexture(), resources::Texture2DLoader::FromColourAlphaTag {}, "effects/cool_effect",
		              resources::Texture2DLoader::ColourAlphaDesc {
		                  .colour = fileSystem.FindPath(directory / "cool_effect.raw"),
		                  .alpha = directory / "cool_effecta.raw",
		                  .packing = resources::Texture2DLoader::ColourAlpha::Argb4444,
		                  .wrap = graphics::Wrapping::Repeat,
		              });
	}
	catch (const std::exception& e)
	{
		SPDLOG_LOGGER_WARN(spdlog::get("game"), "the objects' ghosts: cannot load their mask: {}", e.what());
	}
}

std::vector<particles::mesh_atoms::Instance> Instances()
{
	std::vector<particles::mesh_atoms::Instance> result;
	if (!Locator::worldEffects::has_value())
	{
		return result;
	}
	if (!ObjectGhostsData().ghosts.empty())
	{
		LoadMaskTexture();
	}
	for (auto& ghost : ObjectGhostsData().ghosts)
	{
		ghost.drawn = true;
		for (const auto& pass : Passes(ghost.remainingMs))
		{
			result.push_back({
			    .meshId = ghost.meshId,
			    .model = ghost.model,
			    .alpha = 1.0f,
			    .uv = {pass.uv.x, pass.uv.y},
			    .translucent = false,
			    .additive = false,
			    .colour = {0xFF, 0xFF, 0xFF},
			    .landscapeColour = true,
			    .mode = pass.mode,
			    .forcedAlphaRef = pass.alphaRef,
			    .depthEqual = pass.depthEqual,
			    .texture = pass.mask ? std::optional(MaskTexture()) : std::nullopt,
			    .sourceLightCode = ghost.light,
			});
		}
	}
	return result;
}

void Clear()
{
	if (Locator::worldEffects::has_value())
	{
		ObjectGhostsData().ghosts.clear();
	}
}
} // namespace openblack::ecs::object_ghosts
