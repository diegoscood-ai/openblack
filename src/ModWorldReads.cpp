/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModWorldReads.h"

#include <glm/common.hpp>

#include "ModNatureLand.h"

using namespace openblack;

mod_world::Reading mod_world::ReadingOf(const Inputs& inputs)
{
	Reading reading {.slope = mod_nature_land::SlopeDegrees(inputs.heightsAlongX, inputs.heightsAlongZ),
	                 .altitude = inputs.altitude,
	                 .freshWater = inputs.freshWater,
	                 .flags = inputs.flags};
	if (inputs.drawn.has_value() && inputs.drawn->firstIndex.has_value() && inputs.drawn->secondIndex.has_value())
	{
		// the colour the land draws there, the plants' own read (mod_ground::DrawnColourAt)
		reading.colour = mod_ground::DrawnColourAt(*inputs.drawn, inputs.materials, inputs.point).value_or(glm::vec3(0.0f));
		const auto onFigure = [&inputs](const std::vector<bool>* boxes) {
			return boxes != nullptr && !boxes->empty() && mod_ground::OnFigure(*boxes, inputs.point);
		};
		reading.figureShare = (onFigure(inputs.firstFigure) ? inputs.drawn->firstShare : 0.0f) +
		                      (onFigure(inputs.secondFigure) ? 1.0f - inputs.drawn->firstShare : 0.0f);
	}
	reading.measures = mod_biomes::MeasuresOf(reading.colour);
	auto place = mod_nature_land::PlaceOf(reading.colour, reading.altitude, reading.slope, reading.freshWater, reading.flags);
	place.volcanicLand = inputs.volcanicLand;
	reading.biome = mod_biomes::BiomeOf(place);
	// a retexture mod's words for the material drawn most there: its biome and its ground, for the mods' reads only
	if (inputs.drawn.has_value() && inputs.drawn->firstIndex.has_value() && inputs.drawn->secondIndex.has_value())
	{
		const size_t most = inputs.drawn->firstShare >= 0.5f ? *inputs.drawn->firstIndex : *inputs.drawn->secondIndex;
		if (most < inputs.wordBiomes.size() && inputs.wordBiomes[most] >= 0)
		{
			reading.biome = static_cast<mod_biomes::Biome>(inputs.wordBiomes[most]);
		}
		if (most < inputs.wordGrounds.size() && inputs.wordGrounds[most] >= 0)
		{
			reading.ground = static_cast<uint32_t>(inputs.wordGrounds[most]);
		}
		if (most < inputs.biomeWords.size() && inputs.biomeWords[most] >= 0)
		{
			reading.biomeWord = static_cast<uint32_t>(inputs.biomeWords[most]);
		}
		if (most < inputs.groundWords.size() && inputs.groundWords[most] >= 0)
		{
			reading.groundWord = static_cast<uint32_t>(inputs.groundWords[most]);
		}
	}
	return reading;
}
