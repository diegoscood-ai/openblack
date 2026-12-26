/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// How well a kind of the mods' nature grows at a point (mod_nature::habitat): each factor on its own with its values
// worked by hand; the material softening (the defaults are the ground's single warp, each warp layer's bound, the
// fringe blur against its stencil worked by hand and against a brute-force sum, the fringe noise's bound); h as the
// product of the factors; and nothing grown on the sea whatever the kind asks for.

#include <cmath>
#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <array>
#include <numbers>
#include <span>
#include <vector>

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include "ModNatureGround.h"
#include "ModNatureHabitat.h"
#include "support/SyntheticGround.h"

using namespace openblack;
namespace ground = openblack::mod_nature::ground;
namespace habitat = openblack::mod_nature::habitat;
namespace synthetic = openblack::test::synthetic_ground;

namespace
{
/// Points spread over a land of two blocks a side (320 m), the same every run
std::vector<glm::vec2> SpreadPoints(size_t count)
{
	std::vector<glm::vec2> points;
	for (size_t i = 0; i < count; ++i)
	{
		const auto f = static_cast<float>(i);
		points.emplace_back(std::fmod(f * 37.71f + 3.3f, 300.0f) + 10.0f, std::fmod(f * 91.37f + 7.1f, 300.0f) + 10.0f);
	}
	return points;
}

/// A growth for the ten materials of the varied land
std::vector<float> TenGrowths()
{
	return {1.0f, 0.0f, 0.5f, 0.25f, 1.0f, 0.0f, 0.75f, 0.1f, 1.0f, 0.3f};
}

/// The type term of a ground sample, as the kind reads it
float TypeTermOf(const ground::GroundSample& sample, std::span<const float> growth)
{
	return habitat::TypeTerm(std::span(sample.materials).first(sample.count), growth);
}
} // namespace

// SmoothStep: t = 0.5 -> 0.25 x 2 = 0.5; t = 0.25 -> 0.0625 x 2.5 = 0.15625; t = 0.75 -> 0.5625 x 1.5 = 0.84375; a step
// when the edges meet
TEST(ModNatureHabitat, SmoothStepByHand)
{
	EXPECT_FLOAT_EQ(habitat::SmoothStep(0.0f, 1.0f, 0.5f), 0.5f);
	EXPECT_FLOAT_EQ(habitat::SmoothStep(0.0f, 1.0f, 0.25f), 0.15625f);
	EXPECT_FLOAT_EQ(habitat::SmoothStep(2.0f, 4.0f, 3.5f), 0.84375f);
	EXPECT_EQ(habitat::SmoothStep(0.0f, 1.0f, -3.0f), 0.0f);
	EXPECT_EQ(habitat::SmoothStep(0.0f, 1.0f, 7.0f), 1.0f);
	EXPECT_EQ(habitat::SmoothStep(2.0f, 2.0f, 1.9f), 0.0f);
	EXPECT_EQ(habitat::SmoothStep(2.0f, 2.0f, 2.0f), 1.0f);
}

// FNV-1a 32: "" is the offset basis 0x811C9DC5; "a": (0x811C9DC5 ^ 0x61) x 0x01000193 = 0xE40C292C
TEST(ModNatureHabitat, KindSeedIsFnv1a)
{
	EXPECT_EQ(habitat::KindSeed(""), 0x811C9DC5u);
	EXPECT_EQ(habitat::KindSeed("a"), 0xE40C292Cu);
	EXPECT_NE(habitat::KindSeed("grass"), habitat::KindSeed("grass2"));
}

// The type term: 0.75 of material 2 (growth 1) and 0.25 of 5 (growth 0.4) = 0.75 + 0.1 = 0.85; a material past the
// growths grows nothing; the sum is clamped to 1
TEST(ModNatureHabitat, TypeTermByHand)
{
	std::vector<float> growth(6, 0.0f);
	growth[2] = 1.0f;
	growth[5] = 0.4f;
	const std::array<ground::SampleMaterial, 2> two {{{.index = 2, .weight = 0.75f}, {.index = 5, .weight = 0.25f}}};
	EXPECT_NEAR(habitat::TypeTerm(two, growth), 0.85f, 1e-6f);
	const std::array<ground::SampleMaterial, 2> past {{{.index = 9, .weight = 0.5f}, {.index = 2, .weight = 0.5f}}};
	EXPECT_FLOAT_EQ(habitat::TypeTerm(past, growth), 0.5f);
	const std::vector<float> over {2.0f, 2.0f};
	const std::array<ground::SampleMaterial, 2> both {{{.index = 0, .weight = 0.6f}, {.index = 1, .weight = 0.4f}}};
	EXPECT_EQ(habitat::TypeTerm(both, over), 1.0f);
	EXPECT_EQ(habitat::TypeTerm({}, growth), 0.0f);
}

// The altitude range by default (from the sea, eased over 1 m): 0.5 m -> 0.5, 0.25 m -> 0.15625, 3 m -> 1, at or below
// the sea 0; with a top of 10 m eased over 2 m: 9 m -> 1 - 0.5, 9.5 m -> 1 - 0.84375 = 0.15625, 10 m on 0.
// The slope range by default (up to 40 degrees, eased over 5): 30 -> 1, 37.5 -> 0.5, 36.25 -> 1 - 0.15625 = 0.84375,
// 40 on 0. An open range is 1 everywhere
TEST(ModNatureHabitat, AltitudeAndSlopeRangesByHand)
{
	const habitat::Habitat defaults;
	const habitat::EasedRange rise {.min = 0.0f, .max = std::nullopt, .ease = 1.0f};
	EXPECT_FLOAT_EQ(habitat::RangeFactor(rise, 0.5f), 0.5f);
	EXPECT_FLOAT_EQ(habitat::RangeFactor(rise, 0.25f), 0.15625f);
	EXPECT_EQ(habitat::RangeFactor(rise, 3.0f), 1.0f);
	EXPECT_EQ(habitat::RangeFactor(rise, 0.0f), 0.0f);
	EXPECT_EQ(habitat::RangeFactor(rise, -2.0f), 0.0f);
	const habitat::EasedRange band {.min = 0.0f, .max = 10.0f, .ease = 2.0f};
	EXPECT_FLOAT_EQ(habitat::RangeFactor(band, 9.0f), 0.5f);
	EXPECT_FLOAT_EQ(habitat::RangeFactor(band, 9.5f), 0.15625f);
	EXPECT_EQ(habitat::RangeFactor(band, 10.0f), 0.0f);
	EXPECT_EQ(habitat::RangeFactor(band, 5.0f), 1.0f);

	EXPECT_EQ(habitat::RangeFactor(defaults.slope, 0.0f), 1.0f);
	EXPECT_EQ(habitat::RangeFactor(defaults.slope, 30.0f), 1.0f);
	EXPECT_FLOAT_EQ(habitat::RangeFactor(defaults.slope, 37.5f), 0.5f);
	EXPECT_FLOAT_EQ(habitat::RangeFactor(defaults.slope, 36.25f), 0.84375f);
	EXPECT_EQ(habitat::RangeFactor(defaults.slope, 40.0f), 0.0f);
	EXPECT_EQ(habitat::RangeFactor(defaults.slope, 60.0f), 0.0f);

	EXPECT_EQ(habitat::RangeFactor({}, -1.0e6f), 1.0f);
	EXPECT_EQ(habitat::RangeFactor({}, 1.0e6f), 1.0f);
}

// The altitude factor reads the drawn height, the cells flattened to the sea (at or below it) read as the sea. Open by
// default: 1 everywhere, the shore alone being the water's edge. Rushes from the sea to 6 m eased over 1 m: no rise,
// 1 at and below the sea, 5.5 m -> 1 - 0.5, 6 m on 0. Grass from 1 m eased over 1 m: 1.5 m -> 0.5, 1.25 m -> 0.15625,
// at or below the sea 0, 2 m on 1
TEST(ModNatureHabitat, AltitudeFactorByHand)
{
	const habitat::Habitat defaults;
	for (const float height : {-2.0f, 0.0f, 0.5f, 3.0f, 500.0f})
	{
		EXPECT_EQ(habitat::AltitudeFactor(defaults.altitude, height), 1.0f) << height;
	}
	const habitat::EasedRange rushes {.min = 0.0f, .max = 6.0f, .ease = 1.0f};
	EXPECT_EQ(habitat::AltitudeFactor(rushes, 0.0f), 1.0f);
	EXPECT_EQ(habitat::AltitudeFactor(rushes, -1.0f), 1.0f);
	EXPECT_EQ(habitat::AltitudeFactor(rushes, 0.01f), 1.0f);
	EXPECT_FLOAT_EQ(habitat::AltitudeFactor(rushes, 5.5f), 0.5f);
	EXPECT_EQ(habitat::AltitudeFactor(rushes, 6.0f), 0.0f);
	const habitat::EasedRange grass {.min = 1.0f, .max = std::nullopt, .ease = 1.0f};
	EXPECT_FLOAT_EQ(habitat::AltitudeFactor(grass, 1.5f), 0.5f);
	EXPECT_FLOAT_EQ(habitat::AltitudeFactor(grass, 1.25f), 0.15625f);
	EXPECT_EQ(habitat::AltitudeFactor(grass, 0.0f), 0.0f);
	EXPECT_EQ(habitat::AltitudeFactor(grass, -3.0f), 0.0f);
	EXPECT_EQ(habitat::AltitudeFactor(grass, 2.0f), 1.0f);
}

// The shore factor: 0 at a coast fade of 0 whatever the ramp; over a ramp of 1: 0.5 -> 0.5, 0.25 -> 0.15625, 1 -> 1;
// over a ramp of 0.5: 0.25 -> 0.5; with no ramp any fade above 0 is 1
TEST(ModNatureHabitat, ShoreFactorByHand)
{
	EXPECT_EQ(habitat::ShoreFactor(0.0f, 1.0f), 0.0f);
	EXPECT_EQ(habitat::ShoreFactor(0.0f, 0.0f), 0.0f);
	EXPECT_FLOAT_EQ(habitat::ShoreFactor(0.5f, 1.0f), 0.5f);
	EXPECT_FLOAT_EQ(habitat::ShoreFactor(0.25f, 1.0f), 0.15625f);
	EXPECT_EQ(habitat::ShoreFactor(1.0f, 1.0f), 1.0f);
	EXPECT_FLOAT_EQ(habitat::ShoreFactor(0.25f, 0.5f), 0.5f);
	EXPECT_EQ(habitat::ShoreFactor(0.01f, 0.0f), 1.0f);
}

// The patches: a coverage of 0.5 with a softness of 0.2 eases from a field value of 0.4 to 0.6: 0.5 -> 0.5,
// 0.55 -> SmoothStep at t = 0.75 = 0.84375, 0.4 and below 0, 0.6 and above 1. Off with no wavelength or a coverage of 1
// (1 everywhere); none with a coverage of 0. The field is the ground's value noise of the kind's seed, the same for the
// same kind and different for another
TEST(ModNatureHabitat, PatchesByHand)
{
	const habitat::Patches half {.wavelength = 12.0f, .coverage = 0.5f, .softness = 0.2f};
	// the edges 0.4 and 0.6 are float sums, a few units of the last place off: compared within 1e-6
	EXPECT_NEAR(habitat::PatchFactorOf(half, 0.5f), 0.5f, 1e-6f);
	EXPECT_NEAR(habitat::PatchFactorOf(half, 0.55f), 0.84375f, 1e-6f);
	EXPECT_EQ(habitat::PatchFactorOf(half, 0.4f), 0.0f);
	EXPECT_EQ(habitat::PatchFactorOf(half, 0.2f), 0.0f);
	EXPECT_EQ(habitat::PatchFactorOf(half, 0.6f), 1.0f);
	EXPECT_EQ(habitat::PatchFactorOf({.wavelength = 12.0f, .coverage = 0.0f}, 0.99f), 0.0f);

	const auto points = SpreadPoints(200);
	size_t differ = 0;
	for (const auto& p : points)
	{
		EXPECT_EQ(habitat::PatchFactor({}, 7, p), 1.0f);
		EXPECT_EQ(habitat::PatchFactor({.wavelength = 12.0f, .coverage = 1.0f}, 7, p), 1.0f);
		const float noise = habitat::PatchNoise(half, 7, p);
		EXPECT_GE(noise, 0.0f);
		EXPECT_LE(noise, 1.0f);
		EXPECT_EQ(habitat::PatchFactor(half, 7, p), habitat::PatchFactorOf(half, noise));
		EXPECT_EQ(habitat::PatchFactor(half, 7, p), habitat::PatchFactor(half, 7, p));
		differ += habitat::PatchNoise(half, 8, p) != noise ? 1 : 0;
	}
	EXPECT_GT(differ, 150u);
}

// The default softening is the ground's single warp of today, 2 m over 8 m with seed 0, and nothing else: the read
// point is ground::WarpedPoint's, and the type term is the one of ground::SampleAt's materials with that warp, bit for
// bit
TEST(ModNatureHabitat, DefaultSofteningIsTodaysSingleWarp)
{
	const habitat::MaterialSoftening defaults;
	ASSERT_EQ(defaults.warps.size(), 1u);
	EXPECT_EQ(defaults.warps[0].amplitude, 2.0f);
	EXPECT_EQ(defaults.warps[0].wavelength, 8.0f);
	EXPECT_EQ(defaults.warps[0].seed, 0u);
	EXPECT_EQ(defaults.fringeBlur, 0.0f);
	EXPECT_EQ(defaults.fringeNoiseAmplitude, 0.0f);

	const ground::Warp today {.amplitude = 2.0f, .wavelength = 8.0f, .seed = 0};
	auto land = synthetic::VariedLand(5);
	land->warp = today;
	const auto sources = land->Sources();
	const auto growth = TenGrowths();
	size_t moved = 0;
	for (const auto& p : SpreadPoints(400))
	{
		const auto read = habitat::SoftenedReadPoint(defaults, p);
		EXPECT_EQ(read, ground::WarpedPoint(today, p));
		moved += read != p ? 1 : 0;
		EXPECT_EQ(habitat::SoftenedTypeTerm(sources, growth, defaults, p), TypeTermOf(ground::SampleAt(sources, p), growth));
	}
	EXPECT_GT(moved, 390u);
}

// Each warp layer moves the read by at most its own amplitude (capped at ground::k_MostWarp), read at the point the
// layers before it left, so all of them by at most their sum (1.5 + 2 + 5 = 8.5 m, within k_MostTotalWarp); no layer,
// or a layer of no amplitude, leaves it
TEST(ModNatureHabitat, EachWarpLayerMovesAtMostItsAmplitude)
{
	habitat::MaterialSoftening softening;
	softening.warps = {{.amplitude = 1.5f, .wavelength = 6.0f, .seed = 1},
	                   {.amplitude = 2.0f, .wavelength = 13.0f, .seed = 2},
	                   {.amplitude = 5.0f, .wavelength = 4.0f, .seed = 3}};
	const std::array<float, 3> bounds {1.5f, 2.0f, 5.0f};
	std::array<float, 3> longest {};
	for (const auto& p : SpreadPoints(2000))
	{
		glm::vec2 read = p;
		for (size_t l = 0; l < softening.warps.size(); ++l)
		{
			const auto& layer = softening.warps[l];
			const auto next =
			    ground::WarpedPoint({.amplitude = layer.amplitude, .wavelength = layer.wavelength, .seed = layer.seed}, read);
			longest.at(l) = std::max(longest.at(l), glm::distance(next, read));
			read = next;
		}
		EXPECT_EQ(habitat::SoftenedReadPoint(softening, p), read);
		EXPECT_LE(glm::distance(read, p), 8.5f + 1e-4f);
	}
	for (size_t l = 0; l < bounds.size(); ++l)
	{
		EXPECT_LE(longest.at(l), bounds.at(l) + 1e-4f) << "layer " << l;
		EXPECT_GT(longest.at(l), 0.25f * bounds.at(l)) << "layer " << l;
	}
	const glm::vec2 p(123.4f, 56.7f);
	EXPECT_EQ(habitat::SoftenedReadPoint({.warps = {}}, p), p);
	EXPECT_EQ(habitat::SoftenedReadPoint({.warps = {{.amplitude = 0.0f, .wavelength = 8.0f, .seed = 9}}}, p), p);
}

// The stencil: 19 points, each with its exact opposite, at 0, 0.5 or 1 of the radius, none on the z axis but the centre
TEST(ModNatureHabitat, FringeStencilIsSymmetric)
{
	std::array<size_t, 3> at {};
	for (const auto& o : habitat::k_FringeStencil)
	{
		const auto opposite =
		    std::ranges::find_if(habitat::k_FringeStencil, [&o](const auto& q) { return q[0] == -o[0] && q[1] == -o[1]; });
		EXPECT_NE(opposite, habitat::k_FringeStencil.end());
		const float r = std::hypot(o[0], o[1]);
		if (r == 0.0f)
		{
			++at.at(0);
			continue;
		}
		EXPECT_NE(o[0], 0.0f);
		if (std::abs(r - 0.5f) < 1e-6f)
		{
			++at.at(1);
		}
		else
		{
			EXPECT_NEAR(r, 1.0f, 1e-6f);
			++at.at(2);
		}
	}
	EXPECT_EQ(at.at(0), 1u);
	EXPECT_EQ(at.at(1), 6u);
	EXPECT_EQ(at.at(2), 12u);
}

// The fringe blur of a step (1 for x < 0, else 0) with a radius of 2 m, by hand: on the step's line, the offsets with
// x below 0 are three of the six at half the radius (120, 180, 240 degrees) and six of the twelve (105 to 255), the
// centre itself not: 9 / 19. At x = -1.5 only the two at 15 and 345 degrees reach past the line (x 1.93 > 1.5; the
// one at 45 reaches 1.41): 17 / 19. Beyond the radius all or none. No radius: the term at the point
TEST(ModNatureHabitat, FringeBlurOfAStepByHand)
{
	const auto step = [](glm::vec2 v) { return v.x < 0.0f ? 1.0f : 0.0f; };
	EXPECT_EQ(habitat::FringeBlur(step, {0.0f, 5.0f}, 2.0f), 9.0f / 19.0f);
	EXPECT_EQ(habitat::FringeBlur(step, {-1.5f, 5.0f}, 2.0f), 17.0f / 19.0f);
	EXPECT_EQ(habitat::FringeBlur(step, {-2.5f, 5.0f}, 2.0f), 1.0f);
	EXPECT_EQ(habitat::FringeBlur(step, {2.5f, 5.0f}, 2.0f), 0.0f);
	EXPECT_EQ(habitat::FringeBlur(step, {-0.1f, 5.0f}, 0.0f), 1.0f);
	EXPECT_EQ(habitat::FringeBlur(step, {0.0f, 5.0f}, 0.0f), 0.0f);
}

// On a land, the blurred type term is the mean of the type term of the ground's own samples (no warp) at the stencil's
// 19 points, their offsets worked again here from their angles (centre; 0.5 every 60 degrees from 0; 1 every 30 from
// 15): the same to float rounding of the offsets (below 1e-6 m, the term moving at most 1.6 a metre)
TEST(ModNatureHabitat, FringeBlurOnTheGroundIsTheStencilSum)
{
	auto land = synthetic::VariedLand(9);
	const auto sources = land->Sources();
	const auto growth = TenGrowths();
	const habitat::MaterialSoftening softening {.warps = {}, .fringeBlur = 3.0f};
	std::vector<glm::vec2> offsets {{0.0f, 0.0f}};
	for (int k = 0; k < 6; ++k)
	{
		const double a = k * 60.0 * std::numbers::pi / 180.0;
		offsets.emplace_back(static_cast<float>(0.5 * std::cos(a)), static_cast<float>(0.5 * std::sin(a)));
	}
	for (int k = 0; k < 12; ++k)
	{
		const double a = (15.0 + k * 30.0) * std::numbers::pi / 180.0;
		offsets.emplace_back(static_cast<float>(std::cos(a)), static_cast<float>(std::sin(a)));
	}
	float widest = 0.0f;
	for (const auto& p : SpreadPoints(300))
	{
		float sum = 0.0f;
		for (const auto& o : offsets)
		{
			sum += TypeTermOf(ground::SampleAt(sources, p + o * 3.0f), growth);
		}
		const float brute = sum / 19.0f;
		const float blurred = habitat::SoftenedTypeTerm(sources, growth, softening, p);
		EXPECT_NEAR(blurred, brute, 2e-5f) << p.x << ", " << p.y;
		widest = std::max(widest, std::abs(blurred - TypeTermOf(ground::SampleAt(sources, p), growth)));
	}
	// the blur does move the term somewhere
	EXPECT_GT(widest, 0.01f);
}

// The fringe noise moves a term t by at most the amplitude x 4t(1 - t): never a term of 0 or 1, at most the amplitude
// at 0.5; no amplitude leaves it
TEST(ModNatureHabitat, FringeNoiseMovesOnlyTheFringeAndAtMostItsAmplitude)
{
	const habitat::MaterialSoftening softening {
	    .warps = {}, .fringeBlur = 0.0f, .fringeNoiseAmplitude = 0.3f, .fringeNoiseWavelength = 5.0f, .fringeNoiseSeed = 4};
	float most = 0.0f;
	for (const auto& p : SpreadPoints(500))
	{
		EXPECT_EQ(habitat::FringeNoise(softening, 0.0f, p), 0.0f);
		EXPECT_EQ(habitat::FringeNoise(softening, 1.0f, p), 1.0f);
		for (const float t : {0.1f, 0.5f, 0.8f})
		{
			const float moved = habitat::FringeNoise(softening, t, p);
			EXPECT_LE(std::abs(moved - t), 0.3f * 4.0f * t * (1.0f - t) + 1e-6f);
			if (t == 0.5f)
			{
				most = std::max(most, std::abs(moved - t));
			}
		}
		EXPECT_EQ(habitat::FringeNoise({}, 0.37f, p), 0.37f);
	}
	EXPECT_GT(most, 0.1f);
}

// h is the product of the factors, each read where its definition says: the type term softened, the height, slope and
// shore at the point itself, the patches of the kind's seed
TEST(ModNatureHabitat, HabitatIsTheProductOfItsFactors)
{
	auto land = synthetic::VariedLand(3);
	const auto sources = land->Sources();
	const habitat::Habitat kind {
	    .growth = TenGrowths(),
	    .softening = {.warps = {{.amplitude = 1.0f, .wavelength = 9.0f, .seed = 2}}, .fringeBlur = 1.5f},
	    .altitude = {.min = 0.0f, .max = 42.0f, .ease = 6.0f},
	    .slope = {.min = std::nullopt, .max = 25.0f, .ease = 10.0f},
	    .shoreRamp = 1.0f,
	    .patches = {.wavelength = 20.0f, .coverage = 0.7f, .softness = 0.3f},
	    .kindSeed = habitat::KindSeed("grass"),
	};
	size_t between = 0;
	for (const auto& p : SpreadPoints(300))
	{
		const auto terms = habitat::HabitatAt(sources, kind, p);
		ASSERT_FALSE(terms.water);
		const auto sample = ground::SampleAt(sources, p);
		EXPECT_EQ(terms.type, habitat::SoftenedTypeTerm(sources, kind.growth, kind.softening, p));
		EXPECT_EQ(terms.altitude, habitat::AltitudeFactor(kind.altitude, sample.height));
		EXPECT_EQ(terms.slope, habitat::RangeFactor(kind.slope, sample.slopeDegrees));
		EXPECT_EQ(terms.shore, habitat::ShoreFactor(sample.shore, kind.shoreRamp));
		EXPECT_EQ(terms.patches, habitat::PatchFactor(kind.patches, kind.kindSeed, p));
		EXPECT_EQ(terms.h, std::clamp(terms.type * terms.altitude * terms.slope * terms.shore * terms.patches, 0.0f, 1.0f));
		between += terms.h > 0.0f && terms.h < 1.0f ? 1 : 0;
	}
	EXPECT_GT(between, 30u);
}

// Nothing grows on the sea: a land whose cells below x = 12 are at altitude 2 (the drawn sea, coast fade 0), at 3 along
// x = 12 (drawn at the sea, coast fade 10 / 15) and at 100 beyond, every material grown on, a kind asking for any
// altitude (from -1000 m, no ease) and any coast fade (no ramp), its type read warped by 6 m, blurred by 5 m and
// noised. At every point where the coast fade is 0, h is 0 and the point is water; elsewhere the kind grows, the cells
// drawn flattened to the sea included (the water is the shore factor's alone)
TEST(ModNatureHabitat, NothingGrowsOnWater)
{
	auto land = synthetic::MakeLand(2, [](int x, int) {
		const uint8_t altitude = x < 12 ? 2 : (x == 12 ? 3 : 100);
		return synthetic::Cell(altitude);
	});
	land->countries = {synthetic::Uniform(0, 1, 128)};
	const habitat::Habitat greedy {
	    .growth = {1.0f, 1.0f},
	    .softening = {.warps = {{.amplitude = 2.0f, .wavelength = 8.0f, .seed = 0},
	                            {.amplitude = 2.0f, .wavelength = 5.0f, .seed = 1},
	                            {.amplitude = 2.0f, .wavelength = 3.0f, .seed = 2}},
	                  .fringeBlur = 5.0f,
	                  .fringeNoiseAmplitude = 0.5f,
	                  .fringeNoiseWavelength = 4.0f},
	    .altitude = {.min = -1000.0f, .max = std::nullopt, .ease = 0.0f},
	    .slope = {},
	    .shoreRamp = 0.0f,
	};
	const auto sources = land->Sources();
	size_t water = 0;
	size_t grown = 0;
	// 865 x 41 points: x from 0.13 m every 0.37 m, z from 0.21 m every 7.9 m
	for (int i = 0; i < 865; ++i)
	{
		for (int j = 0; j < 41; ++j)
		{
			const float x = 0.13f + 0.37f * static_cast<float>(i);
			const float z = 0.21f + 7.9f * static_cast<float>(j);
			const glm::vec2 p(x, z);
			const auto terms = habitat::HabitatAt(sources, greedy, p);
			const bool sea = !(ground::ShoreAt(sources, p) > 0.0f);
			EXPECT_EQ(terms.water, sea) << x << ", " << z;
			if (sea)
			{
				EXPECT_EQ(terms.h, 0.0f) << x << ", " << z;
				++water;
			}
			else
			{
				grown += terms.h > 0.0f ? 1 : 0;
			}
		}
	}
	// the sea is x up to about 115 m (about 12400 points), the land beyond (about 23000)
	EXPECT_GT(water, 10000u);
	EXPECT_GT(grown, 15000u);
}

// A cell flattened to the sea beside sloping cells: the corners at x <= 9 at altitude 2 (the sea), the cell (10, 10)'s
// four corners at 3 (drawn at the sea, coast fade 10 / 15), every other corner rising 3 a cell from 6 at x = 10. For the
// default kind (no altitude band), and for rushes (the sea to 6 m) below their top, h is above 0 exactly where the coast
// fade is, inside the flattened cells too, and the rushes' h is 0 from 6 m up; and for those and grass from 1 m, h changes by
// at most 0.04 between two points 1 cm apart across any cell edge (the coast fade at most 0.017 over 1 cm, through a ramp of 1
// at most 1.5 x that = 0.026; the drawn height at most 0.4 m a metre, 0.004 over 1 cm, through a 1 m ease at most 0.006): the
// edge of the plants follows the coast fade, not the cells
TEST(ModNatureHabitat, AFlattenedCellIsCutByTheShoreNotByItsEdges)
{
	auto land = synthetic::MakeLand(2, [](int x, int z) {
		if (x <= 9)
		{
			return synthetic::Cell(2);
		}
		if (x <= 11 && z >= 10 && z <= 11)
		{
			return synthetic::Cell(3);
		}
		return synthetic::Cell(static_cast<uint8_t>(6 + 3 * (x - 10)));
	});
	land->countries = {synthetic::Uniform(0, 1, 128)};
	const auto sources = land->Sources();
	const auto kindWith = [](habitat::EasedRange altitude) {
		return habitat::Habitat {
		    .growth = {1.0f, 1.0f},
		    .softening = {.warps = {}},
		    .altitude = altitude,
		    .slope = {},
		    .shoreRamp = 1.0f,
		};
	};
	const auto noBand = kindWith({});
	const auto rushes = kindWith({.min = 0.0f, .max = 6.0f, .ease = 1.0f});
	const auto grass = kindWith({.min = 1.0f, .max = std::nullopt, .ease = 1.0f});

	// the flattened cell is drawn at the sea and its coast fade shows land
	const glm::vec2 inside(105.0f, 105.0f);
	ASSERT_EQ(ground::HeightAt(sources, inside), 0.0f);
	ASSERT_GT(ground::ShoreAt(sources, inside), 0.0f);
	EXPECT_GT(habitat::HabitatAt(sources, noBand, inside).h, 0.0f);
	EXPECT_GT(habitat::HabitatAt(sources, rushes, inside).h, 0.0f);

	size_t flattenedGrown = 0;
	size_t aboveRushes = 0;
	for (int i = 0; i < 160; ++i)
	{
		for (int j = 0; j < 160; ++j)
		{
			const glm::vec2 p(70.0f + 0.37f * static_cast<float>(i), 70.0f + 0.31f * static_cast<float>(j));
			const bool shore = ground::ShoreAt(sources, p) > 0.0f;
			const float hOpen = habitat::HabitatAt(sources, noBand, p).h;
			EXPECT_EQ(hOpen > 0.0f, shore) << p.x << ", " << p.y;
			// the rushes' band ends at 6 m: below it they grow where the coast fade does, from it on not at all
			const float hRushes = habitat::HabitatAt(sources, rushes, p).h;
			if (ground::HeightAt(sources, p) < 6.0f)
			{
				EXPECT_EQ(hRushes > 0.0f, shore) << p.x << ", " << p.y;
			}
			else
			{
				EXPECT_EQ(hRushes, 0.0f) << p.x << ", " << p.y;
				++aboveRushes;
			}
			flattenedGrown += hOpen > 0.0f && ground::HeightAt(sources, p) == 0.0f ? 1 : 0;
		}
	}
	EXPECT_GT(flattenedGrown, 500u);
	// the corners from x = 11 (110 m) up are 6.03 m and higher: about a third of the points
	EXPECT_GT(aboveRushes, 3000u);

	float most = 0.0f;
	for (const auto* kind : {&noBand, &rushes, &grass})
	{
		for (int edge = 7; edge <= 14; ++edge)
		{
			const float line = 10.0f * static_cast<float>(edge);
			for (int k = 0; k < 150; ++k)
			{
				const float along = 70.0f + 0.37f * static_cast<float>(k);
				const std::array<std::pair<glm::vec2, glm::vec2>, 2> pairs {{
				    {{line - 0.005f, along}, {line + 0.005f, along}},
				    {{along, line - 0.005f}, {along, line + 0.005f}},
				}};
				for (const auto& [a, b] : pairs)
				{
					const float jump =
					    std::abs(habitat::HabitatAt(sources, *kind, a).h - habitat::HabitatAt(sources, *kind, b).h);
					EXPECT_LE(jump, 0.04f) << a.x << ", " << a.y;
					most = std::max(most, jump);
				}
			}
		}
	}
	// the pairs do cross the fade somewhere
	EXPECT_GT(most, 0.0f);
}

// The warp layers together never move a read more than k_MostTotalWarp: three layers of 8 m (each at ground::k_MostWarp)
// are cut to 8, 4 and nothing, so the read is the first two layers' alone, cut to 8 and 4, and at most 12 m away
TEST(ModNatureHabitat, TheWarpLayersTogetherAreBound)
{
	EXPECT_EQ(ground::k_MostWarp, 8.0f);
	EXPECT_EQ(habitat::k_MostTotalWarp, 12.0f);
	const habitat::MaterialSoftening three {.warps = {{.amplitude = 8.0f, .wavelength = 25.0f, .seed = 1},
	                                                  {.amplitude = 8.0f, .wavelength = 9.0f, .seed = 2},
	                                                  {.amplitude = 8.0f, .wavelength = 4.0f, .seed = 3}}};
	const habitat::MaterialSoftening cut {
	    .warps = {{.amplitude = 8.0f, .wavelength = 25.0f, .seed = 1}, {.amplitude = 4.0f, .wavelength = 9.0f, .seed = 2}}};
	float longest = 0.0f;
	for (const auto& p : SpreadPoints(2000))
	{
		const auto read = habitat::SoftenedReadPoint(three, p);
		EXPECT_EQ(read, habitat::SoftenedReadPoint(cut, p));
		longest = std::max(longest, glm::distance(read, p));
	}
	EXPECT_LE(longest, habitat::k_MostTotalWarp + 1e-4f);
	EXPECT_GT(longest, 4.0f);
}

// The distance to the drawn ground, on a half plane drawn for x < 0: 0 on it; off it, within a search step above the
// true distance x (never below it); past the limit, the limit and a step. The cap's factor of 10 m: 1 to 7 m, 0 from
// 10 m, between in between and never rising with the distance; 1 everywhere with no cap
TEST(ModNatureHabitat, DrawnDistanceAndTheFringeCap)
{
	const auto halfPlane = [](glm::vec2 at) { return at.x < 0.0f ? 1.0f : 0.0f; };
	EXPECT_EQ(habitat::DrawnDistance(halfPlane, {-0.5f, 3.0f}, 10.0f), 0.0f);
	for (const float x : {0.3f, 1.7f, 4.2f, 6.9f, 9.1f})
	{
		const float d = habitat::DrawnDistance(halfPlane, {x, 12.5f}, 10.0f);
		EXPECT_GE(d, x) << x;
		EXPECT_LE(d, x + habitat::k_DrawnSearchStep) << x;
	}
	EXPECT_EQ(habitat::DrawnDistance(halfPlane, {14.0f, 0.0f}, 10.0f), 10.0f + habitat::k_DrawnSearchStep);
	// a drawn disc of 1 m radius 5.5 m away is found too
	const auto disc = [](glm::vec2 at) { return glm::distance(at, glm::vec2(5.5f, 0.0f)) < 1.0f ? 1.0f : 0.0f; };
	const float toDisc = habitat::DrawnDistance(disc, {0.0f, 0.0f}, 10.0f);
	EXPECT_GE(toDisc, 4.5f);
	EXPECT_LE(toDisc, 6.5f);

	float last = 1.0f;
	for (int i = 0; i <= 140; ++i)
	{
		const float x = static_cast<float>(i) * 0.1f + 0.05f;
		const float factor = habitat::FringeCapFactor(halfPlane, {x, 2.0f}, 10.0f);
		EXPECT_GE(factor, 0.0f);
		EXPECT_LE(factor, last + 1e-6f) << x;
		last = factor;
		if (x <= 6.0f)
		{
			EXPECT_EQ(factor, 1.0f) << x;
		}
		if (x >= 10.0f)
		{
			EXPECT_EQ(factor, 0.0f) << x;
		}
	}
	EXPECT_EQ(habitat::FringeCapFactor(halfPlane, {30.0f, 0.0f}, 0.0f), 1.0f);
}

// On the ground, the cap only lowers the softened term, and only away from the drawn ground: with C's softening and
// without its cap, the term is the same where the land draws the kind within 7 m, never higher elsewhere, and 0 where
// it is drawn nowhere within 10 m
TEST(ModNatureHabitat, TheFringeCapOnlyFadesFarFromTheDrawnGround)
{
	auto land = synthetic::VariedLand(5);
	const auto sources = land->Sources();
	const auto growth = TenGrowths();
	const habitat::MaterialSoftening capped {
	    .warps = {{.amplitude = 8.0f, .wavelength = 25.0f, .seed = 7}, {.amplitude = 4.0f, .wavelength = 8.0f, .seed = 21}},
	    .fringeBlur = 4.0f,
	    .fringeNoiseAmplitude = 0.4f,
	    .fringeNoiseWavelength = 15.0f,
	    .fringeNoiseSeed = 41,
	    .fringeCap = 10.0f};
	auto uncapped = capped;
	uncapped.fringeCap = 0.0f;
	const auto drawn = [&sources, &growth](glm::vec2 at) { return habitat::TypeTermAt(sources, growth, at); };
	for (const auto& p : SpreadPoints(300))
	{
		const float with = habitat::SoftenedTypeTerm(sources, growth, capped, p);
		const float without = habitat::SoftenedTypeTerm(sources, growth, uncapped, p);
		EXPECT_LE(with, without) << p.x << ", " << p.y;
		const float d = habitat::DrawnDistance(drawn, p, 10.0f);
		if (d <= 7.0f)
		{
			EXPECT_EQ(with, without) << p.x << ", " << p.y;
		}
		if (d >= 10.0f)
		{
			EXPECT_EQ(with, 0.0f) << p.x << ", " << p.y;
		}
	}
}
