/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "LaunchFrameShot.h"

#include <cstdlib>

#include <string>
#include <utility>

using namespace openblack;

std::optional<std::filesystem::path> launch_frame_shot::Due()
{
	static const auto k_Request = []() -> std::optional<std::pair<uint32_t, std::filesystem::path>> {
		const char* value = std::getenv("OPENBLACK_SCREENSHOT_AT_LAUNCH_FRAME");
		if (value == nullptr)
		{
			return std::nullopt;
		}
		const std::string text(value);
		const auto colon = text.find(':');
		if (colon == std::string::npos || colon == 0 || colon + 1 == text.size())
		{
			return std::nullopt;
		}
		char* end = nullptr;
		const auto frame = std::strtoul(text.c_str(), &end, 10);
		if (end != text.c_str() + colon)
		{
			return std::nullopt;
		}
		return std::make_pair(static_cast<uint32_t>(frame), std::filesystem::path(text.substr(colon + 1)));
	}();
	static uint32_t s_Frame = 0;
	const bool due = k_Request.has_value() && s_Frame == k_Request->first;
	++s_Frame;
	return due ? std::optional(k_Request->second) : std::nullopt;
}
