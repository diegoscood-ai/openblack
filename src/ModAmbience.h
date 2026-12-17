/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <array>
#include <optional>
#include <span>
#include <string_view>

#include "Audio/SoundMap.h"

// The mods' ambiences (docs/wiki/sdk/critters.md#the-ambiences): sounds looped quietly where their place's word says,
// as loud as the game's own atmos zones around the camera say that place is. Listening only. Pure rules: the zones'
// volumes and the sky come in
namespace openblack::mod_ambience
{

/// Where an ambience plays
enum class Place : uint8_t
{
	Crickets,
	Frogs,
	Meadow,
	Ambience,
};
/// Each place's word, in the places' order: the file's name holds it, and the log's lines tell it
inline constexpr std::array<std::string_view, 4> k_PlaceWords = {"crickets", "frogs", "meadow", "ambience"};
[[nodiscard]] std::optional<Place> PlaceOf(std::string_view word);
[[nodiscard]] constexpr std::string_view WordOf(Place place)
{
	return k_PlaceWords.at(static_cast<size_t>(place));
}

/// How loud an ambience of a place is (0 to 1) by the sound map's atmos volumes around the camera (audio::GetVolumes)
/// and the sky's stage (0 day, 1 dusk, 2 night):
/// - crickets: the night's zone, or the countryside's at night;
/// - frogs: still fresh water's or the swamp's, louder at dusk and night (six tenths by day);
/// - meadow: the countryside's by day;
/// - ambience: in the forests away from the coast (user, 2026-12-15): the jungle's zone, which the lands lay over their
///   forests (the countryside's, laid over the towns and open fields too, is left out), less the sea's and the coast's
[[nodiscard]] float TargetOf(Place place, const std::array<float, audio::k_AtmosTypeCount>& volumes, float sky);

/// How far an ambience's volume moves towards its target in a game turn: across it in 4 s of turns of 0.1 s
inline constexpr float k_FadeStep = 0.025f;
[[nodiscard]] float StepTowards(float current, float target);

/// Of `count` ambiences of one place, which one plays `seconds` into their turns, each playing a whole loop of
/// `loopSeconds` before the next (user, 2026-12-15: the general ambiences alternate)
[[nodiscard]] size_t TurnOf(size_t count, double seconds, double loopSeconds);

} // namespace openblack::mod_ambience
