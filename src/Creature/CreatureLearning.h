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
#include <cstdint>

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <glm/vec3.hpp>

#include "Creature/CreatureDecisionTree.h"
#include "Creature/CreatureDesires.h"

/// How a creature learns from the player's strokes and slaps. Feedback is credited to what it did lately: fully to
/// what it is doing, and to what it did a little while ago less the longer ago, within each action's learning window.
/// From the action it learns four lessons: to want the desire behind it more or less (how fast it grows, how far, and
/// how readily its source drives it, spread to the desires that depend on it), to choose the kind of thing the plan was
/// for more or less, to choose the kind of thing it was done to more or less, and its opinion of the action itself.
namespace openblack::creature_learning
{
using creature_desires::Desire;
using creature_desires::k_DesireCount;

/// Feedback weaker than this counts as this strong, either way
constexpr float k_MinFeedback = 0.5f;
/// How a desire lesson moves its source's threshold, its maximum, and its decay, at full feedback
constexpr float k_ThresholdStep = 0.12f;
constexpr float k_MaxStep = 0.1f;
constexpr float k_DecayStep = 0.001f;
/// The bounds of a desire's growing time, in seconds, of its sources' thresholds, its weight, and its maximum
constexpr float k_MinIncreaseSeconds = 1.0f;
constexpr float k_MaxIncreaseSeconds = 1200.0f;
constexpr float k_MinThreshold = 0.2f;
constexpr float k_MaxThreshold = 1.0f;
constexpr float k_MinWeight = 1.0f;
constexpr float k_MaxWeight = 8.0f;
constexpr float k_MaxMax = 2.0f;
/// An opinion moves this share of the way to the feedback
constexpr float k_OpinionRate = 0.8f;
/// Deciding on a desire holds back those it opposes, for this many seconds for each unit of opposition
constexpr float k_OpposedSuppressSeconds = 240.0f;
/// After a slap, the desire is made this much weaker than the weakest other
constexpr float k_LeastDominantFactor = 1.3f;
/// The most recent actions remembered for feedback: a sixth makes it forget the oldest
constexpr size_t k_MaxContexts = 5;

/// How a species' desire starts and what feedback can do to it, from the game's tables
struct DesireRules
{
	float initialMax {1.0f};
	float decayMin {1.0f};
	float decayMax {1.0f};
	float initialWeight {1.0f};
	/// Whether feedback changes the weight
	bool learnsWeight {false};
	/// How strongly feedback changes how fast it grows: by (1/divisor - 1) times the feedback, plus 1
	float lessonDivisor {4.0f};
	/// Whether the creature can learn from feedback about it at all
	bool learnable {false};
	/// How much distance counts against a goal
	float distanceWeight {0.02f};
	/// Whether the desire looks for a goal before its action, and has no plan without one
	bool searchesForGoal {false};
	/// Whether an action forced on it for this desire teaches approval when the creature forgets it
	bool approvesOrders {false};
	/// Whether the desire is a social one (its record's Social flag): a plan of it done again after a stroke or copied
	/// from the player, about nothing its thing belongs to, is about the town nearest the creature
	bool social {false};
	/// Whether a plan of this desire about a whole thing takes the part of it to act on before its action, with no other
	/// part tried (the game's own desire table, built in its code, not read from its data)
	bool partBeforeAction {false};
};
using AllDesireRules = std::array<DesireRules, k_DesireCount>;

/// How much each desire depends on each other: positive for desires that go together, negative for opposed ones
using Dependencies = std::array<std::array<float, k_DesireCount>, k_DesireCount>;

/// The factor a desire's growing time is multiplied by for feedback
[[nodiscard]] float LessonFactor(float divisor, float feedback);
/// Learns to want a desire more (positive feedback) or less: it grows faster, further, its source drives it more
/// readily, it fades more slowly; desires that go with it grow faster too, and opposed ones slower
void LearnDesireLesson(creature_desires::Desires& desires, Desire desire, std::optional<size_t> source, float feedback,
                       const AllDesireRules& rules, const Dependencies& dependencies);
/// The desire lesson of a remembered context: taught only when the context keeps a source that says why it did it (the
/// source that drove its desire as it took the plan up), whose threshold it moves; none for a context with no such source
void LearnContextDesireLesson(creature_desires::Desires& desires, Desire desire, uint32_t contextSource, float feedback,
                              const AllDesireRules& rules, const Dependencies& dependencies);
/// The opinion of an action after feedback for it
[[nodiscard]] float OpinionAfter(float opinion, float feedback);
/// Feedback made at least the weakest that counts
[[nodiscard]] float Strengthened(float feedback);
/// The desires an object lesson is learnt for: the desire itself fully, and every other in proportion to how much it
/// depends on it
[[nodiscard]] std::vector<std::pair<Desire, float>> Spread(Desire desire, float feedback, const Dependencies& dependencies);

/// Something the creature did lately, which feedback can be credited to
struct Context
{
	uint32_t action {0};
	Desire desire {Desire::Impress};
	/// What it acted on, and what it knew of it
	std::optional<uint32_t> object;
	std::optional<creature_tree::Belief> belief;
	/// What it used
	std::optional<uint32_t> used;
	/// What the plan was for (the town compassion helped), by its number, and what it knew of it
	std::optional<uint32_t> about;
	std::optional<creature_tree::Belief> aboutBelief;
	/// Where the thing it acted on and the thing the plan was for stood as it took the plan up, in map coordinates (x
	/// and z): the place its belief of each kept then, which an example learnt from that belief keeps
	std::optional<std::array<int32_t, 2>> place;
	std::optional<std::array<int32_t, 2>> aboutPlace;
	/// Still doing it, or how many game turns ago it finished, and whether the player saw it finish
	bool running {true};
	uint32_t turnsSince {0};
	bool seen {false};
	/// While it does it, the player was told what it wants (its desire shown as the hand holds it)
	bool told {false};
	/// Whether the action can be learnt from, and for how many seconds after it finishes
	bool learnable {true};
	float windowSeconds {0.0f};
	/// The feedback last credited to it, for the debug readouts
	std::optional<float> credited;
	/// Forced on it, by the player's orders, a script or the game itself, rather than chosen by its own planner
	bool ordered {false};
	/// What its last feedback taught about the things it was for and done to, for the debug readouts
	struct Taught
	{
		std::optional<float> goal;
		std::optional<float> actOn;
	};
	std::optional<Taught> taught;
	/// The source of the desire that says why it did it, which its lessons tell of; k_NoTellingSource when none does
	uint32_t source {61};
};
/// How much feedback now counts for a context: fully while it is not finished, then, if the player saw it finish, less
/// until its window closes; nothing for an action that can't be learnt from
[[nodiscard]] float LearningPriority(const Context& context);
/// Whether what a context remembers is a plan the creature could carry out: an action, what it was for when its desire
/// looks for a goal (compassion's town; for the others the thing it was done to), and what it was done with when the
/// action needs that. Every plan is done to something: the creature itself when it names nothing
[[nodiscard]] bool PlanIsValid(const Context& context, bool searchesForGoal, bool needsInstrument);
/// Whether a context's plan was done to the creature itself: one that names nothing was done on the spot, to itself
[[nodiscard]] bool OnItself(const Context& context, uint32_t self);
/// Feedback for Poo teaches about the thing it was done to at most this strongly, either way
constexpr float k_PooActOnFeedback = 0.5f;
/// The lessons the feedback and a forgotten order teach about the things a plan was for and done to, by the feedback
/// each is taught at for the plan's own desire (the desires that depend on it learn in proportion), in the order they
/// are taught: what it was for in the goal tree, whenever the plan knew it, and what it was done to in the act-on tree,
/// unless that was the creature itself, for Poo at no more than half either way. A plan done to its own goal teaches
/// both. Nothing is learnt about what it used
[[nodiscard]] Context::Taught ThingLessons(const Context& context, uint32_t self, float feedback);
/// What a plan is about, for the agenda it makes: what the plan says it is about (the town that compassion helps, say);
/// else, for a desire that looks for a goal, the thing it acts on; else nothing
[[nodiscard]] std::optional<uint32_t> PlanActivity(std::optional<uint32_t> about, bool searchesForGoal,
                                                   std::optional<uint32_t> object);
/// The context feedback is credited to, if any counts; the newest of equals
[[nodiscard]] std::optional<size_t> BestContext(std::span<const Context> contexts);
/// The newest thing it did, which a stroke's eating and running away are judged on; none when it did nothing yet
[[nodiscard]] const Context* Newest(std::span<const Context> contexts);
/// Whether a stroke teaches it to eat what it holds: a stroke, past its first stage, and the newest thing it did an
/// action that allows it (it eats whatever it holds then)
[[nodiscard]] bool StrokeTeachesEating(float feedback, uint32_t developmentPhase, bool newestAllowsEating);
/// How good what it holds is to eat, once a stroke teaches it to eat it
constexpr float k_EatWhatItHoldsFeedback = 1.0f;
/// The lessons a stroke that teaches it to eat what it holds gives about the thing it holds, as a lesson from feedback
/// about what a plan is done to: for hunger, and for every desire that depends on hunger, in proportion (Spread)
[[nodiscard]] std::vector<std::pair<Desire, float>> EatWhatItHoldsLessons(const Dependencies& dependencies);
/// Whether a stroke forgives its running away: a stroke, and the newest thing it did was running from the player
[[nodiscard]] bool StrokeForgivesRunningAway(float feedback, const Context* newest);
/// Forgiven, its wish to run away from the player sheds what it had built up and needs this much more before it builds
/// up again, with no ceiling
constexpr float k_RunAwayThresholdStep = 0.2f;
/// The running-away source of a creature forgiven for running away: no value, its threshold raised by the step
void ForgiveRunningAway(creature_desires::Source& source);
/// What feedback does once the eating and the running away are judged
enum class FeedbackPath : uint8_t
{
	/// Nothing it did is worth crediting: nothing more
	Nothing,
	/// Too young to learn from it (or an action the tables do not know): the plain stroke or slap
	Plain,
	/// Its lessons, for the thing worth crediting
	Lessons,
};
[[nodiscard]] FeedbackPath PathOf(bool somethingWorthCrediting, bool actionKnown, uint32_t developmentPhase,
                                  uint32_t lessonPhase);
/// The desire sources a plain stroke (play, showing how it is, compassion) or slap (anger, fear) stirs, and by how much
struct PlainFeedback
{
	std::span<const uint32_t> sources;
	float amount {0.0f};
};
/// The feedback is first made at least the weakest that counts, so each plain stroke or slap stirs them by at least a
/// quarter
[[nodiscard]] PlainFeedback PlainOf(float feedback);
/// Remembers a new action, the newest last, in place of the newest if that never finished, forgetting the oldest beyond
/// the most kept. Returns the action forgotten to make room, if any.
std::optional<Context> Remember(std::vector<Context>& contexts, Context context);
/// The approval a forgotten action teaches: an action forced on it teaches approval of what it acted on and what it used,
/// when its desire learns from such actions. The player's feedback for the action does not change this.
[[nodiscard]] std::optional<float> ForgottenOrderApproval(const Context& forgotten, const DesireRules& rules, float approval);
/// The newest action finishes as it should, seen by the player or not; one the player was shown already stays seen
void Finished(std::vector<Context>& contexts, bool seen);
/// The player is shown the newest action, as the help tells them what the creature wants: it counts as seen
void ShownToPlayer(std::vector<Context>& contexts);
/// The player is told what the creature wants while it does its newest action: that action counts as seen far enough
/// to teach at each of its steps' ends from then on
void ToldWhileDoing(std::vector<Context>& contexts);
/// A step of the newest action came to an end with the player looking at the creature and the action seen far enough:
/// the action counts as seen. Nothing for an action already finished
void SeenAtAStepsEnd(std::vector<Context>& contexts);
/// Whether a camera looks at a point: within 400 metres, and inside the cone of two thirds of its field of view
[[nodiscard]] bool LooksAt(glm::vec3 eye, glm::vec3 focus, glm::vec3 point);
/// Game turns pass for the contexts that have finished
void Age(std::vector<Context>& contexts, uint32_t turns);
/// The game turns in one second, which a finished context's window counts in whole seconds
constexpr uint32_t k_ContextTurnsPerSecond = 10;
/// The whole seconds since a context finished: the share of credit stays the same for all the turns of one second
[[nodiscard]] uint32_t WholeSecondsSince(const Context& context);

/// Deciding on a desire holds back the desires it opposes for a while
void SuppressOpposed(creature_desires::Desires& desires, Desire desire, const Dependencies& dependencies, float turnsPerSecond);
/// A desire is only satisfied after it has been seen to a number of times, its weight, whole times only; the count
/// starts again each time it is
[[nodiscard]] bool CountCompletion(creature_desires::DesireState& desire);
/// The desire's sources that are spent by satisfying it are emptied
void ClearSourcesAfterSatisfying(creature_desires::DesireState& desire);
/// Having done an action, the desire it serves is multiplied down, if active: no less than the species' floor (a value
/// that compares with nothing takes the floor), then no more than its maximum
void AfterAction(creature_desires::Desires& desires, Desire desire, float multiplier, float floor);
/// What finishing a plan of a desire does to the desires, satisfied or not: some are held down for a while, tiredness
/// is made least dominant. Returns true when the creature's life should go up by half, restoring its health
[[nodiscard]] bool AfterCompletion(creature_desires::Desires& desires, Desire planDesire, float floor, float turnsPerSecond);
/// How long finishing a plan of a desire holds that desire down
constexpr float k_PooHeldDownSeconds = 60.0f;
constexpr float k_IdleWithPlayerHeldDownSeconds = 120.0f;
constexpr float k_AttractAttentionHeldDownSeconds = 60.0f;
constexpr float k_TemperatureHeldDownSeconds = 120.0f;
/// What a plan carried out to its end did
struct Completion
{
	Desire planDesire {Desire::Impress};
	/// The action's desire, none when its row names none of the desires
	std::optional<Desire> actionDesire;
	float multiplier {1.0f};
	/// The action multiplies its desire however it went, not only when it achieved its aim
	bool alwaysApplies {false};
	/// Commanded, and not by its player's action: carrying it out to its end counts for no desire and leaves them
	/// alone. A plan merely forced on the creature counts as any other
	bool commanded {false};
	float floor {0.0f};
	/// The action gives a full recovery once it is done
	bool fullRecovery {false};
};
struct CompletionResult
{
	bool satisfied {false};
	/// A plan to restore health was carried out to its end, satisfied or not: the creature gets its life back
	bool restoreLife {false};
	/// An action of full recovery was carried out to its end: after that, the creature has its full life and the
	/// temperature of the climate where it stands
	bool fullRecovery {false};
};
/// The life an action of full recovery leaves the creature with
constexpr float k_FullRecoveryLife = 1.0f;
/// The life a plan to restore health gives back when carried out to its end
constexpr float k_RestoredLife = 0.5f;
/// The creature's life after a plan to restore health: with no upper limit, so it can go above full, as in the original
[[nodiscard]] constexpr float LifeAfterRestoringHealth(float life)
{
	return life + k_RestoredLife;
}
/// A plan the creature was made to carry out leaves its desires as they were. Otherwise the plan is counted for its
/// desire; once that is satisfied, the sources spent by it empty and the action's desire is multiplied down, when the
/// action always does that or achieved what it set out to do. Whatever the count, some desires are then held back for
/// a while
[[nodiscard]] CompletionResult CompletePlan(creature_desires::Desires& desires, const Completion& completion,
                                            float turnsPerSecond);
/// The desire becomes the weakest active desire below 2 (itself included, else the first desire) divided by a factor,
/// no less than the species' floor and no more than its own maximum
void MakeLeastDominant(creature_desires::Desires& desires, Desire desire, float factor, float floor);
void MakeFullyDominant(creature_desires::Desires& desires, Desire desire);
/// The source that has driven a desire most since it was last decided on
[[nodiscard]] std::optional<size_t> DominantSource(const creature_desires::DesireState& desire);
/// Source types past this say nothing of why the creature wants something; the first of them stands for no source
constexpr uint32_t k_LastTellingSource = 60;
constexpr uint32_t k_NoTellingSource = k_LastTellingSource + 1;
/// Whether a plan the creature takes up is remembered for the player's feedback: unless the source that has driven its
/// desire most (none when no source has driven it) and the desire's first source both say nothing of why it wants it.
/// Asked before the drives are counted afresh.
[[nodiscard]] bool RemembersPlan(const creature_desires::DesireState& desire);
/// The source that says why the creature wants what a plan it takes up serves: the source that has driven the desire
/// most, else the desire's first source; none when neither says why (and then the plan isn't remembered)
[[nodiscard]] std::optional<uint32_t> PlanSource(const creature_desires::DesireState& desire);
/// Starts counting the sources' drive afresh
void ResetDrives(creature_desires::DesireState& desire);

/// How the creature feels about another creature
struct CreatureAttitude
{
	uint32_t creature {0};
	/// -1 to 1
	float howNice {0.0f};
	/// 0 to 1
	float howImpressive {0.0f};
	float attention {0.0f};
};
/// Finds or adds the attitude to a creature
[[nodiscard]] CreatureAttitude& AttitudeTo(std::vector<CreatureAttitude>& attitudes, uint32_t creature);
/// Finds the other creature nicer or nastier; returns the friendship and anger lessons it learns about creatures like
/// it: nicer teaches befriending (+0.5) over anger (-0.5), nastier the reverse. The lesson that gets +0.5 comes first,
/// as the order of the examples a tree learns changes what it keeps; no change counts as nicer.
[[nodiscard]] std::array<std::pair<Desire, float>, 2> ChangeHowNice(CreatureAttitude& attitude, float change);

/// The creature's thought about a lesson, as the game words it
[[nodiscard]] std::string DesireLessonText(float feedback, std::string_view desire);
[[nodiscard]] std::string ObjectLessonText(float feedback, std::string_view object, std::string_view trying);
[[nodiscard]] std::string ActionLessonText(float feedback, std::string_view action, std::string_view trying,
                                           std::string_view object);

/// How much the creature likes a desire, 0 (extremely) to 10 (not at all), by how far its sources' thresholds have moved
/// from where they started; fear and tiredness by how strong they are against their maximum, nothing while held back,
/// 0 to 9 only
[[nodiscard]] size_t LikesLevel(Desire desire, const creature_desires::DesireState& state,
                                std::span<const float> initialThresholds);
[[nodiscard]] std::string_view LikesWords(size_t level);

} // namespace openblack::creature_learning
