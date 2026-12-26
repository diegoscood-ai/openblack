/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <array>
#include <memory>
#include <vector>

#include <entt/entity/entity.hpp>
#include <glm/vec2.hpp>

#include "ECS/DrawList/LandClip.h"
#include "ECS/Systems/ObjectDrawListSystemInterface.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

namespace openblack
{
class EventManager;
}

namespace openblack::ecs::systems
{
/// The object draw list kept for the whole game. Made with an event manager, it hears the rebuild requests through it
/// for as long as it lives
class ObjectDrawListSystem final: public ObjectDrawListSystemInterface
{
public:
	explicit ObjectDrawListSystem(EventManager* eventManager = nullptr);
	ObjectDrawListSystem(const ObjectDrawListSystem&) = delete;
	ObjectDrawListSystem& operator=(const ObjectDrawListSystem&) = delete;
	ObjectDrawListSystem(ObjectDrawListSystem&&) = delete;
	ObjectDrawListSystem& operator=(ObjectDrawListSystem&&) = delete;
	~ObjectDrawListSystem() override = default;

	void OnRebuildRequested(uint8_t count) override;
	void OnClearMap() override;
	void Update(const DrawListFrame& frame, const DrawListInputs& inputs, const draw_list::Consumer& consumer) override;
	void BeginFrame() override { _ranThisFrame = false; }
	[[nodiscard]] bool RanThisFrame() const override { return _ranThisFrame; }

	[[nodiscard]] size_t Count() const override;
	[[nodiscard]] uint8_t RebuildCount() const override;
	[[nodiscard]] uint32_t RebuildTurn() const override;
	[[nodiscard]] bool LastPassFull() const override;
	[[nodiscard]] bool LandFlag() const override;
	[[nodiscard]] std::span<const uint16_t> VisibleBlocks() const override;
	[[nodiscard]] std::span<const draw_list::BlockState> BlockStates() const override { return _blocks; }
	[[nodiscard]] const draw_list::LodLines& LodLinesNow() const override { return _lodLines; }
	[[nodiscard]] const std::optional<draw_list::BlockMesh>* LandPassMesh(size_t index) const override
	{
		return _blockMeshes.MadeThisPass(index);
	}
	[[nodiscard]] const draw_list::LodLine& TextureLine() const override { return _textureLine; }
	[[nodiscard]] std::span<const uint16_t> TextureRequestBlocks() const override { return _textureRequests; }
	[[nodiscard]] std::span<const uint8_t> DrawnBlocks() const override;
	[[nodiscard]] std::span<const uint16_t> DrawnSlots() const override { return _drawnSlots; }
	[[nodiscard]] std::span<const entt::entity> Entries() const override;
	[[nodiscard]] draw_list::Active ActiveAt(size_t index) const override;
	[[nodiscard]] std::optional<draw_list::Active> ActiveOf(entt::entity object) const override;
	[[nodiscard]] std::span<const entt::entity> DrawnThisFrame() const override;
	[[nodiscard]] std::span<const entt::entity> OnScreenThisFrame() const override;

private:
	draw_list::RebuildState _rebuild;
	draw_list::List _list;
	/// Each land block's state, in the land's order; empty until the first Update of a land
	std::vector<draw_list::BlockState> _blocks;
	/// The blocks in groups of 4 x 4 on the block grid, each with the box over its blocks' corners (draw_list::CullGroup),
	/// made again for another land's blocks or the land reflection switched; the blocks' indices in the land's order
	std::vector<draw_list::GroupBox> _groupBoxes;
	std::vector<std::vector<uint32_t>> _groupMembers;
	const systems::DrawListBlock* _groupsLand {nullptr};
	size_t _groupsSize {0};
	uint32_t _groupsVersion {0};
	bool _groupsLandRef {false};
	bool _groupsMade {false};
	/// (debug, OPENBLACK_BLOCK_CULL_VERIFY=1) the states before this frame's cull, to cull every block again its own way
	std::vector<draw_list::BlockState> _cullVerifyPrevious;
	uint32_t _cullVerifyLogged {0};
	void MakeGroups(std::span<const systems::DrawListBlock> blocks, bool landRef);
	/// The lines the blocks' level of detail is chosen against: placed when a land's blocks start (below detail index
	/// 4 they keep the values they had), then rebuilt from the camera every frame
	draw_list::LodLines _lodLines {draw_list::k_StartLodLines};
	/// The visible blocks' triangles for the land pass, kept while what they are made from stays
	draw_list::BlockMeshes _blockMeshes;
	/// The land's texture detail line, placed when a land's blocks start and rebuilt every frame
	draw_list::LodLine _textureLine {draw_list::k_StartTextureLine};
	/// This frame's blocks whose texture is asked for (TextureRequestBlocks)
	std::vector<uint16_t> _textureRequests;
	/// Each block's place on the block grid, in the land's order, and the grid's lookup of one more than each block's
	/// index (0 for none), as the seam pass reads them. Made when a land's blocks start
	std::vector<glm::ivec2> _blockCoords;
	/// (the grid's side: the land's blocks a side, DrawListInputs::blocksASide; its lookup x * side + z)
	int32_t _blocksASide {draw_list::k_BlocksPerSide};
	std::vector<uint16_t> _blockLookup = std::vector<uint16_t>(draw_list::k_BlockLookupSize, 0);
	std::vector<uint16_t> _visible;
	/// The blocks the last cull drew, by their place on the grid (none before the first, on the original's grid)
	std::vector<uint8_t> _drawnBlocks = std::vector<uint8_t>(draw_list::k_BlockLookupSize, 0);
	/// _drawnBlocks' entries that are 1, in entry order
	std::vector<uint16_t> _drawnSlots;
	/// The objects whose Draw the last Update called, in call order
	std::vector<entt::entity> _drawn;
	/// Of those, the ones whose Draw found them on the screen
	std::vector<entt::entity> _onScreen;
	/// The blocks' table slots and the table's arrays, as the rebuild reads them
	std::vector<uint16_t> _slotOfBlock;
	std::vector<std::span<const entt::entity>> _slots = std::vector<std::span<const entt::entity>>(draw_list::k_BlockSlots);
	bool _lastPassFull {false};
	bool _landFlag {false};
	/// The pass ran since the frame's BeginFrame
	bool _ranThisFrame {false};
	/// Lives as long as this: the event handler does nothing once it has gone
	std::shared_ptr<char> _alive;
};
} // namespace openblack::ecs::systems
