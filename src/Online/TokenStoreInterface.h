/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>

/// The store of the refresh token of the lobby, which keeps the player logged in between two runs of the game. Only
/// the store that keeps nothing is here: a store of the operating system, which writes the token encrypted for the
/// user, comes later
namespace openblack::online
{

class TokenStoreInterface
{
public:
	virtual ~TokenStoreInterface() = default;

	/// The token that the store keeps, if there is one that the store can decrypt
	[[nodiscard]] virtual std::optional<std::string> Load() = 0;
	/// Keeps the token in place of the token before it. False when the store cannot keep it.
	virtual bool Save(std::string_view token) = 0;
	/// Removes the token
	virtual void Clear() = 0;
};

/// A store that keeps nothing. The browser uses it, because the cookie holds the token. A desktop with no store of
/// the operating system uses it too: the player then logs in at each run of the game.
class NoTokenStore final: public TokenStoreInterface
{
public:
	[[nodiscard]] std::optional<std::string> Load() override { return std::nullopt; }
	bool Save(std::string_view /*token*/) override { return false; }
	void Clear() override {}
};

} // namespace openblack::online
