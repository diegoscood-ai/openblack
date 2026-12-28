/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "CreatureMindTables.h"

#include <cstring>

#include <algorithm>
#include <array>
#include <iterator>
#include <string_view>
#include <vector>

#include "Enums.h"
#include "InfoConstants.h"

using namespace openblack;
using namespace openblack::creature_mind_tables;

namespace
{
/// The tables mark unused slots of the action lists with 0 (no action) or with a number past the last action
constexpr uint32_t k_NoAction = 0;

constexpr std::array<float, 17> k_MiracleMultipliers {1.0f, 1.7f,  1.5f, 1.2f, 1.1f, 1.3f, 1.4f, 1.2f, 1.4f,
                                                      1.3f, 1.35f, 1.9f, 0.9f, 4.0f, 1.2f, 1.5f, 1.1f};

template <size_t N>
std::string Text(const std::array<char, N>& chars)
{
	return {chars.data(), strnlen(chars.data(), chars.size())};
}

/// A table row of 32-bit values read as its numbers
template <typename T, typename Row>
std::vector<T> Words(const Row& row)
{
	static_assert(sizeof(Row) % sizeof(T) == 0);
	std::vector<T> values(sizeof(Row) / sizeof(T));
	std::memcpy(values.data(), &row, sizeof(Row));
	return values;
}
} // namespace

std::vector<creature_tree::Attribute> creature_mind_tables::DesireAttributes(std::span<const uint32_t> row)
{
	constexpr size_t k_MostAttributes = 10;
	std::vector<creature_tree::Attribute> attributes;
	for (const auto attribute : row.first(std::min(row.size(), k_MostAttributes)))
	{
		if (attribute >= creature_tree::k_NoAttribute)
		{
			break;
		}
		attributes.push_back(static_cast<creature_tree::Attribute>(attribute));
	}
	return attributes;
}

namespace
{
/// The desires of the game's own desire table (built in its code) whose plan about a whole thing takes the action
/// before the part: impress, compassion and five more; every other desire takes the part first
constexpr std::array<uint32_t, 7> k_ActionBeforePart {0, 1, 16, 26, 31, 32, 37};
} // namespace

Tables creature_mind_tables::Build(const InfoConstants& info)
{
	Tables tables;
	for (const auto& row : info.creatureAction)
	{
		tables.actions.push_back({
		    .name = Text(row.name),
		    .desire = row.desire,
		    .desireMultiplier = row.desireMultiplier,
		    .alwaysApplies = row.alwaysApplies != 0,
		    .learningWindowSeconds = row.learningWindowSeconds,
		    .learnable = row.learnable != 0,
		    .eatWhenStroked = row.eatWhenStroked != 0,
		    .needsObjectToActOn = row.actsOnThing != 0,
		    .excludesCarriedObject = row.notOnWhatItHolds != 0,
		    .refreshesTargetsInSight = row.refreshesTargetsInSight != 0,
		    .shownDesire = row.shownDesire,
		    .creatureNicenessChange = row.creatureNicenessChange,
		    .startingOpinion = row.startingOpinion,
		    .skillsNeeded = row.skillsNeeded,
		    .miracleNeeded = row.magicType,
		    .fullRecovery = row.field0xf4 != 0,
		});
	}
	// the actions the game's own action table says use a thing, the one list of them (NeedsInstrument)
	for (uint32_t row = 0; row < tables.actions.size(); ++row)
	{
		tables.actions[row].needsObjectToUse = NeedsInstrument(row);
	}
	const auto actionCount = static_cast<uint32_t>(tables.actions.size());
	for (size_t d = 0; d < k_DesireCount; ++d)
	{
		// Compassion is always about a town it helps, which says what to do; its own row of the action table is never
		// planned, so it takes no actions from it. Its rules below are taken as every desire's
		if (d != static_cast<size_t>(creature_desires::Desire::Compassion))
		{
			for (const auto action : Words<uint32_t>(info.creatureDesireAction1.at(d)))
			{
				if (action != k_NoAction && action < actionCount &&
				    std::ranges::find(tables.desireActions.at(d), action) == tables.desireActions.at(d).end())
				{
					tables.desireActions.at(d).push_back(action);
				}
			}
		}
		const auto& initial = info.creatureInitialDesire.at(d);
		// The row's cap on the desire (2 for hunger and tiredness, 3 for healing), then the range its per-turn decay is
		// drawn from as the creature starts (0.9 to 1 in the game's data, mostly 0.999 to 1)
		tables.rules.at(d) = {
		    .initialMax = initial.field0x3c,
		    .decayMin = initial.field0x40,
		    .decayMax = initial.field0x44,
		    .initialWeight = initial.field0x68,
		    .learnsWeight = initial.field0x6c != 0,
		    .lessonDivisor = initial.field0x54,
		    .learnable = initial.field0x28 != 0,
		    .distanceWeight = initial.field0x58,
		    .searchesForGoal = initial.field0x20 != 0,
		    .approvesOrders = initial.field0x2c != 0,
		    .social = initial.field0x30 != 0,
		    .partBeforeAction = std::ranges::find(k_ActionBeforePart, static_cast<uint32_t>(d)) == k_ActionBeforePart.end(),
		};
		tables.bodyDesires.at(d) = initial.field0x34 != 0;
		tables.texts.at(d) = {
		    .desire = Text(initial.field0xb0),
		    .trying = Text(initial.field0x130),
		    .doing = Text(initial.field0x170),
		};
		const auto dependencies = Words<float>(info.creatureDesireDependency.at(d));
		for (size_t e = 0; e < k_DesireCount && e < dependencies.size(); ++e)
		{
			tables.dependencies.at(d).at(e) = dependencies[e];
		}
		const auto row = Words<uint32_t>(info.creatureDesireAttributeEntry.at(d));
		tables.attributes.at(d) = DesireAttributes(row);
	}
	// Each list of the town table runs up to its first empty slot
	for (size_t d = 0; d < tables.townActions.size(); ++d)
	{
		for (const auto action : Words<uint32_t>(info.creatureDesireAction2.at(d)))
		{
			if (action == k_NoAction || action >= actionCount)
			{
				break;
			}
			tables.townActions.at(d).push_back(action);
		}
	}
	for (const auto& entry : info.creatireActionKnownAboutEntry)
	{
		tables.skills.push_back({
		    .name = Text(entry.field0x0),
		    .watchSeconds = entry.field0x48,
		    .minPhase = entry.field0x50,
		});
	}
	for (const auto& entry : info.creatureMagicActionKnownAboutEntry)
	{
		tables.miracles.push_back({
		    .name = Text(entry.field0x0),
		    .timesToSee = entry.field0x44,
		    .minPhase = entry.field0x50,
		    .computerPlayersTeach = entry.field0x54 != 0,
		    .action = entry.field0x58,
		    .desire = entry.field0x40,
		});
	}
	for (const auto& entry : info.creatureMimic)
	{
		creature_watching::MimicRule rule {
		    .name = Text(entry.name),
		    .chance = entry.chance,
		    .needsLearningLeash = entry.needsLearningLeash != 0,
		    .noticeAction = entry.noticeAction,
		    .desire = entry.desire,
		    .stageSteps = entry.stageSteps,
		    .copiesDesire = entry.copiesDesire != 0,
		};
		for (const auto action : entry.copyActions)
		{
			if (action != k_NoAction && action < actionCount)
			{
				rule.copyActions.push_back(action);
			}
		}
		tables.mimics.push_back(std::move(rule));
	}
	return tables;
}

std::optional<uint32_t> creature_mind_tables::FindAction(const Tables& tables, std::string_view name)
{
	const auto found = std::ranges::find(tables.actions, name, &ActionInfo::name);
	if (found == tables.actions.end())
	{
		return std::nullopt;
	}
	return static_cast<uint32_t>(std::distance(tables.actions.begin(), found));
}

bool creature_mind_tables::KnowsWhatItNeeds(const ActionInfo& action, const creature_watching::Knowledge& knowledge)
{
	const auto knowsSkill = [&knowledge](uint32_t skill) {
		return skill == k_NoSkillNeeded ||
		       creature_watching::Knows(knowledge, static_cast<uint32_t>(CreatureActionLearningType::Normal), skill);
	};
	return std::ranges::all_of(action.skillsNeeded, knowsSkill) &&
	       (action.miracleNeeded == 0 ||
	        creature_watching::Knows(knowledge, static_cast<uint32_t>(CreatureActionLearningType::Magic),
	                                 action.miracleNeeded));
}

std::vector<float> creature_mind_tables::StartingOpinions(const Tables& tables)
{
	std::vector<float> opinions;
	opinions.reserve(tables.actions.size());
	std::ranges::transform(tables.actions, std::back_inserter(opinions), &ActionInfo::startingOpinion);
	return opinions;
}

float creature_mind_tables::MiracleMultiplier(size_t speciesRow)
{
	return k_MiracleMultipliers.at(std::min(speciesRow, k_MiracleMultipliers.size() - 1));
}

bool creature_mind_tables::NeedsInstrument(uint32_t action)
{
	// The game's own action rows that are done with something (StoneAndEat, Hurl, the storage pit gifts, BuildHome, the
	// throwing games, the one-off spells picked up, PlantTree, StartFire, the thefts, WaterTree and the rest)
	constexpr std::array<uint32_t, 37> k_WithInstrument {14,  15,  24,  28,  30,  31,  32,  33,  35,  36,  68,  69,  73,
	                                                     83,  135, 171, 232, 233, 234, 235, 241, 245, 247, 249, 252, 262,
	                                                     280, 281, 283, 285, 291, 303, 306, 307, 308, 326, 327};
	return std::ranges::binary_search(k_WithInstrument, action);
}

creature_mind_tables::TownAttitudeFamily creature_mind_tables::TownAttitudeFamilyOf(uint32_t action)
{
	// The game's own action rows a town fears (the hurls, stomps and kicks, the aggressive miracles, setting fire,
	// frightening villagers), respects (the gifts, building and repairing, putting out fires, the kind miracles, the
	// dances and games with villagers, watering) and judges by what was eaten; every other row is nothing to it
	constexpr std::array<uint32_t, 22> k_Fear {15,  18,  45,  46,  47,  95,  96,  97,  99,  100, 103,
	                                           105, 185, 186, 197, 228, 232, 236, 252, 263, 283, 296};
	constexpr std::array<uint32_t, 58> k_Respect {28,  29,  30,  31,  32,  33,  34,  35,  36,  37,  38,  39,  40,  41,  48,
	                                              49,  53,  54,  98,  101, 102, 104, 136, 137, 138, 182, 183, 184, 229, 230,
	                                              231, 233, 234, 235, 238, 239, 240, 241, 245, 246, 247, 248, 262, 285, 286,
	                                              287, 288, 293, 294, 295, 300, 302, 304, 305, 309, 325, 326, 327};
	constexpr std::array<uint32_t, 8> k_Eating {11, 12, 13, 14, 275, 276, 277, 278};
	if (std::ranges::binary_search(k_Fear, action))
	{
		return TownAttitudeFamily::Fear;
	}
	if (std::ranges::binary_search(k_Respect, action))
	{
		return TownAttitudeFamily::Respect;
	}
	return std::ranges::binary_search(k_Eating, action) ? TownAttitudeFamily::Eating : TownAttitudeFamily::None;
}
