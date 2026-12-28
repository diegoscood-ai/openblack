/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "WinConditions.h"

#include <cctype>

#include <algorithm>
#include <limits>
#include <ranges>

namespace openblack::ecs::win_conditions
{
namespace
{
constexpr std::string_view k_MapKey = "FORMAP";
/// The map's name starts this far after FORMAP: the word and the character after it
constexpr size_t k_MapNameOffset = k_MapKey.size() + 1;

std::optional<Type> TypeOfName(std::string_view name)
{
	const auto found = std::ranges::find(k_TemplateNames, name);
	if (found == k_TemplateNames.end())
	{
		return std::nullopt;
	}
	return static_cast<Type>(std::distance(k_TemplateNames.begin(), found));
}

/// Reads whole numbers one after another as a text stream does: white space first, then a sign and digits. At the end
/// of the text nothing is read and the value stays; a word that is no number reads as 0 and stops the reading
class NumberReader
{
public:
	explicit NumberReader(std::string_view text)
	    : _text(text)
	{
	}

	void Read(int32_t& value)
	{
		if (_failed)
		{
			return;
		}
		while (_at < _text.size() && std::isspace(static_cast<unsigned char>(_text[_at])) != 0)
		{
			++_at;
		}
		if (_at == _text.size())
		{
			_failed = true;
			return;
		}
		bool negative = false;
		if (_text[_at] == '-' || _text[_at] == '+')
		{
			negative = _text[_at] == '-';
			++_at;
		}
		int64_t number = 0;
		size_t digits = 0;
		bool tooLarge = false;
		while (_at < _text.size() && std::isdigit(static_cast<unsigned char>(_text[_at])) != 0)
		{
			number = number * 10 + (_text[_at] - '0');
			if (number > static_cast<int64_t>(std::numeric_limits<int32_t>::max()) + 1)
			{
				tooLarge = true;
				number = static_cast<int64_t>(std::numeric_limits<int32_t>::max()) + 1;
			}
			++_at;
			++digits;
		}
		if (digits == 0)
		{
			value = 0;
			_failed = true;
			return;
		}
		number = negative ? -number : number;
		if (tooLarge || number > std::numeric_limits<int32_t>::max() || number < std::numeric_limits<int32_t>::min())
		{
			value = number < 0 ? std::numeric_limits<int32_t>::min() : std::numeric_limits<int32_t>::max();
			_failed = true;
			return;
		}
		value = static_cast<int32_t>(number);
	}

private:
	std::string_view _text;
	size_t _at {0};
	bool _failed {false};
};
/// A count over its target, the exact quotient of the two whole numbers rounded once to a float. A double holds both
/// numbers and rounds their quotient finely enough that the second rounding to a float gives the float nearest the
/// exact quotient
float Quotient(int32_t current, int32_t target)
{
	return static_cast<float>(static_cast<double>(current) / static_cast<double>(target));
}
} // namespace

void Condition::Add(int32_t amount) noexcept
{
	current += amount;
	if (current >= target)
	{
		completed = true;
	}
}

void Condition::Set(int32_t value) noexcept
{
	current = value;
	if (value >= target)
	{
		completed = true;
	}
}

std::pair<std::optional<Type>, Settings> ParseConditionLine(std::string_view line)
{
	// With no colon the whole line is the name, and the numbers are read from the whole line too
	const auto colon = line.find(':');
	const auto name = line.substr(0, colon);
	const auto numbers = colon == std::string_view::npos ? line : line.substr(colon + 1);
	Settings settings {.target = 0, .least = 0, .most = 0, .leftStep = 0, .rightStep = -1};
	NumberReader reader(numbers);
	reader.Read(settings.target);
	reader.Read(settings.least);
	reader.Read(settings.most);
	reader.Read(settings.leftStep);
	reader.Read(settings.rightStep);
	return {TypeOfName(name), settings};
}

std::vector<MapTemplate> ParseTemplate(std::string_view text)
{
	std::vector<MapTemplate> templates;
	std::optional<MapTemplate> current;
	size_t start = 0;
	while (start <= text.size())
	{
		auto end = text.find('\n', start);
		if (end == std::string_view::npos)
		{
			end = text.size();
		}
		auto line = text.substr(start, end - start);
		// The game reads the file as text, so a line ends before its carriage return
		if (!line.empty() && line.back() == '\r')
		{
			line.remove_suffix(1);
		}
		start = end + 1;
		if (line.find("//") != std::string_view::npos)
		{
			continue;
		}
		if (const auto pos = line.find(k_MapKey); pos != std::string_view::npos)
		{
			if (current.has_value())
			{
				templates.push_back(std::move(*current));
			}
			current = MapTemplate {};
			if (pos + k_MapNameOffset <= line.size())
			{
				current->mapName = std::string(line.substr(pos + k_MapNameOffset));
			}
		}
		if (const auto pos = line.find("WC_"); pos != std::string_view::npos && current.has_value())
		{
			// The first line of a condition in a block is the one kept
			current->conditions.insert(ParseConditionLine(line.substr(pos)));
		}
	}
	if (current.has_value())
	{
		templates.push_back(std::move(*current));
	}
	return templates;
}

Limits DefaultLimits() noexcept
{
	Limits limits;
	limits.least.fill(k_DefaultMinTarget);
	limits.most.fill(k_DefaultMaxTarget);
	return limits;
}

Limits LimitsForMap(std::span<const MapTemplate> templates, std::string_view mapFileName, Limits limits)
{
	for (const auto& block : templates)
	{
		if (block.mapName.find(mapFileName) == std::string::npos)
		{
			continue;
		}
		for (size_t i = 0; i < k_TypeCount; ++i)
		{
			const auto found = block.conditions.find(static_cast<Type>(i));
			if (found == block.conditions.end())
			{
				continue;
			}
			limits.most[i] = found->second.most;
			limits.least[i] = found->second.least;
			limits.targets[i] = found->second.target;
			limits.leftSteps[i] = found->second.leftStep;
			limits.rightSteps[i] = found->second.rightStep;
		}
	}
	return limits;
}

int32_t AdjustTarget(int32_t target, int32_t step, int32_t least, int32_t most) noexcept
{
	const auto moved = static_cast<int64_t>(target) + step;
	return moved <= most && moved >= least ? static_cast<int32_t>(moved) : target;
}

uint32_t AdjustTimeLimit(uint32_t minutes, int32_t step) noexcept
{
	const auto moved = static_cast<int64_t>(minutes) + step;
	return moved >= k_LeastTimeLimitMinutes && moved <= k_MostTimeLimitMinutes ? static_cast<uint32_t>(moved) : minutes;
}

TurnResult CheckTurn(std::span<const Standing> standings, size_t myConditionCount, uint32_t turn, uint32_t timeLimitTurn,
                     bool skirmish)
{
	TurnResult result;
	const bool timeUp = timeLimitTurn == turn;
	result.ran = myConditionCount != 0 || (timeUp && !skirmish);
	if (!result.ran)
	{
		result.checkLosers = true;
		return result;
	}
	const float weight = myConditionCount != 0 ? 1.0f / static_cast<float>(myConditionCount) : 0.0f;
	result.scores.assign(standings.size(), 0.0f);
	for (size_t i = 0; i < standings.size(); ++i)
	{
		const auto& standing = standings[i];
		if (!standing.counts)
		{
			continue;
		}
		bool allComplete = true;
		float score = 0.0f;
		if (!standing.hasCitadel && !standing.hasLost)
		{
			result.checkLosers = true;
		}
		for (const auto& [type, condition] : standing.conditions)
		{
			if (!condition.completed)
			{
				allComplete = false;
			}
			// The game divides the two whole numbers as they are and rounds the quotient to a float once (the game's
			// floating point rounds each operation to a float); then the weight, then the score, each rounded to a float
			const float part = condition.completed ? 1.0f : Quotient(condition.current, condition.target);
			score += part * weight;
		}
		if (allComplete)
		{
			result.gameOver = true;
			score = 1.0f;
		}
		result.scores[i] = score;
	}
	if (!result.gameOver && !timeUp)
	{
		return result;
	}
	result.gameOver = true;
	// From the best down: each round takes the highest score of the players not ranked yet, a tie going to the larger
	// share of the influence; a player that lost before is never ranked
	std::vector<bool> ranked(standings.size());
	for (size_t i = 0; i < standings.size(); ++i)
	{
		ranked[i] = standings[i].hasLost;
	}
	for (size_t round = 0; round < standings.size(); ++round)
	{
		std::optional<size_t> best;
		float bestScore = -1.0f;
		for (size_t i = 0; i < standings.size(); ++i)
		{
			if (ranked[i])
			{
				continue;
			}
			if (result.scores[i] > bestScore)
			{
				bestScore = result.scores[i];
				best = i;
			}
			else if (result.scores[i] == bestScore && best.has_value() &&
			         standings[i].relativeInfluence > standings[*best].relativeInfluence)
			{
				bestScore = result.scores[i];
				best = i;
			}
		}
		if (!best.has_value())
		{
			break;
		}
		ranked[*best] = true;
		result.ranking.push_back(standings[*best].player);
	}
	return result;
}

void GiveConditions(Conditions& conditions, std::span<const std::pair<Type, int32_t>> picks)
{
	for (const auto& [type, target] : picks)
	{
		conditions.at(static_cast<size_t>(type)) = Condition {.type = type, .current = 0, .target = target, .completed = false};
	}
}

void AddToCondition(Conditions& conditions, Type type, int32_t amount)
{
	if (auto& each = conditions.at(static_cast<size_t>(type)); each.has_value())
	{
		each->Add(amount);
	}
}

void SetCondition(Conditions& conditions, Type type, int32_t value)
{
	if (auto& each = conditions.at(static_cast<size_t>(type)); each.has_value())
	{
		each->Set(value);
	}
}

bool HasCondition(const Conditions& conditions, Type type)
{
	return conditions.at(static_cast<size_t>(type)).has_value();
}

} // namespace openblack::ecs::win_conditions
