/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The trees' own turn: growth and the forest ids the hand plants into.

#include "Trees.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>

#include <algorithm>
#include <array>
#include <iterator>
#include <map>
#include <optional>
#include <ranges>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <fmt/format.h>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <spdlog/spdlog.h>

#include "3D/DayNightClock.h"
#include "3D/L3DMesh.h"
#include "3D/LandIslandInterface.h"
#include "3D/MapCoords.h"
#include "3D/ObjectMatrix.h"
#include "Audio/Audio.h"
#include "Audio/Services/AnimationSounds.h"
#include "Camera/Camera.h"
#include "Common/GameAngle.h"
#include "Common/GameDistance.h"
#include "Common/GameRandom.h"
#include "Debug/DebugEnv.h"
#include "Debug/TraceLog.h"
#include "ECS/Archetypes/DeadTreeArchetype.h"
#include "ECS/Archetypes/TreeArchetype.h"
#include "ECS/Archetypes/Utils.h"
#include "ECS/Components/CarriedByTornado.h"
#include "ECS/Components/Fixed.h"
#include "ECS/Components/Forest.h"
#include "ECS/Components/ForestMember.h"
#include "ECS/Components/HandDrawPose.h"
#include "ECS/Components/Indestructible.h"
#include "ECS/Components/Life.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/NotDrawn.h"
#include "ECS/Components/Physics.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/Effects/Alignment.h"
#include "ECS/Effects/Reactions.h"
#include "ECS/LandPrintMarks.h"
#include "ECS/MapCells.h"
#include "ECS/MapPlace.h"
#include "ECS/MemberLists.h"
#include "ECS/MobileDrawing.h"
#include "ECS/ObjectFlags.h"
#include "ECS/ObjectMetrics.h"
#include "ECS/ObjectPlacement.h"
#include "ECS/PhysicsGround.h"
#include "ECS/Registry.h"
#include "ECS/SeaCells.h"
#include "ECS/StoreRules.h"
#include "ECS/Systems/DebugHooksInterface.h"
#include "ECS/Systems/DynamicsSystemInterface.h"
#include "ECS/Systems/ForestSystemInterface.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "ECS/Systems/Implementations/HandSystemDetail.h"
#include "ECS/Systems/PlayerSystemInterface.h"
#include "ECS/Systems/TreeRustle.h"
#include "ECS/Systems/TreeSystemInterface.h"
#include "ECS/ToBeDeleted.h"
#include "ECS/Weather/Weather.h"
#include "Game.h"
#include "GameClock.h"
#include "Graphics/ModelLight.h"
#include "Graphics/TreeBrightness.h"
#include "InfoConstants.h"
#include "LandBalance.h"
#include "Locator.h"
#include "Resources/ResourcesInterface.h"

using namespace openblack;
using namespace openblack::ecs::components;

namespace
{
/// The game's forests; stops with a message when there are none (before the game or after it has gone)
openblack::ecs::systems::ForestSystemInterface& ForestList()
{
	if (!Locator::forestSystem::has_value())
	{
		std::fputs("ecs forests: no forests in the locator (Locator::forestSystem)\n", stderr);
		std::abort();
	}
	return Locator::forestSystem::value();
}

/// What the game's trees share (the brightness, the deletion listeners); stops with a message when it is missing
openblack::ecs::systems::TreeSystemInterface& TreeState()
{
	if (!Locator::treeSystem::has_value())
	{
		std::fputs("ecs trees: no tree state in the locator (Locator::treeSystem)\n", stderr);
		std::abort();
	}
	return Locator::treeSystem::value();
}

/// What the tree trace keeps between calls, in the debug hooks' store (Locator::debugHooks)
struct TreesDebugHooksState
{
	float traceSince {0.0f}; // OPENBLACK_TREE_TRACE: seconds since the last brightness line
};

TreesDebugHooksState& TreesDebugHooksData()
{
	if (!Locator::debugHooks::has_value())
	{
		std::fputs("ecs trees: no debug hooks in the locator (Locator::debugHooks)\n", stderr);
		std::abort();
	}
	return Locator::debugHooks::value().Get<TreesDebugHooksState>();
}

/// from + an offset of `metres` along `angle`, added as map coordinates on the (x, z) in metres (each held as map
/// coordinates, as the original holds them)
glm::vec2 PosFromAngle(const glm::vec3& from, float angle, float metres)
{
	namespace map_coords = openblack::map_coords;
	const auto at = map_coords::FromMetres(glm::vec2(from.x, from.z)) + game_math::GetPosFromAngle(angle, metres);
	return map_coords::ToMetres(at);
}

/// Free when a 0.5 m circle at the point touches no collide data of the cell's fixed list, or else when the cell is
/// water. Read literally: a water cell is always free; neither this nor PlantTreeNear tests land before the tree is
/// made. Off the map CollideWithFixed has every bit set and IsWater is true (no cell)
bool IsFreeForTree(const openblack::map_coords::MapCoords& coords)
{
	return openblack::ecs::TreeSpotIsFree(openblack::ecs::map_cells::CollideWithFixed(coords), [&coords] {
		return openblack::ecs::sea_cells::IsWater(Locator::terrainSystem::value(), openblack::map_coords::Cell(coords));
	});
}
} // namespace

uint32_t openblack::ecs::CreateForest(uint32_t id, glm::vec3 centre)
{
	return ForestList().Create(id, centre);
}

void openblack::ecs::SetForestPlayer(uint32_t forestId, PlayerNames player)
{
	const auto& forests = ForestList().All();
	const auto it = forests.find(forestId);
	if (it == forests.end() || !Locator::entitiesRegistry::has_value())
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	if (auto* forest = registry.Valid(it->second.entity) ? registry.TryGet<components::Forest>(it->second.entity) : nullptr)
	{
		forest->player = player;
	}
}

std::vector<uint32_t> openblack::ecs::ForestsNewestFirst()
{
	std::vector<std::pair<uint32_t, uint32_t>> order;
	for (const auto& [id, forest] : ForestList().All())
	{
		order.emplace_back(forest.created, id);
	}
	std::ranges::sort(order, [](const auto& lhs, const auto& rhs) { return lhs.first > rhs.first; });
	std::vector<uint32_t> ids;
	for (const auto& [created, id] : order)
	{
		ids.push_back(id);
	}
	return ids;
}

glm::vec3 openblack::ecs::ForestCentre(uint32_t forestId)
{
	const auto& forests = ForestList().All();
	const auto it = forests.find(forestId);
	return it != forests.end() ? it->second.centre : glm::vec3(0.0f);
}

size_t openblack::ecs::ForestTreeCount(uint32_t forestId)
{
	return forestId != 0 ? forest_census::TreesOf(Locator::entitiesRegistry::value(), forestId).size() : 0;
}

namespace
{
/// Whether a tree joins its forest's growing list: made to grow and still short of its full size
bool JoinsGrowing(const Tree& tree, const Transform& transform)
{
	return tree.growing && transform.scale.x < tree.maxSize;
}

/// Which of its forest's lists a tree is on; a tree that never joined one (made outside the game's makers) counts as
/// joined first, in the list its growth says
openblack::ecs::components::ForestMember MemberOf(const openblack::ecs::Registry& registry, entt::entity entity,
                                                  const Tree& tree, const Transform& transform)
{
	if (const auto* member = registry.TryGet<const openblack::ecs::components::ForestMember>(entity); member != nullptr)
	{
		return *member;
	}
	return {.growing = JoinsGrowing(tree, transform), .listed = 0};
}

/// A tree of a forest's list, with what orders it there
struct ListedTree
{
	float distance;
	uint32_t listed;
	entt::entity entity;
};

/// The trees nearest the centre first and, of those as near, the one listed first
std::vector<entt::entity> InListOrder(std::vector<ListedTree> trees)
{
	std::ranges::sort(trees, [](const ListedTree& lhs, const ListedTree& rhs) {
		return lhs.distance != rhs.distance ? lhs.distance < rhs.distance : lhs.listed < rhs.listed;
	});
	std::vector<entt::entity> sorted;
	sorted.reserve(trees.size());
	std::ranges::transform(trees, std::back_inserter(sorted), &ListedTree::entity);
	return sorted;
}
} // namespace

void openblack::ecs::JoinForestList(entt::entity entity)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto* tree = registry.TryGet<const Tree>(entity);
	const auto* transform = registry.TryGet<const Transform>(entity);
	if (tree != nullptr && transform != nullptr)
	{
		ListInForest(entity, JoinsGrowing(*tree, *transform));
	}
}

void openblack::ecs::ListInForest(entt::entity entity, bool growing)
{
	if (!Locator::forestSystem::has_value())
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	const auto* tree = registry.TryGet<const Tree>(entity);
	auto& forests = ForestList().All();
	const auto forest = tree != nullptr ? forests.find(tree->forestId) : forests.end();
	if (forest == forests.end())
	{
		return;
	}
	registry.AssignOrReplace<components::ForestMember>(
	    entity, components::ForestMember {.growing = growing, .listed = forest->second.treesListed++});
}

std::vector<entt::entity> openblack::ecs::ListedTrees(uint32_t forestId, bool growing)
{
	if (!IsInForest(forestId))
	{
		return {};
	}
	std::vector<ListedTree> found;
	const auto centre = ForestCentre(forestId);
	const auto& registry = Locator::entitiesRegistry::value();
	// the forest's trees with a placement, in the walk's order (the walk over trees and transforms leads with the
	// trees, the smaller set), so the list order's ties keep theirs
	for (const auto entity : forest_census::TreesOf(registry, forestId))
	{
		const auto* transform = registry.TryGet<const Transform>(entity);
		if (transform == nullptr)
		{
			continue;
		}
		const auto& tree = registry.Get<const Tree>(entity);
		if (const auto member = MemberOf(registry, entity, tree, *transform); member.growing == growing)
		{
			// the distance from the tree's map place to the forest's
			found.push_back({.distance = game_math::GetDistanceInMetres(transform->position, centre),
			                 .listed = member.listed,
			                 .entity = entity});
		}
	}
	return InListOrder(std::move(found));
}

std::vector<entt::entity> openblack::ecs::GrownTreesByDistance(uint32_t forestId)
{
	return ListedTrees(forestId, false);
}

std::vector<entt::entity> openblack::ecs::ForestTreesGrowingFirst(uint32_t forestId)
{
	auto trees = ListedTrees(forestId, true);
	const auto grown = ListedTrees(forestId, false);
	trees.insert(trees.end(), grown.begin(), grown.end());
	return trees;
}

bool openblack::ecs::IsInForest(uint32_t forestId)
{
	return forestId != 0 && ForestList().All().contains(forestId);
}

uint32_t openblack::ecs::ResolveForestId(int32_t scriptForestId)
{
	// the forest list is walked from its newest forest, and the first with the id is taken
	const auto id = static_cast<uint32_t>(scriptForestId);
	uint32_t found = 0;
	uint32_t newest = 0;
	for (const auto& [key, forest] : ForestList().All())
	{
		if (forest.id == id && (found == 0 || forest.created > newest))
		{
			found = key;
			newest = forest.created;
		}
	}
	return found;
}

void openblack::ecs::ClearForests()
{
	ForestList().Reset();
}

uint32_t openblack::ecs::TownForestId(uint32_t townId, glm::vec3 /*at*/)
{
	// Over the town's list, every scenic forest becomes the best at distance 0, so the last of them wins; with none the
	// tree stays without a forest
	uint32_t best = 0;
	const auto& lists = ForestList().TownLists();
	if (const auto it = lists.find(townId); it != lists.end())
	{
		for (const auto id : it->second)
		{
			if (IsScenicForest(id))
			{
				best = id;
			}
		}
	}
	return best;
}

void openblack::ecs::SetTreeForest(entt::entity entity, uint32_t forestId)
{
	if (auto* tree = Locator::entitiesRegistry::value().TryGet<Tree>(entity); tree != nullptr)
	{
		const auto forest = IsInForest(forestId) ? forestId : 0u;
		if (tree->forestId != forest)
		{
			tree->forestId = forest;
			Locator::entitiesRegistry::value().MembersChanged(member_lists::List::ForestTrees);
		}
		JoinForestList(entity);
	}
}

entt::entity openblack::ecs::PlantTreeNear(uint32_t forestId, entt::entity parent)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto* parentTree = registry.TryGet<const Tree>(parent);
	const auto* parentTransform = registry.TryGet<const Transform>(parent);
	if (parentTree == nullptr || parentTransform == nullptr || !Locator::terrainSystem::has_value())
	{
		return entt::null;
	}
	const auto type = parentTree->type;
	const auto origin = parentTransform->position;
	// A random angle once; a random whole radius of 5-9 at the start of each ring
	const float angle = game_random::GameFloatRand(glm::two_pi<float>());
	const auto spot = FindTreeSpot(
	    map_coords::FromMetres(glm::vec2(origin.x, origin.z)), angle,
	    [] { return TreeRingRadiusOf([](uint32_t n) { return game_random::GameRand(n); }); },
	    [](const map_coords::MapCoords& coords) { return IsFreeForTree(coords); });
	if (!spot)
	{
		return entt::null;
	}
	const glm::vec2 at = map_coords::ToMetres(*spot);
	const glm::vec3 point(at.x, Locator::terrainSystem::value().GetHeightAt(at), at.y);
	ForestList().SetLastTreeCreatedTurn(game_clock::Turn());
	const auto look = SaplingLookOf([](float range) { return game_random::GameFloatRand(range); });
	const auto tree = archetypes::TreeArchetype::Create(forestId, point, type, true, look.yAngle, look.maxSize, look.size);
	registry.SetDirty();
	static const debug_env::Variable k_TreeTrace("OPENBLACK_TREE_TRACE");
	if (debug_env::TraceLogs(k_TreeTrace.Get() != nullptr, "game"))
	{
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "Tree trace: forest {} planted {} at ({:.1f}, {:.1f})", forestId,
		                   static_cast<uint32_t>(tree), at.x, at.y);
	}
	return tree;
}

bool openblack::ecs::TreeSpotIsFree(uint32_t collideWithFixed, const std::function<bool()>& isWater)
{
	// no fixed object's collide data touches the spot, or else its cell is water (asked only then)
	return (collideWithFixed & sea_cells::k_CollideFixed) == 0 || isWater();
}

uint32_t openblack::ecs::TreeRingRadiusOf(const std::function<uint32_t(uint32_t)>& random)
{
	return random(5) + 5u;
}

openblack::ecs::SaplingLook openblack::ecs::SaplingLookOf(const std::function<float(float)>& random)
{
	// The tree's arguments right to left: size 0.1, then a random yAngle, then maxSize 0.8 + rand(0.4)
	const float yAngle = random(glm::two_pi<float>());
	const float maxSize = random(0.4f) + 0.8f;
	return {.yAngle = yAngle, .maxSize = maxSize, .size = 0.1f};
}

std::optional<map_coords::MapCoords>
openblack::ecs::FindTreeSpot(const map_coords::MapCoords& origin, float angle, const std::function<uint32_t()>& ringRadius,
                             const std::function<bool(const map_coords::MapCoords&)>& isFree)
{
	for (int ring = 0; ring < 32; ++ring)
	{
		auto radius = ringRadius();
		for (int attempt = 0; attempt < 5; ++attempt)
		{
			// origin + an offset along the angle at that radius, as map coordinates; tested for a free spot
			const auto coords = origin + game_math::GetPosFromAngle(angle, static_cast<float>(radius));
			if (isFree(coords))
			{
				return coords;
			}
			radius = (radius + 2) % 10;
		}
		angle += k_TreeRingStep;
	}
	return std::nullopt;
}

bool openblack::ecs::ForestPlantsATree(float attempts, size_t grownTrees, float turnsSinceLastTree, float threshold)
{
	// the turns times a three-hundredth (the float the original multiplies by), times the share, then the attempts
	constexpr float k_ThreeHundredth = 1.0f / 300.0f;
	const float share = std::min(1.0f, 0.05f * static_cast<float>(grownTrees));
	return attempts * (turnsSinceLastTree * k_ThreeHundredth * share) > threshold && grownTrees != 0;
}

namespace
{
/// Plays a sound effect at a position, filled as the water miracle on a tree does: the bank's sample
/// ("<bank>.sad/<n>"), owned by the tree, 3D, track 0, at the tree's point; one of the 16 channels, not started
/// farther from the camera than the sample's max distance.
void PlayAt(const std::string& name, glm::vec3 position, entt::entity tree)
{
	audio::PlayOptions options;
	options.sound = entt::hashed_string(name.c_str()).value();
	options.owner = audio::Owner::Thing(tree);
	options.is3D = true;
	options.track = false;
	options.position = position;
	audio::PlaySoundEffect(options);
}

/// The trees of a forest (both of the original's lists)
std::vector<entt::entity> ForestTrees(uint32_t forestId)
{
	if (forestId == 0)
	{
		return {};
	}
	const auto trees = ecs::forest_census::TreesOf(Locator::entitiesRegistry::value(), forestId);
	return {trees.begin(), trees.end()};
}
} // namespace

float openblack::ecs::GrowAllTrees(uint32_t forestId, float amount)
{
	float total = 0.0f;
	for (const auto tree : ForestTrees(forestId))
	{
		total += std::max(0.0f, GrowTree(tree, amount, false));
	}
	return total;
}

float openblack::ecs::ShrinkAllTrees(uint32_t forestId, float amount)
{
	auto& registry = Locator::entitiesRegistry::value();
	float total = 0.0f;
	for (const auto tree : ForestTrees(forestId))
	{
		auto& transform = registry.Get<Transform>(tree);
		const float size = transform.scale.x - amount;
		if (size <= 0.0f)
		{
			// A tree that would reach 0 is deleted (ToBeDeleted, so it waits on the dead list) and adds nothing
			ToBeDeleted(tree);
			continue;
		}
		transform.scale = registry.Placed(tree, glm::vec3(size));
		if (auto* fixed = registry.TryGet<Fixed>(tree); fixed != nullptr)
		{
			const auto& info =
			    Locator::infoConstants::value().tree.at(static_cast<size_t>(registry.Get<const Tree>(tree).type));
			const auto [point, radius] = archetypes::GetFixedObstacleBoundingCircle(info.normal, transform);
			fixed->boundingCenter = point;
			fixed->boundingRadius = radius;
		}
		total += amount;
	}
	registry.SetDirty();
	return total;
}

float openblack::ecs::TallestTreeHeight(uint32_t forestId)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto& meshes = Locator::resources::value().GetMeshes();
	float tallest = 0.0f;
	for (const auto tree : ForestTrees(forestId))
	{
		const auto* mesh = registry.TryGet<const Mesh>(tree);
		if (mesh == nullptr || !meshes.Contains(mesh->id))
		{
			continue;
		}
		tallest = std::max(tallest, ecs::object::GetHeight(tree));
	}
	return tallest;
}

void openblack::ecs::AddTreeDeletedListener(TreeDeletedListener listener)
{
	TreeState().AddDeletedListener(std::move(listener));
}

void openblack::ecs::NotifyTreeDeleted(entt::entity tree, TreeDeletion how)
{
	for (const auto& listener : TreeState().DeletedListeners())
	{
		listener(tree, how);
	}
}

void openblack::ecs::MarkTreeDeleted(entt::entity tree)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto* component = registry.Valid(tree) ? registry.TryGet<Tree>(tree) : nullptr;
	if (component == nullptr)
	{
		return;
	}
	// its deletion listeners told, then out of its forest: the forest's lists are the trees of its forest
	NotifyTreeDeleted(tree, TreeDeletion::Removed);
	if (component->forestId != 0)
	{
		component->forestId = 0;
		registry.MembersChanged(member_lists::List::ForestTrees);
	}
	registry.SetDirty();
}

void openblack::ecs::DeleteTree(entt::entity tree)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(tree))
	{
		return;
	}
	NotifyTreeDeleted(tree, TreeDeletion::Removed);
	if (Locator::dynamicsSystem::value().Find(tree) != nullptr)
	{
		Locator::dynamicsSystem::value().RemoveObject(tree);
	}
	// Out of its cell's fixed list
	map_cells::RemoveMapObject(tree);
	registry.Destroy(tree);
	registry.SetDirty();
}

void openblack::ecs::DeleteForest(uint32_t forestId)
{
	// each tree deleted as the game deletes a thing (ToBeDeleted: it waits on the dead list)
	for (const auto tree : ForestTrees(forestId))
	{
		ToBeDeleted(tree);
	}
	ForestList().Remove(forestId);
	// Every town drops the forest from its list
	for (auto& [town, list] : ForestList().TownLists())
	{
		std::erase(list, forestId);
	}
}

namespace
{
/// openblack gives trees no Life component yet; without one the life is taken as 1 (inferred: a tree starts at
/// startLife 1 and only fire lowers it)
float TreeLife(entt::entity entity)
{
	const auto* life = Locator::entitiesRegistry::value().TryGet<const Life>(entity);
	return life != nullptr ? life->value : 1.0f;
}
} // namespace

float openblack::ecs::TreeWoodValue(entt::entity entity)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto* transform = registry.TryGet<const Transform>(entity);
	if (transform == nullptr)
	{
		return 0.0f;
	}
	const float lifeValue = TreeLife(entity);
	const float scale = transform->scale.x;
	if (const auto* tree = registry.TryGet<const Tree>(entity); tree != nullptr)
	{
		const auto& info = Locator::infoConstants::value().tree.at(static_cast<size_t>(tree->type));
		return store_rules::TreeWoodValue(lifeValue, tree->woodValueMultiplier, info.woodValue, scale,
		                                  openblack::land_balance::Get(5));
	}
	if (const auto* dead = registry.TryGet<const DeadTree>(entity); dead != nullptr)
	{
		const auto& info = Locator::infoConstants::value().tree.at(static_cast<size_t>(dead->type));
		return lifeValue * static_cast<float>(info.woodValue) * scale * scale * scale;
	}
	return 0.0f;
}

uint32_t openblack::ecs::TreeWood(entt::entity entity)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto* transform = registry.TryGet<const Transform>(entity);
	if (transform == nullptr)
	{
		return 0;
	}
	if (const auto* tree = registry.TryGet<const Tree>(entity); tree != nullptr)
	{
		const auto& info = Locator::infoConstants::value().tree.at(static_cast<size_t>(tree->type));
		return store_rules::TreeWood(TreeLife(entity), tree->woodValueMultiplier, info.woodValue, transform->scale.x,
		                             openblack::land_balance::Get(5));
	}
	const auto* dead = registry.TryGet<const DeadTree>(entity);
	if (dead == nullptr)
	{
		return 0;
	}
	const auto& info = Locator::infoConstants::value().tree.at(static_cast<size_t>(dead->type));
	// The wood value multiplier of the tree it was
	return store_rules::DeadTreeWood(transform->scale.x, info.woodValue, dead->woodValueMultiplier);
}

uint32_t openblack::ecs::RemoveWood(entt::entity entity, uint32_t amount)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto* dead = registry.TryGet<const DeadTree>(entity);
	if (dead == nullptr)
	{
		return 0;
	}
	// The object's resource: its default resource when the type is its resource type (WOOD for a dead tree), 0
	// otherwise
	const uint32_t have = TreeWood(entity);
	if (have <= amount)
	{
		DeleteTree(entity);
		return have;
	}
	const auto& info = Locator::infoConstants::value().tree.at(static_cast<size_t>(dead->type));
	auto& transform = registry.Get<Transform>(registry.Moving(entity));
	transform.scale =
	    glm::vec3(static_cast<float>(have - amount) / (static_cast<float>(info.woodValue) * dead->woodValueMultiplier));
	registry.SetDirty();
	return amount;
}

CarriedTreeType openblack::ecs::TreeCarriedType(entt::entity entity)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (const auto* tree = registry.TryGet<const Tree>(entity); tree != nullptr)
	{
		return Locator::infoConstants::value().tree.at(static_cast<size_t>(tree->type)).carriedType;
	}
	if (const auto* big = registry.TryGet<const BigForest>(entity); big != nullptr)
	{
		// (inferred) BigForestArchetype keeps no info index (BigForest::type stays 0); the four big forest rows of
		// info.dat all have carriedType 3, so the row is exact whatever it is
		const auto& rows = Locator::infoConstants::value().bigForest;
		return rows.at(std::min<size_t>(static_cast<size_t>(std::max(big->type, 0)), rows.size() - 1)).carriedType;
	}
	const auto* dead = registry.TryGet<const DeadTree>(entity);
	if (dead == nullptr)
	{
		return CarriedTreeType::None;
	}
	if (const auto* mesh = registry.TryGet<const Mesh>(entity); mesh != nullptr)
	{
		// The four carried logs, MeshPack 0x196 / 0x15B / 0x15C / 0x15D
		constexpr std::array<uint32_t, 4> k_Logs = {0x196, 0x15B, 0x15C, 0x15D};
		for (size_t i = 0; i < k_Logs.size(); ++i)
		{
			if (mesh->id == resources::HashIdentifier(static_cast<MeshId>(k_Logs[i])))
			{
				return static_cast<CarriedTreeType>(i);
			}
		}
	}
	return Locator::infoConstants::value().tree.at(static_cast<size_t>(dead->type)).carriedType;
}

uint32_t openblack::ecs::CreateDeadTreeReaction(entt::entity deadTree, PlayerNames player)
{
	// Reaction 12 with the dead tree's player
	return ecs::effects::reactions::CreateReaction(deadTree, Reaction::ReactToWood, player, false);
}

void openblack::ecs::TreeBecomesDeadTree(entt::entity tree, PlayerNames player)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto& component = registry.Get<const Tree>(tree);
	const auto type = component.type;
	const float multiplier = component.woodValueMultiplier;
	NotifyTreeDeleted(tree, TreeDeletion::BecameDeadTree);
	// Deleting the tree takes it out of the map
	map_cells::RemoveMapObject(tree);
	registry.Remove<Tree>(tree);
	registry.Assign<DeadTree>(tree, type, multiplier, player);
	// The dead tree's creation ends in reaction 12 with its player: spread at once
	CreateDeadTreeReaction(tree, player);
}

uint32_t openblack::ecs::DeadTreeEndPhysicsReaction(entt::entity deadTree, std::optional<PlayerNames> throwerPlayer)
{
	auto& registry = Locator::entitiesRegistry::value();
	// A felled tree's landing only fixes it in place: no reaction
	if (!registry.Valid(deadTree) || !registry.AllOf<DeadTree>(deadTree) || registry.AllOf<FelledTree>(deadTree))
	{
		return 0;
	}
	// The player is the thrower's, else none
	return ecs::effects::reactions::CreateReaction(deadTree, Reaction::ReactToWood, throwerPlayer, false);
}

entt::entity openblack::ecs::CreateDroppedLog(glm::vec3 position, uint32_t mesh, float woodMultiplier)
{
	// A dead Pine of no player (the neutral player's), life 1.0, tilted pi/2 about x; the angles are
	// DeadTreeArchetype::Create's
	const auto log = archetypes::DeadTreeArchetype::Create(position, TreeInfo::Pine, PlayerNames::NEUTRAL, 1.0f,
	                                                       glm::half_pi<float>(), 0.0f, 0.0f);
	// No reaction here: the dropped log's constructor makes none; the log tells the villagers only when it lands
	// (DeadTreeEndPhysicsReaction)
	auto& registry = Locator::entitiesRegistry::value();
	// The mesh override is used instead of the tree type's mesh while the log is made
	if (mesh != 0)
	{
		registry.Get<Mesh>(log).id = registry.Placed(log, resources::HashIdentifier(static_cast<MeshId>(mesh)));
	}
	// The wood value multiplier
	registry.Get<DeadTree>(log).woodValueMultiplier = woodMultiplier;
	// The original also clears the dead tree's falling-roots flag here, which its creation has already cleared: only a
	// thrown tree that lands sets it, for roots to fall from it. A dropped log makes no roots, and neither does this one
	return log;
}

entt::entity openblack::ecs::FellTree(entt::entity tree, entt::entity chopper)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto* treeComponent = registry.TryGet<const Tree>(tree);
	const auto* mesh = registry.TryGet<const Mesh>(tree);
	auto& meshes = Locator::resources::value().GetMeshes();
	if (treeComponent == nullptr || mesh == nullptr || !meshes.Contains(mesh->id) || !registry.Valid(chopper) ||
	    !registry.AllOf<Transform>(chopper))
	{
		return entt::null;
	}
	const auto& transform = registry.Get<const Transform>(tree);
	const auto from = registry.Get<const Transform>(chopper).position;
	// k = (height x 0.5) x 0.4, each product a float
	const float height = ecs::object::GetHeight(tree);
	const float halfHeight = height * 0.5f;
	const float k = halfHeight * 0.4f;
	// The direction from the forester to the tree (y 0) and its angle a = atan2(x, -z) (0 when shorter than
	// sqrt(0.001)): velocity (sin a, 0, -cos a) k = k along that direction; spin (cos a k, 0, sin a k) / h2 (about 0.4)
	const glm::vec3 d(transform.position.x - from.x, 0.0f, transform.position.z - from.z);
	// |d|^2 <= 0.001 gives a = 0; else the angle is kept as a double for the sin / cos, not rounded to a float
	const double a = glm::dot(d, d) <= 0.001f ? 0.0 : affine::GetYAngle(d);
	const auto cosK = static_cast<float>(std::cos(a) * k); // negated twice in the original: the same float
	const glm::vec3 velocity(static_cast<float>(std::sin(a) * k), 0.0f, -cosK);
	// The spin is a BODY-space angular velocity in the original's sign: the physics builds the angular momentum from it
	// summed over the rows of the new dead tree's matrix (the tree's yaw at scale 1.0, else the identity, below):
	// DynamicsSystem::BodySpin. w = (cos a k, 0, sin a k) x (1 / h2), each product a float (the stored velocity
	// components times the stored 1 / h2; about 0.4 (cos a, 0, sin a))
	const float invHalfHeight = 1.0f / halfHeight;
	const ecs::systems::DynamicsSystemInterface::BodySpin spin {
	    glm::vec3(cosK * invHalfHeight, 0.0f * invHalfHeight, velocity.x * invHalfHeight)};

	// The dead tree takes over the tree's 3D object (mesh, matrix, scale) and info; setting its scale may rebuild the
	// matrix (below). The roots do not break off (only a tree that falls sets that flag)
	const auto type = treeComponent->type;
	// The forester then deletes the tree: it leaves its forest and whoever listens (hand, reactions) lets go of it. Its
	// fire moves to the dead tree: kept here because it is the same entity.
	NotifyTreeDeleted(tree, TreeDeletion::BecameDeadTree);
	const float multiplier = treeComponent->woodValueMultiplier;
	// Deleting the tree takes it out of the map. The dead tree enters the map when the physics puts it to rest
	map_cells::RemoveMapObject(tree);
	registry.Remove<Tree>(tree);
	registry.Assign<DeadTree>(tree, type, multiplier, k_FelledTreePlayer);
	registry.AssignOrReplace<FelledTree>(tree, chopper);
	// The dead tree's creation (its player the neutral one) ends in reaction 12 with that player: spread at once
	CreateDeadTreeReaction(tree, k_FelledTreePlayer);
	// (inferred) the dead tree is a new object in the original, so it does not carry the tree's IMMOVABLE flag
	// (SET_ID_MOVEABLE) that would keep it out of the physics
	ecs::object_flags::SetMoveable(tree, true);
	// Setting the tree's scale: only when it differs from the dead tree's own 1.0 is the matrix rebuilt from the dead
	// tree's angles, all 0: axis-aligned. At scale 1.0 the tree's matrix, with its yaw, stays
	if (auto& transform = registry.Get<Transform>(tree); transform.scale.x != 1.0f)
	{
		transform.rotation = registry.Placed(tree, glm::mat3(1.0f));
	}
	registry.SetDirty();
	auto* po = Locator::dynamicsSystem::value().AddObject(tree, velocity, spin, chopper, false);
	if (po != nullptr)
	{
		// After the physics starts: adjusted to the ground, flag 2 (what a Living sets moving; a villager's body does not
		// hit it), raised until not intersecting and kind 2 (a felled tree, its fall sounds)
		po->body.SettleOnLand(ecs::GameGround(), false, true);
		Locator::dynamicsSystem::value().SyncTurnStart(*po); // SettleOnLand's copy into the turn-start matrix
		po->flags |= ecs::PhysicsEntry::k_PushedByLiving;
		Locator::dynamicsSystem::value().RaiseClearOfWhatIsUnder(*po);
		po->kind = 2;
		// Reaction 12 with the felled tree's (neutral) player, after RaiseClearOfWhatIsUnder
		ecs::effects::reactions::CreateReaction(tree, Reaction::ReactToWood, k_FelledTreePlayer, false);
	}
	return tree;
}

namespace
{
/// map_coords::Spiral with the steps {(1,0), (0,1), (-1,0), (0,-1)}, started with dir 1 and steps 1 (as the villager's
/// tree search and MakeScenicForest use it): each call does `if (--steps == 0) { ++dir; steps = dir / 2; }` and moves
/// by table[dir & 3]. The offsets it visits, the centre first:
/// (0,0) (-1,0) (-1,-1) (0,-1) (1,-1) (1,0) (1,1) (0,1) (-1,1) ...
std::vector<glm::ivec2> SpiralOffsets(size_t count)
{
	std::vector<glm::ivec2> offsets {glm::ivec2(0)};
	glm::ivec2 at(0);
	map_coords::Spiral spiral;
	while (offsets.size() < count)
	{
		const auto& step = spiral.Next();
		at += glm::ivec2(step.x, step.z);
		offsets.push_back(at);
	}
	return offsets;
}

/// The map cell (map_coords::CellOf: x * 6553.6f truncated toward zero, the unsigned high words)
glm::ivec2 CellOf(glm::vec3 position)
{
	return map_coords::CellOf(position);
}
} // namespace

float openblack::ecs::Object2DRadius(entt::entity entity)
{
	return ecs::object::Get2DRadius(entity);
}

glm::vec3 openblack::ecs::TreeWorkingPos(entt::entity tree, entt::entity who)
{
	// The tree + an offset along the angle towards `who`, at who's 2D radius + 0.9, with the tree's altitude; the point is
	// the ground there plus that altitude
	return map_coords::ToWorld(object::TreeGetWorkingPos(tree, who));
}

entt::entity openblack::ecs::FindTreeNearVillager(entt::entity who)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(who) || !registry.AllOf<Transform>(who))
	{
		return entt::null;
	}
	const auto& from = registry.Get<const Transform>(who).position;
	const auto cell = CellOf(from);
	std::vector<glm::ivec2> cells;
	for (const auto& offset : SpiralOffsets(9))
	{
		cells.push_back(cell + offset);
	}
	entt::entity best = entt::null;
	float nearest = 99999.0f;
	const map_cells::ReadBatch batch; // one read filter for the nine cells
	for (const auto& c : cells)
	{
		// Only the first FOREST_TREE of the cell's fixed list; when it is not a Tree, or is marked indestructible, the
		// cell is skipped
		const auto tree = map_cells::FindType(c, ObjectType::ForestTree);
		if (tree == entt::null || !registry.AllOf<Tree>(tree) || registry.AllOf<Indestructible>(tree))
		{
			continue;
		}
		const auto working = TreeWorkingPos(tree, who);
		const float d = glm::distance(glm::vec2(from.x, from.z), glm::vec2(working.x, working.z));
		if (d < nearest)
		{
			nearest = d;
			best = tree;
		}
	}
	return best;
}

entt::entity openblack::ecs::ForestBigForest(uint32_t forestId)
{
	const auto& forests = ForestList().All();
	const auto it = forests.find(forestId);
	return it != forests.end() ? it->second.bigForest : entt::entity {entt::null};
}

void openblack::ecs::SetForestBigForest(uint32_t forestId, entt::entity bigForest)
{
	auto& forests = ForestList().All();
	if (const auto it = forests.find(forestId); it != forests.end())
	{
		it->second.bigForest = bigForest;
	}
}

bool openblack::ecs::IsScenicForest(uint32_t forestId)
{
	const auto& forests = ForestList().All();
	const auto it = forests.find(forestId);
	return it != forests.end() && it->second.scenic;
}

float openblack::ecs::ForestWood(uint32_t forestId)
{
	auto& registry = Locator::entitiesRegistry::value();
	float wood = 0.0f;
	if (const auto bigForest = ForestBigForest(forestId); bigForest != entt::null && registry.Valid(bigForest))
	{
		// Its wood value = life x wood
		if (const auto* forest = registry.TryGet<const BigForest>(bigForest); forest != nullptr)
		{
			const auto* life = registry.TryGet<const Life>(bigForest);
			wood += (life != nullptr ? life->value : 1.0f) * forest->wood;
		}
	}
	for (const auto tree : ForestTrees(forestId))
	{
		wood += TreeWoodValue(tree);
	}
	return wood;
}

entt::entity openblack::ecs::ForestCentreTree(uint32_t forestId)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto centre = ForestCentre(forestId);
	std::optional<std::pair<float, entt::entity>> grown;
	std::optional<std::pair<float, entt::entity>> growing;
	for (const auto tree : ForestTrees(forestId))
	{
		const auto& t = registry.Get<const Tree>(tree);
		const auto& transform = registry.Get<const Transform>(tree);
		// Distance to the forest centre in metres, 2D
		const float d = game_math::GetDistanceInMetres(glm::vec2(transform.position.x, transform.position.z),
		                                               glm::vec2(centre.x, centre.z));
		auto& head = (t.growing && transform.scale.x < t.maxSize) ? growing : grown;
		if (!head || d < head->first)
		{
			head = std::make_pair(d, tree);
		}
	}
	if (grown && (!growing || grown->first <= growing->first))
	{
		return grown->second;
	}
	return growing ? growing->second : entt::entity {entt::null};
}

std::optional<uint32_t> openblack::ecs::FindForest(glm::vec3 at, float max, bool onlyEmpty)
{
	std::optional<uint32_t> best;
	for (const auto id : ForestsNewestFirst())
	{
		const auto& forest = ForestList().All().at(id);
		const float d = glm::distance(glm::vec2(at.x, at.z), glm::vec2(forest.centre.x, forest.centre.z));
		if (d >= max)
		{
			continue;
		}
		const size_t trees = ForestTreeCount(id);
		const bool fits = onlyEmpty ? (trees == 0 && forest.bigForest == entt::null) : trees > 0;
		if (fits)
		{
			max = d;
			best = id;
		}
	}
	return best;
}

namespace
{
/// The forest's point nearest `at`: a BigForest's nearest edge (or `at` itself when inside its 2D radius,
/// FindNearestForestToPos only), else its centre. The nearest edge is pos + an offset along the angle towards `at`, at
/// its 2D radius.
glm::vec2 ForestNearestPoint(uint32_t forestId, glm::vec3 at, bool insideIsZero)
{
	auto& registry = Locator::entitiesRegistry::value();
	const glm::vec2 target(at.x, at.z);
	const auto bigForest = openblack::ecs::ForestBigForest(forestId);
	if (bigForest != entt::null && registry.Valid(bigForest) && registry.AllOf<Transform>(bigForest))
	{
		const auto& p = registry.Get<const Transform>(bigForest).position;
		const glm::vec2 centre(p.x, p.z);
		const float radius = openblack::ecs::Object2DRadius(bigForest);
		const float d = glm::distance(centre, target);
		if (insideIsZero && d <= radius)
		{
			return target;
		}
		// Its nearest edge
		namespace map_coords = openblack::map_coords;
		return map_coords::ToMetres(openblack::ecs::object::GetNearestEdgeToPos(bigForest, map_coords::FromMetres(target)));
	}
	const auto c = openblack::ecs::ForestCentre(forestId);
	return {c.x, c.z};
}
} // namespace

void openblack::ecs::MakeScenicForest(uint32_t townId, glm::vec3 townCentre)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto& list = ForestList().TownLists()[townId];
	std::optional<uint32_t> scenic;
	for (const auto id : list)
	{
		if (IsScenicForest(id))
		{
			scenic = id;
			break;
		}
	}
	// R = the town info's maxDistanceForTownForest (250) + 10. The spiral walks a copy of the town centre's map
	// coordinates, at most 99999 cells, and stops at the first one farther than R from the centre. In each cell the
	// fixed list, then the mobile one, each from its head; only trees. The trees join the scenic forest in that order
	const float radius = Locator::infoConstants::value().town.maxDistanceForTownForest + 10.0f;
	const auto centre = map_coords::FromMetres(glm::vec2(townCentre.x, townCentre.z));
	auto coords = centre;
	map_coords::Spiral spiral;
	const glm::vec2 centre2(townCentre.x, townCentre.z);
	std::vector<entt::entity> taken;
	for (int n = 99999; n != 0; --n)
	{
		if (game_math::GetDistanceInMetres(coords, centre) > radius)
		{
			break;
		}
		const auto cell = map_coords::Cell(coords);
		for (auto entity = map_cells::FindType(cell, ObjectType::Any); entity != entt::null;
		     entity = map_cells::FindType(cell, ObjectType::Any, entity))
		{
			const auto* tree = registry.TryGet<const Tree>(entity);
			if (tree == nullptr)
			{
				continue;
			}
			// Its forest: none, or a scenic one whose centre is farther from the tree than the town centre (then the tree
			// is taken out of it)
			if (!IsInForest(tree->forestId))
			{
				taken.push_back(entity);
				continue;
			}
			if (IsScenicForest(tree->forestId))
			{
				// Distances in metres, 2D
				const auto forestCentre = ForestCentre(tree->forestId);
				const auto& position = registry.Get<const Transform>(entity).position;
				const glm::vec2 at(position.x, position.z);
				if (game_math::GetDistanceInMetres(at, centre2) <
				    game_math::GetDistanceInMetres(at, glm::vec2(forestCentre.x, forestCentre.z)))
				{
					taken.push_back(entity);
				}
			}
		}
		map_coords::AddCells(coords, spiral.Next());
	}
	// The scenic forest is made only before its first tree: no trees, no forest
	if (taken.empty())
	{
		return;
	}
	if (!scenic)
	{
		// made at the town centre's map coordinates, as the game makes a forest at them: it stands at their metres on the
		// land there and keeps them
		scenic = CreateForest(0, map_coords::ToWorld(centre));
		auto& forest = ForestList().All().at(*scenic);
		forest.scenic = true;
		if (forest.entity != entt::null)
		{
			map_place::Keep(registry, forest.entity, centre, false);
		}
	}
	for (const auto tree : taken)
	{
		SetTreeForest(tree, *scenic);
	}
}

void openblack::ecs::AssignForestsToTown(uint32_t townId, glm::vec3 reference)
{
	auto& list = ForestList().TownLists()[townId];
	list.clear();
	const float maxDistance = Locator::infoConstants::value().town.maxDistanceForTownForest;
	// The global list, newest first; each is inserted at the head (no duplicates)
	for (const auto id : ForestsNewestFirst())
	{
		const auto point = ForestNearestPoint(id, reference, false);
		if (glm::distance(point, glm::vec2(reference.x, reference.z)) < maxDistance && ForestWood(id) != 0.0f)
		{
			list.insert(list.begin(), id);
		}
	}
}

std::vector<uint32_t> openblack::ecs::TownForests(uint32_t townId)
{
	const auto& lists = ForestList().TownLists();
	const auto it = lists.find(townId);
	return it != lists.end() ? it->second : std::vector<uint32_t> {};
}

std::optional<uint32_t> openblack::ecs::FindNearestForestToPos(uint32_t townId, glm::vec3 at)
{
	const float maxDistance = Locator::infoConstants::value().town.maxDistanceForTownForest;
	float bestNormal = maxDistance;
	float bestScenic = maxDistance;
	std::optional<uint32_t> normal;
	std::optional<uint32_t> scenic;
	for (const auto id : TownForests(townId))
	{
		const float d = glm::distance(ForestNearestPoint(id, at, true), glm::vec2(at.x, at.z));
		if (IsScenicForest(id))
		{
			if (d < bestScenic)
			{
				bestScenic = d;
				scenic = id;
			}
		}
		else if (d < bestNormal)
		{
			bestNormal = d;
			normal = id;
		}
	}
	return normal ? normal : scenic;
}

glm::vec3 openblack::ecs::BigForestArrivePos(entt::entity bigForest, entt::entity who)
{
	// The forest + an offset along the angle towards `who`, at half its radius, with the forest's altitude; the point is
	// the ground there plus that altitude
	return map_coords::ToWorld(object::BigForestGetArrivePos(bigForest, who));
}

uint32_t openblack::ecs::BigForestRemoveWood(entt::entity bigForest, uint32_t amount)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto* forest = registry.TryGet<BigForest>(bigForest);
	if (forest == nullptr)
	{
		return 0;
	}
	const auto* life = registry.TryGet<const Life>(bigForest);
	const float lifeValue = life != nullptr ? life->value : 1.0f;
	const float wanted = static_cast<float>(amount) / lifeValue;
	const float woodValue = lifeValue * forest->wood;
	if (woodValue <= wanted)
	{
		const auto had = static_cast<uint32_t>(woodValue);
		forest->wood = 0.0f;
		// then it goes as every game thing does (its forest losing it, the forest staying)
		ecs::ToBeDeleted(bigForest);
		return had;
	}
	forest->wood -= wanted;
	auto& transform = registry.Get<Transform>(registry.Moving(bigForest));
	const float drawn = lifeValue * transform.scale.x * forest->woodValue;
	if (std::abs(lifeValue * forest->wood - drawn) > 250.0f)
	{
		transform.scale = glm::vec3(lifeValue * forest->wood / (lifeValue * forest->woodValue));
		// Plant a sapling around it
		const auto position = transform.position;
		const float radius = Object2DRadius(bigForest);
		for (int attempt = 0; attempt < 10 && Locator::terrainSystem::has_value(); ++attempt)
		{
			const float angle = game_random::GameFloatRand(glm::two_pi<float>());
			// position + an offset along a random angle, at its radius
			const glm::vec2 point = PosFromAngle(position, angle, radius);
			const float ground = Locator::terrainSystem::value().GetHeightAt(point);
			// Only on land
			if (!systems::hand_detail::IsLand(glm::vec3(point.x, ground, point.y)))
			{
				continue;
			}
			// Over the point's cell (the fixed list, then the mobile one; the BigForest itself counts too): none whose
			// distance plus its radius (not its 2D radius) is under 4
			const auto pointCell = map_coords::CellOf(glm::vec3(point.x, 0.0f, point.y));
			bool blocked = false;
			for (auto other = map_cells::FindType(pointCell, ObjectType::Any); other != entt::null;
			     other = map_cells::FindType(pointCell, ObjectType::Any, other))
			{
				const auto& at = registry.Get<const Transform>(other).position;
				if (game_math::GetDistanceInMetres(glm::vec2(at.x, at.z), point) + object::GetRadius(other) < 4.0f)
				{
					blocked = true;
					break;
				}
			}
			if (blocked)
			{
				continue;
			}
			// A Pine of the BigForest's forest, maxSize 0.75 + rand(0.5), a random yAngle, size 0.05: maxSize drawn
			// first, then yAngle
			const float maxSize = game_random::GameFloatRand(0.5f) + 0.75f;
			const float yAngle = game_random::GameFloatRand(glm::two_pi<float>());
			archetypes::TreeArchetype::Create(forest->forestId, glm::vec3(point.x, ground, point.y), TreeInfo::Pine, false,
			                                  yAngle, maxSize, 0.05f);
			break;
		}
	}
	registry.SetDirty();
	return amount;
}

entt::entity openblack::ecs::ApplyWaterSpell(entt::entity entity, bool raiseMaximum)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto* tree = registry.TryGet<Tree>(entity);
	const auto* transform = registry.TryGet<const Transform>(entity);
	if (tree == nullptr || transform == nullptr)
	{
		return entt::null;
	}
	const auto& info = Locator::infoConstants::value().tree.at(static_cast<size_t>(tree->type));
	const bool growing = tree->growing && transform->scale.x < tree->maxSize;
	if (growing || raiseMaximum)
	{
		float amount = info.waterSpellAcceleratorMultiplier * info.growthAmount;
		if (!growing)
		{
			// GetDistanceModifier(size, 3) = SigmoidThreshold(0.5, 1 - min(size, 3) / 3)
			amount *= 0.5f * game_math::GetDistanceModifier(transform->scale.x, 3.0f);
		}
		if (GrowTree(entity, amount, raiseMaximum) != 0.0f)
		{
			tree->growing = true;
			// Sample 120 + a tick count % 9 (InGame.sad 120-128, G_TreeGrow) at the tree: the real clock, not the random
			// generator (audio::TickCount)
			PlayAt(fmt::format("InGame.sad/{}", 120 + audio::TickCount() % 9), transform->position, entity);
		}
	}
	// a full grown tree of a forest watered without the raise plants a sapling, when the last was long enough ago
	if (!growing && !raiseMaximum)
	{
		return ForestList().AddTreeNear(entity).value_or(entt::null);
	}
	return entt::null;
}

float openblack::ecs::GrowTree(entt::entity entity, float amount, bool raiseMax)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto* tree = registry.TryGet<Tree>(entity);
	auto* transform = registry.TryGet<Transform>(entity);
	if (tree == nullptr || transform == nullptr)
	{
		return 0.0f;
	}
	const float size = transform->scale.x;
	if (raiseMax)
	{
		tree->maxSize = std::max(tree->maxSize, size + amount);
	}
	if (size >= tree->maxSize)
	{
		return 0.0f;
	}
	const float grown = std::min(size + amount, tree->maxSize);
	transform->scale = glm::vec3(grown);
	// its model is placed again at the new size (ECS/ObjectPlacement.h)
	object_placement::PlaceAgain(registry, entity);
	// SetScale is virtual in the original and rebuilds the collide data: the obstacle circle follows the new size.
	if (auto* fixed = registry.TryGet<Fixed>(entity); fixed != nullptr)
	{
		const auto& info = Locator::infoConstants::value().tree.at(static_cast<size_t>(tree->type));
		const auto [point, radius] = archetypes::GetFixedObstacleBoundingCircle(info.normal, *transform);
		fixed->boundingCenter = point;
		fixed->boundingRadius = radius;
	}
	// and it takes the tree out of the map's cells and puts it back: the land's textures under it are painted again
	if (map_cells::IsObjectInMap(entity))
	{
		land_print_marks::MarkBlocksUnder(entity);
	}
	registry.SetDirty();
	return grown - size;
}

std::optional<size_t> openblack::ecs::MarkingBendSource(entt::entity tree, glm::vec2 treeXZ,
                                                        std::span<const TreeBendSource> sources)
{
	std::optional<size_t> marked;
	const auto cell = glm::floor(treeXZ * 0.1f);
	for (size_t i = 0; i < sources.size(); ++i)
	{
		if (sources[i].entity == tree)
		{
			continue;
		}
		const auto sourceCell = glm::floor(glm::vec2(sources[i].position.x, sources[i].position.z) * 0.1f);
		if (std::abs(cell.x - sourceCell.x) <= 1.0f && std::abs(cell.y - sourceCell.y) <= 1.0f)
		{
			marked = i;
		}
	}
	return marked;
}

namespace
{
/// Half the mesh height on each axis: the length of the half extents, times the scale
float MeshHalfDiagonal(entt::entity entity)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto* mesh = registry.TryGet<const Mesh>(entity);
	const auto* transform = registry.TryGet<const Transform>(entity);
	auto& meshes = Locator::resources::value().GetMeshes();
	if (mesh == nullptr || transform == nullptr || !meshes.Contains(mesh->id))
	{
		return 0.0f;
	}
	return transform->scale.x * glm::length(0.5f * meshes.Handle(mesh->id)->GetBoundingBox().Size());
}
} // namespace

/// The bend table is fed each frame: the object in the hand while the hand is drawn (slot 1, every held object is
/// "drawn in hand"), the physics objects in flight (slots 3-13 in turn) and then the player's creature (slot 2, where its
/// body is drawn, as far as its body reaches across the ground). Each marks the trees of the 3 x 3 map cells (10 x 10)
/// around it, the last one wins (MarkingBendSource). A marked tree is then bent
/// when the crown is not below the source (base y + height >= source y) and the source is closer than its radius r
/// horizontally: by 0.471239 x (1 - ((r - 0.75) d / r + 0.75) / r) rad, d the horizontal distance, about the horizontal
/// axis across the source-to-tree direction, the crown leaning away from the source. The rubbing sound (editor.sad key
/// {c, 0, 0, 10, 75} with c = 3 below 0.3 of the bend, 2 below 0.67, else 1; 3 has no samples) plays when a bend
/// starts.
void openblack::ecs::UpdateTreeBends()
{
	if (!Locator::camera::has_value())
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	std::vector<TreeBendSource> sources;
	if (Locator::handSystem::has_value())
	{
		// The hand put away is not drawn (NotDrawn), and then what it holds bends nothing
		auto& hands = Locator::handSystem::value();
		const auto hand = hands.GetPlayerHands()[static_cast<size_t>(ecs::systems::HandSystemInterface::Side::Left)];
		const bool putAway = registry.Valid(hand) && registry.AllOf<NotDrawn>(hand);
		if (const auto held = ecs::HeldBendSource(hands.GetHeldObject(), putAway);
		    held && registry.Valid(*held) && registry.AllOf<Transform>(*held))
		{
			// Where it is drawn in the hand
			sources.push_back({.entity = *held, .position = DrawnPosition(registry, *held), .radius = MeshHalfDiagonal(*held)});
		}
	}
	Locator::dynamicsSystem::value().ForEachEntry([&](const ecs::PhysicsEntry& po) {
		if (!registry.Valid(po.entity) || !registry.AllOf<Transform>(po.entity) || (po.flags & ecs::PhysicsEntry::k_Awake) == 0)
		{
			return;
		}
		// The interpolated position (PhysicsDrawPose)
		const auto* drawn = registry.TryGet<const PhysicsDrawPose>(po.entity);
		const auto at = drawn != nullptr ? drawn->position : registry.Get<const Transform>(po.entity).position;
		sources.push_back({.entity = po.entity, .position = at, .radius = MeshHalfDiagonal(po.entity)});
	});
	// The player's creature, after the physics objects, so it wins the trees they both mark: where its body is drawn,
	// with its radius on the ground
	if (Locator::playerSystem::has_value())
	{
		auto& players = Locator::playerSystem::value();
		if (const auto creature = players.GetPrimaryCreature(players.GetLocalPlayer());
		    creature && registry.Valid(*creature) && registry.AllOf<Transform>(*creature))
		{
			sources.push_back({.entity = *creature,
			                   .position = DrawnPosition(registry, *creature),
			                   .radius = ecs::object::Get2DRadius(*creature)});
		}
	}

	// No source and nothing left bent: every tree is already straight and unbent, so the pass would change nothing
	auto& state = TreeState();
	if (sources.empty() && !state.AnyBent())
	{
		return;
	}
	bool anyBent = false;
	// the trees whose bend this pass changed: their drawn matrices turn about their bases, so their rows are written again
	std::vector<entt::entity> moved;
	auto& meshes = Locator::resources::value().GetMeshes();
	static const debug_env::Variable k_TreeTrace("OPENBLACK_TREE_TRACE");
	const bool trace = debug_env::TraceLogs(k_TreeTrace.Get() != nullptr, "game");
	// the drawn trees: one waiting on the dead list is out of the map and not drawn
	registry.Each<Tree, const Transform, const Mesh>(
	    [&](entt::entity entity, Tree& tree, const Transform& transform, const Mesh& mesh) {
		    if (registry.AllOf<Unavailable>(entity))
		    {
			    return;
		    }
		    float angle = 0.0f;
		    glm::vec2 bentDirection = tree.bendDirection;
		    const auto marked = sources.empty()
		                            ? std::nullopt
		                            : MarkingBendSource(entity, glm::vec2(transform.position.x, transform.position.z), sources);
		    if (marked && meshes.Contains(mesh.id))
		    {
			    const auto& source = sources[*marked];
			    // The scale x the mesh's half height, doubled, + the object's y
			    const float crown = transform.position.y + ecs::object::MeshHeight(mesh.id, ecs::object::GetScale(entity));
			    const glm::vec2 away(transform.position.x - source.position.x, transform.position.z - source.position.z);
			    const float d = glm::length(away);
			    const float r = source.radius;
			    if (crown >= source.position.y && d < r && r > 0.0f)
			    {
				    const float bend = 1.0f - ((r - 0.75f) * d / r + 0.75f) / r;
				    angle = 0.471239f * bend;
				    bentDirection = d > 1e-4f ? away / d : glm::vec2(0.0f, 1.0f);
				    if (!tree.wasBent)
				    {
					    const auto keys = ecs::systems::TreeRustle::BendKeys(bend);
					    const int strength = static_cast<int>(keys.size);
					    audio::AnimationSounds::PlayFromTable(entity, transform.position, keys.ToArray());
					    if (trace)
					    {
						    SPDLOG_LOGGER_INFO(
						        spdlog::get("game"), "Tree trace: {} bends {:.3f} rad (d {:.2f}, r {:.2f}) from {}, sound {}",
						        static_cast<uint32_t>(entity), angle, d, r, static_cast<uint32_t>(source.entity), strength);
					    }
				    }
			    }
		    }
		    if (tree.bendAngle != angle || (angle != 0.0f && tree.bendDirection != bentDirection))
		    {
			    moved.push_back(entity);
		    }
		    tree.bendAngle = angle;
		    tree.bendDirection = bentDirection;
		    tree.wasBent = angle != 0.0f;
		    anyBent = anyBent || tree.wasBent;
	    });
	state.SetAnyBent(anyBent);
	registry.SetDirty(moved);
}

uint8_t openblack::ecs::TreeBrightness()
{
	return TreeState().Brightness();
}

bool openblack::ecs::TreeDrawnInTheMap(const Registry& registry, entt::entity tree)
{
	return !registry.AnyOf<components::HandDrawPose, components::PhysicsDrawPose, components::CarriedByTornado>(tree);
}

void openblack::ecs::UpdateTrees(float seconds)
{
	if (!Locator::camera::has_value())
	{
		return;
	}
	const auto& camera = Locator::camera::value();
	const auto cameraPosition = camera.GetOrigin();
	// b = 200 + 55 x (horizontal view direction . normalize(camera focus - light position)), floored at 200, and the
	// tree's colour is multiplied by b/256. The light is the one every model is lit with (src/Graphics/ModelLight.h),
	// placed once a frame by the renderer, which runs after this, so the trees use the last frame's as in the original:
	// by day the default sun (-500000, 500000, -500000), and only in full night (sky type > 1.5) 3 units from the
	// player's hand towards the camera.
	const auto light = model_light::Light();
	const auto forward = camera.GetForward();
	const auto brightness = static_cast<uint8_t>(tree_brightness::Factor(camera.GetFocus(), forward, light));
	TreeState().SetBrightness(brightness);
	static const debug_env::Variable k_TreeTrace("OPENBLACK_TREE_TRACE");
	if (k_TreeTrace.Get() != nullptr)
	{
		auto& since = TreesDebugHooksData().traceSince;
		since += seconds;
		if (since > 1.0f)
		{
			since = 0.0f;
			if (auto logger = spdlog::get("game"); logger != nullptr)
			{
				SPDLOG_LOGGER_INFO(logger, "Tree trace: brightness {} ({:.3f}) heading ({:.2f},{:.2f})", brightness,
				                   static_cast<float>(brightness) / 256.0f, forward.x, forward.z);
			}
		}
	}

	// A tree over 10 tall whose position is within 10 of the camera in x and z (and 18 in y) rustles about once a second
	// (LocalRand(1000 / frame ms) == 1, so the chance per frame is the frame's seconds): one of the editor.sad ambient
	// samples of the tree group (G_TreeRustle / G_TreeCreak).
	// The draw comes first, for every tree drawn (before the distance tests): n = 1000 / frame ms truncated toward zero, and
	// with 0 ms (pause) 1000/0 is +inf, which the float to int conversion turns into the integer indefinite 0x80000000, so
	// LocalRand's unsigned division is then by 2^31. (approximate) every tree with a mesh draws, not only those in view.
	if (!Locator::resources::has_value())
	{
		return;
	}
	const auto frameMs = game_clock::FrameGameMs();
	const auto rustleRange =
	    ecs::systems::TreeRustle::IdleChance(std::chrono::duration<float, std::milli>(static_cast<float>(frameMs)));
	auto& registry = Locator::entitiesRegistry::value();
	auto& meshes = Locator::resources::value().GetMeshes();
	// the drawn trees: one waiting on the dead list is out of the map and not drawn, so it draws nothing. (The
	// unavailable ones' storage taken once, and the last mesh's answer kept: the trees share a few meshes)
	const auto* unavailable = std::as_const(registry).StorageIfAny<Unavailable>();
	entt::id_type lastMesh = 0;
	bool lastMeshLoaded = false;
	registry.Each<const Tree, const Transform, const Mesh>(
	    [&](entt::entity entity, const Tree&, const Transform& transform, const Mesh& mesh) {
		    assert((unavailable != nullptr && unavailable->contains(entity)) == registry.AllOf<Unavailable>(entity));
		    if (unavailable != nullptr && unavailable->contains(entity))
		    {
			    return;
		    }
		    if (mesh.id != lastMesh || lastMesh == 0)
		    {
			    lastMesh = mesh.id;
			    lastMeshLoaded = meshes.Contains(mesh.id);
		    }
		    if (!lastMeshLoaded)
		    {
			    return;
		    }
		    if (game_random::LocalRand(rustleRange) != 1)
		    {
			    return;
		    }
		    const auto& at = transform.position;
		    if (!ecs::systems::TreeRustle::IsAmongTree(at, ecs::object::GetHeight(entity), cameraPosition))
		    {
			    return;
		    }
		    // key {voice, 2, group 20 = tree, surface, soundId 70 = ambient}: the row is {*, *, 20, *, 70}
		    audio::AnimationSounds::PlayFromTable(entity, at, ecs::systems::TreeRustle::IdleKeys().ToArray());
	    });
}

namespace
{
/// Every forest's two lists, gathered in one pass over the trees
struct ForestLists
{
	std::vector<ListedTree> growing;
	std::vector<ListedTree> grown;
};

std::unordered_map<uint32_t, ForestLists> GatherForestLists()
{
	std::unordered_map<uint32_t, ForestLists> lists;
	const auto& forests = ForestList().All();
	const auto& registry = Locator::entitiesRegistry::value();
	registry.Each<const Tree, const Transform>([&](entt::entity entity, const Tree& tree, const Transform& transform) {
		const auto forest = forests.find(tree.forestId);
		if (forest == forests.end())
		{
			return;
		}
		const auto member = MemberOf(registry, entity, tree, transform);
		auto& list = member.growing ? lists[tree.forestId].growing : lists[tree.forestId].grown;
		list.push_back({.distance = game_math::GetDistanceInMetres(transform.position, forest->second.centre),
		                .listed = member.listed,
		                .entity = entity});
	});
	return lists;
}

/// A tree of a forest's growing list takes its turn as its forest walks the list: its clock counts down, and when it
/// runs out it is wound back and the tree grows if it was made to grow and is still short of its full size (by its
/// kind's amount, more in the rain and on good land). Whether it stays in the growing list: once its clock runs out with
/// its growth over, it leaves it for the grown list.
bool GrowingTreeTurn(entt::entity entity, bool trace)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto& tree = registry.Get<Tree>(entity);
	const auto& info = Locator::infoConstants::value().tree.at(static_cast<size_t>(tree.type));
	// growTurns = 10 for every type, so once a second
	if (!openblack::ecs::TickGrowCounter(tree.growCounter, static_cast<uint16_t>(info.growsAfterNumGameTurns)))
	{
		return true;
	}
	const auto& transform = registry.Get<const Transform>(entity);
	if (!JoinsGrowing(tree, transform))
	{
		return false;
	}
	// Rain and alignment are both asked at the tree's point, the land altitude plus the map coordinates' own y: that
	// is what Transform::position already holds for a tree (TreeArchetype is created at GetHeightAt)
	const float rain = openblack::weather::GetMaxRainingOrSnowingAt(transform.position);
	const float landAlignment = openblack::ecs::effects::alignment::LandAlignmentAt(transform.position);
	const float amount =
	    openblack::ecs::TreeGrowthAmount(info.growthAmount, info.rainingAcceleratorMultiplier, rain, landAlignment);
	if (trace)
	{
		SPDLOG_LOGGER_INFO(spdlog::get("game"),
		                   "Tree trace: {} forest {} growth {:.4f} = {:.4f} x rain {:.0f} (mult {:.2f}) x alignment {:.3f}",
		                   static_cast<uint32_t>(entity), tree.forestId, amount, info.growthAmount, rain,
		                   info.rainingAcceleratorMultiplier, landAlignment);
	}
	const float grown = openblack::ecs::GrowTree(entity, amount, false);
	auto* after = registry.TryGet<Tree>(entity);
	if (after == nullptr)
	{
		return false;
	}
	const auto& now = registry.Get<const Transform>(entity);
	after->growing = now.scale.x < after->maxSize;
	if (trace)
	{
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "Tree trace: {} forest {} grew {:.4f} to {:.3f} of {:.3f}{}",
		                   static_cast<uint32_t>(entity), after->forestId, grown, now.scale.x, after->maxSize,
		                   after->growing ? "" : " (full grown)");
	}
	return after->growing;
}

/// Once per turn, every forest, the newest first. An empty one (no trees in either list and no big forest) waits 2000
/// turns and is deleted. A town's scenic forest is passed by: its trees do not grow and it plants none. Any other first
/// walks its growing list, the nearest its centre first, each tree taking its turn (GrowingTreeTurn) and those whose
/// growth is over going to its grown list; then it may plant a new tree: with r = 2000 + rand(1000), f = min(1, 0.05 x
/// its grown trees), T = turns since the last tree the forests planted anywhere and c = its attempts so far (+1 each
/// turn), when c f T / 300 > r it plants one, at once, next to one of the rand(n/2 + 1) grown trees nearest its centre,
/// and c goes back to 0.
void ProcessForests(uint32_t turn, bool trace)
{
	auto lists = GatherForestLists();
	std::vector<uint32_t> empty;
	auto& forests = ForestList().All();
	for (const auto id : openblack::ecs::ForestsNewestFirst())
	{
		const auto found = forests.find(id);
		if (found == forests.end())
		{
			continue;
		}
		auto& forest = found->second;
		auto& list = lists[id];
		if (list.growing.empty() && list.grown.empty() && forest.bigForest == entt::null)
		{
			if (forest.emptyTimer == 0)
			{
				forest.emptyTimer = 2000;
			}
			else if (--forest.emptyTimer < 2)
			{
				empty.push_back(id);
			}
			continue;
		}
		if (forest.scenic)
		{
			continue;
		}
		for (const auto tree : InListOrder(list.growing))
		{
			if (!GrowingTreeTurn(tree, trace))
			{
				openblack::ecs::ListInForest(tree, false);
				list.grown.push_back({.distance = 0.0f, .listed = 0, .entity = tree});
			}
		}
		const float r = game_random::GameFloatRand(1000.0f) + 2000.0f;
		const float t = static_cast<float>(turn - ForestList().LastTreeCreatedTurn());
		const float c = static_cast<float>(++forest.attempts);
		if (openblack::ecs::ForestPlantsATree(c, list.grown.size(), t, r))
		{
			forest.attempts = 0;
			const auto grown = openblack::ecs::ListedTrees(id, false);
			// rand(n / 2 + 1), n = the grown list's count, always < n
			const auto pick = game_random::GameRand(openblack::ecs::ParentTreeDraws(grown.size()));
			openblack::ecs::CountTreeGrown(openblack::ecs::PlantTreeNear(id, grown.at(pick)));
		}
	}
	for (const auto id : empty)
	{
		openblack::ecs::DeleteForest(id);
	}
}
} // namespace

float openblack::ecs::TreeGrowthAmount(float growthAmount, float rainMultiplier, float rain, float landAlignment)
{
	// Computed in the original's order: x 0.01, x rainMultiplier, x growthAmount, + growthAmount, then x 0.5, + 1 and x
	// the running value
	return growthAmount * (1.0f + 0.01f * rainMultiplier * rain) * (1.0f + 0.5f * landAlignment);
}

bool openblack::ecs::TickGrowCounter(uint16_t& counter, uint16_t growTurns)
{
	if (--counter != 0)
	{
		return false;
	}
	counter = growTurns;
	return true;
}

void openblack::ecs::ProcessTreesTurn(uint32_t turn)
{
	static const debug_env::Variable k_TreeTrace("OPENBLACK_TREE_TRACE");
	const bool trace = debug_env::TraceLogs(k_TreeTrace.Get() != nullptr, "game");
	ProcessForests(turn, trace);
}
