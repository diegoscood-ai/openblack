/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The footpaths round a new obstacle:
// RerouteFootpathsAroundObstacle re-plans an original stretch through the planner and leaves a hidden node at the
// obstacle (bits 8 and 2), or bends a stretch of visible nodes round it in 18-degree steps;
// StopReroutingAroundObstacle takes the hidden obstacle node away again. No world: the planner's holder is empty.
// A rock put on the map cells and taken off them tells the footpaths the same way.

#define LOCATOR_IMPLEMENTATIONS

#include <cmath>
#include <cstdint>

#include <filesystem>
#include <optional>
#include <random>
#include <set>
#include <string_view>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include "3D/AxisAlignedBoundingBox.h"
#include "3D/MapCoords.h"
#include "ECS/Components/Footpath.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/Mobile.h"
#include "ECS/Components/Transform.h"
#include "ECS/Footpaths.h"
#include "ECS/MapCells.h"
#include "ECS/MapCollide.h"
#include "ECS/ObjectCreationIndex.h"
#include "ECS/ObjectMetrics.h"
#include "ECS/Registry.h"
#include "ECS/Systems/Implementations/SaveGameSystem.h"
#include "ECS/Systems/LandSystemInterface.h"
#include "Enums.h"
#include "Locator.h"
#include "RoutePlanner/ObstacleGrid.h"
#include "support/MapFakes.h"
#include "support/RestoreService.h"
#include "support/WorldSystems.h"

using namespace openblack;
using namespace openblack::ecs::components;
namespace footpaths = openblack::ecs::footpaths;
namespace map_coords = openblack::map_coords;

namespace
{
/// A land whose map clear is on or off, and nothing else
class ClearingLand final: public ecs::systems::LandSystemInterface
{
public:
	void SetView(ecs::systems::LandViewInterface* /*view*/) override {}
	void PrepareNewLand(bool /*playgroundStart*/, land_load::Resets /*resets*/) override {}
	void ResetRegistryForNewLand() override {}
	void StartNewLand(std::string_view /*land*/, bool /*startsAfresh*/, bool /*newGame*/) override {}
	[[nodiscard]] bool ClearingMap() const override { return clearing; }

	bool clearing {false};
};

class FootpathObstaclesTest: public ::testing::Test
{
protected:
	void SetUp() override
	{
		Locator::entitiesRegistry::emplace<ecs::Registry>();
		openblack::test::EmplaceWorldSystems();
		route_planner::ObstacleGrid::InstallCallbacks(nullptr, nullptr);
	}
	void TearDown() override
	{
		Locator::entitiesRegistry::reset();
		openblack::test::ResetWorldSystems();
	}
	static ecs::Registry& Reg() { return Locator::entitiesRegistry::value(); }

	/// A footpath along x at z = 100, its nodes at the given x, each with flags `flags` (1: an original AddPos node)
	static entt::entity Make(std::initializer_list<float> xs, uint8_t flags)
	{
		const auto e = footpaths::Create();
		auto& f = Reg().Get<Footpath>(e);
		for (const auto x : xs)
		{
			const auto coords = map_coords::FromMetres(glm::vec2(x, 100.0f));
			f.nodes.push_back({glm::vec3(x, 0.0f, 100.0f), coords, flags, f.nextNodeId++});
		}
		return e;
	}
	static map_coords::MapCoords At(float x, float z) { return map_coords::FromMetres(glm::vec2(x, z)); }
	static float Range(const map_coords::MapCoords& a, const map_coords::MapCoords& b)
	{
		const float dx = map_coords::ToMetres(a.x) - map_coords::ToMetres(b.x);
		const float dz = map_coords::ToMetres(a.z) - map_coords::ToMetres(b.z);
		return std::sqrt(dx * dx + dz * dz);
	}
};

/// Every node of every footpath found by its id as a search from the head finds it, whatever place the last search
/// left; the ids of each footpath all different
void ExpectEveryNodeFoundAsFromTheHead(std::mt19937& random)
{
	auto& registry = Locator::entitiesRegistry::value();
	registry.Each<const Footpath>([&random](entt::entity, const Footpath& f) {
		std::set<int32_t> ids;
		for (const auto& n : f.nodes)
		{
			EXPECT_TRUE(ids.insert(n.id).second) << "node id " << n.id << " twice";
		}
		std::uniform_int_distribution<int32_t> hint(-3, static_cast<int32_t>(f.nodes.size()) + 3);
		for (int32_t id = -2; id < f.nextNodeId + 2; ++id)
		{
			f.lookupHint = hint(random);
			int32_t fromHead = -1;
			for (size_t i = 0; i < f.nodes.size() && id != footpaths::k_NoNode; ++i)
			{
				if (f.nodes[i].id == id)
				{
					fromHead = static_cast<int32_t>(i);
					break;
				}
			}
			ASSERT_EQ(footpaths::IndexOfNode(f, id), fromHead) << "id " << id;
			// and again from where that search left
			ASSERT_EQ(footpaths::IndexOfNode(f, id), fromHead) << "id " << id;
		}
	});
}
} // namespace

TEST_F(FootpathObstaclesTest, AnOriginalStretchIsReplannedWithAHiddenNodeAtTheObstacle)
{
	const auto fp = Make({100.0f, 200.0f}, 1);
	const auto pos = At(150.0f, 102.0f);
	// the pair (100, 200) passes 2 m from the obstacle (r 10): pending (the head has no bit 1) -> AttemptRerender(head,
	// tail, &pos), found on an empty map -> the hidden node c at pos (bits 8 and 2)
	footpaths::RerouteFootpathsAroundObstacle(10.0f, pos);
	const auto& f = Reg().Get<Footpath>(fp);
	int obstacleNodes = 0;
	for (const auto& n : f.nodes)
	{
		if ((n.flags & 8u) != 0)
		{
			++obstacleNodes;
			EXPECT_NE(n.flags & 2u, 0u);
			EXPECT_LT(Range(n.coords, pos), 0.01f);
		}
	}
	EXPECT_EQ(obstacleNodes, 1);
	EXPECT_EQ(f.nodes.front().coords, At(100.0f, 100.0f));
	EXPECT_EQ(f.nodes.back().coords, At(200.0f, 100.0f));
}

TEST_F(FootpathObstaclesTest, TheHiddenObstacleNodeGoesWithTheObstacle)
{
	const auto fp = Make({100.0f, 200.0f}, 1);
	const auto pos = At(150.0f, 102.0f);
	footpaths::RerouteFootpathsAroundObstacle(10.0f, pos);
	// the second pass: the node with bits 8 and 2 near pos deleted, the stretch re-planned without it
	footpaths::StopReroutingAroundObstacle(10.0f, pos);
	for (const auto& n : Reg().Get<Footpath>(fp).nodes)
	{
		EXPECT_EQ(n.flags & 8u, 0u);
	}
}

// While a saved game loads, an obstacle put in the map or taken out of it leaves every footpath as it is, as the game's
// loads leave the loaded footpaths as saved; once the load is over the same obstacle sends them round it
// (docs/wiki/terrain/footpaths.md)
TEST_F(FootpathObstaclesTest, WhileASavedGameLoadsNoObstacleMovesAFootpath)
{
	const openblack::test::RestoreService<Locator::saveGame> restoreSaves;
	auto& saves = Locator::saveGame::emplace<ecs::systems::SaveGameSystem>(
	    nullptr, []() -> std::optional<std::filesystem::path> { return std::nullopt; });
	const auto fp = Make({100.0f, 200.0f}, 1);
	const auto pos = At(150.0f, 102.0f);
	const auto before = Reg().Get<Footpath>(fp).nodes.size();
	saves.SetLoading(true);
	footpaths::RerouteFootpathsAroundObstacle(10.0f, pos);
	EXPECT_EQ(Reg().Get<Footpath>(fp).nodes.size(), before);
	footpaths::StopReroutingAroundObstacle(10.0f, pos);
	EXPECT_EQ(Reg().Get<Footpath>(fp).nodes.size(), before);
	saves.SetLoading(false);
	footpaths::RerouteFootpathsAroundObstacle(10.0f, pos);
	EXPECT_GT(Reg().Get<Footpath>(fp).nodes.size(), before);
}

// While the map is cleared, an obstacle put in the map or taken out of it leaves every footpath as it is, as the
// game's map clear; once it is over the same obstacle sends them round it (docs/wiki/beings/routes.md)
TEST_F(FootpathObstaclesTest, WhileTheMapIsClearedNoObstacleMovesAFootpath)
{
	const openblack::test::RestoreService<Locator::landSystem> restoreLand;
	auto& land = static_cast<ClearingLand&>(Locator::landSystem::emplace<ClearingLand>());
	const auto fp = Make({100.0f, 200.0f}, 1);
	const auto pos = At(150.0f, 102.0f);
	const auto before = Reg().Get<Footpath>(fp).nodes.size();
	land.clearing = true;
	footpaths::RerouteFootpathsAroundObstacle(10.0f, pos);
	EXPECT_EQ(Reg().Get<Footpath>(fp).nodes.size(), before);
	footpaths::StopReroutingAroundObstacle(10.0f, pos);
	EXPECT_EQ(Reg().Get<Footpath>(fp).nodes.size(), before);
	land.clearing = false;
	footpaths::RerouteFootpathsAroundObstacle(10.0f, pos);
	EXPECT_GT(Reg().Get<Footpath>(fp).nodes.size(), before);
}

TEST_F(FootpathObstaclesTest, AStretchOfVisibleNodesIsBentRoundTheObstacle)
{
	// nodes with bit 1 (made by the planner): no pending rerender; both ends outside the circle -> the arc
	const auto fp = Make({100.0f, 200.0f}, 3);
	const auto pos = At(150.0f, 102.0f);
	footpaths::RerouteFootpathsAroundObstacle(10.0f, pos);
	const auto& f = Reg().Get<Footpath>(fp);
	ASSERT_GT(f.nodes.size(), 3u);
	EXPECT_EQ(f.nodes.front().coords, At(100.0f, 100.0f));
	EXPECT_EQ(f.nodes.back().coords, At(200.0f, 100.0f));
	// every new node runs round the obstacle at about r (the entry, the 18-degree steps, the exit)
	for (size_t i = 1; i + 1 < f.nodes.size(); ++i)
	{
		EXPECT_NEAR(Range(f.nodes.at(i).coords, pos), 10.0f, 0.05f);
		EXPECT_EQ(f.nodes.at(i).flags, 3u);
	}
}

TEST_F(FootpathObstaclesTest, AStretchAwayFromTheObstacleIsLeftAlone)
{
	const auto fp = Make({100.0f, 200.0f}, 1);
	footpaths::RerouteFootpathsAroundObstacle(10.0f, At(150.0f, 300.0f));
	EXPECT_EQ(Reg().Get<Footpath>(fp).nodes.size(), 2u);
}

TEST_F(FootpathObstaclesTest, ARockPutOnTheMapBendsTheFootpathRoundIt)
{
	// A rock entering the map cells tells the footpaths, as every fixed thing a creature must avoid does: an original
	// stretch passing it is re-planned with a hidden node at the rock, by the rock's 2D radius (10 m: its mesh box is
	// 20 m across), as when the obstacle is given by hand above. Taken off the map, the hidden node goes with it
	const test::RestoreService<Locator::meshBoxProvider> keepBoxes;
	const test::RestoreService<Locator::mapShapeProvider> keepShapes;
	test::FakeMeshBoxProvider boxes;
	boxes.meshBox = [](entt::id_type) {
		return std::optional(AxisAlignedBoundingBox {{-10.0f, 0.0f, -10.0f}, {10.0f, 2.0f, 10.0f}});
	};
	Locator::meshBoxProvider::emplace<test::FakeMeshBoxProvider>(boxes);
	test::FakeMapShapeProvider shapes;
	shapes.meshShape = [](entt::entity, ecs::map_collide::Shape&, float&) { return false; };
	Locator::mapShapeProvider::emplace<test::FakeMapShapeProvider>(shapes);
	ecs::map_cells::Clear();

	const auto fp = Make({100.0f, 200.0f}, 1);
	const auto pos = At(150.0f, 102.0f);
	const auto rock = Reg().Create();
	ecs::object_index::Assign(rock);
	Reg().Assign<Transform>(rock, glm::vec3(150.0f, 0.0f, 102.0f), glm::mat3(1.0f), glm::vec3(1.0f));
	Reg().Assign<MobileStatic>(rock, MobileStaticInfo::Rock);
	Reg().Assign<Mesh>(rock, entt::id_type {1}, static_cast<int8_t>(0), static_cast<int8_t>(0));
	ASSERT_EQ(ecs::object::Get2DRadius(rock), 10.0f);
	ecs::map_cells::InsertMapObject(rock);
	int obstacleNodes = 0;
	for (const auto& n : Reg().Get<Footpath>(fp).nodes)
	{
		if ((n.flags & 8u) != 0)
		{
			++obstacleNodes;
			EXPECT_NE(n.flags & 2u, 0u);
			EXPECT_LT(Range(n.coords, pos), 0.01f);
		}
	}
	EXPECT_EQ(obstacleNodes, 1);
	EXPECT_EQ(Reg().Get<Footpath>(fp).nodes.front().coords, At(100.0f, 100.0f));
	EXPECT_EQ(Reg().Get<Footpath>(fp).nodes.back().coords, At(200.0f, 100.0f));

	ecs::map_cells::RemoveMapObject(rock);
	for (const auto& n : Reg().Get<Footpath>(fp).nodes)
	{
		EXPECT_EQ(n.flags & 8u, 0u);
	}
	ecs::map_cells::Clear();
}

// Obstacles put down and taken away in a random order on footpaths of every length: the hidden copies, the bent
// stretches and the dropped nodes leave every node found by its id where a search from the head finds it
TEST_F(FootpathObstaclesTest, EveryNodeIsFoundByItsIdAsFromTheHeadAfterObstaclesComeAndGo)
{
	std::mt19937 random(1217);
	std::uniform_real_distribution<float> along(80.0f, 420.0f);
	std::uniform_real_distribution<float> across(-12.0f, 12.0f);
	std::uniform_real_distribution<float> size(1.0f, 14.0f);
	for (int count = 2; count < 12; ++count)
	{
		std::vector<float> xs;
		for (int i = 0; i < count; ++i)
		{
			xs.push_back(100.0f + 300.0f * static_cast<float>(i) / static_cast<float>(count - 1));
		}
		const auto e = footpaths::Create();
		auto& f = Reg().Get<Footpath>(e);
		for (const auto x : xs)
		{
			const auto coords = map_coords::FromMetres(glm::vec2(x, 100.0f));
			f.nodes.push_back(
			    {glm::vec3(x, 0.0f, 100.0f), coords, static_cast<uint8_t>(count % 2 == 0 ? 1 : 0), f.nextNodeId++});
		}
	}
	ExpectEveryNodeFoundAsFromTheHead(random);
	std::vector<std::pair<float, map_coords::MapCoords>> down;
	for (int step = 0; step < 60; ++step)
	{
		if (down.empty() || random() % 3 != 0)
		{
			const auto pos = At(along(random), 100.0f + across(random));
			const float r = size(random);
			footpaths::RerouteFootpathsAroundObstacle(r, pos);
			down.emplace_back(r, pos);
		}
		else
		{
			const auto which = random() % down.size();
			footpaths::StopReroutingAroundObstacle(down[which].first, down[which].second);
			down.erase(down.begin() + static_cast<std::ptrdiff_t>(which));
		}
		ExpectEveryNodeFoundAsFromTheHead(random);
	}
}
