/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace openblack::lnd
{
struct LNDMaterial;
}

namespace openblack::ecs::systems
{

/// The land's textures as a retexture mod (sdk.define.retexture) gives them: each land's materials
/// exported into the mod's assets/textures/lands/<Land>/ the first time, never over a file there, and a file used only once the
/// user changed it (docs/wiki/sdk/land-textures.md). There only with that mod switched on; without it the land uploads
/// its own materials as they are
class ModLandTexturesInterface
{
public:
	/// The land's materials as the user changed them (docs/wiki/sdk/land-textures.md#detail): the pictures at their
	/// own size for the ground's detail, and each at the land's 256 by 256 for its block texture
	struct Replaced
	{
		/// the pictures' side, the largest replacement's halved to the cap; each one at it with its mips, 8-bit RGBA
		/// (`high[layer][mip]`), in the order of `highLayerOf`
		uint32_t side {0};
		std::vector<std::vector<std::vector<uint8_t>>> high;
		/// by material index: its layer in `high` plus 1, 0 for a material the user did not change
		std::vector<uint32_t> highLayerOf;
		/// by material index: the replacement at 256 by 256, 8-bit RGBA, that the block texture paints with; empty for
		/// one not replaced
		std::vector<std::vector<uint8_t>> small;
		size_t replacedCount {0};
	};

	/// A pack texture of AllMeshes.g3d as the mod reads it: its id and its texels decoded to 8-bit RGBA
	struct MeshSource
	{
		uint32_t id {0};
		uint32_t width {0};
		uint32_t height {0};
		std::vector<uint8_t> rgba;
	};
	/// A pack texture the user changed: the picture to draw in its place, 8-bit RGBA, or compressed with its mips when
	/// the library can (`levels`, BC3 with `alpha`, else BC1; `rgba` is then empty)
	struct MeshReplacement
	{
		uint32_t id {0};
		uint32_t width {0};
		uint32_t height {0};
		std::vector<uint8_t> rgba;
		bool alpha {false};
		std::vector<std::vector<uint8_t>> levels;
	};

	virtual ~ModLandTexturesInterface() = default;
	/// For a land being made (its file's name, `land`): exports what is missing, then the array with what the user
	/// changed; none when nothing was changed (the land's own materials are used)
	[[nodiscard]] virtual std::optional<Replaced> Replace(std::string_view land,
	                                                      std::span<const lnd::LNDMaterial> materials) = 0;
	/// Whether a land's textures are exported already: its folder has its catalog (`land` its file's name)
	[[nodiscard]] virtual bool Exported(std::string_view land) const = 0;
	/// Exports a land's textures that are missing, and its catalog, as its making would (the retexture mod's first
	/// start, at the loading bar), leaving the last land's replacements as they were
	virtual void Export(std::string_view land, std::span<const lnd::LNDMaterial> materials) = 0;
	/// For a land being made: how many times each of its materials repeats over a block (the mod's tiling for the land,
	/// 1 for a figure, which keeps its place); empty when every one is drawn once, as the game draws them
	[[nodiscard]] virtual std::vector<uint8_t> TilingOf(std::string_view land, std::span<const lnd::LNDMaterial> materials) = 0;
	/// For the pack's textures as the game starts: exports what is missing into assets/textures/meshes/ (Texture_<id>.png,
	/// with its catalog), then the pictures the user changed; none with the mod's meshes switch off. The work is shared
	/// by a few workers; `whileWaiting` is called on this thread every tenth of a second until they are done, given the
	/// files checked so far and their count
	[[nodiscard]] virtual std::vector<MeshReplacement>
	ReplaceMeshTextures(std::span<const MeshSource> textures,
	                    const std::function<void(size_t done, size_t total)>& whileWaiting) = 0;
	/// The bytes the last land's replaced array holds on the GPU, and how many textures it replaced (the memory rows)
	[[nodiscard]] virtual uint64_t Bytes() const = 0;
	[[nodiscard]] virtual size_t ReplacedCount() const = 0;
	/// The last land's pictures left out, each "<file>: <why>" (the Mods tab shows them on the mod's panel)
	[[nodiscard]] virtual std::vector<std::string> Refusals() const = 0;
	/// A texture of a land's exported folder, as the Mods tab's lands strip shows it: its file (a path of the mod's
	/// folder), its catalog name and key, and whether the user changed it from the export
	struct CatalogTexture
	{
		std::string file;
		std::string name;
		std::string key;
		bool edited {false};

		bool operator==(const CatalogTexture&) const = default;
	};
	/// A land's exported textures by its folder's name (its readable name), in its catalog's order; none before its
	/// export
	[[nodiscard]] virtual std::vector<CatalogTexture> CatalogOf(std::string_view folder) const = 0;
};

} // namespace openblack::ecs::systems
