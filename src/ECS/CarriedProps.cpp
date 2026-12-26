/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "CarriedProps.h"

#include <array>
#include <unordered_map>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "3D/AllMeshes.h"
#include "3D/ObjectMatrix.h"
#include "ECS/Animations.h"
#include "ECS/Components/LivingAction.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/SkeletalAnimation.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Villager.h"
#include "ECS/MobileDrawing.h"
#include "ECS/Registry.h"
#include "ECS/Systems/RenderingSystemInterface.h"
#include "ECS/ToBeDeleted.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "Resources/ResourceManager.h"

namespace openblack::ecs
{
using namespace components;

namespace
{
/// the mesh (AllMeshes.h index) of each CARRIED_OBJECT, 0 = none
constexpr std::array<int32_t, 16> k_PropMeshes = {0, 0, 342, 355, 354, 383, 343, 344, 367, 378, 384, 390, 406, 347, 348, 349};
constexpr uint32_t k_GripBone = 15;

bool Hidden(entt::entity villager)
{
	const auto* action = Locator::entitiesRegistry::value().TryGet<const LivingAction>(villager);
	if (action == nullptr)
	{
		return false;
	}
	const auto state = static_cast<VillagerStates>(action->states[static_cast<size_t>(LivingAction::Index::Top)]);
	// not in the hand, and not in a state that isn't drawn (info.dat clip -4)
	return state == VillagerStates::InHand ||
	       (static_cast<size_t>(state) < 255 &&
	        static_cast<int32_t>(Locator::infoConstants::value().villagerStateTable.at(static_cast<size_t>(state)).animation) ==
	            -4);
}
} // namespace

uint32_t CarriedObjectMesh(int32_t carriedObject)
{
	if (carriedObject < 0 || carriedObject >= static_cast<int32_t>(k_PropMeshes.size()))
	{
		return 0;
	}
	return static_cast<uint32_t>(k_PropMeshes.at(static_cast<size_t>(carriedObject)));
}

void UpdateCarriedProps()
{
	auto& registry = Locator::entitiesRegistry::value();
	// the props of villagers that stop carrying, or are gone
	std::vector<entt::entity> gone;
	registry.Each<const CarriedProp>([&](entt::entity prop, const CarriedProp& carried) {
		const auto* animation =
		    ecs::IsAvailable(carried.owner) ? registry.TryGet<const SkeletalAnimation>(carried.owner) : nullptr;
		if (animation == nullptr || animation->carriedObject != carried.type || PoseBones(*animation).size() <= k_GripBone ||
		    Hidden(carried.owner))
		{
			gone.push_back(prop);
		}
	});
	// (the draw is told a prop goes or comes: its rows are walked after every other thing's, and may be walked again
	// alone)
	const auto propsChanged = []() {
		if (Locator::rendereringSystem::has_value())
		{
			Locator::rendereringSystem::value().PropsChanged();
		}
	};
	for (const auto prop : gone)
	{
		propsChanged();
		registry.Destroy(prop);
	}
	// new props
	std::vector<std::pair<entt::entity, int32_t>> wanted;
	registry.Each<const Villager, const SkeletalAnimation>([&](entt::entity villager, const Villager&,
	                                                           const SkeletalAnimation& animation) {
		const auto type = animation.carriedObject;
		if (type > 1 && type < static_cast<int32_t>(k_PropMeshes.size()) && k_PropMeshes.at(static_cast<size_t>(type)) != 0 &&
		    PoseBones(animation).size() > k_GripBone && !Hidden(villager) && ecs::IsAvailable(villager))
		{
			wanted.emplace_back(villager, type);
		}
	});
	// the props whose drawn matrix was written, whose rows are written again
	std::vector<entt::entity> moved;
	// each owner's prop, found once: the last of the props' list that it owns, as a walk of the list for each one finds
	// (a prop made below belongs to a villager after it in `wanted`, so none of them is looked for again)
	std::unordered_map<entt::entity, entt::entity> props;
	if (!wanted.empty())
	{
		registry.Each<const CarriedProp>(
		    [&props](entt::entity e, const CarriedProp& carried) { props.insert_or_assign(carried.owner, e); });
	}
	for (const auto& [villager, type] : wanted)
	{
		const auto found = props.find(villager);
		entt::entity prop = found != props.end() ? found->second : entt::null;
		if (prop == entt::null)
		{
			prop = registry.Create();
			propsChanged();
			registry.Assign<CarriedProp>(prop, villager, type);
			registry.Assign<Transform>(prop, glm::vec3(0.0f), glm::mat3(1.0f), glm::vec3(1.0f));
			const auto mesh = static_cast<MeshId>(k_PropMeshes.at(static_cast<size_t>(type)));
			registry.Assign<Mesh>(prop, resources::HashIdentifier(mesh), static_cast<int8_t>(0), static_cast<int8_t>(0));
		}
		// the villager's model matrix (ecs::DrawnModel, as RenderingSystem draws it: in the physics its drawn pose between
		// its last two turns, with no slope shear) * bone 15 * the axis swap
		const auto model = DrawnModel(registry, villager);
		glm::mat4 swap(0.0f);
		swap[0] = glm::vec4(-1.0f, 0.0f, 0.0f, 0.0f);
		swap[1] = glm::vec4(0.0f, 0.0f, -1.0f, 0.0f);
		swap[2] = glm::vec4(0.0f, -1.0f, 0.0f, 0.0f);
		swap[3] = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
		const auto& grip = PoseBones(registry.Get<const SkeletalAnimation>(villager))[k_GripBone];
		const auto world = model * grip * swap;
		auto& transform = registry.Get<Transform>(prop);
		const float scale = glm::length(glm::vec3(world[0]));
		transform.position = glm::vec3(world[3]);
		transform.scale = glm::vec3(scale);
		transform.rotation = glm::mat3(world) / (scale > 0.0f ? scale : 1.0f);
		// and the matrix it is drawn with, the same way from the owner's drawing pose (smooth between turns): the
		// Transform above keeps the game's
		const auto drawWorld = DrawnModel(registry, villager, true, PoseOf::Drawing) * grip * swap;
		const float drawScale = glm::length(glm::vec3(drawWorld[0]));
		registry.Get<CarriedProp>(prop).drawModel = affine::Model(
		    glm::vec3(drawWorld[3]), glm::mat3(drawWorld) / (drawScale > 0.0f ? drawScale : 1.0f), glm::vec3(drawScale));
		moved.push_back(prop);
	}
	registry.SetDirty(moved);
}

} // namespace openblack::ecs
