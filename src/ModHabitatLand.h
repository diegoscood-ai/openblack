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

#include <algorithm>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include <glm/vec2.hpp>

#include "ModHabitat.h"
#include "ModHabitatFile.h"
#include "ModNatureLand.h"

namespace openblack
{
class WorkerPool;
}
namespace openblack::mod_nature::ground
{
struct LandGround;
struct GroundSources;
} // namespace openblack::mod_nature::ground
namespace openblack::ecs::land_prints
{
struct PrintSources;
}

/// The grass's habitat map for the loaded land (mod_habitat, docs/wiki/sdk/grass.md#placement): made from the
/// land's own reads, its prints and its fields. Drawing state only: it reads the game, never changes it, and draws no
/// random number. A new land (its maps made again) makes it whole, every tile on the worker lanes; then only the tiles
/// whose blocks' revisions moved (an object or print put on or off, its cells' altitudes set: polled, never taken),
/// with the borders of their neighbours the blur and the mask reach, in strips on the lanes
namespace openblack::mod_habitat
{

class LandHabitat
{
public:
	LandHabitat();
	~LandHabitat();
	LandHabitat(const LandHabitat&) = delete;
	LandHabitat& operator=(const LandHabitat&) = delete;

	/// Up to date with the land as it is now; the texel rectangles made again this call (least, most; both in), the
	/// whole map for a new land, none when nothing moved
	struct Made
	{
		glm::ivec2 least {0};
		glm::ivec2 most {0};
	};
	std::vector<Made> Update();
	/// the rectangles made since the last take (a new land's whole map in place of any before), for a reader that does
	/// not update it itself (the renderer, while the mods' scripts update it at each turn's start)
	[[nodiscard]] std::vector<Made> TakeMade();
	/// The whole map made for a land it was not made for yet (a land just loaded), and nothing else: so its first reader,
	/// the first frame drawn after the load among them, sees the map; what moves later is remade by Update. `between` is
	/// called once between the water and the tiles (the loading screen drawn again behind a load step)
	void EnsureMade(const std::function<void()>& between = {});

	[[nodiscard]] bool Ready() const { return _madeFrom != nullptr; }
	[[nodiscard]] const Map& GetMap() const { return _map; }
	[[nodiscard]] int TilesASide() const { return _tilesASide; }
	/// the footprints and fields over a tile (triangles on the ground), as its last remake read them
	[[nodiscard]] const std::vector<Triangle>& BuiltOver(glm::ivec2 tile) const;
	/// the paths over a tile, as the last read of the footpaths gave them
	[[nodiscard]] const std::vector<PathSegment>& PathsOver(glm::ivec2 tile) const;
	[[nodiscard]] const mod_nature_land::ShoreIndex& SeaShore() const { return _seaShore; }
	/// any path over the land, a painted vegetation or a sparse print (its map's masks are read only then)
	[[nodiscard]] bool HasPaths() const
	{
		return _pathsCount > 0 || _paint.Channel("NOVG") != nullptr ||
		       std::ranges::any_of(_sparse, [](const auto& tile) { return !tile.empty(); });
	}
	[[nodiscard]] mod_nature::ground::GroundSources Sources() const;
	/// what making it cost: the water once a land, and the tiles
	[[nodiscard]] double WaterMs() const { return _waterMs; }
	[[nodiscard]] double TilesMs() const { return _tilesMs; }
	[[nodiscard]] size_t TilesMade() const { return _tilesMade; }

private:
	std::vector<Made> Remake();
	void MakeForLand(const std::function<void()>& between = {});
	/// the land's .habitat read, if it has one (logged either way)
	void ReadPaint();
	/// the footprints and fields over the tiles marked, read on this thread before the lanes build
	void ReadBuilt(const std::vector<bool>& tiles);
	/// the rectangles built on the lanes, each in strips of rows
	void BuildRects(const std::vector<Made>& rects);
	/// the paths over each tile, from the land's footpaths (each link of consecutive nodes, at full strength and the
	/// default width), read on this thread; the tiles whose paths changed since the last read
	std::vector<glm::ivec2> ReadPaths();
	/// the footpaths' count and newest creation stamp, polled for a change
	[[nodiscard]] static std::pair<size_t, uint32_t> FootpathsNow();

	const mod_nature_land::LandMaps* _madeFrom {nullptr};
	Map _map;
	std::unique_ptr<mod_nature::ground::LandGround> _ground;
	std::unique_ptr<ecs::land_prints::PrintSources> _sources;
	std::unique_ptr<WorkerPool> _pool;
	mod_nature_land::ShoreIndex _seaShore;
	int _tilesASide {0};
	std::vector<int> _blockOf;
	std::vector<uint32_t> _printsSeen;
	std::vector<uint32_t> _cellsSeen;
	uint64_t _marksSeen {0};
	uint32_t _heightsSeen {0};
	std::vector<std::vector<Triangle>> _built;
	/// the sparse prints over each tile (the temple's footprint), as its last remake read them
	std::vector<std::vector<Triangle>> _sparse;
	std::vector<std::vector<PathSegment>> _paths;
	size_t _pathsCount {0};
	std::pair<size_t, uint32_t> _footpathsSeen {0, 0};
	/// the land's painted habitat (`<land>.habitat` beside its .lnd), and each plane's feather; empty without one
	HabitatFile _paint;
	std::vector<float> _fertilityFeather;
	std::vector<float> _vegetationFeather;
	/// the rectangles made and not yet taken
	std::vector<Made> _pending;
	double _waterMs {0.0};
	double _tilesMs {0.0};
	size_t _tilesMade {0};
};

} // namespace openblack::mod_habitat
