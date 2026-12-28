/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModSetHash.h"

#include <algorithm>
#include <array>
#include <string_view>

using namespace openblack;

namespace
{
constexpr uint64_t k_Offset = 0xcbf29ce484222325ULL;
constexpr uint64_t k_Prime = 0x100000001b3ULL;

void Fold(uint64_t& hash, std::span<const uint8_t> bytes)
{
	for (const auto byte : bytes)
	{
		hash ^= byte;
		hash *= k_Prime;
	}
}

void FoldText(uint64_t& hash, const std::string& text)
{
	Fold(hash, {reinterpret_cast<const uint8_t*>(text.data()), text.size()});
	// each text ends with a zero, so "ab"+"c" is not "a"+"bc"
	const std::array<uint8_t, 1> end = {0};
	Fold(hash, end);
}

void FoldNumber(uint64_t& hash, uint64_t number)
{
	std::array<uint8_t, 8> bytes {};
	for (size_t i = 0; i < bytes.size(); ++i)
	{
		bytes.at(i) = static_cast<uint8_t>(number >> (8 * i));
	}
	Fold(hash, bytes);
}
} // namespace

uint64_t mod_set::ContentHash(std::span<const uint8_t> bytes)
{
	uint64_t hash = k_Offset;
	Fold(hash, bytes);
	return hash;
}

std::string mod_set::RequiredIdOf(std::string_view entry)
{
	const auto first = entry.find_first_not_of(" \t");
	if (first == std::string_view::npos)
	{
		return {};
	}
	const auto rest = entry.substr(first);
	return std::string(rest.substr(0, rest.find_first_of(" \t<>=")));
}

uint64_t mod_set::Hash(std::span<const Member> members, const Sdk& sdk)
{
	// the shared mods, then every mod one of them requires, until none is added
	std::vector<const Member*> shared;
	for (const auto& member : members)
	{
		if (member.online == 0)
		{
			shared.push_back(&member);
		}
	}
	for (size_t i = 0; i < shared.size(); ++i)
	{
		for (const auto& id : shared[i]->required)
		{
			const auto required = std::ranges::find(members, id, &Member::id);
			if (required != members.end() && !std::ranges::contains(shared, &*required))
			{
				shared.push_back(&*required);
			}
		}
	}
	std::ranges::sort(shared, {}, [](const Member* member) { return member->id; });
	uint64_t hash = k_Offset;
	FoldNumber(hash, shared.size());
	if (shared.empty())
	{
		return hash;
	}
	FoldText(hash, sdk.version);
	FoldNumber(hash, static_cast<uint64_t>(static_cast<int64_t>(sdk.apiLevel)));
	for (const auto* member : shared)
	{
		FoldText(hash, member->id);
		FoldText(hash, member->version);
		std::vector<const File*> files;
		for (const auto& file : member->files)
		{
			files.push_back(&file);
		}
		std::ranges::sort(files, {}, [](const File* file) { return file->path; });
		FoldNumber(hash, files.size());
		for (const auto* file : files)
		{
			FoldText(hash, file->path);
			FoldNumber(hash, file->contents);
		}
	}
	return hash;
}

std::string mod_set::HexOf(uint64_t hash)
{
	constexpr std::string_view k_Digits = "0123456789abcdef";
	std::string hex(16, '0');
	for (size_t i = 0; i < hex.size(); ++i)
	{
		hex.at(15 - i) = k_Digits.at(static_cast<size_t>((hash >> (4 * i)) & 0xFU));
	}
	return hex;
}
