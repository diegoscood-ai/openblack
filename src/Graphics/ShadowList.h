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
#include <list>
#include <optional>
#include <span>
#include <vector>

#include <bgfx/bgfx.h>
#include <entt/entity/entity.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "ECS/Animations.h"
#include "ECS/DrawList/BlockCull.h"
#include "Graphics/ShadowMath.h"
#include "Graphics/UniqueHandle.h"

/// The list of projected shadows (wiki: docs/wiki/rendering/shadows-and-reflections.md#projected-shadows-shadowinfo): one entry
/// per caster, the newest first, each with its own 32 x 32 texture that the CPU rasterizes every frame (shadow_math) and the
/// renderer draws over the land blocks it touches (RendererShadows.cpp) and, for the ones with `onObjects`, over the objects.
///
/// The casters (the producers in Frame): the hand (made with the hand, the complex update), the flying physics objects
/// (generic update, removed with the physics) and the objects with a components::DynamicShadow (the launched boat; the
/// SuperVillagers' temporary shadow) and the particle mesh atoms with CastHumanShadow (made with the particle, updated
/// with the particle's object; particles::mesh_atoms::HumanShadows) and the creatures (made as the hand's, the complex
/// update; graphics::CreatureShadow) and the hand's release prediction's object (generic update, while the prediction is
/// active).
namespace openblack
{
class LandBlock;
}
namespace openblack::ecs
{
class Registry;
} // namespace openblack::ecs

namespace openblack::graphics::shadow_list
{

/// The hand's shadow as the original draws it (checked against captures of the original game: the hand's silhouette
/// with its fingers, light and see-through, a held orb darker and round under it): the hand's shadow uses half rows,
/// so the raster skips the even subrows (4/15 at most), 32 x 32, projected onto the hand's own y, and the held object
/// is rasterized into the same texture at full density (from its own base y, with half rows off around it). false
/// gives back openblack's look from before the list (64 x 64 at full density, projected onto the ground under the
/// hand, nothing of the held object), kept only to compare.
inline constexpr bool k_HandShadowAsOriginal = true;

/// The generic update (the holder casters) or the complex one (complex objects: the hand, the creature)
enum class Update : uint8_t
{
	Generic,
	Complex,
};

/// Where the shadow's light comes from
enum class LightKind : uint8_t
{
	Vertical, ///< the caster + (0, 15000, 0)
	Sun,      ///< the holder's: the fixed sun
	Hand,     ///< the caster + (0, 200, 0)
	Creature, ///< the current light brought within 3 radii
};

struct ShadowInfo
{
	entt::entity caster {entt::null}; ///< its owner: the hand, the physics object, the boat's hull
	/// A particle mesh atom instead (caster stays entt::null): its key, and its object of this frame
	/// (particles::mesh_atoms::HumanShadow: the mesh, the drawn matrix, the scale)
	const void* particleAtom {nullptr};
	entt::id_type particleMesh {0};
	glm::mat4 particleMatrix {1.0f};
	float particleScale {1.0f};
	entt::entity held {entt::null}; ///< the held object rasterized with the caster
	Update update {Update::Generic};
	LightKind light {LightKind::Vertical};
	/// Set: the land's t' takes H = the caster's altitude; the generic update writes it, the complex one never does,
	/// so the hand has H = the caster's y and t' = 1
	bool emitter {true};
	bool active {true};     ///< the complex update clears it when the object is hidden
	bool onObjects {false}; ///< drawn over the objects too (the hand, the boat)
	bool halfRows {false};  ///< only the odd subrows (the hand)
	int texels {shadow_math::k_Texels};
	int alpha {0}; ///< 0 = not drawn
	int baseAlpha {255};
	shadow_math::Projection projection;                  ///< the light, caster - light, the caster's y
	shadow_math::Box box;                                ///< {x0, z0, x1, z1} and kMin
	float landT {1.0f};                                  ///< the land draw's t' of this frame (one H per shadow)
	shadow_math::Texels texels16 {};                     ///< the alpha nibbles n of the texture, n / 15
	graphics::UniqueHandle<bgfx::TextureHandle> texture; ///< R8 of n x 17, CLAMP; destroyed with the entry
	bool seen {false};                                   ///< the producers found the caster this frame
	/// not updated this frame: drawn on as it was (a flying object wholly under the water)
	bool frozen {false};
	/// when its caster got it (graphics::shadow_making): the order of the entries made in one frame
	uint64_t made {0};
};

struct FrameInputs
{
	glm::vec3 camera {0.0f}; ///< the camera position
	/// The world-to-clipping matrix (billboard::CameraFrame::clipMatrices): the visibility of the blocks
	affine::AffineMatrix worldToClipping;
	float nearW {1.0f};   ///< the near clip distance
	bool landRef {false}; ///< the LandRef detail key (the blocks' corners and centre)
	/// The super villagers, newest first (graphics::SuperVillagerFrame::notHumanShadowed): their temporary shadows
	std::span<const entt::entity> superVillagers;
	/// The frame's poses by instance (ecs::PosesByInstance, made once in the draw's preparation); made here without them
	const ecs::PoseMap* poses {nullptr};
};

/// The entries made since the last frame, the list's first `count`, put in the order their casters got them, the newest
/// at the head (the greatest `made` first), as the original links each new one at the head at its caster's moment; of
/// two made at the same moment the producers' order is kept. The rest of the list keeps its places
void OrderNewEntries(std::list<ShadowInfo>& shadows, size_t count);
/// The super villagers' temporary shadows in the order they were made, oldest first, from the super villagers newest
/// first: each shadow is made at the head of the list, so of those made in one frame the newest ends at the head. Only
/// the available ones whose shadow lasts (a components::DynamicShadow)
[[nodiscard]] std::vector<entt::entity> TemporaryShadowsInMakingOrder(const ecs::Registry& registry,
                                                                      std::span<const entt::entity> superVillagers);

/// Whether a listed caster casts this frame by how it is updated: a complex caster (the hand, a creature) keeps its entry
/// while it is hidden (components::NotDrawn) but casts nothing, as the original's complex update only clears the entry's
/// active flag then; the other casters are listed only while they cast
[[nodiscard]] bool CastsWhileListed(const ecs::Registry& registry, entt::entity caster, Update update);

/// What the shadows read of one land block: its map position (its lowest corner) and its highest altitude
struct BlockFact
{
	glm::vec2 mapPosition {0.0f};
	float highestAltitude {0.0f};
};

/// The block states of this frame for the shadows' land draw: each block's visibility (its outcodes with the main
/// camera) and |centre - camera|. Flat as the block index (bx * side + bz), as many blocks a side as the land has (the
/// original's lands 32), refilled each frame
struct Blocks
{
	/// the land's blocks a side
	int side {0};
	std::vector<shadow_math::BlockState> states;
	[[nodiscard]] shadow_math::BlockState At(int x, int z) const
	{
		if (x < 0 || z < 0 || x >= side || z >= side)
		{
			return {};
		}
		return states[static_cast<size_t>(x) * static_cast<size_t>(side) + static_cast<size_t>(z)];
	}
};

/// The blocks' states of a land `side` blocks a side for this frame's camera: every block a state from its corners
/// and centre (shadow_math::BlockVisible, the distance to its centre), the rest none. `verdicts`, when it has a verdict
/// for each fact, is each block's group's (draw_list::CullGroup, which is the block's own BlockVisible past its margin):
/// a block of a group culled whole or wholly in view takes that visibility without its corners
void FillBlocks(std::span<const BlockFact> facts, int side, const FrameInputs& inputs, Blocks& blocks,
                std::span<const ecs::draw_list::GroupCull> verdicts = {});

class List
{
public:
	List();
	~List();
	List(const List&) = delete;
	List& operator=(const List&) = delete;

	/// A new entry in front of the others, its texture cleared
	ShadowInfo& Add(entt::entity caster, Update update, LightKind light, bool onObjects, bool halfRows, int texels);
	/// Out of the list, its texture released
	void Remove(entt::entity caster);
	void Clear();
	/// One frame: the producers, then every entry's update (fade, alpha, light), its silhouette (projection, raster,
	/// resolve, chroma blur, baked fade) and its upload
	void Frame(const FrameInputs& inputs);

	/// The active entries with a non-zero alpha, newest first
	template <typename F>
	void ForEachActive(F&& function) const
	{
		for (const auto& shadow : _shadows)
		{
			if (shadow.active && shadow.alpha != 0 && shadow.texture.IsValid())
			{
				function(shadow);
			}
		}
	}
	[[nodiscard]] const std::list<ShadowInfo>& GetShadows() const { return _shadows; }
	/// This frame's state of a land block (none before the first frame or while nothing is drawn)
	[[nodiscard]] shadow_math::BlockState BlockAt(int x, int z) const { return _blocks.At(x, z); }

private:
	std::list<ShadowInfo> _shadows;
	int _frame {0};
	/// The block states, refilled every frame the land is drawn (on the render thread)
	Blocks _blocks;
	/// The blocks' facts, read once a land: a land's block records are set as it loads (the land named by its block list
	/// and Clouds::GetLandscapeGeneration)
	std::vector<BlockFact> _blockFacts;
	const LandBlock* _factsLand {nullptr};
	size_t _factsSize {0};
	std::optional<uint32_t> _factsGeneration;
	/// The facts in groups of 4 x 4 blocks, each with the box over its blocks' corners, made with the facts and for the
	/// land reflection they were made with; and this frame's verdict of each fact's group
	std::vector<ecs::draw_list::GroupBox> _groupBoxes;
	std::vector<std::vector<uint32_t>> _groupMembers;
	std::optional<bool> _groupsLandRef;
	std::vector<ecs::draw_list::GroupCull> _factVerdicts;
	bool _groupsStale {true};
	uint32_t _cullVerifyLogged {0};
	void MakeFactGroups(bool landRef);
	/// Each bone's matrix times the caster's, made again for each caster projected (kept to reuse its memory)
	std::vector<glm::mat4> _boneMatrices;
};

} // namespace openblack::graphics::shadow_list
