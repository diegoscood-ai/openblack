/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "GroundDump.h"

#include <cmath>
#include <cstdio>

#include <algorithm>
#include <array>
#include <fstream>
#include <memory>
#include <string>

#include <LNDFile.h>

#include "LandTextures.h"
#include "ModNatureGround.h"

using namespace openblack;
namespace ground = openblack::mod_nature::ground;

bool lnd::ground_dump::Dump(const std::filesystem::path& land, const std::filesystem::path& out, const Box& box,
                            std::string& error, size_t& rows)
{
	rows = 0;
	if (!(box.step > 0.0f) || !(box.max.x >= box.min.x) || !(box.max.y >= box.min.y))
	{
		error = "the box is empty or the step is not above 0";
		return false;
	}
	const auto columns = static_cast<size_t>(std::floor((box.max.x - box.min.x) / box.step)) + 1;
	const auto lines = static_cast<size_t>(std::floor((box.max.y - box.min.y) / box.step)) + 1;
	if (columns * lines > k_MostSamples)
	{
		error = "the box holds more than " + std::to_string(k_MostSamples) + " samples at this step";
		return false;
	}
	const auto file = std::make_unique<LNDFile>();
	if (const auto result = file->Open(land); result != LNDResult::Success)
	{
		error = std::string("cannot read ") + land.generic_string() + ": " + std::string(ResultToStr(result));
		return false;
	}
	auto ground = ground::GroundOfFile(*file);
	ground.warp.amplitude = box.warp;
	const auto sources = ground.Sources();

	std::ofstream stream(out, std::ios::binary);
	if (!stream)
	{
		error = "cannot write " + out.generic_string();
		return false;
	}
	stream << "# land\t" << land.filename().generic_string() << "\n";
	const auto& materials = file->GetMaterials();
	for (size_t i = 0; i < materials.size(); ++i)
	{
		stream << "# material\t" << i << "\t" << land_textures::KeyOf(materials[i]) << "\n";
	}
	stream << "x\tz\ton_land\tm0\tw0\tm1\tw1\tm2\tw2\tleft_out\tclear\theight\tslope\tshore\n";
	std::array<char, 256> line {};
	for (size_t j = 0; j < lines; ++j)
	{
		for (size_t i = 0; i < columns; ++i)
		{
			const glm::vec2 point(box.min.x + static_cast<float>(i) * box.step, box.min.y + static_cast<float>(j) * box.step);
			const auto sample = ground::SampleAt(sources, point);
			// a material left empty is -1 with weight 0
			const auto index = [&sample](size_t k) {
				return k < sample.count ? static_cast<long>(sample.materials.at(k).index) : -1L;
			};
			const auto weight = [&sample](size_t k) { return k < sample.count ? sample.materials.at(k).weight : 0.0f; };
			const int length = std::snprintf(
			    line.data(), line.size(), "%.3f\t%.3f\t%d\t%ld\t%.4f\t%ld\t%.4f\t%ld\t%.4f\t%.4f\t%.4f\t%.3f\t%.3f\t%.4f\n",
			    point.x, point.y, sample.onLand ? 1 : 0, index(0), weight(0), index(1), weight(1), index(2), weight(2),
			    sample.leftOut, sample.clear, sample.height, sample.slopeDegrees, sample.shore);
			if (length > 0)
			{
				stream.write(line.data(), std::min<std::streamsize>(length, static_cast<std::streamsize>(line.size()) - 1));
			}
			++rows;
		}
	}
	if (!stream)
	{
		error = "cannot write " + out.generic_string();
		return false;
	}
	return true;
}
