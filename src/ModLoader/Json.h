/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// A small JSON reader for the files of a mod's model packs (modular_catalog.json), in the mod loader library only
namespace mod_loader::json
{

struct Value
{
	enum class Kind
	{
		Null,
		Boolean,
		Number,
		Text,
		Array,
		Object,
	};
	Kind kind {Kind::Null};
	bool boolean {false};
	double number {0.0};
	std::string text;
	std::vector<Value> items;
	/// an object's members, in the file's order
	std::vector<std::pair<std::string, Value>> members;

	/// An object's member by its name; null for none or for a value that is no object
	[[nodiscard]] const Value* Member(std::string_view name) const;
	/// A text value's text, or the fallback for any other
	[[nodiscard]] std::string_view TextOr(std::string_view fallback) const;
};

/// A JSON text read whole (RFC 8259: objects, arrays, texts with their escapes, \u ones as UTF-8, numbers, true, false,
/// null), nested at most 64 deep; nothing, with the reason in `error`, when it is not one
[[nodiscard]] std::optional<Value> Parse(std::string_view text, std::string& error);

} // namespace mod_loader::json
