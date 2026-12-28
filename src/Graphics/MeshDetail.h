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

#include <optional>
#include <unordered_map>
#include <unordered_set>

#include <entt/core/fwd.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

/// Which of its meshes a model with several is drawn as, chosen afresh every frame by how deep into the view it stands:
/// its high mesh close by, its standard one further off, its low one beyond, then faded out and at last left out. The
/// bands grow with the model's size and importance. There is no blending and no lag between bands: a model switches
/// as soon as it crosses one.
namespace openblack::graphics::mesh_detail
{

/// The most a model's reach may be, however big or important it is
inline constexpr float k_MostReach = 5.0f;
/// (openblack, the user's choice of 2026-10-15: the villagers', animals' and birds' high meshes at detail level 6) the
/// reach of a model with a high, standard and low mesh: the most reach, whatever its size, so it is drawn as its high
/// mesh to about 117 m of depth, its standard one to about 333 m and its low one until it fades. A model's own reach
/// (Reach) is tiny for a small thing, which would draw a villager as its standard mesh past about 12 m
inline constexpr float k_ThreeMeshReach = k_MostReach;
/// The depths, as so many reaches into the view, at which the standard mesh, the low one, the fading and the leaving
/// out start
inline constexpr float k_StandardFrom = 23.333334f;
inline constexpr float k_LowFrom = 66.666664f;
inline constexpr float k_FadeFrom = 86.666664f;
inline constexpr float k_GoneFrom = 173.33333f;

/// The meshes a model holds, from the most detailed
enum class Mesh : uint8_t
{
	High,
	Standard,
	Low,
};

/// How a model is drawn this frame
struct Choice
{
	/// The mesh it is drawn as, or none: it isn't drawn as a mesh at all
	std::optional<Mesh> mesh;
	/// While it fades out, how opaque it is drawn, of 255
	std::optional<uint8_t> alpha;
};

/// How deep into the view a point is: its distance along the way the camera looks, not the straight distance to it, so
/// that a model at the side of the view keeps the detail of one in the middle at the same depth. It doesn't depend on
/// the field of view or the screen's size.
[[nodiscard]] float ViewDepth(const glm::vec3& point, const glm::vec3& eye, const glm::vec3& forward) noexcept;

/// The length of half the diagonal of a box of the given size. The engine halves each side first, then adds the
/// squares from z to x.
[[nodiscard]] float HalfDiagonal(const glm::vec3& boxSize) noexcept;

/// The radius of the sphere around a model's bounding box (half the box's diagonal) at the model's scale
[[nodiscard]] float ScaledRadius(const glm::vec3& boxSize, float scale) noexcept;

/// How far a model's bands reach, one unit of depth for each: its importance (0 for most things) and its bounding
/// sphere's radius at its scale make it bigger, as the model detail setting does (see detail_level::ModelDetail)
[[nodiscard]] float Reach(float importance, float scaledRadius, float modelDetail) noexcept;

/// How a model is drawn whose bounding sphere's centre is `depth` into the view. One that `disappears` fades out and is
/// then left out; any other is drawn as its low mesh however far it is.
[[nodiscard]] Choice Choose(float depth, float reach, bool disappears) noexcept;

/// The bit a mesh choice stands for among a model's parts: each part names the choices it is drawn at, so a model with
/// one mesh can still draw fewer or other parts further off (a tree's far card)
[[nodiscard]] constexpr uint8_t LevelBit(Mesh mesh) noexcept
{
	return static_cast<uint8_t>(1u << static_cast<uint8_t>(mesh));
}

/// The bits of every choice a part can be drawn at
inline constexpr uint8_t k_EveryLevel = 0b111;

/// Whether a part that names the choices `partLevels` is drawn at the choice `mesh`
[[nodiscard]] constexpr bool PartDrawn(uint8_t partLevels, Mesh mesh) noexcept
{
	return (partLevels & LevelBit(mesh)) != 0;
}

/// Whether a model's parts differ between the choices: some part, of those ever drawn, isn't drawn at every one
[[nodiscard]] constexpr bool PartsDifferByLevel(uint8_t partLevels) noexcept
{
	return (partLevels & k_EveryLevel) != 0 && (partLevels & k_EveryLevel) != k_EveryLevel;
}

/// The mesh a range of a mesh is drawn as: a mod's model that replaces it (`replacement`, when it is in the cache),
/// else the range's own; the same on every way the ranges are drawn (one by one, in runs, through the palette)
[[nodiscard]] constexpr entt::id_type RangeMeshOf(entt::id_type mesh, std::optional<entt::id_type> replacement,
                                                  bool loaded) noexcept
{
	return replacement.has_value() && loaded ? *replacement : mesh;
}

/// The mesh a row of a mod's replaced model is drawn as by its band (the user's choice of 2026-12-17): the original's
/// (`base`) past the high band, the replacement's own near (0: its range's own, the replacement); 0 too without one
[[nodiscard]] constexpr entt::id_type FarDrawnMesh(bool replaced, Mesh band, entt::id_type base) noexcept
{
	return replaced && band != Mesh::High ? base : 0;
}

/// Whether a row is drawn in a run of the instanced draw of one level of detail and one mesh: its level the run's, not
/// a paper one (DrawPaperRows draws those), and drawn as the run's mesh (`runMesh` 0 for its range's own)
[[nodiscard]] constexpr bool RowInRun(uint8_t rowLevelBit, bool rowPaper, entt::id_type rowMesh, uint8_t levelBit,
                                      entt::id_type runMesh) noexcept
{
	return rowLevelBit == levelBit && !rowPaper && rowMesh == runMesh;
}

/// The choice a model draws its parts at when its band asks for `wanted`: that one when some part of the model is drawn
/// at it, else the next finer one some part is drawn at, the high one last (`modelLevels`: every part's choices together)
[[nodiscard]] constexpr Mesh HeldChoice(Mesh wanted, uint8_t modelLevels) noexcept
{
	for (auto level = static_cast<int>(wanted); level > 0; --level)
	{
		if ((modelLevels & LevelBit(static_cast<Mesh>(level))) != 0)
		{
			return static_cast<Mesh>(level);
		}
	}
	return Mesh::High;
}

/// The turn every paper thing (a tree, a field's crop) takes as its low mesh for a camera, worked out once a frame: the
/// camera's heading on the ground turned a quarter further, so that its face looks back along the way the camera looks
[[nodiscard]] glm::mat3 PaperTurn(const glm::vec3& eye, const glm::vec3& focus) noexcept;
/// A paper thing's matrix as its low mesh: standing upright where it stands, at its scale, turned by its camera's turn
[[nodiscard]] glm::mat4 PaperMatrix(const glm::vec3& position, float scale, const glm::mat3& turn) noexcept;

/// Each model's parts' levels together (LevelBit), by model, worked out once a model and kept until a new game: a
/// new game numbers the models it makes for its things again from the start (the partly built ones, the damaged ones,
/// the fragments), so an id kept from the last game may name another model. Looked up, never walked
class ModelLevels
{
public:
	/// The levels of `model`: kept, or `compute()`'s, worked out now and kept. A model the cache does not hold yet
	/// (`loaded` false) is every level for now and nothing is kept, so its levels are worked out once it is loaded
	template <typename Compute>
	[[nodiscard]] uint8_t Of(entt::id_type model, bool loaded, Compute&& compute)
	{
		if (!loaded)
		{
			return k_EveryLevel;
		}
		const auto [found, inserted] = _levels.try_emplace(model, k_EveryLevel);
		if (inserted)
		{
			found->second = compute();
		}
		return found->second;
	}
	/// (debug readout) A model asked for before it was loaded: true the first time this game, for one log line a model
	[[nodiscard]] bool NoteUnloaded(entt::id_type model) { return _unloaded.insert(model).second; }
	/// How many models were asked for before they were loaded this game
	[[nodiscard]] size_t UnloadedCount() const noexcept { return _unloaded.size(); }
	/// A new game: none kept
	void Clear() noexcept
	{
		_levels.clear();
		_unloaded.clear();
	}

private:
	std::unordered_map<entt::id_type, uint8_t> _levels;
	std::unordered_set<entt::id_type> _unloaded;
};

} // namespace openblack::graphics::mesh_detail
