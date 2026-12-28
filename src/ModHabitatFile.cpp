/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModHabitatFile.h"

#include <cmath>

#include <algorithm>
#include <limits>

#include <zlib.h>

using namespace openblack;
using namespace openblack::mod_habitat;

namespace
{
uint16_t U16At(std::span<const uint8_t> bytes, size_t at)
{
	return static_cast<uint16_t>(bytes[at] | (bytes[at + 1] << 8U));
}

float SmoothStep01(float t)
{
	const float x = std::clamp(t, 0.0f, 1.0f);
	return x * x * (3.0f - (2.0f * x));
}
} // namespace

const HabitatChannel* HabitatFile::Channel(std::string_view id) const
{
	const auto found = std::ranges::find_if(
	    channels, [id](const HabitatChannel& channel) { return std::string_view(channel.id.data(), 4) == id; });
	return found != channels.end() ? &*found : nullptr;
}

std::optional<HabitatFile> mod_habitat::HabitatFileOf(std::span<const uint8_t> bytes, std::string& error)
{
	constexpr size_t k_Header = 11;
	if (bytes.size() < k_Header || bytes[0] != 'B' || bytes[1] != 'W' || bytes[2] != 'H' || bytes[3] != 'B')
	{
		error = "not a habitat file (no BWHB signature)";
		return std::nullopt;
	}
	if (U16At(bytes, 4) != 1)
	{
		error = "version " + std::to_string(U16At(bytes, 4)) + ", only 1 is read";
		return std::nullopt;
	}
	if (U16At(bytes, 6) != k_HabitatSide || U16At(bytes, 8) != k_HabitatSide)
	{
		error = std::to_string(U16At(bytes, 6)) + " x " + std::to_string(U16At(bytes, 8)) + ", only 513 x 513 is read";
		return std::nullopt;
	}
	const size_t count = bytes[10];
	const size_t planes = k_Header + (5 * count);
	if (bytes.size() < planes)
	{
		error = "the channels' table runs past the file's end";
		return std::nullopt;
	}
	HabitatFile file;
	for (size_t c = 0; c < count; ++c)
	{
		HabitatChannel channel;
		std::copy_n(bytes.begin() + static_cast<std::ptrdiff_t>(k_Header + (5 * c)), 4, channel.id.begin());
		file.channels.push_back(std::move(channel));
	}
	// one zlib stream (RFC 1950) of every plane, in the table's order
	constexpr size_t k_Plane = static_cast<size_t>(k_HabitatSide) * static_cast<size_t>(k_HabitatSide);
	std::vector<uint8_t> inflated(count * k_Plane);
	z_stream stream {};
	if (inflateInit(&stream) != Z_OK)
	{
		error = "zlib would not start";
		return std::nullopt;
	}
	stream.next_in = const_cast<Bytef*>(bytes.data() + planes);
	stream.avail_in = static_cast<uInt>(bytes.size() - planes);
	stream.next_out = inflated.data();
	stream.avail_out = static_cast<uInt>(inflated.size());
	const int status = inflate(&stream, Z_FINISH);
	const auto out = stream.total_out;
	inflateEnd(&stream);
	if ((status != Z_STREAM_END && status != Z_OK) || out != inflated.size())
	{
		error = "the planes' stream holds " + std::to_string(out) + " bytes of " + std::to_string(inflated.size());
		return std::nullopt;
	}
	for (size_t c = 0; c < count; ++c)
	{
		file.channels[c].plane.assign(inflated.begin() + static_cast<std::ptrdiff_t>(c * k_Plane),
		                              inflated.begin() + static_cast<std::ptrdiff_t>((c + 1) * k_Plane));
	}
	return file;
}

std::vector<float> mod_habitat::FeatherOf(std::span<const uint8_t> plane)
{
	constexpr int k_Side = k_HabitatSide;
	std::vector<float> feather(plane.size(), 0.0f);
	if (plane.size() != static_cast<size_t>(k_Side) * static_cast<size_t>(k_Side))
	{
		return feather;
	}
	// the distance to the nearest unpainted vertex, searched within the feather's reach (and the grid's edge, past
	// which nothing is painted, counts as unpainted)
	const int reach = static_cast<int>(std::ceil(k_HabitatFeatherMetres / k_HabitatVertexMetres));
	for (int z = 0; z < k_Side; ++z)
	{
		for (int x = 0; x < k_Side; ++x)
		{
			const auto at = static_cast<size_t>(x + (z * k_Side));
			if (plane[at] == 0)
			{
				continue;
			}
			float nearest = std::numeric_limits<float>::infinity();
			for (int dz = -reach; dz <= reach; ++dz)
			{
				for (int dx = -reach; dx <= reach; ++dx)
				{
					const int nx = x + dx;
					const int nz = z + dz;
					const bool unpainted =
					    nx < 0 || nz < 0 || nx >= k_Side || nz >= k_Side || plane[static_cast<size_t>(nx + (nz * k_Side))] == 0;
					if (unpainted)
					{
						nearest =
						    std::min(nearest, std::sqrt(static_cast<float>((dx * dx) + (dz * dz))) * k_HabitatVertexMetres);
					}
				}
			}
			feather[at] = std::isinf(nearest) ? 1.0f : SmoothStep01(nearest / k_HabitatFeatherMetres);
		}
	}
	return feather;
}

Painted mod_habitat::PaintedAt(std::span<const uint8_t> plane, std::span<const float> feather, glm::vec2 point)
{
	constexpr int k_Side = k_HabitatSide;
	if (plane.size() != static_cast<size_t>(k_Side) * static_cast<size_t>(k_Side) || feather.size() != plane.size())
	{
		return {};
	}
	const glm::vec2 at = point / k_HabitatVertexMetres;
	const int x0 = static_cast<int>(std::floor(at.x));
	const int z0 = static_cast<int>(std::floor(at.y));
	const float fx = at.x - static_cast<float>(x0);
	const float fz = at.y - static_cast<float>(z0);
	float value = 0.0f;
	float weights = 0.0f;
	float weight = 0.0f;
	for (int dz = 0; dz <= 1; ++dz)
	{
		for (int dx = 0; dx <= 1; ++dx)
		{
			const int x = x0 + dx;
			const int z = z0 + dz;
			if (x < 0 || z < 0 || x >= k_Side || z >= k_Side)
			{
				continue;
			}
			const auto i = static_cast<size_t>(x + (z * k_Side));
			if (plane[i] == 0)
			{
				continue;
			}
			const float w = (dx == 0 ? 1.0f - fx : fx) * (dz == 0 ? 1.0f - fz : fz);
			value += w * static_cast<float>(plane[i]);
			weights += w;
			weight += w * feather[i];
		}
	}
	if (!(weights > 0.0f))
	{
		return {};
	}
	return {.value = value / weights, .weight = weight};
}

float mod_habitat::MetresOfPainted(float value)
{
	return (255.0f - value) * 0.25f;
}

float mod_habitat::ShareOfPainted(float value)
{
	return (value - 1.0f) / 254.0f;
}
