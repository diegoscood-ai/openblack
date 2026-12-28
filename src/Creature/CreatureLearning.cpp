/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "CreatureLearning.h"

#include <cmath>

#include <algorithm>
#include <limits>

#include <fmt/format.h>

#include "Creature/CreatureAttention.h"

using namespace openblack;
using namespace openblack::creature_learning;

namespace
{
constexpr size_t k_LikesLevels = 11;
constexpr std::array<std::string_view, k_LikesLevels> k_LikesWords {
    "extremely", "very much", "a lot",  "quite a lot", "fairly",     "moderately",
    "a little",  "not much",  "hardly", "barely",      "not at all",
};
} // namespace

float creature_learning::LessonFactor(float divisor, float feedback)
{
	return (1.0f / std::max(divisor, std::numeric_limits<float>::epsilon()) - 1.0f) * feedback + 1.0f;
}

void creature_learning::LearnDesireLesson(creature_desires::Desires& desires, Desire desire, std::optional<size_t> source,
                                          float feedback, const AllDesireRules& rules, const Dependencies& dependencies)
{
	const auto index = static_cast<size_t>(desire);
	const auto& rule = rules.at(index);
	auto& state = desires[desire];
	const auto factor = LessonFactor(rule.lessonDivisor, feedback);
	if (factor <= 0.0f)
	{
		return;
	}
	state.increaseSeconds = std::clamp(state.increaseSeconds * factor, k_MinIncreaseSeconds, k_MaxIncreaseSeconds);
	if (source.has_value() && *source < state.sources.size())
	{
		auto& driver = state.sources.at(*source);
		driver.threshold = std::clamp(driver.threshold - k_ThresholdStep * feedback, k_MinThreshold, k_MaxThreshold);
	}
	const auto lowest = std::max(rule.initialMax - k_MaxStep, 0.0f);
	const auto highest = std::min(rule.initialMax + k_MaxStep, k_MaxMax);
	state.max = std::clamp(state.max + k_MaxStep * feedback, std::min(lowest, highest), highest);
	if (rule.learnsWeight)
	{
		state.weight = std::clamp(state.weight + rule.initialWeight / 3.0f * feedback, k_MinWeight, k_MaxWeight);
	}
	state.decay = std::clamp(state.decay + k_DecayStep * feedback, std::min(rule.decayMin, rule.decayMax),
	                         std::max(rule.decayMin, rule.decayMax));
	// The desires that go with it grow faster with it, the opposed ones slower
	for (size_t other = 0; other < k_DesireCount; ++other)
	{
		const auto dependency = dependencies.at(index).at(other);
		auto& otherState = desires.desires.at(other);
		if (other == index || dependency == 0.0f)
		{
			continue;
		}
		const auto changed = dependency > 0.0f ? otherState.increaseSeconds * factor : otherState.increaseSeconds / factor;
		otherState.increaseSeconds = std::clamp(changed, k_MinIncreaseSeconds, k_MaxIncreaseSeconds);
	}
}

float creature_learning::OpinionAfter(float opinion, float feedback)
{
	return std::clamp(opinion + k_OpinionRate * (feedback - opinion), -1.0f, 1.0f);
}

float creature_learning::Strengthened(float feedback)
{
	if (feedback == 0.0f)
	{
		return 0.0f;
	}
	return std::copysign(std::max(std::abs(feedback), k_MinFeedback), feedback);
}

std::vector<std::pair<Desire, float>> creature_learning::Spread(Desire desire, float feedback, const Dependencies& dependencies)
{
	std::vector<std::pair<Desire, float>> spread {{desire, feedback}};
	const auto index = static_cast<size_t>(desire);
	for (size_t other = 0; other < k_DesireCount; ++other)
	{
		const auto dependency = dependencies.at(index).at(other);
		if (other != index && dependency != 0.0f)
		{
			spread.emplace_back(static_cast<Desire>(other), dependency * feedback);
		}
	}
	return spread;
}

float creature_learning::LearningPriority(const Context& context)
{
	if (!context.learnable)
	{
		return 0.0f;
	}
	if (context.running)
	{
		return 1.0f;
	}
	if (!context.seen)
	{
		return 0.0f;
	}
	const auto seconds = static_cast<float>(WholeSecondsSince(context));
	if (context.windowSeconds > 0.0f && seconds < context.windowSeconds)
	{
		return 1.0f - seconds / context.windowSeconds;
	}
	return 0.0f;
}

uint32_t creature_learning::WholeSecondsSince(const Context& context)
{
	return context.turnsSince / k_ContextTurnsPerSecond;
}

bool creature_learning::PlanIsValid(const Context& context, bool searchesForGoal, bool needsInstrument)
{
	// A plan that names nothing was done to the creature itself, which it always knows: it has a thing done to
	const bool forWhat = !searchesForGoal || context.desire != Desire::Compassion || context.about.has_value();
	return context.action != 0 && forWhat && (!needsInstrument || context.used.has_value());
}

bool creature_learning::OnItself(const Context& context, uint32_t self)
{
	return !context.object.has_value() || *context.object == self;
}

Context::Taught creature_learning::ThingLessons(const Context& context, uint32_t self, float feedback)
{
	Context::Taught taught;
	if (context.aboutBelief.has_value())
	{
		taught.goal = feedback;
	}
	if (context.belief.has_value() && !OnItself(context, self))
	{
		taught.actOn = context.desire == Desire::Poo ? std::clamp(feedback, -k_PooActOnFeedback, k_PooActOnFeedback) : feedback;
	}
	return taught;
}

std::optional<uint32_t> creature_learning::PlanActivity(std::optional<uint32_t> about, bool searchesForGoal,
                                                        std::optional<uint32_t> object)
{
	if (about.has_value())
	{
		return about;
	}
	return searchesForGoal ? object : std::nullopt;
}

std::optional<size_t> creature_learning::BestContext(std::span<const Context> contexts)
{
	// From the newest to the oldest, so that of equals the newest is credited
	std::optional<size_t> best;
	float bestPriority = 0.0f;
	for (size_t i = contexts.size(); i > 0; --i)
	{
		const auto priority = LearningPriority(contexts[i - 1]);
		if (priority > bestPriority)
		{
			best = i - 1;
			bestPriority = priority;
		}
	}
	return best;
}

const creature_learning::Context* creature_learning::Newest(std::span<const Context> contexts)
{
	return contexts.empty() ? nullptr : &contexts.back();
}

bool creature_learning::StrokeTeachesEating(float feedback, uint32_t developmentPhase, bool newestAllowsEating)
{
	return feedback > 0.0f && developmentPhase > 0 && newestAllowsEating;
}

std::vector<std::pair<Desire, float>> creature_learning::EatWhatItHoldsLessons(const Dependencies& dependencies)
{
	return Spread(Desire::Hunger, k_EatWhatItHoldsFeedback, dependencies);
}

bool creature_learning::StrokeForgivesRunningAway(float feedback, const Context* newest)
{
	return feedback > 0.0f && newest != nullptr && newest->desire == Desire::RunAwayFromPlayer;
}

void creature_learning::ForgiveRunningAway(creature_desires::Source& source)
{
	source.value = 0.0f;
	source.threshold += k_RunAwayThresholdStep;
}

creature_learning::FeedbackPath creature_learning::PathOf(bool somethingWorthCrediting, bool actionKnown,
                                                          uint32_t developmentPhase, uint32_t lessonPhase)
{
	if (!somethingWorthCrediting)
	{
		return FeedbackPath::Nothing;
	}
	return !actionKnown || developmentPhase < lessonPhase ? FeedbackPath::Plain : FeedbackPath::Lessons;
}

creature_learning::PlainFeedback creature_learning::PlainOf(float feedback)
{
	static constexpr std::array k_Stroked {creature_desires::sources::k_PlayFromWatchingPlayer,
	                                       creature_desires::sources::k_ManifestState,
	                                       creature_desires::sources::k_CompassionFromWatchingPlayer};
	static constexpr std::array k_Slapped {creature_desires::sources::k_AngerFromDamage,
	                                       creature_desires::sources::k_FearFromDamage};
	return {.sources = feedback > 0.0f ? std::span<const uint32_t>(k_Stroked) : std::span<const uint32_t>(k_Slapped),
	        .amount = 0.5f * std::abs(Strengthened(feedback))};
}

std::optional<creature_learning::Context> creature_learning::Remember(std::vector<Context>& contexts, Context context)
{
	// An action that never finished is forgotten for the new one
	if (!contexts.empty() && contexts.back().running)
	{
		contexts.back() = std::move(context);
		return std::nullopt;
	}
	// With as many as it keeps, the oldest is forgotten to make room
	std::optional<Context> forgotten;
	if (contexts.size() >= k_MaxContexts)
	{
		forgotten = std::move(contexts.front());
		contexts.erase(contexts.begin(), contexts.begin() + static_cast<std::ptrdiff_t>(contexts.size() - k_MaxContexts + 1));
	}
	contexts.push_back(std::move(context));
	return forgotten;
}

std::optional<float> creature_learning::ForgottenOrderApproval(const Context& forgotten, const DesireRules& rules,
                                                               float approval)
{
	if (!forgotten.ordered || !rules.approvesOrders)
	{
		return std::nullopt;
	}
	return approval;
}

void creature_learning::Finished(std::vector<Context>& contexts, bool seen)
{
	if (contexts.empty() || !contexts.back().running)
	{
		return;
	}
	auto& newest = contexts.back();
	newest.running = false;
	newest.turnsSince = 0;
	newest.seen = newest.seen || seen;
}

void creature_learning::ShownToPlayer(std::vector<Context>& contexts)
{
	if (!contexts.empty())
	{
		contexts.back().seen = true;
	}
}

void creature_learning::ToldWhileDoing(std::vector<Context>& contexts)
{
	if (!contexts.empty() && contexts.back().running)
	{
		contexts.back().told = true;
	}
}

void creature_learning::SeenAtAStepsEnd(std::vector<Context>& contexts)
{
	if (!contexts.empty() && contexts.back().running)
	{
		contexts.back().seen = true;
	}
}

bool creature_learning::LooksAt(glm::vec3 eye, glm::vec3 focus, glm::vec3 point)
{
	return creature_attention::IsLookingAt(eye, focus, point);
}

void creature_learning::Age(std::vector<Context>& contexts, uint32_t turns)
{
	for (auto& context : contexts)
	{
		if (!context.running)
		{
			context.turnsSince += turns;
		}
	}
}

void creature_learning::SuppressOpposed(creature_desires::Desires& desires, Desire desire, const Dependencies& dependencies,
                                        float turnsPerSecond)
{
	const auto index = static_cast<size_t>(desire);
	for (size_t other = 0; other < k_DesireCount; ++other)
	{
		const auto dependency = dependencies.at(index).at(other);
		// The desire decided on is held back too when it opposes itself
		if (dependency < 0.0f)
		{
			creature_desires::Suppress(desires, static_cast<Desire>(other), -dependency * k_OpposedSuppressSeconds,
			                           turnsPerSecond);
		}
	}
}

bool creature_learning::RemembersPlan(const creature_desires::DesireState& desire)
{
	return PlanSource(desire).has_value();
}

std::optional<uint32_t> creature_learning::PlanSource(const creature_desires::DesireState& desire)
{
	// The source that has driven the desire most, of those that have driven it at all, the first of the most; else none
	uint32_t type = k_NoTellingSource;
	float most = 0.0f;
	for (const auto& source : desire.sources)
	{
		if (source.drive > most)
		{
			type = source.type;
			most = source.drive;
		}
	}
	// When that says nothing of why, the desire's first source has its say
	if (type > k_LastTellingSource && !desire.sources.empty())
	{
		type = desire.sources.front().type;
	}
	return type <= k_LastTellingSource ? std::optional(type) : std::nullopt;
}

bool creature_learning::CountCompletion(creature_desires::DesireState& desire)
{
	++desire.completions;
	// Whole times only: the weight is cut down to a whole number
	if (desire.completions >= static_cast<uint32_t>(static_cast<int32_t>(desire.weight)))
	{
		desire.completions = 0;
		return true;
	}
	return false;
}

void creature_learning::ClearSourcesAfterSatisfying(creature_desires::DesireState& desire)
{
	for (auto& source : desire.sources)
	{
		if (source.spentWhenSatisfied)
		{
			source.value = 0.0f;
		}
	}
}

void creature_learning::AfterAction(creature_desires::Desires& desires, Desire desire, float multiplier, float floor)
{
	auto& state = desires[desire];
	if (!desires.IsActivated(desire))
	{
		return;
	}
	const float value = state.value * multiplier;
	// The floor is tested first, and takes a value that compares with nothing
	if (!(value >= floor))
	{
		state.value = floor;
	}
	else if (value > state.max)
	{
		state.value = state.max;
	}
	else
	{
		state.value = value;
	}
}

bool creature_learning::AfterCompletion(creature_desires::Desires& desires, Desire planDesire, float floor,
                                        float turnsPerSecond)
{
	switch (planDesire)
	{
	case Desire::Poo:
		creature_desires::Suppress(desires, Desire::Poo, k_PooHeldDownSeconds, turnsPerSecond);
		break;
	case Desire::Tiredness:
		MakeLeastDominant(desires, Desire::Tiredness, k_LeastDominantFactor, floor);
		break;
	case Desire::IdleWithPlayer:
		creature_desires::Suppress(desires, Desire::IdleWithPlayer, k_IdleWithPlayerHeldDownSeconds, turnsPerSecond);
		break;
	case Desire::RestoreHealth:
		return true;
	case Desire::AttractAttention:
		creature_desires::Suppress(desires, Desire::AttractAttention, k_AttractAttentionHeldDownSeconds, turnsPerSecond);
		break;
	case Desire::GetWarmer:
	case Desire::GetColder:
		creature_desires::Suppress(desires, planDesire, k_TemperatureHeldDownSeconds, turnsPerSecond);
		break;
	default:
		break;
	}
	return false;
}

CompletionResult creature_learning::CompletePlan(creature_desires::Desires& desires, const Completion& completion,
                                                 float turnsPerSecond)
{
	if (completion.commanded)
	{
		return {};
	}
	CompletionResult result;
	result.satisfied = CountCompletion(desires[completion.planDesire]);
	if (result.satisfied)
	{
		ClearSourcesAfterSatisfying(desires[completion.planDesire]);
		if (completion.actionDesire.has_value() && (completion.alwaysApplies || desires.achieved))
		{
			AfterAction(desires, *completion.actionDesire, completion.multiplier, completion.floor);
		}
	}
	result.restoreLife = AfterCompletion(desires, completion.planDesire, completion.floor, turnsPerSecond);
	result.fullRecovery = completion.fullRecovery;
	return result;
}

void creature_learning::MakeLeastDominant(creature_desires::Desires& desires, Desire desire, float factor, float floor)
{
	// The weakest active desire below 2, itself included, the first one found of equals; the first desire when none
	// is. A value that compares with nothing counts as weaker.
	constexpr float k_WeakestBelow = 2.0f;
	size_t weakest = 0;
	float lowest = k_WeakestBelow;
	for (size_t i = 0; i < k_DesireCount; ++i)
	{
		const auto& state = desires.desires.at(i);
		if (desires.IsActivated(i) && !(state.value >= lowest))
		{
			lowest = state.value;
			weakest = i;
		}
	}
	auto& state = desires[desire];
	const float value = desires.desires.at(weakest).value / factor;
	// No less than the floor (nor a value that compares with nothing), and no more than its maximum
	if (!(value >= floor))
	{
		state.value = floor;
	}
	else if (value > state.max)
	{
		state.value = state.max;
	}
	else
	{
		state.value = value;
	}
}

void creature_learning::MakeFullyDominant(creature_desires::Desires& desires, Desire desire)
{
	float strongest = 0.0f;
	for (size_t i = 0; i < k_DesireCount; ++i)
	{
		const auto& other = desires.desires.at(i);
		if (i != static_cast<size_t>(desire) && desires.IsActivated(i))
		{
			strongest = std::max(strongest, other.value);
		}
	}
	auto& state = desires[desire];
	state.activated = true;
	state.suppressedTurns = 0;
	state.value = std::max(state.max, strongest * k_LeastDominantFactor);
}

std::optional<size_t> creature_learning::DominantSource(const creature_desires::DesireState& desire)
{
	std::optional<size_t> best;
	float bestDrive = -1.0f;
	for (size_t i = 0; i < desire.sources.size(); ++i)
	{
		if (desire.sources[i].drive > bestDrive)
		{
			best = i;
			bestDrive = desire.sources[i].drive;
		}
	}
	return best;
}

void creature_learning::ResetDrives(creature_desires::DesireState& desire)
{
	for (auto& source : desire.sources)
	{
		source.drive = 0.0f;
	}
}

CreatureAttitude& creature_learning::AttitudeTo(std::vector<CreatureAttitude>& attitudes, uint32_t creature)
{
	const auto found = std::ranges::find(attitudes, creature, &CreatureAttitude::creature);
	if (found != attitudes.end())
	{
		return *found;
	}
	return attitudes.emplace_back(CreatureAttitude {.creature = creature});
}

std::array<std::pair<Desire, float>, 2> creature_learning::ChangeHowNice(CreatureAttitude& attitude, float change)
{
	attitude.howNice = std::clamp(attitude.howNice + change, -1.0f, 1.0f);
	if (change < 0.0f)
	{
		return {{{Desire::Anger, 0.5f}, {Desire::BeFriends, -0.5f}}};
	}
	return {{{Desire::BeFriends, 0.5f}, {Desire::Anger, -0.5f}}};
}

std::string creature_learning::DesireLessonText(float feedback, std::string_view desire)
{
	return fmt::format("I've learnt to {} my {}", feedback >= 0.0f ? "increase" : "decrease", desire);
}

std::string creature_learning::ObjectLessonText(float feedback, std::string_view object, std::string_view trying)
{
	return fmt::format("I've learnt to {} {} when I {}", feedback >= 0.0f ? "choose" : "avoid", object, trying);
}

std::string creature_learning::ActionLessonText(float feedback, std::string_view action, std::string_view trying,
                                                std::string_view object)
{
	return fmt::format("I've learnt to {} {} when I {} {}", feedback >= 0.0f ? "like" : "dislike", action, trying, object);
}

size_t creature_learning::LikesLevel(Desire desire, const creature_desires::DesireState& state,
                                     std::span<const float> initialThresholds)
{
	if (desire == Desire::Fear || desire == Desire::Tiredness)
	{
		// How strong it is now, nothing while held back, as a share of its maximum within 0..1, in tenths, at most the
		// ninth: the share is taken before the tenths, as the game rounds them
		const float level = state.suppressedTurns > 0 ? 0.0f : state.value;
		const float share = state.max > 0.0f ? std::clamp(level / state.max, 0.0f, 1.0f) : 0.0f;
		return 9 - std::min<size_t>(9, static_cast<size_t>(share * 10.0f));
	}
	float change = 0.0f;
	for (size_t i = 0; i < state.sources.size() && i < initialThresholds.size(); ++i)
	{
		change += state.sources[i].threshold - initialThresholds[i];
	}
	const auto level = static_cast<size_t>((std::clamp(change, -1.0f, 1.0f) + 1.0f) * 5.0f);
	return std::min(level, k_LikesLevels - 1);
}

std::string_view creature_learning::LikesWords(size_t level)
{
	return k_LikesWords.at(std::min(level, k_LikesLevels - 1));
}

void creature_learning::LearnContextDesireLesson(creature_desires::Desires& desires, Desire desire, uint32_t contextSource,
                                                 float feedback, const AllDesireRules& rules, const Dependencies& dependencies)
{
	if (contextSource > k_LastTellingSource)
	{
		return;
	}
	const auto& sources = desires[desire].sources;
	const auto found = std::ranges::find(sources, contextSource, &creature_desires::Source::type);
	const auto index = found != sources.end() ? std::optional(static_cast<size_t>(found - sources.begin())) : std::nullopt;
	LearnDesireLesson(desires, desire, index, feedback, rules, dependencies);
}
