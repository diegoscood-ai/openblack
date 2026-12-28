/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ScaffoldGhosts.h"

#include <cmath>
#include <cstdint>

#include <algorithm>
#include <utility>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/vec3.hpp>

#include "3D/LandLight.h"
#include "3D/MapCoords.h"
#include "3D/ObjectMatrix.h"
#include "Camera/Camera.h"
#include "ECS/Abodes.h"
#include "ECS/BuildingSites.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/Scaffold.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Workshop.h"
#include "ECS/DrawList/DrawSteps.h"
#include "ECS/MobileDrawing.h"
#include "ECS/PlacedTurn.h"
#include "ECS/Registry.h"
#include "ECS/Scaffolds.h"
#include "ECS/Systems/DebugHooksInterface.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "ECS/Systems/ObjectDrawListSystemInterface.h"
#include "ECS/Town/Workshops.h"
#include "GameClock.h"
#include "Graphics/ArgbColour.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "Worship/SpecialPoints.h"

namespace openblack::graphics::scaffold_ghosts
{
namespace
{
Debug* DebugState()
{
	return Locator::debugHooks::has_value() ? &Locator::debugHooks::value().Get<Debug>() : nullptr;
}

/// The land's light and colour at a map position, as the scaffold's draws take them: the cell light of the cell the
/// position is in (its cell numbers unsigned, so a position west or north of the map is off it), almost unmixed, with
/// no haze
land_light::Sample CellLightAt(const map_coords::MapCoords& coords)
{
	return land_light::AtCellShift(land_light::GetCells(), land_light::CurrentTable(), map_coords::Cell(coords));
}

/// A see-through model drawn as one of the original's 3D objects given its colour and specular and drawn with the
/// global alpha: blended by the colour's alpha, sorted on its own
particles::mesh_atoms::Instance SeeThrough(entt::id_type mesh, const glm::mat4& model, const land_light::Sample& light,
                                           uint8_t alpha)
{
	return {
	    .meshId = mesh,
	    .model = model,
	    .alpha = static_cast<float>(alpha) / 255.0f,
	    .uv = {0.0f, 0.0f},
	    .translucent = true,
	    .additive = false,
	    .colour = {static_cast<uint8_t>(argb_colour::Red(light.diffuse)),
	               static_cast<uint8_t>(argb_colour::Green(light.diffuse)),
	               static_cast<uint8_t>(argb_colour::Blue(light.diffuse))},
	    .landscapeColour = false,
	    .specular = light.specular,
	    .globalAlpha = true,
	};
}

/// The ghost of the scaffold the player's hand holds, if it shows this frame
std::optional<particles::mesh_atoms::Instance> HeldGhost(Debug* debug)
{
	if (!Locator::handSystem::has_value() || !Locator::entitiesRegistry::has_value() || !Locator::infoConstants::has_value())
	{
		return std::nullopt;
	}
	const auto held = Locator::handSystem::value().GetHeldObject();
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	if (!held.has_value() || !registry.Valid(*held))
	{
		return std::nullopt;
	}
	// only while it offers a building, and with that building's model
	const auto* scaffold = registry.TryGet<const ecs::components::Scaffold>(*held);
	if (scaffold == nullptr || !ecs::scaffolds::HasPlan(*held, false) || scaffold->phantomMesh == 0)
	{
		return std::nullopt;
	}
	const auto pose = ecs::scaffold_ghost::HeldPoseOf(
	    {
	        .fade = scaffold->fade,
	        .appearing = (scaffold->flags & ecs::components::Scaffold::k_FadePhase) != 0,
	        .scale = scaffold->phantomScale,
	        .yAngle = scaffold->phantomAngle,
	    },
	    game_clock::VisualMs(), Locator::infoConstants::value().scaffold.phantomBuildingRotationPerGameTurn);
	if (!pose.has_value())
	{
		return std::nullopt;
	}
	// at the hand's point through a map position and back: on the map's grid, as high above the land as the hand
	const auto hand = Locator::handSystem::value().GetPlayerHands()[0];
	const auto* handTransform = registry.Valid(hand) ? registry.TryGet<const ecs::components::Transform>(hand) : nullptr;
	if (handTransform == nullptr)
	{
		return std::nullopt;
	}
	const auto coords = map_coords::FromWorld(handTransform->position);
	const auto light = CellLightAt(coords);
	const auto alpha = ecs::scaffold_ghost::HeldAlpha(light.diffuse);
	if (debug != nullptr)
	{
		debug->held = pose;
		debug->heldAlpha = alpha;
	}
	return SeeThrough(scaffold->phantomMesh, affine::PlacementMatrix(map_coords::ToWorld(coords), pose->yAngle, pose->scale),
	                  light, alpha);
}

/// The ghosts of the scaffolds on building sites: each scaffold that belongs to a site and has a phantom shows the
/// building it goes into where the building stands, on the map's grid at the building's own angle and size, with the
/// land's cell light at the building and the alpha the share built leaves (scaffold_ghost::SiteAlpha). Every player's,
/// wherever it is
void AddSiteGhosts(std::vector<particles::mesh_atoms::Instance>& result)
{
	if (!Locator::entitiesRegistry::has_value())
	{
		return;
	}
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	registry.Each<const ecs::components::Scaffold>([&](entt::entity, const ecs::components::Scaffold& scaffold) {
		if (scaffold.site == entt::null || scaffold.phantomMesh == 0)
		{
			return;
		}
		const auto building = ecs::building_sites::GetBuilding(scaffold.site);
		const auto* buildingTransform =
		    registry.Valid(building) ? registry.TryGet<const ecs::components::Transform>(building) : nullptr;
		if (buildingTransform == nullptr)
		{
			return; // (port guard) the original reads the site's building without a test
		}
		const auto coords = map_coords::FromWorld(buildingTransform->position);
		const auto light = CellLightAt(coords);
		const auto alpha = ecs::scaffold_ghost::SiteAlpha(light.diffuse, ecs::abodes::GetPercentBuilt(building));
		const float yAngle = ecs::placed_turn::AnglesOf(registry, building).y;
		result.push_back(SeeThrough(scaffold.phantomMesh,
		                            affine::PlacementMatrix(map_coords::ToWorld(coords), yAngle, buildingTransform->scale.x),
		                            light, alpha));
	});
}
/// The pulse of the workshops' scaffold previews, in game ms: one clock for every workshop, moved on by the frame's game
/// time each time a workshop is drawn and wrapped past its 2000 ms period, as the game's static (AdvancePreviewPulse);
/// with the value it had before the frame's first workshop, which the frame's draws step on from
struct PreviewPulseState
{
	uint32_t beforeFrame {0};
	uint32_t now {0};
};
PreviewPulseState& PreviewPulse()
{
	static PreviewPulseState s_Pulse;
	return s_Pulse;
}
constexpr uint32_t k_PulsePeriod = 2000;
/// The pulse moved on for one drawn workshop
void StepPulse(uint32_t& pulse)
{
	pulse += game_clock::FrameGameMs();
	if (pulse > k_PulsePeriod)
	{
		pulse %= k_PulsePeriod;
	}
}

/// The preview of the scaffolds a drawn workshop has had taken away: each one whose slot is taken away is drawn again
/// at its slot (the slot's special point, on the land, turned by the point's three angles, at the scaffold's size), in
/// the land's cell light at that place and blended by its alpha, a third of the light's alpha pulsing over two seconds;
/// its alpha tested parts take an alpha reference that follows the alpha (alpha x 250 / 255 - 10, not below 0)
void AddWorkshopPreviews(std::vector<particles::mesh_atoms::Instance>& result)
{
	if (!Locator::entitiesRegistry::has_value() || !Locator::objectDrawListSystem::has_value())
	{
		return;
	}
	constexpr float k_TwoPi = 6.2831855f;
	constexpr float k_PreviewAlpha = 1.0f / 3.0f;
	constexpr int32_t k_MaxAlphaRef = 250;
	constexpr int32_t k_MaxDrawAlpha = 255;
	constexpr int32_t k_MinAlphaRef = 10;
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	// each workshop's previews at the pulse its own draw moved it to, stepped from where the frame began: each drawn
	// workshop queues a Z object at its place, and the drain calls them back far to near (draw_steps::DrainOrder), each
	// one stepping the pulse before it draws
	std::vector<entt::entity> workshops;
	std::vector<glm::vec3> places;
	for (const auto workshop : Locator::objectDrawListSystem::value().DrawnThisFrame())
	{
		if (registry.Valid(workshop) && ecs::workshops::IsWorkshop(workshop))
		{
			workshops.push_back(workshop);
			places.push_back(ecs::DrawnPosition(registry, workshop));
		}
	}
	std::vector<uint32_t> pulses(workshops.size());
	{
		const auto camera = Locator::camera::has_value() ? Locator::camera::value().GetOrigin() : glm::vec3(0.0f);
		uint32_t pulse = PreviewPulse().beforeFrame;
		for (const auto index : ecs::draw_steps::DrainOrder(places, camera))
		{
			StepPulse(pulse);
			pulses[index] = pulse;
		}
	}
	for (size_t i = 0; i < workshops.size(); ++i)
	{
		const auto workshop = workshops[i];
		const auto pulse = pulses[i];
		const auto* w = registry.TryGet<const ecs::components::Workshop>(workshop);
		if (w == nullptr)
		{
			continue;
		}
		for (const auto scaffold : w->scaffolds)
		{
			const auto slot = registry.Valid(scaffold) ? ecs::scaffolds::GetSlot(scaffold) : -1;
			if (slot < 0 || static_cast<size_t>(slot) >= w->slots.size() ||
			    w->slots.at(static_cast<size_t>(slot)) != ecs::components::Workshop::k_SlotTakenAway)
			{
				continue;
			}
			const auto* mesh = registry.TryGet<const ecs::components::Mesh>(scaffold);
			const auto* transform = registry.TryGet<const ecs::components::Transform>(scaffold);
			const auto point = worship::GetSpecialPoint(workshop, slot + 6);
			if (mesh == nullptr || transform == nullptr)
			{
				continue;
			}
			const auto coords = ecs::workshops::GetSlotPos(workshop, slot, nullptr);
			const auto rotation =
			    ecs::workshops::SnappedRotation(point.has_value() ? std::optional(point->rotation) : std::nullopt);
			const glm::mat4 model = glm::translate(glm::mat4(1.0f), map_coords::ToWorld(coords)) * glm::mat4(rotation) *
			                        glm::scale(glm::mat4(1.0f), glm::vec3(transform->scale.x));
			const auto light = CellLightAt(coords);
			const auto alpha = static_cast<int32_t>(
			    static_cast<float>(light.diffuse >> 24u) * k_PreviewAlpha *
			    (std::cos(static_cast<double>(static_cast<float>(pulse) * k_TwoPi / static_cast<float>(k_PulsePeriod))) + 1.0) *
			    0.5);
			auto instance = SeeThrough(mesh->id, model, light, static_cast<uint8_t>(std::clamp(alpha, 0, 255)));
			instance.forcedAlphaRef = static_cast<uint8_t>(std::max(alpha * k_MaxAlphaRef / k_MaxDrawAlpha - k_MinAlphaRef, 0));
			result.push_back(std::move(instance));
		}
	}
}
} // namespace

void AdvancePreviewPulse()
{
	if (!Locator::entitiesRegistry::has_value() || !Locator::objectDrawListSystem::has_value())
	{
		return;
	}
	auto& state = PreviewPulse();
	state.beforeFrame = state.now;
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	for (const auto workshop : Locator::objectDrawListSystem::value().DrawnThisFrame())
	{
		if (!registry.Valid(workshop) || !ecs::workshops::IsWorkshop(workshop))
		{
			continue;
		}
		StepPulse(state.now);
	}
}

std::vector<particles::mesh_atoms::Instance> Instances()
{
	std::vector<particles::mesh_atoms::Instance> result;
	auto* debug = DebugState();
	if (debug != nullptr)
	{
		debug->held.reset();
		debug->siteGhosts = 0;
	}
	if (debug != nullptr && debug->hidden)
	{
		return result;
	}
	if (auto held = HeldGhost(debug); held.has_value())
	{
		result.push_back(std::move(*held));
	}
	const auto heldCount = result.size();
	AddSiteGhosts(result);
	AddWorkshopPreviews(result);
	if (debug != nullptr)
	{
		debug->siteGhosts = static_cast<uint32_t>(result.size() - heldCount);
	}
	return result;
}
} // namespace openblack::graphics::scaffold_ghosts
