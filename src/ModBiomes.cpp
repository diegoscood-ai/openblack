/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModBiomes.h"

#include <algorithm>

#include <glm/common.hpp>

using namespace openblack;
using namespace openblack::mod_biomes;

namespace
{
/// The hue (degrees, red 0, yellow 60, green 120), the saturation and the value of a colour
struct Hsv
{
	float hue {0.0f};
	float saturation {0.0f};
	float value {0.0f};
};

Hsv HsvOf(glm::vec3 colour)
{
	const float most = std::max({colour.r, colour.g, colour.b});
	const float delta = most - std::min({colour.r, colour.g, colour.b});
	Hsv hsv {.hue = 0.0f, .saturation = most > 0.0f ? delta / most : 0.0f, .value = most};
	if (delta <= 0.0f)
	{
		return hsv;
	}
	if (most == colour.r)
	{
		hsv.hue = 60.0f * ((colour.g - colour.b) / delta);
	}
	else if (most == colour.g)
	{
		hsv.hue = 60.0f * (((colour.b - colour.r) / delta) + 2.0f);
	}
	else
	{
		hsv.hue = 60.0f * (((colour.r - colour.g) / delta) + 4.0f);
	}
	if (hsv.hue < 0.0f)
	{
		hsv.hue += 360.0f;
	}
	return hsv;
}

/// 1 well inside [from, to], falling to 0 over `soft` outside it
float Band(float x, float from, float to, float soft)
{
	if (x >= from && x <= to)
	{
		return 1.0f;
	}
	const float away = x < from ? from - x : x - to;
	return std::clamp(1.0f - (away / soft), 0.0f, 1.0f);
}

constexpr uint32_t k_SeaAmbient = 1;
constexpr uint32_t k_CoastalAmbient = 3;
constexpr uint32_t k_JungleAmbient = 4;
constexpr uint32_t k_ArcticAmbient = 5;
} // namespace

Measures mod_biomes::MeasuresOf(glm::vec3 colour)
{
	const auto hsv = HsvOf(glm::clamp(colour, glm::vec3(0.0f), glm::vec3(1.0f)));
	Measures measures;
	measures.light = hsv.value;
	measures.dark = std::clamp(1.0f - (hsv.value / 0.4f), 0.0f, 1.0f);
	// green: a hue from yellow-green (55) to cyan-green (180) of some saturation (the green rule's band)
	measures.green = Band(hsv.hue, 55.0f, 180.0f, 10.0f) * std::clamp((hsv.saturation - 0.25f) / 0.25f, 0.0f, 1.0f);
	// brown or dry: an orange to yellow hue, not light, of some saturation
	measures.brown = Band(hsv.hue, 10.0f, 50.0f, 10.0f) * std::clamp((hsv.saturation - 0.15f) / 0.15f, 0.0f, 1.0f) *
	                 std::clamp((0.75f - hsv.value) / 0.15f, 0.0f, 1.0f);
	// sand: a yellow hue, light, of a middling saturation
	measures.sand = Band(hsv.hue, 30.0f, 60.0f, 8.0f) * Band(hsv.saturation, 0.15f, 0.6f, 0.1f) *
	                std::clamp((hsv.value - 0.4f) / 0.1f, 0.0f, 1.0f);
	measures.nearWhite = hsv.value >= 0.7f && hsv.saturation <= 0.2f;
	return measures;
}

bool mod_biomes::IsVolcanic(glm::vec3 colour)
{
	const auto clamped = glm::clamp(colour, glm::vec3(0.0f), glm::vec3(1.0f));
	const auto hsv = HsvOf(clamped);
	if (hsv.value > k_VolcanicValue || MeasuresOf(clamped).green >= 0.5f)
	{
		return false;
	}
	return hsv.saturation < k_VolcanicSaturation || hsv.hue <= k_VolcanicHueTo || hsv.hue >= k_VolcanicHueFrom;
}

std::optional<Biome> mod_biomes::BiomeNamed(std::string_view name)
{
	for (size_t i = 0; i < k_BiomeNames.size(); ++i)
	{
		if (k_BiomeNames.at(i) == name)
		{
			return static_cast<Biome>(i);
		}
	}
	return std::nullopt;
}

Biome mod_biomes::BiomeOf(const Place& place)
{
	if (place.water)
	{
		return Biome::Water;
	}
	const auto measures = MeasuresOf(place.colour);
	const auto hsv = HsvOf(glm::clamp(place.colour, glm::vec3(0.0f), glm::vec3(1.0f)));
	const bool cold = place.ambient == k_ArcticAmbient || place.altitude >= k_SnowAltitude ||
	                  (place.temperature.has_value() && *place.temperature < k_SnowTemperature);
	if (measures.nearWhite && cold)
	{
		return Biome::Snow;
	}
	if (IsVolcanic(place.colour))
	{
		return Biome::Volcanic;
	}
	const bool grey = hsv.saturation < 0.2f;
	const bool brown = measures.brown >= 0.5f;
	const bool high = place.altitude >= k_MountainAltitude;
	// grey rock high up; grey or brown ground steep anywhere; brown ground high up only on a hillside, so a high
	// plateau's flat dry earth is not a mountain
	if ((grey && high) || ((grey || brown) && place.slope >= k_MountainSlope) ||
	    (brown && high && place.slope >= k_MountainBrownSlope))
	{
		return Biome::Mountain;
	}
	if (measures.sand >= 0.5f)
	{
		const bool shore = place.coast || place.nearSea || place.ambient == k_SeaAmbient || place.ambient == k_CoastalAmbient ||
		                   place.freshWater <= k_ShoreDistance;
		return shore ? Biome::Beach : Biome::Desert;
	}
	if (measures.green >= 0.5f && (measures.dark >= 0.2f || place.ambient == k_JungleAmbient))
	{
		return Biome::Forest;
	}
	if (measures.green >= 0.5f)
	{
		return Biome::Meadow;
	}
	return place.volcanicLand ? Biome::Volcanic : Biome::Generic;
}

bool mod_biomes::IsDesertLand(uint32_t desertCells, uint32_t cells)
{
	return cells > 0 && static_cast<float>(desertCells) > k_DesertLandShare * static_cast<float>(cells);
}

bool mod_biomes::IsVolcanicLand(uint32_t volcanicCells, uint32_t cells)
{
	return cells > 0 && static_cast<float>(volcanicCells) > k_VolcanicLandShare * static_cast<float>(cells);
}
