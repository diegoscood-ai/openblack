/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <utility>

namespace openblack
{

/// Runs a function as it goes out of scope (a guard for work that must happen however a function returns)
template <typename Function>
class ScopeExit
{
public:
	explicit ScopeExit(Function function)
	    : _function(std::move(function))
	{
	}
	ScopeExit(const ScopeExit&) = delete;
	ScopeExit& operator=(const ScopeExit&) = delete;
	ScopeExit(ScopeExit&&) = delete;
	ScopeExit& operator=(ScopeExit&&) = delete;
	~ScopeExit() { _function(); }

private:
	Function _function;
};

} // namespace openblack
