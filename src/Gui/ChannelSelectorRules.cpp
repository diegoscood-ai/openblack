/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ChannelSelectorRules.h"

namespace openblack::gui
{

std::u16string channel_selector::Line(const online::LanGame& game, const LineTexts& texts)
{
	std::u16string line = game.name + u" (";
	for (const auto digit : std::to_string(game.players))
	{
		line += static_cast<char16_t>(digit);
	}
	line += u")";
	if (game.started)
	{
		line += texts.playing;
	}
	if (game.otherVersion)
	{
		line += texts.otherVersion;
	}
	if (game.hasPassword)
	{
		line += texts.needsPassword;
	}
	return line;
}

} // namespace openblack::gui
