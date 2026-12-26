/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModNatureHabitat.h"

#include <cmath>

#include <algorithm>
#include <numbers>

#include "ModSdk/ModSdkScripts.h"

using namespace openblack;
namespace habitat = openblack::mod_nature::habitat;
namespace ground = openblack::mod_nature::ground;

static_assert(habitat::k_GroundWords == k_ModSdkGroundWords.size());

namespace
{
/// The patch field's stream of a kind's seed, apart from the kind's other fields
constexpr uint32_t k_PatchStream = 0x5BD1E995u;
} // namespace

uint32_t habitat::KindSeed(std::string_view kindId)
{
	uint32_t hash = 0x811C9DC5u;
	for (const char c : kindId)
	{
		hash ^= static_cast<uint8_t>(c);
		hash *= 0x01000193u;
	}
	return hash;
}

float habitat::SmoothStep(float e0, float e1, float v)
{
	if (!(e1 > e0))
	{
		return v >= e0 ? 1.0f : 0.0f;
	}
	const float t = std::clamp((v - e0) / (e1 - e0), 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

glm::vec2 habitat::SoftenedReadPoint(const MaterialSoftening& softening, glm::vec2 point)
{
	glm::vec2 read = point;
	// (each layer within what the layers before it left of the total bound)
	float left = k_MostTotalWarp;
	for (const auto& layer : softening.warps)
	{
		const float amplitude = std::min({layer.amplitude, ground::k_MostWarp, left});
		if (!(amplitude > 0.0f))
		{
			continue;
		}
		left -= amplitude;
		read = ground::WarpedPoint({.amplitude = amplitude, .wavelength = layer.wavelength, .seed = layer.seed}, read);
	}
	return read;
}

float habitat::FringeNoise(const MaterialSoftening& softening, float term, glm::vec2 point)
{
	if (!(softening.fringeNoiseAmplitude > 0.0f) || !(softening.fringeNoiseWavelength > 0.0f))
	{
		return term;
	}
	const float noise = ground::ValueNoise(point / softening.fringeNoiseWavelength, softening.fringeNoiseSeed);
	const float fringe = 4.0f * term * (1.0f - term);
	return std::clamp(term + softening.fringeNoiseAmplitude * noise * fringe, 0.0f, 1.0f);
}

float habitat::TypeTerm(std::span<const ground::SampleMaterial> materials, std::span<const float> growth)
{
	float term = 0.0f;
	for (const auto& material : materials)
	{
		if (material.index < growth.size())
		{
			term += growth[material.index] * material.weight;
		}
	}
	return std::clamp(term, 0.0f, 1.0f);
}

float habitat::TypeTermAt(const ground::GroundSources& sources, std::span<const float> growth, glm::vec2 readPoint)
{
	const auto sample = ground::HeaviestOf(ground::MaterialsAt(sources, readPoint), {});
	return TypeTerm(std::span(sample.materials).first(sample.count), growth);
}

float habitat::SoftenedTypeTerm(const ground::GroundSources& sources, std::span<const float> growth,
                                const MaterialSoftening& softening, glm::vec2 point)
{
	const auto read = SoftenedReadPoint(softening, point);
	const auto term = [&sources, growth](glm::vec2 at) { return TypeTermAt(sources, growth, at); };
	const float softened = FringeNoise(softening, FringeBlur(term, read, softening.fringeBlur), point);
	if (!(softening.fringeCap > 0.0f) || !(softened > 0.0f))
	{
		return softened;
	}
	return softened * FringeCapFactor(term, point, softening.fringeCap);
}

float habitat::RangeFactor(const EasedRange& range, float value)
{
	const float rise = range.min.has_value() ? SmoothStep(*range.min, *range.min + range.ease, value) : 1.0f;
	const float fall = range.max.has_value() ? 1.0f - SmoothStep(*range.max - range.ease, *range.max, value) : 1.0f;
	return rise * fall;
}

float habitat::AltitudeFactor(const EasedRange& range, float height)
{
	const float above = std::max(height, ground::k_DrawnSeaLevel);
	if (range.min.has_value() && !(*range.min > ground::k_DrawnSeaLevel))
	{
		return RangeFactor({.min = std::nullopt, .max = range.max, .ease = range.ease}, above);
	}
	return RangeFactor(range, above);
}

float habitat::ShoreFactor(float shore, float ramp)
{
	if (!(shore > 0.0f))
	{
		return 0.0f;
	}
	return ramp > 0.0f ? SmoothStep(0.0f, ramp, shore) : 1.0f;
}

float habitat::PatchNoise(const Patches& patches, uint32_t kindSeed, glm::vec2 point)
{
	if (!(patches.wavelength > 0.0f))
	{
		return 1.0f;
	}
	return 0.5f + 0.5f * ground::ValueNoise(point / patches.wavelength, kindSeed ^ k_PatchStream);
}

float habitat::PatchFactorOf(const Patches& patches, float noise)
{
	if (patches.coverage >= 1.0f)
	{
		return 1.0f;
	}
	if (!(patches.coverage > 0.0f))
	{
		return 0.0f;
	}
	const float threshold = 1.0f - patches.coverage;
	const float half = std::max(patches.softness, 0.0f) * 0.5f;
	return SmoothStep(threshold - half, threshold + half, noise);
}

float habitat::PatchFactor(const Patches& patches, uint32_t kindSeed, glm::vec2 point)
{
	if (!(patches.wavelength > 0.0f) || patches.coverage >= 1.0f)
	{
		return 1.0f;
	}
	return PatchFactorOf(patches, PatchNoise(patches, kindSeed, point));
}

habitat::HabitatTerms habitat::HabitatAt(const ground::GroundSources& sources, const Habitat& habitat, glm::vec2 point)
{
	HabitatTerms terms;
	const float height = ground::HeightAt(sources, point);
	const float shore = ground::ShoreAt(sources, point);
	const auto normal = ground::NormalAt(sources, point);
	const float slope = std::acos(std::clamp(normal.y, -1.0f, 1.0f)) * (180.0f / std::numbers::pi_v<float>);
	terms.altitude = AltitudeFactor(habitat.altitude, height);
	terms.slope = RangeFactor(habitat.slope, slope);
	terms.shore = ShoreFactor(shore, habitat.shoreRamp);
	terms.patches = PatchFactor(habitat.patches, habitat.kindSeed, point);
	terms.water = !(shore > 0.0f);
	if (terms.water)
	{
		return terms;
	}
	terms.type = SoftenedTypeTerm(sources, habitat.growth, habitat.softening, point);
	terms.h = std::clamp(terms.type * terms.altitude * terms.slope * terms.shore * terms.patches, 0.0f, 1.0f);
	return terms;
}
