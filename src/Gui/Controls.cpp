/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "Controls.h"

#include <cmath>

#include <algorithm>
#include <numeric>
#include <string_view>
#include <utility>

#include <SDL_keyboard.h>
#include <SDL_keycode.h>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include "DialogKeyRules.h"
#include "GameClock.h"
#include "GameFont.h"
#include "ListMouse.h"

using namespace openblack::gui;

namespace
{
using Justify = DialogPainter::Justify;

/// The game's colour for a control's text: orange under the pointer, white with the focus, grey otherwise
glm::vec4 TextColour(bool hovered, bool focused)
{
	if (hovered)
	{
		return DialogPainter::k_HoverColour;
	}
	return focused ? DialogPainter::k_FocusColour : DialogPainter::k_TextColour;
}

/// Big buttons' and sliders' labels are at the mid text size. (approximate) the original sets it only for the left arrow
/// look; with another look it keeps the caller's size
int LabelSize()
{
	return DialogPainter::MidTextSize();
}
/// How far a click on a slider beside the knob moves it
constexpr float k_SliderStep = 0.1f;
/// A list's gap below each item's text
constexpr int k_ItemGap = 6;

/// A list's scroll bar: the dark bar, and its thumb 3 inside it for a list `height` tall scrolled by `scroll` over items
/// `content` tall (list_bar::ThumbAlong along the bar less 3 at each end)
void DrawListBar(const DialogPainter& painter, DialogRect bar, int scroll, int content, int height)
{
	painter.DrawBevelBox(bar, 1, DialogPainter::Edges::All, glm::vec4(1.0f));
	const auto thumb = list_bar::ThumbAlong(scroll, content, height, bar.Height() - 6);
	painter.DrawBevelBox(
	    {.min = {bar.min.x + 3, bar.min.y + 3 + thumb.top}, .max = {bar.max.x - 3, bar.min.y + 3 + thumb.bottom}}, 0,
	    DialogPainter::Edges::All, glm::vec4(1.0f));
}
} // namespace

Picture::Picture(DialogRect rect, std::shared_ptr<const graphics::Texture2D> picture)
    : Control(rect)
    , _picture(std::move(picture))
{
}

void Picture::Draw(const DialogPainter& painter, bool /*hovered*/, bool /*focused*/, bool /*pressed*/) const
{
	if (visible)
	{
		painter.DrawPicture(rect, _picture.get());
	}
}

namespace
{
/// A status sign drawn from shapes over `rect`: a red disc with a white bar (stop), a yellow triangle with a dark mark
/// (warning), a green square with a white tick (all well)
void DrawSign(const DialogPainter& painter, const DialogRect& rect, ModBadge::Sign sign)
{
	const glm::vec2 min(rect.min);
	const glm::vec2 max(rect.max);
	const glm::vec2 size = max - min;
	const auto at = [&](float x, float y) { return min + (size * glm::vec2(x, y)); };
	const auto quad = [&](glm::vec2 a, glm::vec2 b, glm::vec2 c, glm::vec2 d, glm::vec4 colour) {
		painter.DrawShape({a, b, c, d}, {colour, colour, colour, colour});
	};
	const glm::vec4 white {1.0f, 1.0f, 1.0f, 1.0f};
	switch (sign)
	{
	case ModBadge::Sign::Stop:
	{
		// an octagon: a band across and a trapezoid above and below it, then the bar
		const glm::vec4 red {0.85f, 0.12f, 0.12f, 1.0f};
		constexpr float k_Cut = 0.29f;
		quad(at(k_Cut, 0.0f), at(1.0f - k_Cut, 0.0f), at(1.0f, k_Cut), at(0.0f, k_Cut), red);
		quad(at(0.0f, k_Cut), at(1.0f, k_Cut), at(1.0f, 1.0f - k_Cut), at(0.0f, 1.0f - k_Cut), red);
		quad(at(0.0f, 1.0f - k_Cut), at(1.0f, 1.0f - k_Cut), at(1.0f - k_Cut, 1.0f), at(k_Cut, 1.0f), red);
		quad(at(0.2f, 0.42f), at(0.8f, 0.42f), at(0.8f, 0.58f), at(0.2f, 0.58f), white);
		break;
	}
	case ModBadge::Sign::Warning:
	{
		const glm::vec4 yellow {0.95f, 0.78f, 0.1f, 1.0f};
		const glm::vec4 dark {0.1f, 0.1f, 0.1f, 1.0f};
		quad(at(0.5f, 0.0f), at(0.5f, 0.0f), at(1.0f, 1.0f), at(0.0f, 1.0f), yellow);
		quad(at(0.44f, 0.3f), at(0.56f, 0.3f), at(0.54f, 0.7f), at(0.46f, 0.7f), dark);
		quad(at(0.44f, 0.78f), at(0.56f, 0.78f), at(0.56f, 0.9f), at(0.44f, 0.9f), dark);
		break;
	}
	case ModBadge::Sign::Ok:
	{
		const glm::vec4 green {0.2f, 0.7f, 0.25f, 1.0f};
		quad(at(0.0f, 0.0f), at(1.0f, 0.0f), at(1.0f, 1.0f), at(0.0f, 1.0f), green);
		quad(at(0.18f, 0.5f), at(0.3f, 0.4f), at(0.45f, 0.58f), at(0.4f, 0.74f), white);
		quad(at(0.4f, 0.74f), at(0.45f, 0.58f), at(0.72f, 0.22f), at(0.84f, 0.32f), white);
		break;
	}
	case ModBadge::Sign::None:
		break;
	}
}
} // namespace

ModBadge::ModBadge(DialogRect rect)
    : Control(rect)
{
}

void ModBadge::Draw(const DialogPainter& painter, bool hovered, bool /*focused*/, bool /*pressed*/) const
{
	if (!visible)
	{
		return;
	}
	const glm::vec2 min(rect.min);
	const glm::vec2 max(rect.max);
	if (picture != nullptr)
	{
		painter.DrawPicture(rect, picture.get());
	}
	else if (sign != Sign::None)
	{
		DrawSign(painter, rect, sign);
	}
	else if (colour.has_value())
	{
		// a dark edge, then the colour
		const glm::vec4 edge {0.0f, 0.0f, 0.0f, 1.0f};
		painter.DrawShape({min, glm::vec2(max.x, min.y), max, glm::vec2(min.x, max.y)}, {edge, edge, edge, edge});
		const glm::vec2 inMin = min + 1.0f;
		const glm::vec2 inMax = max - 1.0f;
		painter.DrawShape({inMin, glm::vec2(inMax.x, inMin.y), inMax, glm::vec2(inMin.x, inMax.y)},
		                  {*colour, *colour, *colour, *colour});
	}
	if (crossed)
	{
		const glm::vec4 red {0.9f, 0.1f, 0.1f, 1.0f};
		for (int thick = 0; thick < 2; ++thick)
		{
			painter.DrawLine({rect.min.x + thick, rect.min.y}, {rect.max.x + thick, rect.max.y}, red);
			painter.DrawLine({rect.max.x + thick, rect.min.y}, {rect.min.x + thick, rect.max.y}, red);
		}
	}
	if (hovered && !tooltip.empty())
	{
		// above the mark, centred on it, kept on the page
		const int size = DialogPainter::SmallTextSize();
		const int width = static_cast<int>(painter.GetTextWidth(tooltip, size)) + 8;
		const int left = std::clamp(rect.Centre().x - (width / 2), 0, DialogPainter::k_Size.x - width);
		const int top = std::max(0, rect.min.y - size - 8);
		const glm::vec2 boxMin(static_cast<float>(left), static_cast<float>(top));
		const glm::vec2 boxMax(static_cast<float>(left + width), static_cast<float>(top + size + 6));
		const glm::vec4 back {0.05f, 0.05f, 0.05f, 0.9f};
		painter.DrawShape({boxMin, glm::vec2(boxMax.x, boxMin.y), boxMax, glm::vec2(boxMin.x, boxMax.y)},
		                  {back, back, back, back});
		painter.DrawText({left + 4, top + 3}, width - 8, Justify::Left, tooltip, size, DialogPainter::k_FocusColour);
	}
}

PreviewBox::PreviewBox(DialogRect rect)
    : Control(rect)
{
}

void PreviewBox::Draw(const DialogPainter& painter, bool /*hovered*/, bool /*focused*/, bool /*pressed*/) const
{
	if (visible)
	{
		painter.DrawPicture(rect, picture.get());
	}
}

void PreviewBox::MouseDown(glm::ivec2 point)
{
	_lastX = point.x;
}

void PreviewBox::Drag(glm::ivec2 point)
{
	yaw += static_cast<float>(point.x - _lastX) * k_PreviewTurn;
	_lastX = point.x;
}

StaticText::StaticText(DialogRect rect, std::u16string text, Layout layout, int size)
    : Control(rect)
    , text(std::move(text))
    , layout(layout)
    , size(size)
{
}

void StaticText::Draw(const DialogPainter& painter, bool /*hovered*/, bool /*focused*/, bool /*pressed*/) const
{
	if (!visible || text.empty())
	{
		return;
	}
	const auto drawBand = [this, &painter](const glm::vec4& colour) {
		const glm::vec2 min(rect.min);
		const glm::vec2 max(rect.max);
		painter.DrawShape({min, glm::vec2(max.x, min.y), max, glm::vec2(min.x, max.y)}, {colour, colour, colour, colour});
	};
	if (band.has_value())
	{
		drawBand(*band);
	}
	if (highlight)
	{
		drawBand({1.0f, 0.85f, 0.45f, 0.22f});
	}
	// Static text shrinks the text until it fits: wrapped text in the height and on one line in the width
	auto fitted = size;
	if (messageBox)
	{
		while (painter.GetTextHeight(rect.Width(), text, fitted) >= 125.0f && fitted > DialogPainter::SmallTextSize())
		{
			--fitted;
		}
	}
	else
	{
		// (approximate) raffclar's fit: for wrapped text the original looks only at the height, never at one line's width
		while (fitted > 10 && (painter.GetTextWidth(text, fitted) > static_cast<float>(rect.Width()) ||
		                       (layout == Layout::Wrapped &&
		                        painter.GetTextHeight(rect.Width(), text, fitted) > static_cast<float>(rect.Height()))))
		{
			--fitted;
		}
	}

	const auto shadow = DialogPainter::k_ShadowColour;
	const auto white = greyed ? DialogPainter::k_GreyedColour : tint.value_or(DialogPainter::k_FocusColour);
	if (layout == Layout::Wrapped)
	{
		painter.DrawTextWrapped({.min = rect.min + 2, .max = rect.max + 2}, true, text, fitted, shadow);
		painter.DrawTextWrapped(rect, true, text, fitted, white);
		return;
	}
	const auto y = rect.Centre().y - (fitted / 2);
	auto x = rect.Centre().x;
	auto justify = Justify::Centre;
	if (layout == Layout::Left)
	{
		x = rect.min.x;
		justify = Justify::Left;
	}
	else if (layout == Layout::Right)
	{
		x = rect.max.x;
		justify = Justify::Right;
	}
	painter.DrawText({x + 2, y + 2}, rect.Width(), justify, text, fitted, shadow);
	painter.DrawText({x, y}, rect.Width(), justify, text, fitted, white);
}

Button::Button(DialogRect rect, std::u16string label, int size)
    : Control(rect)
    , label(std::move(label))
    , size(size)
{
}

void Button::Draw(const DialogPainter& painter, bool hovered, bool focused, bool /*pressed*/) const
{
	if (!visible)
	{
		return;
	}
	// A button draws the second style of box, the third under the pointer, and the label shrunk to fit
	painter.DrawBevelBox(rect, hovered ? 2 : 1, DialogPainter::Edges::All, glm::vec4(1.0f));
	auto fitted = size;
	while (fitted > 10 && painter.GetTextWidth(label, fitted) > static_cast<float>(rect.Width()))
	{
		--fitted;
	}
	painter.DrawText({rect.Centre().x, rect.Centre().y - (fitted / 2)}, rect.Width(), Justify::Centre, label, fitted,
	                 TextColour(hovered, focused));
}

BigButton::BigButton(const GameFont& font, glm::ivec2 position, int size, std::u16string label, LabelSide side, Look look)
    : Control({.min = position, .max = position + size})
    , label(std::move(label))
    , _font(font)
    , _side(side)
    , _look(look)
{
}

DialogRect BigButton::GetLabelRect() const
{
	const auto width = static_cast<int>(std::ceil(_font.GetWidth(label, static_cast<float>(_labelSize))));
	const auto top = rect.Centre().y - (_labelSize / 2);
	switch (_side)
	{
	case LabelSide::Right:
		return {.min = {rect.max.x, top}, .max = {rect.max.x + width + 2, top + _labelSize + 2}};
	case LabelSide::Left:
		return {.min = {rect.min.x - width, top}, .max = {rect.min.x + 2, top + _labelSize + 2}};
	case LabelSide::Below:
	default:
		return {.min = {rect.Centre().x - (width / 2), rect.max.y + 2},
		        .max = {rect.Centre().x + (width / 2) + 2, rect.max.y + 4 + _labelSize}};
	}
}

bool BigButton::HitTest(glm::ivec2 point) const
{
	return visible && (rect.Contains(point) || (!label.empty() && GetLabelRect().Contains(point)));
}

void BigButton::Draw(const DialogPainter& painter, bool hovered, bool /*focused*/, bool pressed) const
{
	if (!visible)
	{
		return;
	}
	switch (_look)
	{
	case Look::Square:
		painter.DrawSquare(rect.min, rect.Width(), _checked, hovered, pressed && hovered);
		break;
	case Look::LeftArrow:
	case Look::RightArrow:
		painter.DrawArrow(rect.min, rect.Width(),
		                  _look == Look::LeftArrow ? DialogPainter::Arrow::Left : DialogPainter::Arrow::Right, hovered,
		                  pressed && hovered);
		break;
	case Look::Rotation:
		painter.DrawRotation(rect.min, rect.Width(), hovered);
		break;
	}
	DrawLabel(painter, hovered);
}

void BigButton::DrawLabel(const DialogPainter& painter, bool hovered) const
{
	if (label.empty())
	{
		return;
	}
	// A big button draws a shadow two pixels down and right, then the label in white, orange under the pointer
	const auto colour = hovered ? DialogPainter::k_HoverColour : DialogPainter::k_FocusColour;
	const auto shadow = DialogPainter::k_ShadowColour;
	const auto top = rect.Centre().y - (_labelSize / 2);
	switch (_side)
	{
	case LabelSide::Right:
		painter.DrawText({rect.max.x + 2, top + 2}, 1000, Justify::Left, label, _labelSize, shadow);
		painter.DrawText({rect.max.x, top}, 1000, Justify::Left, label, _labelSize, colour);
		break;
	case LabelSide::Left:
		painter.DrawText({rect.min.x + 2, top + 2}, 1000, Justify::Right, label, _labelSize, shadow);
		painter.DrawText({rect.min.x, top}, 1000, Justify::Right, label, _labelSize, colour);
		break;
	case LabelSide::Below:
		painter.DrawText({rect.Centre().x + 2, rect.max.y + 4}, 1000, Justify::Centre, label, _labelSize, shadow);
		painter.DrawText({rect.Centre().x, rect.max.y + 2}, 1000, Justify::Centre, label, _labelSize, colour);
		break;
	}
}

CheckBox::CheckBox(const GameFont& font, glm::ivec2 position, std::u16string label, bool checked)
    // Check boxes are 25 pixel squares, labelled below
    : CheckBox(font, position, 25, std::move(label), LabelSide::Below, checked)
{
}

CheckBox::CheckBox(const GameFont& font, glm::ivec2 position, int size, std::u16string label, LabelSide side, bool checked)
    : BigButton(font, position, size, std::move(label), side, Look::Square)
{
	_checked = checked;
}

void CheckBox::Activate(glm::ivec2 point)
{
	_checked = !_checked;
	if (onChange)
	{
		onChange(_checked);
	}
	BigButton::Activate(point);
}

Slider::Slider(DialogRect rect, std::u16string label, float value)
    : Control(rect)
    , label(std::move(label))
    , _value(std::clamp(value, 0.0f, 1.0f))
{
}

void Slider::SetValue(float value) noexcept
{
	_value = std::clamp(value, 0.0f, 1.0f);
}

bool Slider::KeyDown(int key, bool /*shift*/)
{
	dialog_keys::SliderKey moved {};
	switch (key)
	{
	case SDLK_HOME:
		moved = dialog_keys::SliderKey::Home;
		break;
	case SDLK_END:
		moved = dialog_keys::SliderKey::End;
		break;
	case SDLK_LEFT:
		moved = dialog_keys::SliderKey::Left;
		break;
	case SDLK_RIGHT:
		moved = dialog_keys::SliderKey::Right;
		break;
	default:
		return false;
	}
	_value = dialog_keys::MoveSlider(_value, moved);
	_downValue = _value;
	// The slider tells of its value for each of these keys, also when the value stays the same
	if (onChange)
	{
		onChange(_value);
	}
	return true;
}

int Slider::GetKnobLeft(float value) const
{
	// The knob is as wide as the bar is high
	return rect.min.x + static_cast<int>(static_cast<float>(rect.Width() - rect.Height()) * value);
}

void Slider::Draw(const DialogPainter& painter, bool hovered, bool focused, bool /*pressed*/) const
{
	if (!visible)
	{
		return;
	}
	painter.DrawBevelBox(rect, 1, DialogPainter::Edges::All, glm::vec4(1.0f));
	const auto knob = GetKnobLeft(_value);
	painter.DrawSquare({knob + 3, rect.min.y + 3}, rect.Height() - 6, false, hovered || focused, true);
	const int labelSize = LabelSize();
	painter.DrawText({rect.Centre().x, rect.Centre().y - (labelSize / 2)}, rect.Width(), Justify::Centre, label, labelSize,
	                 focused ? DialogPainter::k_FocusColour : DialogPainter::k_TextColour);
}

void Slider::MouseDown(glm::ivec2 point)
{
	_downX = point.x;
	_downValue = _value;
}

void Slider::Drag(glm::ivec2 point)
{
	// Dragging a slider: the knob follows the pointer from where it was grabbed, or steps a tenth towards it
	const auto knob = GetKnobLeft(_downValue);
	const auto range = static_cast<float>(rect.Width() - rect.Height());
	const bool onKnob = _downX >= knob && _downX < knob + rect.Height();
	const auto step = _downX < knob ? -k_SliderStep : k_SliderStep;
	const auto moved = onKnob ? static_cast<float>(point.x - _downX) / range : step;
	const auto value = std::clamp(_downValue + moved, 0.0f, 1.0f);
	if (value != _value)
	{
		_value = value;
		if (onChange)
		{
			onChange(_value);
		}
	}
}

List::List(const GameFont& font, DialogRect rect, int size, bool centred, bool scrollBar, bool showSelection)
    : Control(rect)
    , _font(font)
    , _size(size)
    , _centred(centred)
    , _scrollBar(scrollBar)
    , _showSelection(showSelection)
{
}

int List::GetBoxRight() const
{
	return _barShown ? rect.max.x - 2 - GetScrollBarWidth() : rect.max.x;
}

int List::GetContentHeight() const
{
	return std::accumulate(_heights.begin(), _heights.end(), 0);
}

void List::SetItems(std::vector<Item> items)
{
	_items = std::move(items);
	const auto measure = [this] {
		_heights.clear();
		const auto width = static_cast<float>(GetBoxRight() - rect.min.x - 8);
		for (const auto& item : _items)
		{
			const auto lines = std::max<size_t>(1, _font.Wrap(item.text, static_cast<float>(_size), width).size());
			// The game measures the item's text with its text drawing, which leaves a gap below it
			// TODO(raffclar): the gap is measured from the original's screens, not worked out from its code
			_heights.push_back((static_cast<int>(lines) * _size) + k_ItemGap);
		}
	};
	// The items are measured across the whole box; the bar shows only once they don't fit, and then they are measured
	// again beside it
	_barShown = false;
	measure();
	if (_scrollBar && GetContentHeight() > rect.Height() - k_EndSpace)
	{
		_barShown = true;
		measure();
	}
	if (_selection && *_selection >= _items.size())
	{
		_selection.reset();
	}
	// New items replace the old ones all at once, which leaves the list at its top
	ScrollTo(0.0f);
}

std::optional<size_t> List::ItemAt(int y) const
{
	auto top = rect.min.y - static_cast<int>(_scroll);
	for (size_t i = 0; i < _items.size(); ++i)
	{
		if (y >= top && y < top + _heights[i])
		{
			return i;
		}
		top += _heights[i];
	}
	return std::nullopt;
}

bool List::KeyDown(int key, bool /*shift*/)
{
	if (!_showSelection)
	{
		return false;
	}
	dialog_keys::ListKey moved {};
	switch (key)
	{
	case SDLK_HOME:
		moved = dialog_keys::ListKey::Home;
		break;
	case SDLK_END:
		moved = dialog_keys::ListKey::End;
		break;
	case SDLK_UP:
		moved = dialog_keys::ListKey::Up;
		break;
	case SDLK_DOWN:
		moved = dialog_keys::ListKey::Down;
		break;
	default:
		return false;
	}
	_selection = dialog_keys::MoveList(_selection, _items.size(), moved);
	ScrollToSelection();
	return true;
}

void List::ScrollToSelection()
{
	// With no selection the list scrolls to its end
	if (!_selection.has_value() || *_selection >= _heights.size())
	{
		ScrollTo(static_cast<float>(GetContentHeight()));
		return;
	}
	// The top of the selected item, and the height in which the item's top shows with all of the item
	int top = 0;
	for (size_t i = 0; i < *_selection; ++i)
	{
		top += _heights[i];
	}
	const auto shown = rect.Height() - _heights[*_selection];
	if (static_cast<float>(top) < _scroll)
	{
		ScrollTo(static_cast<float>(top));
	}
	else if (static_cast<float>(top) > _scroll + static_cast<float>(shown))
	{
		ScrollTo(static_cast<float>(top - shown));
	}
}

void List::ScrollTo(float scroll)
{
	// The list scrolls until its last item ends a little above its foot
	const auto most = static_cast<float>(std::max(0, GetContentHeight() - rect.Height() + k_EndSpace));
	_scroll = std::clamp(scroll, 0.0f, most);
}

void List::Draw(const DialogPainter& painter, bool hovered, bool focused, bool /*pressed*/) const
{
	if (!visible)
	{
		return;
	}
	const auto boxRight = GetBoxRight();
	painter.DrawBevelBox({.min = rect.min, .max = {boxRight, rect.max.y}}, 1, DialogPainter::Edges::All, glm::vec4(1.0f));

	const auto hoveredItem = hovered && _pointer.x < boxRight ? ItemAt(_pointer.y) : std::nullopt;
	const auto alpha = painter.GetAlpha();
	auto top = rect.min.y - static_cast<int>(_scroll);
	for (size_t i = 0; i < _items.size(); ++i)
	{
		const auto bottom = top + _heights[i];
		if (bottom > rect.min.y && top < rect.max.y)
		{
			const auto& item = _items[i];
			const auto selected = _showSelection && _selection == i;
			if (selected)
			{
				painter.DrawBevelBox(
				    {.min = {rect.min.x, std::max(top, rect.min.y)}, .max = {boxRight, std::min(bottom, rect.max.y)}}, 0,
				    DialogPainter::Edges::All, glm::vec4(1.0f));
			}
			const auto colour = selected ? DialogPainter::k_FocusColour : TextColour(hoveredItem == i, focused);

			// The list fades the lines the box cuts through
			const auto left = rect.min.x + 4;
			const auto right = boxRight - 4;
			const auto lines = painter.GetLines(right - left, item.text, _size);
			for (size_t l = 0; l < lines.size(); ++l)
			{
				const auto lineTop = top + 2 + (static_cast<int>(l) * _size);
				const auto inside = std::min(lineTop + _size, rect.max.y) - std::max(lineTop, rect.min.y);
				if (inside <= 0)
				{
					continue;
				}
				painter.SetAlpha(alpha * static_cast<float>(inside) / static_cast<float>(_size));
				const auto lineWidth = painter.GetTextWidth(lines[l], _size);
				const auto lineLeft = _centred ? ((left + right) / 2) - (static_cast<int>(lineWidth) / 2) : left;
				painter.DrawText({lineLeft, lineTop}, right - left, Justify::Left, lines[l], _size, colour);

				// The key binding dialog's mice, in the gap of five spaces before the button's name: at the item's top
				// (a selected item's cut to the list), across from the middle of the box by the item's whole text,
				// placed on the screen with the text's widths at the list's own size
				if (l == 0 && item.mouseCell)
				{
					const std::u16string_view text = item.text;
					const auto bracket = text.find(u'(');
					const auto prefix =
					    bracket != std::u16string_view::npos && bracket >= 6 ? text.substr(0, bracket - 6) : text;
					const auto itemTop = selected ? std::clamp(top, rect.min.y, rect.max.y) : top;
					const auto itemBottom = selected ? std::clamp(bottom, rect.min.y, rect.max.y) : bottom;
					const auto toScreen = [&painter](int x, int y) { return painter.ToScreenPoint({x, y}); };
					if (const auto place =
					        list_mouse::PlaceOnScreen(toScreen, rect.min.x, boxRight, rect.min.y, rect.max.y, itemTop,
					                                  itemBottom, _size, static_cast<int>(painter.GetTextWidth(text, _size)),
					                                  static_cast<int>(painter.GetTextWidth(prefix, _size))))
					{
						painter.DrawMouseOnScreen({place->x, place->y}, {place->x + place->size, place->y + place->size},
						                          *item.mouseCell, item.mouseMirrored);
					}
				}
			}
			painter.SetAlpha(alpha);
			if (drawOver)
			{
				drawOver(painter, {.index = i,
				                   .top = top,
				                   .bottom = bottom,
				                   .right = boxRight,
				                   .shownTop = std::max(top, rect.min.y),
				                   .shownBottom = std::min(bottom, rect.max.y)});
				painter.SetAlpha(alpha);
			}
		}
		top = bottom;
	}

	if (_barShown)
	{
		const auto barLeft = boxRight + 2;
		DrawListBar(painter, {.min = {barLeft, rect.min.y}, .max = {barLeft + GetScrollBarWidth(), rect.max.y}},
		            static_cast<int>(_scroll), GetContentHeight(), rect.Height());
	}
}

ScrollBar::ScrollBar(DialogRect rect, int rowHeight, size_t shownRows)
    : Control(rect)
    , _rowHeight(rowHeight)
    , _shownRows(shownRows)
{
}

void ScrollBar::Draw(const DialogPainter& painter, bool /*hovered*/, bool /*focused*/, bool /*pressed*/) const
{
	if (!visible)
	{
		return;
	}
	DrawListBar(painter, rect, static_cast<int>(_first) * _rowHeight, Content(), Shown());
}

void ScrollBar::MouseDown(glm::ivec2 point)
{
	_dragging = false;
	// the thumb takes the presses along the bar's whole height, as a list's
	const auto scroll = static_cast<int>(_first) * _rowHeight;
	const auto thumb = list_bar::ThumbAlong(scroll, Content(), Shown(), rect.Height());
	const auto thumbTop = rect.min.y + thumb.top;
	if (point.y >= thumbTop && point.y < rect.min.y + thumb.bottom)
	{
		_dragging = true;
		_grabY = point.y;
		_grabScroll = scroll;
	}
	else if (onScroll)
	{
		// a page of rows up or down
		const auto page = static_cast<int64_t>(_shownRows);
		onScroll(static_cast<int64_t>(_first) + (point.y < thumbTop ? -page : page));
	}
}

void ScrollBar::Drag(glm::ivec2 point)
{
	if (_dragging && onScroll && _rowHeight > 0)
	{
		// the pointer's move over the bar's height for the rows' whole height, to the nearest row
		const auto moved = static_cast<float>(point.y - _grabY) * static_cast<float>(Content()) /
		                   static_cast<float>(std::max(1, rect.Height()));
		onScroll(std::lround((static_cast<float>(_grabScroll) + moved) / static_cast<float>(_rowHeight)));
	}
}

void List::MouseDown(glm::ivec2 point)
{
	_draggingThumb = false;
	// The bar takes the presses right of the list's right less its width; the gap beside it is the items'
	if (_barShown && point.x > rect.max.x - GetScrollBarWidth())
	{
		// The thumb takes the presses along the bar's whole height, not only where it is drawn
		const auto thumb = list_bar::PressedThumb(static_cast<int>(_scroll), GetContentHeight(), rect.Height(), rect.min.y);
		const auto thumbTop = thumb.top;
		if (point.y >= thumbTop && point.y < thumb.bottom)
		{
			_draggingThumb = true;
			_grabY = point.y;
			_grabScroll = _scroll;
		}
		else
		{
			// A page up or down, as the original's list pages: by the list's width less 20, none below 0
			const int page = std::max(0, rect.Width() - 20);
			ScrollTo(_scroll + static_cast<float>(point.y < thumbTop ? -page : page));
		}
		return;
	}
	if (const auto item = ItemAt(point.y))
	{
		_selection = item;
	}
}

void List::Drag(glm::ivec2 point)
{
	if (_draggingThumb)
	{
		ScrollTo(static_cast<float>(
		    list_bar::DraggedScroll(static_cast<int>(_grabScroll), point.y - _grabY, GetContentHeight(), rect.Height())));
	}
}

EditBox::EditBox(const GameFont& font, DialogRect rect, std::u16string text, size_t maxLength, std::optional<int> size)
    : Control(rect)
    , _font(font)
    , _state {.text = std::move(text), .maxLength = maxLength}
    , _size(size)
{
	SetText(std::u16string(_state.text));
}

int EditBox::Size() const
{
	// The Players page's box is at the small text size
	return _size.value_or(DialogPainter::SmallTextSize());
}

int EditBox::Width(std::u16string_view text) const
{
	return static_cast<int>(_font.GetWidth(text, static_cast<float>(Size())));
}

int EditBox::CharacterAt(glm::ivec2 point) const
{
	return text_edit::CharacterAt(_state, rect.min.x, point.x, [this](std::u16string_view text) { return Width(text); });
}

void EditBox::Changed(bool textChanged)
{
	text_edit::Scroll(_state, rect.Width(), [this](std::u16string_view text) { return Width(text); });
	if (textChanged && onChange)
	{
		onChange(_state.text);
	}
}

void EditBox::SetText(std::u16string_view text)
{
	_state.text = std::u16string(text.substr(0, std::min(text.size(), _state.maxLength)));
	const auto end = static_cast<int>(_state.text.size());
	_state.caret = end;
	_state.selectionStart = end;
	_state.selectionEnd = end;
	_state.scroll = 0;
	Changed(false);
}

void EditBox::Draw(const DialogPainter& painter, bool hovered, bool focused, bool /*pressed*/) const
{
	if (!visible)
	{
		return;
	}
	const auto size = Size();
	painter.DrawBevelBox(rect, 1, DialogPainter::Edges::All, glm::vec4(1.0f));
	const auto text = std::u16string_view(_state.text);
	const auto scroll = static_cast<size_t>(std::clamp(_state.scroll, 0, static_cast<int>(text.size())));
	const auto shown = text.substr(scroll);
	const int left = rect.min.x + 4;
	const int top = rect.Centre().y - (size / 2);
	const int room = rect.Width() - 8;
	painter.DrawText({left, top}, room, Justify::Left, shown, size, TextColour(hovered && !focused, focused));
	if (!focused)
	{
		return;
	}
	// Widths from the first character shown
	const auto widthTo = [this, &text, scroll](int place) {
		const auto end = static_cast<size_t>(std::clamp(place, static_cast<int>(scroll), static_cast<int>(text.size())));
		return Width(text.substr(scroll, end - scroll));
	};
	const auto start = widthTo(_state.selectionStart);
	const auto end = widthTo(_state.selectionEnd);
	const auto caret = widthTo(_state.caret);
	const auto low = std::min({start, end, room});
	const auto high = std::min(std::max(start, end) + 1, room);
	if (low >= high)
	{
		return;
	}
	const auto pale = glm::vec4(1.0f, 1.0f, 1.0f, 0.5f);
	const auto band = [&painter, &pale, this](int from, int to) {
		const auto y0 = static_cast<float>(rect.min.y + 2);
		const auto y1 = static_cast<float>(rect.max.y - 2);
		const auto x0 = static_cast<float>(from);
		const auto x1 = static_cast<float>(to);
		painter.DrawShape({glm::vec2(x0, y0), {x1, y0}, {x1, y1}, {x0, y1}}, {pale, pale, pale, pale});
	};
	// The caret blinks on the game's tick count, so a fixed-step run repeats it
	if (IsCaretShown(game_clock::TickCount()) && caret >= 0 && caret < room)
	{
		band(rect.min.x + 5 + caret, rect.min.x + 7 + caret);
	}
	if (_state.selectionStart != _state.selectionEnd)
	{
		band(left + low, rect.min.x + 5 + high);
		const auto first =
		    static_cast<size_t>(std::max(std::min(_state.selectionStart, _state.selectionEnd), static_cast<int>(scroll)));
		const auto last =
		    static_cast<size_t>(std::max(std::max(_state.selectionStart, _state.selectionEnd), static_cast<int>(scroll)));
		if (first < last && last <= text.size())
		{
			painter.DrawText({left + low, top}, room - low, Justify::Left, text.substr(first, last - first), size,
			                 DialogPainter::k_TextColour);
		}
	}
}

bool openblack::gui::IsCaretShown(uint32_t ticks)
{
	return (ticks / k_CaretPhaseMs) % 2 == 1;
}

void EditBox::MouseDown(glm::ivec2 point)
{
	text_edit::MouseDown(_state, CharacterAt(point));
	Changed(false);
}

void EditBox::Drag(glm::ivec2 point)
{
	text_edit::Drag(_state, CharacterAt(point));
	Changed(false);
}

void EditBox::Release(glm::ivec2 point)
{
	text_edit::MouseUp(_state, CharacterAt(point));
	Changed(false);
}

void EditBox::SetFocus(bool focused)
{
	text_edit::SetFocus(_state, focused);
	Changed(false);
}

bool EditBox::TextInput(std::u16string_view text)
{
	for (const auto c : text)
	{
		text_edit::Type(_state, c);
	}
	Changed(true);
	return true;
}

bool EditBox::KeyDown(int key, bool shift)
{
	switch (key)
	{
	case SDLK_BACKSPACE:
		text_edit::Type(_state, text_edit::k_Backspace);
		Changed(true);
		return true;
	case SDLK_DELETE:
		text_edit::Press(_state, text_edit::Key::Delete, shift);
		Changed(true);
		return true;
	case SDLK_LEFT:
		text_edit::Press(_state, text_edit::Key::Left, shift);
		break;
	case SDLK_RIGHT:
		text_edit::Press(_state, text_edit::Key::Right, shift);
		break;
	case SDLK_HOME:
		text_edit::Press(_state, text_edit::Key::Home, shift);
		break;
	case SDLK_END:
		text_edit::Press(_state, text_edit::Key::End, shift);
		break;
	default:
		return false;
	}
	Changed(false);
	return true;
}

namespace
{
// The picture's ring of symbols comes up over half a second and goes over a second
constexpr float k_RingOpenSeconds = 0.5f;
constexpr float k_RingCloseSeconds = 1.0f;
// A third of the symbols are on the inner ring, the others on the outer
constexpr int k_InnerCount = (SymbolPicture::k_SymbolCount / 3) + 1;
// The disc is cut into 32 slices, its edges fading out over three pixels
constexpr int k_DiscSlices = 32;
constexpr float k_DiscEdge = 3.0f;
// As the ring comes up the inner ring turns into place one way and the outer the other, from a quarter turn
constexpr float k_RingTurn = 0.006159986f;
constexpr int k_Opaque = 255;
// Symbols can only be picked once the ring is all the way up
constexpr int k_Pickable = 0xFD;

constexpr float k_TwoPi = glm::two_pi<float>();
} // namespace

namespace
{
// The colour pickers: the strip of colours or the bar is drawn 16 pixels in from each side, the box round it 14 in and
// 2 beyond its top and bottom, and the arrow marking the height picked is 16 pixels square
constexpr int k_PickerInset = 16;
constexpr int k_PickerBoxInset = 14;
constexpr int k_PickerArrowSize = 16;
// The palette's strip of the front end atlas, down its left
constexpr glm::vec2 k_PaletteUvMin {1.0f / 512.0f, 65.0f / 512.0f};
constexpr glm::vec2 k_PaletteUvMax {63.0f / 512.0f, 511.0f / 512.0f};
// A dragged symbol over somewhere it can go flashes every 400 milliseconds
constexpr uint32_t k_FlashMilliseconds = 400;

} // namespace

ColourPicker::ColourPicker(DialogRect rect, Kind kind)
    : Control(rect)
    , _kind(kind)
{
}

void ColourPicker::Drag(glm::ivec2 point)
{
	const auto position = static_cast<float>(point.y - rect.min.y) / static_cast<float>(rect.Height());
	_position = position > 0.0f ? std::min(position, 1.0f) : 0.0f;
	if (onDrag)
	{
		onDrag(point);
	}
}

void ColourPicker::Draw(const DialogPainter& painter, bool hovered, bool /*focused*/, bool /*pressed*/) const
{
	if (!visible)
	{
		return;
	}
	painter.DrawBevelBox(
	    {.min = {rect.min.x + k_PickerBoxInset, rect.min.y - 2}, .max = {rect.max.x - k_PickerBoxInset, rect.max.y + 2}},
	    hovered ? 2 : 1, DialogPainter::Edges::All, glm::vec4(1.0f));
	const auto y = static_cast<int>((_position * static_cast<float>(rect.Height())) + static_cast<float>(rect.min.y));
	const auto left = static_cast<float>(rect.min.x + k_PickerInset);
	const auto right = static_cast<float>(rect.max.x - k_PickerInset);
	if (_kind == Kind::Brightness)
	{
		const auto top = static_cast<float>(rect.min.y);
		const auto middle = static_cast<float>((rect.min.y + rect.max.y) / 2);
		const auto bottom = static_cast<float>(rect.max.y);
		// Fading in from see-through black at the top
		const auto black = glm::vec4(0.0f);
		const auto white = glm::vec4(1.0f);
		const auto centre = glm::vec4(colour) / 255.0f;
		painter.DrawShape({glm::vec2 {left, top}, {right, top}, {right, middle}, {left, middle}},
		                  {black, black, centre, centre});
		painter.DrawShape({glm::vec2 {left, middle}, {right, middle}, {right, bottom}, {left, bottom}},
		                  {centre, centre, white, white});
		const auto arrowHovered = hovered && _pointer.x > rect.max.x - k_PickerArrowSize;
		painter.DrawArrowAlone({rect.max.x - k_PickerArrowSize, y - (k_PickerArrowSize / 2)}, k_PickerArrowSize,
		                       DialogPainter::Arrow::Left, arrowHovered);
		return;
	}
	painter.DrawBox({.min = {rect.min.x + k_PickerInset, rect.min.y}, .max = {rect.max.x - k_PickerInset, rect.max.y}},
	                k_PaletteUvMin, k_PaletteUvMax);
	const auto arrowHovered = hovered && _pointer.x < rect.min.x + k_PickerArrowSize;
	painter.DrawArrowAlone({rect.min.x, y - (k_PickerArrowSize / 2)}, k_PickerArrowSize, DialogPainter::Arrow::Right,
	                       arrowHovered);
}

DraggedSymbol::DraggedSymbol(glm::ivec2 position, int symbol)
    : Control({.min = position, .max = position + k_Size})
    , _symbol(symbol)
{
}

void DraggedSymbol::Draw(const DialogPainter& painter, bool hovered, bool focused, bool /*pressed*/) const
{
	if (!visible)
	{
		return;
	}
	const auto untinted = tint == glm::u8vec4(0);
	const auto colour = untinted ? TextColour(false, focused) : glm::vec4(tint) / 255.0f;
	if (untinted)
	{
		painter.DrawSymbol({.min = rect.min + 2, .max = rect.max + 2}, _symbol, DialogPainter::k_ShadowColour);
	}
	painter.DrawSymbol(rect, _symbol, hovered ? DialogPainter::k_HoverColour : colour);
	if (!_dragging)
	{
		return;
	}
	const auto min = _pointer - (k_Size / 2);
	const auto max = min + (rect.max - rect.min);
	if (untinted)
	{
		painter.DrawSymbol({.min = {min.x - 2, min.y + 2}, .max = {max.x - 2, max.y + 2}}, _symbol,
		                   DialogPainter::k_ShadowColour);
	}
	auto shown = colour;
	if (overTarget && ((milliseconds / k_FlashMilliseconds) & 1u) != 0)
	{
		// The colour's opposite, as opaque as it is
		shown = glm::vec4(glm::vec3(1.0f) - glm::vec3(colour), colour.a);
	}
	painter.DrawSymbol({.min = min, .max = max}, _symbol, shown);
}

void DraggedSymbol::MouseDown(glm::ivec2 /*point*/)
{
	_dragging = true;
}

void DraggedSymbol::Release(glm::ivec2 /*point*/)
{
	if (std::exchange(_dragging, false) && onDrop)
	{
		onDrop();
	}
}

SymbolPicture::SymbolPicture(DialogRect rect, int symbol)
    : Control(rect)
    , _symbol(std::clamp(symbol, 0, k_SymbolCount - 1))
{
}

std::pair<glm::vec2, float> SymbolPicture::GetRingSymbol(int symbol, float opening) const
{
	// The symbols' step is three quarters of half the picture: the inner ring a step out from the picture's edge and
	// the outer three, each symbol a step either way of its centre
	const auto halfSize = rect.Height() / 2;
	const auto step = static_cast<int>(static_cast<float>(halfSize) * 0.75f);
	const auto alpha = static_cast<int>(opening * static_cast<float>(k_Opaque));
	const auto turn = static_cast<float>(k_Opaque - alpha) * k_RingTurn;
	const auto inner = symbol < k_InnerCount;
	const auto count = inner ? k_InnerCount : k_SymbolCount - k_InnerCount;
	const auto index = inner ? symbol : symbol - k_InnerCount;
	const auto radius = static_cast<float>(halfSize + (inner ? step : step * 3));
	const auto angle = (static_cast<float>(index) * k_TwoPi / static_cast<float>(count)) + (inner ? turn : -turn);
	const auto centre = glm::vec2(rect.Centre()) + glm::vec2(std::sin(angle), -std::cos(angle)) * radius;
	return {glm::floor(centre), static_cast<float>((step * alpha) >> 8)};
}

DialogRect SymbolPicture::GetRingRect(int symbol) const
{
	const auto [centre, half] = GetRingSymbol(symbol, 1.0f);
	return {.min = glm::ivec2(centre - half), .max = glm::ivec2(centre + half)};
}

std::optional<int> SymbolPicture::RingSymbolAt(glm::ivec2 point) const
{
	if (static_cast<int>(GetRingOpening() * static_cast<float>(k_Opaque)) <= k_Pickable)
	{
		return std::nullopt;
	}
	for (int s = 0; s < k_SymbolCount; ++s)
	{
		// Within the circle around the symbol
		const auto [centre, half] = GetRingSymbol(s, GetRingOpening());
		const auto offset = glm::vec2(point) - centre;
		if (glm::dot(offset, offset) < half * half)
		{
			return s;
		}
	}
	return std::nullopt;
}

bool SymbolPicture::HitTest(glm::ivec2 point) const
{
	if (!visible)
	{
		return false;
	}
	if (rect.Contains(point))
	{
		return true;
	}
	// While the button is held the whole disc is the picture's
	const auto halfSize = rect.Height() / 2;
	const auto outer = static_cast<float>(halfSize + (static_cast<int>(static_cast<float>(halfSize) * 0.75f) * 4)) + k_DiscEdge;
	const auto offset = glm::vec2(point - rect.Centre());
	return _ringOpen && glm::dot(offset, offset) <= outer * outer;
}

void SymbolPicture::Draw(const DialogPainter& painter, bool hovered, bool focused, bool /*pressed*/) const
{
	if (!visible)
	{
		return;
	}
	const auto shadow = DialogPainter::k_ShadowColour;
	painter.DrawSymbol({.min = rect.min + 2, .max = rect.max + 2}, _symbol, shadow);
	painter.DrawSymbol(rect, _symbol, TextColour(hovered, focused));

	const auto opening = GetRingOpening();
	const auto alpha = static_cast<int>(opening * static_cast<float>(k_Opaque));
	if (alpha <= 5)
	{
		return;
	}

	// The disc: black at half the ring's opacity from the picture's edge to a step beyond the outer ring
	const auto centre = glm::vec2(rect.Centre());
	const auto halfSize = rect.Height() / 2;
	const auto step = static_cast<int>(static_cast<float>(halfSize) * 0.75f);
	const auto outer = static_cast<float>(halfSize + (step * 4));
	const auto inner = static_cast<float>(halfSize);
	// The disc is half as opaque as the symbols, an integer halving like the game's
	const int halfAlpha = alpha / 2;
	const auto disc = glm::vec4(0.0f, 0.0f, 0.0f, static_cast<float>(halfAlpha) / 255.0f);
	const auto clear = glm::vec4(0.0f);
	for (int i = 0; i < k_DiscSlices; ++i)
	{
		const auto a0 = static_cast<float>(i) * k_TwoPi / static_cast<float>(k_DiscSlices);
		const auto a1 = static_cast<float>(i + 1) * k_TwoPi / static_cast<float>(k_DiscSlices);
		const auto d0 = glm::vec2(std::cos(a0), std::sin(a0));
		const auto d1 = glm::vec2(std::cos(a1), std::sin(a1));
		const auto band = [&](float r0, float r1, glm::vec4 c0, glm::vec4 c1) {
			painter.DrawShape({centre + d0 * r0, centre + d1 * r0, centre + d1 * r1, centre + d0 * r1}, {c0, c0, c1, c1});
		};
		band(outer, inner, disc, disc);
		band(outer + k_DiscEdge, outer, clear, disc);
		band(inner, inner - k_DiscEdge, disc, clear);
	}

	// The symbols, growing and turning into place, the one under the pointer orange
	const auto saved = painter.GetAlpha();
	painter.SetAlpha(saved * static_cast<float>(alpha) / 256.0f);
	const auto under = RingSymbolAt(_pointer);
	for (int s = 0; s < k_SymbolCount; ++s)
	{
		const auto [symbolCentre, half] = GetRingSymbol(s, opening);
		const auto min = glm::ivec2(symbolCentre - half);
		const auto max = glm::ivec2(symbolCentre + half);
		painter.DrawSymbol({.min = min + 2, .max = max + 2}, s, shadow);
		painter.DrawSymbol({.min = min, .max = max}, s,
		                   under == s ? DialogPainter::k_HoverColour : DialogPainter::k_FocusColour);
	}
	painter.SetAlpha(saved);
}

void SymbolPicture::MouseDown(glm::ivec2 /*point*/)
{
	_ringOpen = true;
	_ring.SetDestinationWithSpeedAndTime(1.0f, 0.0f, k_RingOpenSeconds);
}

void SymbolPicture::Release()
{
	_ringOpen = false;
	_ring.SetDestinationWithSpeedAndTime(0.0f, 0.0f, k_RingCloseSeconds);
}

void SymbolPicture::Activate(glm::ivec2 point)
{
	// Releasing the mouse picks the symbol under the pointer
	if (const auto symbol = RingSymbolAt(point); _ringOpen && symbol)
	{
		_symbol = *symbol;
		if (onChange)
		{
			onChange(_symbol);
		}
	}
	Release();
	Control::Activate(point);
}
