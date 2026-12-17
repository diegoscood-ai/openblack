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
#include <string>
#include <vector>

#include "Audio/Codec/WaveFile.h"
#include "Audio/SoundMap.h"
#include "ModAmbience.h"

// The mods' ambiences as they play (docs/wiki/sdk/critters.md#the-ambiences): each its own looping source on the audio
// device, beside the game's 16 sample channels and 6 music channels, never one of theirs, its gain followed each game
// turn from the game's atmos zones. Listening only: nothing of the game's sound state is read but the zones' volumes
// and the effects' main volume, nor written
namespace openblack::audio
{

class ModAmbiencePlayer
{
public:
	/// An ambience to play: its id, its place, its volume (0 to 1) and its sound decoded
	struct Ambience
	{
		std::string id;
		mod_ambience::Place place {mod_ambience::Place::Ambience};
		float volume {0.5f};
		codec::DecodedAudio sound;
	};

	ModAmbiencePlayer() = default;
	ModAmbiencePlayer(const ModAmbiencePlayer&) = delete;
	ModAmbiencePlayer& operator=(const ModAmbiencePlayer&) = delete;
	~ModAmbiencePlayer();

	/// The ambiences to play from now: the last ones stopped and let go, each new one a looping source at no gain (none
	/// without the audio device)
	void Set(std::vector<Ambience> ambiences);
	/// A game turn: each ambience's gain stepped towards its place's share of the atmos zones (audio::sound_map's
	/// volumes, mod_ambience::TargetOf) times its volume and the effects' main volume (0 to 1), the ambiences of one
	/// place taking turns a loop each; `seconds` the game time they have counted
	/// Gives a line for each ambience that starts to be heard or falls silent this turn, with its place and the share
	/// of the zones it follows, for the log
	std::vector<std::string> Turn(const std::array<float, k_AtmosTypeCount>& volumes, float sky, float mainVolume,
	                              double seconds);
	/// Every ambience stopped and let go
	void Clear();

	[[nodiscard]] size_t Count() const { return _playing.size(); }

private:
	struct Playing
	{
		std::string id;
		mod_ambience::Place place {mod_ambience::Place::Ambience};
		float volume {0.5f};
		double seconds {0.0};
		uint32_t buffer {0};
		uint32_t source {0};
		float level {0.0f};
		bool heard {false};
	};
	std::vector<Playing> _playing;
};

} // namespace openblack::audio
