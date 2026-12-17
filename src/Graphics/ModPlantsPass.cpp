/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModPlantsPass.h"

#include <cmath>

#include <algorithm>
#include <tuple>

#include <glm/geometric.hpp>

using namespace openblack::graphics;
using namespace openblack::graphics::mod_plants_pass;

namespace
{
constexpr float k_CellSize = 10.0f;
} // namespace

uint32_t PlantCache::NumberOf(glm::u16vec2 cell) const
{
	return (static_cast<uint32_t>(cell.x) * static_cast<uint32_t>(_side)) + cell.y;
}

namespace
{
} // namespace

std::vector<glm::u16vec2> mod_plants_pass::CellsWithin(glm::vec2 point, float distance, int side)
{
	std::vector<std::pair<float, glm::u16vec2>> found;
	if (!(distance > 0.0f))
	{
		return {};
	}
	const int reach = static_cast<int>(std::ceil(distance / k_CellSize)) + 1;
	const int centreX = static_cast<int>(std::floor(point.x / k_CellSize));
	const int centreZ = static_cast<int>(std::floor(point.y / k_CellSize));
	for (int z = std::max(0, centreZ - reach); z <= std::min(side - 1, centreZ + reach); ++z)
	{
		for (int x = std::max(0, centreX - reach); x <= std::min(side - 1, centreX + reach); ++x)
		{
			const glm::vec2 middle((static_cast<float>(x) + 0.5f) * k_CellSize, (static_cast<float>(z) + 0.5f) * k_CellSize);
			const float d = glm::distance(middle, point);
			if (d <= distance)
			{
				found.emplace_back(d, glm::u16vec2(static_cast<uint16_t>(x), static_cast<uint16_t>(z)));
			}
		}
	}
	std::ranges::stable_sort(found, {}, [](const auto& entry) { return entry.first; });
	std::vector<glm::u16vec2> cells;
	cells.reserve(found.size());
	for (const auto& [d, cell] : found)
	{
		cells.push_back(cell);
	}
	return cells;
}

std::array<glm::vec4, 5> mod_plants_pass::MeshRowOf(const PlacedPlant& plant, float meshHeight)
{
	constexpr float k_Turn = 6.28318530718f;
	const float scale = meshHeight > 0.0f ? plant.foot.w / meshHeight : 1.0f;
	const float angle = plant.turn * k_Turn;
	const float c = std::cos(angle) * scale;
	const float s = std::sin(angle) * scale;
	// the bend shears the upright: the top, meshHeight up, moves by the bend
	const float shearX = meshHeight > 0.0f ? plant.look.z / meshHeight : 0.0f;
	const float shearZ = meshHeight > 0.0f ? plant.look.w / meshHeight : 0.0f;
	return {
	    glm::vec4(c, 0.0f, -s, 0.0f),
	    glm::vec4(shearX, scale, shearZ, 0.0f),
	    glm::vec4(s, 0.0f, c, 0.0f),
	    glm::vec4(plant.foot.x, plant.foot.y, plant.foot.z, 0.0f),
	    glm::vec4(0.0f),
	};
}

std::array<glm::vec4, 5> mod_plants_pass::MeshCellRowOf(const PlacedPlant& plant, float meshHeight)
{
	auto row = MeshRowOf(plant, meshHeight);
	row[0].w = plant.print.x;
	row[1].w = plant.print.y;
	row[2].w = plant.print.z;
	row[3].w = plant.pick;
	return row;
}

float mod_plants_pass::PrintShareNow(glm::vec3 print, float clock)
{
	const float faded = std::clamp((clock - print.z) / k_PrintFadeSeconds, 0.0f, 1.0f);
	// smoothed as mod_plants::FootprintRamp across a margin of 1
	const float stored = std::clamp(print.y + ((print.x - print.y) * faded), 0.0f, 1.0f);
	return stored * stored * (3.0f - (2.0f * stored));
}

glm::vec3 mod_plants_pass::PrintChanged(glm::vec3 print, float share, float clock)
{
	const float faded = std::clamp((clock - print.z) / k_PrintFadeSeconds, 0.0f, 1.0f);
	return {share, print.y + ((print.x - print.y) * faded), clock};
}

bool mod_plants_pass::PrintSettledAt(glm::vec3 print, float share, float clock)
{
	return print.x == share && clock - print.z >= k_PrintFadeSeconds;
}

std::vector<std::array<glm::vec4, 5>> mod_plants_pass::PreviewMeshRows(std::span<const glm::vec4> feet,
                                                                       std::span<const glm::vec2> turns, float meshHeight)
{
	constexpr float k_Turn = 6.28318530718f;
	std::vector<std::array<glm::vec4, 5>> rows;
	rows.reserve(feet.size());
	for (size_t i = 0; i < feet.size(); ++i)
	{
		const auto turn = i < turns.size() ? turns[i] : glm::vec2(1.0f, 0.0f);
		float angle = std::atan2(turn.y, turn.x) / k_Turn;
		angle = angle < 0.0f ? angle + 1.0f : angle;
		const PlacedPlant plant {.foot = feet[i], .turn = angle, .pick = 0.0f, .mesh = true};
		rows.push_back(MeshCellRowOf(plant, meshHeight));
	}
	return rows;
}

uint32_t mod_plants_pass::KeptMeshRows(std::span<const std::array<glm::vec4, 5>> rows, glm::vec3 eye, float drawDistance,
                                       float budgetShare, float clock, bool footprints)
{
	uint32_t kept = 0;
	for (const auto& row : rows)
	{
		const glm::vec3 foot(row[3]);
		const float printShare = footprints ? PrintShareNow({row[0].w, row[1].w, row[2].w}, clock) : 1.0f;
		const float share = DistanceShare(glm::distance(eye, foot), drawDistance, true) * budgetShare * printShare;
		kept += Drawn(row[3].w, share) ? 1U : 0U;
	}
	return kept;
}

glm::vec4 mod_plants_pass::LyingOf(float turn, glm::vec2 heightsAlongX, glm::vec2 heightsAlongZ)
{
	constexpr float k_Turn = 6.28318530718f;
	const float angle = turn * k_Turn;
	return {std::cos(angle), std::sin(angle), heightsAlongX.y - heightsAlongX.x, heightsAlongZ.y - heightsAlongZ.x};
}

glm::vec4 mod_plants_pass::PlaneOf(float turn, glm::vec2 lean)
{
	constexpr float k_Turn = 6.28318530718f;
	const float angle = turn * k_Turn;
	return {std::cos(angle), std::sin(angle), lean.x, lean.y};
}

float mod_plants_pass::DistanceShare(float distance, float drawDistance, bool mesh)
{
	const float far = mesh ? k_FarMeshShare : k_FarSpriteShare;
	if (drawDistance <= 0.0f)
	{
		return far;
	}
	const float along = std::clamp(((distance / drawDistance) - k_ThinFrom) / (1.0f - k_ThinFrom), 0.0f, 1.0f);
	return 1.0f - ((1.0f - far) * along);
}

double mod_plants_pass::WantedOf(std::span<const CellWeight> seen, glm::vec3 eye, float drawDistance)
{
	double wanted = 0.0;
	for (const auto& weight : seen)
	{
		const float away = glm::distance(eye, weight.centre);
		wanted += (weight.sprites * DistanceShare(away, drawDistance, false)) +
		          (weight.meshes * DistanceShare(away, drawDistance, true));
	}
	return wanted;
}

float mod_plants_pass::BudgetShare(double wanted, uint32_t budget)
{
	if (budget == 0 || wanted <= static_cast<double>(budget))
	{
		return 1.0f;
	}
	return static_cast<float>(static_cast<double>(budget) / wanted);
}

float mod_plants_pass::NextAutoShare(float share, float frameMs, float targetMs)
{
	constexpr float k_Over = 1.1f;
	constexpr float k_Under = 0.9f;
	constexpr float k_Fewer = 0.9f;
	constexpr float k_More = 1.03f;
	if (!(targetMs > 0.0f) || !(frameMs > 0.0f) || frameMs > k_HitchMs)
	{
		return share;
	}
	if (frameMs > targetMs * k_Over)
	{
		return std::max(share * k_Fewer, k_LeastAutoShare);
	}
	if (frameMs < targetMs * k_Under)
	{
		return std::min(share * k_More, 1.0f);
	}
	return share;
}

mod_plants_pass::AutoShare mod_plants_pass::StepAutoShare(AutoShare state, float frameMs, float targetMs)
{
	if (!(targetMs > 0.0f) || !(frameMs > 0.0f) || frameMs > k_HitchMs)
	{
		return state;
	}
	const float next = NextAutoShare(state.share, frameMs, targetMs);
	if (next < state.share)
	{
		state.under = 0;
		if (++state.over >= k_OverFrames)
		{
			state = {.share = next};
		}
	}
	else if (next > state.share)
	{
		state.over = 0;
		if (++state.under >= k_UnderFrames)
		{
			state = {.share = next};
		}
	}
	else
	{
		state.over = 0;
		state.under = 0;
	}
	return state;
}

float mod_plants_pass::EaseShare(float drawn, float target, float seconds)
{
	if (!(drawn > 0.0f) || !(target > 0.0f))
	{
		return target;
	}
	const float most = std::exp(k_ShareRate * std::max(seconds, 0.0f));
	return std::clamp(target, drawn / most, drawn * most);
}

float mod_plants_pass::ThinScale(float pick, float cut, float band)
{
	if (!(pick < cut))
	{
		return 0.0f;
	}
	const float t = std::clamp((cut - pick) / std::max(band * cut, 1.0e-6f), 0.0f, 1.0f);
	return t * t * (3.0f - (2.0f * t));
}

glm::vec2 mod_plants_pass::WindSway(glm::vec2 foot, float height, const Wind& wind, float strength)
{
	const float speed = glm::length(wind.velocity);
	if (!(speed > 0.0f) || !(strength > 0.0f))
	{
		return glm::vec2(0.0f);
	}
	constexpr float k_Turn = 6.28318530718f;
	const glm::vec2 downwind = wind.velocity / speed;
	const float lean = std::min(k_MostWindLean, k_WindLeanPerSpeed * speed) * strength;
	const float gust = 0.5f * (1.0f + std::sin(k_Turn * ((glm::dot(foot, downwind) / k_WindGustLength) - wind.phase)));
	return downwind * (lean * ((1.0f - k_WindGust) + (k_WindGust * gust)) * height);
}

Wind mod_plants_pass::NextWind(const Wind& wind, glm::vec2 velocity, float seconds)
{
	if (!(seconds > 0.0f))
	{
		return wind;
	}
	Wind next;
	next.velocity = wind.velocity + ((velocity - wind.velocity) * std::min(1.0f, seconds / k_WindEase));
	const float speed = std::max(glm::length(next.velocity), k_LeastGustSpeed);
	const float phase = wind.phase + (speed * seconds / k_WindGustLength);
	next.phase = phase - std::floor(phase);
	return next;
}

void mod_plants_pass::AppendSpriteRows(const PlacedPlant& plant, std::vector<glm::vec4>& rows)
{
	const glm::vec4 pick(plant.pick, plant.print);
	for (uint8_t i = 0; i < std::max<uint8_t>(plant.planes, 1); ++i)
	{
		rows.push_back(plant.foot);
		rows.push_back(plant.look);
		rows.push_back(i == 0 ? plant.lying : CrossPlaneOf(plant.lying, plant.planes, i));
		rows.push_back(pick);
	}
}

void mod_plants_pass::SortForPrefix(std::vector<PlacedPlant>& plants)
{
	std::ranges::stable_sort(
	    plants, [](const PlacedPlant& a, const PlacedPlant& b) { return std::tie(a.kind, a.pick) < std::tie(b.kind, b.pick); });
}

std::vector<KindRange> mod_plants_pass::RangesOf(const std::vector<PlacedPlant>& sorted)
{
	std::vector<KindRange> ranges;
	uint32_t row = 0;
	uint32_t meshRow = 0;
	for (uint32_t i = 0; i < sorted.size(); ++i)
	{
		const auto& plant = sorted[i];
		if (ranges.empty() || ranges.back().kind != plant.kind)
		{
			ranges.push_back({.kind = plant.kind,
			                  .firstPlant = i,
			                  .plants = 0,
			                  .firstRow = row,
			                  .planes = std::max<uint8_t>(plant.planes, 1),
			                  .mesh = plant.mesh,
			                  .firstMeshRow = meshRow});
		}
		++ranges.back().plants;
		if (plant.mesh)
		{
			++meshRow;
		}
		else
		{
			row += ranges.back().planes;
		}
	}
	return ranges;
}

uint32_t mod_plants_pass::DrawnPrefix(const std::vector<PlacedPlant>& sorted, const KindRange& range, float share)
{
	const auto first = sorted.begin() + range.firstPlant;
	const auto last = first + range.plants;
	// the first plant whose pick is not below the share
	const auto end = std::partition_point(first, last, [share](const PlacedPlant& plant) { return Drawn(plant.pick, share); });
	return static_cast<uint32_t>(end - first);
}

float mod_plants_pass::PlantReach(const PlacedPlant& plant)
{
	// the most the hand bends a top, the wind sways it and a plane leans, each for its height (PlaneOf's lean, 0.15)
	constexpr float k_MostLean = 0.15f;
	const float height = std::max(plant.foot.w, 0.0f);
	const float width = plant.mesh ? std::max(height, plant.look.x) : plant.look.x;
	return (height * (k_MostBend + k_MostWindLean + k_MostLean)) + std::max(width, 0.0f);
}

CellWeight mod_plants_pass::WeightOf(const std::vector<PlacedPlant>& plants)
{
	CellWeight weight;
	glm::dvec3 sum(0.0);
	glm::vec3 low(0.0f);
	glm::vec3 high(0.0f);
	for (size_t i = 0; i < plants.size(); ++i)
	{
		const auto& plant = plants[i];
		(plant.mesh ? weight.meshes : weight.sprites) += plant.planes;
		const glm::vec3 foot(plant.foot);
		sum += glm::dvec3(foot);
		const float reach = PlantReach(plant);
		const glm::vec3 from = foot - glm::vec3(reach, 0.0f, reach);
		const glm::vec3 to = foot + glm::vec3(reach, std::max(plant.foot.w, 0.0f), reach);
		low = i == 0 ? from : glm::min(low, from);
		high = i == 0 ? to : glm::max(high, to);
	}
	if (!plants.empty())
	{
		weight.centre = glm::vec3(sum / static_cast<double>(plants.size()));
		weight.boundsCentre = (low + high) * 0.5f;
		weight.boundsRadius = glm::length(high - low) * 0.5f;
	}
	return weight;
}

float mod_plants_pass::CellShare(const CellWeight& weight, glm::vec3 eye, float drawDistance, bool mesh)
{
	const float nearest = std::max(glm::distance(eye, weight.boundsCentre) - weight.boundsRadius, 0.0f);
	return DistanceShare(nearest, drawDistance, mesh);
}

std::array<glm::vec3, 4> mod_plants_pass::PlaneCorners(glm::vec4 row, glm::vec3 foot, float height, float width)
{
	const glm::vec3 right(row.x, 0.0f, row.y);
	const glm::vec3 up = glm::normalize(glm::vec3(row.z, 1.0f, row.w));
	const glm::vec3 half = right * (0.5f * width);
	return {foot - half, foot + half, foot - half + (up * height), foot + half + (up * height)};
}

glm::vec4 mod_plants_pass::CrossPlaneOf(glm::vec4 plane, uint8_t planes, uint8_t index)
{
	if (planes <= 1 || index == 0)
	{
		return plane;
	}
	constexpr float k_HalfTurn = 3.14159265359f;
	const float angle = k_HalfTurn * static_cast<float>(index) / static_cast<float>(planes);
	const float c = std::cos(angle);
	const float s = std::sin(angle);
	return {(plane.x * c) - (plane.y * s), (plane.x * s) + (plane.y * c), plane.z, plane.w};
}

bool PlantCache::Update(glm::vec2 point, View view, uint64_t token, size_t mostNew,
                        const std::function<std::vector<PlacedPlant>(glm::u16vec2)>& grow,
                        std::optional<std::chrono::steady_clock::time_point> until)
{
	// each cell made whole in one part
	return UpdateInParts(
	    point, view, token, mostNew,
	    [&grow](glm::u16vec2 cell, size_t, std::vector<PlacedPlant>& placed, auto) -> std::optional<size_t> {
		    placed = grow(cell);
		    return std::nullopt;
	    },
	    until);
}

bool PlantCache::UpdateInParts(glm::vec2 point, View view, uint64_t token, size_t mostNew, const GrowPart& grow,
                               std::optional<std::chrono::steady_clock::time_point> until)
{
	bool changed = false;
	// (another side numbers the cells another way: none kept)
	if (token != _token || view.density != _density || view.side != _side)
	{
		_tokenChanges += token != _token ? 1U : 0U;
		_densityChanges += view.density != _density ? 1U : 0U;
		changed = !_cells.empty();
		_cells.clear();
		_madeAt.clear();
		_everMade.clear();
		_making.reset();
		_token = token;
		_density = view.density;
		// (the walk numbered its cells by the side: walked again when it changes)
		if (_side != view.side)
		{
			_walkedAt.reset();
		}
		_side = view.side;
	}
	// the cells within reach and within the kept reach, walked again only as the point or the distance moves (the same
	// walk from the same point gives the same cells in the same order)
	const bool walked = _walkedAt.has_value() && _walkedAt->first == point && _walkedAt->second == view.distance;
	if (!walked)
	{
		_within = CellsWithin(point, view.distance, _side);
		// the cells within reach, the ones drawn
		_inReach.clear();
		_inReach.reserve(_within.size());
		for (const auto cell : _within)
		{
			_inReach.push_back(NumberOf(cell));
		}
		std::ranges::sort(_inReach);
		const auto kept = CellsWithin(point, view.distance * k_KeptReach, _side);
		_keep.clear();
		_keep.reserve(kept.size());
		for (const auto cell : kept)
		{
			_keep.push_back(NumberOf(cell));
		}
		std::ranges::sort(_keep);
		_walkedAt = std::pair(point, view.distance);
	}
	const auto& within = _within;
	// the cells are kept as the camera moves on, so a tile is made once; only once more than the most are kept are those
	// beyond the kept reach let go, the farthest first (a cell is made only within the reach, which the kept reach holds,
	// so none being drawn is let go)
	if (!walked && _cells.size() > _mostKept)
	{
		std::vector<std::pair<float, uint32_t>> far;
		for (const auto& [number, plants] : _cells)
		{
			if (!std::ranges::binary_search(_keep, number))
			{
				const glm::vec2 middle((static_cast<float>(number / static_cast<uint32_t>(_side)) + 0.5f) * 10.0f,
				                       (static_cast<float>(number % static_cast<uint32_t>(_side)) + 0.5f) * 10.0f);
				far.emplace_back(glm::distance(middle, point), number);
			}
		}
		// the farthest first, the higher number first of equals
		std::ranges::sort(far, std::greater {});
		for (const auto& [away, number] : far)
		{
			if (_cells.size() <= _mostKept)
			{
				break;
			}
			_madeAt.erase(number);
			_cells.erase(number);
			++_dropped;
			changed = true;
		}
	}
	// a cell begun before that has left the reach is let go
	if (_making.has_value() && !std::ranges::binary_search(_inReach, NumberOf(_making->cell)))
	{
		_making.reset();
	}
	// a part of the cell being made: kept once whole, false while its time ran out first
	size_t made = 0;
	const auto goOn = [&]() {
		const auto next = grow(_making->cell, _making->next, _making->placed, until);
		if (next.has_value())
		{
			_making->next = *next;
			return false;
		}
		auto plants = std::move(_making->placed);
		SortForPrefix(plants);
		const auto number = NumberOf(_making->cell);
		_making.reset();
		_cells.emplace(number, std::move(plants));
		++_made;
		// (a cell of this land made before, let go since: made again)
		if (_everMade.size() < static_cast<size_t>(_side) * static_cast<size_t>(_side))
		{
			_everMade.resize(static_cast<size_t>(_side) * static_cast<size_t>(_side), false);
		}
		if (number < _everMade.size())
		{
			_remade += _everMade[number] ? 1U : 0U;
			_everMade[number] = true;
		}
		_madeAt[number] = ++_stamp;
		++made;
		changed = true;
		return true;
	};
	// the cell begun goes on first, then the cells come within it, the nearest first, a few a frame
	bool worked = false;
	if (_making.has_value())
	{
		worked = true;
		if (!goOn())
		{
			return changed;
		}
	}
	for (const auto cell : within)
	{
		if (made >= mostNew || (worked && until.has_value() && std::chrono::steady_clock::now() >= *until))
		{
			break;
		}
		if (_cells.contains(NumberOf(cell)))
		{
			continue;
		}
		_making = CellMaking {.cell = cell};
		worked = true;
		if (!goOn())
		{
			break;
		}
	}
	return changed;
}

glm::vec2 mod_plants_pass::HandBend(glm::vec2 foot, float height, const HandPush& push)
{
	const glm::vec2 away = foot - push.point;
	const float distance = glm::length(away);
	if (!(push.radius > 0.0f) || !(push.strength > 0.0f) || distance >= push.radius || push.above >= k_HandBendHeight)
	{
		return glm::vec2(0.0f);
	}
	const float nearness = (1.0f - (distance / push.radius)) * (1.0f - (std::max(push.above, 0.0f) / k_HandBendHeight));
	const glm::vec2 from = distance > 1e-4f ? away / distance : glm::vec2(0.0f);
	const float speed = glm::length(push.velocity);
	const glm::vec2 along = speed > 1e-4f ? (push.velocity / speed) * std::min(speed / k_HandFullSpeed, 1.0f) : glm::vec2(0.0f);
	glm::vec2 bend = (from + along) * (nearness * push.strength * height * k_MostBend);
	const float most = height * k_MostBend;
	if (const float length = glm::length(bend); length > most)
	{
		bend *= most / length;
	}
	return bend;
}

HandTrail mod_plants_pass::NextHandTrail(HandTrail trail, std::optional<HandSample> now, float seconds)
{
	for (size_t i = 0; i < trail.count; ++i)
	{
		trail.samples.at(i).age += seconds;
	}
	trail.sinceKept += seconds;
	if (!now.has_value())
	{
		return trail;
	}
	now->age = 0.0f;
	// the newest kept once its spacing has passed: the others move along, the oldest let go
	if (trail.count == 0 || trail.sinceKept >= k_HandTrailSpacing)
	{
		for (size_t i = std::min(trail.count, k_HandTrail - 1); i > 0; --i)
		{
			trail.samples.at(i) = trail.samples.at(i - 1);
		}
		trail.count = std::min(trail.count + 1, k_HandTrail);
		trail.sinceKept = 0.0f;
	}
	trail.samples.at(0) = *now;
	return trail;
}

float mod_plants_pass::TrailWeight(float age)
{
	return std::exp(-k_BendReturnRate * std::max(age, 0.0f));
}

glm::vec2 mod_plants_pass::TrailBend(glm::vec2 foot, float height, const HandTrail& trail, float radius, float strength)
{
	glm::vec2 best(0.0f);
	float bestLength = 0.0f;
	for (size_t i = 0; i < trail.count; ++i)
	{
		const auto& sample = trail.samples.at(i);
		const auto bend = HandBend(foot, height,
		                           {.point = sample.point,
		                            .above = sample.above,
		                            .velocity = sample.velocity,
		                            .radius = radius,
		                            .strength = strength}) *
		                  TrailWeight(sample.age);
		if (const float length = glm::length(bend); length > bestLength)
		{
			best = bend;
			bestLength = length;
		}
	}
	return best;
}

std::optional<RowSlot> RowArena::Take(uint32_t rows)
{
	if (rows == 0 || rows > _chunkRows)
	{
		return std::nullopt;
	}
	for (uint32_t chunk = 0; chunk < _free.size(); ++chunk)
	{
		auto& free = _free[chunk];
		const auto fits = std::ranges::find_if(free, [rows](const auto& range) { return range.second >= rows; });
		if (fits != free.end())
		{
			const auto [first, length] = *fits;
			free.erase(fits);
			if (length > rows)
			{
				free.emplace(first + rows, length - rows);
			}
			return RowSlot {.chunk = chunk, .first = first, .rows = rows};
		}
	}
	// none fits: a new chunk, its first rows taken
	auto& free = _free.emplace_back();
	if (rows < _chunkRows)
	{
		free.emplace(rows, _chunkRows - rows);
	}
	return RowSlot {.chunk = static_cast<uint32_t>(_free.size() - 1), .first = 0, .rows = rows};
}

void RowArena::Give(const RowSlot& slot)
{
	if (slot.chunk >= _free.size() || slot.rows == 0)
	{
		return;
	}
	auto& free = _free[slot.chunk];
	uint32_t first = slot.first;
	uint32_t length = slot.rows;
	// merged with the free range after it, and with the one before it
	if (const auto after = free.find(first + length); after != free.end())
	{
		length += after->second;
		free.erase(after);
	}
	if (auto before = free.lower_bound(first); before != free.begin())
	{
		--before;
		if (before->first + before->second == first)
		{
			first = before->first;
			length += before->second;
			free.erase(before);
		}
	}
	free.emplace(first, length);
}

uint32_t RowArena::FreeIn(uint32_t chunk) const
{
	if (chunk >= _free.size())
	{
		return 0;
	}
	uint32_t total = 0;
	for (const auto& [first, length] : _free[chunk])
	{
		total += length;
	}
	return total;
}

size_t PlantCache::Missing() const
{
	return static_cast<size_t>(std::ranges::count_if(_inReach, [this](uint32_t cell) { return !_cells.contains(cell); }));
}

bool PlantCache::InKept(uint32_t cell) const
{
	return std::ranges::binary_search(_keep, cell);
}

bool PlantCache::InReach(uint32_t cell) const
{
	return std::ranges::binary_search(_inReach, cell);
}

uint64_t PlantCache::MadeAt(uint32_t cell) const
{
	const auto found = _madeAt.find(cell);
	return found != _madeAt.end() ? found->second : 0;
}

size_t PlantCache::ChangeCellsIn(glm::vec2 low, glm::vec2 high,
                                 const std::function<bool(glm::u16vec2, std::vector<PlacedPlant>&)>& change)
{
	// a cell being made there is begun again, so its plants read the change
	if (_making.has_value())
	{
		const glm::vec2 corner = glm::vec2(_making->cell) * k_CellSize;
		if (corner.x <= high.x && corner.x + k_CellSize >= low.x && corner.y <= high.y && corner.y + k_CellSize >= low.y)
		{
			_making.reset();
		}
	}
	size_t given = 0;
	if (_cells.empty())
	{
		return given;
	}
	// only the kept cells whose ground meets the box: by their numbers (x times the side plus z), each column of the
	// box a range of them, so the cost is the box's cells, not all the cells kept
	const auto side = static_cast<uint32_t>(_side);
	const auto columnOf = [side](float metres) {
		return static_cast<int64_t>(std::clamp(std::floor(metres / k_CellSize), 0.0f, static_cast<float>(side - 1)));
	};
	const auto fromX = columnOf(low.x - k_CellSize);
	const auto toX = columnOf(high.x);
	const auto fromZ = static_cast<uint32_t>(columnOf(low.y - k_CellSize));
	const auto toZ = static_cast<uint32_t>(columnOf(high.y));
	for (int64_t x = fromX; x <= toX; ++x)
	{
		const auto column = static_cast<uint32_t>(x) * side;
		for (auto entry = _cells.lower_bound(column + fromZ); entry != _cells.end() && entry->first <= column + toZ; ++entry)
		{
			const auto number = entry->first;
			const glm::u16vec2 cell(static_cast<uint16_t>(number / side), static_cast<uint16_t>(number % side));
			const glm::vec2 corner = glm::vec2(cell) * k_CellSize;
			if (corner.x > high.x || corner.x + k_CellSize < low.x || corner.y > high.y || corner.y + k_CellSize < low.y)
			{
				continue;
			}
			if (!change(cell, entry->second))
			{
				continue;
			}
			_madeAt[number] = ++_stamp;
			++_changed;
			++given;
		}
	}
	return given;
}

void PlantCache::Clear()
{
	_cells.clear();
	_everMade.clear();
	_making.reset();
	_madeAt.clear();
	_inReach.clear();
	_walkedAt.reset();
	_token = 0;
	_density = -1.0f;
}
