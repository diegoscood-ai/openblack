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
#include <cstring>

#include <array>
#include <initializer_list>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

/// (openblack engine) The frame's inputs a drawn row's write reads that are not entities (the camera, the haze, the
/// land's light, the clocks, the fires and the renderer's own per-frame state), so that the rows to write again can be
/// found from what each row read (docs/wiki/rendering/object-draw-list.md). Each input has a version that moves only
/// when its value changes: the value is noted once a write as its bytes and compared, byte for byte, with the copy kept
/// from the last note (a copy and not a hash, so no two values ever share a version). Each row's write notes, a bit an
/// input, the inputs its code read (RowInputs)
namespace openblack::graphics::row_inputs
{

/// The inputs, one bit each in a row's Mask
enum class FrameInput : uint8_t
{
	CameraView,     ///< the camera's view matrix, along which the haze's depth is taken
	HazeFrame,      ///< the haze of the frame (graphics::haze::Frame)
	LandLightTable, ///< the land light table the renderer built last (land_light::CurrentTable)
	LandCells,      ///< the land light's cells of the frame (land_light::GetCells)
	LandBlocks,     ///< which of the land's blocks exist, where the light is the full light
	DayNightClock,  ///< the day and night clock (the houses' lit windows)
	GameClock,      ///< the game's turn and the share of the next one gone (the burning glow)
	TreeBrightness, ///< the trees' brightness of the frame
	TreeLeans,      ///< the trees' leans by wind slot, taken at the walk's start
	VegetationSway, ///< the vegetation's leans by slot, which the ripe fields' sway reads
	HeartSpeculars, ///< the citadel hearts' own specular colours the last frame left
	ComputerHeld,   ///< what the computer players' hands hold and where it is drawn
	MissionaryBoat, ///< the missionaries' boat: its hull, its mode, its place and what it carries
	Prediction,     ///< the hand's release prediction's object
	FireStore,      ///< the fires: each one's object, heat, charring and flags
	GroundMarks,    ///< the objects that are ground marks
	ScaffoldSizes,  ///< the sizes the last frame drew the scaffolds on building sites at
	TotemLights,    ///< the light the last frame left the village totems with, for their see-through copies
	Terrain,        ///< the land's altitudes (the land and its height map's version)
	Config,         ///< the settings the rows read: the detail level and the totem copies' light
	ModLooks,       ///< the mods' buildings' looks the drawn models take (none without mods)
	_count,
};

inline constexpr size_t k_Count = static_cast<size_t>(FrameInput::_count);

/// A bit for each input a row read
using Mask = uint32_t;
static_assert(k_Count <= sizeof(Mask) * 8, "one bit an input");

[[nodiscard]] constexpr Mask BitOf(FrameInput input) noexcept
{
	return Mask {1} << static_cast<uint32_t>(input);
}

/// The inputs' names, by FrameInput, for the profile
inline constexpr std::array<std::string_view, k_Count> k_Names {
    "camera view",
    "haze",
    "land light table",
    "land cells",
    "land blocks",
    "day and night clock",
    "game clock",
    "tree brightness",
    "tree leans",
    "vegetation sway",
    "heart speculars",
    "computer held",
    "boat",
    "prediction",
    "fires",
    "ground marks",
    "scaffold sizes",
    "totem lights",
    "terrain",
    "config",
    "mod looks",
};

[[nodiscard]] constexpr std::string_view NameOf(FrameInput input) noexcept
{
	return k_Names.at(static_cast<size_t>(input));
}

/// The inputs one row's write read, noted by the code that reads them
class RowInputs
{
public:
	/// A new row, with what it read before (its planning's) or nothing
	constexpr void Start(Mask read = 0) noexcept { _read = read; }
	/// `input` read by the row
	constexpr void Read(FrameInput input) noexcept { _read |= BitOf(input); }
	/// `value`, read from `input`, read by the row: a reference to it for an lvalue, the value itself otherwise
	template <typename Value>
	constexpr Value Read(FrameInput input, Value&& value) noexcept
	{
		Read(input);
		return std::forward<Value>(value);
	}
	/// Everything the row read
	[[nodiscard]] constexpr Mask Taken() const noexcept { return _read; }

private:
	Mask _read {0};
};

/// Each input's version: 0 before its first note, moved by one at its first note and at each note whose value's bytes
/// differ from the last noted ones
class FrameInputs
{
public:
	/// A new write: no input has moved in it yet, nor been noted
	void BeginWrite() noexcept
	{
		_moved = 0;
		++_write;
	}
	/// The input's value this write, as pieces of bytes in order; whether its version moved
	bool Note(FrameInput input, std::initializer_list<std::span<const std::byte>> pieces)
	{
		const auto index = static_cast<size_t>(input);
		_notedAt.at(index) = _write;
		auto& last = _last.at(index);
		size_t size = 0;
		for (const auto piece : pieces)
		{
			size += piece.size();
		}
		bool same = _versions.at(index) != 0 && size == last.size();
		size_t at = 0;
		for (const auto piece : pieces)
		{
			if (!same)
			{
				break;
			}
			same = piece.empty() || std::memcmp(piece.data(), last.data() + at, piece.size()) == 0;
			at += piece.size();
		}
		if (same)
		{
			return false;
		}
		last.clear();
		last.reserve(size);
		for (const auto piece : pieces)
		{
			last.insert(last.end(), piece.begin(), piece.end());
		}
		++_versions.at(index);
		_moved |= BitOf(input);
		return true;
	}
	/// The same for values held as they are: scalars, and arrays, vectors and matrices of them (no padding bytes)
	template <typename... Values>
	bool NoteValues(FrameInput input, const Values&... values)
	{
		static_assert((std::is_trivially_copyable_v<Values> && ...), "values held as their bytes");
		return Note(input, {std::as_bytes(std::span(&values, 1))...});
	}
	[[nodiscard]] uint64_t VersionOf(FrameInput input) const noexcept { return _versions.at(static_cast<size_t>(input)); }
	/// The inputs whose version moved since BeginWrite
	[[nodiscard]] Mask Moved() const noexcept { return _moved; }
	/// Whether the input was noted in this write (since the last BeginWrite): a write that trusts a version must have
	/// noted it in the same write
	[[nodiscard]] bool NotedThisWrite(FrameInput input) const noexcept
	{
		return _write != 0 && _notedAt.at(static_cast<size_t>(input)) == _write;
	}

private:
	std::array<uint64_t, k_Count> _versions {};
	std::array<std::vector<std::byte>, k_Count> _last {};
	Mask _moved {0};
	/// the writes begun, and the write in which each input was last noted
	uint64_t _write {0};
	std::array<uint64_t, k_Count> _notedAt {};
};

} // namespace openblack::graphics::row_inputs
