/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include <glm/vec2.hpp>

#include "ModNatureGround.h"

/// How well a kind of the mods' nature grows at a point, from 0 to 1, from the ground
/// under it (mod_nature::ground): h = the type term (the materials' weights read through the material softening, times
/// the kind's growth on each) x the altitude range x the slope range x the shore factor x the kind's patches. Each factor
/// is its own function. Only the type term is softened; the height, slope and shore are read at the point itself, and
/// the sea and the shore come from the coast fade alone (the shore factor; nothing grows where it is 0): the drawn land
/// is flattened to the sea over whole cells whose corners are at altitude 3 or less, so a cut on the height would follow
/// the cells' staircase, while the coast fade is the drawn water's own edge. Pure over the ground's
/// sources: no service is read, no camera, no distance. Mods only: nothing of the game reads it
namespace openblack::mod_nature::habitat
{

/// The ground words a material's class may name (k_ModSdkGroundWords, by index)
inline constexpr size_t k_GroundWords = 8;

/// A kind's growth on each ground word, from 0 to 1 (`grows_on = { grass = 1, soil = 0.5 }`)
using GrowsOnGround = std::array<float, k_GroundWords>;

/// The id a kind's fields are seeded by, from its name: the 32-bit FNV-1a of its bytes, the same on every machine
[[nodiscard]] uint32_t KindSeed(std::string_view kindId);

/// 0 below e0, 1 above e1, 3t^2 - 2t^3 of t = (v - e0) / (e1 - e0) between; a step at e0 (1 from e0 on) when e1 <= e0
[[nodiscard]] float SmoothStep(float e0, float e1, float v);

/// The most all of a softening's warp layers together move a read, metres: each layer's amplitude is cut to what the
/// layers before it left of this (and to ground::k_MostWarp)
inline constexpr float k_MostTotalWarp = 12.0f;

/// One layer of the material read's warp: a smooth field of the world coordinates moving the read by at most
/// `amplitude` metres (capped at ground::k_MostWarp and by k_MostTotalWarp), changing over about `wavelength` metres,
/// one field per seed (ground::WarpedPoint)
struct WarpLayer
{
	float amplitude {0.0f};
	float wavelength {8.0f};
	uint32_t seed {0};
};

/// How the land's own material edge (its 10 m cells' staircase, with long straight cuts) is softened before a kind reads
/// it. Every part is a parameter; none is fixed in the code:
/// - `warps`: the read point is moved by each layer in turn, each layer's field read at the point the layers before it
///   left, so each layer moves it by at most its own amplitude and all of them by at most their sum. The default is one
///   layer of 2 m over 8 m, seed 0;
/// - `fringeBlur`: the type term is the mean of the type term at the 19 points of k_FringeStencil scaled by this radius
///   (metres) around the read point; 0 reads the read point alone (the default);
/// - `fringeNoise*`: the blurred term t is moved by amplitude x noise x 4t(1 - t), the noise being ground::ValueNoise
///   of the point itself over `fringeNoiseWavelength` metres with `fringeNoiseSeed`, then clamped to 0 to 1: only the
///   fringe moves (a term of 0 or 1 never does) and by at most the amplitude; 0 leaves the term as it is (the default);
/// - `fringeCap`: the softened term fades out from k_FringeCapEase short of this many metres to none at it, by the
///   distance to the nearest point the kind is drawn at by the land itself (its unsoftened type term above k_DrawnTerm,
///   DrawnDistance): so a softened edge never strays further than this from the painted ground; 0 off (the default)
struct MaterialSoftening
{
	std::vector<WarpLayer> warps {WarpLayer {.amplitude = 2.0f, .wavelength = 8.0f, .seed = 0}};
	float fringeBlur {0.0f};
	float fringeNoiseAmplitude {0.0f};
	float fringeNoiseWavelength {8.0f};
	uint32_t fringeNoiseSeed {0};
	float fringeCap {0.0f};
};

/// The type term above which the land itself draws a kind's ground (the painted ground's edge, for the fringe cap)
inline constexpr float k_DrawnTerm = 0.5f;
/// How far short of the fringe cap the softened term starts to fade, metres
inline constexpr float k_FringeCapEase = 3.0f;
/// The spacing of DrawnDistance's search, metres: rings this far apart, their points this far apart along them
inline constexpr float k_DrawnSearchStep = 1.0f;

/// The distance from `at` to the nearest point where a term is above k_DrawnTerm: 0 where it is above it at `at`; else
/// the radius of the first of the rings about `at`, k_DrawnSearchStep apart, that holds such a point among its points
/// (k_DrawnSearchStep apart along it, at least six, the first at an angle of half a radian a metre of the radius); past
/// `most`, `most` and a step. So it is within a step of the true distance for any drawn patch a step wide
template <typename Term>
[[nodiscard]] float DrawnDistance(const Term& term, glm::vec2 at, float most)
{
	if (term(at) > k_DrawnTerm)
	{
		return 0.0f;
	}
	const int rings = static_cast<int>(std::ceil(most / k_DrawnSearchStep));
	for (int ring = 1; ring <= rings; ++ring)
	{
		const float radius = static_cast<float>(ring) * k_DrawnSearchStep;
		const int points = std::max(6, static_cast<int>(std::ceil(6.2831853f * radius / k_DrawnSearchStep)));
		const float start = 0.5f * radius;
		for (int i = 0; i < points; ++i)
		{
			const float angle = start + (6.2831853f * static_cast<float>(i) / static_cast<float>(points));
			if (term(at + (glm::vec2(std::cos(angle), std::sin(angle)) * radius)) > k_DrawnTerm)
			{
				return radius;
			}
		}
	}
	return most + k_DrawnSearchStep;
}

/// The fringe cap's factor at a point, from the term the land draws: 1 within k_FringeCapEase short of the cap of the
/// drawn ground, easing (SmoothStep) to 0 at the cap and beyond; 1 with no cap
template <typename Term>
[[nodiscard]] float FringeCapFactor(const Term& term, glm::vec2 at, float cap)
{
	if (!(cap > 0.0f))
	{
		return 1.0f;
	}
	const float from = std::max(cap - k_FringeCapEase, 0.0f);
	const float d = DrawnDistance(term, at, cap);
	if (!(d > from))
	{
		return 1.0f;
	}
	if (!(d < cap))
	{
		return 0.0f;
	}
	const float t = (d - from) / (cap - from);
	return 1.0f - (t * t * (3.0f - 2.0f * t));
}

/// The fringe blur's points as offsets of a unit radius, all equally weighed: the centre, six at half the radius every
/// 60 degrees from the x axis, twelve at the radius every 30 degrees from 15 degrees. Each has its opposite, and none
/// but the centre lies on the z axis
inline constexpr std::array<std::array<float, 2>, 19> k_FringeStencil = {{
    {0.0f, 0.0f},
    {0.5f, 0.0f},
    {0.25f, 0.4330127f},
    {-0.25f, 0.4330127f},
    {-0.5f, 0.0f},
    {-0.25f, -0.4330127f},
    {0.25f, -0.4330127f},
    {0.9659258f, 0.2588190f},
    {0.7071068f, 0.7071068f},
    {0.2588190f, 0.9659258f},
    {-0.2588190f, 0.9659258f},
    {-0.7071068f, 0.7071068f},
    {-0.9659258f, 0.2588190f},
    {-0.9659258f, -0.2588190f},
    {-0.7071068f, -0.7071068f},
    {-0.2588190f, -0.9659258f},
    {0.2588190f, -0.9659258f},
    {0.7071068f, -0.7071068f},
    {0.9659258f, -0.2588190f},
}};

/// The point the materials are read at for `point`: moved by each warp layer in turn
[[nodiscard]] glm::vec2 SoftenedReadPoint(const MaterialSoftening& softening, glm::vec2 point);

/// The fringe blur of any term: its mean over k_FringeStencil scaled by `radius` around `at`, summed in the stencil's
/// order; the term at `at` alone when the radius is not above 0
template <typename Term>
[[nodiscard]] float FringeBlur(const Term& term, glm::vec2 at, float radius)
{
	if (!(radius > 0.0f))
	{
		return term(at);
	}
	float sum = 0.0f;
	for (const auto& offset : k_FringeStencil)
	{
		sum += term(at + glm::vec2(offset[0], offset[1]) * radius);
	}
	return sum / static_cast<float>(k_FringeStencil.size());
}

/// The fringe noise on a blurred term (MaterialSoftening's fringeNoise*), at the point itself
[[nodiscard]] float FringeNoise(const MaterialSoftening& softening, float term, glm::vec2 point);

/// The type term of a sample's materials: the sum of each material's weight times the kind's growth on it (0 for an
/// index past `growth`), clamped to 0 to 1
[[nodiscard]] float TypeTerm(std::span<const ground::SampleMaterial> materials, std::span<const float> growth);

/// The type term of the materials drawn at a read point, kept as a sample keeps them (ground::HeaviestOf)
[[nodiscard]] float TypeTermAt(const ground::GroundSources& sources, std::span<const float> growth, glm::vec2 readPoint);

/// The softened type term at a point: the type term at the softened read point, fringe blurred, fringe noised, then
/// faded by the fringe cap. The sources' own warp is not used: the softening's warps take its place
[[nodiscard]] float SoftenedTypeTerm(const ground::GroundSources& sources, std::span<const float> growth,
                                     const MaterialSoftening& softening, glm::vec2 point);

/// A range of a value with eased ends: 1 inside [min, max], easing in over `ease` above the min and out over `ease`
/// below the max (SmoothStep), 0 outside; an end left empty is open
struct EasedRange
{
	std::optional<float> min;
	std::optional<float> max;
	float ease {0.0f};
};
[[nodiscard]] float RangeFactor(const EasedRange& range, float value);

/// The altitude factor of the drawn height above the sea, for bands above the shore (rushes from the sea up to 6 m,
/// grass from 1 m): the range of the height, read as the sea where the land is drawn at or below it (the cells
/// flattened to the sea). A band whose min is at or below the sea has no rise: the shore factor is its low edge, so it
/// reads 1 over the flattened cells and never cuts along them; a band from above the sea eases in from its min as the
/// drawn height rises, which is continuous across the cells
[[nodiscard]] float AltitudeFactor(const EasedRange& range, float height);

/// The shore factor of the coast fade (ground::ShoreAt, 0 the sea seen through, 1 none): 0 where it is 0; easing in
/// from 0 to 1 over the fade's first `ramp` (SmoothStep), or 1 at once when the ramp is not above 0
[[nodiscard]] float ShoreFactor(float shore, float ramp);

/// A kind's patches: a smooth noise field of the world coordinates (ground::ValueNoise over `wavelength` metres, taken to
/// 0 to 1, seeded by the kind) keeping `coverage` of it, the field's top share, with a soft edge `softness` wide across
/// the threshold 1 - coverage. Off (1 everywhere) with no wavelength or a coverage of 1 or more; 0 everywhere with no
/// coverage
struct Patches
{
	float wavelength {0.0f};
	float coverage {1.0f};
	float softness {0.2f};
};
/// The patch field from 0 to 1 at a point for a kind; the patches' own stream of the kind's seed
[[nodiscard]] float PatchNoise(const Patches& patches, uint32_t kindSeed, glm::vec2 point);
/// The patch factor for a value of the field
[[nodiscard]] float PatchFactorOf(const Patches& patches, float noise);
[[nodiscard]] float PatchFactor(const Patches& patches, uint32_t kindSeed, glm::vec2 point);

/// A kind's habitat, made once at its declaration for a land
struct Habitat
{
	/// the growth on each of the land's materials, by its index
	std::vector<float> growth;
	MaterialSoftening softening;
	/// metres above the drawn sea (AltitudeFactor); open by default: the shore factor alone is the water's edge
	EasedRange altitude {.min = std::nullopt, .max = std::nullopt, .ease = 1.0f};
	/// degrees from the vertical
	EasedRange slope {.min = std::nullopt, .max = 40.0f, .ease = 5.0f};
	float shoreRamp {1.0f};
	Patches patches;
	uint32_t kindSeed {0};
};

/// Every factor at a point and their product h, clamped to 0 to 1
struct HabitatTerms
{
	float type {0.0f};
	float altitude {0.0f};
	float slope {0.0f};
	float shore {0.0f};
	float patches {0.0f};
	float h {0.0f};
	/// The point is on the sea (the coast fade at 0, also where there is no land): h is 0 there whatever the
	/// kind's ranges, and the type term is not read (0)
	bool water {false};
};
[[nodiscard]] HabitatTerms HabitatAt(const ground::GroundSources& sources, const Habitat& habitat, glm::vec2 point);

} // namespace openblack::mod_nature::habitat
