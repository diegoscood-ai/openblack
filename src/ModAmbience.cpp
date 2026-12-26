/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModAmbience.h"

#include <cmath>

#include <algorithm>
#include <iterator>

using namespace openblack;
using audio::AtmosType;

namespace
{
[[nodiscard]] float VolumeOf(const std::array<float, audio::k_AtmosTypeCount>& volumes, AtmosType type)
{
	return volumes.at(static_cast<size_t>(type));
}
} // namespace

std::optional<mod_ambience::Place> mod_ambience::PlaceOf(std::string_view word)
{
	const auto found = std::ranges::find(k_PlaceWords, word);
	if (found == k_PlaceWords.end())
	{
		return std::nullopt;
	}
	return static_cast<Place>(std::distance(k_PlaceWords.begin(), found));
}

float mod_ambience::TargetOf(Place place, const std::array<float, audio::k_AtmosTypeCount>& volumes, float sky)
{
	const float night = std::clamp(sky - 1.0f, 0.0f, 1.0f);
	const float day = std::clamp(1.0f - sky, 0.0f, 1.0f);
	const float countryside = VolumeOf(volumes, AtmosType::Countryside);
	float target = 0.0f;
	switch (place)
	{
	case Place::Crickets:
		target = std::max(VolumeOf(volumes, AtmosType::Night), countryside * night);
		break;
	case Place::Frogs:
		target = std::max(VolumeOf(volumes, AtmosType::StillFreshWater), VolumeOf(volumes, AtmosType::Swamp)) *
		         (0.6f + (0.4f * std::clamp(sky, 0.0f, 1.0f)));
		break;
	case Place::Meadow:
		target = countryside * day;
		break;
	case Place::Ambience:
		target = VolumeOf(volumes, AtmosType::Jungle) *
		         (1.0f - std::max(VolumeOf(volumes, AtmosType::Sea), VolumeOf(volumes, AtmosType::Coastal)));
		break;
	}
	return std::clamp(target, 0.0f, 1.0f);
}

float mod_ambience::StepTowards(float current, float target)
{
	return current < target ? std::min(current + k_FadeStep, target) : std::max(current - k_FadeStep, target);
}

size_t mod_ambience::TurnOf(size_t count, double seconds, double loopSeconds)
{
	if (count == 0 || !(loopSeconds > 0.0) || !(seconds >= 0.0))
	{
		return 0;
	}
	return static_cast<size_t>(std::floor(seconds / loopSeconds)) % count;
}
