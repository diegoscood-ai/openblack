/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/
// The creature's pictures for its web page: thought of in its turn at the telling moment of its action, asked of the
// renderer, written into the profile's folder once back (docs/wiki/creature/players-creature.md#the-creatures-files)

#define LOCATOR_IMPLEMENTATIONS

#include <cstdint>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "Camera/Camera.h"
#include "Creature/CreatureWebPage.h"
#include "ECS/Components/CreatureBody.h"
#include "ECS/Components/CreatureMind.h"
#include "ECS/Components/CreaturePictures.h"
#include "ECS/Components/Transform.h"
#include "ECS/Registry.h"
#include "ECS/Systems/Implementations/CreatureWebPageSystem.h"
#include "GameClock.h"
#include "Locator.h"
#include "support/FileSystemFakes.h"

using namespace openblack;
using openblack::ecs::systems::CreatureWebPageSystem;

namespace
{

const std::filesystem::path k_Player = std::filesystem::path("Profiles") / "Player";

class CreatureWebPageSystemTest: public ::testing::Test
{
protected:
	void SetUp() override
	{
		game_clock::SetTurn(110);
		auto& registry = Locator::entitiesRegistry::emplace<ecs::Registry>();
		auto& camera = Locator::camera::emplace(glm::vec3(0.0f));
		camera.SetOrigin(glm::vec3(0.0f, 10.0f, 0.0f)).SetFocus(glm::vec3(0.0f, 0.0f, -50.0f));
		_creature = registry.Create();
		registry.Assign<ecs::components::Transform>(_creature, glm::vec3(0.0f, 0.0f, -50.0f), glm::mat3(1.0f), glm::vec3(1.0f));
		registry.Assign<ecs::components::CreatureAnimation>(_creature).actionMoment = true;
		auto& mind = registry.Assign<ecs::components::CreatureMindState>(_creature);
		mind.planner.current = creature_planner::Plan {.action = 7, .priority = 1.0f};
	}

	void TearDown() override
	{
		Locator::camera::reset();
		Locator::entitiesRegistry::reset();
		game_clock::SetTurn(0);
	}

	CreatureWebPageSystem Make(bool profileKept)
	{
		return {&_files,
		        [profileKept]() -> std::optional<std::filesystem::path> {
			        return profileKept ? std::optional(k_Player) : std::nullopt;
		        },
		        [](const graphics::ScreenPicturer& /*picturer*/) -> std::optional<std::string> { return std::nullopt; }};
	}

	test::MemoryFileSystem _files;
	entt::entity _creature {entt::null};
};

} // namespace

TEST_F(CreatureWebPageSystemTest, APictureAskedAtTheMomentIsWrittenIntoTheProfileOnceBack)
{
	auto system = Make(true);
	system.CreatureTurn(_creature);
	auto& registry = Locator::entitiesRegistry::value();
	// The moment is used up, and the picture is kept as the creature's first
	EXPECT_FALSE(registry.Get<ecs::components::CreatureAnimation>(_creature).actionMoment);
	const auto& kept = registry.Get<ecs::components::CreaturePictures>(_creature);
	ASSERT_EQ(kept.pictures.size(), 1U);
	EXPECT_EQ(kept.pictures[0].action, 7U);
	EXPECT_EQ(kept.lastTurn, 110U);
	EXPECT_TRUE(system.GetCaptions()[0].has_value());
	// Of the next frame drawn, as the frame on the screen was not kept
	const auto requests = system.TakeRequests();
	ASSERT_EQ(requests.size(), 1U);
	const std::vector<uint8_t> picture(
	    static_cast<size_t>(creature_web_page::k_PictureWidth) * creature_web_page::k_PictureHeight * 3, 128);
	system.CollectPictures({.take = [&](const std::string& name) -> std::optional<std::vector<uint8_t>> {
		                        return name == requests[0] ? std::optional(picture) : std::nullopt;
	                        },
	                        .failed = [](const std::string& /*name*/) { return false; }});
	const auto file = _files.files.find(k_Player / "creatureshot_0.jpg");
	ASSERT_NE(file, _files.files.end());
	ASSERT_GT(file->second.size(), 2U);
	EXPECT_EQ(file->second[0], 0xFF);
	EXPECT_EQ(file->second[1], 0xD8);
}

TEST_F(CreatureWebPageSystemTest, WithNoProfileThePictureIsChosenButNothingIsAskedOrWritten)
{
	auto system = Make(false);
	system.CreatureTurn(_creature);
	EXPECT_EQ(Locator::entitiesRegistry::value().Get<ecs::components::CreaturePictures>(_creature).pictures.size(), 1U);
	EXPECT_TRUE(system.TakeRequests().empty());
	system.CollectPictures({});
	EXPECT_TRUE(_files.files.empty());
}

TEST_F(CreatureWebPageSystemTest, WithoutTheMomentOrTenWholeSecondsNoPictureComes)
{
	auto system = Make(true);
	auto& registry = Locator::entitiesRegistry::value();
	registry.Get<ecs::components::CreatureAnimation>(_creature).actionMoment = false;
	system.CreatureTurn(_creature);
	EXPECT_TRUE(registry.Get<ecs::components::CreaturePictures>(_creature).pictures.empty());
	// 109 turns are ten whole seconds, not more than ten
	game_clock::SetTurn(109);
	registry.Get<ecs::components::CreatureAnimation>(_creature).actionMoment = true;
	system.CreatureTurn(_creature);
	EXPECT_TRUE(registry.Get<ecs::components::CreaturePictures>(_creature).pictures.empty());
	EXPECT_TRUE(system.TakeRequests().empty());
}
