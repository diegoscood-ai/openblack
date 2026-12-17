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
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// A mod's settings page's object panel (docs/wiki/sdk/mods.md#settings-d22): a list setting shown as rows of objects,
/// each a thumbnail and a label, under foldable group headers with a switch each, filtered by a search box, and the
/// picked object's preview with its fields beside the rows. Pure, tested without the game
namespace openblack::gui::object_panel
{

/// An object of the panel: its label as shown and its group's label (empty for none: listed before the groups)
struct Item
{
	std::u16string label;
	std::u16string group;
};

/// The groups' labels, in the order their first objects come
[[nodiscard]] std::vector<std::u16string> GroupsOf(std::span<const Item> items);

/// A row of the panel: a group's header (`index` the group's, GroupsOf's order) or an object (`index` the item's)
struct Row
{
	bool header {false};
	size_t index {0};

	bool operator==(const Row&) const = default;
};

/// Whether `label` holds `search`, letters' case ignored (A to Z and the Latin-1 letters); an empty search holds all
[[nodiscard]] bool Matches(std::u16string_view label, std::u16string_view search);

/// The panel's rows: the objects with no group first, then each group's header and, unless it is folded (`folded` by
/// group, missing as open), its objects. While a search is typed, only the objects it matches show, each under its
/// group's header, folded or not, and a group with none is left out
[[nodiscard]] std::vector<Row> RowsOf(std::span<const Item> items, const std::vector<bool>& folded, std::u16string_view search);

/// A group's switch from its objects' switches: on when every one is on, off when none is, and mixed between
enum class GroupSwitch : uint8_t
{
	Off,
	Mixed,
	On,
};
[[nodiscard]] GroupSwitch GroupSwitchOf(const std::vector<bool>& on);

/// The panel's sizes: a header's row and an object's (its 64-pixel thumbnail and a gap), in the dialog's units
inline constexpr int k_HeaderHeight = 30;
inline constexpr int k_ThumbnailSide = 64;
inline constexpr int k_ItemHeight = k_ThumbnailSide + 6;

/// The rows from `first` that fit between `top` and `bottom`, each with its top; `first` past the end shows none
struct Placed
{
	size_t row {0};
	int top {0};

	bool operator==(const Placed&) const = default;
};
[[nodiscard]] std::vector<Placed> Place(std::span<const Row> rows, size_t first, int top, int bottom);

/// The first row that shows the last rows whole at the bottom: the most the panel scrolls to
[[nodiscard]] size_t LastFirst(std::span<const Row> rows, int top, int bottom);

/// The frame of an animation shown `milliseconds` after it began, its frames' delays in turn and round again (a delay
/// of 0 taken as 100, as browsers draw such GIFs); 0 with no frames
[[nodiscard]] size_t FrameAt(std::span<const uint32_t> delays, uint64_t milliseconds);

/// A frame of an animation's atlas (`frames` across, each `frameWidth` by `frameHeight`, 8-bit RGBA rows from the
/// top), cut out on its own; empty past the atlas
[[nodiscard]] std::vector<uint8_t> CropFrame(std::span<const uint8_t> atlas, uint32_t atlasWidth, uint32_t frameWidth,
                                             uint32_t frameHeight, uint32_t columns, size_t frame);

} // namespace openblack::gui::object_panel
