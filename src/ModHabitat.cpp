/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModHabitat.h"

#include <cmath>

#include <algorithm>
#include <limits>
#include <string>
#include <utility>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include "ModHabitatFile.h"
#include "ModHabitatTables.h"

using namespace openblack;
using namespace openblack::mod_habitat;

namespace
{
uint8_t ByteOf(float value, float step)
{
	return static_cast<uint8_t>(std::clamp(std::round(value / step), 0.0f, 255.0f));
}

float SmoothStep01(float t)
{
	const float x = std::clamp(t, 0.0f, 1.0f);
	return x * x * (3.0f - (2.0f * x));
}

/// The lower envelope of parabolas (Felzenszwalb and Huttenlocher): for each q the least (q - p)² + f(p) over p, and
/// the p that gives it; a value of `none` or more is no seed
void Transform1D(std::span<const double> f, std::span<double> d, std::span<int> from, double none)
{
	const int n = static_cast<int>(f.size());
	std::vector<int> v(static_cast<size_t>(n));
	std::vector<double> z(static_cast<size_t>(n) + 1);
	int k = -1;
	for (int q = 0; q < n; ++q)
	{
		const double fq = f[static_cast<size_t>(q)];
		if (fq >= none)
		{
			continue;
		}
		while (k >= 0)
		{
			const int p = v[static_cast<size_t>(k)];
			const double s =
			    ((fq + (static_cast<double>(q) * q)) - (f[static_cast<size_t>(p)] + (static_cast<double>(p) * p))) /
			    (2.0 * (q - p));
			if (s > z[static_cast<size_t>(k)])
			{
				break;
			}
			--k;
		}
		++k;
		v[static_cast<size_t>(k)] = q;
		if (k == 0)
		{
			z[0] = -std::numeric_limits<double>::infinity();
		}
		else
		{
			const int p = v[static_cast<size_t>(k) - 1];
			z[static_cast<size_t>(k)] =
			    ((fq + (static_cast<double>(q) * q)) - (f[static_cast<size_t>(p)] + (static_cast<double>(p) * p))) /
			    (2.0 * (q - p));
		}
		z[static_cast<size_t>(k) + 1] = std::numeric_limits<double>::infinity();
	}
	if (k < 0)
	{
		std::ranges::fill(d, none);
		std::ranges::fill(from, -1);
		return;
	}
	int j = 0;
	for (int q = 0; q < n; ++q)
	{
		while (z[static_cast<size_t>(j) + 1] < q)
		{
			++j;
		}
		const int p = v[static_cast<size_t>(j)];
		d[static_cast<size_t>(q)] = (static_cast<double>(q - p) * (q - p)) + f[static_cast<size_t>(p)];
		from[static_cast<size_t>(q)] = p;
	}
}

float FertilitySigmaTexels();

/// The Gaussian's weights out to three sigmas, adding up to 1: the fertility's from its fixed table
/// (ModHabitatTables.h, no math library call, the same on every machine), any other's worked out
std::vector<float> KernelOf(float sigma)
{
	if (sigma == FertilitySigmaTexels())
	{
		return {k_FertilityKernel.begin(), k_FertilityKernel.end()};
	}
	const int radius = std::max(0, static_cast<int>(std::ceil(3.0f * sigma)));
	std::vector<float> weights(static_cast<size_t>(2 * radius) + 1);
	float sum = 0.0f;
	for (int i = -radius; i <= radius; ++i)
	{
		const float w = sigma > 0.0f ? std::exp(-0.5f * static_cast<float>(i * i) / (sigma * sigma)) : 1.0f;
		weights[static_cast<size_t>(i + radius)] = w;
		sum += w;
	}
	for (auto& w : weights)
	{
		w /= sum;
	}
	return weights;
}

float FertilitySigmaTexels()
{
	return (k_FertilityBlurMetres / 2.355f) / k_TexelMetres;
}

} // namespace

mod_habitat::GroundRead mod_habitat::RawGroundOf(const TileReads& reads, int x, int z)
{
	const glm::vec2 centre((static_cast<float>(x) + 0.5f) * k_TexelMetres, (static_cast<float>(z) + 0.5f) * k_TexelMetres);
	constexpr float k_Quarter = 0.25f * k_TexelMetres;
	GroundRead sum;
	for (const auto offset : {glm::vec2(-k_Quarter, -k_Quarter), glm::vec2(k_Quarter, -k_Quarter),
	                          glm::vec2(-k_Quarter, k_Quarter), glm::vec2(k_Quarter, k_Quarter)})
	{
		const auto read = reads.ground(centre + offset);
		sum.fertility += std::clamp(read.fertility, 0.0f, 1.0f);
		sum.sand += std::clamp(read.sand, 0.0f, 1.0f);
	}
	return {.fertility = sum.fertility * 0.25f, .sand = sum.sand * 0.25f};
}

uint8_t mod_habitat::MetresByte(float metres)
{
	return ByteOf(metres, k_MetresStep);
}

float mod_habitat::MetresOf(uint8_t byte)
{
	return static_cast<float>(byte) * k_MetresStep;
}

uint8_t mod_habitat::SlopeByteOfCosine(float cosine)
{
	// the entries it is at or under (the table falls), by halving: SlopeByte(degrees of acos(cosine)) with no acos
	const auto past = std::ranges::partition_point(k_SlopeCosines, [cosine](float entry) { return cosine <= entry; });
	return static_cast<uint8_t>(past - k_SlopeCosines.begin());
}

uint8_t mod_habitat::SlopeByte(float degrees)
{
	return ByteOf(degrees, k_SlopeStep);
}

float mod_habitat::SlopeOf(uint8_t byte)
{
	return static_cast<float>(byte) * k_SlopeStep;
}

uint8_t mod_habitat::ShareByte(float share)
{
	return ByteOf(share * 255.0f, 1.0f);
}

float mod_habitat::DistanceToSegment(glm::vec2 point, const Segment& segment)
{
	const glm::vec2 along = segment.b - segment.a;
	const float length2 = glm::dot(along, along);
	const float t = length2 > 0.0f ? std::clamp(glm::dot(point - segment.a, along) / length2, 0.0f, 1.0f) : 0.0f;
	return glm::length(point - (segment.a + (along * t)));
}

float mod_habitat::DistanceToTriangle(glm::vec2 point, const Triangle& triangle)
{
	const auto cross = [](glm::vec2 u, glm::vec2 v) { return (u.x * v.y) - (u.y * v.x); };
	const float d1 = cross(triangle.b - triangle.a, point - triangle.a);
	const float d2 = cross(triangle.c - triangle.b, point - triangle.b);
	const float d3 = cross(triangle.a - triangle.c, point - triangle.c);
	const bool anyBelow = d1 < 0.0f || d2 < 0.0f || d3 < 0.0f;
	const bool anyAbove = d1 > 0.0f || d2 > 0.0f || d3 > 0.0f;
	if (!(anyBelow && anyAbove))
	{
		return 0.0f;
	}
	return std::min({DistanceToSegment(point, {triangle.a, triangle.b}), DistanceToSegment(point, {triangle.b, triangle.c}),
	                 DistanceToSegment(point, {triangle.c, triangle.a})});
}

std::vector<float> mod_habitat::DistanceField(int side, float texelMetres, std::span<const Segment> segments,
                                              std::span<const Triangle> triangles, float reach)
{
	const auto count = static_cast<size_t>(std::max(side, 0)) * static_cast<size_t>(std::max(side, 0));
	std::vector<float> field(count, reach);
	if (count == 0 || (segments.empty() && triangles.empty()))
	{
		return field;
	}
	const float halfDiagonal = texelMetres * 0.70710678f;
	const auto centreOf = [texelMetres](int x, int z) {
		return glm::vec2((static_cast<float>(x) + 0.5f) * texelMetres, (static_cast<float>(z) + 0.5f) * texelMetres);
	};
	const auto distanceTo = [&](uint32_t feature, glm::vec2 point) {
		return feature < segments.size() ? DistanceToSegment(point, segments[feature])
		                                 : DistanceToTriangle(point, triangles[feature - segments.size()]);
	};
	// the seeds: each feature's texels, those whose centre lies within half a diagonal of it
	std::vector<std::pair<uint32_t, uint32_t>> seeds; // texel, feature
	const auto seedBox = [&](uint32_t feature, glm::vec2 least, glm::vec2 most) {
		const int x0 = std::max(0, static_cast<int>(std::floor((least.x - halfDiagonal) / texelMetres)));
		const int z0 = std::max(0, static_cast<int>(std::floor((least.y - halfDiagonal) / texelMetres)));
		const int x1 = std::min(side - 1, static_cast<int>(std::floor((most.x + halfDiagonal) / texelMetres)));
		const int z1 = std::min(side - 1, static_cast<int>(std::floor((most.y + halfDiagonal) / texelMetres)));
		for (int x = x0; x <= x1; ++x)
		{
			for (int z = z0; z <= z1; ++z)
			{
				if (distanceTo(feature, centreOf(x, z)) <= halfDiagonal)
				{
					seeds.emplace_back(static_cast<uint32_t>((x * side) + z), feature);
				}
			}
		}
	};
	for (size_t i = 0; i < segments.size(); ++i)
	{
		seedBox(static_cast<uint32_t>(i), glm::min(segments[i].a, segments[i].b), glm::max(segments[i].a, segments[i].b));
	}
	for (size_t i = 0; i < triangles.size(); ++i)
	{
		const auto& t = triangles[i];
		seedBox(static_cast<uint32_t>(segments.size() + i), glm::min(glm::min(t.a, t.b), t.c),
		        glm::max(glm::max(t.a, t.b), t.c));
	}
	if (seeds.empty())
	{
		return field;
	}
	std::ranges::sort(seeds);
	std::vector<uint32_t> firstOf(count + 1, 0);
	for (const auto& seed : seeds)
	{
		++firstOf[seed.first + 1];
	}
	for (size_t i = 0; i < count; ++i)
	{
		firstOf[i + 1] += firstOf[i];
	}
	// the exact distance transform of the seeds' texels (in texels), keeping each texel's nearest seed
	constexpr double k_None = 1.0e30;
	const auto n = static_cast<size_t>(side);
	std::vector<double> along(count, k_None);
	std::vector<int> seedZ(count, -1);
	{
		std::vector<double> f(n);
		std::vector<double> d(n);
		std::vector<int> from(n);
		for (size_t x = 0; x < n; ++x)
		{
			for (size_t z = 0; z < n; ++z)
			{
				const size_t at = (x * n) + z;
				f[z] = firstOf[at + 1] > firstOf[at] ? 0.0 : k_None;
			}
			Transform1D(f, d, from, k_None);
			for (size_t z = 0; z < n; ++z)
			{
				along[(x * n) + z] = d[z];
				seedZ[(x * n) + z] = from[z];
			}
		}
		for (size_t z = 0; z < n; ++z)
		{
			for (size_t x = 0; x < n; ++x)
			{
				f[x] = along[(x * n) + z];
			}
			Transform1D(f, d, from, k_None);
			for (size_t x = 0; x < n; ++x)
			{
				const size_t at = (x * n) + z;
				if (from[x] < 0)
				{
					continue;
				}
				const int sx = from[x];
				const int sz = seedZ[(static_cast<size_t>(sx) * n) + z];
				const auto seedDistance = static_cast<float>(std::sqrt(d[x])) * texelMetres;
				if (sz < 0 || seedDistance - (2.0f * halfDiagonal) > reach)
				{
					continue;
				}
				// exactly, to the features of the nearest seed and its eight neighbours
				const auto point = centreOf(static_cast<int>(x), static_cast<int>(z));
				float best = reach;
				for (int dx = -1; dx <= 1; ++dx)
				{
					for (int dz = -1; dz <= 1; ++dz)
					{
						const int nx = sx + dx;
						const int nz = sz + dz;
						if (nx < 0 || nz < 0 || nx >= side || nz >= side)
						{
							continue;
						}
						const auto seedAt = (static_cast<size_t>(nx) * n) + static_cast<size_t>(nz);
						for (auto i = firstOf[seedAt]; i < firstOf[seedAt + 1]; ++i)
						{
							best = std::min(best, distanceTo(seeds[i].second, point));
						}
					}
				}
				field[at] = best;
			}
		}
	}
	return field;
}

std::vector<float> mod_habitat::Blurred(std::span<const float> values, int side, float sigma)
{
	const auto kernel = KernelOf(sigma);
	const int radius = static_cast<int>(kernel.size() / 2);
	const auto n = static_cast<size_t>(std::max(side, 0));
	const auto clampAt = [side](int i) { return static_cast<size_t>(std::clamp(i, 0, side - 1)); };
	std::vector<float> across(n * n, 0.0f);
	for (int x = 0; x < side; ++x)
	{
		for (int z = 0; z < side; ++z)
		{
			float sum = 0.0f;
			for (int i = -radius; i <= radius; ++i)
			{
				sum += kernel[static_cast<size_t>(i + radius)] * values[(clampAt(x + i) * n) + static_cast<size_t>(z)];
			}
			across[(static_cast<size_t>(x) * n) + static_cast<size_t>(z)] = sum;
		}
	}
	std::vector<float> out(n * n, 0.0f);
	for (int x = 0; x < side; ++x)
	{
		for (int z = 0; z < side; ++z)
		{
			float sum = 0.0f;
			for (int j = -radius; j <= radius; ++j)
			{
				sum += kernel[static_cast<size_t>(j + radius)] * across[(static_cast<size_t>(x) * n) + clampAt(z + j)];
			}
			out[(static_cast<size_t>(x) * n) + static_cast<size_t>(z)] = sum;
		}
	}
	return out;
}

mod_habitat::Map mod_habitat::MapOf(int side, std::span<const float> fresh, std::span<const float> sea)
{
	Map map {.side = std::max(side, 0)};
	const auto count = static_cast<size_t>(map.side) * static_cast<size_t>(map.side);
	map.ground.assign(count * 4, 0);
	map.water.assign(count * 2, 0);
	map.paths.assign(count * 4, 255);
	for (size_t i = 0; i < count; ++i)
	{
		map.ground[i * 4] = MetresByte(k_BuiltReach);
		map.paths[(i * 4) + 0] = MetresByte(k_BuiltReach);
		map.paths[(i * 4) + 1] = 0;
		map.water[(i * 2) + 0] = MetresByte(i < fresh.size() ? fresh[i] : k_MostMetres);
		map.water[(i * 2) + 1] = MetresByte(i < sea.size() ? sea[i] : k_MostMetres);
	}
	return map;
}

void mod_habitat::BuildRect(Map& map, glm::ivec2 least, glm::ivec2 most, const TileReads& reads, const Over& over)
{
	const int side = map.side;
	const int x0 = std::max(least.x, 0);
	const int z0 = std::max(least.y, 0);
	const int x1 = std::min(side, most.x + 1);
	const int z1 = std::min(side, most.y + 1);
	if (side <= 0 || x0 >= x1 || z0 >= z1 || !reads.ground || !reads.slopeByte)
	{
		return;
	}
	const auto kernel = KernelOf(FertilitySigmaTexels());
	const int radius = static_cast<int>(kernel.size() / 2);
	const auto clampAt = [side](int i) { return std::clamp(i, 0, side - 1); };
	// the raw ground over the rectangle and the blur's border (each texel past the map's edge the edge's), then the
	// fertility's blur in the same order as Blurred's, so a texel's bytes are the same whichever rectangle made it
	const int rx0 = x0 - radius;
	const int rz0 = z0 - radius;
	const int rw = (x1 - x0) + (2 * radius);
	const int rh = (z1 - z0) + (2 * radius);
	std::vector<GroundRead> raw(static_cast<size_t>(rw) * static_cast<size_t>(rh));
	for (int i = 0; i < rw; ++i)
	{
		for (int j = 0; j < rh; ++j)
		{
			raw[(static_cast<size_t>(i) * static_cast<size_t>(rh)) + static_cast<size_t>(j)] =
			    RawGroundOf(reads, clampAt(rx0 + i), clampAt(rz0 + j));
		}
	}
	const auto rawAt = [&](int x, int z) -> const GroundRead& {
		return raw[(static_cast<size_t>(clampAt(x) - rx0) * static_cast<size_t>(rh)) + static_cast<size_t>(clampAt(z) - rz0)];
	};
	// Blurred's first pass (along x) at the rectangle's x and every border z
	std::vector<float> across(static_cast<size_t>(x1 - x0) * static_cast<size_t>(rh));
	for (int x = x0; x < x1; ++x)
	{
		for (int j = 0; j < rh; ++j)
		{
			float sum = 0.0f;
			for (int i = -radius; i <= radius; ++i)
			{
				sum += kernel[static_cast<size_t>(i + radius)] * rawAt(x + i, rz0 + j).fertility;
			}
			across[(static_cast<size_t>(x - x0) * static_cast<size_t>(rh)) + static_cast<size_t>(j)] = sum;
		}
	}
	for (int x = x0; x < x1; ++x)
	{
		for (int z = z0; z < z1; ++z)
		{
			float sum = 0.0f;
			for (int j = -radius; j <= radius; ++j)
			{
				const int rz = clampAt(z + j) - rz0;
				sum += kernel[static_cast<size_t>(j + radius)] *
				       across[(static_cast<size_t>(x - x0) * static_cast<size_t>(rh)) + static_cast<size_t>(rz)];
			}
			const auto at = ((static_cast<size_t>(x) * static_cast<size_t>(side)) + static_cast<size_t>(z)) * 4;
			const glm::vec2 centre((static_cast<float>(x) + 0.5f) * k_TexelMetres,
			                       (static_cast<float>(z) + 0.5f) * k_TexelMetres);
			map.ground[at + 0] = MetresByte(DistanceToNearest(centre, over.built, k_BuiltReach));
			map.ground[at + 1] = ShareByte(rawAt(x, z).sand);
			// the fertility: computed (blurred), then the land's painted one where it paints, over its feather
			float fertility = sum;
			if (over.fertility.has_value())
			{
				const auto painted = PaintedAt(over.fertility->plane, over.fertility->feather, centre);
				fertility += (ShareOfPainted(painted.value) - fertility) * painted.weight;
			}
			map.ground[at + 2] = ShareByte(fertility);
			map.ground[at + 3] = reads.slopeByte(centre);
			const auto path = NearestPathOf(centre, over.paths, k_BuiltReach);
			const auto pathAt = ((static_cast<size_t>(x) * static_cast<size_t>(side)) + static_cast<size_t>(z)) * 4;
			map.paths[pathAt + 0] = MetresByte(path.metres);
			map.paths[pathAt + 1] = ShareByte(path.strength);
			// the vegetation: all, but where the land's .habitat paints less (or more back to all) over its feather
			float vegetation = 1.0f;
			if (over.vegetation.has_value())
			{
				const auto painted = PaintedAt(over.vegetation->plane, over.vegetation->feather, centre);
				vegetation += (ShareOfPainted(painted.value) - vegetation) * painted.weight;
			}
			map.paths[pathAt + 2] = ShareByte(vegetation);
			// and the metres to a sparse print (the temple's courtyard), 255 with none
			map.paths[pathAt + 3] =
			    over.sparse.empty() ? uint8_t {255} : MetresByte(DistanceToNearest(centre, over.sparse, k_BuiltReach));
		}
	}
}

void mod_habitat::BuildTile(Map& map, glm::ivec2 tile, const TileReads& reads, const Over& over)
{
	BuildRect(map, tile * k_TileTexels, (tile * k_TileTexels) + (k_TileTexels - 1), reads, over);
}

void mod_habitat::BuildAll(Map& map, const TileReads& reads, const Over& over)
{
	const int tiles = (map.side + k_TileTexels - 1) / k_TileTexels;
	for (int x = 0; x < tiles; ++x)
	{
		for (int z = 0; z < tiles; ++z)
		{
			BuildTile(map, {x, z}, reads, over);
		}
	}
}

mod_habitat::Texel mod_habitat::TexelAt(const Map& map, int x, int z)
{
	if (map.side <= 0 || x < 0 || z < 0 || x >= map.side || z >= map.side)
	{
		return {};
	}
	const auto i = (static_cast<size_t>(x) * static_cast<size_t>(map.side)) + static_cast<size_t>(z);
	return {.built = MetresOf(map.ground[(i * 4) + 0]),
	        .sand = static_cast<float>(map.ground[(i * 4) + 1]) / 255.0f,
	        .fertility = static_cast<float>(map.ground[(i * 4) + 2]) / 255.0f,
	        .slope = SlopeOf(map.ground[(i * 4) + 3]),
	        .fresh = MetresOf(map.water[(i * 2) + 0]),
	        .sea = MetresOf(map.water[(i * 2) + 1]),
	        .path = MetresOf(map.paths[(i * 4) + 0]),
	        .pathStrength = static_cast<float>(map.paths[(i * 4) + 1]) / 255.0f,
	        .vegetation = static_cast<float>(map.paths[(i * 4) + 2]) / 255.0f,
	        .sparse = MetresOf(map.paths[(i * 4) + 3])};
}

std::optional<mod_habitat::WholeTexel> mod_habitat::WholeTexelAt(const Map& map, int64_t x, int64_t z)
{
	constexpr auto k_TexelThousandths = static_cast<int64_t>(k_TexelMetres) * 1000;
	if (map.side <= 0 || x < 0 || z < 0)
	{
		return std::nullopt;
	}
	const int64_t tx = x / k_TexelThousandths;
	const int64_t tz = z / k_TexelThousandths;
	if (tx >= map.side || tz >= map.side)
	{
		return std::nullopt;
	}
	const auto i = (static_cast<size_t>(tx) * static_cast<size_t>(map.side)) + static_cast<size_t>(tz);
	const auto metres = [](uint8_t byte) { return static_cast<int64_t>(byte) * 250; };
	const auto share = [](uint8_t byte) { return ((static_cast<int64_t>(byte) * 1000) + 127) / 255; };
	return WholeTexel {.built = metres(map.ground[(i * 4) + 0]),
	                   .sand = share(map.ground[(i * 4) + 1]),
	                   .fertility = share(map.ground[(i * 4) + 2]),
	                   .slope = static_cast<int64_t>(map.ground[(i * 4) + 3]) * 500,
	                   .fresh = metres(map.water[(i * 2) + 0]),
	                   .sea = metres(map.water[(i * 2) + 1]),
	                   .path = metres(map.paths[(i * 4) + 0]),
	                   .pathStrength = share(map.paths[(i * 4) + 1]),
	                   .vegetation = share(map.paths[(i * 4) + 2]),
	                   .sparse = metres(map.paths[(i * 4) + 3])};
}

bool mod_habitat::IsHabitatEntry(const mod_data::Entry& entry)
{
	return entry.table == k_HabitatTable;
}

mod_habitat::WordFertility mod_habitat::WordFertilityOf(std::span<const mod_data::Entry> entries,
                                                        std::span<const std::string_view> words)
{
	WordFertility out {.fertility = std::vector<std::optional<float>>(words.size()), .lines = {}};
	for (const auto& entry : entries)
	{
		if (!IsHabitatEntry(entry))
		{
			continue;
		}
		const auto where = "data." + std::string(k_HabitatTable) + "." + entry.row + "." + entry.field + " (" + entry.mod + ")";
		const auto word = std::ranges::find(words, std::string_view(entry.row));
		if (word == words.end())
		{
			out.lines.push_back(where + ": not a ground word; left out");
			continue;
		}
		if (entry.field != k_FertilityField)
		{
			out.lines.push_back(where + ": a ground word takes only its fertility; left out");
			continue;
		}
		if (entry.text.has_value() || entry.value < 0 || entry.value > 100)
		{
			out.lines.push_back(where + ": the fertility is a whole percent, 0 to 100; left out");
			continue;
		}
		out.fertility.at(static_cast<size_t>(word - words.begin())) = static_cast<float>(entry.value) / 100.0f;
	}
	return out;
}

float mod_habitat::Ease(float value, float least, float most, float ease)
{
	if (value < least)
	{
		return ease > 0.0f ? 1.0f - SmoothStep01((least - value) / ease) : 0.0f;
	}
	if (value > most)
	{
		return ease > 0.0f ? 1.0f - SmoothStep01((value - most) / ease) : 0.0f;
	}
	return 1.0f;
}

mod_habitat::SlopeFalloff mod_habitat::SlopeFalloffOf(float strength)
{
	const float s = std::clamp(strength, 0.0f, 1.0f);
	return {.start = 40.0f - (30.0f * s), .taken = std::min(1.0f, 1.2f * s)};
}

float mod_habitat::SlopeCoverOf(float degrees, float strength)
{
	const auto falloff = SlopeFalloffOf(strength);
	if (degrees <= 60.0f)
	{
		return 1.0f - (falloff.taken * SmoothStep01((degrees - falloff.start) / (60.0f - falloff.start)));
	}
	return (1.0f - falloff.taken) * (1.0f - SmoothStep01((degrees - 60.0f) / 15.0f));
}

float mod_habitat::SteepPoorOf(float degrees, float fertility)
{
	const float ease = SmoothStep01((degrees - 25.0f) / 20.0f);
	return 1.0f + ((fertility - 1.0f) * ease);
}

float mod_habitat::NotBuiltOf(float metres)
{
	return SmoothStep01(metres / k_BuiltEdge);
}

float mod_habitat::NotSandOf(float sand)
{
	return 1.0f - SmoothStep01((sand - 0.3f) / 0.3f);
}

float mod_habitat::CoverOf(const Texel& texel, float slopeStrength)
{
	return NotBuiltOf(texel.built) * NotPathOf(texel.path, texel.pathStrength) * NotSandOf(texel.sand) *
	       SlopeCoverOf(texel.slope, slopeStrength) * SteepPoorOf(texel.slope, texel.fertility) * texel.vegetation *
	       SparseCoverOf(texel.sparse);
}

float mod_habitat::SparseCoverOf(float metres)
{
	return 1.0f - ((1.0f - k_SparsePrintCover) * (1.0f - SmoothStep01(metres / k_BuiltEdge)));
}

float mod_habitat::SparseHeightOf(float metres)
{
	return 1.0f - ((1.0f - k_SparsePrintHeight) * (1.0f - SmoothStep01(metres / k_BuiltEdge)));
}

float mod_habitat::NotPathOf(float metres, float strength)
{
	return 1.0f - (strength * (1.0f - SmoothStep01(metres / k_BuiltEdge)));
}

mod_habitat::NearestPath mod_habitat::NearestPathOf(glm::vec2 point, std::span<const PathSegment> paths, float reach)
{
	NearestPath nearest {.metres = reach, .strength = 0.0f};
	for (const auto& path : paths)
	{
		const float edge = std::max(0.0f, DistanceToSegment(point, {path.a, path.b}) - (0.5f * path.width));
		if (edge < nearest.metres || (edge == nearest.metres && edge < reach && path.strength > nearest.strength))
		{
			nearest = {.metres = edge, .strength = path.strength};
		}
	}
	return nearest;
}

float mod_habitat::WeightOf(const Texel& texel, const Likes& likes)
{
	const auto ease = [](float value, const Range& range, float edge) { return Ease(value, range.least, range.most, edge); };
	return ease(texel.fresh, likes.fresh, k_FreshEase) * ease(texel.sea, likes.sea, k_SeaEase) *
	       ease(texel.sand, likes.sand, k_SandEase) * ease(texel.slope, likes.slope, k_SlopeEase) *
	       ease(texel.fertility, likes.fertility, k_FertilityEase);
}

std::array<float, mod_habitat::k_MostShaderRows> mod_habitat::SharesOf(const Texel& texel, std::span<const Likes> liked)
{
	std::array<float, k_MostShaderRows> shares {};
	float left = 1.0f;
	for (size_t i = 0; i < liked.size() && i < shares.size(); ++i)
	{
		shares.at(i) = std::min(WeightOf(texel, liked[i]), left);
		left -= shares.at(i);
	}
	return shares;
}

std::array<float, mod_habitat::k_MostShaderRows> mod_habitat::OverSharesOf(const Texel& texel, std::span<const Likes> over)
{
	std::array<float, k_MostShaderRows> shares {};
	float total = 0.0f;
	for (size_t i = 0; i < over.size() && i < shares.size(); ++i)
	{
		shares.at(i) = WeightOf(texel, over[i]);
		total += shares.at(i);
	}
	if (total > 1.0f)
	{
		for (auto& share : shares)
		{
			share /= total;
		}
	}
	return shares;
}

size_t mod_habitat::RowPicked(std::span<const float> shares, float draw)
{
	float sum = 0.0f;
	for (size_t i = 0; i < shares.size(); ++i)
	{
		sum += shares[i];
		if (draw < sum)
		{
			return i + 1;
		}
	}
	return 0;
}

float mod_habitat::DistanceToNearest(glm::vec2 point, std::span<const Triangle> triangles, float reach)
{
	float nearest = reach;
	for (const auto& triangle : triangles)
	{
		nearest = std::min(nearest, DistanceToTriangle(point, triangle));
		if (nearest <= 0.0f)
		{
			return 0.0f;
		}
	}
	return nearest;
}
