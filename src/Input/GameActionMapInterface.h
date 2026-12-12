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

#include <array>
#include <optional>
#include <span>
#include <variant>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "BindableActions.h"
#include "KeyBindings.h"
#include "MouseButtons.h"
#include "SystemMouse.h"

union SDL_Event;

namespace openblack::input
{

class GameActionInterface
{
	template <typename T, typename... Args>
	static T GetAnyAccumulateActions(Args... actions)
	{
		T accumulator = T::NONE;
		((accumulator = static_cast<T>(static_cast<std::underlying_type_t<T>>(accumulator) |
		                               static_cast<std::underlying_type_t<T>>(actions))),
		 ...);
		return accumulator;
	}

public:
	// clang-format is having trouble with requires
	// clang-format off
	template <typename... Args>
	    requires(... && (std::is_same_v<Args, BindableActionMap> || std::is_same_v<Args, UnbindableActionMap>))
	[[nodiscard]] bool GetAny(Args... actions) const
	{
		const auto bindableAccumulator = GetAnyAccumulateActions<BindableActionMap>(actions...);
		const auto unbindableAccumulator = GetAnyAccumulateActions<UnbindableActionMap>(actions...);
		return GetBindable(bindableAccumulator) || GetUnbindable(unbindableAccumulator);
	}

	template <typename... Args>
	    requires(... && (std::is_same_v<Args, BindableActionMap> || std::is_same_v<Args, UnbindableActionMap>))
	[[nodiscard]] bool GetChangedAny(Args... actions) const
	{
		const auto bindableAccumulator = GetAnyAccumulateActions<BindableActionMap>(actions...);
		const auto unbindableAccumulator = GetAnyAccumulateActions<UnbindableActionMap>(actions...);
		return GetBindableChanged(bindableAccumulator) || GetUnbindableChanged(unbindableAccumulator);
	}

	template <typename... Args>
	    requires(... && (std::is_same_v<Args, BindableActionMap> || std::is_same_v<Args, UnbindableActionMap>))
	[[nodiscard]] bool GetRepeatAny(Args... actions) const
	{
		const auto bindableAccumulator = GetAnyAccumulateActions<BindableActionMap>(actions...);
		const auto unbindableAccumulator = GetAnyAccumulateActions<UnbindableActionMap>(actions...);
		return GetBindableRepeat(bindableAccumulator) || GetUnbindableRepeat(unbindableAccumulator);
	}

	template <typename... Args>
	    requires(... && (std::is_same_v<Args, BindableActionMap> || std::is_same_v<Args, UnbindableActionMap>))
	[[nodiscard]] bool GetAll(Args... actions) const
	{
		return (Get(actions) && ...);
	}

	template <typename... Args>
	    requires(... && (std::is_same_v<Args, BindableActionMap> || std::is_same_v<Args, UnbindableActionMap>))
	[[nodiscard]] bool GetChangedAll(Args... actions) const
	{
		return (GetChanged(actions) && ...);
	}

	template <typename... Args>
	    requires(... && (std::is_same_v<Args, BindableActionMap> || std::is_same_v<Args, UnbindableActionMap>))
	[[nodiscard]] bool GetRepeatAll(Args... actions) const
	{
		return (GetRepeat(actions) && ...);
	}
	// clang-format on

	[[nodiscard]] bool Get(ActionMap action) const
	{
		return std::visit(
		    [&](auto&& arg) {
			    using T = std::decay_t<decltype(arg)>;
			    if constexpr (std::is_same_v<T, BindableActionMap>)
			    {
				    return GetBindable(arg);
			    }
			    else if constexpr (std::is_same_v<T, UnbindableActionMap>)
			    {
				    return GetUnbindable(arg);
			    }
		    },
		    action);
	}

	[[nodiscard]] bool GetChanged(ActionMap action) const
	{
		return std::visit(
		    [&](auto&& arg) {
			    using T = std::decay_t<decltype(arg)>;
			    if constexpr (std::is_same_v<T, BindableActionMap>)
			    {
				    return GetBindableChanged(arg);
			    }
			    else if constexpr (std::is_same_v<T, UnbindableActionMap>)
			    {
				    return GetUnbindableChanged(arg);
			    }
		    },
		    action);
	}

	[[nodiscard]] bool GetRepeat(ActionMap action) const
	{
		return std::visit(
		    [&](auto&& arg) {
			    using T = std::decay_t<decltype(arg)>;
			    if constexpr (std::is_same_v<T, BindableActionMap>)
			    {
				    return GetBindableRepeat(arg);
			    }
			    else if constexpr (std::is_same_v<T, UnbindableActionMap>)
			    {
				    return GetUnbindableRepeat(arg);
			    }
		    },
		    action);
	}

	virtual ~GameActionInterface() = default;

	[[nodiscard]] virtual bool GetBindable(BindableActionMap action) const = 0;
	[[nodiscard]] virtual bool GetUnbindable(UnbindableActionMap action) const = 0;
	[[nodiscard]] virtual bool GetBindableChanged(BindableActionMap action) const = 0;
	[[nodiscard]] virtual bool GetUnbindableChanged(UnbindableActionMap action) const = 0;
	[[nodiscard]] virtual bool GetBindableRepeat(BindableActionMap action) const = 0;
	[[nodiscard]] virtual bool GetUnbindableRepeat(UnbindableActionMap action) const = 0;
	[[nodiscard]] virtual glm::uvec2 GetMousePosition() const = 0;
	[[nodiscard]] virtual glm::ivec2 GetMouseDelta() const = 0;
	/// Where the pointer is now, with the movement of this frame's events: with the real mouse the pointer itself, else
	/// the frame's cursor
	[[nodiscard]] virtual glm::ivec2 GetPointerPosition() const { return glm::ivec2(GetMousePosition()); }
	/// Mouse wheel notches turned this frame, positive away from the user
	[[nodiscard]] virtual float GetMouseWheelDelta() const = 0;
	[[nodiscard]] virtual std::array<std::optional<glm::vec3>, 2> GetHandPositions() const = 0;

	/// The options screen's actions and what each is bound to now
	[[nodiscard]] virtual std::span<const KeyBinding> GetKeyBindings() const { return k_DefaultKeyBindings; }
	/// Binds an action to a key chord, or unbinds its key; any other action bound to that chord loses it
	virtual void SetKeyBinding([[maybe_unused]] BindableActionMap action, [[maybe_unused]] std::optional<KeyChord> key) {}
	/// Binds an action to a mouse button or a turn of the wheel, or unbinds its button
	virtual void SetMouseBinding([[maybe_unused]] BindableActionMap action, [[maybe_unused]] MouseInput mouse) {}
	/// Puts every binding back to the game's defaults
	virtual void ResetKeyBindings() {}
	/// A save's input reset: the frame's key downs and key buffer, the bindings' new presses (a binding held stays held,
	/// its press no longer new), and the mouse's movement and wheel so far forgotten
	virtual void ForgetFrameInput() {}
	/// Presses an action's key for one frame, as if the player had, so its handling can be tried out
	virtual void QueuePress([[maybe_unused]] BindableActionMap action) {}
	/// Whether presses are waiting to be made
	[[nodiscard]] virtual bool HasQueuedPresses() const { return false; }
	/// Whether a double click is waiting, and takes it: a double click is marked as its second press comes and stays
	/// marked, whatever the button does next, until the camera takes it. DOUBLE_CLICK reads the mark without taking it
	/// (and so does this, for an action map that keeps no mark)
	[[nodiscard]] virtual bool TakeDoubleClick() { return GetUnbindable(UnbindableActionMap::DOUBLE_CLICK); }
	/// Marks a double click, as the window's double click of the Move's button marks it: what the Move's key double click
	/// gives (Input/KeyDoubleClick.h)
	virtual void MarkDoubleClick() {}
	/// Which press of its quick row the last double click was (2, 4, 6 and on), 0 before any, for the debug readout
	[[nodiscard]] virtual uint8_t GetLastDoubleClickPress() const { return 0; }
	/// Whether the key bound to an action is held now, with its modifier when it has one: what the hand's Move and Action
	/// read of their keys once a frame (Input/MouseButtons.h, ApplyBindingKey)
	[[nodiscard]] virtual bool IsBindingKeyHeld([[maybe_unused]] BindableActionMap action) const { return false; }

	/// Puts the cursor somewhere in the window, as the camera does dragging round the screen's edge
	virtual void WarpCursor([[maybe_unused]] glm::ivec2 position) {}
	/// Where the cursor was put this frame, if it was
	[[nodiscard]] virtual std::optional<glm::ivec2> GetCursorWarp() const { return std::nullopt; }
	/// Actions the land's scripts don't allow now, which read as not held
	virtual void SetBlockedActions([[maybe_unused]] BindableActionMap actions) {}
	/// Whether the camera the player has can be turned with the mouse, which holds the cursor still while it is
	virtual void AllowCursorFreeze([[maybe_unused]] bool allowed) {}
	/// The cursor is held still while the mouse turns the camera, and the pointer's position isn't followed
	[[nodiscard]] virtual bool IsCursorFrozen() const { return false; }
	/// Whether the push scroll works now (full screen, the profile's push scrolling, the camera's edge scroll feature),
	/// which holds the real pointer while it stands at the screen's edge
	virtual void AllowEdgePointerHold([[maybe_unused]] bool pushScrollWorks) {}
	/// The real pointer is held at the screen's edge for the push scroll
	[[nodiscard]] virtual bool IsPointerHeldAtEdge() const { return false; }
	/// Whether a key of the keyboard (its SDL scancode) is held down now, as the game's input has seen it
	[[nodiscard]] virtual bool IsKeyHeld([[maybe_unused]] SDL_Scancode key) const { return false; }
	/// The actions each key that went down this frame is bound to, in the order the keys came: every key down the game
	/// took (TakeKeyDown), a held key's repeats too, as the game takes its keys one event at a time
	[[nodiscard]] virtual std::span<const BindableActionMap> GetKeyDownsThisFrame() const { return {}; }
	/// Whether the game takes a key down that the window gave it this frame (KeyBuffer): not when it is the same key with
	/// the same Shift, Ctrl and Alt as the frame's last one taken, or the frame already took as many as it holds
	[[nodiscard]] virtual bool TakeKeyDown([[maybe_unused]] SDL_Scancode key, [[maybe_unused]] uint16_t modifiers)
	{
		return true;
	}
	/// Whether a mouse button is held down now, as the window's events left it, whoever they went to; never in the test
	/// runs but under a recording's playback, which read no real button
	[[nodiscard]] virtual bool IsMouseButtonHeld([[maybe_unused]] MouseButton button) const { return false; }
	/// The system's mouse as the game knows it: a wheel and its buttons (a three-button wheel mouse unless asked)
	[[nodiscard]] virtual SystemMouse GetSystemMouse() const { return {}; }

	virtual void Frame() = 0;
	virtual void ProcessEvent(const SDL_Event& event) = 0;
	/// Every event the window dispatched, live or from a recording playing, before anything takes it: the keys and
	/// buttons it holds, which the letting go made up for the keys and buttons taken elsewhere reads
	virtual void SeeDispatchedEvent([[maybe_unused]] const SDL_Event& event) {}
};
} // namespace openblack::input
