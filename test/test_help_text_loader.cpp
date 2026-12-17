/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include <cstdint>
#include <cstdlib>
#include <cstring>

#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <regex>
#include <string>
#include <vector>

#include <entt/core/hashed_string.hpp>
#include <gtest/gtest.h>
#include <spdlog/sinks/null_sink.h>
#include <spdlog/spdlog.h>

#include "Common/HelpText.h"
#include "ECS/Systems/HelpTextSystemInterface.h"
#include "ECS/Villager/VillagerStateInfo.h"
#include "FileSystem/FileSystemInterface.h"
#include "Gui/TextDatabase.h"
#include "Help/AdvisorVoices.h"
#include "Help/DialogueText.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "Resources/Resources.h"
#include "Resources/ResourcesInterface.h"
#include "support/RestoreService.h"
#include "support/TestServices.h"

using openblack::helptext::LanguageIndex;
using openblack::resources::HelpTextLoader;

namespace
{
/// A fake script in UTF-16 little endian with its byte order mark
std::vector<uint8_t> Utf16(const std::u16string& text)
{
	std::vector<uint8_t> bytes = {0xFF, 0xFE};
	for (const char16_t c : text)
	{
		bytes.push_back(static_cast<uint8_t>(c & 0xFF));
		bytes.push_back(static_cast<uint8_t>(c >> 8));
	}
	return bytes;
}

/// A help texts' slot that only holds the text database
class FakeHelpTexts final: public openblack::ecs::systems::HelpTextSystemInterface
{
public:
	[[nodiscard]] bool IsStarted() const final { return false; }
	void SetTexts(const openblack::gui::TextDatabase* texts) final { _texts = texts; }
	[[nodiscard]] const openblack::gui::TextDatabase* GetTexts() const final { return _texts; }
	void Start(std::unique_ptr<openblack::help::DialogueText> /*dialogue*/) final {}
	void Shutdown() final {}
	[[nodiscard]] openblack::help::DialogueText* GetDialogue() final { return nullptr; }
	[[nodiscard]] const openblack::help::DialogueText* GetDialogue() const final { return nullptr; }
	[[nodiscard]] openblack::help::AdvisorVoices& GetVoices() final { return _voices; }
	[[nodiscard]] const openblack::help::AdvisorVoices& GetVoices() const final { return _voices; }
	void InitVoices(uint16_t /*bank*/) final {}
	bool RunText(bool /*singleLine*/, uint32_t /*text*/, int32_t /*withInteraction*/) final { return false; }
	[[nodiscard]] bool IsTextRead() const final { return false; }
	void ClearAllText() final {}
	void CloseDialogue() final {}
	void InterruptAdvisors() final {}
	void InterruptAdvisorsByEscape() final {}
	[[nodiscard]] int32_t GetNarrator(uint32_t /*text*/) const final { return 0; }
	[[nodiscard]] const openblack::help::TextFrame* Layout(glm::ivec2 /*screen*/, int /*barPixels*/,
	                                                       const openblack::help::WidthFn& /*widthFn*/) const final
	{
		return nullptr;
	}

private:
	const openblack::gui::TextDatabase* _texts {nullptr};
	/// No sound, no clock
	openblack::help::AdvisorVoices _voices {openblack::help::AdvisorVoices::Audio {}};
};
} // namespace

TEST(HelpTextLoader, ParsesTheTextsOfAScript)
{
	const auto bytes = Utf16(u"HELP_TEXT_NARRATOR_GOOD_SPIRIT = 2\n"
	                         u"ADD_TEXT(0, HELP_TEXT_NARRATOR_GOOD_SPIRIT, \"HELP_TEXT_ONE\", \"Hello\")\n"
	                         u"ADD_TEXT(1, HELP_TEXT_NARRATOR_GOOD_SPIRIT, \"HELP_TEXT_TWO\", \"World\")\n");
	const auto texts = HelpTextLoader {}(HelpTextLoader::FromBufferTag {}, bytes);
	ASSERT_NE(texts, nullptr);
	ASSERT_EQ(texts->size(), 2u);
	EXPECT_EQ((*texts)[1].name, "HELP_TEXT_TWO");
	EXPECT_EQ((*texts)[1].text, u"World");
	EXPECT_EQ((*texts)[1].narrator, openblack::helptext::k_NarratorGoodSpirit);
}

TEST(HelpTextLoader, NoBytesIsAnEmptyDatabase)
{
	const auto texts = HelpTextLoader {}(HelpTextLoader::FromBufferTag {}, {});
	ASSERT_NE(texts, nullptr);
	EXPECT_TRUE(texts->empty());
}

TEST(HelpText, ReadsTheInterfacesTextDatabase)
{
	using openblack::Locator;
	if (Locator::helpTextSystem::has_value())
	{
		GTEST_SKIP() << "the help texts' slot is already taken";
	}
	openblack::gui::TextDatabase database;
	database.AddHelpScript(Utf16(u"HELP_TEXT_NARRATOR_GOOD_SPIRIT = 2\n"
	                             u"ADD_TEXT(0, HELP_TEXT_NARRATOR_NONE, \"HELP_TEXT_NONE\", \"Nothing\")\n"
	                             u"ADD_TEXT(1, HELP_TEXT_NARRATOR_GOOD_SPIRIT, \"HELP_TEXT_ONE\", \"Hello~there\\n\")\n"));
	Locator::helpTextSystem::emplace<FakeHelpTexts>().SetTexts(&database);

	EXPECT_EQ(openblack::helptext::Count(), 2u);
	EXPECT_EQ(openblack::helptext::Get(1), u"Hello\xF8FE"
	                                       u"there\n");
	const auto entry = openblack::helptext::GetEntry(1);
	EXPECT_EQ(entry.arg0, 1);
	EXPECT_EQ(entry.narrator, openblack::helptext::k_NarratorGoodSpirit);
	EXPECT_EQ(entry.name, "HELP_TEXT_ONE");
	// out of range, the first; an undeclared narrator as the help text cache gives it
	EXPECT_EQ(openblack::helptext::Get(2), u"Nothing");
	EXPECT_EQ(openblack::helptext::GetEntry(0).narrator, openblack::helptext::k_NarratorUndeclared);
	EXPECT_EQ(openblack::helptext::GetEntry(0).arg0, 0);

	Locator::helpTextSystem::reset();
}

TEST(HelpTextLanguage, TheFirstTwoCharactersInTheTable)
{
	const auto index = [](const std::string& text) { return LanguageIndex(std::vector<uint8_t>(text.begin(), text.end())); };
	EXPECT_EQ(index("uk"), 0u);
	EXPECT_EQ(index("es"), 5u);
	EXPECT_EQ(index("jp"), 6u);
	EXPECT_EQ(index("th"), 14u);
	EXPECT_EQ(index("FR\r\n"), 2u); // case insensitive, the rest ignored
	EXPECT_EQ(index("dex"), 3u);
}

TEST(HelpTextLanguage, NoMatchIsZero)
{
	const auto index = [](const std::vector<uint8_t>& bytes) { return LanguageIndex(bytes); };
	EXPECT_EQ(index({}), 0u);
	EXPECT_EQ(index({'z', 'z'}), 0u);
	EXPECT_EQ(index({'u'}), 0u);
	EXPECT_EQ(index({'u', 0, 's'}), 0u); // stops at a zero
}

// the code the mods' text files are named by (text/<code>.txt)
TEST(HelpTextLanguage, EachLanguageHasTheCodeOfItsModTexts)
{
	EXPECT_EQ(openblack::helptext::LanguageCode(0), "en");
	EXPECT_EQ(openblack::helptext::LanguageCode(1), "en");
	EXPECT_EQ(openblack::helptext::LanguageCode(4), "sv");
	EXPECT_EQ(openblack::helptext::LanguageCode(5), "es");
	EXPECT_EQ(openblack::helptext::LanguageCode(6), "ja");
	EXPECT_EQ(openblack::helptext::LanguageCode(8), "pt");
	EXPECT_EQ(openblack::helptext::LanguageCode(10), "zh_cn");
	EXPECT_EQ(openblack::helptext::LanguageCode(11), "zh_tw");
	EXPECT_EQ(openblack::helptext::LanguageCode(13), "ko");
	EXPECT_EQ(openblack::helptext::LanguageCode(14), "th");
	EXPECT_EQ(openblack::helptext::LanguageCode(99), "en");
}

namespace
{
/// The original game's install, from OPENBLACK_GAME_PATH; absent when it is not set
std::optional<std::filesystem::path> RealGamePath()
{
	const char* game = std::getenv("OPENBLACK_GAME_PATH"); // NOLINT(concurrency-mt-unsafe)
	if (game == nullptr)
	{
		return std::nullopt;
	}
	return std::filesystem::path(game);
}

/// The value a text script gives its own constant ("NAME = value" at its top), read from the file's UTF-16 text; none
/// without the file or the line
std::optional<int> DeclaredConstant(const std::filesystem::path& script, const std::string& name)
{
	std::ifstream file(script, std::ios::binary);
	if (!file.is_open())
	{
		return std::nullopt;
	}
	const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	// the plain characters of the text, any other one as a space
	std::string text;
	for (size_t i = 0; i + 1 < bytes.size(); i += 2)
	{
		const auto unit = static_cast<uint16_t>(static_cast<uint8_t>(bytes[i]) | (static_cast<uint8_t>(bytes[i + 1]) << 8));
		text.push_back(unit < 0x80 ? static_cast<char>(unit) : ' ');
	}
	std::smatch match;
	const std::regex declaration("(?:^|[^A-Z_])" + name + "\\s*=\\s*([0-9]+)");
	if (!std::regex_search(text, match, declaration))
	{
		return std::nullopt;
	}
	return std::stoi(match[1].str());
}

/// The game's text scripts read through the help text cache, as the game reads them: the game's folder and a resource
/// cache for the test, put back when it ends
class RealTextScripts
{
public:
	explicit RealTextScripts(const std::filesystem::path& game)
	{
		if (spdlog::get("game") == nullptr)
		{
			spdlog::create<spdlog::sinks::null_sink_mt>("game");
		}
		openblack::Locator::filesystem::value().SetGamePath(game);
		openblack::Locator::resources::emplace<openblack::resources::Resources>();
	}

private:
	const openblack::test::RestoreService<openblack::Locator::resources> _restoreResources;
	const openblack::test::ScopedDefaultFileSystem _fileSystem;
};
} // namespace

// Integration test: needs the original game data (OPENBLACK_GAME_PATH); skipped without it
/// With OPENBLACK_GAME_PATH set to the install: the game's text script holds 6,974 texts, the count its own constant
/// gives at its top, and the bound the scripts' text numbers are checked against
/// (docs/wiki/audio/voices.md#text-voice-table, docs/wiki/scripts/land1-intro.md#the-text-database)
TEST(HelpText, realTheGamesTextScriptHoldsAsManyTextsAsItsOwnConstant)
{
	using openblack::Locator;
	const auto game = RealGamePath();
	if (!game)
	{
		GTEST_SKIP() << "OPENBLACK_GAME_PATH not set";
	}
	if (Locator::helpTextSystem::has_value())
	{
		GTEST_SKIP() << "the help texts' slot is already taken";
	}
	EXPECT_EQ(DeclaredConstant(*game / "Scripts" / "InfoScript2.txt", "HELP_TEXT_LAST"), std::optional<int>(6974));
	EXPECT_EQ(openblack::helptext::k_TextCount, 6974u);

	const RealTextScripts scripts(*game);
	EXPECT_EQ(openblack::helptext::Count(), openblack::helptext::k_TextCount);
}

// Integration test: needs the original game data (OPENBLACK_GAME_PATH); skipped without it
/// With OPENBLACK_GAME_PATH set to the install: the text numbers Land 2's script gives its "did you know" scrolls are the
/// game's texts of their names, counted from nought in the text script's order: the fireflies' scroll (dyk58, text 4163)
/// is HELP_TEXT_DYK_58, and so for the land's other five. Their synthetic twin is ReadsTheInterfacesTextDatabase, a text
/// read by its place in the script (docs/wiki/scripts/land1-intro.md#the-text-database)
TEST(HelpText, realLandTwosDidYouKnowScrollsReadTheTextsOfTheirNames)
{
	using openblack::Locator;
	const auto game = RealGamePath();
	if (!game)
	{
		GTEST_SKIP() << "OPENBLACK_GAME_PATH not set";
	}
	if (Locator::helpTextSystem::has_value())
	{
		GTEST_SKIP() << "the help texts' slot is already taken";
	}
	struct Scroll
	{
		uint32_t text;
		const char* name;
	};
	// the numbers Land 2's script passes for its scrolls dyk03, dyk42, dyk46, dyk55, dyk58 and dyk112
	constexpr std::array k_Scrolls {
	    Scroll {4121, "HELP_TEXT_DYK_03"}, Scroll {4150, "HELP_TEXT_DYK_42"}, Scroll {4153, "HELP_TEXT_DYK_46"},
	    Scroll {4161, "HELP_TEXT_DYK_55"}, Scroll {4163, "HELP_TEXT_DYK_58"}, Scroll {4207, "HELP_TEXT_DYK_112"},
	};
	const RealTextScripts scripts(*game);
	for (const auto& scroll : k_Scrolls)
	{
		const auto entry = openblack::helptext::GetEntry(scroll.text);
		EXPECT_EQ(entry.name, scroll.name) << scroll.text;
		// HELP_TEXT_NARRATOR_NONE, which the text script declares 0
		EXPECT_EQ(entry.narrator, 0) << scroll.text;
	}
}

// Integration test: needs the original game data (OPENBLACK_GAME_PATH); skipped without it
/// With OPENBLACK_GAME_PATH set to the install: the patch's text script holds its 12 texts, the count its own constant
/// gives, numbered from nought on their own: the start-up choices the patch added (the question, start normally, skip
/// to choosing the creature, skip the creature's training, keep the old creature) and the online lobby's labels. A
/// number past the count gives the first text, as the original
/// (docs/wiki/scripts/land1-intro.md#the-text-database, docs/wiki/scripts/land1-intro.md#the-tutorial-requesters-layout)
TEST(HelpText, realThePatchTextsAreTheStartUpChoicesAndTheLobbysLabels)
{
	using openblack::Locator;
	using openblack::helptext::GetPatch;
	const auto game = RealGamePath();
	if (!game)
	{
		GTEST_SKIP() << "OPENBLACK_GAME_PATH not set";
	}
	EXPECT_EQ(DeclaredConstant(*game / "Scripts" / "InfoScriptPatch2.txt", "HELP_TEXT_PATCH_LAST"), std::optional<int>(12));

	const RealTextScripts scripts(*game);
	EXPECT_EQ(GetPatch(0), u"Invalid Patch text string");
	EXPECT_EQ(GetPatch(1), u"Locked");
	EXPECT_EQ(GetPatch(2), u"Lock Channel");
	EXPECT_EQ(GetPatch(3), u"Maximum Users");
	EXPECT_EQ(GetPatch(4), u"Please choose from one of the following options:");
	EXPECT_EQ(GetPatch(5), u"Start the game normally");
	EXPECT_EQ(GetPatch(6), u"Skip straight to the Creature select");
	EXPECT_EQ(GetPatch(7), u"Skip all of the Creature tutorial");
	EXPECT_EQ(GetPatch(8), u"Keep your old Creature");
	EXPECT_EQ(GetPatch(9), u"Refresh List");
	EXPECT_EQ(GetPatch(10), u"Game Name Filter:");
	EXPECT_EQ(GetPatch(11), u"Use Apprentice");
	EXPECT_EQ(GetPatch(12), GetPatch(0));
	auto& texts = Locator::resources::value().GetHelpTexts();
	const auto patch = entt::hashed_string("InfoScriptPatch2.txt").value();
	ASSERT_TRUE(texts.Contains(patch));
	EXPECT_EQ(texts.Handle(patch)->size(), 12u);
}

// Integration test: needs the original game data (OPENBLACK_GAME_PATH); skipped without it
/// With OPENBLACK_GAME_PATH set to the install: the texts the Help key says about a thing are its info row's first to
/// last, counted from nought in the text script's order, and for a villager its final state's query text. The plain
/// mushroom, the magic mushroom, the toadstool and a loose scaffold each have one text of their own; every tribe's
//// workshop has the seven workshop lines and every football pitch its one line; each toy chest says its good advisor's
/// line as it opens; a villager showing it is poisoned has the poisoned line
/// (docs/wiki/interface/advisors-and-help.md#the-help-key-and-the-advisors-remarks)
TEST(HelpText, realTheHelpKeysTextsOfTheMushroomsTheScaffoldTheWorkshopsAndAPoisonedVillager)
{
	using openblack::Locator;
	const auto game = RealGamePath();
	if (!game)
	{
		GTEST_SKIP() << "OPENBLACK_GAME_PATH not set";
	}
	if (Locator::helpTextSystem::has_value())
	{
		GTEST_SKIP() << "the help texts' slot is already taken";
	}
	std::ifstream file(*game / "Scripts" / "info.dat", std::ios::binary);
	ASSERT_TRUE(file.is_open());
	const std::vector<char> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	ASSERT_EQ(data.size(), 0x2C + sizeof(openblack::InfoConstants));
	auto info = std::make_unique<openblack::InfoConstants>();
	std::memcpy(info.get(), data.data() + 0x2C, sizeof(openblack::InfoConstants));
	const RealTextScripts scripts(*game);
	const auto name = [](uint32_t text) { return openblack::helptext::GetEntry(text).name; };

	struct Thing
	{
		const openblack::GObjectInfo& row;
		const char* first;
		const char* last;
	};
	const auto mobile = [&info](openblack::MobileObjectInfo row) -> const openblack::GObjectInfo& {
		return info->mobileObject.at(static_cast<size_t>(row));
	};
	const std::array k_Things {
	    Thing {mobile(openblack::MobileObjectInfo::Champi), "HELP_TEXT_QUESTION_EXTRA_37", "HELP_TEXT_QUESTION_EXTRA_37"},
	    Thing {mobile(openblack::MobileObjectInfo::MagicMushroom), "HELP_TEXT_QUESTION_MOBILE_OBJECT_INFO_MAGIC_MUSHROOM_01",
	           "HELP_TEXT_QUESTION_MOBILE_OBJECT_INFO_MAGIC_MUSHROOM_01"},
	    Thing {mobile(openblack::MobileObjectInfo::Toadstool), "HELP_TEXT_QUESTION_MOBILE_OBJECT_INFO_TOADSTOOL_01",
	           "HELP_TEXT_QUESTION_MOBILE_OBJECT_INFO_TOADSTOOL_01"},
	    Thing {info->scaffold, "HELP_TEXT_QUESTION_MOBILE_OBJECT_INFO_SCAFFOLD_01",
	           "HELP_TEXT_QUESTION_MOBILE_OBJECT_INFO_SCAFFOLD_01"},
	};
	for (const auto& thing : k_Things)
	{
		EXPECT_EQ(name(static_cast<uint32_t>(thing.row.helpStartEnum)), thing.first);
		EXPECT_EQ(name(static_cast<uint32_t>(thing.row.helpEndEnum)), thing.last);
	}

	// every tribe's workshop: the seven lines, first to seventh
	constexpr std::array k_Workshops {
	    openblack::AbodeInfo::CelticWorkshop,   openblack::AbodeInfo::AfricanWorkshop, openblack::AbodeInfo::AztecWorkshop,
	    openblack::AbodeInfo::JapaneseWorkshop, openblack::AbodeInfo::IndianWorkshop,  openblack::AbodeInfo::EgyptianWorkshop,
	    openblack::AbodeInfo::GreekWorkshop,    openblack::AbodeInfo::NorseWorkshop,   openblack::AbodeInfo::TibetanWorkshop,
	};
	for (const auto workshop : k_Workshops)
	{
		const auto& row = info->abode.at(static_cast<size_t>(workshop));
		EXPECT_EQ(name(static_cast<uint32_t>(row.helpStartEnum)), "HELP_TEXT_QUESTION_ABODE_INFO_WORKSHOP_01");
		EXPECT_EQ(static_cast<int>(row.helpEndEnum) - static_cast<int>(row.helpStartEnum), 6);
		EXPECT_EQ(name(static_cast<uint32_t>(row.helpEndEnum)), "HELP_TEXT_QUESTION_ABODE_INFO_WORKSHOP_07");
	}

	// every tribe's football pitch: the one line that a game starts once it is built and nobody is worshipping
	constexpr std::array k_Pitches {
	    openblack::AbodeInfo::CelticFootballPitch,  openblack::AbodeInfo::AfricanFootballPitch,
	    openblack::AbodeInfo::AztecFootballPitch,   openblack::AbodeInfo::JapaneseFootballPitch,
	    openblack::AbodeInfo::IndianFootballPitch,  openblack::AbodeInfo::EgyptianFootballPitch,
	    openblack::AbodeInfo::GreekFootballPitch,   openblack::AbodeInfo::NorseFootballPitch,
	    openblack::AbodeInfo::TibetanFootballPitch,
	};
	for (const auto pitch : k_Pitches)
	{
		const auto& row = info->abode.at(static_cast<size_t>(pitch));
		EXPECT_EQ(name(static_cast<uint32_t>(row.helpStartEnum)), "HELP_TEXT_QUESTION_FOOTBALL_PITCH");
		EXPECT_EQ(row.helpEndEnum, row.helpStartEnum);
	}

	// the three toy chests: each its good advisor's line (HELP_TEXT_NARRATOR_GOOD_SPIRIT, 2 in the text script)
	struct Toy
	{
		openblack::RewardObjectInfo chest;
		const char* line;
	};
	constexpr std::array k_Toys {
	    Toy {openblack::RewardObjectInfo::RewardObjectToyBall, "HELP_TEXT_NEW_REWARD_38"},
	    Toy {openblack::RewardObjectInfo::RewardObjectToyCuddly, "HELP_TEXT_NEW_REWARD_39"},
	    Toy {openblack::RewardObjectInfo::RewardObjectToyDie, "HELP_TEXT_NEW_REWARD_40"},
	};
	for (const auto& toy : k_Toys)
	{
		const auto text = static_cast<uint32_t>(info->reward.at(static_cast<size_t>(toy.chest)).helpTextEnum);
		EXPECT_EQ(name(text), toy.line);
		EXPECT_EQ(openblack::helptext::GetEntry(text).narrator, 2);
	}

	// the state a poisoned villager shows it in
	const auto& poisoned = info->villagerStateTable.at(static_cast<size_t>(openblack::VillagerStates::ShowPoisoned));
	EXPECT_EQ(name(openblack::ecs::villager::state_info::QueryText(poisoned)), "HELP_TEXT_QUESTION_VILLAGER_STATE_POISONED_01");
}
