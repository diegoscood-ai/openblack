/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <array>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Graphics/ScreenshotCapture.h"

/// The creature's web page, the "Creature Cave" page the game writes about the player's own creature into the
/// profile's folder each time it saves the creature's mind. The page is the game's template, Scripts/creature_html.tmpl,
/// with each [$key$] in it replaced by the creature's value for that key. Everything here is pure: the values, the
/// template filled in and the page's file name.
namespace openblack::creature_web_page
{

/// The template, in the game's Scripts folder
inline constexpr std::string_view k_TemplateFile = "creature_html.tmpl";
/// The folder of the profile's folder the pages go in
inline constexpr std::string_view k_Folder = "html";

/// The creature's mind is saved, and its page written, each time it has lived this many more turns
inline constexpr uint32_t k_TurnsBetweenSaves = 600;
/// Whether the turn the creature has just lived up to is one its mind is saved at: every so many turns, never before
/// its first
[[nodiscard]] constexpr bool IsSaveTurn(uint32_t turnsLived)
{
	return turnsLived > 0 && turnsLived % k_TurnsBetweenSaves == 0;
}

/// The kinds of thing a creature keeps beliefs about, each a value of the page
inline constexpr size_t k_BeliefKinds = 24;
/// The most pictures a creature keeps, each with its caption on the page
inline constexpr size_t k_Pictures = 5;
/// The miracles that can be cast on a creature
inline constexpr size_t k_ReceivedSpells = 16;
/// The game's texts that "how_nice_player_has_been" and "how_much_attention_player_has_given_me" give the number of:
/// the first of the seven alignment words (from the most evil) and of the five words for how much attention
inline constexpr int32_t k_FirstNiceText = 0x46A;
inline constexpr int32_t k_FirstAttentionText = 0x471;

/// What the page tells of the creature, as plain data gathered from its components
struct Facts
{
	std::u16string name;
	/// Its life, 0 to 1
	float health {1.0f};
	/// -1 evil to 1 good
	float alignment {0.0f};
	/// In its hours of game time, which the page calls its age
	uint32_t age {0};
	float energy {1.0f};
	float strength {0.5f};
	float fatness {0.5f};
	float exhaustion {0.0f};
	float dehydration {0.0f};
	float itchiness {0.0f};
	float poo {0.0f};
	/// People, animals and creatures killed, battles fought, battles won, poos and mushrooms eaten
	std::array<uint32_t, 7> tallies {};
	/// The captions of the five pictures
	std::array<std::u16string, k_Pictures> captions {};
	/// Each desire in the order of the game's tables: its name in the tables, and how much it is felt
	struct Desire
	{
		std::string name;
		float level {0.0f};
	};
	std::vector<Desire> desires;
	/// How many beliefs it holds of each kind
	std::array<uint32_t, k_BeliefKinds> beliefs {};
	/// The first of the miracles on it now (cast and waiting, starting, holding or finishing), by its place in the
	/// game's tables; none when no miracle is on it
	std::optional<uint32_t> spellReceived;
	/// What it thinks of its god, -1 to 1
	float attitudeToPlayer {0.0f};
	/// The game turns its god looked at it, and the turns it has lived
	uint32_t turnsLookedAt {0};
	uint32_t turnsLived {0};
};

/// One value of the page, by the key the template names it with
struct Field
{
	std::string key;
	std::string value;
};

/// The page's values, in the order the game sets them: name, health, alignment, age, energy, strength, fatness,
/// exhaustion, dehydration, itchiness, amount-of-poo, the seven tallies, picture_dialog_<n> for the five captions (in
/// the game's 8-bit text, as Narrow converts it), a desire-<name> for each desire, beliefs_<n>
/// for each kind, spell_received_<text> for the miracle on it, how_nice_player_has_been and
/// how_much_attention_player_has_given_me. The values with a fraction have two digits after the point, as the game's C
/// library writes them (fixed_format::Fixed); the counts are whole numbers
[[nodiscard]] std::vector<Field> FieldsOf(const Facts& facts);

/// The template filled in, as the game writes the page from it: read as a text file (a carriage return before a line
/// feed is dropped, and the text ends at the first Ctrl+Z), line by line in pieces of at most 2047 characters, each
/// "[$key$]" replaced by the key's value (the last one given of that key). A key that has no value ends the piece of
/// line there, and a piece ends at a zero byte. Written as a text file again: each line feed as a carriage return and a
/// line feed
[[nodiscard]] std::string Fill(std::string_view templateText, std::span<const Field> fields);

/// A name in the game's 8-bit text, converted as the game converts it: up to its first zero, through the machine's own
/// code page, with Windows' best fit and default character for what the code page lacks; nothing when it takes 0x3FF
/// bytes or more. Off Windows, the Western code page (1252): the characters it has as their byte, any other as "?"
[[nodiscard]] std::string Narrow(std::u16string_view text);

/// The page's file in the profile's folder: html/<the creature's name>.html
[[nodiscard]] std::filesystem::path PagePath(std::u16string_view creatureName);

/// The pictures of the creature on the page (docs/wiki/creature/players-creature.md#the-creatures-files). The game takes
/// them as its player looks at the creature: at most one each ten whole seconds, at the telling moment of an action, one
/// for each action. It keeps five, each written as creatureshot_<number>.jpg in the profile's folder, 400 by 300 pixels.
inline constexpr uint32_t k_PictureWidth = 400;
inline constexpr uint32_t k_PictureHeight = 300;
/// A picture comes only when more whole seconds than this went by since the last thought of one
inline constexpr uint32_t k_SecondsBetweenPictures = 10;
/// The quality of the pictures' JPEG files, from 1 to 100: the JPEG library's default
inline constexpr int k_JpegQuality = 75;
/// The help text of the first desire, "Your Creature wants to impress somebody.": a picture's caption is the text of
/// its plan's desire, the text after this one for each desire after the first
inline constexpr uint32_t k_FirstDesireText = 624;
/// The help text every caption starts with, before any picture is taken
inline constexpr uint32_t k_NoPictureText = 6498;

/// A picture that the creature keeps
struct Picture
{
	float score {0.0f};
	/// The age of the creature when the picture came
	uint32_t age {0};
	/// The action that it did in the picture
	uint32_t action {0};
};

/// What the game knows about the creature on a turn it may take a picture
struct Chance
{
	/// The player's camera looks at the creature
	bool lookedAt {false};
	/// The whole seconds since the last thought of a picture
	uint32_t seconds {0};
	/// The body of the creature got to the telling moment of its action this turn
	bool actionMoment {false};
	/// The action of the plan of the creature
	uint32_t action {0};
};

/// Whether the game thinks of a picture this turn: the player looks at the creature, more than ten whole seconds went
/// by since the last thought, the body gets to the moment of its action, and no picture kept shows the action
[[nodiscard]] bool TakesPicture(std::span<const Picture> pictures, const Chance& chance);

/// The score of a picture: 1 for a creature younger than 30, 0.9 for one younger than 100, 0.8 for an older one, times
/// the plan's priority, times what the action is worth, each kept from 0 to 1, multiplied in that order
[[nodiscard]] float Score(float actionWorth, float planPriority, uint32_t age);

/// Keeps a new picture, and gives the number of its file. When the creature keeps five pictures already, the new
/// picture takes the place of the first of the lowest score below 1, but only if the new score is higher. The number of
/// the file is the count of the other pictures, as the game counts it, so a new picture always goes to the last file.
/// None when the picture is not kept.
[[nodiscard]] std::optional<uint32_t> Keep(std::vector<Picture>& pictures, const Picture& picture);

/// The help text of a picture's caption, for the desire of the plan; none counts as the desire after the last
[[nodiscard]] uint32_t CaptionText(std::optional<size_t> desire);

/// The caption of a picture from its help text: a space, then the text
[[nodiscard]] std::u16string Caption(std::u16string_view text);

/// The name of the file of a picture in the profile's folder
[[nodiscard]] std::string PictureFile(uint32_t number);

/// The picture of a frame of the screen, RGB, 400 by 300 pixels, the top row first. It picks pixels evenly across the
/// part of the screen that challenge_pictures::PictureRegion gives, and each pixel of the picture is the mean of the
/// pixel picked and the pixel picked before it in its row. Empty if the frame is too small to hold its rows. It uses no
/// game data, so the renderer can call it on its own thread.
[[nodiscard]] std::vector<uint8_t> TakePicture(const graphics::ScreenView& screen);

/// A picture as a JPEG file, with the quality that the game gives. Empty if it cannot be made.
[[nodiscard]] std::vector<uint8_t> EncodeJpeg(std::span<const uint8_t> rgb, uint32_t width, uint32_t height);

} // namespace openblack::creature_web_page
