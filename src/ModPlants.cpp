/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModPlants.h"

#include <algorithm>
#include <array>

#include "ModSdk/ModSdkScripts.h"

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
                                         int64_t density, int64_t sizeLeast, int64_t sizeMost, std::string& error, bool flat)
{
	Kind kind {.id = std::string(mod) + ":" + std::string(name),
	           .mod = std::string(mod),
	           .texture = std::string(texture),
	           .mesh = std::string(mesh),
	           .density = static_cast<uint32_t>(std::max<int64_t>(density, 0)),
	           .least = static_cast<float>(sizeLeast) / 1000.0f,
	           .most = static_cast<float>(sizeMost) / 1000.0f,
	           .flat = flat && !texture.empty()};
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

bool mod_plants::Grows(const Kind& kind, uint32_t material, uint32_t flags)
{
	if (material >= kind.grounds.size() || !kind.grounds.test(material))
	{
		return false;
	}
	const bool anyCondition = kind.nearWater || kind.nearCoast || kind.nearAmbients.any();
	if (!anyCondition)
	{
		return true;
	}
	const auto ambient = (flags >> k_ModSdkAmbientShift) & 0xFU;
	return (kind.nearWater && (flags & k_ModSdkGroundWater) != 0) || (kind.nearCoast && (flags & k_ModSdkGroundCoast) != 0) ||
	       (ambient < kind.nearAmbients.size() && kind.nearAmbients.test(ambient));
}

void mod_plants::PlantsOf(glm::u16vec2 cell, std::span<const Kind> kinds, uint32_t material, uint32_t flags, float density,
                          std::vector<Plant>& plants)
{
	const auto cellNumber = (static_cast<uint64_t>(cell.x) << 16U) | cell.y;
	const glm::vec2 corner(static_cast<float>(cell.x) * k_CellSize, static_cast<float>(cell.y) * k_CellSize);
	for (size_t k = 0; k < kinds.size(); ++k)
	{
		const auto& kind = kinds[k];
		if (!Grows(kind, material, flags))
		{
			continue;
		}
		const uint64_t seed = Mix(cellNumber ^ Mix(KindNumber(kind.id)));
		// the whole plants, and one more for the fraction left as the hash falls
		const float wanted = static_cast<float>(kind.density) * std::clamp(density, 0.0f, 1.0f);
		auto count = static_cast<uint32_t>(wanted);
		if (Fraction(seed, 0) < wanted - static_cast<float>(count))
		{
			++count;
		}
		for (uint32_t n = 0; n < count; ++n)
		{
			const uint64_t hash = Mix(seed + n + 1);
			const uint64_t more = Mix(hash);
			plants.push_back(Plant {
			    .kind = k,
			    .position = corner + glm::vec2(Fraction(hash, 0), Fraction(hash, 24)) * k_CellSize,
			    .height = kind.least + ((kind.most - kind.least) * Fraction(more, 0)),
			    .turn = Fraction(more, 24),
			    .shade = static_cast<uint8_t>((hash >> 48U) & 0xFFU),
			});
		}
	}
}
