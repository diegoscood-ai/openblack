/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "RoutePlanWorld.h"

#include <cmath>
#include <cstdlib>

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <set>

#include <spdlog/spdlog.h>

#include "3D/L3DMesh.h"
#include "3D/LandAvoid.h"
#include "Common/X87Precision.h"
#include "Creature/CreatureCastMoves.h"
#include "ECS/Abodes.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/AnimatedStatic.h"
#include "ECS/Components/BuildingSite.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureLocomotion.h"
#include "ECS/Components/Feature.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/FishFarm.h"
#include "ECS/Components/Flowers.h"
#include "ECS/Components/FootballPitch.h"
#include "ECS/Components/Fragment.h"
#include "ECS/Components/LandscapeVortex.h"
#include "ECS/Components/MagicShield.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/Pot.h"
#include "ECS/Components/ScriptHighlight.h"
#include "ECS/Components/StreetLantern.h"
#include "ECS/Components/Temple.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/VillageTotem.h"
#include "ECS/Components/Villager.h"
#include "ECS/Components/Wonder.h"
#include "ECS/Effects/Alignment.h"
#include "ECS/Fire/FireEffect.h"
#include "ECS/MapCells.h"
#include "ECS/ObjectMetrics.h"
#include "ECS/Physics/FromHand.h"
#include "ECS/Registry.h"
#include "ECS/ScriptHeld.h"
#include "ECS/Systems/AnimatedStaticSystemInterface.h"
#include "ECS/Systems/RoutePlanStateSystemInterface.h"
#include "ECS/Vortex.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "Magic/Objects/MapShield.h"
#include "Resources/ResourceManager.h"
#include "Resources/ResourcesInterface.h"
#include "RoutePlanner/ObstacleGrid.h"
#include "RoutePlanner/RouteFollower.h"

using namespace openblack;
using namespace openblack::ecs;
using namespace openblack::ecs::components;
using route_planner::Point2D;
namespace x87 = openblack::game_math::x87;

namespace
{
constexpr float k_MetresToFixed = 6553.6f;          ///< metres to MapCoords
constexpr float k_LandAvoidRadius = 7.1f;           ///< the land-avoid circle at a cell's centre
constexpr float k_MinRadius = 0.05f;                ///< the smallest circle
constexpr float k_FireExtra = 5.0f;                 ///< added round a thing with a fire, in a creature's plan
constexpr float k_LongSide = 1.2f;                  ///< a side this much longer than the other is the long side
constexpr float k_FifthOfLong = 0.2f;               ///< a fifth of the long side
constexpr double k_CircleRadiusFactor = 1.15;       ///< the circles along the long side, a bit wider than the short side
constexpr float k_QuarterTurn = 1.57079637f;        ///< pi / 2

const Registry& Entities()
{
	return Locator::entitiesRegistry::value();
}

void Emit(entt::entity object, route_planner::ObstacleGrid& holder, const Point2D& centre, float radius, int32_t notify,
          route_plan_world::CircleFn callback, void* context)
{
	// the callback when given (the push-out's), else AddObject
	if (callback != nullptr)
	{
		callback(context, object, centre, radius, notify);
	}
	else
	{
		holder.AddObject(route_plan_world::IdOf(object), centre, radius, notify);
	}
}

bool IsPileFood(entt::entity object)
{
	// food piles (and magic food / puzzle grain): the pots whose info potType is PileFood
	const auto* pot = Entities().TryGet<const Pot>(object);
	if (pot == nullptr || pot->type == PotInfo::_COUNT || !Locator::infoConstants::has_value())
	{
		return false;
	}
	return Locator::infoConstants::value().pot.at(static_cast<size_t>(pot->type)).potType == PotType::PileFood;
}

/// A thing this share of a creature's height or taller is in its way (a tree: the second share)
constexpr float k_LowObjectShare = 0.1f;
constexpr float k_TallTreeShare = 1.5f;
/// A building more than this share built has begun
constexpr float k_BegunShare = 0.01f;

/// The class rule a thing is avoided by (route_plan_world::MustAvoidByRule), from its components and type
route_plan_world::AvoidRule AvoidRuleOf(entt::entity object)
{
	using route_plan_world::AvoidRule;
	const auto& registry = Entities();
	// a football pitch by its class, whatever its info row's type, as are the livings
	if (registry.AnyOf<Villager, Animal, Creature, FishFarm, StreetLantern, FootballPitch>(object))
	{
		return AvoidRule::Never;
	}
	if (registry.AnyOf<DeadTree, Field>(object) || IsPileFood(object))
	{
		return AvoidRule::BurningUnlessScripted;
	}
	if (registry.AllOf<Fragment>(object))
	{
		return AvoidRule::WhileBurning;
	}
	if (registry.AllOf<AnimatedStatic>(object))
	{
		return AvoidRule::Always;
	}
	if (registry.AllOf<Tree>(object))
	{
		return AvoidRule::TreeTallOrBurning;
	}
	const auto type = map_cells::TypeOf(object);
	if (type == ObjectType::Football || type == ObjectType::ArenaSpellIcon || type == ObjectType::Prayer)
	{
		return AvoidRule::Never;
	}
	if (type == ObjectType::BigForest)
	{
		return AvoidRule::WhileBurning;
	}
	if (registry.AnyOf<Abode, Feature, Temple, VillageTotem, Flowers, Wonder>(object))
	{
		return AvoidRule::BuildingTallOrBurning;
	}
	return AvoidRule::TallOrBurning;
}

/// Whether a building has begun: more than a hundredth built, or with scaffolds on its site
bool Begun(entt::entity object)
{
	const auto& registry = Entities();
	float built = 1.0f;
	if (const auto* abode = registry.TryGet<const Abode>(object))
	{
		built = abode->percentBuilt;
	}
	else if (const auto* feature = registry.TryGet<const Feature>(object))
	{
		built = feature->percentBuilt;
	}
	else if (const auto* temple = registry.TryGet<const CitadelPartBuild>(object))
	{
		built = temple->percentBuilt;
	}
	if (built > k_BegunShare)
	{
		return true;
	}
	const auto site = registry.AllOf<Abode>(object) ? abodes::GetBuildingSite(object) : entt::entity(entt::null);
	const auto* building = site != entt::null && registry.Valid(site) ? registry.TryGet<const BuildingSite>(site) : nullptr;
	return building != nullptr && !building->scaffolds.empty();
}

/// What the rules read of a thing and the creature
route_plan_world::AvoidFacts AvoidFactsOf(entt::entity object, entt::entity creature)
{
	const auto& registry = Entities();
	const bool hasCreature = creature != entt::null && registry.Valid(creature);
	return {
	    .height = object::GetHeight(object),
	    .creatureHeight = hasCreature ? object::GetHeight(creature) : 0.0f,
	    .onFire = fire::IsOnFire(object),
	    .creatureScripted = hasCreature && script_held::IsControlledByScript(creature),
	    .begun = Begun(object),
	};
}

/// a creature's plan has a fire on the thing kept 5.0 further off
float FireExtra(entt::entity object, entt::entity creature)
{
	return Entities().Valid(creature) && fire::Find(object) != nullptr ? k_FireExtra : 0.0f;
}

/// one circle of GetRoutePlanRadius (the creature's, if any) + margin + the fire's extra at the position
void SimpleAddToRoutePlan(entt::entity object, route_planner::ObstacleGrid& holder, int32_t notify, entt::entity creature,
                          route_plan_world::CircleFn callback, void* context)
{
	const float extra = FireExtra(object, creature);
	float r = object::GetRoutePlanRadius(object, creature) + holder.GetMargin();
	r = r + extra;
	// at least 0.05, and 0.05 if it is not a number
	if (!(r >= k_MinRadius))
	{
		r = k_MinRadius;
	}
	// the position in metres (the altitude dropped)
	const auto centre = route_plan_world::ToPoint2D(object::MapCoordsOf(object));
	Emit(object, holder, centre, r, notify, callback, context);
}

/// A creature: one circle of its 2D radius and the plan's margin, made 1.15 times wider, at its body's place (the
/// altitude dropped)
void CreatureAddToRoutePlan(entt::entity creature, route_planner::ObstacleGrid& holder, int32_t notify,
                            route_plan_world::CircleFn callback, void* context)
{
	constexpr float k_CreatureWidening = 1.15f;
	const float r = (object::Get2DRadius(creature) + holder.GetMargin()) * k_CreatureWidening;
	const auto& position = Entities().Get<const Transform>(creature).position;
	Emit(creature, holder, Point2D {position.x, position.z}, r, notify, callback, context);
}

/// the generic case: the mesh box as one circle, or 2..5 along its long side
void ObjectAddToRoutePlan(entt::entity object, route_planner::ObstacleGrid& holder, int32_t notify, entt::entity creature,
                          route_plan_world::CircleFn callback, void* context)
{
	const auto& registry = Entities();
	const float extra = FireExtra(object, creature);
	float margin = holder.GetMargin();
	if (registry.Valid(creature))
	{
		// a creature's plan: the margin less the share of it a creature may come closer to a thing so tall
		margin = margin - creature_cast_moves::RoutePlanKeep(object::GetHeight(object), object::GetHeight(creature)) * margin;
	}
	// no mesh -> nothing
	const auto* mesh = registry.TryGet<const Mesh>(object);
	const auto* transform = registry.TryGet<const Transform>(object);
	if (mesh == nullptr || transform == nullptr || !Locator::resources::has_value() ||
	    !Locator::resources::value().GetMeshes().Contains(mesh->id))
	{
		return;
	}
	const auto box = Locator::resources::value().GetMeshes().Handle(mesh->id)->GetBoundingBox();
	const auto half = object::MeshHalfExtents(mesh->id);
	if (!half.has_value())
	{
		return;
	}
	// the box centre through the world matrix. (approximate) openblack's
	// rotation x scale + position stands for the original's matrix product, in glm's order
	const glm::vec3 boxCentre = (box.minima + box.maxima) * 0.5f;
	const glm::vec3 world = transform->position + transform->rotation * (boxCentre * transform->scale);
	const Point2D centre {world.x, world.z};
	// the half sizes x the scale, + margin + extra
	const float scale = object::GetScale(object);
	const float hx = ((scale * half->x) + margin) + extra;
	const float hz = ((scale * half->z) + margin) + extra;
	int32_t n = 1;
	float shortSide = 0.0f;
	float step = 0.0f;
	bool xLong = false;
	if (hx > hz * k_LongSide)
	{
		// x is the long side
		n = static_cast<int32_t>(hx / hz) + 1;
		float zSide = hz;
		if (n > 5)
		{
			n = 5;
			zSide = hx * k_FifthOfLong;
		}
		shortSide = zSide;
		step = hx / static_cast<float>(n);
		xLong = true;
	}
	else if (hx * k_LongSide < hz)
	{
		// z is the long side
		n = static_cast<int32_t>(hz / hx) + 1;
		shortSide = hx;
		if (n > 5)
		{
			n = 5;
			shortSide = hz * k_FifthOfLong;
		}
		step = hz / static_cast<float>(n);
	}
	if (n == 1)
	{
		// one circle of Get2DRadius + margin + extra
		float r = (object::Get2DRadius(object) + margin) + extra;
		if (r < k_MinRadius)
		{
			r = k_MinRadius;
		}
		Emit(object, holder, centre, r, notify, callback, context);
		return;
	}
	// along the Y angle, + pi / 2 when x is the long side
	const float theta = map_cells::detail::YAngleOf(transform->rotation) + (xLong ? k_QuarterTurn : 0.0f);
	// the angle's sine and cosine kept across the plans (a thing's angle seldom changes)
	const auto side = Locator::routePlanStateSystem::has_value()
	                      ? route_plan_world::SideStep(theta, step, Locator::routePlanStateSystem::value().GetSideStepMemo())
	                      : route_plan_world::SideStep(theta, step);
	const float s = side.x;
	const float c = side.z;
	const float nm1 = static_cast<float>(n - 1);
	Point2D p {centre.x - s * nm1, centre.z - c * nm1};
	const float s2 = s + s;
	const float c2 = c + c;
	// short x 1.15, at least 0.05
	float r = static_cast<float>(static_cast<double>(shortSide) * k_CircleRadiusFactor);
	if (r < k_MinRadius)
	{
		r = k_MinRadius;
	}
	for (int32_t i = 0; i < n; ++i)
	{
		Emit(object, holder, p, r, notify, callback, context);
		p.x = s2 + p.x;
		p.z = p.z + c2;
	}
}
/// an animated static, with or without a creature: the Norse gate's row of circles, in their order, in place of one
/// circle for the whole gate; anything else one circle at its position of seven tenths of its model's half diagonal.
/// Neither takes the holder's margin.
void AnimatedStaticAddToRoutePlan(entt::entity object, route_planner::ObstacleGrid& holder, int32_t notify,
                                  [[maybe_unused]] entt::entity creature, route_plan_world::CircleFn callback, void* context)
{
	const auto& registry = Entities();
	const auto& still = registry.Get<const AnimatedStatic>(object);
	if (still.type == AnimatedStaticInfo::NorseGate)
	{
		// (openblack) tests without the service plan round no gate
		if (!Locator::animatedStaticSystem::has_value())
		{
			return;
		}
		const auto circles = Locator::animatedStaticSystem::value().RouteCircles(object);
		for (const auto& circle : circles.value_or(std::vector<animated_static::RouteCircle> {}))
		{
			Emit(object, holder, Point2D {circle.centre.x, circle.centre.y}, circle.radius, notify, callback, context);
		}
		return;
	}
	const auto* mesh = registry.TryGet<const Mesh>(object);
	if (mesh == nullptr || !Locator::resources::has_value() || !Locator::resources::value().GetMeshes().Contains(mesh->id))
	{
		return;
	}
	// the position in metres (the altitude dropped)
	const auto at = route_plan_world::ToPoint2D(object::MapCoordsOf(object));
	const auto circle = animated_static::ModelRouteCircle(glm::vec2(at.x, at.z), object::MeshHalfDiagonal(mesh->id));
	Emit(object, holder, Point2D {circle.centre.x, circle.centre.y}, circle.radius, notify, callback, context);
}

/// the citadel heart with no creature: the centre circle, then 7 arms from the
/// Y angle + 3.83, 2 pi / 7 apart; arms 0 and 1 six circles each, the others 2, 3 or 4 by the owner's alignment
void CitadelHeartAddToRoutePlan(entt::entity heart, route_planner::ObstacleGrid& holder, int32_t notify,
                                route_plan_world::CircleFn callback, void* context)
{
	constexpr float k_Size = 21.5f;                              ///< the heart's size
	constexpr float k_CentreFactor = 0.64f;                      ///< the centre circle's share of the size
	constexpr float k_CentreExtra = 1.1f;                        ///< added to the centre circle
	constexpr float k_ArmStart = 3.83f;                          ///< the first arm's angle from the heart's heading
	constexpr float k_ArmRadius = 0.11f;                         ///< the arm circles' share of the size
	constexpr float k_ArmStep = 0.8975979f;                      ///< 2 pi / 7, as a float
	constexpr std::array<float, 3> k_Turn {0.06f, 0.16f, 0.27f}; ///< the turns of the last three circles of arms 0 and 1
	const auto& registry = Entities();
	// the position in metres (the altitude dropped)
	const auto at = route_plan_world::ToPoint2D(object::MapCoordsOf(heart));
	const float centreRadius = k_Size * k_CentreFactor;
	Emit(heart, holder, at, centreRadius + k_CentreExtra, notify, callback, context);
	// the owner's alignment: < -0.7 -> 2, < -0.3 -> 3, else 4
	int32_t count = 4;
	if (const auto* temple = registry.TryGet<const Temple>(heart); temple != nullptr)
	{
		// the alignment is kept with the player for the whole game, not on its entity
		const float a = effects::alignment::Get(temple->owner);
		count = a < -0.7f ? 2 : (a < -0.3f ? 3 : 4);
	}
	const auto* transform = registry.TryGet<const Transform>(heart);
	float theta = (transform != nullptr ? map_cells::detail::YAngleOf(transform->rotation) : 0.0f) + k_ArmStart;
	const float armRadius = k_Size * k_ArmRadius;
	for (int32_t arm = 0; arm < 7; ++arm)
	{
		// the arm's own sine and cosine, stored as floats
		const float s = x87::Store(x87::Sin(theta));
		const float c = x87::Store(x87::Cos(theta));
		float dist = k_Size * 0.1f + centreRadius;
		for (int32_t k = 0; k < 6; ++k)
		{
			if (arm >= 2)
			{
				// the first `count` circles along the arm
				if (k >= count)
				{
					continue;
				}
				const Point2D p {dist * c + at.x, dist * s + at.z};
				Emit(heart, holder, p, armRadius, notify, callback, context);
				dist = k_Size * 0.2f + dist;
				continue;
			}
			// arms 0 and 1, three straight, then three turned (+ for arm 0, - for arm 1)
			Point2D p;
			if (k < 3)
			{
				p = {dist * c + at.x, dist * s + at.z};
				Emit(heart, holder, p, armRadius, notify, callback, context);
				dist = k_Size * 0.2f + dist;
				continue;
			}
			const float turn = arm == 0 ? k_Turn.at(static_cast<size_t>(k - 3)) : -k_Turn.at(static_cast<size_t>(k - 3));
			p = route_plan_world::TurnedArmPoint(turn + theta, dist, at);
			Emit(heart, holder, p, armRadius, notify, callback, context);
			if (k == 3)
			{
				dist = k_Size * 0.1f + dist;
			}
			else if (k == 4)
			{
				dist = k_Size * 0.07f + dist;
			}
		}
		// with a creature, the arm's worship site circle. (pending, the creature port)
		theta = theta + k_ArmStep;
	}
}
} // namespace

namespace openblack::ecs::route_plan_world
{
Point2D ToPoint2D(const map_coords::MapCoords& coords)
{
	// each unit times 10 / 65536, rounded once to single precision
	return {map_coords::ToMetres(coords.x), map_coords::ToMetres(coords.z)};
}

map_coords::MapCoords ToMapCoords(const Point2D& point)
{
	return {static_cast<int32_t>(point.x * k_MetresToFixed), static_cast<int32_t>(point.z * k_MetresToFixed), 0.0f};
}

int32_t IdOf(entt::entity object)
{
	return static_cast<int32_t>(entt::to_integral(object));
}

void OnLandLoaded()
{
	// at game creation the system gets the square check and the special objects' adder; the second is the
	// creature's (pending, the creature port). LandAvoid itself is the central land_avoid (Game::LoadLandscape)
	route_planner::ObstacleGrid::InstallCallbacks(&CheckSquareFunction, nullptr,
	                                              static_cast<int32_t>(map_cells::MapSide() / 8));
}

void CheckSquareFunction(int32_t cellX, int32_t cellZ, route_planner::ObstacleGrid& holder)
{
	// the cell on the map (the map's side: the original's 512)
	const auto side = static_cast<int32_t>(map_cells::MapSide());
	if (cellX < 0 || cellX >= side || cellZ < 0 || cellZ >= side)
	{
		return;
	}
	const bool noPlan = holder.GetPlan() == nullptr;
	// x - 1 .. x + 1 outer, z - 1 .. z + 1 inner: 1, or 6 without a plan, -> a 7.1 m circle at the
	// cell's centre
	for (int32_t cx = cellX - 1; cx <= cellX + 1; ++cx)
	{
		if (cx < 0 || cx >= side)
		{
			continue;
		}
		for (int32_t cz = cellZ - 1; cz <= cellZ + 1; ++cz)
		{
			if (cz < 0 || cz >= side)
			{
				continue;
			}
			const auto value = land_avoid::At(cx, cz);
			if (value == 1 || (noPlan && value == 6))
			{
				const Point2D centre {static_cast<float>(cx) * 10.0f + 5.0f, static_cast<float>(cz) * 10.0f + 5.0f};
				holder.AddObject(-1, centre, k_LandAvoidRadius, 0);
			}
		}
	}
	// the cell's fixed list, then its mobile list; the creature is the plan's (none for a footpath's holder)
	const auto creature = noPlan ? entt::entity(entt::null) : entt::entity(holder.GetPlan()->GetContext());
	const glm::ivec2 cell(cellX, cellZ);
	const auto visit = [&](entt::entity object) {
		const bool avoid = creature == entt::null ? CreatureMustAvoid(object) : CreatureMustAvoid(object, creature);
		if (avoid && holder.IsNotInSquare(IdOf(object), cellX, cellZ))
		{
			AddToRoutePlan(object, holder, 0, creature);
		}
	};
	for (auto object = map_cells::FirstFixed(cell); object != entt::null; object = map_cells::GetMapChild(object, cell))
	{
		visit(object);
	}
	for (const auto object : map_cells::MobileInCell(cell))
	{
		visit(object);
	}
}

bool CreatureMustAvoid(entt::entity object)
{
	const auto& registry = Entities();
	if (!registry.Valid(object))
	{
		return false;
	}
	// OPENBLACK_ROUTE_TRACE=1: the first time the creature's route asks of each football pitch, a line says it need not
	// go round it
	static const bool trace = std::getenv("OPENBLACK_ROUTE_TRACE") != nullptr;
	if (trace && registry.AllOf<FootballPitch>(object))
	{
		static std::set<entt::entity> told;
		if (told.insert(object).second)
		{
			SPDLOG_LOGGER_INFO(spdlog::get("game"), "Route trace: the creature need not go round football pitch {}",
			                   static_cast<uint32_t>(object));
		}
	}
	// 0 for the livings (villagers, animals) and the creature (no creature given), fields,
	// fish farms, food piles, map shields, street lanterns, fragments and a football pitch (by its class)
	if (registry.AnyOf<Villager, Animal, Creature, Field, FishFarm, MagicShield, StreetLantern, Fragment, FootballPitch>(
	        object) ||
	    IsPileFood(object))
	{
		return false;
	}
	// a dead tree: 0 without a creature; with one, on fire and not script-controlled (not asked
	// here)
	if (registry.AllOf<DeadTree>(object))
	{
		return false;
	}
	// the football pitch, arena spell icons, prayer sites, town desire flags and field crops
	// also give 0: (pending) openblack tells them apart by type only where it can
	const auto type = map_cells::TypeOf(object);
	if (type == ObjectType::Football || type == ObjectType::ArenaSpellIcon || type == ObjectType::Prayer)
	{
		return false;
	}
	// a big forest: only on fire
	if (type == ObjectType::BigForest)
	{
		return fire::IsOnFire(object);
	}
	// the rest (multi-cell fixed objects, trees, mobile statics, chess pieces, the landscape vortex): 1
	return true;
}

bool CreatureMustAvoid(entt::entity object, entt::entity creature)
{
	const auto& registry = Entities();
	if (!registry.Valid(object))
	{
		return false;
	}
	// a map shield: unless it is the creature's own player's
	if (registry.AllOf<MagicShield>(object))
	{
		const auto* body = registry.Valid(creature) ? registry.TryGet<const Creature>(creature) : nullptr;
		const auto player = body != nullptr && body->owner != PlayerNames::NEUTRAL ? std::optional(body->owner) : std::nullopt;
		return magic::map_shield::CreatureMustAvoid(object, creature, player);
	}
	// another creature: only while its route stands, not yet laid, stopped or being planned (a creature that has never
	// moved has no follower yet, which stands); one walking a route, or planning parts of it again, is not walked round
	if (registry.AllOf<Creature>(object))
	{
		if (object == creature)
		{
			return false;
		}
		using State = route_planner::RouteFollower::State;
		const auto* locomotion = registry.TryGet<const CreatureLocomotion>(object);
		const auto state =
		    locomotion != nullptr && locomotion->follower != nullptr ? locomotion->follower->GetState() : State::None;
		return state == State::None || state == State::Idle || state == State::Planning;
	}
	// a way out of a land: unless the creature may be taken there. The way into a land and the volcano's vortex go by
	// the rule of any other thing below
	if (const auto* vortex = registry.TryGet<const LandscapeVortex>(object);
	    vortex != nullptr && vortex->type == VortexType::In)
	{
		const bool avoid = openblack::ecs::vortex::CreatureMustAvoid(object, creature);
		// OPENBLACK_ROUTE_TRACE=1: each time a creature's route finds a way out of the land kept clear of or let near, a line
		static const bool trace = std::getenv("OPENBLACK_ROUTE_TRACE") != nullptr;
		if (trace)
		{
			static std::map<std::pair<entt::entity, entt::entity>, bool> told;
			const auto [last, isNew] = told.try_emplace({object, creature}, avoid);
			if (isNew || last->second != avoid)
			{
				last->second = avoid;
				SPDLOG_LOGGER_INFO(spdlog::get("game"), "Route trace: creature {} {} the way out of the land {}",
				                   static_cast<uint32_t>(creature), avoid ? "keeps clear of" : "may go near",
				                   static_cast<uint32_t>(object));
			}
		}
		return avoid;
	}
	// the facts (the heights, the fire) are read only for a rule that needs them
	const auto rule = AvoidRuleOf(object);
	if (rule == AvoidRule::Never || rule == AvoidRule::Always)
	{
		return rule == AvoidRule::Always;
	}
	return MustAvoidByRule(rule, AvoidFactsOf(object, creature));
}

bool MustAvoidByRule(AvoidRule rule, const AvoidFacts& facts)
{
	// the height tests: the creature's height times the share, not above the thing's
	const auto tall = [&facts](float share) { return facts.creatureHeight * share <= facts.height; };
	switch (rule)
	{
	case AvoidRule::Never:
		return false;
	case AvoidRule::Always:
		return true;
	case AvoidRule::WhileBurning:
		return facts.onFire;
	case AvoidRule::BurningUnlessScripted:
		return !facts.creatureScripted && facts.onFire;
	case AvoidRule::TallOrBurning:
		return tall(k_LowObjectShare) || facts.onFire;
	case AvoidRule::BuildingTallOrBurning:
		return (facts.begun && tall(k_LowObjectShare)) || facts.onFire;
	case AvoidRule::TreeTallOrBurning:
		return tall(k_TallTreeShare) || facts.onFire;
	}
	return false;
}

void AddToRoutePlan(entt::entity object, route_planner::ObstacleGrid& holder, int32_t notify, entt::entity creature,
                    CircleFn callback, void* context)
{
	const auto& registry = Entities();
	const auto type = map_cells::TypeOf(object);
	// a creature: its own circle
	if (registry.AllOf<Creature, Transform>(object))
	{
		CreatureAddToRoutePlan(object, holder, notify, callback, context);
		return;
	}
	// trees, mobile objects and script highlights: SimpleAddToRoutePlan
	if (registry.AnyOf<Tree, ScriptHighlight>(object) || type == ObjectType::MobileObject)
	{
		SimpleAddToRoutePlan(object, holder, notify, creature, callback, context);
		return;
	}
	// a mobile static: a fence -> ObjectAddToRoutePlan, else Simple
	if (type == ObjectType::MobileStatic)
	{
		if (ecs::physics::from_hand::IsFence(object))
		{
			ObjectAddToRoutePlan(object, holder, notify, creature, callback, context);
		}
		else
		{
			SimpleAddToRoutePlan(object, holder, notify, creature, callback, context);
		}
		return;
	}
	// the citadel heart: its centre circle and seven arms
	if (registry.AllOf<CitadelHeart>(object))
	{
		CitadelHeartAddToRoutePlan(object, holder, notify, callback, context);
		return;
	}
	// an animated static: the Norse gate's row of circles, else one circle of its model
	if (registry.AllOf<AnimatedStatic>(object))
	{
		AnimatedStaticAddToRoutePlan(object, holder, notify, creature, callback, context);
		return;
	}
	ObjectAddToRoutePlan(object, holder, notify, creature, callback, context);
}

bool IsStepEndClear(entt::entity creature, const Point2D& end, float height)
{
	// a plan of the creature's own, fresh: its walks start afresh and the game empties its plan before and after
	auto plan = std::make_unique<route_planner::RouteFollower>();
	plan->Init(static_cast<int32_t>(entt::to_integral(creature)), {}, {}, {}, 1);
	return plan->IsClearInSquare(end, route_planner::ObstacleGrid::SquareIndexOf(end.x),
	                             route_planner::ObstacleGrid::SquareIndexOf(height));
}
} // namespace openblack::ecs::route_plan_world

Point2D route_plan_world::SideStep(float angle, float step)
{
	return {x87::Store(x87::Mul(x87::Sin(angle), step)), -x87::Store(x87::Mul(x87::Cos(angle), step))};
}

Point2D route_plan_world::SideStep(float angle, float step, SideStepMemo& memo)
{
	const auto& sineCosine = memo.Of(angle);
	return {x87::Store(x87::Mul(sineCosine.sin, step)), -x87::Store(x87::Mul(sineCosine.cos, step))};
}

Point2D route_plan_world::TurnedArmPoint(float angle, float distance, const Point2D& centre)
{
	return {x87::Store(x87::Mul(x87::Cos(angle), distance)) + centre.x,
	        x87::Store(x87::Mul(x87::Sin(angle), distance)) + centre.z};
}
