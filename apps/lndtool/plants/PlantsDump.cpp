/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "PlantsDump.h"

#include <cmath>
#include <cstdint>
#include <cstdio>

#include <algorithm>
#include <array>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <LNDFile.h>
#include <glm/common.hpp>

#include "LandTextures.h"
#include "ModNatureGround.h"
#include "ModNatureHabitat.h"
#include "ModNaturePlacement.h"

// glwtool's copy of nlohmann's single header
#include "../../glwtool/json.hpp"

using namespace openblack;
namespace ground = openblack::mod_nature::ground;
namespace habitat = openblack::mod_nature::habitat;
namespace placement = openblack::mod_nature::placement;
using Json = nlohmann::json;

namespace
{
/// A number of an object into `value`, left as it is when the key is absent or null; false (with why) when it is there
/// and not a number
bool NumberOf(const Json& object, const char* key, float& value, std::string& error)
{
	if (!object.is_object() || !object.contains(key) || object[key].is_null())
	{
		return true;
	}
	if (!object[key].is_number())
	{
		error = std::string("the kind's ") + key + " is not a number";
		return false;
	}
	value = object[key].get<float>();
	return true;
}

bool SeedOf(const Json& object, const char* key, uint32_t& value, std::string& error)
{
	if (!object.is_object() || !object.contains(key) || object[key].is_null())
	{
		return true;
	}
	if (!object[key].is_number_unsigned() && !object[key].is_number_integer())
	{
		error = std::string("the kind's ") + key + " is not a whole number";
		return false;
	}
	value = static_cast<uint32_t>(object[key].get<int64_t>());
	return true;
}

/// A range's end: absent or null for open
bool EndOf(const Json& object, const char* key, std::optional<float>& value, std::string& error)
{
	if (!object.is_object() || !object.contains(key))
	{
		return true;
	}
	if (object[key].is_null())
	{
		value.reset();
		return true;
	}
	float number = 0.0f;
	if (!NumberOf(object, key, number, error))
	{
		return false;
	}
	value = number;
	return true;
}

bool RangeOf(const Json& kind, const char* key, habitat::EasedRange& range, std::string& error)
{
	if (!kind.contains(key))
	{
		return true;
	}
	const auto& object = kind[key];
	if (!object.is_object())
	{
		error = std::string("the kind's ") + key + " is not an object";
		return false;
	}
	return EndOf(object, "min", range.min, error) && EndOf(object, "max", range.max, error) &&
	       NumberOf(object, "ease", range.ease, error);
}

/// The kind's habitat and placement from its JSON; growth by material index, a key matched against the land's materials
bool KindOf(const Json& kind, const lnd::LNDFile& file, habitat::Habitat& out, placement::PlacementRule& rule,
            placement::SizeRule& size, std::string& name, std::string& error)
{
	if (!kind.is_object() || !kind.contains("grows_on") || !kind["grows_on"].is_object())
	{
		error = "the kind has no grows_on object";
		return false;
	}
	const auto& materials = file.GetMaterials();
	out.growth.assign(materials.size(), 0.0f);
	std::vector<std::string> keys;
	keys.reserve(materials.size());
	for (const auto& material : materials)
	{
		keys.push_back(land_textures::KeyOf(material));
	}
	for (const auto& [key, value] : kind["grows_on"].items())
	{
		if (!value.is_number())
		{
			error = "grows_on " + key + " is not a number";
			return false;
		}
		const float growth = std::clamp(value.get<float>(), 0.0f, 1.0f);
		bool found = false;
		for (size_t i = 0; i < keys.size(); ++i)
		{
			if (keys[i] == key || std::to_string(i) == key)
			{
				out.growth[i] = growth;
				found = true;
			}
		}
		if (!found)
		{
			error = "grows_on " + key + " names no material of the land";
			return false;
		}
	}
	name = kind.contains("kind") && kind["kind"].is_string() ? kind["kind"].get<std::string>() : "kind";
	out.kindSeed = habitat::KindSeed(name);
	rule.kindSeed = out.kindSeed;
	float variants = 1.0f;
	if (!NumberOf(kind, "density", rule.density, error) || !NumberOf(kind, "variants", variants, error) ||
	    !RangeOf(kind, "altitude", out.altitude, error) || !RangeOf(kind, "slope", out.slope, error))
	{
		return false;
	}
	rule.variants = static_cast<uint8_t>(std::clamp(variants, 0.0f, 255.0f));
	if (kind.contains("shore") && !NumberOf(kind["shore"], "ramp", out.shoreRamp, error))
	{
		return false;
	}
	if (kind.contains("patches"))
	{
		const auto& patches = kind["patches"];
		if (!NumberOf(patches, "wavelength", out.patches.wavelength, error) ||
		    !NumberOf(patches, "coverage", out.patches.coverage, error) ||
		    !NumberOf(patches, "softness", out.patches.softness, error))
		{
			return false;
		}
	}
	if (kind.contains("softening"))
	{
		const auto& softening = kind["softening"];
		auto& to = out.softening;
		if (softening.contains("warps"))
		{
			if (!softening["warps"].is_array())
			{
				error = "the kind's softening warps are not a list";
				return false;
			}
			to.warps.clear();
			for (const auto& layer : softening["warps"])
			{
				habitat::WarpLayer warp;
				if (!NumberOf(layer, "amplitude", warp.amplitude, error) ||
				    !NumberOf(layer, "wavelength", warp.wavelength, error) || !SeedOf(layer, "seed", warp.seed, error))
				{
					return false;
				}
				to.warps.push_back(warp);
			}
		}
		if (!NumberOf(softening, "fringe_blur", to.fringeBlur, error) ||
		    !NumberOf(softening, "fringe_noise_amplitude", to.fringeNoiseAmplitude, error) ||
		    !NumberOf(softening, "fringe_noise_wavelength", to.fringeNoiseWavelength, error) ||
		    !SeedOf(softening, "fringe_noise_seed", to.fringeNoiseSeed, error))
		{
			return false;
		}
	}
	if (kind.contains("size") &&
	    (!NumberOf(kind["size"], "edge", size.edge, error) || !NumberOf(kind["size"], "full", size.full, error)))
	{
		return false;
	}
	return true;
}
} // namespace

bool lnd::plants_dump::Dump(const Options& options, std::string& error, size_t& candidates, size_t& kept)
{
	candidates = 0;
	kept = 0;
	if (!(options.max.x > options.min.x) || !(options.max.y > options.min.y))
	{
		error = "the box is empty";
		return false;
	}
	const auto file = std::make_unique<LNDFile>();
	if (const auto result = file->Open(options.land); result != LNDResult::Success)
	{
		error = std::string("cannot read ") + options.land.generic_string() + ": " + std::string(ResultToStr(result));
		return false;
	}
	std::ifstream kindStream(options.kind, std::ios::binary);
	if (!kindStream)
	{
		error = "cannot read " + options.kind.generic_string();
		return false;
	}
	const auto kindJson = Json::parse(kindStream, nullptr, false);
	if (kindJson.is_discarded())
	{
		error = options.kind.generic_string() + " is not JSON";
		return false;
	}
	habitat::Habitat kind;
	placement::PlacementRule rule;
	placement::SizeRule size;
	std::string name;
	if (!KindOf(kindJson, *file, kind, rule, size, name, error))
	{
		return false;
	}
	const auto area = static_cast<double>(options.max.x - options.min.x) * static_cast<double>(options.max.y - options.min.y);
	const double side = placement::CellSide(rule.density);
	if (area / (side * side) > static_cast<double>(k_MostCandidates))
	{
		error = "the box holds more than " + std::to_string(k_MostCandidates) + " candidates at this density";
		return false;
	}

	const auto land = ground::GroundOfFile(*file);
	const auto sources = land.Sources();
	std::ofstream stream(options.out, std::ios::binary);
	if (!stream)
	{
		error = "cannot write " + options.out.generic_string();
		return false;
	}
	stream << "# land\t" << options.land.filename().generic_string() << "\n";
	stream << "# kind\t" << name << "\tseed\t" << rule.kindSeed << "\tdensity\t" << rule.density << "\n";
	stream << "x\tz\tscale\tp\th\tvariant\trotation\n";
	// block by block, as the game will place them: each block's box cut to the asked box
	std::array<char, 160> line {};
	for (const auto& box : placement::BlockPartsOf({.min = options.min, .max = options.max}))
	{
		candidates += placement::CandidatesIn(rule, box).size();
		for (const auto& plant : placement::PlaceOnGround(sources, kind, rule, box))
		{
			const int length = std::snprintf(line.data(), line.size(), "%.3f\t%.3f\t%.4f\t%.6f\t%.6f\t%u\t%.4f\n", plant.pos.x,
			                                 plant.pos.y, placement::SizeFactor(size, plant.h), plant.p, plant.h,
			                                 static_cast<unsigned>(plant.variant), plant.rotation);
			if (length > 0)
			{
				stream.write(line.data(), std::min<std::streamsize>(length, static_cast<std::streamsize>(line.size()) - 1));
			}
			++kept;
		}
	}
	if (!stream)
	{
		error = "cannot write " + options.out.generic_string();
		return false;
	}
	return true;
}
