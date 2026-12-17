/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModPlants.h"

#include <cmath>

#include <algorithm>
#include <array>
#include <bit>
#include <optional>

#include <LNDFile.h>
#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>

#include "3D/LandHeights.h"
#include "3D/LandIslandInterface.h"
#include "ModBiomes.h"
#include "ModGround.h"
#include "ModPlantsLand.h"
#include "ModSdk/ModSdkScripts.h"
#include "ModWater.h"

using namespace openblack;
using namespace openblack::mod_plants;

namespace
{
/// A map cell is 10 of the game's units across
constexpr float k_CellSize = 10.0f;

/// 64 bits mixed (splitmix64's finaliser)
constexpr uint64_t Mix(uint64_t value)
{
	value += 0x9E3779B97F4A7C15ULL;
	value = (value ^ (value >> 30U)) * 0xBF58476D1CE4E5B9ULL;
	value = (value ^ (value >> 27U)) * 0x94D049BB133111EBULL;
	return value ^ (value >> 31U);
}

/// A kind's own number for the hash: its id's 64-bit FNV-1a, so a kind grows the same plants whatever its place
/// among the kinds
uint64_t KindNumber(std::string_view id)
{
	uint64_t hash = 0xcbf29ce484222325ULL;
	for (const char c : id)
	{
		hash = (hash ^ static_cast<uint8_t>(c)) * 0x100000001b3ULL;
	}
	return hash;
}

/// A fraction 0 to 1 from 24 bits of the hash
constexpr float Fraction(uint64_t hash, unsigned shift)
{
	return static_cast<float>((hash >> shift) & 0xFFFFFFU) / static_cast<float>(0x1000000U);
}

template <size_t N>
std::optional<size_t> IndexOf(const std::array<const char*, N>& names, std::string_view name)
{
	for (size_t i = 0; i < names.size(); ++i)
	{
		if (name == names.at(i))
		{
			return i;
		}
	}
	return std::nullopt;
}

std::vector<std::string_view> Lines(std::string_view text)
{
	std::vector<std::string_view> lines;
	while (!text.empty())
	{
		const auto end = text.find('\n');
		lines.push_back(text.substr(0, end));
		text = end == std::string_view::npos ? std::string_view {} : text.substr(end + 1);
	}
	return lines;
}
} // namespace

std::optional<Kind> mod_plants::MakeKind(std::string_view mod, std::string_view name, std::string_view texture,
                                         std::string_view mesh, std::string_view grounds, std::string_view near,
                                         int64_t density, int64_t sizeLeast, int64_t sizeMost, std::string& error, bool flat,
                                         bool tinted, int64_t shape, int64_t maxSlope, int64_t groundColour, int64_t saturation,
                                         std::string_view group, int64_t nearFreshWater, std::string_view biomes,
                                         bool biomeReplace, bool desertLand)
{
	Kind kind {.id = std::string(mod) + ":" + std::string(name),
	           .mod = std::string(mod),
	           .texture = std::string(texture),
	           .mesh = std::string(mesh),
	           .density = static_cast<float>(std::max<int64_t>(density, 0)),
	           .least = static_cast<float>(sizeLeast) / 1000.0f,
	           .most = static_cast<float>(sizeMost) / 1000.0f,
	           .flat = flat && !texture.empty(),
	           .billboard = shape == k_BillboardShape && !texture.empty() && !flat,
	           .planes = static_cast<uint8_t>(
	               texture.empty() || flat ? 1 : (shape == k_CrossShape ? 2 : (shape == k_Cross3Shape ? 3 : 1))),
	           .maxSlope = static_cast<float>(std::clamp<int64_t>(maxSlope, 0, 90)),
	           .darkGround = groundColour == k_DarkGroundColour && !texture.empty(),
	           .greenGround = groundColour == k_GreenGroundColour,
	           .saturation = static_cast<float>(std::clamp<int64_t>(saturation, 0, 200)) / 100.0f,
	           .group = std::string(group),
	           .tinted = tinted && !texture.empty(),
	           .nearFreshWater = static_cast<float>(std::max<int64_t>(nearFreshWater, 0))};
	kind.desertLand = desertLand;
	for (const auto ground : Lines(grounds))
	{
		const auto index = IndexOf(k_ModSdkGrounds, ground);
		if (!index.has_value())
		{
			error = kind.id + ": the game has no ground " + std::string(ground);
			return std::nullopt;
		}
		kind.grounds.set(*index);
	}
	for (const auto biome : Lines(biomes))
	{
		const auto named = mod_biomes::BiomeNamed(biome);
		if (!named.has_value())
		{
			error = kind.id + ": the game has no biome " + std::string(biome);
			return std::nullopt;
		}
		kind.biomes.set(static_cast<size_t>(*named));
	}
	kind.biomeReplace = biomeReplace && kind.biomes.any();
	for (const auto condition : Lines(near))
	{
		if (condition == "water")
		{
			kind.nearWater = true;
		}
		else if (condition == "coast")
		{
			kind.nearCoast = true;
		}
		else if (const auto ambient = IndexOf(k_ModSdkAmbients, condition); ambient.has_value())
		{
			kind.nearAmbients.set(*ambient);
		}
		else
		{
			error = kind.id + ": the game has no condition " + std::string(condition) +
			        " (water, coast, or an ambient type: sea, fresh_water, coastal, jungle, arctic, desert, countryside, "
			        "swamp, running_water)";
			return std::nullopt;
		}
	}
	return kind;
}

Kind mod_plants::WithKindSettings(Kind kind, const KindSettings& settings)
{
	if (settings.enabled.has_value() && !*settings.enabled)
	{
		kind.density = 0.0f;
	}
	if (settings.density.has_value())
	{
		kind.density = kind.density * static_cast<float>(std::max<int64_t>(*settings.density, 0)) / 100.0f;
	}
	if (settings.size.has_value())
	{
		const float scale = static_cast<float>(std::max<int64_t>(*settings.size, 0)) / 100.0f;
		kind.least *= scale;
		kind.most *= scale;
	}
	if (settings.maxSlope.has_value())
	{
		kind.maxSlope = std::min(kind.maxSlope, static_cast<float>(std::clamp<int64_t>(*settings.maxSlope, 0, 90)));
	}
	if (settings.biomes.has_value())
	{
		constexpr uint64_t k_Every = (1ULL << mod_biomes::k_BiomeNames.size()) - 1ULL;
		const uint64_t checked = *settings.biomes & k_Every;
		if (checked == 0)
		{
			kind.density = 0.0f;
		}
		else if (checked != k_Every)
		{
			const std::bitset<mod_biomes::k_BiomeNames.size()> narrowed(checked);
			kind.biomes = kind.biomes.any() ? (kind.biomes & narrowed) : narrowed;
			if (kind.biomes.none())
			{
				kind.density = 0.0f;
			}
		}
	}
	return kind;
}

KindSettings mod_plants::KindSettingsOf(std::span<const std::pair<std::string, int64_t>> values)
{
	KindSettings settings;
	for (const auto& [name, value] : values)
	{
		if (name == "enabled")
		{
			settings.enabled = value != 0;
		}
		else if (name == "density")
		{
			settings.density = value;
		}
		else if (name == "size")
		{
			settings.size = value;
		}
		else if (name == "max_slope")
		{
			settings.maxSlope = value;
		}
		else if (name == "biomes")
		{
			settings.biomes = static_cast<uint64_t>(value);
		}
	}
	return settings;
}

namespace
{
/// A number from 0 to 1 by a hash (splitmix64) of a plant's number and a draw
float PreviewHash(uint64_t plant, uint64_t draw)
{
	uint64_t x = (plant * 0x9E3779B97F4A7C15ULL) ^ (draw * 0xBF58476D1CE4E5B9ULL);
	x = (x ^ (x >> 30U)) * 0xBF58476D1CE4E5B9ULL;
	x = (x ^ (x >> 27U)) * 0x94D049BB133111EBULL;
	x ^= x >> 31U;
	return static_cast<float>(x >> 40U) / static_cast<float>(1ULL << 24U);
}
} // namespace

PreviewFrame mod_plants::PreviewFrameOf(const Kind& kind, float yaw)
{
	constexpr float k_HalfView = 0.392699081699f; // 22.5 degrees: half the preview's 45
	constexpr float k_Fill = 0.6f;
	const float size = std::max(kind.most, 0.05f);
	PreviewFrame frame;
	frame.patch = std::clamp(size * 4.0f, 0.8f, k_PreviewPatch);
	// what fills 60% of the view: an upright's tallest, a flat kind's patch (the plants lie on it)
	const float subject = kind.flat ? frame.patch : size;
	const float distance = subject / (k_Fill * 2.0f * std::tan(k_HalfView));
	const float elevation = glm::radians(kind.flat ? 55.0f : 20.0f);
	frame.target = glm::vec3(0.0f, kind.flat ? 0.0f : size * 0.5f, 0.0f);
	frame.eye =
	    frame.target +
	    (glm::vec3(std::cos(elevation) * std::sin(yaw), std::sin(elevation), std::cos(elevation) * std::cos(yaw)) * distance);
	return frame;
}

std::vector<PreviewPlant> mod_plants::PreviewPlantsOf(const Kind& kind, float aspect, float patch)
{
	std::vector<PreviewPlant> plants;
	if (!(kind.density > 0.0f))
	{
		return plants;
	}
	// a cell is 10 m across: the patch's share of a cell's plants
	constexpr float k_CellArea = 100.0f;
	const float wanted = kind.density * (patch * patch) / k_CellArea;
	const auto count = static_cast<uint32_t>(std::clamp(wanted + 0.5f, 8.0f, 60.0f));
	constexpr float k_Turn = 6.28318530718f;
	for (uint32_t i = 0; i < count; ++i)
	{
		const float x = (PreviewHash(i, 1) - 0.5f) * patch;
		const float z = (PreviewHash(i, 2) - 0.5f) * patch;
		const float height = kind.least + ((kind.most - kind.least) * PreviewHash(i, 3));
		const float turn = PreviewHash(i, 4) * k_Turn;
		// a flat kind lies on the patch, a little above it, and sways not; an upright kind of crossed planes is a plane
		// each, turned apart about its upright by a half turn shared among them, as the land's (CrossPlaneOf)
		const auto planes = static_cast<uint8_t>(kind.flat || kind.billboard ? 1 : std::max<uint8_t>(kind.planes, 1));
		for (uint8_t plane = 0; plane < planes; ++plane)
		{
			constexpr float k_HalfTurn = 3.14159265359f;
			const float angle = turn + (k_HalfTurn * static_cast<float>(plane) / static_cast<float>(planes));
			plants.push_back({.foot = {x, kind.flat ? 0.01f : 0.0f, z, height},
			                  .shape = {height * aspect, std::cos(angle), std::sin(angle), kind.flat ? 1.0f : 0.0f},
			                  .colour = {1.0f, 1.0f, 1.0f, kind.flat ? 0.0f : 1.0f}});
		}
	}
	return plants;
}

mod_biomes::Biome mod_plants::PreviewBiomeOf(const Kind& kind)
{
	for (size_t i = 0; i < mod_biomes::k_BiomeNames.size(); ++i)
	{
		if (kind.biomes.test(i))
		{
			return static_cast<mod_biomes::Biome>(i);
		}
	}
	return mod_biomes::Biome::Meadow;
}

glm::vec3 mod_plants::BiomeColour(mod_biomes::Biome biome)
{
	switch (biome)
	{
	case mod_biomes::Biome::Water:
		return {0.15f, 0.30f, 0.45f};
	case mod_biomes::Biome::Snow:
		return {0.88f, 0.89f, 0.92f};
	case mod_biomes::Biome::Mountain:
		return {0.45f, 0.45f, 0.43f};
	case mod_biomes::Biome::Beach:
		return {0.80f, 0.70f, 0.45f};
	case mod_biomes::Biome::Desert:
		return {0.78f, 0.62f, 0.38f};
	case mod_biomes::Biome::Forest:
		return {0.10f, 0.28f, 0.08f};
	case mod_biomes::Biome::Meadow:
		return {0.45f, 0.55f, 0.18f};
	case mod_biomes::Biome::Volcanic:
		return {0.20f, 0.17f, 0.16f};
	case mod_biomes::Biome::Generic:
		break;
	}
	return {0.40f, 0.36f, 0.33f};
}

Kind mod_plants::Adjusted(const Kind& defined, const GroupSettings& settings, bool tintable)
{
	Kind kind = defined;
	if (settings.density.has_value())
	{
		kind.density = defined.density * static_cast<float>(std::max<int64_t>(*settings.density, 0)) / 100.0f;
	}
	if (settings.size.has_value())
	{
		const float scale = static_cast<float>(std::max<int64_t>(*settings.size, 0)) / 100.0f;
		kind.least = defined.least * scale;
		kind.most = defined.most * scale;
	}
	if (settings.maxSlope.has_value())
	{
		kind.maxSlope = static_cast<float>(std::clamp<int64_t>(*settings.maxSlope, 0, 90));
	}
	if (settings.tint.has_value() && !defined.texture.empty())
	{
		kind.tinted = *settings.tint && tintable;
	}
	if (settings.saturation.has_value() && !defined.texture.empty())
	{
		kind.saturation =
		    std::min(defined.saturation * static_cast<float>(std::clamp<int64_t>(*settings.saturation, 0, 200)) / 100.0f, 2.0f);
	}
	if (settings.shallows.has_value())
	{
		kind.inShallows = static_cast<float>(std::clamp<int64_t>(*settings.shallows, 0, 100)) / 100.0f;
	}
	if (settings.billboard.has_value() && !defined.texture.empty() && !defined.flat)
	{
		kind.billboard = *settings.billboard;
	}
	if (settings.planes.has_value() && !defined.texture.empty() && !defined.flat)
	{
		kind.planes = std::clamp<uint8_t>(*settings.planes, 1, 3);
	}
	return kind;
}

std::optional<int64_t> mod_plants::ShapeOf(std::string_view name)
{
	if (name == "plane")
	{
		return k_PlaneShape;
	}
	if (name == "billboard")
	{
		return k_BillboardShape;
	}
	if (name == "cross")
	{
		return k_CrossShape;
	}
	if (name == "cross3")
	{
		return k_Cross3Shape;
	}
	return std::nullopt;
}

bool mod_plants::DarkGround(uint8_t red, uint8_t green, uint8_t blue)
{
	const float r = static_cast<float>(red) / 255.0f;
	const float g = static_cast<float>(green) / 255.0f;
	const float b = static_cast<float>(blue) / 255.0f;
	const float most = std::max({r, g, b});
	const float delta = most - std::min({r, g, b});
	const float saturation = most > 0.0f ? delta / most : 0.0f;
	if (most < 0.35f && saturation < 0.35f)
	{
		return true;
	}
	if (delta <= 0.0f || most != r)
	{
		return false;
	}
	// a red-led hue, from red towards yellow
	const float hue = 60.0f * ((g - b) / delta);
	return hue >= 15.0f && hue <= 45.0f && saturation >= 0.2f && most <= 0.65f;
}

bool mod_plants::GreenGround(glm::vec3 colour)
{
	const float most = std::max({colour.r, colour.g, colour.b});
	const float delta = most - std::min({colour.r, colour.g, colour.b});
	if (most <= 0.0f || delta <= 0.0f || delta / most < 0.5f)
	{
		return false;
	}
	// the hue in degrees, red 0, yellow 60, green 120, cyan 180
	float hue = 0.0f;
	if (most == colour.r)
	{
		hue = 60.0f * std::fmod(((colour.g - colour.b) / delta) + 6.0f, 6.0f);
	}
	else if (most == colour.g)
	{
		hue = 60.0f * (((colour.b - colour.r) / delta) + 2.0f);
	}
	else
	{
		hue = 60.0f * (((colour.r - colour.g) / delta) + 4.0f);
	}
	return hue >= 55.0f && hue <= 180.0f;
}

bool mod_plants::KeptInShallows(const Kind& kind, float turn, uint32_t flags)
{
	return kind.inShallows > 0.0f && (flags & k_ModSdkGroundWater) == 0 && turn < kind.inShallows;
}

mod_biomes::Place mod_plants::PlaceOf(glm::vec3 colour, float altitude, float slope, float freshWater, uint32_t flags,
                                      std::optional<float> temperature)
{
	return {.colour = colour,
	        .altitude = altitude,
	        .slope = slope,
	        .freshWater = freshWater,
	        .water = (flags & k_ModSdkGroundWater) != 0,
	        .coast = (flags & k_ModSdkGroundCoast) != 0,
	        .ambient = (flags >> k_ModSdkAmbientShift) & 0xFU,
	        .temperature = temperature};
}

uint64_t mod_plants::CellsToken(std::span<const Kind> kinds)
{
	const auto bits = [](float value) { return static_cast<uint64_t>(std::bit_cast<uint32_t>(value)); };
	uint64_t token = 0;
	for (const auto& kind : kinds)
	{
		const uint64_t shape = (kind.billboard ? 1U : 0U) | (kind.flat ? 2U : 0U) | (static_cast<uint64_t>(kind.planes) << 2U) |
		                       (kind.biomes.to_ullong() << 8U) | (kind.biomeReplace ? 1ULL << 16U : 0ULL) |
		                       (kind.wordBiomes.to_ullong() << 20U) | (kind.wordGrounds.to_ullong() << 36U);
		token = (token * 0x100000001B3ULL) ^ bits(kind.density) ^ (bits(kind.least) << 8U) ^ (bits(kind.most) << 24U) ^
		        (bits(kind.maxSlope) << 40U) ^ (bits(kind.inShallows) << 20U) ^ (bits(kind.slopeFull) << 12U) ^
		        (bits(kind.patchMetres) << 4U) ^ (bits(kind.patchMean) << 28U);
		token = (token * 0x100000001B3ULL) ^ shape;
	}
	return token;
}

float mod_plants::DistanceToTriangle(glm::vec2 place, const PrintTriangle& triangle)
{
	const auto cross = [](glm::vec2 u, glm::vec2 v) { return (u.x * v.y) - (u.y * v.x); };
	const glm::vec2 ab = triangle.b - triangle.a;
	const glm::vec2 bc = triangle.c - triangle.b;
	const glm::vec2 ca = triangle.a - triangle.c;
	const float d1 = cross(ab, place - triangle.a);
	const float d2 = cross(bc, place - triangle.b);
	const float d3 = cross(ca, place - triangle.c);
	// inside (on the same side of all three edges, whichever way the triangle turns)
	if ((d1 >= 0.0f && d2 >= 0.0f && d3 >= 0.0f) || (d1 <= 0.0f && d2 <= 0.0f && d3 <= 0.0f))
	{
		return 0.0f;
	}
	// the nearest of its edges, by the squares of the distances, one root taken
	const auto toEdge = [](glm::vec2 p, glm::vec2 from, glm::vec2 to) {
		const glm::vec2 edge = to - from;
		const float length2 = (edge.x * edge.x) + (edge.y * edge.y);
		const float t =
		    length2 > 0.0f ? std::clamp(((p - from).x * edge.x + (p - from).y * edge.y) / length2, 0.0f, 1.0f) : 0.0f;
		const glm::vec2 away = p - (from + (edge * t));
		return (away.x * away.x) + (away.y * away.y);
	};
	return std::sqrt(std::min(
	    {toEdge(place, triangle.a, triangle.b), toEdge(place, triangle.b, triangle.c), toEdge(place, triangle.c, triangle.a)}));
}

float mod_plants::FootprintRamp(float distance, float margin)
{
	if (!(margin > 0.0f))
	{
		return distance > 0.0f ? 1.0f : 0.0f;
	}
	const float t = std::clamp(distance / margin, 0.0f, 1.0f);
	return t * t * (3.0f - (2.0f * t));
}

void mod_plants::TrianglesNear(std::span<const glm::vec2> corners, glm::vec2 low, glm::vec2 high,
                               std::vector<PrintTriangle>& into)
{
	for (size_t i = 0; i + 2 < corners.size(); i += 3)
	{
		const PrintTriangle triangle {.a = corners[i], .b = corners[i + 1], .c = corners[i + 2]};
		const glm::vec2 least = glm::min(glm::min(triangle.a, triangle.b), triangle.c);
		const glm::vec2 most = glm::max(glm::max(triangle.a, triangle.b), triangle.c);
		if (least.x <= high.x && most.x >= low.x && least.y <= high.y && most.y >= low.y)
		{
			into.push_back(triangle);
		}
	}
}

float mod_plants::FootprintDistanceShare(glm::vec2 place, std::span<const PrintTriangle> near, float margin)
{
	float share = 1.0f;
	for (const auto& triangle : near)
	{
		// only a triangle whose box, grown by the margin, holds the place can come nearer than the margin
		const glm::vec2 least = glm::min(glm::min(triangle.a, triangle.b), triangle.c) - margin;
		const glm::vec2 most = glm::max(glm::max(triangle.a, triangle.b), triangle.c) + margin;
		if (place.x < least.x || place.x > most.x || place.y < least.y || place.y > most.y)
		{
			continue;
		}
		const float distance = DistanceToTriangle(place, triangle);
		share = std::min(share, margin > 0.0f ? std::min(distance / margin, 1.0f) : (distance > 0.0f ? 1.0f : 0.0f));
		if (share <= 0.0f)
		{
			break;
		}
	}
	return share;
}

bool mod_plants::NearWhite(uint8_t red, uint8_t green, uint8_t blue)
{
	const float most = static_cast<float>(std::max({red, green, blue})) / 255.0f;
	const float least = static_cast<float>(std::min({red, green, blue})) / 255.0f;
	return most >= 0.8f && (most - least) / most <= 0.2f;
}

float mod_plants::SlopeDegrees(glm::vec2 heightsAlongX, glm::vec2 heightsAlongZ)
{
	constexpr float k_Degrees = 57.2957795131f;
	const float alongX = heightsAlongX.y - heightsAlongX.x;
	const float alongZ = heightsAlongZ.y - heightsAlongZ.x;
	return std::atan(std::sqrt((alongX * alongX) + (alongZ * alongZ))) * k_Degrees;
}

bool mod_plants::GrowsOnSlope(const Kind& kind, float degrees)
{
	return kind.maxSlope >= 90.0f || degrees <= kind.maxSlope;
}

bool mod_plants::KeptOnSlope(const Kind& kind, float degrees, glm::vec2 place)
{
	if (degrees <= kind.slopeFull || kind.slopeFull >= kind.maxSlope)
	{
		return true;
	}
	if (degrees >= kind.maxSlope)
	{
		return false;
	}
	const float share = (kind.maxSlope - degrees) / (kind.maxSlope - kind.slopeFull);
	const uint64_t at = (static_cast<uint64_t>(std::bit_cast<uint32_t>(place.x)) << 32U) | std::bit_cast<uint32_t>(place.y);
	return Fraction(Mix(at ^ 0x5D1C7E3BULL), 0) < share;
}

float mod_plants::TintShare(uint8_t red, uint8_t green, uint8_t blue)
{
	const auto ramp = [](float value, float from, float to) { return std::clamp((value - from) / (to - from), 0.0f, 1.0f); };
	const float r = static_cast<float>(red) / 255.0f;
	const float g = static_cast<float>(green) / 255.0f;
	const float b = static_cast<float>(blue) / 255.0f;
	const float most = std::max({r, g, b});
	const float delta = most - std::min({r, g, b});
	if (most <= 0.0f || delta <= 0.0f)
	{
		return 0.0f;
	}
	// the hue in degrees, red 0, yellow 60, green 120, blue 240
	float hue = 0.0f;
	if (most == r)
	{
		hue = 60.0f * std::fmod(((g - b) / delta) + 6.0f, 6.0f);
	}
	else if (most == g)
	{
		hue = 60.0f * (((b - r) / delta) + 2.0f);
	}
	else
	{
		hue = 60.0f * (((r - g) / delta) + 4.0f);
	}
	const float saturation = delta / most;
	// yellow-green (past the yellow petals' hues) to green, short of the blue-greens; not the greys and whites
	return ramp(hue, 62.0f, 72.0f) * (1.0f - ramp(hue, 165.0f, 180.0f)) * ramp(saturation, 0.08f, 0.16f);
}

mod_plants::TintPicture mod_plants::TintOf(std::span<const uint8_t> rgba, std::span<const uint8_t> mask)
{
	TintPicture picture {.texels = std::vector<uint8_t>(rgba.size(), 0)};
	const bool masked = mask.size() == rgba.size();
	double sum = 0.0;
	double weight = 0.0;
	for (size_t i = 0; i + 3 < rgba.size(); i += 4)
	{
		const auto red = rgba[i];
		const auto green = rgba[i + 1];
		const auto blue = rgba[i + 2];
		const float luminance =
		    (0.2126f * static_cast<float>(red)) + (0.7152f * static_cast<float>(green)) + (0.0722f * static_cast<float>(blue));
		const float share = masked ? static_cast<float>(mask[i]) / 255.0f : TintShare(red, green, blue);
		picture.texels[i] = static_cast<uint8_t>(std::clamp(luminance + 0.5f, 0.0f, 255.0f));
		picture.texels[i + 1] = static_cast<uint8_t>(std::clamp((share * 255.0f) + 0.5f, 0.0f, 255.0f));
		picture.texels[i + 3] = rgba[i + 3];
		// the texels the cut-out draws (half alpha)
		if (rgba[i + 3] >= 128)
		{
			sum += static_cast<double>(share) * picture.texels[i] / 255.0;
			weight += share;
		}
	}
	if (weight > 0.0 && sum > 0.0)
	{
		picture.gain = static_cast<float>(std::min(weight / sum, 4.0));
	}
	return picture;
}

namespace
{
/// Whether a cell's flags meet any of a kind's conditions (none: every cell)
bool MeetsConditions(const Kind& kind, uint32_t flags)
{
	const bool anyCondition = kind.nearWater || kind.nearCoast || kind.nearAmbients.any();
	if (!anyCondition)
	{
		return true;
	}
	const auto ambient = (flags >> k_ModSdkAmbientShift) & 0xFU;
	return (kind.nearWater && (flags & k_ModSdkGroundWater) != 0) || (kind.nearCoast && (flags & k_ModSdkGroundCoast) != 0) ||
	       (ambient < kind.nearAmbients.size() && kind.nearAmbients.test(ambient));
}
} // namespace

bool mod_plants::Grows(const Kind& kind, uint32_t material, uint32_t flags)
{
	if (material >= kind.grounds.size() || !kind.grounds.test(material))
	{
		return false;
	}
	return MeetsConditions(kind, flags);
}

std::optional<int64_t> mod_plants::AmountPercent(std::string_view word)
{
	constexpr int64_t k_Lush = 160;
	if (word == "off")
	{
		return 0;
	}
	if (word == "sparse" || word == "few")
	{
		return 50;
	}
	if (word == "normal")
	{
		return 100;
	}
	if (word == "lush" || word == "many")
	{
		return k_Lush;
	}
	return std::nullopt;
}

std::optional<int64_t> mod_plants::ChosenAmountPercent(int64_t value, std::span<const std::string> choices)
{
	if (value < 0 || static_cast<size_t>(value) >= choices.size())
	{
		return std::nullopt;
	}
	return AmountPercent(choices[static_cast<size_t>(value)]);
}

void mod_plants::ApplyWords(Kind& kind, const ModSdkPlantWords& words)
{
	constexpr float k_Thousandth = 0.001f;
	kind.wordBiomes = std::bitset<16>(words.biomes & 0xFFFFU);
	kind.wordGrounds = std::bitset<16>(words.grounds & 0xFFFFU);
	kind.patchMetres = static_cast<float>(words.patchMetres) * k_Thousandth;
	kind.patchMean = static_cast<float>(words.patchMean) * k_Thousandth;
	if (words.slopeFull >= 0 && words.slopeNone >= 0)
	{
		kind.maxSlope = static_cast<float>(words.slopeNone) * k_Thousandth;
		kind.slopeFull = static_cast<float>(words.slopeFull) * k_Thousandth;
	}
}

bool mod_plants::WordsMatch(const std::bitset<16>& biomes, const std::bitset<16>& grounds, MaterialWord words)
{
	if (words.biome < 0 && words.ground < 0)
	{
		return false;
	}
	const auto in = [](const std::bitset<16>& set, int8_t word) {
		return set.none() || (word >= 0 && static_cast<size_t>(word) < set.size() && set.test(static_cast<size_t>(word)));
	};
	return in(biomes, words.biome) && in(grounds, words.ground);
}

bool mod_plants::GrowsOnWords(const Kind& kind, MaterialWord words)
{
	return WordsMatch(kind.wordBiomes, kind.wordGrounds, words);
}

mod_plants::MaterialWord mod_plants::WordsDrawnMost(const mod_ground::DrawnMaterials& drawn,
                                                    std::span<const MaterialWord> words)
{
	const auto& most = drawn.firstShare >= 0.5f ? drawn.firstIndex : drawn.secondIndex;
	return most.has_value() && *most < words.size() ? words[*most] : MaterialWord {};
}

float mod_plants::WordShareOf(const Kind& kind, const Ground& ground)
{
	if (!ground.painted.has_value())
	{
		return 0.0f;
	}
	const float first = std::clamp(ground.painted->firstShare, 0.0f, 1.0f);
	return (GrowsOnWords(kind, ground.firstWords) ? first : 0.0f) +
	       (GrowsOnWords(kind, ground.secondWords) ? 1.0f - first : 0.0f);
}

float mod_plants::ShareOf(const Kind& kind, const Ground& ground)
{
	// a kind of words grows by its cell's materials' words alone, as its conditions and fresh water allow
	if (kind.ByWords())
	{
		if (kind.nearFreshWater > 0.0f && ground.freshWater - k_CellSize > kind.nearFreshWater)
		{
			return 0.0f;
		}
		return MeetsConditions(kind, ground.flags) ? WordShareOf(kind, ground) : 0.0f;
	}
	// a kind whose biomes alone decide grows on every ground its conditions allow; each plant is then kept or not by
	// the biome at its foot
	if (kind.biomeReplace)
	{
		if (kind.nearFreshWater > 0.0f && ground.freshWater - k_CellSize > kind.nearFreshWater)
		{
			return 0.0f;
		}
		return MeetsConditions(kind, ground.flags) ? 1.0f : 0.0f;
	}
	const auto grows = [&kind, &ground](uint32_t material, bool green) {
		// a material the land names with a ground the game has not (every one of the Japanese skirmish land's) is
		// taken, for a kind of green ground, as one of its grounds
		if (kind.greenGround && material >= k_ModSdkGrounds.size())
		{
			return green && MeetsConditions(kind, ground.flags);
		}
		return Grows(kind, material, ground.flags) && (!kind.greenGround || green);
	};
	if (kind.nearFreshWater > 0.0f && ground.freshWater - k_CellSize > kind.nearFreshWater)
	{
		return 0.0f;
	}
	const float drawnShare = std::clamp(ground.drawnShare, 0.0f, 1.0f);
	float share = 0.0f;
	if (grows(ground.material, ground.green))
	{
		share += 1.0f - drawnShare;
	}
	if (drawnShare > 0.0f && grows(ground.drawn, ground.drawnGreen))
	{
		share += drawnShare;
	}
	return share;
}

float mod_plants::BorderShare(glm::vec2 inCell, const std::array<bool, 9>& grows)
{
	// the distance, in cells, to the nearest neighbour that does not grow the kind: to its edge along x or z, or to its
	// corner for a neighbour across a corner
	float nearest = k_BorderFade;
	for (size_t i = 0; i < grows.size(); ++i)
	{
		if (i == 4 || grows.at(i))
		{
			continue;
		}
		const int dx = static_cast<int>(i % 3) - 1;
		const int dz = static_cast<int>(i / 3) - 1;
		const float alongX = dx < 0 ? inCell.x : (dx > 0 ? 1.0f - inCell.x : 0.0f);
		const float alongZ = dz < 0 ? inCell.y : (dz > 0 ? 1.0f - inCell.y : 0.0f);
		nearest = std::min(nearest, std::sqrt((alongX * alongX) + (alongZ * alongZ)));
	}
	return std::clamp(nearest / k_BorderFade, 0.0f, 1.0f);
}

float mod_plants::BlendedShare(glm::vec2 inCell, const std::array<float, 9>& shares)
{
	// the two middles along each of x and z about the place, and how far between them it lies
	const auto along = [](float at) {
		const float u = std::clamp(at, 0.0f, 1.0f);
		return u < 0.5f ? std::pair {-1, u + 0.5f} : std::pair {0, u - 0.5f};
	};
	const auto [firstX, tX] = along(inCell.x);
	const auto [firstZ, tZ] = along(inCell.y);
	const auto at = [&shares](int dx, int dz) { return shares.at(static_cast<size_t>(((dz + 1) * 3) + dx + 1)); };
	const float low = glm::mix(at(firstX, firstZ), at(firstX + 1, firstZ), tX);
	const float high = glm::mix(at(firstX, firstZ + 1), at(firstX + 1, firstZ + 1), tX);
	return glm::mix(low, high, tZ);
}

std::optional<glm::vec3> mod_plants::BlendedColour(glm::vec2 inCell, glm::vec2 world, const Around& around,
                                                   std::span<const LandMaterialInfo> materials)
{
	// the cell's corners: its own (at its x and z), then along x, along z and both, as Around orders its neighbours
	const auto colourOf = [&](size_t index) -> std::optional<glm::vec3> {
		const auto& painted = around.at(index).painted;
		return painted.has_value() ? mod_ground::DrawnColourAt(*painted, materials, world) : std::nullopt;
	};
	const auto a = colourOf(4);
	const auto b = colourOf(5);
	const auto c = colourOf(7);
	const auto d = colourOf(8);
	if (!a || !b || !c || !d)
	{
		return std::nullopt;
	}
	const glm::vec2 t = glm::clamp(inCell, glm::vec2(0.0f), glm::vec2(1.0f));
	return glm::mix(glm::mix(*a, *b, t.x), glm::mix(*c, *d, t.x), t.y);
}

glm::vec2 mod_plants::PatchPlace(glm::vec2 inCell, glm::vec2 world, uint64_t seed)
{
	// a value noise of the world's place, smoothed between its lattice's points, one for x and one for z
	const glm::vec2 at = world / k_PatchNoiseMetres;
	const glm::ivec2 corner(glm::floor(at));
	const glm::vec2 t = at - glm::vec2(corner);
	const glm::vec2 smooth = t * t * (3.0f - (2.0f * t));
	const auto noise = [&](uint64_t salt) {
		const auto value = [&](int x, int z) {
			return Fraction(Mix(seed ^ salt ^ (static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32U) ^
			                    static_cast<uint64_t>(static_cast<uint32_t>(z))),
			                0);
		};
		const float low = glm::mix(value(corner.x, corner.y), value(corner.x + 1, corner.y), smooth.x);
		const float high = glm::mix(value(corner.x, corner.y + 1), value(corner.x + 1, corner.y + 1), smooth.x);
		return glm::mix(low, high, smooth.y);
	};
	const glm::vec2 warp((noise(0x51ED27ULL) * 2.0f) - 1.0f, (noise(0xA3B1C5ULL) * 2.0f) - 1.0f);
	return glm::clamp(inCell + (warp * k_PatchWarp), glm::vec2(0.0f), glm::vec2(1.0f));
}

float mod_plants::PatchNoise(glm::vec2 world, float metres, uint64_t seed)
{
	const auto octave = [seed](glm::vec2 at, uint64_t salt) {
		const glm::ivec2 corner(glm::floor(at));
		const glm::vec2 t = at - glm::vec2(corner);
		const glm::vec2 smooth = t * t * (3.0f - (2.0f * t));
		const auto value = [&](int x, int z) {
			return Fraction(Mix(seed ^ salt ^ (static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32U) ^
			                    static_cast<uint64_t>(static_cast<uint32_t>(z))),
			                0);
		};
		const float low = glm::mix(value(corner.x, corner.y), value(corner.x + 1, corner.y), smooth.x);
		const float high = glm::mix(value(corner.x, corner.y + 1), value(corner.x + 1, corner.y + 1), smooth.x);
		return glm::mix(low, high, smooth.y);
	};
	const glm::vec2 at = world / std::max(metres, 0.5f);
	return (0.55f * octave(at, 0x1F3D5BULL)) + (0.3f * octave(at * 2.03f, 0x2C4E6AULL)) +
	       (0.15f * octave(at * 4.07f, 0x3B5F79ULL));
}

float mod_plants::PatchDensity(float noise, float mean)
{
	// gaps below the gap, the heart from the gap plus k_Rise; the gap set so that half the density is reached at the noise
	// a share `mean` of the land lies above (the noise about 0.5 on average): 0.32 for the library's mean of a half
	constexpr float k_Rise = 0.36f;
	constexpr float k_LibraryGap = 0.32f;
	const float gap = mean == k_PatchMean ? k_LibraryGap : (1.0f - std::clamp(mean, 0.05f, 0.95f)) - (k_Rise * 0.5f);
	const float t = std::clamp((noise - gap) / k_Rise, 0.0f, 1.0f);
	return t * t * (3.0f - (2.0f * t));
}

float mod_plants::PatchMetres(const Kind& kind, float metres)
{
	return metres * std::clamp(std::sqrt(std::max(kind.density, 0.0f) / 10.0f), 0.5f, 2.0f);
}

float mod_plants::PatchSize(float share)
{
	const float t = std::clamp(share, 0.0f, 1.0f);
	return 0.35f + (0.65f * t * t * (3.0f - (2.0f * t)));
}

float mod_plants::WaterlineShare(float metres, float reach)
{
	if (reach <= 0.0f)
	{
		return 1.0f;
	}
	const float full = reach * k_WaterlineFull;
	if (metres <= full)
	{
		return 1.0f;
	}
	return std::clamp((reach - metres) / (reach - full), 0.0f, 1.0f);
}

float mod_plants::WaterlineDistance(glm::vec2 inCell, const Around& around)
{
	if (around[4].freshWater <= 0.0f && !around[4].riverBed)
	{
		return 0.0f;
	}
	// to the edge of a fresh-water neighbour along x or z, or to its corner for one across a corner, as BorderShare
	std::optional<float> nearest;
	for (size_t i = 0; i < around.size(); ++i)
	{
		if (i == 4 || around.at(i).freshWater > 0.0f || around.at(i).riverBed)
		{
			continue;
		}
		const int dx = static_cast<int>(i % 3) - 1;
		const int dz = static_cast<int>(i / 3) - 1;
		const float alongX = dx < 0 ? inCell.x : (dx > 0 ? 1.0f - inCell.x : 0.0f);
		const float alongZ = dz < 0 ? inCell.y : (dz > 0 ? 1.0f - inCell.y : 0.0f);
		const float metres = k_CellSize * std::sqrt((alongX * alongX) + (alongZ * alongZ));
		nearest = std::min(nearest.value_or(metres), metres);
	}
	if (nearest.has_value())
	{
		return *nearest;
	}
	if (std::ranges::any_of(around, [](const Ground& ground) { return ground.riverBed; }))
	{
		return k_FarFromFreshWater;
	}
	return std::max(around[4].freshWater - k_CellSize, 0.0f);
}

mod_plants::RiverBedIndex mod_plants::RiverBedIndexOf(std::span<const glm::vec2> corners, float cellSize)
{
	RiverBedIndex index {.cellSize = cellSize};
	for (size_t i = 0; i + 2 < corners.size(); i += 3)
	{
		const PrintTriangle triangle {.a = corners[i], .b = corners[i + 1], .c = corners[i + 2]};
		const auto least = glm::min(glm::min(triangle.a, triangle.b), triangle.c) / cellSize;
		const auto most = glm::max(glm::max(triangle.a, triangle.b), triangle.c) / cellSize;
		const auto number = static_cast<uint32_t>(index.triangles.size());
		index.triangles.push_back(triangle);
		for (int x = std::max(0, static_cast<int>(std::floor(least.x))); x <= std::min(0xFFFF, static_cast<int>(most.x)); ++x)
		{
			for (int z = std::max(0, static_cast<int>(std::floor(least.y))); z <= std::min(0xFFFF, static_cast<int>(most.y));
			     ++z)
			{
				index.cells[(static_cast<uint32_t>(x) << 16U) | static_cast<uint32_t>(z)].push_back(number);
			}
		}
	}
	return index;
}

float mod_plants::DistanceToRiverBed(const RiverBedIndex& index, glm::vec2 place)
{
	float nearest = k_FarFromFreshWater;
	const int cellX = static_cast<int>(std::floor(place.x / index.cellSize));
	const int cellZ = static_cast<int>(std::floor(place.y / index.cellSize));
	for (int x = cellX - 1; x <= cellX + 1; ++x)
	{
		for (int z = cellZ - 1; z <= cellZ + 1; ++z)
		{
			if (x < 0 || z < 0 || x > 0xFFFF || z > 0xFFFF)
			{
				continue;
			}
			const auto found = index.cells.find((static_cast<uint32_t>(x) << 16U) | static_cast<uint32_t>(z));
			if (found == index.cells.end())
			{
				continue;
			}
			for (const auto number : found->second)
			{
				nearest = std::min(nearest, DistanceToTriangle(place, index.triangles[number]));
			}
		}
	}
	return nearest;
}

void mod_plants::PlantsOf(glm::u16vec2 cell, std::span<const Kind> kinds, uint32_t material, uint32_t flags, float density,
                          std::vector<Plant>& plants)
{
	Around around;
	around.fill(Ground {.material = material, .flags = flags});
	PlantsOf(cell, kinds, around, density, plants);
}

void mod_plants::PlantsOf(glm::u16vec2 cell, std::span<const Kind> kinds, const Around& around, float density,
                          std::vector<Plant>& plants)
{
	PlantsOf(cell, kinds, around, density, {}, plants);
}

bool mod_plants::PlantsOf(glm::u16vec2 cell, std::span<const Kind> kinds, const Around& around, float density,
                          const std::function<float(glm::vec2)>& riverBedDistance, std::vector<Plant>& plants,
                          float patchMetres, std::optional<size_t> onlyKind, uint32_t* candidates, uint32_t mostCandidates)
{
	const bool byRiverBed =
	    riverBedDistance && std::ranges::any_of(around, [](const Ground& ground) { return ground.riverBed; });
	const auto cellNumber = (static_cast<uint64_t>(cell.x) << 16U) | cell.y;
	const glm::vec2 corner(static_cast<float>(cell.x) * k_CellSize, static_cast<float>(cell.y) * k_CellSize);
	const size_t firstKind = onlyKind.value_or(0);
	const size_t endKind = onlyKind.has_value() ? std::min(*onlyKind + 1, kinds.size()) : kinds.size();
	for (size_t k = firstKind; k < endKind; ++k)
	{
		const auto& kind = kinds[k];
		std::array<bool, 9> grows {};
		std::array<float, 9> shares {};
		for (size_t i = 0; i < around.size(); ++i)
		{
			shares.at(i) = ShareOf(kind, around.at(i));
			grows.at(i) = shares.at(i) > 0.0f;
		}
		if (!grows[4])
		{
			continue;
		}
		// the most of the kind's share about the cell, its plants made for that and kept by the share blended at each
		// one's place (BlendedShare), so a patch runs on round between its cells
		const float most = std::ranges::max(shares);
		const bool even = std::ranges::all_of(shares, [&shares](float share) { return share == shares[4]; });
		const bool border = !std::ranges::all_of(grows, [](bool g) { return g; });
		const uint64_t kindSeed = Mix(KindNumber(kind.id));
		const uint64_t seed = Mix(cellNumber ^ kindSeed);
		// the whole plants, and one more for the fraction left as the hash falls
		// (with the patches' noise, more made where it is dense, as many over the land: its mean)
		// (a kind's own patches, `patch`, in place of the library's size and mean)
		const float span = kind.patchMetres > 0.0f ? kind.patchMetres
		                   : patchMetres > 0.0f    ? PatchMetres(kind, patchMetres)
		                                           : 0.0f;
		const float mean = kind.patchMean > 0.0f ? kind.patchMean : k_PatchMean;
		const float wanted = kind.density * std::clamp(density, 0.0f, 1.0f) * most / (span > 0.0f ? mean : 1.0f);
		auto count = static_cast<uint32_t>(wanted);
		if (Fraction(seed, 0) < wanted - static_cast<float>(count))
		{
			++count;
		}
		const uint32_t first = candidates != nullptr ? *candidates : 0U;
		for (uint32_t n = first; n < count; ++n)
		{
			// a part's most made: the rest from the next candidate on
			if (candidates != nullptr && n - first >= mostCandidates)
			{
				*candidates = n;
				return false;
			}
			const uint64_t hash = Mix(seed + n + 1);
			const uint64_t more = Mix(hash);
			const glm::vec2 inCell(Fraction(hash, 0), Fraction(hash, 24));
			// near a ground the kind does not grow on, and where its share about the cell differs, kept by the hash with
			// the share its place gives, read at its place moved by the patches' noise
			// and by the patches' noise at its place in the world, which leads how much grows there
			float patch = 1.0f;
			if (border || !even)
			{
				const auto place = PatchPlace(inCell, corner + inCell * k_CellSize, kindSeed);
				patch = (border ? BorderShare(place, grows) : 1.0f) * (even ? 1.0f : BlendedShare(place, shares) / most);
			}
			// (the noise read only for a plant its hash keeps by the rest)
			const float keep = Fraction(Mix(more), 0);
			if (span > 0.0f && keep < patch)
			{
				patch *= PatchDensity(PatchNoise(corner + inCell * k_CellSize, span, kindSeed), mean);
			}
			if (patch < 1.0f && !(keep < patch))
			{
				continue;
			}
			// a kind by fresh water, kept by a hash of its own with the share its distance from the waterline gives
			float byWater = 1.0f;
			if (kind.nearFreshWater > 0.0f)
			{
				float metres = WaterlineDistance(inCell, around);
				if (byRiverBed)
				{
					metres = std::min(metres, riverBedDistance(corner + inCell * k_CellSize));
				}
				byWater = WaterlineShare(metres, kind.nearFreshWater);
			}
			if (byWater < 1.0f && !(Fraction(Mix(more ^ 0x9E3779B97F4A7C15ULL), 0) < byWater))
			{
				continue;
			}
			// its lean, from a hash of its own (the other draws stay as they were)
			const uint64_t lean = Mix(more ^ 0x6C8E9CF570932BD5ULL);
			const uint64_t pick = Mix(more ^ 0x2545F4914F6CDD1DULL);
			plants.push_back(Plant {
			    .kind = k,
			    .position = corner + inCell * k_CellSize,
			    .height =
			        (kind.least + ((kind.most - kind.least) * Fraction(more, 0))) * (patch < 1.0f ? PatchSize(patch) : 1.0f),
			    .turn = Fraction(more, 24),
			    .shade = static_cast<uint8_t>((hash >> 48U) & 0xFFU),
			    .lean = glm::vec2((Fraction(lean, 0) * 2.0f) - 1.0f, (Fraction(lean, 24) * 2.0f) - 1.0f) * k_MostLean,
			    .pick = Fraction(pick, 0),
			});
		}
	}
	if (candidates != nullptr)
	{
		*candidates = 0;
	}
	return true;
}

Around mod_plants::AroundOf(glm::u16vec2 cell, const LandReads& land, int freshWaterReach)
{
	Around around;
	for (int dz = -1; dz <= 1; ++dz)
	{
		for (int dx = -1; dx <= 1; ++dx)
		{
			const int x = cell.x + dx;
			const int z = cell.y + dz;
			const glm::u16vec2 at = x < 0 || z < 0 || x > 0xFFFF || z > 0xFFFF ? cell : glm::u16vec2(x, z);
			auto& ground = around.at(static_cast<size_t>(((dz + 1) * 3) + dx + 1));
			ground = {.material = land.material(at)};
			const auto* landCell = land.cell(at);
			if (landCell == nullptr)
			{
				continue;
			}
			ground.flags = mod_ground::FlagsOf(*landCell);
			// the two materials the land draws the cell with, each with its share and whether it is green; under deep
			// snow, the snow alone
			const auto drawn = mod_ground::DrawnOf(
			    *landCell, mod_ground::DrawnEntry(land.altitude(*landCell), land.noise ? land.noise(at) : uint8_t {0}),
			    land.countries, land.materials);
			if (ground.material == drawn.second)
			{
				ground.drawn = drawn.first;
				ground.drawnShare = drawn.firstShare;
				ground.green = GreenGround(drawn.secondColour);
				ground.drawnGreen = GreenGround(drawn.firstColour);
			}
			// the materials drawn at its corner, for the biomes at the plants' feet
			ground.painted = drawn;
			// and their words, for the kinds that grow by them
			const auto wordsOf = [&land](const std::optional<size_t>& index) {
				return index.has_value() && *index < land.words.size() ? land.words[*index] : MaterialWord {};
			};
			ground.firstWords = wordsOf(drawn.firstIndex);
			ground.secondWords = wordsOf(drawn.secondIndex);
		}
	}
	// whether the sea is near the cell, by the reads' map (SeaNearMapOf, made once a land); none without one
	around.at(4).nearSea = land.seaNear && land.seaNear(cell);
	// how near fresh water the cell and its neighbours are, for the kinds that ask
	if (freshWaterReach > 0)
	{
		// the land's fresh-water map when the reads keep one (its bodies cut off from the sea and its rivers), else the
		// cells of the fresh-water ambient types
		const auto distances = mod_ground::FreshWaterNear(
		    [&land, cell](int dx, int dz) {
			    const int x = cell.x + dx;
			    const int z = cell.y + dz;
			    if (x < 0 || z < 0 || x > 0xFFFF || z > 0xFFFF)
			    {
				    return false;
			    }
			    const glm::u16vec2 at(static_cast<uint16_t>(x), static_cast<uint16_t>(z));
			    if (land.freshWater)
			    {
				    return land.freshWater(at);
			    }
			    const auto* landCell = land.cell(at);
			    return landCell != nullptr && mod_ground::IsFreshWater(mod_ground::FlagsOf(*landCell));
		    },
		    freshWaterReach, k_FarFromFreshWater);
		for (size_t i = 0; i < around.size(); ++i)
		{
			around.at(i).freshWater = distances.at(i);
		}
		// and which of them a river bed lies over
		if (land.riverBed)
		{
			for (int dz = -1; dz <= 1; ++dz)
			{
				for (int dx = -1; dx <= 1; ++dx)
				{
					const int x = cell.x + dx;
					const int z = cell.y + dz;
					auto& ground = around.at(static_cast<size_t>(((dz + 1) * 3) + dx + 1));
					ground.riverBed = x >= 0 && z >= 0 && x <= 0xFFFF && z <= 0xFFFF &&
					                  land.riverBed(glm::u16vec2(static_cast<uint16_t>(x), static_cast<uint16_t>(z)));
				}
			}
		}
	}
	return around;
}

std::vector<bool> mod_plants::RiverBedMapOf(std::span<const glm::vec2> riverBeds, int side)
{
	std::vector<mod_water::Cell> cells(static_cast<size_t>(std::max(side, 0)) * static_cast<size_t>(std::max(side, 0)));
	mod_water::MarkRiverBeds(cells, side, riverBeds, k_CellSize);
	std::vector<bool> beds(cells.size());
	for (size_t i = 0; i < cells.size(); ++i)
	{
		beds[i] = cells[i].riverBed;
	}
	return beds;
}

bool mod_plants::VolcanicLandOf(const LandReads& land)
{
	const auto side = static_cast<uint16_t>(std::clamp(land.side, 0, 0xFFFF));
	constexpr uint16_t k_Every = 4;
	uint32_t volcanic = 0;
	uint32_t counted = 0;
	for (uint16_t x = 0; x < side; x += k_Every)
	{
		for (uint16_t z = 0; z < side; z += k_Every)
		{
			const auto* cell = land.cell({x, z});
			if (cell == nullptr)
			{
				continue;
			}
			const auto altitude = std::min<uint16_t>(land.altitude(*cell), 255);
			if (altitude <= land_heights::k_SeaLevelAltitude || (mod_ground::FlagsOf(*cell) & k_ModSdkGroundWater) != 0)
			{
				continue;
			}
			const auto drawn = mod_ground::DrawnOf(
			    *cell, mod_ground::DrawnEntry(land.altitude(*cell), land.noise ? land.noise({x, z}) : uint8_t {0}),
			    land.countries, land.materials);
			const glm::vec2 middle((static_cast<float>(x) + 0.5f) * k_CellSize, (static_cast<float>(z) + 0.5f) * k_CellSize);
			if (const auto colour = mod_ground::DrawnColourAt(drawn, land.materials, middle); colour.has_value())
			{
				++counted;
				volcanic += mod_biomes::IsVolcanic(*colour) ? 1U : 0U;
			}
		}
	}
	return mod_biomes::IsVolcanicLand(volcanic, counted);
}

std::vector<bool> mod_plants::SeaNearMapOf(const LandReads& land)
{
	const int side = std::max(land.side, 0);
	constexpr int k_Reach = static_cast<int>(mod_biomes::k_SeaShoreDistance / 10.0f);
	std::vector<bool> sea(static_cast<size_t>(side) * side, false);
	for (int x = 0; x < side; ++x)
	{
		for (int z = 0; z < side; ++z)
		{
			const glm::u16vec2 at(static_cast<uint16_t>(x), static_cast<uint16_t>(z));
			const auto* landCell = land.cell(at);
			if (landCell == nullptr)
			{
				sea[(static_cast<size_t>(x) * side) + z] = true;
				continue;
			}
			const bool fresh = land.freshWater ? land.freshWater(at) : mod_ground::IsFreshWater(mod_ground::FlagsOf(*landCell));
			sea[(static_cast<size_t>(x) * side) + z] = !fresh && land.altitude(*landCell) <= land_heights::k_SeaLevelAltitude;
		}
	}
	// spread k_Reach cells along z, then along x
	const auto spread = [side](const std::vector<bool>& from, bool alongZ) {
		std::vector<bool> to(from.size(), false);
		for (int x = 0; x < side; ++x)
		{
			for (int z = 0; z < side; ++z)
			{
				for (int d = -k_Reach; d <= k_Reach; ++d)
				{
					const int ox = alongZ ? x : x + d;
					const int oz = alongZ ? z + d : z;
					if (ox >= 0 && oz >= 0 && ox < side && oz < side && from[(static_cast<size_t>(ox) * side) + oz])
					{
						to[(static_cast<size_t>(x) * side) + z] = true;
						break;
					}
				}
			}
		}
		return to;
	};
	return spread(spread(sea, true), false);
}

bool mod_plants::DesertLandOf(const LandReads& land)
{
	const auto side = static_cast<uint16_t>(std::clamp(land.side, 0, 0xFFFF));
	constexpr uint16_t k_Every = 4;
	uint32_t desert = 0;
	uint32_t counted = 0;
	for (uint16_t x = 0; x < side; x += k_Every)
	{
		for (uint16_t z = 0; z < side; z += k_Every)
		{
			const auto* cell = land.cell({x, z});
			if (cell == nullptr)
			{
				continue;
			}
			const auto altitude = std::min<uint16_t>(land.altitude(*cell), 255);
			if (altitude <= land_heights::k_SeaLevelAltitude || (mod_ground::FlagsOf(*cell) & k_ModSdkGroundWater) != 0)
			{
				continue;
			}
			++counted;
			if (static_cast<float>(altitude) >= mod_biomes::k_MountainAltitude || (land.seaNear && land.seaNear({x, z})))
			{
				continue;
			}
			const auto drawn = mod_ground::DrawnOf(
			    *cell, mod_ground::DrawnEntry(land.altitude(*cell), land.noise ? land.noise({x, z}) : uint8_t {0}),
			    land.countries, land.materials);
			const glm::vec2 middle((static_cast<float>(x) + 0.5f) * k_CellSize, (static_cast<float>(z) + 0.5f) * k_CellSize);
			if (const auto colour = mod_ground::DrawnColourAt(drawn, land.materials, middle); colour.has_value())
			{
				desert += mod_biomes::MeasuresOf(*colour).sand >= 0.5f ? 1U : 0U;
			}
		}
	}
	return mod_biomes::IsDesertLand(desert, counted);
}

std::vector<bool> mod_plants::FreshWaterMapOf(const LandReads& land, const mod_water::Rules& rules,
                                              std::span<const glm::vec2> riverBeds)
{
	const int side = std::max(land.side, 0);
	std::vector<mod_water::Cell> cells(static_cast<size_t>(side) * side);
	for (int x = 0; x < side; ++x)
	{
		for (int z = 0; z < side; ++z)
		{
			const auto* landCell = land.cell(glm::u16vec2(static_cast<uint16_t>(x), static_cast<uint16_t>(z)));
			if (landCell == nullptr)
			{
				continue;
			}
			const auto flags = mod_ground::FlagsOf(*landCell);
			cells.at((static_cast<size_t>(x) * side) + static_cast<size_t>(z)) = {
			    .onLand = true,
			    .low = (flags & k_ModSdkGroundWater) != 0 || land.altitude(*landCell) <= land_heights::k_SeaLevelAltitude,
			    .freshAmbient = mod_ground::IsFreshWater(flags)};
		}
	}
	mod_water::MarkRiverBeds(cells, side, riverBeds, 10.0f);
	return mod_water::FreshWaterOf(cells, side, rules);
}

PlantFoot mod_plants::KeptPlantFoot(const Kind& kind, const Plant& plant, glm::u16vec2 cell, const Around& around,
                                    const LandReads& land, std::span<const std::vector<bool>> figures)
{
	// a kind of desert lands (the cacti) nowhere else
	if ((kind.desertLand && !land.desertLand) || (kind.notDesertLand && land.desertLand))
	{
		return {.why = PlantDrop::Biome, .height = 0.0f};
	}
	// a drawing painted in a material's own texture: its figure boxes, each of the cell's two materials by its share
	const auto* landCell = land.cell(cell);
	std::optional<mod_ground::DrawnMaterials> painted;
	if (landCell != nullptr)
	{
		// the materials the land draws there, through its noise (mod_ground::DrawnEntry)
		painted = mod_ground::DrawnOf(
		    *landCell, mod_ground::DrawnEntry(land.altitude(*landCell), land.noise ? land.noise(cell) : uint8_t {0}),
		    land.countries, land.materials);
	}
	const auto figureShareAt = [&](glm::vec2 place) {
		if (!painted.has_value() || !painted->firstIndex.has_value() || !painted->secondIndex.has_value())
		{
			return 0.0f;
		}
		const auto onFigure = [&](size_t index) {
			return index < figures.size() && mod_ground::OnFigure(figures[index], place);
		};
		return (onFigure(*painted->firstIndex) ? painted->firstShare : 0.0f) +
		       (onFigure(*painted->secondIndex) ? 1.0f - painted->firstShare : 0.0f);
	};
	// none on a figure painted in a material, by the share the cell draws it with (each plant by its own turn)
	if (plant.turn < figureShareAt(plant.position))
	{
		return {.why = PlantDrop::Figure};
	}
	const float ground = land.heightAt(plant.position);
	// none on the sea's surface, where the land is flattened to the water's level
	// on the sea's surface: none, but a kind's share in the shallows on the land flattened to the water's level
	if (!AboveTheSea(ground) && !KeptInShallows(kind, plant.turn, around.at(4).flags))
	{
		return {.why = PlantDrop::Sea, .height = ground};
	}
	const auto p = plant.position;
	// the colour its biome is read by: its cell's corners' blended as the land draws them, so a biome's edge follows
	// the ground's (else the colour of its cell's own corner)
	const auto biomeColour = [&]() -> std::optional<glm::vec3> {
		const glm::vec2 inCell = (p / k_CellSize) - glm::vec2(cell);
		if (const auto blended = BlendedColour(inCell, p, around, land.materials); blended.has_value())
		{
			return blended;
		}
		return painted.has_value() ? mod_ground::DrawnColourAt(*painted, land.materials, p) : std::nullopt;
	};
	const auto slopeAtFoot = [&land, p]() {
		return SlopeDegrees({land.heightAt({p.x - 0.5f, p.y}), land.heightAt({p.x + 0.5f, p.y})},
		                    {land.heightAt({p.x, p.y - 0.5f}), land.heightAt({p.x, p.y + 0.5f})});
	};
	// none on ground steeper than its kind's max_slope, from the land's heights half a metre either side
	if (kind.maxSlope < 90.0f && !GrowsOnSlope(kind, slopeAtFoot()))
	{
		return {.why = PlantDrop::Slope, .height = ground};
	}
	// fewer, evenly, from its slope_full to its max_slope
	if (kind.slopeFull < kind.maxSlope && !KeptOnSlope(kind, slopeAtFoot(), p))
	{
		return {.why = PlantDrop::Slope, .height = ground};
	}
	// a kind of words: its cell's words decided where it grows; no biome is read by colour
	if (kind.ByWords())
	{
		return {.why = PlantDrop::Kept, .height = ground};
	}
	// a kind of some biomes only where the place at its foot is one of them: the colour the land draws there (the
	// cell's two materials at the foot, mixed by their shares, no light), the cell's altitude, the slope at the foot,
	// its water, coast and ambient type, how near fresh water it is, and the climates' temperature at the foot (no
	// storm's in it) when the land has climates
	// (and a kind of any biome nowhere volcanic: that ground is bare but for the kinds that name it; on a volcanic land
	// its generic ground too)
	if (kind.biomes.none() && painted.has_value())
	{
		if (const auto colour = biomeColour(); colour.has_value())
		{
			bool volcanic = mod_biomes::IsVolcanic(*colour);
			if (!volcanic && land.volcanicLand)
			{
				const auto temperature = land.temperatureAt ? land.temperatureAt({p.x, ground, p.y}) : std::optional<float> {};
				auto place = PlaceOf(*colour, static_cast<float>(std::min<uint16_t>(land.altitude(*landCell), 255)),
				                     slopeAtFoot(), around.at(4).freshWater, around.at(4).flags, temperature);
				place.volcanicLand = true;
				place.nearSea = around.at(4).nearSea;
				volcanic = mod_biomes::BiomeOf(place) == mod_biomes::Biome::Volcanic;
			}
			if (volcanic)
			{
				return {.why = PlantDrop::Biome, .height = ground};
			}
		}
	}
	if (kind.biomes.any() && painted.has_value())
	{
		if (const auto colour = biomeColour(); colour.has_value())
		{
			const auto temperature = land.temperatureAt ? land.temperatureAt({p.x, ground, p.y}) : std::optional<float> {};
			auto place = PlaceOf(*colour, static_cast<float>(std::min<uint16_t>(land.altitude(*landCell), 255)), slopeAtFoot(),
			                     around.at(4).freshWater, around.at(4).flags, temperature);
			place.volcanicLand = land.volcanicLand;
			place.nearSea = around.at(4).nearSea;
			if (!kind.biomes.test(static_cast<size_t>(mod_biomes::BiomeOf(place))))
			{
				return {.why = PlantDrop::Biome, .height = ground};
			}
		}
	}
	return {.why = PlantDrop::Kept, .height = ground};
}
