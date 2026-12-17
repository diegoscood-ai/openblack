/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModCritters.h"

#include <cmath>

#include <algorithm>
#include <array>
#include <numeric>
#include <utility>

#include "ModSdk/ModSdkScripts.h"

using namespace openblack;

namespace
{
constexpr float k_Thousandth = 0.001f;
constexpr std::array<std::pair<std::string_view, mod_critters::Kind>, 8> k_Kinds = {{
    {"bees", mod_critters::Kind::Bees},
    {"flies", mod_critters::Kind::Flies},
    {"moths", mod_critters::Kind::Moths},
    {"ants", mod_critters::Kind::Ants},
    {"grasshopper", mod_critters::Kind::Grasshopper},
    {"firefly", mod_critters::Kind::Firefly},
    {"butterflies", mod_critters::Kind::Butterflies},
    {"crabs", mod_critters::Kind::Crabs},
}};
} // namespace

std::optional<mod_critters::CritterKind> mod_critters::MakeKind(std::string_view mod, std::string_view name,
                                                                std::string_view animation, std::string_view kind,
                                                                std::string_view colour, int64_t density, int64_t sizeLeast,
                                                                int64_t sizeMost, int64_t loop, int when,
                                                                std::string_view group, std::string& error)
{
	const auto found = std::ranges::find(k_Kinds, kind, &std::pair<std::string_view, Kind>::first);
	const std::string id = std::string(mod) + ":" + std::string(name);
	if (found == k_Kinds.end())
	{
		error = id + ": no critter is a " + std::string(kind);
		return std::nullopt;
	}
	if (when != k_ModSdkCritterAlways && when != k_ModSdkCritterDay && when != k_ModSdkCritterNight)
	{
		error = id + ": its time is day, night or always";
		return std::nullopt;
	}
	if (animation.empty() || sizeLeast <= 0 || sizeMost < sizeLeast || density < 0)
	{
		error = id + ": it has an animation, a density and a size";
		return std::nullopt;
	}
	return CritterKind {.mod = std::string(mod),
	                    .name = std::string(name),
	                    .animation = std::string(animation),
	                    .kind = found->second,
	                    .colour = std::string(colour),
	                    .density = static_cast<float>(density),
	                    .sizeLeast = static_cast<float>(sizeLeast) * k_Thousandth,
	                    .sizeMost = static_cast<float>(sizeMost) * k_Thousandth,
	                    .loop = static_cast<float>(loop) * k_Thousandth,
	                    .when = when == k_ModSdkCritterAlways ? When::Always
	                            : when == k_ModSdkCritterDay  ? When::Day
	                                                          : When::Night,
	                    .group = std::string(group)};
}

uint32_t mod_critters::FrameAt(std::span<const uint32_t> delays, float seconds)
{
	const uint64_t total = std::accumulate(delays.begin(), delays.end(), uint64_t {0});
	if (total == 0 || !(seconds >= 0.0f))
	{
		return 0;
	}
	// to the nearest thousandth of a second, so a time given as a float lands on the delay it names
	auto at = static_cast<uint64_t>(std::llround(static_cast<double>(seconds) * 1000.0)) % total;
	for (uint32_t frame = 0; frame < delays.size(); ++frame)
	{
		if (at < delays[frame])
		{
			return frame;
		}
		at -= delays[frame];
	}
	return static_cast<uint32_t>(delays.size() - 1);
}

mod_critters::FrameBox mod_critters::BoxOf(const Frames& frames, uint32_t frame)
{
	const uint32_t columns = std::max(frames.columns, 1U);
	const uint32_t rows = std::max(frames.rows, 1U);
	const float width = 1.0f / static_cast<float>(columns);
	const float height = 1.0f / static_cast<float>(rows);
	return {.u = static_cast<float>(frame % columns) * width,
	        .v = static_cast<float>(frame / columns) * height,
	        .width = width,
	        .height = height};
}

std::vector<uint32_t> mod_critters::SeenWidthsOf(const Frames& frames, std::span<const uint8_t> rgba, uint32_t width,
                                                 uint32_t height)
{
	constexpr size_t k_Rgba = 4;
	constexpr uint8_t k_Seen = 128;
	std::vector<uint32_t> widths;
	const uint32_t columns = std::max(frames.columns, 1U);
	for (uint32_t frame = 0; frame < frames.delays.size(); ++frame)
	{
		const uint32_t left = (frame % columns) * frames.frameWidth;
		const uint32_t top = (frame / columns) * frames.frameHeight;
		uint32_t first = frames.frameWidth;
		uint32_t last = 0;
		for (uint32_t y = top; y < top + frames.frameHeight && y < height; ++y)
		{
			for (uint32_t x = left; x < left + frames.frameWidth && x < width; ++x)
			{
				const size_t at = (((static_cast<size_t>(y) * width) + x) * k_Rgba) + 3;
				if (at < rgba.size() && rgba[at] >= k_Seen)
				{
					first = std::min(first, x - left);
					last = std::max(last, x - left);
				}
			}
		}
		widths.push_back(last >= first ? last - first + 1 : 0);
	}
	return widths;
}

uint32_t mod_critters::BodyWidthOf(const Frames& frames, std::span<const uint8_t> rgba, uint32_t width, uint32_t height,
                                   std::span<const uint32_t> widths)
{
	if (widths.empty())
	{
		return 0;
	}
	constexpr size_t k_Rgba = 4;
	constexpr uint8_t k_Seen = 128;
	const auto narrowest = static_cast<uint32_t>(std::ranges::min_element(widths) - widths.begin());
	const uint32_t columns = std::max(frames.columns, 1U);
	const uint32_t left = (narrowest % columns) * frames.frameWidth;
	const uint32_t top = (narrowest / columns) * frames.frameHeight;
	std::vector<uint32_t> seen(frames.frameWidth, 0);
	for (uint32_t x = 0; x < frames.frameWidth && left + x < width; ++x)
	{
		for (uint32_t y = top; y < top + frames.frameHeight && y < height; ++y)
		{
			const size_t at = (((static_cast<size_t>(y) * width) + left + x) * k_Rgba) + 3;
			seen[x] += at < rgba.size() && rgba[at] >= k_Seen ? 1U : 0U;
		}
	}
	const uint32_t most = seen.empty() ? 0U : *std::ranges::max_element(seen);
	uint32_t first = frames.frameWidth;
	uint32_t last = 0;
	for (uint32_t x = 0; x < seen.size(); ++x)
	{
		if (most > 0 && seen[x] * 2 >= most)
		{
			first = std::min(first, x);
			last = std::max(last, x);
		}
	}
	return last >= first ? last - first + 1 : 0;
}

void mod_critters::ReadWings(Frames& frames, std::span<const uint32_t> widths, uint32_t bodyWidth)
{
	frames.widest = 0;
	frames.wingAngles.clear();
	frames.bodyWidth = bodyWidth;
	uint32_t most = 0;
	for (uint32_t frame = 0; frame < widths.size(); ++frame)
	{
		if (widths[frame] > most)
		{
			most = widths[frame];
			frames.widest = frame;
		}
	}
	for (const auto seen : widths)
	{
		// the wings' seen width, less the body's, over their widest
		const float body = static_cast<float>(std::min(bodyWidth, most));
		const float share =
		    static_cast<float>(most) > body ? (static_cast<float>(seen) - body) / (static_cast<float>(most) - body) : 1.0f;
		frames.wingAngles.push_back(std::acos(std::clamp(share, 0.0f, 1.0f)));
	}
}

void mod_critters::ApplyMovement(CritterKind& kind, const ModSdkCritterMovement& movement)
{
	constexpr float k_Thousandth = 0.001f;
	const auto given = [](int64_t value) -> std::optional<float> {
		return value >= 0 ? std::optional<float>(static_cast<float>(value) * k_Thousandth) : std::nullopt;
	};
	kind.wordBiomes = std::bitset<16>(movement.biomes & 0xFFFFU);
	kind.wordGrounds = std::bitset<16>(movement.grounds & 0xFFFFU);
	constexpr int k_Routines = 4;
	kind.movement.routine =
	    movement.routine >= 0 && movement.routine < k_Routines ? static_cast<Routine>(movement.routine) : Routine::Own;
	kind.movement.speedLeast = given(movement.speedLeast);
	kind.movement.speedMost = given(movement.speedMost);
	kind.movement.loop = given(movement.loop);
	// a movement's loops in place of its definition's
	if (kind.movement.loop.has_value())
	{
		kind.loop = *kind.movement.loop;
	}
	kind.movement.restLeast = given(movement.restLeast);
	kind.movement.restMost = given(movement.restMost);
	kind.movement.reach = given(movement.reach);
	kind.movement.flee = given(movement.flee);
	kind.movement.sideways = movement.sideways >= 0 ? std::optional<bool>(movement.sideways != 0) : std::nullopt;
}
