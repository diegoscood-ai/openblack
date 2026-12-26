/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstddef>
#include <cstdint>

#include <array>
#include <span>
#include <vector>

#include <gtest/gtest.h>

#include "Graphics/RowFrameInputs.h"

using namespace openblack::graphics::row_inputs;

TEST(RowFrameInputs, AVersionMovesAtTheFirstNoteAndOnlyWhenTheBytesChange)
{
	FrameInputs inputs;
	EXPECT_EQ(inputs.VersionOf(FrameInput::CameraView), 0u);
	inputs.BeginWrite();
	EXPECT_TRUE(inputs.NoteValues(FrameInput::CameraView, 1.0f, 2.0f));
	EXPECT_EQ(inputs.VersionOf(FrameInput::CameraView), 1u);
	EXPECT_EQ(inputs.Moved(), BitOf(FrameInput::CameraView));

	// the same value again: no move, and the next write starts with none moved
	inputs.BeginWrite();
	EXPECT_FALSE(inputs.NoteValues(FrameInput::CameraView, 1.0f, 2.0f));
	EXPECT_EQ(inputs.VersionOf(FrameInput::CameraView), 1u);
	EXPECT_EQ(inputs.Moved(), 0u);

	// one byte changed
	inputs.BeginWrite();
	EXPECT_TRUE(inputs.NoteValues(FrameInput::CameraView, 1.0f, 3.0f));
	EXPECT_EQ(inputs.VersionOf(FrameInput::CameraView), 2u);
	// and back: a move again (the copy is the last value's, not the first's)
	EXPECT_TRUE(inputs.NoteValues(FrameInput::CameraView, 1.0f, 2.0f));
	EXPECT_EQ(inputs.VersionOf(FrameInput::CameraView), 3u);

	// another input is apart
	EXPECT_EQ(inputs.VersionOf(FrameInput::HazeFrame), 0u);
}

// A version is trusted only in the write it was noted in: each write notes again what it reads
TEST(RowFrameInputs, AnInputIsNotedOnlyInTheWriteThatNotedIt)
{
	FrameInputs inputs;
	EXPECT_FALSE(inputs.NotedThisWrite(FrameInput::CameraView));
	inputs.BeginWrite();
	EXPECT_FALSE(inputs.NotedThisWrite(FrameInput::CameraView));
	static_cast<void>(inputs.NoteValues(FrameInput::CameraView, 1.0f));
	EXPECT_TRUE(inputs.NotedThisWrite(FrameInput::CameraView));
	EXPECT_FALSE(inputs.NotedThisWrite(FrameInput::HazeFrame));
	inputs.BeginWrite();
	EXPECT_FALSE(inputs.NotedThisWrite(FrameInput::CameraView));
	// the same value noted again: noted in this write, its version unmoved
	const auto version = inputs.VersionOf(FrameInput::CameraView);
	static_cast<void>(inputs.NoteValues(FrameInput::CameraView, 1.0f));
	EXPECT_TRUE(inputs.NotedThisWrite(FrameInput::CameraView));
	EXPECT_EQ(inputs.VersionOf(FrameInput::CameraView), version);
}

TEST(RowFrameInputs, PiecesAreComparedAsOneRunOfBytes)
{
	FrameInputs inputs;
	const std::vector<uint32_t> cells {1, 2, 3, 4};
	const std::array<uint8_t, 2> blocks {5, 6};
	EXPECT_TRUE(inputs.Note(FrameInput::LandCells, {std::as_bytes(std::span(cells)), std::as_bytes(std::span(blocks))}));
	EXPECT_FALSE(inputs.Note(FrameInput::LandCells, {std::as_bytes(std::span(cells)), std::as_bytes(std::span(blocks))}));
	// a longer value moves it, and an empty one too
	const std::vector<uint32_t> more {1, 2, 3, 4, 5};
	EXPECT_TRUE(inputs.Note(FrameInput::LandCells, {std::as_bytes(std::span(more)), std::as_bytes(std::span(blocks))}));
	EXPECT_TRUE(inputs.Note(FrameInput::LandCells, {}));
	EXPECT_FALSE(inputs.Note(FrameInput::LandCells, {}));
	EXPECT_EQ(inputs.VersionOf(FrameInput::LandCells), 3u);
}

TEST(RowFrameInputs, ARowNotesExactlyTheInputsItRead)
{
	RowInputs row;
	EXPECT_EQ(row.Taken(), 0u);
	row.Read(FrameInput::FireStore);
	const float lean = 0.25f;
	EXPECT_EQ(row.Read(FrameInput::TreeLeans, lean), 0.25f);
	EXPECT_EQ(row.Taken(), BitOf(FrameInput::FireStore) | BitOf(FrameInput::TreeLeans));
	// a read twice is one bit
	row.Read(FrameInput::FireStore);
	EXPECT_EQ(row.Taken(), BitOf(FrameInput::FireStore) | BitOf(FrameInput::TreeLeans));
	// an lvalue comes back as itself
	const auto& same = row.Read(FrameInput::GameClock, lean);
	EXPECT_EQ(&same, &lean);

	// a new row starts with what its planning read, or nothing
	row.Start(BitOf(FrameInput::Config));
	EXPECT_EQ(row.Taken(), BitOf(FrameInput::Config));
	row.Start();
	EXPECT_EQ(row.Taken(), 0u);
}

TEST(RowFrameInputs, EveryInputHasItsOwnBitAndName)
{
	Mask all = 0;
	for (size_t input = 0; input < k_Count; ++input)
	{
		const auto bit = BitOf(static_cast<FrameInput>(input));
		EXPECT_EQ(all & bit, 0u);
		all |= bit;
		EXPECT_FALSE(NameOf(static_cast<FrameInput>(input)).empty());
	}
}
