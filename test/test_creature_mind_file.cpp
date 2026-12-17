/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <tuple>
#include <vector>

#include <MindFile.h>
#include <fmt/format.h>
#include <gtest/gtest.h>

#include "Creature/CreatureMindModel.h"

using namespace openblack;
using namespace openblack::creaturemind;

namespace
{
/// A small mind of the current version, every section filled
MindFileData SampleMind()
{
	MindFileData mind;
	mind.version = k_CurrentVersion;
	mind.speciesRow = 2;
	mind.savedAs = {'t', 'e', 's', 't', 0};
	mind.profile = {'P', 0, 'l', 0, 0, 0};
	mind.name = u"Tester";
	mind.counters = {1, 2, 3, 4, 5, 6, 7};
	for (int d = 0; d < 3; ++d)
	{
		mind.desires.push_back({.activated = d % 2,
		                        .value = 0.1f * static_cast<float>(d),
		                        .max = 1.0f,
		                        .increaseSeconds = 20.0f,
		                        .sources = {{.value = 0.5f, .threshold = 0.4f, .type = static_cast<uint32_t>(d)}}});
	}
	mind.treeDesireCount = 1;
	mind.trees = {
	    {.type = 0,
	     .desire = 0,
	     .desireAgain = 0,
	     .episodes = {{.kind = 0,
	                   .desire = 0,
	                   .action = 0,
	                   .belief = {.type = 6, .x = 100, .z = -200, .attributes = {1, 0, 1, 7, 0, 0, 6, 0, 3, 1, 0}},
	                   .feedback = -0.5f}}},
	    {.type = 1, .desire = 0, .desireAgain = 0},
	};
	mind.opinions = std::vector<float> {0.0f, 0.25f, -1.0f};
	mind.desireMemories = {{.value = 1.0f, .count = 2}, {}, {}};
	mind.actionsSeen = {{.count = 3, .turn = 10}};
	mind.miraclesSeen = {{.count = 1, .turn = 20}, {.count = 0, .turn = 0}};
	mind.turnsLookedAt = 77;
	mind.attitudeToPlayer = 0.3f;
	mind.playerDesires = std::vector<float>(40, 0.5f);
	mind.townDesires = std::vector<float>(17, 0.25f);
	mind.known = {std::vector<MindKnownAction> {{.id = 0}}, std::vector<MindKnownAction> {{.id = 1}}};
	mind.unknown1 = 1;
	mind.alignment = -0.2f;
	mind.developmentTimer = 99;
	mind.developmentPhase = 13;
	mind.physique = {.age = 40,
	                 .strength = 0.6f,
	                 .energy = 0.7f,
	                 .itchiness = 0.1f,
	                 .flags = 3,
	                 .needs = {0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f},
	                 .unknown3 = 4,
	                 .size = 1.5f,
	                 .listA = {1, 2},
	                 .listB = {3}};
	mind.database = std::vector<MindDatabaseEntry> {
	    {.id = 5, .unknown = 6, .size = 3, .pairs = {{.number = 1, .a = 0.5f, .b = 0.25f}, {.number = 3, .a = 1.0f}}}};
	mind.inDevScript = 8;
	mind.leashFlags = std::array<uint32_t, 4> {1, 2, 3, 4};
	mind.tattooSlots = std::array<uint32_t, 8> {};
	mind.tattoo = std::vector<uint8_t> {9, 8, 7};
	mind.learningCounts = std::vector<MindLearningCount>(45, {.a = 1, .b = 2, .c = 3});
	mind.fightHealth = 1.25f;
	mind.unknown4 = 0.5f;
	mind.unknown5 = std::array<int32_t, 2> {7, -7};
	return mind;
}

std::vector<uint8_t> ReadBytes(const std::filesystem::path& path)
{
	std::ifstream file(path, std::ios::binary);
	return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

/// A folder of real creature saves to check against, given by OPENBLACK_CREATURE_SAVES; none by default
std::filesystem::path ReferenceFolder()
{
	const char* folder = std::getenv("OPENBLACK_CREATURE_SAVES");
	return folder != nullptr ? std::filesystem::path(folder) : std::filesystem::path {};
}
} // namespace

TEST(CreatureMindFile, EncryptionRoundTrips)
{
	std::vector<uint8_t> bytes {'H', 'e', 'l', 'l', 'o', 0};
	const auto plain = bytes;
	EncryptBlock(bytes);
	EXPECT_NE(bytes, plain);
	DecryptBlock(bytes);
	EXPECT_EQ(bytes, plain);
}

TEST(CreatureMindFile, CurrentVersionRoundTrips)
{
	const auto mind = SampleMind();
	const auto bytes = Write(mind);
	MindFileData read;
	ASSERT_EQ(Read(bytes, read), MindResult::Success);
	EXPECT_EQ(read.name, u"Tester");
	EXPECT_EQ(read.SavedAsText(), "test");
	EXPECT_EQ(read.ProfileText(), u"Pl");
	ASSERT_EQ(read.desires.size(), 3u);
	EXPECT_FLOAT_EQ(read.desires[2].value, 0.2f);
	ASSERT_EQ(read.trees.size(), 2u);
	ASSERT_EQ(read.trees[0].episodes.size(), 1u);
	EXPECT_EQ(read.trees[0].episodes[0].belief.z, -200);
	EXPECT_EQ(read.trees[0].episodes[0].belief.attributes.size(), 11u);
	ASSERT_TRUE(read.database.has_value());
	ASSERT_EQ(read.database->size(), 1u);
	EXPECT_EQ(read.database->at(0).pairs.size(), 2u);
	EXPECT_EQ(read.physique.size, 1.5f);
	// the turns it was looked at, kept just before what it thinks of its god
	EXPECT_EQ(read.turnsLookedAt, 77u);
	EXPECT_FLOAT_EQ(read.attitudeToPlayer, 0.3f);
	EXPECT_EQ(Write(read), bytes);
}

TEST(CreatureMindFile, OlderVersionsLeaveOutTheirFields)
{
	auto mind = SampleMind();
	mind.version = 12;
	// Version 12 has no seventh counter, no player desires, no tattoo and no body size
	const auto bytes = Write(mind);
	MindFileData read;
	ASSERT_EQ(Read(bytes, read), MindResult::Success);
	EXPECT_EQ(read.counters.size(), 6u);
	EXPECT_FALSE(read.playerDesires.has_value());
	EXPECT_FALSE(read.tattoo.has_value());
	EXPECT_FALSE(read.physique.size.has_value());
	EXPECT_TRUE(read.opinions.has_value());
	EXPECT_TRUE(read.desires[0].before15.has_value());
	EXPECT_EQ(Write(read), bytes);

	mind.version = 8;
	// Version 8 keeps no sources, no opinions, and a number for each desire only versions 6 to 9 have
	const auto older = Write(mind);
	ASSERT_EQ(Read(older, read), MindResult::Success);
	EXPECT_TRUE(read.desires[0].sources.empty());
	EXPECT_TRUE(read.desires[0].from6To9.has_value());
	EXPECT_FALSE(read.opinions.has_value());
	EXPECT_TRUE(read.from6To9.has_value());
	EXPECT_TRUE(read.before11.has_value());
	EXPECT_EQ(Write(read), older);
}

TEST(CreatureMindFile, RejectsWhatIsNotAMind)
{
	MindFileData read;
	EXPECT_EQ(Read(std::vector<uint8_t> {1, 2, 3}, read), MindResult::ErrTruncated);
	auto bytes = Write(SampleMind());
	// A species row past the game's 17, as the version 17 templates have where there is no row
	bytes[4] = 200;
	EXPECT_EQ(Read(bytes, read), MindResult::ErrNotAMindFile);
	bytes = Write(SampleMind());
	bytes[0] = 99;
	EXPECT_EQ(Read(bytes, read), MindResult::ErrUnsupportedVersion);
	bytes = Write(SampleMind());
	bytes.resize(bytes.size() - 5);
	EXPECT_EQ(Read(bytes, read), MindResult::ErrTruncated);
}

TEST(CreatureMindFile, KeepsTrailingBytes)
{
	auto bytes = Write(SampleMind());
	bytes.push_back(0xab);
	MindFileData read;
	ASSERT_EQ(Read(bytes, read), MindResult::Success);
	EXPECT_EQ(read.trailing.size(), 1u);
	EXPECT_EQ(Write(read), bytes);
}

TEST(CreatureMindFile, ModelKeepsAFileItWasLoadedFrom)
{
	// Loaded into a mind and written back without anything learnt since, a file comes out the same
	auto mind = SampleMind();
	mind.desires.resize(40, mind.desires[0]);
	mind.desireMemories.resize(40);
	mind.treeDesireCount = 40;
	mind.trees.clear();
	for (int32_t d = 0; d < 40; ++d)
	{
		mind.trees.push_back({.type = 0, .desire = d, .desireAgain = d});
		mind.trees.push_back({.type = 1, .desire = d, .desireAgain = d});
	}
	mind.trees[2].episodes.push_back({.desire = 1,
	                                  .belief = {.type = 8, .x = 1, .z = 2, .attributes = {1, 0, 1, 0, 0, 12, 8, 2, 3, 23, 29}},
	                                  .feedback = 0.5f});
	mind.trees[3].episodes.push_back(
	    {.kind = 2, .desire = 1, .belief = {.type = 6, .attributes = {1, 0, 0, 0, 0, 0, 6, 0, 0, 1, 1}}, .feedback = -0.25f});
	mind.opinions = std::vector<float>(3, 0.5f);
	creature_desires::Desires fresh;
	for (auto& desire : fresh.desires)
	{
		desire.sources = {{.type = 0}};
	}
	creature_watching::Knowledge knowledge {
	    .skillsSeen = std::vector<creature_watching::Sighting>(1),
	    .miraclesSeen = std::vector<creature_watching::Sighting>(2),
	    .skillsKnown = std::vector<bool>(1, false),
	    .miraclesKnown = std::vector<bool>(2, false),
	};
	const auto freshLearnt = creature_mind_model::Fresh(fresh, 3, knowledge);
	const auto loaded = creature_mind_model::FromFile(mind, fresh, freshLearnt);
	EXPECT_EQ(loaded.learnt.name, u"Tester");
	EXPECT_EQ(loaded.developmentPhase, 13u);
	EXPECT_TRUE(loaded.learnt.knowledge.skillsKnown[0]);
	EXPECT_TRUE(loaded.learnt.knowledge.miraclesKnown[1]);
	// Each desire's first tree is the goal tree, its second the act-on tree
	const auto goal = static_cast<size_t>(creature_mind_model::TreeKind::Goal);
	const auto actOn = static_cast<size_t>(creature_mind_model::TreeKind::ActOn);
	ASSERT_EQ(loaded.learnt.episodes[goal][1].size(), 1u);
	EXPECT_EQ(loaded.learnt.episodes[goal][1][0].belief.type, 8u);
	ASSERT_EQ(loaded.learnt.episodes[actOn][1].size(), 1u);
	EXPECT_EQ(loaded.learnt.episodes[actOn][1][0].belief.type, 6u);
	EXPECT_EQ(loaded.turnsLookedAt, 77u);
	const auto saved = creature_mind_model::ToFile(loaded.desires, loaded.learnt, loaded.developmentPhase,
	                                               loaded.attitudeToPlayer, loaded.speciesRow);
	// but for the kind of lesson of each example, which the game does not keep as it reads an example: it writes 0
	ASSERT_EQ(saved.trees[3].episodes.size(), 1u);
	EXPECT_EQ(saved.trees[3].episodes[0].kind, 0);
	mind.trees[3].episodes[0].kind = 0;
	EXPECT_EQ(Write(saved), Write(mind));
}

TEST(CreatureMindFile, AMindAvoidsItsOwnPlayersThingsWhenAngryAfterEveryLoad)
{
	creature_desires::Desires desires;
	const auto fresh = creature_mind_model::Fresh(desires, 3, {});
	auto file = creature_mind_model::ToFile(desires, fresh, 2, 0.0f, 3);
	// A new mind writes 1
	EXPECT_EQ(file.unknown1, std::optional<uint32_t>(1));
	// A file that says 0 is written back with 1
	file.unknown1 = 0;
	const auto loaded = creature_mind_model::FromFile(file, desires, fresh);
	const auto saved = creature_mind_model::ToFile(loaded.desires, loaded.learnt, loaded.developmentPhase,
	                                               loaded.attitudeToPlayer, loaded.speciesRow);
	EXPECT_EQ(saved.unknown1, std::optional<uint32_t>(1));
}

// An example learnt in play keeps where the thing stood in map coordinates when the belief it was learnt from was last
// brought up to date, as the original's example writes its belief's place; with no place it writes 0 and 0
// (docs/wiki/project/progress/creature/saves_and_files.md)
TEST(CreatureMindFile, AnExampleLearntInPlayKeepsThePlaceOfItsThing)
{
	creature_desires::Desires desires;
	auto learnt = creature_mind_model::Fresh(desires, 3, {});
	EXPECT_EQ(creature_mind_model::SavedPlace(std::nullopt), (std::array<int32_t, 4> {0, 0, 0, 0}));
	creature_mind_model::Learn(learnt, creature_mind_model::TreeKind::ActOn, creature_desires::Desire::Hunger,
	                           {.belief = {}, .feedback = 0.5f, .saved = creature_mind_model::SavedPlace({{123456, -7890}})},
	                           {});
	const auto file = creature_mind_model::ToFile(desires, learnt, 2, 0.0f, 3);
	bool found = false;
	for (const auto& tree : file.trees)
	{
		for (const auto& episode : tree.episodes)
		{
			if (episode.belief.x == 123456 && episode.belief.z == -7890)
			{
				found = true;
				// the act-on tree's kind of lesson, and no action
				EXPECT_EQ(episode.kind, 2);
				EXPECT_EQ(episode.action, 0);
			}
		}
	}
	EXPECT_TRUE(found);
}

TEST(CreatureMindFile, ANewMindEndsUnconfinedAndKeptByNoPlayer)
{
	creature_desires::Desires desires;
	const auto learnt = creature_mind_model::Fresh(desires, 3, {});
	const auto file = creature_mind_model::ToFile(desires, learnt, 2, 0.0f, 3);
	EXPECT_EQ(file.unknown5, (std::optional<std::array<int32_t, 2>>({0, -1})));
}

// A file's examples come after those the fresh mind has, as the starting lesson, and once the tree holds the most it
// keeps the file's remaining examples are left out
TEST(CreatureMindFile, AFilesExamplesComeAfterTheFreshMindsUpToTheMostATreeKeeps)
{
	constexpr int32_t k_Hunger = static_cast<int32_t>(creature_desires::Desire::Hunger);
	const auto actOn = static_cast<size_t>(creature_mind_model::TreeKind::ActOn);
	creature_desires::Desires desires;
	auto fresh = creature_mind_model::Fresh(desires, 3, {});
	fresh.episodes[actOn][k_Hunger].push_back(creature_mind_model::StartingLesson());
	auto file = creature_mind_model::ToFile(desires, creature_mind_model::Fresh(desires, 3, {}), 2, 0.0f, 3);
	auto tree = std::ranges::find_if(file.trees, [](const MindTree& t) { return t.type == 1 && t.desire == k_Hunger; });
	ASSERT_NE(tree, file.trees.end());
	tree->episodes.clear();
	for (size_t i = 0; i < creature_tree::k_MaxEpisodes; ++i)
	{
		tree->episodes.push_back(
		    {.kind = 2, .desire = k_Hunger, .belief = {.type = 8, .x = static_cast<int32_t>(i)}, .feedback = 0.25f});
	}
	const auto loaded = creature_mind_model::FromFile(file, desires, fresh);
	const auto& episodes = loaded.learnt.episodes[actOn][k_Hunger];
	ASSERT_EQ(episodes.size(), creature_tree::k_MaxEpisodes);
	EXPECT_FLOAT_EQ(episodes.front().feedback, creature_mind_model::k_StartingLessonFeedback);
	// where the file's examples were, kept with each: the first fifteen of the sixteen
	EXPECT_EQ(episodes[1].saved.at(2), 0);
	EXPECT_EQ(episodes.back().saved.at(2), static_cast<int32_t>(creature_tree::k_MaxEpisodes) - 2);
}

// The trees go by their place in the file, two to each desire, and keep the kind number and desire the file gives them,
// as each example keeps its own desire; the opinions and the attitude to the player are taken as the file has them
TEST(CreatureMindFile, TreesGoByTheirPlaceAndKeepTheirFilesNumbers)
{
	constexpr int32_t k_Hunger = static_cast<int32_t>(creature_desires::Desire::Hunger);
	const auto goal = static_cast<size_t>(creature_mind_model::TreeKind::Goal);
	const auto actOn = static_cast<size_t>(creature_mind_model::TreeKind::ActOn);
	creature_desires::Desires desires;
	const auto fresh = creature_mind_model::Fresh(desires, 3, {});
	auto file = creature_mind_model::ToFile(desires, fresh, 2, 0.0f, 3);
	// hunger's act-on tree, second of its pair, with numbers of its own and an example of another desire
	auto& tree = file.trees.at(static_cast<size_t>(k_Hunger) * 2 + 1);
	tree.type = 5;
	tree.desire = 3;
	tree.desireAgain = 9;
	tree.episodes = {{.kind = 2, .desire = 11, .belief = {.type = 8, .x = 4}, .feedback = 0.5f}};
	ASSERT_TRUE(file.opinions.has_value());
	ASSERT_FALSE(file.opinions->empty());
	file.opinions->front() = 1.5f;
	file.attitudeToPlayer = -2.0f;

	const auto loaded = creature_mind_model::FromFile(file, desires, fresh);
	ASSERT_EQ(loaded.learnt.episodes[actOn][k_Hunger].size(), 1u);
	EXPECT_TRUE(loaded.learnt.episodes[goal][k_Hunger].empty());
	EXPECT_EQ(loaded.learnt.treeHeaders[actOn][k_Hunger],
	          std::optional(creature_mind_model::TreeHeader {.type = 5, .desire = 9}));
	EXPECT_EQ(loaded.learnt.episodes[actOn][k_Hunger][0].savedDesire, std::optional<int32_t>(11));
	EXPECT_EQ(loaded.learnt.opinions.front(), 1.5f);
	EXPECT_EQ(loaded.attitudeToPlayer, -2.0f);

	const auto saved = creature_mind_model::ToFile(loaded.desires, loaded.learnt, loaded.developmentPhase,
	                                               loaded.attitudeToPlayer, loaded.speciesRow);
	const auto& written = saved.trees.at(static_cast<size_t>(k_Hunger) * 2 + 1);
	EXPECT_EQ(written.type, 5);
	EXPECT_EQ(written.desire, 9);
	EXPECT_EQ(written.desireAgain, 9);
	ASSERT_EQ(written.episodes.size(), 1u);
	EXPECT_EQ(written.episodes[0].desire, 11);
	// a tree no file set is written with its own kind and desire
	const auto& own = saved.trees.at(static_cast<size_t>(k_Hunger) * 2);
	EXPECT_EQ(own.type, static_cast<int32_t>(goal));
	EXPECT_EQ(own.desire, k_Hunger);
}

TEST(CreatureMindFile, WhatItAteAndFoundWasNotFoodIsReadAndWrittenBack)
{
	creature_desires::Desires desires;
	const auto fresh = creature_mind_model::Fresh(desires, 3, {});
	auto file = creature_mind_model::ToFile(desires, fresh, 2, 0.0f, 3);
	ASSERT_TRUE(file.learningCounts.has_value());
	ASSERT_EQ(file.learningCounts->size(), creature_mind_model::k_ObjectTypeCounts);
	// by the object's type: animals eaten 14 times and found not to be food once, pots found not to be food
	(*file.learningCounts)[4] = {.a = 2, .b = 14, .c = 1};
	(*file.learningCounts)[21] = {.a = 0, .b = 27, .c = 1};
	auto loaded = creature_mind_model::FromFile(file, desires, fresh);
	const auto& animals = loaded.learnt.objectTypes[4];
	EXPECT_EQ(animals.heldPlays, 2u);
	EXPECT_EQ(animals.eaten, 14u);
	EXPECT_EQ(animals.notFood, 1u);
	EXPECT_EQ(loaded.learnt.objectTypes[21].notFood, 1u);
	EXPECT_EQ(loaded.learnt.objectTypes[20].notFood, 0u);
	// what it learns is written back, and what it read is kept
	loaded.learnt.objectTypes[20].notFood = 1;
	const auto saved = creature_mind_model::ToFile(loaded.desires, loaded.learnt, 2, 0.0f, 3);
	ASSERT_TRUE(saved.learningCounts.has_value());
	EXPECT_EQ((*saved.learningCounts)[20].c, std::optional<uint32_t>(1));
	EXPECT_EQ((*saved.learningCounts)[4].a, 2u);
	EXPECT_EQ((*saved.learningCounts)[4].b, 14u);
	EXPECT_EQ((*saved.learningCounts)[4].c, std::optional<uint32_t>(1));
}

TEST(CreatureMindFile, WhatItKnowsIsWrittenInTheOrderItWasLearnt)
{
	creature_desires::Desires desires;
	const auto fresh = creature_mind_model::Fresh(desires, 3, {});
	auto file = creature_mind_model::ToFile(desires, fresh, 2, 0.0f, 3);
	// the file knows skill 4, and miracles 10 then 3
	file.known.at(0) = {{.id = 4}};
	file.known.at(1) = {{.id = 10}, {.id = 3}};
	auto loaded = creature_mind_model::FromFile(file, desires, fresh);
	auto& knowledge = loaded.learnt.knowledge;
	constexpr auto k_Skill = static_cast<uint32_t>(CreatureActionLearningType::Normal);
	constexpr auto k_Miracle = static_cast<uint32_t>(CreatureActionLearningType::Magic);
	// taught skill 6 (past the table) then 1, miracles 7 then 2; miracle 10 forgotten and taught again; skill 4 taught
	// again while it knows it
	for (const auto& [kind, action, knows] :
	     {std::tuple {k_Skill, 6u, true}, std::tuple {k_Skill, 1u, true}, std::tuple {k_Miracle, 7u, true},
	      std::tuple {k_Miracle, 2u, true}, std::tuple {k_Miracle, 10u, false}, std::tuple {k_Miracle, 10u, true},
	      std::tuple {k_Skill, 4u, true}})
	{
		EXPECT_TRUE(creature_watching::SetKnows(knowledge, kind, action, knows, {}, 1.0f));
	}
	const auto saved = creature_mind_model::ToFile(loaded.desires, loaded.learnt, 2, 0.0f, 3);
	const auto ids = [](const std::vector<MindKnownAction>& list) {
		std::vector<uint32_t> out;
		std::ranges::transform(list, std::back_inserter(out), &MindKnownAction::id);
		return out;
	};
	// the file's order, then each in the order learnt; one learnt again goes to the end, one known already stays
	EXPECT_EQ(ids(saved.known.at(0)), (std::vector<uint32_t> {4, 6, 1}));
	EXPECT_EQ(ids(saved.known.at(1)), (std::vector<uint32_t> {3, 7, 2, 10}));
}

TEST(CreatureMindFile, TheHeldThingPlaysAreReadAndWrittenBack)
{
	// The first count of each object type is how many times it played with a thing of the type it held up
	creature_desires::Desires desires;
	const auto fresh = creature_mind_model::Fresh(desires, 3, {});
	auto file = creature_mind_model::ToFile(desires, fresh, 2, 0.0f, 3);
	ASSERT_TRUE(file.learningCounts.has_value());
	(*file.learningCounts)[15] = {.a = 2, .b = 0, .c = 0};
	auto loaded = creature_mind_model::FromFile(file, desires, fresh);
	EXPECT_EQ(loaded.learnt.objectTypes[15].heldPlays, 2u);
	EXPECT_EQ(loaded.learnt.objectTypes[14].heldPlays, 0u);
	// a play counted since is written back
	++loaded.learnt.objectTypes[14].heldPlays;
	const auto saved = creature_mind_model::ToFile(loaded.desires, loaded.learnt, 2, 0.0f, 3);
	ASSERT_TRUE(saved.learningCounts.has_value());
	EXPECT_EQ((*saved.learningCounts)[15].a, 2u);
	EXPECT_EQ((*saved.learningCounts)[14].a, 1u);
	// and survives the bytes of the file
	MindFileData reread;
	ASSERT_EQ(Read(Write(saved), reread), MindResult::Success);
	ASSERT_TRUE(reread.learningCounts.has_value());
	EXPECT_EQ((*reread.learningCounts)[14].a, 1u);
	EXPECT_EQ((*reread.learningCounts)[15].a, 2u);
}

TEST(CreatureMindFile, FreshMindWritesACurrentFile)
{
	creature_desires::Desires desires;
	const auto learnt = creature_mind_model::Fresh(desires, 328, {});
	const auto file = creature_mind_model::ToFile(desires, learnt, 2, 0.0f, 3);
	const auto bytes = Write(file);
	MindFileData read;
	ASSERT_EQ(Read(bytes, read), MindResult::Success);
	EXPECT_EQ(read.version, k_CurrentVersion);
	EXPECT_EQ(read.desires.size(), 40u);
	EXPECT_EQ(read.trees.size(), 80u);
	EXPECT_EQ(read.opinions->size(), 328u);
	EXPECT_EQ(read.developmentPhase, 2);
}

/// A profile's mind file written after a tattoo was put on in play, given by OPENBLACK_TATTOOED_MIND_FILE (none by
/// default): it reads back with a tattoo in its slots and its pictures block, and writes back the same
TEST(CreatureMindFile, AProfilesFileWrittenAfterATattooReadsItBack)
{
	const char* path = std::getenv("OPENBLACK_TATTOOED_MIND_FILE");
	if (path == nullptr || !std::filesystem::is_regular_file(path))
	{
		GTEST_SKIP() << "Set OPENBLACK_TATTOOED_MIND_FILE to a mind file written with a tattoo on";
	}
	const auto bytes = ReadBytes(path);
	MindFileData mind;
	ASSERT_EQ(Read(bytes, mind), MindResult::Success);
	ASSERT_TRUE(mind.tattooSlots.has_value());
	std::string slots;
	for (const auto word : *mind.tattooSlots)
	{
		slots += fmt::format("{:#010x} ", word);
	}
	EXPECT_TRUE(std::ranges::any_of(*mind.tattooSlots, [](uint32_t word) { return word != 0; }))
	    << "version " << mind.version << ", slots " << slots << ", pictures "
	    << (mind.tattoo.has_value() ? mind.tattoo->size() : 0) << " bytes";
	EXPECT_EQ(Write(mind), bytes);
}

/// Real creature saves are players' own files, not part of the project: this only runs on a folder of them given by
/// OPENBLACK_CREATURE_SAVES
TEST(CreatureMindFile, ReferenceSavesParseAndRoundTrip)
{
	const auto folder = ReferenceFolder();
	if (folder.empty() || !std::filesystem::is_directory(folder))
	{
		GTEST_SKIP() << "Set OPENBLACK_CREATURE_SAVES to a folder of creature saves to check them";
	}
	size_t files = 0;
	for (const auto& entry : std::filesystem::directory_iterator(folder))
	{
		if (!entry.is_regular_file())
		{
			continue;
		}
		const auto bytes = ReadBytes(entry.path());
		MindFileData mind;
		ASSERT_EQ(Read(bytes, mind), MindResult::Success) << entry.path();
		EXPECT_EQ(mind.version, k_CurrentVersion) << entry.path();
		EXPECT_EQ(mind.desires.size(), 40u);
		EXPECT_EQ(mind.trees.size(), 80u);
		EXPECT_EQ(Write(mind), bytes) << entry.path() << " doesn't write back the same";
		++files;
	}
	EXPECT_GT(files, 0u);
}

TEST(CreatureMindFile, TheRivalGodsFormatHasTheGrowingUpFlagButNoLeashesTattooOrLearningCounts)
{
	auto mind = SampleMind();
	mind.version = 25;
	// Version 25, the rival gods' minds: everything up to the growing-up flag, nothing from the leashes on
	const auto bytes = Write(mind);
	MindFileData read;
	ASSERT_EQ(Read(bytes, read), MindResult::Success);
	EXPECT_EQ(read.version, 25u);
	EXPECT_EQ(read.counters.size(), 7u);
	EXPECT_TRUE(read.opinions.has_value());
	EXPECT_TRUE(read.playerDesires.has_value());
	EXPECT_TRUE(read.townDesires.has_value());
	EXPECT_FALSE(read.known[0][0].before20.has_value());
	EXPECT_TRUE(read.unknown1.has_value());
	EXPECT_TRUE(read.alignment.has_value());
	EXPECT_TRUE(read.physique.size.has_value());
	EXPECT_TRUE(read.database.has_value());
	ASSERT_TRUE(read.inDevScript.has_value());
	EXPECT_EQ(*read.inDevScript, 8u);
	EXPECT_FALSE(read.leashFlags.has_value());
	EXPECT_FALSE(read.tattooSlots.has_value());
	EXPECT_FALSE(read.tattoo.has_value());
	EXPECT_FALSE(read.learningCounts.has_value());
	EXPECT_FALSE(read.fightHealth.has_value());
	EXPECT_FALSE(read.unknown4.has_value());
	EXPECT_FALSE(read.unknown5.has_value());
	EXPECT_TRUE(read.trailing.empty());
	EXPECT_EQ(Write(read), bytes);
}

// Integration test: needs the original game data (OPENBLACK_GAME_PATH); skipped without it. The story's three rival
// gods' minds are one and the same version 25 file
TEST(CreatureMindFile, TheRivalGodsShippedMindsReadAsOneFullyGrownVersion25Mind)
{
	const char* game = std::getenv("OPENBLACK_GAME_PATH");
	if (game == nullptr)
	{
		GTEST_SKIP() << "OPENBLACK_GAME_PATH not set";
	}
	const auto folder = std::filesystem::path(game) / "Scripts" / "CreatureMind";
	const auto khazar = ReadBytes(folder / "KhazarCreature");
	ASSERT_EQ(khazar.size(), 5268u);
	EXPECT_EQ(ReadBytes(folder / "LethysCreature"), khazar);
	EXPECT_EQ(ReadBytes(folder / "NemesisCreature"), khazar);
	MindFileData mind;
	ASSERT_EQ(Read(khazar, mind), MindResult::Success);
	EXPECT_EQ(mind.version, 25u);
	EXPECT_EQ(mind.speciesRow, 0u);
	EXPECT_EQ(mind.name, u"Matey");
	EXPECT_EQ(mind.developmentPhase, 13);
	EXPECT_EQ(mind.desires.size(), 40u);
	EXPECT_EQ(mind.trees.size(), 80u);
	ASSERT_TRUE(mind.opinions.has_value());
	EXPECT_EQ(mind.opinions->size(), 313u);
	EXPECT_EQ(mind.known[0].size(), 6u);
	EXPECT_TRUE(mind.known[1].empty());
	EXPECT_TRUE(mind.inDevScript.has_value());
	EXPECT_FALSE(mind.leashFlags.has_value());
	EXPECT_FALSE(mind.tattoo.has_value());
	EXPECT_FALSE(mind.learningCounts.has_value());
	EXPECT_TRUE(mind.trailing.empty());
	EXPECT_EQ(Write(mind), khazar);
}

TEST(CreatureMindFile, TheBodyKeepsStrengthFatnessAndPreviousFatnessInThatOrder)
{
	auto mind = SampleMind();
	mind.physique.strength = 0.125f;
	mind.physique.fatness = 0.375f;
	mind.physique.previousFatness = 0.625f;
	const auto bytes = Write(mind);
	const std::array<float, 3> values {0.125f, 0.375f, 0.625f};
	std::array<uint8_t, sizeof(values)> expected {};
	std::memcpy(expected.data(), values.data(), sizeof(values));
	EXPECT_NE(std::search(bytes.begin(), bytes.end(), expected.begin(), expected.end()), bytes.end());
	MindFileData read;
	ASSERT_EQ(Read(bytes, read), MindResult::Success);
	EXPECT_EQ(read.physique.fatness, 0.375f);
	EXPECT_EQ(read.physique.previousFatness, 0.625f);
}

// A creature loaded from a mind file takes the seven counts the file keeps, in its order: people, animals and creatures
// killed, battles fought and won, poos and mushrooms; a file of a version before the mushrooms leaves the creature's
// mushrooms as they were. Saved, they are written back in the same order
TEST(CreatureMindFile, TheCountsOfALifeAreTheFilesAndAreWrittenBack)
{
	MindFileData file;
	file.counters = {1, 2, 3, 4, 5, 6, 7};
	const creature_mind_model::Counts before {.mushroomsEaten = 9};
	const auto counts = creature_mind_model::CountsFromFile(file, before);
	EXPECT_EQ(counts, (creature_mind_model::Counts {.peopleKilled = 1,
	                                                .animalsKilled = 2,
	                                                .creaturesKilled = 3,
	                                                .battlesFought = 4,
	                                                .battlesWon = 5,
	                                                .poos = 6,
	                                                .mushroomsEaten = 7}));
	file.counters = {1, 2, 3, 4, 5, 6};
	EXPECT_EQ(creature_mind_model::CountsFromFile(file, before).mushroomsEaten, 9u);
	MindFileData written;
	creature_mind_model::PutCounts(written, counts);
	EXPECT_EQ(written.counters, (std::vector<uint32_t> {1, 2, 3, 4, 5, 6, 7}));
}
