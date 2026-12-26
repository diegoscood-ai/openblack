/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <glm/vec2.hpp>

namespace openblack::input
{

/// The push scroll runs the camera's cursor on past the screen's edge by the mouse's movement while the pointer stands
/// at the edge, as the original reads the mouse's own movement, which keeps coming while the pointer can go no further.
/// The platform's pointer reports no movement there, so while the push scroll works and the pointer stands at an edge
/// the real pointer is held, which gives the mouse's movement again, and it is let go as the pointer comes back inside.
/// In a window the push scroll never works, and the pointer is never held for it, as the original's camera cursor then
/// only follows the pointer.
namespace edge_pointer_hold
{

/// What the hold looks at, once a frame
struct Facts
{
	/// The push scroll works: the profile's push scrolling, the camera help's edge scroll feature and full screen, with
	/// the player's world camera in use and no box of the menu up
	bool pushScrollWorks {false};
	/// Where the pointer is in the window
	glm::ivec2 pointer {0, 0};
	/// The window's size
	glm::ivec2 screen {0, 0};
	/// The pointer is held for something else: the camera turned with the middle button or both buttons
	bool otherHold {false};
};

/// What to do with the pointer this frame
enum class Step
{
	/// Nothing changes
	Keep,
	/// Hold the pointer, so the mouse's movement comes through at the edge
	Hold,
	/// Let it go, the pointer as it stands
	LetGo,
	/// Forget the hold without letting the pointer go: the other hold has it, and lets it go itself
	Forget,
};

/// Whether the pointer stands at an edge of the screen: on its first or last column or row, as the camera's cursor
/// tells it
[[nodiscard]] constexpr bool AtEdge(glm::ivec2 pointer, glm::ivec2 screen)
{
	const bool insideX = pointer.x > 0 && pointer.x < screen.x - 1;
	const bool insideY = pointer.y > 0 && pointer.y < screen.y - 1;
	return !insideX || !insideY;
}

/// The step for this frame, from whether the pointer is held for the push scroll now
[[nodiscard]] constexpr Step Update(bool held, const Facts& facts)
{
	if (facts.otherHold)
	{
		return held ? Step::Forget : Step::Keep;
	}
	const bool wanted = facts.pushScrollWorks && AtEdge(facts.pointer, facts.screen);
	if (wanted == held)
	{
		return Step::Keep;
	}
	return wanted ? Step::Hold : Step::LetGo;
}

} // namespace edge_pointer_hold
} // namespace openblack::input
