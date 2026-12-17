/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <array>
#include <chrono>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include <bgfx/defines.h>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

/// The mods' plants' pass (docs/wiki/sdk/plants.md#the-pass): the plants of the cells about the camera, kept between
/// frames. A cell's plants are made once, as it comes within the drawing distance, and dropped as it goes out of it;
/// everything is made again only when the land, the plant kinds or the density change. Drawing only: nothing of the
/// game reads it, it is never saved or hashed, and it draws from no random stream. The kept cells are pure rules,
/// tested without a renderer
namespace openblack::graphics::mod_plants_pass
{

/// A plant as the pass draws it: its kind, and its instance's two rows (vs_plant.sc): its foot and height, and its
/// width, shade and bend (zw: its top's offset along the ground); a mesh kind's plant its turn about its upright too
/// (0 to 1)
/// How long a plant's footprints' share takes to fade from one to the next as a footprint comes or goes (seconds), and
/// the time of a share never changed (long before any clock)
inline constexpr float k_PrintFadeSeconds = 1.0f;
inline constexpr float k_PrintLongAgo = -1.0e6f;

struct PlacedPlant
{
	size_t kind {0};
	glm::vec4 foot {0.0f};
	glm::vec4 look {0.0f};
	float turn {0.0f};
	/// a flat sprite's third row: its turn's cosine and sine, and the land's slope under it along x and z; all 0 for an
	/// upright one
	glm::vec4 lying {0.0f};
	/// its pick (0 to 1) when the plants are thinned out (mod_plants::Plant::pick, DrawnShare)
	float pick {0.0f};
	/// a sprite's planes, each an instance (1 for a billboard or a flat one; a mesh 1)
	uint8_t planes {1};
	/// whether it is a mesh kind's
	bool mesh {false};
	/// its footprints' share (mod_plants::FootprintDistanceShare at its foot, of the footprints or the banks its kind
	/// keeps off): now, before its last change, and when that came on the plants' clock (seconds), so it fades from the
	/// one to the other (PrintShareNow); the share of a plant made is its now and before both
	glm::vec3 print {1.0f, 1.0f, k_PrintLongAgo};
};

/// A plant's footprints' share at the plants' clock `clock` (as vs_plant.sc and vs_object.sc reckon it): its share
/// before faded into its share now over k_PrintFadeSeconds from when it changed, then smoothed as mod_plants::FootprintRamp
/// smooths it
[[nodiscard]] float PrintShareNow(glm::vec3 print, float clock);
/// The share a plant shows at `clock` taken as its before, `share` its now, from `clock`: a footprint come or gone fades
/// in from what was shown
[[nodiscard]] glm::vec3 PrintChanged(glm::vec3 print, float share, float clock);
/// Whether a plant's footprints' share is `share` already and its fade is over at `clock`: it shows `share` from now on
/// as it is, so a change to the same share leaves its pixels as they are
[[nodiscard]] bool PrintSettledAt(glm::vec3 print, float share, float clock);

/// A sprite's instance rows (vs_plant.sc's i_data0..3): its foot and height, its look, its plane's or flat third row,
/// and its pick (x), which the shader thins it by, with its footprints' share (yzw, PlacedPlant::print)
inline constexpr size_t k_SpriteRowVectors = 4;
/// Appends a sprite plant's rows, one set a plane (its crossed planes turned about its upright, CrossPlaneOf)
void AppendSpriteRows(const PlacedPlant& plant, std::vector<glm::vec4>& rows);

/// A cell's plants in the order they are kept: by kind, then by pick, so the plants drawn at a share are a kind's first
/// ones (DrawnPrefix)
void SortForPrefix(std::vector<PlacedPlant>& plants);
/// A kind's plants among a cell's sorted plants, and where their rows start (each plant `planes` rows sets)
struct KindRange
{
	size_t kind {0};
	uint32_t firstPlant {0};
	uint32_t plants {0};
	uint32_t firstRow {0};
	uint8_t planes {1};
	bool mesh {false};
	/// a mesh kind's first row among the cell's mesh rows (one a mesh plant)
	uint32_t firstMeshRow {0};
};
/// The ranges of a cell's sorted plants, one for each kind in it, in kind order; the sprites' rows counted in sets of
/// k_SpriteRowVectors, the meshes' rows apart, one a plant
[[nodiscard]] std::vector<KindRange> RangesOf(const std::vector<PlacedPlant>& sorted);
/// How many of a kind's plants, sorted by pick, are drawn at a share: exactly those Drawn would draw
[[nodiscard]] uint32_t DrawnPrefix(const std::vector<PlacedPlant>& sorted, const KindRange& range, float share);

/// A cell's plants summed for the budget, so the budget needs no walk of every plant a frame: its sprites' planes, its
/// meshes, and the mean place of their feet
struct CellWeight
{
	double sprites {0.0};
	double meshes {0.0};
	glm::vec3 centre {0.0f};
	/// a sphere about everything its plants may draw, bent by the hand, swayed by the wind and leant as far as they go:
	/// a cell outside the view draws nothing
	glm::vec3 boundsCentre {0.0f};
	float boundsRadius {0.0f};
};
/// How far along the ground a plant may draw from its foot, for its height and width: its width, and its top bent by
/// the hand, swayed by the wind and leant at the most (a mesh's width taken as its height too)
[[nodiscard]] float PlantReach(const PlacedPlant& plant);
/// The share of a cell's plants that may be drawn at its nearest to the eye (DistanceShare there): the shader and the
/// meshes' walk thin each plant further by its own distance
[[nodiscard]] float CellShare(const CellWeight& weight, glm::vec3 eye, float drawDistance, bool mesh);
[[nodiscard]] CellWeight WeightOf(const std::vector<PlacedPlant>& plants);

/// The plants drawn thin out with the distance: all within k_ThinFrom of the drawing distance, then fewer evenly to
/// k_FarSpriteShare of a sprite kind's and k_FarMeshShare of a mesh kind's at the drawing distance (the shrinking of the
/// last fifth, in the shader, hides those left going)
inline constexpr float k_ThinFrom = 0.5f;
inline constexpr float k_FarSpriteShare = 0.35f;
inline constexpr float k_FarMeshShare = 0.15f;
/// The share of the plants drawn at a distance from the camera, both in the game's units
[[nodiscard]] float DistanceShare(float distance, float drawDistance, bool mesh);
/// The share of the plants within reach drawn so that no more than `budget` are a frame (each plane of a crossed
/// sprite one): 1 within it, and always with a budget of 0 (no limit)
[[nodiscard]] float BudgetShare(double wanted, uint32_t budget);
/// The share of the plants kept to hold the frame rate (user, 2026-12-13: FPS first), from the last frame's length
/// and the target frame's (both milliseconds): a tenth fewer a frame while the frames run a tenth over the target, a
/// thirty-third more back a frame while they run a tenth under it, at least k_LeastAutoShare; a frame of more than
/// k_HitchMs (a load, a pause) changes nothing
inline constexpr float k_LeastAutoShare = 0.05f;
inline constexpr float k_HitchMs = 250.0f;
[[nodiscard]] float NextAutoShare(float share, float frameMs, float targetMs);
/// The frame target's share with a delay: a step of NextAutoShare only once the frames have run over the target
/// k_OverFrames in a row, or under it k_UnderFrames in a row, so a lone slow frame thins nothing; a hitch neither counts
/// nor breaks a run
struct AutoShare
{
	float share {1.0f};
	uint16_t over {0};
	uint16_t under {0};
};
inline constexpr uint16_t k_OverFrames = 8;
inline constexpr uint16_t k_UnderFrames = 30;
[[nodiscard]] AutoShare StepAutoShare(AutoShare state, float frameMs, float targetMs);
/// The share the plants are drawn at, eased towards `target` by at most k_ShareRate of itself a second of the frames'
/// steps, so the plants at the cut grow in or shrink away over frames (ThinScale) instead of switching together
inline constexpr float k_ShareRate = 0.5f;
[[nodiscard]] float EaseShare(float drawn, float target, float seconds);
/// The plants' soft cut, as the sprites' and meshes' shaders scale them (vs_plant.sc, vs_plant_mesh.sc): 0 for a pick
/// at or over the cut, rising smoothly to 1 across the k_ThinBand share of the cut below it; a band of 0 is the hard cut
inline constexpr float k_ThinBand = 0.08f;
[[nodiscard]] float ThinScale(float pick, float cut, float band);
/// What the cells seen would draw before the budget, for BudgetShare: each one's sprites' planes and meshes thinned by
/// the distance to their mean place (DistanceShare); only the cells the view sees, so the budget is the most drawn a
/// frame and none of it goes to the cells behind the camera
[[nodiscard]] double WantedOf(std::span<const CellWeight> seen, glm::vec3 eye, float drawDistance);
/// Whether a plant of that pick is drawn at that share
[[nodiscard]] constexpr bool Drawn(float pick, float share)
{
	return pick < share;
}

/// A flat sprite's third row, from its turn (0 to 1) and the land's height either side of its foot along x and z, a
/// metre apart
[[nodiscard]] glm::vec4 LyingOf(float turn, glm::vec2 heightsAlongX, glm::vec2 heightsAlongZ);

/// An upright plane's third row, from its turn (0 to 1) and its lean: its across direction along the ground (the turn's
/// cosine and sine), whatever the camera, and its upright's lean along x and z for each unit up
[[nodiscard]] glm::vec4 PlaneOf(float turn, glm::vec2 lean);

/// The four corners of an upright plane as vs_plant.sc draws it (its shape 1, a plane of its own turn), from its third
/// row (PlaneOf, CrossPlaneOf), its foot, height and width: bottom left, bottom right, top left, top right, before the
/// bend, the sway and the fade
[[nodiscard]] std::array<glm::vec3, 4> PlaneCorners(glm::vec4 row, glm::vec3 foot, float height, float width);

/// The third row of plane `index` (0 up to `planes`) of a sprite of crossed planes, from its first plane's row
/// (PlaneOf): turned about the upright by `index` shares of a half turn, so two planes stand at right angles and three
/// at 60 degrees; its lean the same
[[nodiscard]] glm::vec4 CrossPlaneOf(glm::vec4 plane, uint8_t planes, uint8_t index);

/// A mesh plant's instance row as the models' instanced draw takes it (vs_object.sc's five columns): turned about its
/// upright and scaled to its height (the mesh `meshHeight` tall), its top offset by its bend (a shear along the
/// ground, growing with the height), at its foot, in the land's light with no colour of its own
[[nodiscard]] std::array<glm::vec4, 5> MeshRowOf(const PlacedPlant& plant, float meshHeight);
/// A mesh plant's row as its cell keeps it (vs_plant_mesh.sc): MeshRowOf of the plant unbent, its pick in the fourth
/// column's w and its footprints' share in the first three's (PlacedPlant::print), so the shader thins it, keeps it off
/// the footprints and bends it as MeshRowOf of the plant drawn would (setting those three back to 0)
[[nodiscard]] std::array<glm::vec4, 5> MeshCellRowOf(const PlacedPlant& plant, float meshHeight);
/// The Mods tab's preview of a mesh kind (mod_plants::PreviewPlantsOf's places): each plant's row as its cell would
/// keep it, at its foot (xyz) and height (w), turned by its turn's cosine and sine, with a pick of 0 so the shader
/// keeps every one; the mesh `meshHeight` tall
[[nodiscard]] std::vector<std::array<glm::vec4, 5>> PreviewMeshRows(std::span<const glm::vec4> feet,
                                                                    std::span<const glm::vec2> turns, float meshHeight);
/// How many of a mesh kind's rows (MeshCellRowOf) its shader keeps (vs_plant_mesh.sc): those whose pick is below their
/// share of the distance from `eye`, the budget and the footprints (their own, PrintShareNow at `clock`; none with
/// `footprints` off), for the readouts
[[nodiscard]] uint32_t KeptMeshRows(std::span<const std::array<glm::vec4, 5>> rows, glm::vec3 eye, float drawDistance,
                                    float budgetShare, float clock, bool footprints = true);

/// The sprites' draw state: cut out and written in depth, tested as the land and every opaque thing are, with the
/// renderer's inverted depth (nearer is greater), so the land in front hides them and they hide what is behind
inline constexpr uint64_t k_SpriteState =
    BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_GREATER | BGFX_STATE_MSAA;
/// A kind in the shallows (Kind::inShallows): the same, its colour blended SRCALPHA / INVSRCALPHA by the land's coast
/// alpha at the foot, over the sea drawn before the land, as the land itself (fs_terrain.sc)
inline constexpr uint64_t k_ShallowsSpriteState = k_SpriteState | BGFX_STATE_BLEND_ALPHA;

/// The player's hand as it bends the plants: its point over the ground, how high above it, its speed along the
/// ground (units a second), and the grass mod's settings, the radius (units) and the strength (1 the full)
struct HandPush
{
	glm::vec2 point {0.0f};
	float above {0.0f};
	glm::vec2 velocity {0.0f};
	float radius {3.0f};
	float strength {1.0f};
};

/// The hand bends no plant from higher than this above the ground, and pushes them along fully from this speed
inline constexpr float k_HandBendHeight = 4.0f;
inline constexpr float k_HandFullSpeed = 10.0f;
/// The most a plant's top moves, for its height
inline constexpr float k_MostBend = 0.6f;

/// Where the hand bends a plant's top, from its foot and its height: away from the hand's point and along its movement,
/// the more the nearer the plant and the lower the hand, nothing beyond the radius; at most k_MostBend of its height
[[nodiscard]] glm::vec2 HandBend(glm::vec2 foot, float height, const HandPush& push);

/// The seconds a drawn frame moves the plants' wind, bends and fades on: the game's own frame step (its whole
/// milliseconds, 0 while paused), at most a quarter of a second; never the real clock, so the same frames always draw
/// the same plants
inline constexpr float k_LongestPlantStep = 0.25f;
[[nodiscard]] constexpr float StepSeconds(uint32_t frameGameMs)
{
	const float seconds = static_cast<float>(frameGameMs) * 0.001f;
	return seconds < k_LongestPlantStep ? seconds : k_LongestPlantStep;
}

/// The hand's trail the plants bend by on the GPU (vs_plant.sc's TrailBend): its last k_HandTrail samples, the newest
/// the hand now, the others kept k_HandTrailSpacing seconds apart; each its point over the ground, how high above it,
/// its speed along the ground and its weight, exp(-k_BendReturnRate x its age), so a plant the hand pushed springs back
/// at 4 a second, and is pushed at once
inline constexpr size_t k_HandTrail = 8;
inline constexpr float k_HandTrailSpacing = 0.15f;
inline constexpr float k_BendReturnRate = 4.0f;
struct HandSample
{
	glm::vec2 point {0.0f};
	float above {k_HandBendHeight};
	glm::vec2 velocity {0.0f};
	float age {0.0f};
};
struct HandTrail
{
	std::array<HandSample, k_HandTrail> samples {};
	size_t count {0};
	/// the seconds since the newest kept sample
	float sinceKept {0.0f};
};
/// The trail a frame of `seconds` later: every sample older by them; the hand now, when there is one, the newest, and
/// kept among the others once k_HandTrailSpacing has passed (the oldest let go)
[[nodiscard]] HandTrail NextHandTrail(HandTrail trail, std::optional<HandSample> now, float seconds);
/// A sample's weight: exp(-k_BendReturnRate x its age)
[[nodiscard]] float TrailWeight(float age);
/// Where the trail bends a plant's top, from its foot and height: the longest of its samples' HandBend, each times its
/// weight; the radius and strength the grass mod's
[[nodiscard]] glm::vec2 TrailBend(glm::vec2 foot, float height, const HandTrail& trail, float radius, float strength);


/// The game's wind as the plants sway with it (weather::PeekWindAt at the camera, eased): its velocity along the ground
/// (metres a second, x and z) and where its gusts are, a share of a gust's length (0 to 1) moving downwind at its speed
struct Wind
{
	glm::vec2 velocity {0.0f};
	float phase {0.0f};
};
/// A plant's top leans downwind by this share of its height for each metre a second, at most k_MostWindLean; a gust
/// (k_WindGustLength apart along the wind, moving at the wind's speed, at least k_LeastGustSpeed) adds the last
/// k_WindGust of it, the lulls between taking it back
inline constexpr float k_WindLeanPerSpeed = 0.03f;
inline constexpr float k_MostWindLean = 0.35f;
inline constexpr float k_WindGust = 0.4f;
inline constexpr float k_WindGustLength = 12.0f;
inline constexpr float k_LeastGustSpeed = 2.0f;
/// The wind eases towards the game's over about this long (seconds), so a step between the atmosphere's cells is not
/// seen
inline constexpr float k_WindEase = 2.0f;
/// Where a plant's top moves in the wind, from its foot along the ground and its height (vs_plant.sc's WindSway the
/// same); `strength` the grass mod's setting (1 the full)
[[nodiscard]] glm::vec2 WindSway(glm::vec2 foot, float height, const Wind& wind, float strength);
/// The wind a frame of `seconds` later, towards the game's `velocity`: eased, its gusts moved on
[[nodiscard]] Wind NextWind(const Wind& wind, glm::vec2 velocity, float seconds);

/// How far and how thick the plants are drawn, from the settings
/// The cells a side of the game's lands (LandIslandInterface::GetCellsPerSide), the side a view takes unless it is
/// given its land's
inline constexpr int k_LandCells = 512;

struct View
{
	/// in the game's units
	float distance {60.0f};
	/// 0 to 1
	float density {1.0f};
	/// the land's cells a side: a cell's number is x times it plus z
	int side {k_LandCells};

	bool operator==(const View&) const = default;
};

/// The cells within a distance of a point, a cell 10 across, by their centres; nearest first, the first of equals the
/// lower z then the lower x, all on a land of `side` by `side` cells
[[nodiscard]] std::vector<glm::u16vec2> CellsWithin(glm::vec2 point, float distance, int side = k_LandCells);

/// How far a cell keeps its rows in the shared buffers, in the drawing distances: a cell is made as it comes within the
/// distance, and beyond this many of it its rows are let go (its plants kept, so its rows are made again from them as it
/// comes back, but never the cell itself)
inline constexpr float k_KeptReach = 1.5f;
/// A queue's items given to `each` oldest first, at least one, until it is empty or `done()` says the time is up after
/// one: a queue drained over frames gives the same items in the same order as one drained at once. How many were given
template <typename Queue, typename Each, typename Done>
size_t DrainInTime(Queue& queue, Each&& each, Done&& done)
{
	size_t given = 0;
	while (!queue.empty())
	{
		const auto item = queue.front();
		queue.pop_front();
		each(item);
		++given;
		if (done())
		{
			break;
		}
	}
	return given;
}

/// How many cells' plants the cache keeps, those farthest beyond the kept reach let go first once there are more: a
/// tile made once is made again only where it changed or when this many tiles nearer the camera were made since
inline constexpr size_t k_MostKeptCells = 2048;

/// Where a cell's sprites' rows lie in the plants' shared buffers: the buffer (its chunk), its first row set and how
/// many it holds
struct RowSlot
{
	uint32_t chunk {0};
	uint32_t first {0};
	uint32_t rows {0};

	bool operator==(const RowSlot&) const = default;
};

/// The row sets of one of the plants' shared buffers (64 bytes each: 4 MB)
inline constexpr uint32_t k_ArenaChunkRows = 65536;

/// The plants' shared buffers' rows handed out to the cells: a few large buffers (chunks) of `chunkRows` row sets each,
/// in place of one buffer a cell (bgfx gives a few thousand buffers for the whole game). A cell takes the first free
/// range that fits it, in the lowest chunk, and gives it back as it goes, the free ranges either side merged; a new
/// chunk is opened only when none fits. Pure: the renderer makes a chunk's GPU buffer as it is opened
class RowArena
{
public:
	explicit RowArena(uint32_t chunkRows)
	    : _chunkRows(chunkRows)
	{
	}
	/// A range of that many row sets; none for none, or more than a chunk holds
	[[nodiscard]] std::optional<RowSlot> Take(uint32_t rows);
	/// A range taken given back
	void Give(const RowSlot& slot);
	/// The chunks opened so far
	[[nodiscard]] size_t Chunks() const { return _free.size(); }
	/// The row sets free in a chunk
	[[nodiscard]] uint32_t FreeIn(uint32_t chunk) const;
	[[nodiscard]] uint32_t ChunkRows() const { return _chunkRows; }

private:
	uint32_t _chunkRows;
	/// each chunk's free ranges, by their first row set: their lengths
	std::vector<std::map<uint32_t, uint32_t>> _free;
};

class PlantCache
{
public:
	/// The cells kept made up to date for a camera at `point`: all made again when `token` (the land and the kinds) or
	/// the view's density changed since the last update; the cells out of the distance dropped; at most `mostNew` of the
	/// cells that came within it made (`grow`), the nearest first, the others on the next updates; with `until`, no
	/// more once that time has come (a frame's time for the making, at least one cell a frame). True when the kept
	/// cells changed
	bool Update(glm::vec2 point, View view, uint64_t token, size_t mostNew,
	            const std::function<std::vector<PlacedPlant>(glm::u16vec2)>& grow,
	            std::optional<std::chrono::steady_clock::time_point> until = std::nullopt);
	/// A cell's making in parts: given the cell, the first of its plants still to place and those placed so far, it
	/// places more after them, all the rest or until `until` has come (always a few), in the order a single call would
	/// place them; it gives the next still to place, or none once all are placed
	using GrowPart = std::function<std::optional<size_t>(glm::u16vec2 cell, size_t from, std::vector<PlacedPlant>& placed,
	                                                     std::optional<std::chrono::steady_clock::time_point> until)>;
	/// The same as Update, a cell's making going on across updates when its time runs out: a cell begun is gone on with
	/// first on the next update (dropped if it left the reach, or with the token or density), and kept only once made
	/// whole, so its plants are those one call makes
	bool UpdateInParts(glm::vec2 point, View view, uint64_t token, size_t mostNew, const GrowPart& grow,
	                   std::optional<std::chrono::steady_clock::time_point> until = std::nullopt);
	/// The kept cells whose ground (x, z) meets the box from `low` to `high` given to `change` (the cell, its plants) to
	/// change in place, each it says it changed then marked made again (MadeAt) but not counted as made; a cell being
	/// made there is begun again. How many were changed
	size_t ChangeCellsIn(glm::vec2 low, glm::vec2 high,
	                     const std::function<bool(glm::u16vec2, std::vector<PlacedPlant>&)>& change);
	/// Whether a kept cell is within the kept reach of the last update, so its rows are kept in the shared buffers
	[[nodiscard]] bool InKept(uint32_t cell) const;
	/// How many cells the cache keeps at most (k_MostKeptCells by default)
	void SetMostKept(size_t most) { _mostKept = most; }
	/// Whether a cell's making is begun and not yet whole
	[[nodiscard]] bool Making() const { return _making.has_value(); }
	/// How many cells within the last update's reach are not made yet
	[[nodiscard]] size_t Missing() const;
	void Clear();

	/// The kept cells' plants, by the cell's number (x times the land's side plus z, View::side)
	[[nodiscard]] const std::map<uint32_t, std::vector<PlacedPlant>>& Cells() const { return _cells; }
	/// When each kept cell's plants were made (a count of the cells made, from 1), so what is kept of a cell elsewhere
	/// can tell it was made again
	[[nodiscard]] uint64_t MadeAt(uint32_t cell) const;
	/// Whether a kept cell is within the reach of the last update, so drawn: the cells kept beyond it, within its margin
	/// (k_KeptReach), are kept for a camera coming back, not drawn
	[[nodiscard]] bool InReach(uint32_t cell) const;
	/// How many cells were made so far, never counted back (the difference over an update is the cells it made)
	[[nodiscard]] uint64_t Made() const { return _made; }
	/// How many cells were changed in place so far (ChangeCellsIn), never counted back
	[[nodiscard]] uint64_t Changed() const { return _changed; }
	/// How many times every cell was dropped for another land or kinds (the token) or another density, and how many cells
	/// were dropped as they went out of reach, so far, never counted back
	[[nodiscard]] uint64_t TokenChanges() const { return _tokenChanges; }
	[[nodiscard]] uint64_t DensityChanges() const { return _densityChanges; }
	[[nodiscard]] uint64_t Dropped() const { return _dropped; }
	/// How many of the cells made had been made before on this land and let go (past the most kept), so far, never
	/// counted back: the cells a camera coming back makes again, against those it sees first
	[[nodiscard]] uint64_t Remade() const { return _remade; }

private:
	/// A cell's making begun on an earlier update: the cell, its next plant to place and those placed
	struct CellMaking
	{
		glm::u16vec2 cell {0};
		size_t next {0};
		std::vector<PlacedPlant> placed;
	};
	std::optional<CellMaking> _making;
	std::map<uint32_t, std::vector<PlacedPlant>> _cells;
	std::map<uint32_t, uint64_t> _madeAt;
	std::vector<uint32_t> _inReach;
	/// the last walk's cells within the reach, nearest first, and those within the kept reach, by number, with the
	/// point and distance they were walked from: walked again only when either moves
	std::vector<glm::u16vec2> _within;
	std::vector<uint32_t> _keep;
	std::optional<std::pair<glm::vec2, float>> _walkedAt;
	uint64_t _made {0};
	/// the last mark a cell made or changed took (MadeAt), and the cells changed in place
	uint64_t _stamp {0};
	uint64_t _changed {0};
	uint64_t _tokenChanges {0};
	uint64_t _densityChanges {0};
	uint64_t _dropped {0};
	uint64_t _remade {0};
	/// whether each cell of the land (by its number) was made since the token was set
	std::vector<bool> _everMade;
	size_t _mostKept {k_MostKeptCells};
	uint64_t _token {0};
	float _density {-1.0f};
	/// the land's cells a side the cells are numbered by (View::side)
	int _side {k_LandCells};
	[[nodiscard]] uint32_t NumberOf(glm::u16vec2 cell) const;
};

} // namespace openblack::graphics::mod_plants_pass
