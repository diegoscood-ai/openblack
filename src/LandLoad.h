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

/// What a land's load does to the scripts' own state. A land change (LOAD_MAP, a script going on to the next land)
/// only clears the map: the scripts, their variables and the state they set (the cinema bars, the close clipping, the
/// script camera's lens, the interface interaction, the switches...) stay as they were. Only a new game restarts the
/// scripts, which puts that state back to its start, makes the camera again and ends a film; a playground's start is a
/// new game of its own.
/// docs/wiki/scripts/land-change-and-saving.md#what-a-land-change-keeps
namespace openblack::land_load
{

/// What a load resets besides the map
struct Resets
{
	/// The scripts restart (Game::ResetScripts)
	bool scripts {false};
	/// The whole script program starts again with the scripts' restart: every task stopped and every global back to its
	/// start, the program read again and its auto-start scripts started (Game::RestartScriptProgram)
	bool program {false};
	/// A new game: the camera is made again (its lens back to 70 degrees), no film goes on and the day / night clock
	/// starts again at noon
	bool newGame {false};
	/// The map is cleared first: every load but the campaign's first land, whose map script the game's start loads with
	/// no clear. The clear's status pass runs with it (HandSystemInterface::ProcessStatusAtClearMap)
	bool mapClear {false};
	/// A script's change of land (LOAD_MAP): a player inside the temple stays inside, the world paused, while the land
	/// beneath is cleared and loaded (LandLoadTemple.h)
	bool keepsTemple {false};
	/// A saved game's load: once the map is cleared every player's computer player is deleted, its mind with it, so only
	/// the save's come back. Every other load keeps the minds for the next land
	bool deletesComputerPlayers {false};
};

/// The game's first land and a playground's start (a land of the Playgrounds folder) are each a new game: the scripts
/// restart, their program starts again and the camera is made again. Every other load is a land change, which keeps
/// all three
[[nodiscard]] constexpr Resets ResetsFor(bool firstLand, bool playground)
{
	const bool newGame = firstLand || playground;
	return {.scripts = newGame, .program = newGame, .newGame = newGame, .mapClear = !firstLand || playground};
}

/// A saved game's load: the scripts restart with their program, the map is cleared and every player's computer player is
/// deleted, but it is no new game: the camera and the day / night clock are not made again
[[nodiscard]] constexpr Resets ResetsForSavedGame()
{
	return {.scripts = true, .program = true, .newGame = false, .mapClear = true, .deletesComputerPlayers = true};
}

/// The game turn the land's script runs at: the map's clear puts the turns back to 0 before it, so that the buildings it
/// makes are not made in play (no footpath from their storage pit, as on the campaign's first land). The campaign's
/// first land has no clear and keeps the turn the game started at
[[nodiscard]] constexpr uint32_t TurnBeforeLandScript(Resets resets, uint32_t turn)
{
	return resets.mapClear ? 0 : turn;
}

/// The turn of the last autosave as the land's script runs: the map's clear puts it back to 0 with the turns, so a new
/// land's first autosave waits its whole interval. The campaign's first land has no clear and keeps it
[[nodiscard]] constexpr uint32_t AutoSaveTurnBeforeLandScript(Resets resets, uint32_t lastAutoSaveTurn)
{
	return resets.mapClear ? 0 : lastAutoSaveTurn;
}

/// Whether the creature is in the temple (its copy in the creature room, the profile's tattoo button) as the land's
/// script runs: the map's clear puts it back in, whatever a script of the last land set; the campaign's first land has
/// no clear and keeps it
[[nodiscard]] constexpr bool CreatureInTempleBeforeLandScript(Resets resets, bool inTemple)
{
	return resets.mapClear || inTemple;
}

/// Every load turns the scripts' switch of the camera bookmarks on again, whatever it resets: a land change keeps the
/// scripts and what they set, but not that switch
[[nodiscard]] constexpr bool TurnsBookmarksOn(Resets /*resets*/)
{
	return true;
}

/// The map's clear turns the villagers' names and their details off, as the player had them on the land before; the
/// campaign's first land, loaded with no clear, keeps the switches as they start (off)
[[nodiscard]] constexpr bool TurnsVillagerLabelsOff(Resets resets)
{
	return resets.mapClear;
}

} // namespace openblack::land_load
