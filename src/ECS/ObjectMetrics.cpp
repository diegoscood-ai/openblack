/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ObjectMetrics.h"

#include <cmath>

#include <algorithm>

#include "3D/AllMeshes.h"
#include "3D/MapCoords.h"
#include "Common/GameAngle.h"
#include "Common/GameDistance.h"
#include "Creature/CreatureCastMoves.h"
#include "Creature/CreatureMorph.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureBodyMetrics.h"
#include "ECS/Components/CreatureDrawPose.h"
#include "ECS/Components/CreatureMind.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/FishFarm.h"
#include "ECS/Components/Fragment.h"
#include "ECS/Components/LandscapeVortex.h"
#include "ECS/Components/MagicFireBall.h"
#include "ECS/Components/MagicShield.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/Mobile.h"
#include "ECS/Components/Pot.h"
#include "ECS/Components/TeleportStone.h"
#include "ECS/Components/Temple.h"
#include "ECS/Components/TownDesireFlag.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/VillageTotem.h"
#include "ECS/Components/Villager.h"
#include "ECS/Components/WorshipSite.h"
#include "ECS/CreaturePose.h"
#include "ECS/LandReseat.h"
#include "ECS/MapPlace.h"
#include "ECS/Registry.h"
#include "ECS/Systems/MeshBoxProviderInterface.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "Resources/ResourceManager.h"

using namespace openblack;
using namespace openblack::ecs::components;

namespace
{
/// Half
constexpr float k_Half = 0.5f;

/// The mesh's bounding box, or nothing when it is not loaded (Locator::meshBoxProvider)
std::optional<AxisAlignedBoundingBox> MeshBox(entt::id_type meshId)
{
	return Locator::meshBoxProvider::value().MeshBox(meshId);
}

const ecs::Registry* RegistryOrNull()
{
	return Locator::entitiesRegistry::has_value() ? &Locator::entitiesRegistry::value() : nullptr;
}

/// The info of a pot entity (its PotInfo row), when it has one
const GPotInfo* PotInfoOf(const ecs::Registry& registry, entt::entity object)
{
	const auto* pot = registry.TryGet<const Pot>(object);
	if (pot == nullptr || pot->type == PotInfo::_COUNT || !Locator::infoConstants::has_value())
	{
		return nullptr;
	}
	return &Locator::infoConstants::value().pot.at(static_cast<size_t>(pot->type));
}

bool IsPileFood(const ecs::Registry& registry, entt::entity object)
{
	// Food, magic food and puzzle grain piles are the pots whose info potType is PileFood
	const auto* info = PotInfoOf(registry, object);
	return info != nullptr && info->potType == PotType::PileFood;
}
} // namespace

namespace openblack::ecs::object
{

glm::vec3 HalfExtents(const AxisAlignedBoundingBox& box)
{
	// size first, then halved: two roundings, as in the original
	const glm::vec3 size = box.maxima - box.minima;
	return {size.x * k_Half, size.y * k_Half, size.z * k_Half};
}

float HalfDiagonal(glm::vec3 half)
{
	// hz hz, + hy hy, + hx hx, then the root, in that order
	const float zz = half.z * half.z;
	const float yy = half.y * half.y;
	const float zy = zz + yy;
	const float xx = half.x * half.x;
	const float sum = zy + xx;
	return std::sqrt(sum);
}

float Radius2D(glm::vec3 half, float scale)
{
	// hx when hz < hx, else hz
	const float larger = half.z < half.x ? half.x : half.z;
	return larger * scale;
}

float Height(glm::vec3 half, float scale)
{
	// the product first, then doubled
	const float product = half.y * scale;
	return product + product;
}

std::optional<glm::vec3> MeshHalfExtents(entt::id_type meshId)
{
	const auto box = MeshBox(meshId);
	if (!box)
	{
		return std::nullopt;
	}
	return HalfExtents(*box);
}

float MeshHalfDiagonal(entt::id_type meshId)
{
	const auto half = MeshHalfExtents(meshId);
	return half ? HalfDiagonal(*half) : 0.0f;
}

float MeshRadius2D(entt::id_type meshId, float scale)
{
	const auto half = MeshHalfExtents(meshId);
	return half ? Radius2D(*half, scale) : 0.0f;
}

float MeshHeight(entt::id_type meshId, float scale)
{
	const auto half = MeshHalfExtents(meshId);
	return half ? Height(*half, scale) : 0.0f;
}

float MeshHalfHeight(entt::id_type meshId)
{
	const auto half = MeshHalfExtents(meshId);
	return half ? half->y : 0.0f;
}

std::optional<glm::vec3> ObjectHalfExtents(entt::entity object)
{
	const auto* registry = RegistryOrNull();
	if (registry == nullptr || !registry->Valid(object))
	{
		return std::nullopt;
	}
	// a town centre's totem is measured by the icon on its plinth, whose scale is the totem's
	if (const auto* totem = registry->TryGet<const VillageTotem>(object); totem != nullptr && registry->Valid(totem->icon))
	{
		if (const auto* icon = registry->TryGet<const Mesh>(totem->icon); icon != nullptr)
		{
			return MeshHalfExtents(icon->id);
		}
	}
	const auto* mesh = registry->TryGet<const Mesh>(object);
	if (mesh == nullptr)
	{
		// a vortex is never drawn, but its own mesh, the vortex cylinder, gives it its size
		if (registry->AllOf<LandscapeVortex>(object))
		{
			return MeshHalfExtents(resources::HashIdentifier(MeshId::SpellVortexCylinder));
		}
		return std::nullopt;
	}
	return MeshHalfExtents(mesh->id);
}

float PileFoodProportionRaised(uint32_t amount, uint32_t maxInPot)
{
	// The unsigned amount over the maximum. With max 0 the original gets inf (-> 1) or NaN
	// (-> 0), the same as dividing by 1
	float p = static_cast<float>(amount) / static_cast<float>(std::max(1u, maxInPot));
	if (p < 0.0f)
	{
		p = 0.0f; // and no floor
	}
	else
	{
		if (p > 1.0f)
		{
			p = 1.0f; // then the floor
		}
		if (p > 0.0f) // p == 0 keeps 0
		{
			const float rest = 1.0f - k_ProportionFloor;
			p = rest * p;
			p = p + k_ProportionFloor;
		}
	}
	const float q = 1.0f - p;
	const float qq = q * q;
	return std::clamp(1.0f - qq, 0.0f, 1.0f);
}

float PileWoodProportionRaised(uint32_t amount, uint32_t maxInPot)
{
	float p = static_cast<float>(amount) / static_cast<float>(std::max(1u, maxInPot));
	if (p > 0.0f)
	{
		const float rest = 1.0f - k_ProportionFloor;
		p = rest * p;
		p = p + k_ProportionFloor;
	}
	return std::clamp(p, 0.0f, 1.0f);
}

const GPotInfo* PotInfoOf(entt::entity object)
{
	const auto* registry = RegistryOrNull();
	return registry != nullptr && registry->Valid(object) ? ::PotInfoOf(*registry, object) : nullptr;
}

bool IsPileFood(entt::entity object)
{
	const auto* registry = RegistryOrNull();
	return registry != nullptr && registry->Valid(object) && ::IsPileFood(*registry, object);
}

float GetProportionRaised(entt::entity pile)
{
	const auto* registry = RegistryOrNull();
	if (registry == nullptr || !registry->Valid(pile))
	{
		return 1.0f;
	}
	const auto* info = ::PotInfoOf(*registry, pile);
	if (info == nullptr)
	{
		return 1.0f;
	}
	const auto& pot = registry->Get<const Pot>(pile);
	switch (info->potType)
	{
	case PotType::PileFood:
		return PileFoodProportionRaised(pot.amount, info->maxAmountInPot);
	case PotType::PileWood:
		return PileWoodProportionRaised(pot.amount, info->maxAmountInPot);
	default:
		return 1.0f;
	}
}

float GetScaleField(entt::entity object)
{
	const auto* registry = RegistryOrNull();
	if (registry == nullptr || !registry->Valid(object))
	{
		return 0.0f;
	}
	if (const auto* shield = registry->TryGet<const MagicShield>(object))
	{
		// the shield's object scale; its Transform carries the drawn scale, which runs behind
		return shield->objectScale;
	}
	if (const auto* heart = registry->TryGet<const CitadelHeart>(object))
	{
		// the heart's scale is the plan's scale;
		// its Transform carries the drawn temple's, 1.0
		return heart->scale;
	}
	if (const auto* flag = registry->TryGet<const TownDesireFlag>(object))
	{
		// a town desire flag's object scale, its desire's; its Transform carries the drawn grow factor
		return flag->objectScale;
	}
	if (registry->AllOf<Creature>(object))
	{
		// a creature's user size: the size it is drawn at (in its temple's pen, the pen's), kept within the sizes a body
		// may take as the game's drawn size always is. Its Transform carries its own size's drawn scale, which depends on
		// its species' mesh
		return creature_morph::ClampScale(creature_pose::DrawnSize(*registry, object));
	}
	const auto* transform = registry->TryGet<const Transform>(object);
	// the uniform scale: every game object's Transform scale is glm::vec3(s)
	return transform != nullptr ? transform->scale.x : 0.0f;
}

float GetScale(entt::entity object)
{
	// the scale field; a creature's is its user size, the size it is drawn at
	return GetScaleField(object);
}

float FootprintRadius(entt::entity object)
{
	const auto half = ObjectHalfExtents(object);
	if (!half)
	{
		return 0.0f; // without a loaded mesh
	}
	return Radius2D(*half, GetScale(object)); // the virtual GetScale
}

float ObjectHeight(entt::entity object)
{
	const auto half = ObjectHalfExtents(object);
	if (!half)
	{
		return 0.0f;
	}
	return Height(*half, GetScaleField(object)); // the scale field, not the virtual GetScale
}

float Get2DRadius(entt::entity object)
{
	const auto* registry = RegistryOrNull();
	if (registry == nullptr || !registry->Valid(object))
	{
		return 0.0f;
	}
	if (registry->AnyOf<Field, FishFarm>(object))
	{
		return k_FieldRadius;
	}
	if (registry->AllOf<TeleportStone>(object))
	{
		return k_MagicTeleportRadius;
	}
	if (registry->AllOf<MagicFireBall>(object))
	{
		return GetScale(object) * k_MagicFireBallRadius;
	}
	if (::IsPileFood(*registry, object))
	{
		// the raised proportion, then the generic radius times it
		const float proportion = GetProportionRaised(object);
		return FootprintRadius(object) * proportion;
	}
	if (registry->AllOf<Creature>(object))
	{
		// the radius its body keeps, as it was last given its size (in its temple's pen, the pen's size)
		if (const auto* pose = registry->TryGet<const CreatureDrawPose>(object); pose != nullptr && pose->radius.has_value())
		{
			return *pose->radius;
		}
		// else its body's measures at the size it is drawn at
		if (const auto* body = registry->TryGet<const CreatureBodyMetrics>(object))
		{
			return creature_morph::Radius(creature_pose::DrawnSize(*registry, object), body->restHeight, body->reach);
		}
	}
	// a creature not made with its body's measures gets the generic one
	return FootprintRadius(object);
}

float GetRadius(entt::entity object)
{
	return Get2DRadius(object);
}

float GetHeight(entt::entity object)
{
	const auto* registry = RegistryOrNull();
	if (registry == nullptr || !registry->Valid(object))
	{
		return 0.0f;
	}
	if (registry->AllOf<MagicFireBall>(object))
	{
		return Get2DRadius(object);
	}
	if (registry->AllOf<Creature>(object))
	{
		// its user size (the size it is drawn at) x 15
		return GetScale(object) * k_CreatureHeightPerScale;
	}
	return ObjectHeight(object);
}

float GetTopPos(entt::entity object)
{
	const auto* registry = RegistryOrNull();
	const auto* transform =
	    registry != nullptr && registry->Valid(object) ? registry->TryGet<const Transform>(object) : nullptr;
	// a town desire flag's top is over its place, not the height it is drawn risen to
	const auto* flag = transform != nullptr ? registry->TryGet<const TownDesireFlag>(object) : nullptr;
	const float altitude =
	    transform != nullptr ? map_coords::FromWorld(flag != nullptr ? flag->place : transform->position).altitude : 0.0f;
	if (registry != nullptr && registry->Valid(object) && registry->AllOf<MagicShield>(object))
	{
		return 0.0f;
	}
	return GetHeight(object) + altitude;
}

float GetHeightForHandAboveInteractObject(entt::entity object)
{
	const auto* registry = RegistryOrNull();
	if (registry != nullptr && registry->Valid(object) && registry->AllOf<FishFarm>(object))
	{
		return k_FieldRadius;
	}
	return GetHeight(object);
}

float GetMeshRadius(entt::entity object)
{
	const auto* registry = RegistryOrNull();
	if (registry == nullptr || !registry->Valid(object))
	{
		return 0.0f;
	}
	if (registry->AnyOf<Field, FishFarm>(object))
	{
		return k_FieldRadius;
	}
	const auto half = ObjectHalfExtents(object);
	return half ? HalfDiagonal(*half) : 0.0f; // no scale
}

float GetHoldRadius(entt::entity object, bool holdTypeAbove)
{
	const auto* registry = RegistryOrNull();
	if (registry != nullptr && registry->Valid(object) && registry->AnyOf<Tree, DeadTree>(object))
	{
		return Get2DRadius(object) * k_TreeHoldFactor;
	}
	if (holdTypeAbove)
	{
		return GetHeight(object) * k_HoldAboveHeightFactor;
	}
	return Get2DRadius(object);
}

float GetDefaultFireRadius(entt::entity object)
{
	const auto* registry = RegistryOrNull();
	if (registry != nullptr && registry->Valid(object))
	{
		if (registry->AllOf<DeadTree>(object))
		{
			return GetHeight(object) * k_DeadTreeFireFactor;
		}
		if (registry->AllOf<WorshipSite>(object))
		{
			return k_WorshipSiteRadius;
		}
	}
	return Get2DRadius(object);
}

namespace
{
float TreeHugRadius(entt::entity object)
{
	// Get2DRadius x 0.1, capped at 0.25
	const float scaled = Get2DRadius(object) * k_TreeHugFactor;
	return scaled > k_TreeHugMax ? k_TreeHugMax : scaled;
}
} // namespace

float GetVillagerHugRadius(entt::entity object)
{
	const auto* registry = RegistryOrNull();
	if (registry != nullptr && registry->Valid(object) && registry->AllOf<Tree>(object))
	{
		return TreeHugRadius(object);
	}
	const float scaled = Get2DRadius(object) * k_HugRadiusFactor;
	return scaled + k_HugRadiusMargin;
}

float GetRoutePlanRadius(entt::entity object)
{
	const auto* registry = RegistryOrNull();
	if (registry != nullptr && registry->Valid(object) && registry->AllOf<Tree>(object))
	{
		return TreeHugRadius(object);
	}
	if (registry != nullptr && registry->Valid(object) && registry->AllOf<Temple>(object))
	{
		return Get2DRadius(object) * k_CitadelHeartRoutePlanFactor;
	}
	return Get2DRadius(object); // with no creature
}

float GetNavRadius(entt::entity creature)
{
	const auto* registry = RegistryOrNull();
	if (registry == nullptr || !registry->Valid(creature))
	{
		return 0.0f;
	}
	const auto* body = registry->TryGet<const Creature>(creature);
	if (body == nullptr)
	{
		return Get2DRadius(creature);
	}
	// shut in, its radius as it is drawn; else its radius rescaled from the size it was drawn at to its own size, in
	// this order
	if (const auto* mind = registry->TryGet<const CreatureMindState>(creature); mind != nullptr && mind->trapped)
	{
		return Get2DRadius(creature);
	}
	// the drawn size as it is held (a script's height writes it at once, unclamped), or with no pose its own, clamped
	const auto* pose = registry->TryGet<const CreatureDrawPose>(creature);
	const float drawn = pose != nullptr && pose->size.has_value()
	                        ? *pose->size
	                        : creature_morph::ClampScale(creature_pose::DrawnSize(*registry, creature));
	return (body->size / drawn) * Get2DRadius(creature);
}

float GetRoutePlanRadius(entt::entity object, entt::entity creature)
{
	const auto* registry = RegistryOrNull();
	if (registry == nullptr || !registry->Valid(creature) || !registry->Valid(object) || registry->AnyOf<Tree, Temple>(object))
	{
		return GetRoutePlanRadius(object); // a tree's and the citadel heart's take no notice of the creature
	}
	return creature_cast_moves::RoutePlanRadius(Get2DRadius(object), GetHeight(object), false, GetHeight(creature),
	                                            GetNavRadius(creature));
}

namespace
{
std::optional<glm::vec3> PositionOf(entt::entity object)
{
	const auto* registry = RegistryOrNull();
	if (registry == nullptr || !registry->Valid(object))
	{
		return std::nullopt;
	}
	const auto* transform = registry->TryGet<const Transform>(object);
	if (transform == nullptr)
	{
		return std::nullopt;
	}
	// a town desire flag stands at its place: its Transform carries the height it is drawn risen to
	if (const auto* flag = registry->TryGet<const TownDesireFlag>(object))
	{
		return flag->place;
	}
	return transform->position;
}
} // namespace

float GetDistanceFromObject(entt::entity object, entt::entity other)
{
	if (const auto* registry = RegistryOrNull();
	    registry != nullptr && registry->Valid(object) && registry->AllOf<WorshipSite, Transform>(object))
	{
		// the distance from the site's centre, less its real radius plus the other's Get2DRadius
		const auto b = PositionOf(other);
		const float distance = b ? game_math::GetDistanceInMetres(WorshipSiteCentre(object), *b) : 0.0f;
		const float otherRadius = Get2DRadius(other);
		const float radii = k_WorshipSiteRadius + otherRadius;
		return distance - radii;
	}
	const auto a = PositionOf(object);
	const auto b = PositionOf(other);
	const float distance = a && b ? game_math::GetDistanceInMetres(*a, *b) : 0.0f;
	const float otherRadius = Get2DRadius(other);
	const float radii = Get2DRadius(object) + otherRadius; // added first, then subtracted from the distance
	return distance - radii;
}

float GetDistanceFromObject(entt::entity object, glm::vec3 point)
{
	const auto a = PositionOf(object);
	const float distance = a ? game_math::GetDistanceInMetres(*a, point) : 0.0f;
	return distance - GetRadius(object);
}

bool IsTouching(entt::entity object, entt::entity other, float margin)
{
	return GetDistanceFromObject(object, other) <= margin;
}

bool IsTouching(entt::entity object, glm::vec3 point)
{
	return GetDistanceFromObject(object, point) <= 0.0f;
}

BoundingSphere GetBoundingSphere(entt::entity object)
{
	const float h = GetHeight(object) * k_Half;
	float r = Get2DRadius(object);
	if (const auto* registry = RegistryOrNull();
	    registry != nullptr && registry->Valid(object) &&
	    registry->AnyOf<Villager, Animal, MobileStatic, DeadTree, Fragment, TeleportStone>(object))
	{
		// living things and mobile statics: the same routine with the radius halved before the square
		r = r * k_Half;
	}
	const float rr = r * r;
	const float hh = h * h;
	const float radius = std::sqrt(rr + hh);
	const auto position = PositionOf(object).value_or(glm::vec3(0.0f));
	// x, z from the map coords; y = ground + altitude, then + h
	auto centre = map_coords::ToWorld(map_coords::FromWorld(position));
	centre.y = centre.y + h;
	return {centre, radius};
}

glm::vec3 WorshipSiteCentre(entt::entity site)
{
	const auto* registry = RegistryOrNull();
	const auto* transform = registry != nullptr && registry->Valid(site) ? registry->TryGet<const Transform>(site) : nullptr;
	if (transform == nullptr)
	{
		return glm::vec3(0.0f);
	}
	// per component: (m[i] x 12.55 - m[6 + i] x 26.1) + m[9 + i], the right and forward rows and
	// the position; spelled out so that no FMA joins them
	const glm::vec3& right = transform->rotation[0];
	const glm::vec3& forward = transform->rotation[2];
	glm::vec3 centre;
	for (int i = 0; i < 3; ++i)
	{
		const float r = right[i] * k_WorshipSiteCentreRight;
		const float f = forward[i] * k_WorshipSiteCentreBack;
		const float d = r - f;
		centre[i] = d + transform->position[i];
	}
	return centre;
}

map_coords::MapCoords MapCoordsOf(entt::entity object)
{
	const auto position = PositionOf(object);
	if (!position)
	{
		return map_coords::MapCoords {};
	}
	auto coords = map_coords::FromWorld(*position);
	// a thing the land changed under while it stayed keeps the altitude it was put at
	if (const auto* registry = RegistryOrNull(); registry != nullptr)
	{
		// a thing the game put at an exact map position is there, at the altitude it was put at, while it stays
		if (const auto kept = map_place::KeptOf(*registry, object))
		{
			return *kept;
		}
		if (const auto kept = land_reseat::KeptAltitude(*registry, object, *position))
		{
			coords.altitude = *kept;
		}
	}
	return coords;
}

map_coords::MapCoords GetNearestPosOfObject(entt::entity object, entt::entity other)
{
	const auto me = MapCoordsOf(object);
	const float angle = game_math::Get3DAngleFromXZ(me, MapCoordsOf(other));
	const float otherRadius = Get2DRadius(other);
	const float radius = Get2DRadius(object) + otherRadius;
	return me + game_math::GetPosFromAngle(angle, radius);
}

map_coords::MapCoords GetNearestEdgeToPos(entt::entity object, const map_coords::MapCoords& pos)
{
	const auto me = MapCoordsOf(object);
	const float angle = game_math::Get3DAngleFromXZ(me, pos);
	return me + game_math::GetPosFromAngle(angle, Get2DRadius(object));
}

map_coords::MapCoords GetNearestEdge(entt::entity object, float angle, float extra)
{
	const float radius = Get2DRadius(object) + extra;
	return MapCoordsOf(object) + game_math::GetPosFromAngle(angle, radius);
}

map_coords::MapCoords GetWorkingPos(entt::entity object, entt::entity other)
{
	const auto me = MapCoordsOf(object);
	const float angle = game_math::Get3DAngleFromXZ(me, MapCoordsOf(other));
	const float myRadius = GetRadius(object);
	const float radius = GetRadius(other) + myRadius;
	return me + game_math::GetPosFromAngle(angle, radius);
}

map_coords::MapCoords TreeGetWorkingPos(entt::entity tree, entt::entity other)
{
	const auto me = MapCoordsOf(tree);
	const float angle = game_math::Get3DAngleFromXZ(me, MapCoordsOf(other));
	const float radius = Get2DRadius(other) + k_TreeWorkingReach;
	return me + game_math::GetPosFromAngle(angle, radius);
}

map_coords::MapCoords BigForestGetArrivePos(entt::entity bigForest, entt::entity villager)
{
	const auto me = MapCoordsOf(bigForest);
	const float angle = game_math::Get3DAngleFromXZ(me, MapCoordsOf(villager));
	const float radius = GetRadius(bigForest) * k_Half;
	return me + game_math::GetPosFromAngle(angle, radius);
}

} // namespace openblack::ecs::object
