/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "FindGameBox.h"

#include <algorithm>
#include <string_view>

#include "Controls.h"
#include "TextDatabase.h"

using namespace openblack::gui;

namespace
{
constexpr float k_FadeInSeconds = 0.5f;
constexpr float k_FadeOutSeconds = 0.2f;
/// The band under the title: light grey at half the opacity of the box
constexpr glm::vec4 k_BandColour {224.0f / 255.0f, 224.0f / 255.0f, 224.0f / 255.0f, 0.5f};
/// The box dims to a quarter under the message
constexpr float k_DimUnderMessage = 0.75f;

constexpr std::string_view k_TitleText = "HELP_TEXT_DIALOG_ADDITION_56";
constexpr std::string_view k_BackText = "HELP_TEXT_DIALOG_BACK";
constexpr std::string_view k_NextText = "HELP_TEXT_DIALOG_ADDITION_96";
constexpr std::string_view k_LanText = "HELP_TEXT_DIALOG_ADDITION_105";
constexpr std::string_view k_InternetText = "HELP_TEXT_DIALOG_ADDITION_104";
constexpr std::string_view k_NoInternetText = "HELP_TEXT_DIALOG_ADDITION_125";
constexpr std::string_view k_OkText = "HELP_TEXT_REQUESTER_BOXES_04";
} // namespace

FindGameBox::FindGameBox(const TextDatabase& texts, const GameFont& font)
    : _message(std::make_unique<Dialog>())
{
	using Look = BigButton::Look;
	using LabelSide = BigButton::LabelSide;
	auto& back = _dialog.Add<BigButton>(font, k_BackPosition, k_ArrowSize, std::u16string(texts.Get(k_BackText)),
	                                    LabelSide::Right, Look::LeftArrow);
	back.onClick = [this] {
		_answer = Choice::Back;
		Hide();
	};
	auto& next = _dialog.Add<BigButton>(font, k_NextPosition, k_ArrowSize, std::u16string(texts.Get(k_NextText)),
	                                    LabelSide::Left, Look::RightArrow);
	next.onClick = [this] {
		if (_localNetwork)
		{
			_answer = Choice::LocalNetwork;
			Hide();
			return;
		}
		// The internet's lobby is gone: the message of no internet connection, which OK takes away
		_messageShown = true;
		_message->Reset();
		_messageFade.SetPosition(0.0f);
		_messageFade.SetDestinationWithSpeedAndTime(1.0f, 0.0f, k_FadeInSeconds);
	};
	_dialog.Add<StaticText>(k_Title, std::u16string(texts.Get(k_TitleText)), StaticText::Layout::Centre);
	_lan =
	    &_dialog.Add<CheckBox>(font, k_LanPosition, k_ArrowSize, std::u16string(texts.Get(k_LanText)), LabelSide::Right, true);
	_lan->SetLabelSize(DialogPainter::k_BigTextSize);
	_lan->onChange = [this](bool /*checked*/) { Tick(true); };
	_internet = &_dialog.Add<CheckBox>(font, k_InternetPosition, k_ArrowSize, std::u16string(texts.Get(k_InternetText)),
	                                   LabelSide::Right, false);
	_internet->SetLabelSize(DialogPainter::k_BigTextSize);
	_internet->onChange = [this](bool /*checked*/) { Tick(false); };

	auto& text =
	    _message->Add<StaticText>(k_MessageText, std::u16string(texts.Get(k_NoInternetText)), StaticText::Layout::Wrapped);
	text.messageBox = true;
	_message->Add<Button>(k_MessageOk, std::u16string(texts.Get(k_OkText)), DialogPainter::k_MidTextSize).onClick = [this] {
		_messageShown = false;
		_dialog.Reset();
	};
}

FindGameBox::~FindGameBox() = default;

void FindGameBox::Tick(bool localNetwork)
{
	// A click ticks the box clicked and clears the other, a click on the ticked one too
	_localNetwork = localNetwork;
	_lan->SetChecked(localNetwork);
	_internet->SetChecked(!localNetwork);
}

void FindGameBox::Show()
{
	Tick(_localNetwork);
	_answer = Choice::None;
	_messageShown = false;
	_active = true;
	_dialog.Reset();
	_fade.SetPosition(0.0f);
	_fade.SetDestinationWithSpeedAndTime(1.0f, 0.0f, k_FadeInSeconds);
}

void FindGameBox::PutAway()
{
	if (_active)
	{
		Hide();
	}
}

void FindGameBox::Hide()
{
	_active = false;
	_messageShown = false;
	_dialog.Reset();
	_fade.SetDestinationWithSpeedAndTime(0.0f, 0.0f, k_FadeOutSeconds);
}

void FindGameBox::MouseMove(glm::ivec2 point)
{
	if (_active)
	{
		Current().MouseMove(point);
	}
}

void FindGameBox::MouseDown(glm::ivec2 point)
{
	if (_active)
	{
		Current().MouseDown(point);
	}
}

bool FindGameBox::MouseUp(glm::ivec2 point)
{
	return _active && Current().MouseUp(point);
}

void FindGameBox::KeyDown(int key)
{
	if (_active)
	{
		Current().KeyDown(key);
	}
}

void FindGameBox::Update(float deltaSeconds)
{
	_fade.Update(deltaSeconds);
	_messageFade.Update(deltaSeconds);
	if (_active)
	{
		Current().Update(deltaSeconds);
	}
}

void FindGameBox::Draw(const DialogPainter& painter) const
{
	if (!IsVisible())
	{
		return;
	}
	const auto alpha = std::clamp(_fade.GetValue(), 0.0f, 1.0f);
	const auto message = _messageShown ? std::clamp(_messageFade.GetValue(), 0.0f, 1.0f) : 0.0f;
	const auto behind = std::clamp(alpha - (message * k_DimUnderMessage), 0.0f, 1.0f);
	painter.SetAlpha(behind);
	const auto& band = k_Title;
	painter.DrawShape(
	    {glm::vec2(band.min), glm::vec2(band.max.x, band.min.y), glm::vec2(band.max), glm::vec2(band.min.x, band.max.y)},
	    {k_BandColour, k_BandColour, k_BandColour, k_BandColour});
	painter.DrawBackground(k_Box, glm::vec3(1.0f), false, DialogPainter::Edges::All);
	painter.SetAlpha(behind);
	_dialog.Draw(painter, _active && !_messageShown);
	if (_messageShown)
	{
		painter.SetAlpha(message);
		painter.DrawBackground(k_MessageBox, glm::vec3(1.0f), true, DialogPainter::Edges::All);
		_message->Draw(painter, _active);
	}
	painter.SetAlpha(1.0f);
}
