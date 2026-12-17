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

#include <algorithm>

// The game takes its double clicks from the system: a second press within the system's double-click time and inside
// its double-click box, a rectangle of the system's width and height round the first press. SDL counts a second
// press as a double click when it is within its own radius of the first on both axes, so its radius is set wide
// enough to hold the whole box, and each press SDL counts on is then kept in the row only inside the box itself.
namespace openblack::input::double_click
{

/// The system's double-click box on a system that keeps none: Windows' default, 4 by 4 pixels
inline constexpr int k_DefaultBoxSize = 4;

/// SDL's double-click radius for the system's box: half its wider side, so every press inside the box is within it on
/// both axes (InsideBox then leaves out the rest); a box with a side of nothing holds no second press, so no radius
[[nodiscard]] constexpr int RadiusForBox(int width, int height)
{
	if (width <= 0 || height <= 0)
	{
		return 0;
	}
	return std::max(width, height) / 2;
}

/// Whether a press dx, dy pixels from the one before is inside the system's double-click box round it. The box starts
/// half its side before the first press and is its side long, so it reaches one pixel less after it: on Windows' 4 by
/// 4 box, from 2 pixels left or up to 1 pixel right or down (measured with real clicks on a window of the system's own)
[[nodiscard]] constexpr bool InsideBox(int dx, int dy, int width, int height)
{
	const auto inside = [](int d, int side) { return d >= -(side / 2) && d < side - side / 2; };
	return inside(dx, width) && inside(dy, height);
}

/// A quick row of presses as the system counts it: the button, where its last press was and how many presses it has
struct Row
{
	std::uint8_t button {0};
	int x {0};
	int y {0};
	std::uint8_t count {0};
};

/// The row after a press: SDL's count says whether the press came within the system's time (and SDL's radius) of the
/// one before; the row goes on only when it did, with the same button, inside the system's box round the last press,
/// else the press starts a new row. The count keeps its pairing past the byte's end
[[nodiscard]] constexpr Row NextRow(const Row& row, std::uint8_t button, int x, int y, std::uint8_t sdlClicks, int width,
                                    int height)
{
	const bool goesOn =
	    sdlClicks > 1 && row.count > 0 && button == row.button && InsideBox(x - row.x, y - row.y, width, height);
	return {.button = button, .x = x, .y = y, .count = static_cast<std::uint8_t>(goesOn ? row.count % 254 + 1 : 1)};
}

/// The system's double-click box, its width and height in pixels (Windows' own, else its default)
struct Box
{
	int width {k_DefaultBoxSize};
	int height {k_DefaultBoxSize};
};
[[nodiscard]] Box SystemBox();

/// Whether a press SDL counts as the given click of a quick row is a double click as the system gives it. The system
/// pairs a row's presses two by two: after a double click the next press starts a new pair, so the second, fourth,
/// sixth press and on are double clicks and the others plain presses. SDL counts the row on (1, 2, 3, 4 and on)
[[nodiscard]] constexpr bool IsDoubleClick(std::uint8_t clicks)
{
	return clicks != 0 && clicks % 2 == 0;
}

} // namespace openblack::input::double_click
