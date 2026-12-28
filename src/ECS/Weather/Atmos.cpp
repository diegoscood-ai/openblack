/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "Atmos.h"

#include <algorithm>
#include <array>

#include "3D/LandIslandInterface.h"
#include "3D/SnowCover.h"
#include "ECS/Systems/SnowSystemInterface.h"
#include "ECS/Systems/WeatherSystemInterface.h"
#include "ECS/Weather/WeatherState.h"
#include "Locator.h"
#include "Storms.h"

using namespace openblack;
using namespace openblack::weather;
using namespace openblack::weather::atmos;

namespace
{
/// The weather's state (Locator::weatherSystem)
openblack::weather::State& WeatherState()
{
	return openblack::Locator::weatherSystem::value().GetState();
}

/// The grid's side for the island there now (GridSideFor): the original's 128 without one
int32_t SideForTheIsland()
{
	return Locator::terrainSystem::has_value() ? GridSideFor(Locator::terrainSystem::value().GetCellsPerSide()) : k_GridSize;
}

/// The grid made `side` cells a side, every cell zeroed
void MakeTheGrid(int32_t side)
{
	auto& state = WeatherState();
	state.atmosSide = side;
	state.atmosGrid.assign(static_cast<size_t>(side) * static_cast<size_t>(side), WeatherInfo {});
}

/// The cell, or the ambient weather (stamped with the current frame, so it is never recomputed)
WeatherInfo* CellAt(int32_t x, int32_t z)
{
	auto& state = WeatherState();
	const int32_t side = state.atmosSide;
	if (x < 0 || z < 0 || x >= side || z >= side)
	{
		state.ambient.stamp = state.atmosFrame;
		return &state.ambient;
	}
	return &state.atmosGrid[(static_cast<size_t>(z) * static_cast<size_t>(side)) + static_cast<size_t>(x)];
}

/// The ambient weather plus every registered storm at the cell's corner (ix x 40, 0, iz x 40)
void Recalc(WeatherInfo* cell, int32_t x, int32_t z)
{
	if (cell == nullptr || cell == &WeatherState().ambient)
	{
		return;
	}
	const glm::vec3 corner(static_cast<float>(x * 40), 0.0f, static_cast<float>(z * 40));
	WeatherInfo weather = WeatherState().ambient;
	storms::CalcAtmosAll(corner, weather);
	weather.stamp = WeatherState().atmosFrame;
	// The snow lying there overwrites what the storms made of the byte; none without the snow
	weather.snowCover = Locator::snowSystem::has_value()
	                        ? snow_cover::GridByte(Locator::snowSystem::value().GetDepth({corner.x, corner.z}))
	                        : int8_t {0};
	*cell = weather;
}

/// The height part of GetWeather / GetWeatherSmooth
void ApplyHeight(WeatherInfo& weather, float height)
{
	if (height > 50.0f)
	{
		if (height > 200.0f)
		{
			weather.temperature = WrapAdd(weather.temperature, -11); // a byte add of -11
		}
		else
		{
			weather.temperature = WrapAdd(weather.temperature, static_cast<int32_t>((height - 50.0f) * -0.075f));
		}
	}
}

/// Bytes 0..6 lerped (wrapping), the stamp of `a`
WeatherInfo Lerp(const WeatherInfo& a, const WeatherInfo& b, int32_t w)
{
	WeatherInfo result {
	    .temperature = LerpByte(a.temperature, b.temperature, w),
	    .rain = LerpByte(a.rain, b.rain, w),
	    .snow = LerpByte(a.snow, b.snow, w),
	    .overcast = LerpByte(a.overcast, b.overcast, w),
	    .windX = LerpByte(a.windX, b.windX, w),
	    .windZ = LerpByte(a.windZ, b.windZ, w),
	    .snowCover = LerpByte(a.snowCover, b.snowCover, w),
	    .stamp = a.stamp,
	};
	return result;
}
} // namespace

int32_t atmos::GridSideFor(uint32_t islandCellsPerSide)
{
	return snow_cover::GridSideFor(islandCellsPerSide);
}

void atmos::Reset()
{
	storms::Clear();
	// at the island's size: the same grid zeroed on the original's lands
	if (const int32_t side = SideForTheIsland();
	    side != WeatherState().atmosSide ||
	    WeatherState().atmosGrid.size() != static_cast<size_t>(side) * static_cast<size_t>(side))
	{
		MakeTheGrid(side);
	}
	else
	{
		std::ranges::fill(WeatherState().atmosGrid, WeatherInfo {});
	}
	WeatherState().ambient = {};
	WeatherState().atmosFrame = 1;
}

WeatherInfo atmos::GetWeather(const glm::vec3& point, bool recalc)
{
	const auto x = static_cast<int32_t>(point.x * 0.025f);
	const auto z = static_cast<int32_t>(point.z * 0.025f);
	WeatherInfo* cell = CellAt(x, z);
	if (WeatherState().atmosFrame != cell->stamp && recalc)
	{
		Recalc(cell, x, z);
	}
	WeatherInfo weather = *cell;
	ApplyHeight(weather, point.y);
	return weather;
}

WeatherInfo atmos::PeekWeather(const glm::vec3& point)
{
	const auto x = static_cast<int32_t>(point.x * 0.025f);
	const auto z = static_cast<int32_t>(point.z * 0.025f);
	const auto& state = WeatherState();
	const int32_t side = state.atmosSide;
	WeatherInfo weather = x < 0 || z < 0 || x >= side || z >= side
	                          ? state.ambient
	                          : state.atmosGrid[(static_cast<size_t>(z) * static_cast<size_t>(side)) + static_cast<size_t>(x)];
	ApplyHeight(weather, point.y);
	return weather;
}

WeatherInfo atmos::PeekStillWeather(float height)
{
	WeatherInfo weather = WeatherState().ambient;
	ApplyHeight(weather, height);
	return weather;
}

WeatherInfo atmos::GetWeatherSmooth(const glm::vec3& point, bool recalc)
{
	const float fx = point.x * 0.025f;
	const float fz = point.z * 0.025f;
	const auto x = static_cast<int32_t>(fx);
	const auto z = static_cast<int32_t>(fz);
	WeatherInfo* c00 = CellAt(x, z);
	WeatherInfo* c10 = CellAt(x + 1, z);
	WeatherInfo* c01 = CellAt(x, z + 1);
	WeatherInfo* c11 = CellAt(x + 1, z + 1);
	if (recalc)
	{
		if (WeatherState().atmosFrame != c00->stamp)
		{
			Recalc(c00, x, z);
		}
		if (WeatherState().atmosFrame != c10->stamp)
		{
			Recalc(c10, x + 1, z);
		}
		if (WeatherState().atmosFrame != c01->stamp)
		{
			Recalc(c01, x, z + 1);
		}
		if (WeatherState().atmosFrame != c11->stamp)
		{
			Recalc(c11, x + 1, z + 1);
		}
	}
	const auto wx = static_cast<int32_t>((fx - static_cast<float>(x)) * 256.0f);
	const auto wz = static_cast<int32_t>((fz - static_cast<float>(z)) * 256.0f);
	const WeatherInfo row0 = Lerp(*c00, *c10, wx);
	const WeatherInfo row1 = Lerp(*c01, *c11, wx);
	WeatherInfo weather = Lerp(row0, row1, wz);
	if (point.y > 200.0f)
	{
		const int32_t k = std::min(static_cast<int32_t>((point.y - 200.0f) * 0.25f), 256);
		weather = Lerp(weather, WeatherState().ambient, k);
	}
	ApplyHeight(weather, point.y);
	return weather;
}

void atmos::UpdateGame(float visualTime, float seconds)
{
	(void)visualTime; // the sun position (visualTime x pi/12), not used here
	// (a grid made for another island's size, the island switched since the land's Reset: made again, empty; never on
	// the original's lands, all 128)
	if (const int32_t side = SideForTheIsland(); side != WeatherState().atmosSide)
	{
		MakeTheGrid(side);
	}
	storms::UpdateAll(seconds);
	// Then some of the snow lying on the land melts, and the blocks whose snow has changed most are painted again
	if (Locator::snowSystem::has_value())
	{
		auto& snow = Locator::snowSystem::value();
		snow.Melt(seconds);
		const auto marked = snow.TakeMarkedBlocks();
		if (Locator::terrainSystem::has_value())
		{
			for (const auto& place : marked)
			{
				Locator::terrainSystem::value().MarkBlocksChanged(place, place);
			}
		}
	}
	if (++WeatherState().atmosFrame == 0)
	{
		for (auto& cell : WeatherState().atmosGrid)
		{
			cell.stamp = 0;
		}
		WeatherState().atmosFrame = 1;
	}
}

const WeatherInfo& atmos::Ambient()
{
	return WeatherState().ambient;
}

void atmos::SetAmbient(const WeatherInfo& ambient)
{
	WeatherState().ambient = ambient;
}

uint8_t atmos::Frame()
{
	return WeatherState().atmosFrame;
}
