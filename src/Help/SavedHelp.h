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

// What a saved game keeps of the help system's own state, of the fields openblack models: the message sets' conditions,
// turns and counts, the category turns, the last set and its turn, the banter sets sent, the help level and the help
// switch; and the dialogue: the task that has it, its texts and click waits, and the dialogue the temple keeps while the
// player is inside. The wide screen and its owner are saved apart, with the bars' timer. See
// docs/wiki/engine/saved-games.md#the-end-of-the-game-object.

namespace openblack::help
{

/// A dialogue as the help system's save keeps it: the task that has it (0 for none), the last six texts shown, the
/// newest first (0 for none), and whether the newest waits for a click or takes none
struct SavedDialogue
{
	uint32_t owner {0};
	std::array<uint32_t, 6> texts {};
	bool clickToContinue {false};
	bool noSkip {false};

	bool operator==(const SavedDialogue&) const = default;
};

/// The help system's saved state, as a save writes it and a load puts it back
/// One line of the dialogue's history: the text, whether it waited for a click, its number and its narrator
struct SavedHistoryLine
{
	uint32_t text {0};
	int32_t interaction {0};
	float number {0.0f};
	int32_t narrator {0};
	bool operator==(const SavedHistoryLine&) const = default;
};

struct SavedHelp
{
	/// The message sets' conditions, this turn's
	std::array<uint32_t, 18> conditions {};
	/// The turn each message set was last sent
	std::array<uint32_t, 0x98> sentTurn {};
	/// The turn each of the nine categories was last triggered
	std::array<uint32_t, 9> categoryTurns {};
	/// How often each message set was sent
	std::array<uint32_t, 0x98> sentCount {};
	/// The last message set sent, and the turn the last help message started
	uint32_t lastSet {0};
	uint32_t messageTurn {0};
	/// The banter sets sent since the last restart
	uint16_t banterCount {0};
	/// The help level (3 without a profile) and the help switch
	int32_t helpLevel {3};
	uint32_t helpOn {1};
	/// How the texts are drawn (TEXT_DRAW, 1 without a profile: when needed) and the tooltips' level (2: the intelligent
	/// ones), as the help system holds them: a load takes them over the profile's until the options are left again
	int32_t textDraw {1};
	int32_t tooltipLevel {2};
	/// The dialogue's history: its 1,024 lines as they stand in their ring, the next line's place and how many are kept
	std::array<SavedHistoryLine, 0x400> history {};
	uint32_t historyHead {0};
	int32_t historyCount {0};
	/// The dialogue as it is
	SavedDialogue dialogue;
	/// The dialogue the temple took from its task as the player went in, and whether it holds it now. Once given back
	/// the flag goes and the dialogue stays as the last one kept
	SavedDialogue kept;
	bool textKept {false};

	bool operator==(const SavedHelp&) const = default;
};

} // namespace openblack::help
