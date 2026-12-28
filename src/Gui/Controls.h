/*******************************************************************************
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
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Common/Zoomer.h"
#include "DialogPainter.h"
#include "ListBar.h"
#include "TextEditRules.h"

namespace openblack::gui
{

class GameFont;

/// One of the controls of the game's dialogs, laid out in the dialogs' 800 by 600 space.
///
/// Controls light up under the pointer, take the focus when the mouse button goes down on them, and act when it is let
/// go over the control it went down on (see Dialog).
class Control
{
public:
	explicit Control(DialogRect rect)
	    : rect(rect)
	{
	}
	virtual ~Control() = default;
	Control(const Control&) = delete;
	Control& operator=(const Control&) = delete;

	virtual void Draw(const DialogPainter& painter, bool hovered, bool focused, bool pressed) const = 0;
	/// Whether the control takes the mouse at a point
	[[nodiscard]] virtual bool HitTest(glm::ivec2 point) const { return visible && rect.Contains(point); }
	/// Static text takes no part in the mouse or the keyboard
	[[nodiscard]] virtual bool IsInteractive() const { return true; }
	/// Whether Tab can give the control the focus. Every control can, but for static text.
	[[nodiscard]] virtual bool IsTabStop() const { return true; }
	/// Whether Return, while the control has the focus, clicks it and gives the focus to the next control
	[[nodiscard]] virtual bool PassesFocusOnReturn() const { return false; }
	/// Drawn after the others, over them
	[[nodiscard]] virtual bool IsOnTop() const { return false; }

	/// The pointer moved, wherever it is
	virtual void MouseMove(glm::ivec2 /*point*/) {}
	/// The mouse button went down on the control
	virtual void MouseDown(glm::ivec2 /*point*/) {}
	/// Every frame while the mouse button is held down after going down on the control
	virtual void Drag(glm::ivec2 /*point*/) {}
	/// Every frame
	virtual void Update(float /*deltaSeconds*/) {}
	/// The mouse button was let go, wherever the pointer is, after going down on the control
	virtual void Release(glm::ivec2 /*point*/) {}
	/// The mouse button was let go over the control it went down on
	virtual void Activate(glm::ivec2 /*point*/)
	{
		if (onClick)
		{
			onClick();
		}
	}
	/// Typing while the control has the focus, true when it took it
	virtual bool TextInput(std::u16string_view /*text*/) { return false; }
	/// A key down while the control has the focus, with Shift held or not as the key's own event says; true when it took it
	virtual bool KeyDown(int /*key*/, bool /*shift*/) { return false; }
	/// The control takes the keyboard's focus, or loses it
	virtual void SetFocus(bool /*focused*/) {}

	DialogRect rect;
	bool visible {true};
	std::function<void()> onClick;
};

/// Static text with a shadow, shrinking to fit
class StaticText final: public Control
{
public:
	enum class Layout
	{
		Left,
		Centre,
		Right,
		/// Broken into lines, centred
		Wrapped,
	};

	StaticText(DialogRect rect, std::u16string text, Layout layout, int size = DialogPainter::k_BigTextSize);
	/// A message box's question: from the given size, one smaller while the wrapped text is 125 or more high and the
	/// size above the small text size, instead of the generic fit
	bool messageBox {false};
	void Draw(const DialogPainter& painter, bool hovered, bool focused, bool pressed) const override;
	[[nodiscard]] bool IsInteractive() const override { return takesClicks; }
	[[nodiscard]] bool IsTabStop() const override { return false; }

	std::u16string text;
	Layout layout;
	int size;
	/// Takes the mouse, as the new player's box's texts do: a click on it takes the focus from the other controls and
	/// does nothing else
	bool takesClicks {false};
	/// Drawn in grey instead of white: the Mods page's mods switched off, not a look of the original's
	bool greyed {false};
	/// Drawn in this colour instead of white: the Mods page's rows of a mod with an error or a warning
	std::optional<glm::vec4> tint;
	/// A soft light band behind it: the Mods page's row picked, not a look of the original's
	bool highlight {false};
	/// A band of this colour behind it, under the highlight: the Mods page's rows of a mod with an error or a warning
	std::optional<glm::vec4> band;
};

/// A picture shown as it is, stretched over its rectangle, which takes no part in the mouse or the keyboard; nothing
/// is drawn without one. Not a control of the original: the Mods page's previews
class Picture final: public Control
{
public:
	Picture(DialogRect rect, std::shared_ptr<const graphics::Texture2D> picture);
	void Draw(const DialogPainter& painter, bool hovered, bool focused, bool pressed) const override;
	/// Shows another picture (the Mods tab's panel, for the mod picked)
	void SetPicture(std::shared_ptr<const graphics::Texture2D> picture) { _picture = std::move(picture); }
	[[nodiscard]] bool IsInteractive() const override { return false; }
	[[nodiscard]] bool IsTabStop() const override { return false; }

private:
	std::shared_ptr<const graphics::Texture2D> _picture;
};

/// The Mods tab's small marks: a mod's picture (a mod the panel's mod needs, or that needs it), a coloured square, or a
/// status sign (a row's: a red stop, a yellow warning, a green tick), crossed in red when it cannot run, its words in a tooltip
/// above it while the pointer is over it, and a click (onClick) that picks it. Drawn over the other controls, so that the
/// tooltip is. Not a control of the original
class ModBadge final: public Control
{
public:
	explicit ModBadge(DialogRect rect);
	void Draw(const DialogPainter& painter, bool hovered, bool focused, bool pressed) const override;
	[[nodiscard]] bool IsInteractive() const override { return onClick != nullptr || !tooltip.empty(); }
	[[nodiscard]] bool IsTabStop() const override { return false; }
	[[nodiscard]] bool IsOnTop() const override { return true; }

	enum class Sign
	{
		None,
		Ok,
		Warning,
		Stop,
	};
	/// its picture, else its sign, else its colour
	std::shared_ptr<const graphics::Texture2D> picture;
	Sign sign {Sign::None};
	std::optional<glm::vec4> colour;
	bool crossed {false};
	std::u16string tooltip;
};

/// A mod's settings page's preview: a picture, stretched over its rectangle, that the mouse turns, dragged sideways
/// (k_PreviewTurn radians a pixel). Not a control of the original
class PreviewBox final: public Control
{
public:
	static constexpr float k_PreviewTurn = 0.01f;

	explicit PreviewBox(DialogRect rect);
	void Draw(const DialogPainter& painter, bool hovered, bool focused, bool pressed) const override;
	[[nodiscard]] bool IsTabStop() const override { return false; }
	void MouseDown(glm::ivec2 point) override;
	void Drag(glm::ivec2 point) override;

	/// What it shows, the preview's target as the frame before left it
	std::shared_ptr<const graphics::Texture2D> picture;
	/// How far the mouse turned it, in radians
	float yaw {0.0f};

private:
	int _lastX {0};
};

/// A button: a dark box with a label, orange under the pointer
class Button final: public Control
{
public:
	Button(DialogRect rect, std::u16string label, int size = DialogPainter::k_BigTextSize);
	void Draw(const DialogPainter& painter, bool hovered, bool focused, bool pressed) const override;

	std::u16string label;
	int size;
};

/// A big button: an arrow, or a black square, with a label beside or below it
class BigButton: public Control
{
public:
	enum class Look
	{
		/// A black square
		Square,
		LeftArrow,
		RightArrow,
		/// The disc of turning arrows, never pushed in
		Rotation,
	};
	enum class LabelSide
	{
		Right,
		Left,
		Below,
	};

	BigButton(const GameFont& font, glm::ivec2 position, int size, std::u16string label, LabelSide side, Look look);
	void Draw(const DialogPainter& painter, bool hovered, bool focused, bool pressed) const override;
	/// The button or its label
	[[nodiscard]] bool HitTest(glm::ivec2 point) const override;

	std::u16string label;
	/// Labels beside the button are the dialog's text size, below it the middle size
	void SetLabelSize(int size) noexcept { _labelSize = size; }

protected:
	[[nodiscard]] DialogRect GetLabelRect() const;
	void DrawLabel(const DialogPainter& painter, bool hovered) const;

	const GameFont& _font;
	LabelSide _side;
	Look _look;
	/// The mid text size. (approximate) the original sets it only for the left arrow look; with another look it keeps
	/// the size its caller passes
	int _labelSize {DialogPainter::MidTextSize()};
	bool _checked {false};
};

/// A check box: a square ticked when checked, labelled below
class CheckBox final: public BigButton
{
public:
	CheckBox(const GameFont& font, glm::ivec2 position, std::u16string label, bool checked);
	/// A check box of another size, labelled on the given side (the multiplayer screens' are 40 square, labelled on the
	/// right)
	CheckBox(const GameFont& font, glm::ivec2 position, int size, std::u16string label, LabelSide side, bool checked);
	void Activate(glm::ivec2 point) override;

	[[nodiscard]] bool IsChecked() const noexcept { return _checked; }
	void SetChecked(bool checked) noexcept { _checked = checked; }
	std::function<void(bool)> onChange;
};

/// A slider: a dark bar with a square knob and a label along it. Holding the mouse button down beside the knob
/// steps it a tenth towards the pointer every frame, dragging the knob moves it with the pointer.
class Slider final: public Control
{
public:
	Slider(DialogRect rect, std::u16string label, float value);
	void Draw(const DialogPainter& painter, bool hovered, bool focused, bool pressed) const override;
	void MouseDown(glm::ivec2 point) override;
	void Drag(glm::ivec2 point) override;
	/// Home, End and the left and right arrows move the knob, and the slider tells of its value
	bool KeyDown(int key, bool shift) override;

	[[nodiscard]] float GetValue() const noexcept { return _value; }
	void SetValue(float value) noexcept;
	std::function<void(float)> onChange;
	std::u16string label;

private:
	[[nodiscard]] int GetKnobLeft(float value) const;

	float _value;
	/// Where the mouse button went down, and the value then
	int _downX {0};
	float _downValue {0.0f};
};

/// A list: lines of text in a dark box, the selected one on a grey bar, with a scroll bar when they don't fit
class List final: public Control
{
public:
	struct Item
	{
		std::u16string text;
		/// A mouse drawn in the gap left for it by five spaces before a "(", or after the text without one
		std::optional<int> mouseCell;
		bool mouseMirrored {false};
	};

	/// How far above the list's foot its last item ends when it is scrolled to the end
	static constexpr int k_EndSpace = list_bar::k_EndSpace;

	List(const GameFont& font, DialogRect rect, int size, bool centred, bool scrollBar, bool showSelection);
	void Draw(const DialogPainter& painter, bool hovered, bool focused, bool pressed) const override;
	void MouseMove(glm::ivec2 point) override { _pointer = point; }
	void MouseDown(glm::ivec2 point) override;
	void Drag(glm::ivec2 point) override;
	/// In a list that shows its selection, Home, End and the up and down arrows pick another item and scroll to it. The
	/// item picked so does not act as a click on it does.
	bool KeyDown(int key, bool shift) override;

	void SetItems(std::vector<Item> items);
	void SetMouseCell(size_t index, int cell)
	{
		if (index < _items.size())
		{
			_items[index].mouseCell = cell;
		}
	}
	[[nodiscard]] const std::vector<Item>& GetItems() const noexcept { return _items; }
	[[nodiscard]] std::optional<size_t> GetSelection() const noexcept { return _selection; }
	void SetSelection(std::optional<size_t> selection) noexcept { _selection = selection; }
	[[nodiscard]] float GetScroll() const noexcept { return _scroll; }
	/// Width of the scroll bar, beside the box, whatever the list's text size
	static constexpr int k_BarWidth = 24;
	[[nodiscard]] static constexpr int GetScrollBarWidth() noexcept { return k_BarWidth; }
	/// Whether the scroll bar shows: only once the items are taller than the list less its end's space
	[[nodiscard]] bool IsBarShown() const noexcept { return _barShown; }
	/// Right of the box the items are in, left of the scroll bar when it shows
	[[nodiscard]] int GetBoxRight() const;
	/// The item at a height of the dialog space, as the list is scrolled
	[[nodiscard]] std::optional<size_t> ItemAt(int y) const;

	/// Drawn over each item the list shows, after its text: the item, its top and bottom, the right of the box the
	/// items are in, and the part of it inside the box
	struct ItemPlace
	{
		size_t index {0};
		int top {0};
		int bottom {0};
		int right {0};
		int shownTop {0};
		int shownBottom {0};
	};
	std::function<void(const DialogPainter&, const ItemPlace&)> drawOver;

	/// The height of all its items together
	[[nodiscard]] int GetContentHeight() const;

private:
	void ScrollTo(float scroll);
	/// Scrolls just enough for the selected item to show whole, or to the end with none selected
	void ScrollToSelection();

	const GameFont& _font;
	int _size;
	bool _centred;
	/// Whether the list may have a scroll bar, and whether it shows one: only while its items don't fit
	bool _scrollBar;
	bool _barShown {false};
	bool _showSelection;
	std::vector<Item> _items;
	std::vector<int> _heights;
	std::optional<size_t> _selection;
	float _scroll {0.0f};
	bool _draggingThumb {false};
	int _grabY {0};
	float _grabScroll {0.0f};
	glm::ivec2 _pointer {-1, -1};
};

/// A scroll bar of its own, drawn and pressed as a list's (List): a dark bar and its thumb, beside rows a page lays out
/// itself. It scrolls by whole rows: a press above or below the thumb a page of rows, dragging the thumb with the
/// pointer
class ScrollBar final: public Control
{
public:
	ScrollBar(DialogRect rect, int rowHeight, size_t shownRows);
	void Draw(const DialogPainter& painter, bool hovered, bool focused, bool pressed) const override;
	void MouseDown(glm::ivec2 point) override;
	void Drag(glm::ivec2 point) override;
	[[nodiscard]] bool IsTabStop() const override { return false; }

	/// The rows' count and the first shown
	void SetRows(size_t rows, size_t first) noexcept
	{
		_rows = rows;
		_first = first;
	}
	[[nodiscard]] size_t GetFirst() const noexcept { return _first; }
	/// The first row asked for (the page keeps it between its top and its end)
	std::function<void(int64_t)> onScroll;

private:
	[[nodiscard]] int Content() const noexcept { return static_cast<int>(_rows) * _rowHeight; }
	[[nodiscard]] int Shown() const noexcept { return static_cast<int>(_shownRows) * _rowHeight; }

	int _rowHeight;
	size_t _shownRows;
	size_t _rows {0};
	size_t _first {0};
	bool _dragging {false};
	int _grabY {0};
	int _grabScroll {0};
};

/// An edit box: a bevelled box of text the player types into while it has the focus. A blinking bar marks the caret and
/// a pale band the selection, its text grey; the text scrolls to keep the caret in the box. The first click into the box
/// as it takes the focus selects all of its text; dragging selects, and Shift with the arrows, Home and End moves the
/// selection's end
class EditBox final: public Control
{
public:
	/// The font measures the text, drawn size high (none: the small text size, as the Players page's box)
	EditBox(const GameFont& font, DialogRect rect, std::u16string text, size_t maxLength,
	        std::optional<int> size = std::nullopt);
	void Draw(const DialogPainter& painter, bool hovered, bool focused, bool pressed) const override;
	void MouseDown(glm::ivec2 point) override;
	void Drag(glm::ivec2 point) override;
	void Release(glm::ivec2 point) override;
	bool TextInput(std::u16string_view text) override;
	bool KeyDown(int key, bool shift) override;
	void SetFocus(bool focused) override;
	[[nodiscard]] bool PassesFocusOnReturn() const override { return true; }

	[[nodiscard]] const std::u16string& GetText() const noexcept { return _state.text; }
	/// Puts the text in, the caret after it and nothing selected
	void SetText(std::u16string_view text);
	/// The caret, the selection and the scroll, for the tests
	[[nodiscard]] const text_edit::State& GetState() const noexcept { return _state; }
	std::function<void(const std::u16string&)> onChange;

private:
	[[nodiscard]] int Size() const;
	[[nodiscard]] int Width(std::u16string_view text) const;
	[[nodiscard]] int CharacterAt(glm::ivec2 point) const;
	/// The text scrolls to keep the caret in sight; the change is told
	void Changed(bool textChanged);

	const GameFont& _font;
	text_edit::State _state;
	std::optional<int> _size;
};

/// The player's symbol. Holding the mouse button down on it brings the symbols up around it on a dark
/// see-through disc, to let go over the one to pick: a ring of six inside a ring of ten. The disc fades in over half a
/// second and out over a second, the symbols growing as it does and the two rings turning into place, the inner one
/// way and the outer the other.
class SymbolPicture final: public Control
{
public:
	static constexpr int k_SymbolCount = 16;

	SymbolPicture(DialogRect rect, int symbol);
	void Draw(const DialogPainter& painter, bool hovered, bool focused, bool pressed) const override;
	[[nodiscard]] bool HitTest(glm::ivec2 point) const override;
	void MouseMove(glm::ivec2 point) override { _pointer = point; }
	void MouseDown(glm::ivec2 point) override;
	void Activate(glm::ivec2 point) override;
	void Update(float deltaSeconds) override { _ring.Update(deltaSeconds); }
	/// The dialog draws the picture last, its ring over the controls around it
	[[nodiscard]] bool IsOnTop() const override { return GetRingOpening() > 0.0f; }

	[[nodiscard]] int GetSymbol() const noexcept { return _symbol; }
	void SetSymbol(int symbol) noexcept { _symbol = std::clamp(symbol, 0, k_SymbolCount - 1); }
	[[nodiscard]] bool IsRingOpen() const noexcept { return _ringOpen; }
	/// How far the ring has come up, 0 to 1
	[[nodiscard]] float GetRingOpening() const noexcept { return std::clamp(_ring.value, 0.0f, 1.0f); }
	using Control::Release;
	/// The mouse button was let go, wherever it was: the ring goes
	void Release();
	std::function<void(int)> onChange;

	/// Where a symbol sits around the picture once the ring is up
	[[nodiscard]] DialogRect GetRingRect(int symbol) const;

private:
	/// The centre and half the size of a symbol on the ring, as far as it has come up
	[[nodiscard]] std::pair<glm::vec2, float> GetRingSymbol(int symbol, float opening) const;
	/// The symbol under a point, once the ring is all the way up
	[[nodiscard]] std::optional<int> RingSymbolAt(glm::ivec2 point) const;

	int _symbol;
	bool _ringOpen {false};
	Zoomer _ring;
	glm::ivec2 _pointer {0, 0};
};

/// A colour picker: a strip of the palette's colours, or a brightness bar from black at the top through a colour at the
/// middle to white at the bottom, in a bevelled box, with an arrow beside it at the height picked. Holding the mouse
/// button down on it moves the arrow with the pointer.
class ColourPicker final: public Control
{
public:
	enum class Kind
	{
		Palette,
		Brightness,
	};

	ColourPicker(DialogRect rect, Kind kind);
	void Draw(const DialogPainter& painter, bool hovered, bool focused, bool pressed) const override;
	void MouseMove(glm::ivec2 point) override { _pointer = point; }
	void Drag(glm::ivec2 point) override;

	/// How far down the arrow is, 0 to 1
	[[nodiscard]] float GetPosition() const noexcept { return _position; }
	/// The brightness bar's colour at its middle, see-through grey until a colour is picked
	glm::u8vec4 colour {128, 128, 128, 0};
	/// While the mouse button is held, every frame, at the pointer
	std::function<void(glm::ivec2)> onDrag;

private:
	Kind _kind;
	float _position {0.5f};
	glm::ivec2 _pointer {-1, -1};
};

/// One of the player symbols as a picture the player drags: drawn in its tint, orange under the pointer, and while it
/// is dragged drawn again under the pointer as well, over everything, flashing between its tint and the tint's
/// opposite while it is over somewhere it can be dropped
class DraggedSymbol final: public Control
{
public:
	static constexpr int k_Size = 64;

	DraggedSymbol(glm::ivec2 position, int symbol);
	void Draw(const DialogPainter& painter, bool hovered, bool focused, bool pressed) const override;
	[[nodiscard]] bool IsOnTop() const override { return _dragging; }
	void MouseMove(glm::ivec2 point) override { _pointer = point; }
	void MouseDown(glm::ivec2 point) override;
	void Release(glm::ivec2 point) override;

	/// Starts dragging it without the mouse button going down on it, as when a tattoo is lifted off the creature
	void StartDragging() noexcept { _dragging = true; }
	[[nodiscard]] bool IsDragging() const noexcept { return _dragging; }
	[[nodiscard]] int GetSymbol() const noexcept { return _symbol; }

	/// Its colour. With none at all, not even opacity, it is drawn as text is, with a shadow.
	glm::u8vec4 tint {255, 255, 255, 255};
	/// Whether it is over somewhere it can be dropped, which makes it flash
	bool overTarget {false};
	/// The milliseconds the flashing goes by
	uint32_t milliseconds {0};
	/// Let go of after being dragged, wherever it is
	std::function<void()> onDrop;

private:
	int _symbol;
	bool _dragging {false};
	glm::ivec2 _pointer {-1, -1};
};

/// The length of each of the edit box caret's hidden and shown phases, in milliseconds of the tick count
constexpr uint32_t k_CaretPhaseMs = 200;
/// The edit box's caret blinks every 400 ms: shown on the odd fifths of a second of the tick count `ticks`
[[nodiscard]] bool IsCaretShown(uint32_t ticks);

} // namespace openblack::gui
