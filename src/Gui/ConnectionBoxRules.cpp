/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ConnectionBoxRules.h"

namespace openblack::gui
{

std::vector<std::u16string> connection_box::Lines(bool hasNetworkAddress, std::u16string_view lanText)
{
	std::vector<std::u16string> lines;
	if (hasNetworkAddress)
	{
		lines.push_back(u"1." + std::u16string(lanText));
	}
	return lines;
}

} // namespace openblack::gui
