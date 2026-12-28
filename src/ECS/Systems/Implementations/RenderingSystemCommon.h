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
#include <atomic>
#include <map>
#include <memory>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <glm/mat4x4.hpp>

#include "3D/AllMeshes.h"
#include "ECS/Systems/RenderingSystemInterface.h"
#include "Graphics/InstanceUpload.h"
#include "Graphics/UploadTested.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

namespace openblack::ecs::systems
{

class RenderingSystemCommon: public RenderingSystemInterface
{
public:
	~RenderingSystemCommon();
	void SetDirty() override;
	void SetDirty(entt::entity entity) override;
	void SetDrawDirty() override;
	void SetLayoutDirty() override;
	void SetLayoutDirtyFor(entt::entity subject) override;
	void EntityMade(entt::entity entity) override;
	void PrepareDraw(bool drawBoundingBox, bool drawFootpaths, bool drawStreams) override;
	[[nodiscard]] const RenderContext& GetContext() override { return _renderContext; }

protected:
	/// (debug, OPENBLACK_INSTANCE_VERIFY=1) the walk's own state the instance check's build changes, kept before it and
	/// put back after it, so the frames after a check go on from the build that is drawn, as without the check
	struct WalkStateKept
	{
		virtual ~WalkStateKept() = default;
	};

private:
	virtual void PrepareDrawDescs(bool drawBoundingBox) = 0;
	virtual void PrepareDrawUploadUniforms(bool drawBoundingBox) = 0;
	/// Writes the instances again into the draw lists the last PrepareDrawDescs made, and uploads them; false (the
	/// draw lists are then made again) when they no longer fit what is drawn. Without a refill of its own: false
	[[nodiscard]] virtual bool RefillKeepingDescs() { return false; }
	/// Called once at the start of each PrepareDraw that writes the instances, before any of the above: what every row
	/// reads and the frame does not change while they are written
	virtual void BeginPrepareDraw() {}
	/// Drops whatever the walks keep pointing into the context's entity instances: the instance check swaps in a copy
	virtual void ForgetInstanceEntries() {}
	[[nodiscard]] virtual std::unique_ptr<WalkStateKept> KeepWalkState() const { return nullptr; }
	virtual void PutBackWalkState(WalkStateKept& /*kept*/) {}
	/// Whether a refill clears the instances' colours itself (a write of the changed rows alone keeps the others'), so
	/// PrepareDraw leaves them
	[[nodiscard]] virtual bool ClearsRowColoursItself() const { return false; }

protected:
	/// A change the layout marks' subjects alone do not show (a carried prop's destroy that moved another thing's place
	/// in a storage): a layout mark since the last PrepareDraw then lays everything out again, as a mark naming none.
	/// A prop made or gone otherwise is not one: props are walked apart (their own storage leads their walk, and the
	/// other things' walk leaves them out), so a newcomer's removal moving a prop into its place moves no other row
	void LayoutMarksUnsure() { _layoutUnnamed = true; }
	/// Whether `entity` (with its version) was made since the last PrepareDraw's end, so has no row in the rows written
	[[nodiscard]] bool MadeSinceLastWrite(entt::entity entity) const { return _madeSinceWriteSet.contains(entity); }
	/// (Re)creates instanceUniformBuffer for `capacity` instances of five columns (i_data0..i_data4: the model matrix,
	/// then instanceColours) and sizes both CPU lists to it
	void ResizeInstances(uint32_t capacity);
	/// Interleaves instanceUniforms and instanceColours into the buffer (copied: bgfx reads it a frame later), up to
	/// the end of the rows the draws read
	void UploadInstances();

	/// The interleaved rows given to bgfx by reference (bgfx::makeRef), each kept until bgfx says it is done with it
	/// (its release callback, from the render thread): reused every frame, so the rows' memory is not allocated anew.
	/// Three, for a render thread up to a frame behind; with none free the rows go through bgfx::alloc as before.
	/// Declared before the context, so that they go after it, whose destruction lets bgfx finish its frames
	struct UploadBuffer
	{
		std::vector<uint8_t> bytes;
		std::atomic<bool> busy {false};
	};
	std::array<UploadBuffer, 3> _uploadBuffers;

	RenderContext _renderContext;
	/// (debug, the instance verify) while its second write of the frame runs, which the profile's counts leave out
	bool _verifyWrite {false};
	/// The rows the next upload need test (a write of the changed rows alone's): with none given every row is tested
	void TestOnlyAtUpload(std::vector<graphics::instance_upload::Run> runs) { _tested.Give(std::move(runs), _layoutVersion); }
	/// A layout made again, or a refill that gave way: the rows given to test no longer are where they were
	void NewLayout()
	{
		++_layoutVersion;
		_tested.Drop();
	}

private:
	/// The build under way writes the debug boxes' rows (the lists' second half)
	bool _boundingBoxRows {false};
	/// The rows the last UploadInstances gave bgfx
	uint32_t _uploadedRows {0};
	/// (with a write of the changed rows alone on, ClearsRowColoursItself) the rows as uploaded (the matrix, then the
	/// colours), a mirror of what the GPU buffer holds, and the runs of rows the last write may have changed (none
	/// given: every row), so that only the rows that changed are uploaded (graphics::instance_upload)
	struct UploadRow
	{
		glm::mat4 matrix;
		glm::vec4 colours;
	};
	std::vector<UploadRow> _uploadRows;
	/// (debug, OPENBLACK_UPLOAD_VERIFY=1 or OPENBLACK_ROWS_INCREMENTAL_VERIFY=1) the rows changed outside the tested runs
	/// logged so far (UploadChangedRows)
	uint32_t _uploadMissesLogged {0};
	graphics::instance_upload::Mirror<UploadRow> _uploadMirror;
	graphics::upload_tested::Tested _tested;
	/// the layouts made, so rows given to test for one are not taken in another
	uint64_t _layoutVersion {0};
	/// The upload of the rows that changed (UploadInstances' path with a write of the changed rows alone on)
	void UploadChangedRows(uint32_t count, uint32_t handFirst, uint32_t handEnd);
	/// Each entity's mark since the last write, by its index, so an entity named again is listed once
	std::vector<uint8_t> _named;
	/// The layout marks since the last PrepareDraw's end: the entities they named, whether one named none, and the
	/// entities made since then (none of them in the rows that PrepareDraw wrote), so a layout changed only by entities made
	/// and destroyed again in between is no change (ecs::layout_marks::OnlyGoneNewcomers)
	std::vector<entt::entity> _layoutSubjects;
	bool _layoutUnnamed {false};
	std::vector<entt::entity> _madeSinceWrite;
	/// The same entities, to be looked up (never walked: their order is the hash's)
	std::unordered_set<entt::entity> _madeSinceWriteSet;
#if !defined(NDEBUG)
	/// (debug) the thread the marks are made on: the game's, never the walk's
	std::thread::id _markThread {std::this_thread::get_id()};
#endif
	/// (debug, OPENBLACK_PROFILE) each entity row last written, by its entity and which of the entity's rows it is (its
	/// own, its static shadow's), to count the rows each write changes (CountRowChanges)
	std::unordered_map<uint64_t, std::array<glm::vec4, 5>> _lastRows;
	void CountRowChanges();
};
} // namespace openblack::ecs::systems
