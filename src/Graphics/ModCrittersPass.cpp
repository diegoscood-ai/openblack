/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModCrittersPass.h"

#include <cmath>

#include <algorithm>
#include <numeric>
#include <string_view>
#include <tuple>
#include <unordered_map>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include "ECS/FireFlies.h"
#include "ECS/FishShoals.h"
#include "ModSdk/ModSdkScripts.h"

using namespace openblack;
using namespace openblack::graphics;
using mod_critters::Kind;

namespace
{
/// Whether a material is one of the named grounds
bool IsOneOf(uint32_t material, std::span<const std::string_view> names)
{
	return material < k_ModSdkGrounds.size() &&
	       std::ranges::find(names, std::string_view(k_ModSdkGrounds.at(material))) != names.end();
}

constexpr std::array<std::string_view, 11> k_Green = {
    "grass", "wet_grass", "dry_grass",          "rushes",       "ferns",    "corn",
    "scrub", "heather",   "forest_undergrowth", "jungle_floor", "wet_earth"};
// the ants' grounds: the earths (a village's too), the sands (the waterside's wet sand too), gravel, the dry and open
// grounds and the forests' floors
constexpr std::array<std::string_view, 16> k_Dry = {
    "earth",       "hard_earth", "wet_earth",          "sand",     "wet_sand",  "dry_grass",    "grass", "gravel",
    "small_rocks", "scrub",      "forest_undergrowth", "pavement", "river_mud", "jungle_floor", "ferns", "heather"};

uint32_t Mix(uint32_t h)
{
	h ^= h >> 16U;
	h *= 0x7FEB352DU;
	h ^= h >> 15U;
	h *= 0x846CA68BU;
	h ^= h >> 16U;
	return h;
}

} // namespace

float mod_critters_pass::ReachOf(const mod_critters::CritterKind& kind, float drawDistance)
{
	return drawDistance * std::clamp(kind.distanceShare, 0.0f, 1.0f);
}

mod_critters_pass::Facing mod_critters_pass::FacingOf(Kind kind)
{
	switch (kind)
	{
	case Kind::Ants:
		return Facing::Lying;
	// a butterfly lies flat as it flies, its picture's top along its flight, on two hinged wings (user, 2026-12-15)
	case Kind::Butterflies:
	// a firefly's insect the same, over the game's firefly, its heading from the firefly's own motion
	case Kind::Firefly:
		return Facing::Wings;
	case Kind::Grasshopper:
	case Kind::Crabs:
		return Facing::Upright;
	default:
		return Facing::Camera;
	}
}

float mod_critters_pass::HoverOf(Kind kind)
{
	switch (kind)
	{
	case Kind::Flies:
		return 1.5f;
	case Kind::Bees:
		return 0.8f;
	case Kind::Moths:
		return 2.0f;
	case Kind::Butterflies:
		return 1.2f;
	default:
		return 0.0f;
	}
}

bool mod_critters_pass::LivesOn(Kind kind, uint32_t material)
{
	constexpr std::array<std::string_view, 2> k_Sand = {"sand", "wet_sand"};
	switch (kind)
	{
	case Kind::Ants:
		return IsOneOf(material, k_Dry);
	case Kind::Crabs:
		return IsOneOf(material, k_Sand);
	default:
		return IsOneOf(material, k_Green);
	}
}

bool mod_critters_pass::LivesOnCell(const mod_critters::CritterKind& kind, std::optional<uint32_t> material,
                                    mod_plants::MaterialWord words)
{
	if (kind.ByWords())
	{
		return mod_plants::WordsMatch(kind.wordBiomes, kind.wordGrounds, words);
	}
	return material.has_value() && LivesOn(kind.kind, *material);
}

float mod_critters_pass::Hash01(int32_t x, int32_t z, uint32_t kind, uint32_t salt)
{
	uint32_t h = Mix(static_cast<uint32_t>(x) * 0x9E3779B1U);
	h = Mix(h ^ (static_cast<uint32_t>(z) * 0x85EBCA77U));
	h = Mix(h ^ (kind * 0xC2B2AE3DU));
	h = Mix(h ^ (salt * 0x27D4EB2FU));
	return static_cast<float>(h >> 8U) / static_cast<float>(1U << 24U);
}

float mod_critters_pass::TimeShare(const mod_critters::CritterKind& kind, const Inputs& inputs)
{
	// a firefly's insect whenever the game draws its firefly, whatever the hour: the game decides when they fly
	if (kind.kind == Kind::Firefly)
	{
		return 1.0f;
	}
	switch (kind.when)
	{
	case mod_critters::When::Day:
		return inputs.dayShare;
	case mod_critters::When::Night:
		return inputs.nightShare;
	case mod_critters::When::Always:
		return 1.0f;
	}
	return 0.0f;
}

std::vector<mod_critters_pass::Spot> mod_critters_pass::SpotsOf(const mod_critters::CritterKind& kind, uint32_t kindNumber,
                                                                const Inputs& inputs, const Land& land)
{
	std::vector<Spot> spots;
	SpotsOf(kind, kindNumber, inputs, land, spots);
	return spots;
}

void mod_critters_pass::SpotsOf(const mod_critters::CritterKind& kind, uint32_t kindNumber, const Inputs& inputs,
                                const Land& land, std::vector<Spot>& spots)
{
	spots.clear();
	const float timeShare = TimeShare(kind, inputs);
	if (!(timeShare > 0.0f) || !(kind.sizeMost > 0.0f))
	{
		return;
	}
	const auto sized = [&kind](int32_t x, int32_t z, uint32_t number, uint32_t salt) {
		return kind.sizeLeast + (kind.sizeMost - kind.sizeLeast) * Hash01(x, z, number, salt);
	};
	// a firefly's insect at each firefly the game drew near enough, whole within half its reach
	if (kind.kind == Kind::Firefly)
	{
		const float fireflyFar = ReachOf(kind, inputs.drawDistance);
		const float fireflyNear = fireflyFar * k_FireflyWholeShare;
		for (size_t f = 0; f < inputs.fireflies.size(); ++f)
		{
			const auto& at = inputs.fireflies[f];
			const float away = glm::distance(at, inputs.eye);
			if (!(away < fireflyFar))
			{
				continue;
			}
			const auto number = static_cast<int32_t>(f);
			spots.push_back(
			    {.place = at,
			     .size = sized(number, 0, kindNumber, 1),
			     .phase = Hash01(number, 0, kindNumber, 2),
			     .share = timeShare * std::clamp((fireflyFar - away) / std::max(fireflyFar - fireflyNear, 0.001f), 0.0f, 1.0f),
			     .key = static_cast<uint64_t>(f)});
		}
		return;
	}
	if (!land.heightAt || !land.materialAt)
	{
		return;
	}
	const float reach = ReachOf(kind, inputs.drawDistance);
	const int32_t firstX = static_cast<int32_t>(std::floor((inputs.eye.x - reach) / k_CellSize));
	const int32_t lastX = static_cast<int32_t>(std::floor((inputs.eye.x + reach) / k_CellSize));
	const int32_t firstZ = static_cast<int32_t>(std::floor((inputs.eye.z - reach) / k_CellSize));
	const int32_t lastZ = static_cast<int32_t>(std::floor((inputs.eye.z + reach) / k_CellSize));
	// the frame rate's share thins them as it thins the plants (FPS first, user, 2026-12-13)
	const float perCell = kind.density / 100.0f * std::clamp(inputs.thin, 0.0f, 1.0f);
	const float hover = HoverOf(kind.kind);
	const auto near = [&inputs, reach](const glm::vec3& at) {
		return glm::distance(glm::vec2(at.x, at.z), glm::vec2(inputs.eye.x, inputs.eye.z)) <= reach;
	};
	// a swarm at a flower or a light: its place's own hash, so it stays the same however the list is ordered
	const auto at = [&](const glm::vec3& place, float above, float loopShare, uint32_t salt) {
		const auto x = static_cast<int32_t>(std::lround(place.x * 4.0f));
		const auto z = static_cast<int32_t>(std::lround(place.z * 4.0f));
		Spot spot {.place = place + glm::vec3(0.0f, above, 0.0f),
		           .size = sized(x, z, kindNumber, salt + 2U),
		           .phase = Hash01(x, z, kindNumber, salt + 4U),
		           .speedA = 0.6f + (0.8f * Hash01(x, z, kindNumber, salt + 5U)),
		           .speedB = 0.6f + (0.8f * Hash01(x, z, kindNumber, salt + 6U)),
		           .share = timeShare,
		           .key = (static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32U) ^ static_cast<uint32_t>(z) ^
		                  (static_cast<uint64_t>(salt) << 60U),
		           .loopShare = loopShare};
		for (size_t p = 0; p < spot.phases.size(); ++p)
		{
			spot.phases.at(p) = glm::two_pi<float>() * Hash01(x, z, kindNumber, salt + 7U + static_cast<uint32_t>(p));
		}
		return spot;
	};
	// the bees at the 3D flowers, when the plants draw any
	if ((kind.kind == Kind::Bees || kind.kind == Kind::Butterflies) && !inputs.flowers.empty())
	{
		for (const auto& flower : inputs.flowers)
		{
			const auto x = static_cast<int32_t>(std::lround(flower.x * 4.0f));
			const auto z = static_cast<int32_t>(std::lround(flower.z * 4.0f));
			if (near(flower) && Hash01(x, z, kindNumber, 1U) < perCell)
			{
				spots.push_back(at(flower, hover, 1.0f, 1U));
				if (spots.size() >= k_MostOfAKind)
				{
					break;
				}
			}
		}
		if (kind.kind == Kind::Butterflies)
		{
			KeepNearestButterflies(spots, inputs.eye);
			PickStops(spots, inputs.flowers, kindNumber, land.cache);
		}
		return;
	}
	// the moths also at each night light
	// a cell's spots, kept when there is a cache (made each call without one)
	std::vector<std::optional<Spot>> unkept;
	const auto cellOf = [&land, &unkept](uint64_t key, glm::vec2 corner,
	                                     const auto& make) -> const std::vector<std::optional<Spot>>& {
		if (land.cache != nullptr)
		{
			return land.cache->Of(key, corner, make);
		}
		unkept = make();
		return unkept;
	};
	const auto keyOf = [kindNumber](uint32_t what, int32_t x, int32_t z) {
		return (static_cast<uint64_t>(kindNumber & 0xFFU) << 56U) | (static_cast<uint64_t>(what & 0xFU) << 52U) |
		       ((static_cast<uint64_t>(static_cast<uint32_t>(x)) & 0x3FFFFFFU) << 26U) |
		       (static_cast<uint64_t>(static_cast<uint32_t>(z)) & 0x3FFFFFFU);
	};
	if (kind.kind == Kind::Moths)
	{
		for (const auto& light : inputs.lights)
		{
			if (near(light) && spots.size() < k_MostOfAKind)
			{
				spots.push_back(at(light, 0.0f, k_LightLoopShare, 2U));
			}
		}
	}
	for (int32_t x = firstX; x <= lastX; ++x)
	{
		for (int32_t z = firstZ; z <= lastZ; ++z)
		{
			// a whole number of critters in the cell: its density's whole part and one more by the cell's hash (the
			// frame rate's share takes the first of the most its density gives)
			const auto count = static_cast<uint32_t>(perCell + Hash01(x, z, kindNumber, 0));
			if (count == 0)
			{
				continue;
			}
			const auto most = std::max(count, static_cast<uint32_t>((kind.density / 100.0f) + Hash01(x, z, kindNumber, 0)));
			const auto& kept = cellOf(keyOf(0U, x, z), glm::vec2(x, z) * k_CellSize, [&]() {
				std::vector<std::optional<Spot>> made;
				const auto material = land.materialAt({x, z});
				const auto words = kind.ByWords() && land.wordsAt ? land.wordsAt({x, z}) : mod_plants::MaterialWord {};
				if (!LivesOnCell(kind, material, words))
				{
					return made;
				}
				// the crabs only by the sea
				if (kind.kind == Kind::Crabs && (!land.seaNear || !land.seaNear({x, z})))
				{
					return made;
				}
				for (uint32_t n = 0; n < most; ++n)
				{
					const uint32_t salt = 16U + (n * 16U);
					const glm::vec2 place {(static_cast<float>(x) + Hash01(x, z, kindNumber, salt)) * k_CellSize,
					                       (static_cast<float>(z) + Hash01(x, z, kindNumber, salt + 1U)) * k_CellSize};
					const auto height = land.heightAt(place);
					// none on the ground on a footprint, nor on a bank but the crabs
					if (!height.has_value() ||
					    (hover <= 0.0f && land.onFootprint && land.onFootprint(place, kind.kind != Kind::Crabs)))
					{
						made.emplace_back();
						continue;
					}
					Spot spot {.place = {place.x, *height + hover, place.y},
					           .size = sized(x, z, kindNumber, salt + 2U),
					           .turn = Hash01(x, z, kindNumber, salt + 3U),
					           .phase = Hash01(x, z, kindNumber, salt + 4U),
					           // the fireflies' speeds, 0.6 to 1.4, and phases, 0 to 2 pi
					           .speedA = 0.6f + (0.8f * Hash01(x, z, kindNumber, salt + 5U)),
					           .speedB = 0.6f + (0.8f * Hash01(x, z, kindNumber, salt + 6U)),
					           // its cell and number, the same every frame
					           .key = (static_cast<uint64_t>(static_cast<uint32_t>(x)) << 40U) ^
					                  (static_cast<uint64_t>(static_cast<uint32_t>(z)) << 16U) ^ n};
					for (size_t p = 0; p < spot.phases.size(); ++p)
					{
						spot.phases.at(p) =
						    glm::two_pi<float>() * Hash01(x, z, kindNumber, salt + 7U + static_cast<uint32_t>(p));
					}
					if (FacingOf(kind.kind) == Facing::Lying && kind.kind != Kind::Butterflies)
					{
						const auto alongX = land.heightAt({place.x + 0.5f, place.y});
						const auto backX = land.heightAt({place.x - 0.5f, place.y});
						const auto alongZ = land.heightAt({place.x, place.y + 0.5f});
						const auto backZ = land.heightAt({place.x, place.y - 0.5f});
						if (alongX && backX && alongZ && backZ)
						{
							spot.slope = {*alongX - *backX, *alongZ - *backZ};
						}
					}
					made.push_back(spot);
				}
				return made;
			});
			for (uint32_t n = 0; n < std::min<size_t>(count, kept.size()); ++n)
			{
				if (!kept[n].has_value() ||
				    glm::distance(glm::vec2(kept[n]->place.x, kept[n]->place.z), glm::vec2(inputs.eye.x, inputs.eye.z)) > reach)
				{
					continue;
				}
				auto spot = *kept[n];
				spot.share = timeShare;
				spots.push_back(spot);
				if (spots.size() >= k_MostOfAKind)
				{
					break;
				}
			}
			if (spots.size() >= k_MostOfAKind)
			{
				break;
			}
		}
		if (spots.size() >= k_MostOfAKind)
		{
			break;
		}
	}
	if (kind.kind == Kind::Butterflies)
	{
		KeepNearestButterflies(spots, inputs.eye);
		// with no 3D flowers drawn (the plants off, or none near), each other's places on the ground are their flowers
		std::vector<glm::vec3> perches;
		perches.reserve(spots.size());
		for (const auto& spot : spots)
		{
			perches.push_back(spot.place - glm::vec3(0.0f, hover, 0.0f));
		}
		PickStops(spots, perches, kindNumber, land.cache);
	}
	return;
}

void mod_critters_pass::PickStops(std::vector<Spot>& spots, std::span<const glm::vec3> flowers, uint32_t kindNumber,
                                  SpotCache* cache)
{
	if (spots.empty() || flowers.size() < 2)
	{
		return;
	}
	// the butterflies whose flowers are kept take them; the grid is made only for those that come
	const auto keyOf = [kindNumber](const Spot& spot) { return spot.key ^ (static_cast<uint64_t>(kindNumber) << 56U); };
	bool missing = cache == nullptr;
	for (auto& spot : spots)
	{
		if (const auto* kept = cache != nullptr ? cache->StopsOf(keyOf(spot)) : nullptr; kept != nullptr)
		{
			spot.stops = kept->stops;
			spot.stopCount = kept->count;
		}
		else
		{
			missing = true;
		}
	}
	if (!missing)
	{
		return;
	}
	// the flowers by a grid of the reach, so each butterfly looks only at the nine about its own
	const auto gridOf = [](glm::vec3 at) {
		const auto x = static_cast<int64_t>(std::floor(at.x / k_WanderReach));
		const auto z = static_cast<int64_t>(std::floor(at.z / k_WanderReach));
		return (static_cast<uint64_t>(x) << 32U) ^ static_cast<uint64_t>(static_cast<uint32_t>(z));
	};
	std::unordered_map<uint64_t, std::vector<glm::vec3>> grid;
	for (const auto& flower : flowers)
	{
		grid[gridOf(flower)].push_back(flower);
	}
	for (auto& spot : spots)
	{
		if (cache != nullptr && cache->StopsOf(keyOf(spot)) != nullptr)
		{
			continue;
		}
		const glm::vec3 home(spot.place.x, 0.0f, spot.place.z);
		const auto hx = static_cast<int32_t>(std::lround(spot.place.x * 4.0f));
		const auto hz = static_cast<int32_t>(std::lround(spot.place.z * 4.0f));
		// 2 or 3, by its own hash
		const size_t wanted = Hash01(hx, hz, kindNumber, 40U) < 0.5f ? 2 : 3;
		std::vector<std::pair<float, glm::vec3>> near;
		const auto x = static_cast<int64_t>(std::floor(spot.place.x / k_WanderReach));
		const auto z = static_cast<int64_t>(std::floor(spot.place.z / k_WanderReach));
		for (int64_t dx = -1; dx <= 1; ++dx)
		{
			for (int64_t dz = -1; dz <= 1; ++dz)
			{
				const auto found =
				    grid.find((static_cast<uint64_t>(x + dx) << 32U) ^ static_cast<uint64_t>(static_cast<uint32_t>(z + dz)));
				if (found == grid.end())
				{
					continue;
				}
				for (const auto& flower : found->second)
				{
					const float away = glm::distance(glm::vec2(flower.x, flower.z), glm::vec2(home.x, home.z));
					if (away < 1.0f || away > k_WanderReach)
					{
						continue;
					}
					// the order the hash gives the flowers, the same for the butterfly whatever the list's order
					const auto fx = static_cast<int32_t>(std::lround(flower.x * 4.0f));
					const auto fz = static_cast<int32_t>(std::lround(flower.z * 4.0f));
					near.emplace_back(Hash01(hx ^ fx, hz ^ fz, kindNumber, 41U), flower);
				}
			}
		}
		std::ranges::sort(near, [](const auto& a, const auto& b) {
			return a.first != b.first ? a.first < b.first : std::tie(a.second.x, a.second.z) < std::tie(b.second.x, b.second.z);
		});
		spot.stopCount = static_cast<uint8_t>(std::min({wanted, near.size(), spot.stops.size()}));
		for (size_t i = 0; i < spot.stopCount; ++i)
		{
			// the flower's place from its own, at the same height above the land as at home
			spot.stops.at(i) =
			    glm::vec3(near[i].second.x - spot.place.x, near[i].second.y + HoverOf(Kind::Butterflies) - spot.place.y,
			              near[i].second.z - spot.place.z);
		}
		if (cache != nullptr)
		{
			cache->KeepStops(keyOf(spot), {.stops = spot.stops, .count = spot.stopCount});
		}
	}
}

void mod_critters_pass::NearGrid::File(std::span<const glm::vec3> things)
{
	_things.assign(things.begin(), things.end());
	_filed.clear();
	_filed.reserve(_things.size());
	for (size_t i = 0; i < _things.size(); ++i)
	{
		if (!std::isfinite(_things[i].x) || !std::isfinite(_things[i].z))
		{
			continue;
		}
		const auto x = static_cast<int32_t>(std::floor(_things[i].x / k_NearSquare));
		const auto z = static_cast<int32_t>(std::floor(_things[i].z / k_NearSquare));
		_filed.push_back({.square = KeyOf(x, z), .index = static_cast<uint32_t>(i)});
	}
	std::ranges::sort(
	    _filed, [](const Filed& a, const Filed& b) { return a.square != b.square ? a.square < b.square : a.index < b.index; });
}

void mod_critters_pass::KeepNearestButterflies(std::vector<Spot>& spots, glm::vec3 eye)
{
	const auto away = [eye](const Spot& spot) {
		return glm::distance(glm::vec2(spot.place.x, spot.place.z), glm::vec2(eye.x, eye.z));
	};
	std::ranges::stable_sort(spots, [&away](const Spot& a, const Spot& b) { return away(a) < away(b); });
	std::unordered_map<uint64_t, size_t> inCell;
	std::vector<Spot> kept;
	for (const auto& spot : spots)
	{
		if (kept.size() >= k_MostButterflies)
		{
			break;
		}
		const auto x = static_cast<int64_t>(std::floor(spot.place.x / k_CellSize));
		const auto z = static_cast<int64_t>(std::floor(spot.place.z / k_CellSize));
		auto& count = inCell[(static_cast<uint64_t>(x) << 32U) ^ static_cast<uint64_t>(static_cast<uint32_t>(z))];
		if (count < k_MostButterfliesACell)
		{
			++count;
			kept.push_back(spot);
		}
	}
	spots = std::move(kept);
}

const mod_critters_pass::SpotCache::Stops* mod_critters_pass::SpotCache::StopsOf(uint64_t key) const
{
	const auto found = _stops.find(key);
	return found != _stops.end() ? &found->second : nullptr;
}

void mod_critters_pass::SpotCache::KeepStops(uint64_t key, const Stops& stops)
{
	// the butterflies' flowers let go as they grow many, picked again as they come
	constexpr size_t k_MostStops = 4096;
	if (_stops.size() >= k_MostStops)
	{
		_stops.clear();
	}
	_stops.insert_or_assign(key, stops);
}

void mod_critters_pass::SpotCache::Begin(uint64_t token)
{
	if (token != _token)
	{
		_cells.clear();
		_stops.clear();
		_token = token;
	}
}

void mod_critters_pass::SpotCache::DropIn(glm::vec2 low, glm::vec2 high)
{
	std::erase_if(_cells, [low, high](const auto& entry) {
		const auto corner = entry.second.corner;
		return corner.x <= high.x && corner.x + k_CellSize >= low.x && corner.y <= high.y && corner.y + k_CellSize >= low.y;
	});
}

void mod_critters_pass::SpotCache::Trim(glm::vec2 eye, float reach, size_t most)
{
	if (_cells.size() <= most)
	{
		return;
	}
	std::erase_if(_cells, [eye, reach](const auto& entry) { return glm::distance(entry.second.corner, eye) > reach; });
}

mod_critters_pass::Row mod_critters_pass::RowOf(const mod_critters::CritterKind& kind, const Spot& spot, const Inputs& inputs)
{
	const auto facing = FacingOf(kind.kind);
	glm::vec3 place = spot.place;
	// the flying ones fly the fireflies' two loops about their place, as a hovering firefly does
	const bool flies =
	    (facing == Facing::Camera || kind.kind == Kind::Butterflies) && kind.kind != Kind::Firefly && kind.loop > 0.0f;
	float turn = spot.turn * glm::two_pi<float>();
	// a butterfly flying its own routine (StepButterfly): where it is, at its heading
	if (spot.heading.has_value())
	{
		turn = *spot.heading;
	}
	else if (flies)
	{
		// the hover routine: the fireflies' own loops about its place, its kind's size of them
		const float loops = kind.loop * spot.loopShare;
		const auto drift = [&](float seconds) {
			const mod_critters::movement::Hoverer hoverer {
			    .speedA = spot.speedA, .speedB = spot.speedB, .phases = spot.phases, .clock = seconds};
			return mod_critters::movement::HoverOffset(hoverer, loops, 1.0f);
		};
		place += drift(inputs.seconds);
		// a butterfly lying flat: its picture's top along where its loops take it next, its turn from that
		if (kind.kind == Kind::Butterflies)
		{
			constexpr float k_Ahead = 0.05f;
			const glm::vec3 going = drift(inputs.seconds + k_Ahead) - drift(inputs.seconds);
			if (glm::length(glm::vec2(going.x, going.z)) > 0.0f)
			{
				// the quad's top is along (-sin, cos) of its turn (vs_critter.sc)
				turn = std::atan2(-going.x, going.z);
			}
		}
	}
	// its frame: a grasshopper's as it hops (at rest on its first), the others along their loop from their own phase
	uint32_t frame = spot.frame.value_or(0);
	// a butterfly on one frame, its wings most open, split between its two wings that beat by their angle
	float wing = 0.0f;
	if (facing == Facing::Wings)
	{
		// the wings' angle of the frame the GIF would show now, on its own delays from the butterfly's own phase
		const uint64_t loopMs = std::accumulate(kind.frames.delays.begin(), kind.frames.delays.end(), uint64_t {0});
		// (slow while it rests on a flower)
		const float wingSeconds = spot.resting ? inputs.seconds * 0.3f : inputs.seconds;
		const uint32_t shown =
		    mod_critters::FrameAt(kind.frames.delays, wingSeconds + (spot.phase * static_cast<float>(loopMs) / 1000.0f));
		frame = kind.frames.widest;
		wing = shown < kind.frames.wingAngles.size() ? kind.frames.wingAngles[shown] : 0.0f;
	}
	else if (kind.kind != Kind::Grasshopper && !spot.frame.has_value())
	{
		const uint64_t loopMs = std::accumulate(kind.frames.delays.begin(), kind.frames.delays.end(), uint64_t {0});
		frame = mod_critters::FrameAt(kind.frames.delays, inputs.seconds + (spot.phase * static_cast<float>(loopMs) / 1000.0f));
	}
	const auto box = mod_critters::BoxOf(kind.frames, frame);
	return {glm::vec4(place, spot.size), glm::vec4(box.u, box.v, box.width, box.height),
	        glm::vec4(static_cast<float>(facing), spot.mirrored ? 1.0f : 0.0f, spot.share, wing),
	        // a winged one's body width of its picture's in z (it flies on no slope)
	        facing == Facing::Wings ? glm::vec4(std::cos(turn), std::sin(turn),
	                                            kind.frames.frameWidth > 0 ? static_cast<float>(kind.frames.bodyWidth) /
	                                                                             static_cast<float>(kind.frames.frameWidth)
	                                                                       : 0.0f,
	                                            0.0f)
	                                : glm::vec4(std::cos(turn), std::sin(turn), spot.slope.x, spot.slope.y)};
}

namespace
{
/// The first of `near` within `reach` of a place, as the direction away from it along the ground
std::optional<glm::vec2> AwayWithin(const mod_critters_pass::NearGrid& near, glm::vec3 place, float reach)
{
	const auto first = near.FirstWithin(place, reach, [place, reach](const glm::vec3& thing) {
		return glm::length(glm::vec2(place.x - thing.x, place.z - thing.z)) < reach;
	});
	if (!first.has_value())
	{
		return std::nullopt;
	}
	const glm::vec2 from(place.x - first->x, place.z - first->z);
	const float away = glm::length(from);
	return away > 0.001f ? from / away : glm::vec2(1.0f, 0.0f);
}

/// The first of `near` within the flee trigger of a place, as the direction away from it along the ground
std::optional<glm::vec2> AwayFrom(const mod_critters_pass::NearGrid& near, glm::vec3 place)
{
	return AwayWithin(near, place, mod_critters_pass::k_FleeTrigger);
}

float Smooth(double t)
{
	const auto clamped = static_cast<float>(std::clamp(t, 0.0, 1.0));
	return clamped * clamped * (3.0f - (2.0f * clamped));
}
} // namespace

glm::vec3 mod_critters_pass::ButterflyTarget(const Spot& spot, uint8_t target)
{
	return target == 0 || target > spot.stopCount ? spot.place : spot.place + spot.stops.at(target - 1U);
}

namespace
{
using mod_critters_pass::Butterfly;
using mod_critters_pass::Spot;
// a butterfly's longest step, how fast it eases onto a flower, how much it turns at rest, its weave's width (radians)
// and pace, its bob's pace, how near it is there, and how fast it climbs away (its rest: ButterflyNumbers)
constexpr float k_LongestStep = 0.25f;
constexpr float k_EaseRate = 4.0f;
constexpr float k_RestTurn = 0.3f;
constexpr float k_Weave = 0.35f;
constexpr float k_WeavePace = 2.2f;
constexpr float k_BobPace = 5.0f;
constexpr float k_There = 0.35f;
// (or a little farther after a long flight, so it never circles a flower it cannot reach)
constexpr float k_ThereLate = 0.8f;
constexpr float k_LateSeconds = 30.0f;
constexpr float k_FleeClimb = 0.6f;

/// One step of a butterfly's flight: the butterfly, its spot, the step's seconds and its hash's place and kind
struct ButterflyStep
{
	Butterfly& butterfly;
	const Spot& spot;
	float dt {0.0f};
	int32_t hx {0};
	int32_t hz {0};
	uint32_t kindNumber {0};
	mod_critters_pass::ButterflyNumbers numbers {};
};

/// How long it rests on its flower after so many legs, by the hash
[[nodiscard]] float RestFor(const ButterflyStep& step, uint32_t legs)
{
	return step.numbers.restLeast +
	       (step.numbers.restSpread * mod_critters_pass::Hash01(step.hx, step.hz, step.kindNumber, 60U + legs));
}

/// Where its heading points along the ground
[[nodiscard]] glm::vec2 Forward(const Butterfly& butterfly)
{
	return {-std::sin(butterfly.heading), std::cos(butterfly.heading)};
}

/// Its heading turned towards a direction along the ground, at most the turn rate
void TurnTowards(Butterfly& butterfly, glm::vec2 direction, float dt)
{
	if (glm::length(direction) <= 1.0e-4f)
	{
		return;
	}
	const float wanted = std::atan2(-direction.x, direction.y);
	float delta = std::remainder(wanted - butterfly.heading, glm::two_pi<float>());
	delta = std::clamp(delta, -mod_critters_pass::k_ButterflyTurn * dt, mod_critters_pass::k_ButterflyTurn * dt);
	butterfly.heading += delta;
}

/// On its flower, eased onto it, turning a little now and then; then off to the next flower: one of its stops, now and
/// then home
void StepRest(const ButterflyStep& step)
{
	auto& butterfly = step.butterfly;
	const auto& spot = step.spot;
	const auto at = mod_critters_pass::ButterflyTarget(spot, butterfly.target);
	butterfly.place = glm::mix(butterfly.place, at, std::min(1.0f, step.dt * k_EaseRate));
	butterfly.heading += k_RestTurn * std::sin((butterfly.timer * 0.9f) + spot.phase * glm::two_pi<float>()) * step.dt;
	butterfly.timer -= step.dt;
	if (butterfly.timer > 0.0f)
	{
		return;
	}
	++butterfly.legs;
	const uint8_t count = spot.stopCount;
	uint8_t next = 0;
	if (count > 0 &&
	    !(butterfly.target != 0 && mod_critters_pass::Hash01(step.hx, step.hz, step.kindNumber, 70U + butterfly.legs) < 0.3f))
	{
		next = static_cast<uint8_t>(
		    1U + static_cast<uint32_t>(mod_critters_pass::Hash01(step.hx, step.hz, step.kindNumber, 80U + butterfly.legs) *
		                               static_cast<float>(count)) %
		             count);
		if (next == butterfly.target)
		{
			next = static_cast<uint8_t>((next % count) + 1U);
		}
	}
	if (next != butterfly.target || count == 0)
	{
		butterfly.phase = count == 0 ? Butterfly::Phase::Rest : Butterfly::Phase::Fly;
		butterfly.target = next;
		butterfly.from = butterfly.place;
		butterfly.flown = 0.0f;
	}
	butterfly.timer = RestFor(step, butterfly.legs);
}

/// To its flower: a slow weave about the way, steady and slowing over the last metre, rising from its leg's start to
/// the flower mid-flight and bobbing; there, it rests
void StepFly(const ButterflyStep& step)
{
	auto& butterfly = step.butterfly;
	const auto& spot = step.spot;
	const auto at = mod_critters_pass::ButterflyTarget(spot, butterfly.target);
	const glm::vec2 to(at.x - butterfly.place.x, at.z - butterfly.place.z);
	const float left = glm::length(to);
	const float leg = std::max(glm::distance(glm::vec2(butterfly.from.x, butterfly.from.z), glm::vec2(at.x, at.z)), 0.5f);
	butterfly.flown += step.dt;
	const float weave = k_Weave * std::sin((butterfly.flown * k_WeavePace) + spot.phase * glm::two_pi<float>());
	const glm::vec2 way = left > 1.0e-4f ? to / left : Forward(butterfly);
	const glm::vec2 woven(way.x * std::cos(weave) - way.y * std::sin(weave), way.x * std::sin(weave) + way.y * std::cos(weave));
	TurnTowards(butterfly, left > 1.0f ? woven : way, step.dt);
	const float speed = step.numbers.speed * std::clamp(left, 0.25f, 1.0f);
	const glm::vec2 moved = Forward(butterfly) * (speed * step.dt);
	butterfly.place.x += moved.x;
	butterfly.place.z += moved.y;
	const float along = std::clamp(1.0f - (left / leg), 0.0f, 1.0f);
	const float arc = std::sin(glm::pi<float>() * along) * (mod_critters_pass::k_ButterflyRise + (0.05f * leg));
	const float bob = mod_critters_pass::k_ButterflyBob * std::sin(butterfly.flown * k_BobPace) * std::min(1.0f, left);
	butterfly.place.y = glm::mix(butterfly.from.y, at.y, along) + arc + bob;
	if (left < k_There || (left < k_ThereLate && butterfly.flown > k_LateSeconds))
	{
		butterfly.phase = Butterfly::Phase::Rest;
		butterfly.timer = RestFor(step, butterfly.legs);
	}
}

/// Away from what came near, faster, climbing; then home
void StepFlee(const ButterflyStep& step)
{
	auto& butterfly = step.butterfly;
	const glm::vec2 away(butterfly.from.x - butterfly.place.x, butterfly.from.z - butterfly.place.z);
	TurnTowards(butterfly, glm::length(away) > 0.1f ? away : Forward(butterfly), step.dt);
	const glm::vec2 moved = Forward(butterfly) * (mod_critters_pass::k_ButterflyFleeSpeed * step.dt);
	butterfly.place.x += moved.x;
	butterfly.place.z += moved.y;
	butterfly.place.y += k_FleeClimb * step.dt;
	butterfly.from += glm::vec3(moved.x, 0.0f, moved.y);
	butterfly.timer -= step.dt;
	if (butterfly.timer <= 0.0f)
	{
		butterfly.phase = Butterfly::Phase::Fly;
		butterfly.target = 0;
		butterfly.from = butterfly.place;
		butterfly.flown = 0.0f;
	}
}
} // namespace

mod_critters_pass::ButterflyNumbers mod_critters_pass::ButterflyNumbersOf(const mod_critters::Movement& movement)
{
	ButterflyNumbers numbers;
	if (movement.speedLeast.has_value() && movement.speedMost.has_value())
	{
		numbers.speed = (*movement.speedLeast + *movement.speedMost) * 0.5f;
	}
	if (movement.restLeast.has_value() && movement.restMost.has_value())
	{
		numbers.restLeast = *movement.restLeast;
		numbers.restSpread = *movement.restMost - *movement.restLeast;
	}
	return numbers;
}

void mod_critters_pass::StepButterfly(Butterfly& butterfly, Spot& spot, float seconds, const NearGrid& near,
                                      uint32_t kindNumber, const ButterflyNumbers& numbers)
{
	using Phase = Butterfly::Phase;
	const ButterflyStep step {.butterfly = butterfly,
	                          .spot = spot,
	                          .dt = std::clamp(seconds, 0.0f, k_LongestStep),
	                          .hx = static_cast<int32_t>(std::lround(spot.place.x * 4.0f)),
	                          .hz = static_cast<int32_t>(std::lround(spot.place.z * 4.0f)),
	                          .kindNumber = kindNumber,
	                          .numbers = numbers};
	if (!butterfly.made)
	{
		butterfly = {.made = true,
		             .phase = Phase::Rest,
		             .place = spot.place,
		             .heading = spot.turn * glm::two_pi<float>(),
		             .timer = RestFor(step, 0) * Hash01(step.hx, step.hz, kindNumber, 59U),
		             .from = spot.place};
	}
	// what comes near: away from it, faster, for a while, then home
	if (butterfly.phase != Phase::Flee)
	{
		if (const auto away = AwayFrom(near, butterfly.place); away.has_value() && step.dt > 0.0f)
		{
			butterfly.phase = Phase::Flee;
			butterfly.timer = k_ButterflyFleeSeconds;
			butterfly.from = butterfly.place + glm::vec3(away->x, 0.0f, away->y);
		}
	}
	switch (butterfly.phase)
	{
	case Phase::Rest:
		StepRest(step);
		break;
	case Phase::Fly:
		StepFly(step);
		break;
	case Phase::Flee:
		StepFlee(step);
		break;
	}
	spot.place = butterfly.place;
	spot.heading = butterfly.heading;
	spot.resting = butterfly.phase == Phase::Rest;
}

mod_critters::movement::SwimRoutine mod_critters_pass::SwimRoutineOf(const mod_critters::Movement& movement)
{
	mod_critters::movement::SwimRoutine routine;
	routine.speedLeast = movement.speedLeast.value_or(routine.speedLeast);
	routine.speedMost = movement.speedMost.value_or(routine.speedMost);
	constexpr float k_Bob = 0.3f;
	routine.bob = k_Bob;
	return routine;
}

mod_critters::movement::StreamKey mod_critters_pass::StreamKeyOf(const mod_critters::CritterKind& kind, uint64_t land,
                                                                 uint64_t spotKey, uint32_t kindNumber)
{
	return {.mod = mod_critters::movement::SeedOf(kind.mod),
	        .land = land,
	        .cellX = static_cast<int32_t>(spotKey & 0xFFFFFFFFU),
	        .cellZ = static_cast<int32_t>(spotKey >> 32U),
	        .kind = kindNumber,
	        .spot = 0};
}

void mod_critters_pass::StepSwimmer(Mover& mover, const mod_critters::CritterKind& kind, Spot& spot, float seconds,
                                    const NearGrid& near, const mod_critters::movement::StreamKey& key)
{
	const auto routine = SwimRoutineOf(kind.movement);
	mod_critters::movement::Stream stream(key, mover.draws);
	if (!mover.made)
	{
		mover.made = true;
		mover.swimmer = mod_critters::movement::MakeSwimmer(routine, spot.place, stream);
		mover.point = spot.place;
		mover.timer = 0.0f;
	}
	const glm::vec3 home(spot.place);
	if (seconds > 0.0f)
	{
		const auto draws = mod_critters::movement::DrawsOf(stream);
		ecs::RetargetPoint(mover.point, mover.timer, home, kind.movement.reach.value_or(k_SwimReach), seconds, draws);
		// what comes near: its point darts off, the swimmer flees as a fish from a splash
		const float flee = kind.movement.flee.value_or(k_FleeTrigger);
		// (the first thing within a fish's scare of it, its squared distance summed as ScareFish sums it)
		const glm::vec3 at = mover.swimmer.position;
		const auto scare = near.FirstWithin(at, flee, [at, flee](const glm::vec3& thing) {
			const float dx = thing.x - at.x;
			const float dy = thing.y - at.y;
			const float dz = thing.z - at.z;
			return dz * dz + dy * dy + dx * dx < flee * flee;
		});
		if (scare.has_value() && ecs::ScareFish(mover.swimmer, *scare, flee, 2.0f))
		{
			mover.point = ecs::DartPoint(home, flee, draws);
		}
		mod_critters::movement::StepSwim(mover.swimmer, mover.point, seconds);
		mover.clock += seconds;
	}
	mover.draws = stream.Drawn();
	spot.place = mod_critters::movement::SwimDrawnAt(mover.swimmer, routine, mover.clock);
	// its picture's top along its heading
	spot.heading = mover.swimmer.heading;
}

mod_critters::movement::WalkRoutine mod_critters_pass::WalkRoutineOf(const mod_critters::Movement& movement)
{
	mod_critters::movement::WalkRoutine routine;
	routine.speedLeast = movement.speedLeast.value_or(routine.speedLeast);
	routine.speedMost = movement.speedMost.value_or(routine.speedMost);
	if (movement.reach.has_value())
	{
		routine.legMost = *movement.reach;
		routine.legLeast = *movement.reach * 0.25f;
	}
	routine.pauseLeast = movement.restLeast.value_or(routine.pauseLeast);
	routine.pauseMost = movement.restMost.value_or(routine.pauseMost);
	routine.sideways = movement.sideways.value_or(false);
	return routine;
}

void mod_critters_pass::StepWalker(Mover& mover, const mod_critters::CritterKind& kind, Spot& spot, float seconds,
                                   const NearGrid& near, glm::vec2 cameraRight,
                                   const std::function<std::optional<float>(glm::vec2)>& heightAt,
                                   const std::function<bool(glm::vec2)>& allowed, const mod_critters::movement::StreamKey& key)
{
	namespace movement = mod_critters::movement;
	const auto routine = WalkRoutineOf(kind.movement);
	movement::Stream stream(key, mover.draws);
	if (!mover.made)
	{
		mover.made = true;
		mover.walker = movement::MakeWalker(routine, glm::vec2(spot.place.x, spot.place.z), stream);
	}
	const float hover =
	    spot.place.y - (heightAt ? heightAt(glm::vec2(spot.place.x, spot.place.z)).value_or(spot.place.y) : spot.place.y);
	if (mover.hidden > 0.0f)
	{
		mover.hidden -= seconds;
		if (mover.hidden <= 0.0f)
		{
			// up again near where it hid
			const float angle = stream.Between(0.0f, glm::two_pi<float>());
			const float reach = stream.Between(0.0f, k_CrabComeUp);
			const glm::vec2 next = mover.walker.at + glm::vec2(std::cos(angle), std::sin(angle)) * reach;
			if (allowed == nullptr || allowed(next))
			{
				mover.walker.at = next;
			}
			mover.hidden = 0.0f;
		}
	}
	else if (seconds > 0.0f)
	{
		const bool jumper = kind.kind == Kind::Grasshopper;
		mover.landed += mover.running ? 0.0f : seconds;
		// what comes near: it runs off, away from it (a grasshopper jumps, along the camera's right or left, its jump's
		// length its GIF's at twice its speed, once it has rested since it last landed)
		if (!mover.running && (!jumper || mover.landed >= k_JumpRest))
		{
			const glm::vec3 place(mover.walker.at.x, spot.place.y, mover.walker.at.y);
			const auto away = jumper ? AwayWithin(near, place, k_JumpTrigger) : AwayFrom(near, place);
			if (away.has_value())
			{
				const glm::vec2 way = jumper ? (glm::dot(*away, cameraRight) >= 0.0f ? cameraRight : -cameraRight) : *away;
				mover.walker.heading = std::atan2(way.y, way.x);
				mover.walker.pauseLeft = 0.0f;
				mover.running = true;
				mover.ran = 0.0f;
				if (jumper)
				{
					const float jumpSeconds = std::max(JumpSeconds(kind.frames), 0.05f);
					mover.walker.legLeft = spot.size * k_JumpReach;
					mover.walker.speed = mover.walker.legLeft / jumpSeconds;
				}
				else
				{
					mover.walker.legLeft = k_RunReach;
					mover.walker.speed = k_RunSpeed;
				}
			}
		}
		movement::StepWalk(mover.walker, routine, seconds, stream, allowed);
		mover.ran += mover.running ? seconds : 0.0f;
		if (mover.running && mover.walker.legLeft <= 0.0f)
		{
			mover.running = false;
			mover.landed = 0.0f;
			// a crab buries itself where its run ended
			if (kind.kind == Kind::Crabs)
			{
				mover.hidden = k_CrabBuried;
			}
		}
	}
	mover.draws = stream.Drawn();
	const auto ground = heightAt ? heightAt(mover.walker.at) : std::nullopt;
	spot.place = glm::vec3(mover.walker.at.x, ground.value_or(spot.place.y - hover) + hover, mover.walker.at.y);
	spot.share = mover.hidden > 0.0f ? 0.0f : spot.share;
	const float facing = movement::WalkerFacing(mover.walker, routine);
	spot.turn = facing / glm::two_pi<float>();
	const glm::vec2 way(std::cos(mover.walker.heading), std::sin(mover.walker.heading));
	spot.mirrored = routine.sideways && glm::dot(way, cameraRight) < 0.0f;
	// a grasshopper: on its first frame at rest, its GIF at twice its speed while it jumps, upright, mirrored when it
	// jumps to the camera's left (its GIF jumps to its right)
	if (kind.kind == Kind::Grasshopper)
	{
		spot.frame = mover.running ? mod_critters::FrameAt(kind.frames.delays, mover.ran * k_JumpSpeed) : 0U;
		spot.mirrored = glm::dot(way, cameraRight) < 0.0f;
		spot.turn = 0.0f;
	}
}

float mod_critters_pass::JumpSeconds(const mod_critters::Frames& frames)
{
	const uint64_t loopMs = std::accumulate(frames.delays.begin(), frames.delays.end(), uint64_t {0});
	return static_cast<float>(loopMs) * 0.001f / k_JumpSpeed;
}
