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

#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include <entt/entity/entity.hpp>
#include <entt/entity/fwd.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "Creature/CreatureDesires.h"
#include "Creature/CreatureEating.h"
#include "Creature/CreatureFace.h"
#include "Creature/CreatureIdleMind.h"
#include "Creature/CreaturePlanner.h"
#include "Creature/CreatureReactionRules.h"
#include "Enums.h"

namespace openblack::creaturemind
{
struct MindFileData;
}
namespace openblack::creature_mind_tables
{
struct Tables;
}

namespace openblack::ecs::systems
{

/// The script natives that act on a creature's desires, body or walk, as the debug tools list their last calls
enum class CreatureNative : uint8_t
{
	TurnOffAllDesires,
	ForceFinish,
	ArsePosition,
	BellyPosition,
	PosValidForCreature,
	/// A script sending a creature in the map to a point
	MoveGameThing,
	/// A script forcing an action on a creature
	DoAction,
};
constexpr size_t k_CreatureNativeCount = 7;

/// For the debug tools only: a script native's last call, kept outside the registry so that it never reaches the
/// state. The thing it was given, by its entity's number (0 for none), the point it gave or was given, whether it did
/// what it is for, and what it said, a message of static text
struct CreatureNativeCall
{
	uint32_t object {0};
	glm::vec3 point {0.0f};
	bool done {false};
	std::string_view note;
	/// How many times it was called
	uint32_t calls {0};
	/// The game turn of the last call, where it is kept
	uint32_t turn {0};
};

/// The creatures' minds: once a game turn their desires grow and fade, and each decides what its body does while it
/// has nothing better to do, and what it looks at (see components::CreatureMindState). Creatures can also be told to
/// do things, which the debug tools use.
class CreatureMindSystemInterface
{
public:
	virtual ~CreatureMindSystemInterface() = default;

	virtual void ProcessTurn() = 0;
	/// Once a game turn after ProcessTurn: each creature plans two of its desires and changes what it does for a plan
	/// pressing enough
	virtual void PlanTurn() = 0;
	/// Sent by its player's leash to act on a thing, it plans for the thing at once, as the order is given (the order
	/// finds and takes up its plan itself); with nothing it can plan now the order waits for its next plan
	virtual void PlanOrderNow(entt::entity /*creature*/) {}
	/// Once a game turn after PlanTurn: what the leash taught, and copying the player, step on
	virtual void LearnTurn() = 0;
	/// The creature turn one creature at a time, as the original's creature turn (issue #6): the turn's shared start,
	/// before the first creature; one creature's mind, knock-out when passing out, joint action, plans and learning;
	/// the shared end, after the last
	virtual void BeginCreatureTurns() {}
	virtual void ProcessCreatureTurn(entt::entity /*creature*/) {}
	virtual void EndCreatureTurns() {}
	/// A desire a cheat made dominant for a while let go of again by a turn, in the creature's own turn between its leash
	/// and its needs
	virtual void ProcessCheatDesire(entt::entity /*creature*/) {}
	/// The reaction the creature follows ended if it is over, as every living's is just before its own turn; the mind's
	/// whole turn (ProcessTurn) takes it before each mind, the creature's own turn before anything else of it
	virtual void ProcessReaction(entt::entity /*creature*/) {}

	/// Takes up a mind file's learning, desires and stage of growing up at the next turn
	virtual void LoadMind(entt::entity creature, std::shared_ptr<const creaturemind::MindFileData> mind) = 0;
	/// The creature's mind as a mind file of the current version, over the file it was loaded from, if it has a mind
	[[nodiscard]] virtual std::optional<creaturemind::MindFileData> SaveMind(entt::entity creature) const = 0;
	/// Swaps the minds of two creatures at once, as a script does: everything the mind file keeps (what each has learnt
	/// and how it feels, its physique and tattoos) moves to the other body, while each body keeps its own name, size and
	/// alignment; the player the first belonged to now owns the second and the other way round, and both carry out the
	/// swap, during which each body takes on the size and alignment the other had. Returns whether it could.
	virtual bool SwapMinds(entt::entity /*from*/, entt::entity /*to*/) { return false; }
	/// Forgets everything learnt: the desires start again as the species' do, with no opinions or examples
	virtual void ClearLearning(entt::entity creature) = 0;
	/// SET_FOCUS on a creature: it is taken under script control if it is not yet, stops what it was doing and turns to
	/// face the point, its head looking there until it is released
	virtual void FocusByScript(entt::entity creature, const glm::vec3& point) = 0;
	/// RELEASE_FROM_SCRIPT on a creature, after its control is cleared: its focus off, and what it was doing given up
	virtual void ReleasedByScript(entt::entity creature) = 0;
	/// SET_FOCUS_ON_OBJECT on a creature: it is taken under script control if it is not yet, stops what it was doing and
	/// turns to face the thing, holding still two seconds once it does, its head on the thing until it is released or
	/// the thing is gone
	virtual void FocusOnThingByScript(entt::entity /*creature*/, entt::entity /*thing*/) {}
	/// RELEASE_OBJECT_FOCUS on a creature: its head is free to look about again; it stays under the script's control
	virtual void ReleaseFocusByScript(entt::entity /*creature*/) {}
	/// SET_SCRIPT_ULONG on a creature: the action it is to play when a script next sets its state, by its number in
	/// the creature's animations, and how many times
	virtual void SetScriptPlay(entt::entity /*creature*/, uint32_t /*animation*/, uint32_t /*plays*/) {}
	/// SET_SCRIPT_STATE on a creature: taken under the script's control, it gives up what it was doing and plays what
	/// the script last gave it, then waits for its body to be free, obeying its player. Whether it could
	virtual bool PlayForScript(entt::entity /*creature*/) { return false; }
	/// MOVE_GAME_THING on a creature in the map: taken under the script's control, it gives up what it was doing and
	/// walks to the point in two goes, its head on the point, obeying its player: within a distance twice when one is given,
	/// else first within a sixth of the way (its height when that is more, else no more than 0.7 of its height and 22), then
	/// within its height. Whether it could
	virtual bool MoveForScript(entt::entity /*creature*/, const glm::vec3& /*point*/, float /*distance*/) { return false; }
	/// CREATURE_DO_ACTION: a script has the creature carry out an action of the game's table (by its row) on a thing,
	/// with another or none, to stage a scene. Taken under the script's control, it gives up what it was doing and
	/// carries the action out as a plan of obeying its player, at the most a plan can be pressing. A creature made in
	/// the same turn has its mind set up for it first. Whether the action could be carried out
	virtual bool ScriptDoAction(entt::entity /*creature*/, uint32_t /*action*/, entt::entity /*target*/,
	                            std::optional<entt::entity> /*with*/)
	{
		return false;
	}
	/// PLAYED on a creature: whether it has played what it was doing (its agenda is over, or it only idles). Saying so,
	/// what is left of its agenda is given up, as the game's answer clears it
	virtual bool HasPlayed(entt::entity /*creature*/) { return true; }
	/// Something stops what the creature is doing, which it gives up as a failure, as a spell freezing it does
	virtual void AbandonAction(entt::entity creature) = 0;
	/// Its walk found no way: the creature keeps in mind a while that it found no way to the thing the step it is at is
	/// about, when it has a belief about that thing
	virtual void FoundNoWay(entt::entity /*creature*/) {}
	/// The action of the game's table (by its row) that the creature would clear a thing out of its way with, none when it
	/// cannot clear it (creature_clear_way::ClearingAction)
	[[nodiscard]] virtual std::optional<uint32_t> ActionToClear(entt::entity /*creature*/, entt::entity /*thing*/)
	{
		return std::nullopt;
	}
	/// The first search of its walk found it shut in: it keeps where the walk was going and, unless it is shut in
	/// already, clears one of the things the search met (in the order met) as its player's order, then walks on there
	virtual void ShutIn(entt::entity /*creature*/, std::span<const entt::entity> /*met*/, glm::vec2 /*destination*/) {}
	/// Its leash tied to a worship totem's needs sign, it is left to help the worshippers once it is next free to choose,
	/// in place of anything else it was left to do; coming across the sign. With `always` false, a creature already
	/// left to help them is left as it is
	virtual void KeepToHelpWorshippers(entt::entity /*creature*/, entt::entity /*sign*/, bool /*always*/) {}
	/// Gives up the plan it carries out and what it was doing for it, the plan's priority then nothing
	virtual void GiveUpPlan(entt::entity creature) = 0;
	/// How pressing what it carries out counts as, which a plan of its own must be more than twice to replace it
	virtual void SetAgendaPriority(entt::entity creature, float priority) = 0;
	/// A script changes the creature's desires. A creature whose mind hasn't thought yet has them set up first, the ones
	/// its stage of growing up brings already active, so that what the script sets stands.
	virtual void ChangeDesires(entt::entity /*creature*/, const std::function<void(creature_desires::Desires&)>& /*change*/) {}
	/// A script makes the creature stop what it does at once, as a failure. The action that its body plays ends at two
	/// times the usual speed, and the creature stops where it is.
	virtual void ForceFinish(entt::entity /*creature*/) {}
	/// The creature is told to hurry, as a forced plan of a catch, a gift from the hand, a faint, a leash order or a cast
	/// for the leash starts: the action that its body plays, the action that it does with a thing, or its moves in a
	/// fight continue at two times the usual speed until they end, when they are of a kind that hurries
	virtual void Hurry(entt::entity /*creature*/) {}
	/// The fight gives the creature it asked its first order (or tells a loser to respond): the creature, which kept its
	/// own plan until then, stops what it does and obeys the asker, its agenda the fight under way. The first order comes
	/// once the asker's face-off has counted its order turn, so the plan it ends does not call the fight off
	virtual void FightOrdered(entt::entity /*creature*/, entt::entity /*asker*/) {}
	/// For the debug tools: a script native's call is noted, its count added to, and its last call read back
	virtual void NoteNative(CreatureNative /*native*/, const CreatureNativeCall& /*call*/) {}
	[[nodiscard]] virtual std::optional<CreatureNativeCall> LastNative(CreatureNative /*native*/) const { return std::nullopt; }
	/// Creatures that can see the point watch an ordinary skill practised (by its row in the game's table), or a miracle
	/// cast
	virtual void SeeSkill(const glm::vec3& point, size_t skill) = 0;
	virtual void SeeMiracle(const glm::vec3& point, size_t miracle) = 0;
	/// The creature watches an ordinary skill done (by its row in the game's table), as a reaction to the hand or a
	/// villager it sees shows it: it counts towards learning the skill, and the advisor tells of it
	virtual void WatchSkill(entt::entity /*creature*/, size_t /*skill*/) {}
	/// A light bulb over the creature's head at how far it has got (0 to 1), as a sighting shows one: at most one in a
	/// hundred turns. Whether one was made
	virtual bool ShowLightbulb(entt::entity /*creature*/, float /*progress*/) { return false; }
	/// The player did one of the deeds creatures copy (by its row in the game's table) at a point, maybe to something.
	/// Only that player's own creatures watch it.
	virtual void PlayerDid(PlayerNames player, size_t deed, const glm::vec3& point, std::optional<entt::entity> object) = 0;
	/// The same for a deed done with a miracle: before the creature copies it, it may count a sighting of the miracle
	virtual void PlayerCastDeed(PlayerNames player, size_t deed, const glm::vec3& point, std::optional<entt::entity> object,
	                            MagicType /*magic*/)
	{
		PlayerDid(player, deed, point, object);
	}
	/// The player was seen to want one of the creature's desires, or one of a town's, at a point: the player's own
	/// creature, if it has one and can see the point, thinks the player wants it more by the weight
	virtual void EmpathiseWithPlayer(PlayerNames player, CreatureDesires desire, float weight, const glm::vec3& point) = 0;
	virtual void EmpathiseWithTownDesire(PlayerNames player, TownDesireInfo desire, float weight, const glm::vec3& point) = 0;
	/// CREATURE_SET_KNOWS_ACTION: the creature knows an ordinary skill (kind 0, by its row in the game's table) or a
	/// miracle (kind 1, by its magic type), or no longer does (see creature_watching::SetKnows). A mind not yet set up,
	/// or with a file still to take up, keeps it for when it has, so that it stays over the file's. False for anything
	/// but a creature (nothing is changed)
	virtual bool SetKnowsAction(entt::entity creature, uint32_t kind, uint32_t action, bool knows) = 0;
	/// CREATURE_LEARN_EVERYTHING: the creature knows every ordinary skill and knows about every miracle, without a
	/// miracle's sightings changing; kept for later as SetKnowsAction's. False for anything but a creature
	virtual bool LearnEverything(entt::entity /*creature*/) { return false; }
	/// A nasty miracle struck near the creature, at a point: it grows afraid, then runs from it, or goes to look at it
	/// when it is on the learning leash or not afraid at all, as a plan forced on it not by its player, and learns the
	/// miracle (by its magic type) by seeing it when one is given
	virtual void ReactToNastyMagic(entt::entity /*creature*/, const glm::vec3& /*point*/, std::optional<size_t> /*learn*/) {}
	/// After it reacted to a nasty miracle: with a leash of its player's on, whichever creature wears it, and the miracle
	/// known, it finds the first thing near its player's hand, and casts the miracle at it once it is free to choose
	virtual void CastOnLeashLater(entt::entity /*creature*/, MagicType /*magic*/) {}
	/// It goes to look at a nice miracle, as a plan forced on it not by its player, and learns it by seeing it when one
	/// is given
	virtual void ReactToNiceMagic(entt::entity /*creature*/, const glm::vec3& /*point*/, std::optional<size_t> /*learn*/) {}
	/// The creature takes up a reaction to a thing (another creature, a flying thing, the hand picking something up): it
	/// comes across the thing and drops what it was doing for the plan the reaction makes (done to the thing or to
	/// itself), as the reaction's kind says
	virtual void TakeUpReaction(entt::entity /*creature*/, entt::entity /*thing*/,
	                            const creature_reaction_rules::Setup& /*setup*/)
	{
	}
	/// The creature takes up a fire's reaction: it comes across the burning thing and what that belongs to (its town,
	/// its flock, or the creature itself when it is the one burning), then goes to put the fire out with the water miracle
	/// when what burns is of enough use to its compassion and it has seen the miracle often enough to cast it, and runs
	/// from the burning thing otherwise
	virtual void ReactToFire(entt::entity /*creature*/, entt::entity /*burning*/) {}
	/// The creature takes up a teleport stone's reaction: it comes across the stone and, curious, is made to go to it and
	/// ask it for a jump, a plan not of its player's that ends what it was doing. The stone controls it from then on
	virtual void TakeUpTeleport(entt::entity /*creature*/, entt::entity /*stone*/) {}
	/// The stone it asked takes the creature: in place of going to the stone, it is made to obey its player with a plan
	/// to be carried to the far stone (a map position), to walk on to where it was going (left out when the area it is
	/// kept within refuses the walk) and to be let go of by the stone, which controls it until then
	virtual void MoveByTeleport(entt::entity /*creature*/, const glm::vec3& /*arrival*/, const glm::vec3& /*destination*/) {}
	/// The creature weighs looking another creature over: it comes across it, and when it never has looked it over, or
	/// not for more than the wait in turns, it is due a look, and notes the turn as when it last looked. Whether it is due
	/// The creature comes across a thing: it comes to know of it, as a reaction to food makes it
	virtual void ComeAcrossThing(entt::entity /*creature*/, entt::entity /*thing*/) {}
	/// The creature takes in from afar the town nearest it, leaving out the one it took in last time, with the town's
	/// storage pit, and the citadel nearest it, each when it is not the one it took in last time: as it is made, and on
	/// each turn its place is filed
	virtual void UpdateLongRangeVision(entt::entity /*creature*/) {}
	[[nodiscard]] virtual bool NoticeCreatureToInspect(entt::entity /*creature*/, entt::entity /*other*/, uint32_t /*turn*/,
	                                                   uint32_t /*waitTurns*/)
	{
		return false;
	}
	/// The game's tables the minds use, once the game's data is loaded
	[[nodiscard]] virtual const creature_mind_tables::Tables* GetTables() = 0;
	/// The action of the game's table the creature's mind carries out now, which its body goes by; none while it does
	/// nothing that counts as one, or for anything but a creature with a mind
	[[nodiscard]] virtual std::optional<uint32_t> CurrentActionOf(entt::entity /*creature*/) { return std::nullopt; }
	/// The plan the creature holds as others see it (the planner's, else what its idle mind does as a plan of the row it
	/// counts as); none once a plan has ended and before the next, or for anything but a creature with a mind
	[[nodiscard]] virtual std::optional<creature_planner::Plan> HeldPlanOf(entt::entity /*creature*/) { return std::nullopt; }

	/// Plays an action once, unless the creature's body already plays one: mirrored or not as given, else by a coin the
	/// game's random numbers toss (so a caller outside the turn passes it)
	virtual bool PlayAction(entt::entity creature, size_t animation, std::optional<bool> mirrored = std::nullopt) = 0;
	/// Plays a gesture on top of the body, unless one already plays
	virtual bool PlayGesture(entt::entity creature, size_t animation) = 0;
	/// Pulls a face for a few seconds, as told to by hand
	virtual void PullFace(entt::entity creature, size_t animation) = 0;
	/// Pulls the face a feeling or what it is doing calls for, as the creature's mind would; returns the face pulled
	virtual std::optional<creature_face::Request> ShowFeeling(entt::entity creature, creature_face::Cue cue) = 0;
	/// Sits down for a while, unless the body plays an action
	virtual bool SitDown(entt::entity creature) = 0;
	/// Gets up from sitting
	virtual void StandUp(entt::entity creature) = 0;
	/// The player's hand let go of the creature having stroked or slapped it, from -1 (slapped) to 1 (stroked): it
	/// stops what it was doing if slapped, warms or cools to the player, and shows its pleasure or sorrow next. Feedback
	/// too slight to count only has it look at the player.
	virtual void ReceiveFeedback(entt::entity creature, float feedback) = 0;
	/// The player's hand took hold of the creature: its mind stands still while held, it turns to face the player, and
	/// once its body is free it shows what it wants
	virtual void HandTookHold(entt::entity /*creature*/) {}
	/// Feedback that only moves how the creature feels about its player (as being hit by what its player threw does):
	/// it takes the player to want compassion or anger, and warms or cools to the player, from -1 to 1
	virtual void UpdateAttitudeFromFeedback(entt::entity /*creature*/, float /*feedback*/) {}
	/// Every source of a type in the creature's desires goes up or down by an amount
	virtual void ChangeDesireSource(entt::entity /*creature*/, uint32_t /*type*/, float /*amount*/) {}
	/// Plays an action at once, as stroking and slapping make it, unless the body is no further than a share of the way
	/// through what it plays (creature_feedback::MayInterrupt); a face can be pulled with it, which is pulled even when
	/// the action can't play. Only the body plays it: the mind keeps its plan and agenda. Returns whether it played.
	virtual bool ForceAction(entt::entity creature, size_t animation, bool mirrored, std::optional<creature_face::Request> face,
	                         double interruptsAfter) = 0;

	/// Sees to a need now, in place of whatever it was doing: sleeps until rested, eats something (the nearest food when
	/// none is given), goes and drinks at the nearest water, has a poo, is sick, or faints. Returns whether it could.
	virtual bool Sleep(entt::entity creature) = 0;
	virtual bool Eat(entt::entity creature, std::optional<entt::entity> food) = 0;
	virtual bool Drink(entt::entity creature) = 0;
	virtual bool Poo(entt::entity creature) = 0;
	/// Every fifth turn of a squat's loop: a fart when the plan carried out is the fart, else a lump of poo thrown out
	/// from its bottom (a point in the world), which leaves it no poo or poo desire
	virtual void SquatFires(entt::entity /*creature*/, glm::vec3 /*bottom*/) {}
	virtual bool Puke(entt::entity creature) = 0;
	virtual bool Faint(entt::entity creature) = 0;
	/// A meal has ended as its hands judged it: the game's type of what it ate, its food value, and how it ended. Eaten,
	/// the type's eaten count goes up and the meal takes its hunger down; not food, the type's not-food count goes up,
	/// its hunger is held back and it is sick; poisoned, the same but for the count
	virtual void EndMeal(entt::entity creature, uint32_t objectType, float foodValue, creature_eating::MealEnd end) = 0;
	/// The creature has eaten a magic mushroom: once it is done with what it is doing it becomes high, unless it is about
	/// to already
	virtual void AteMagicMushroom(entt::entity /*creature*/) {}
	/// Wakes it, or ends whatever it is sitting, lying or squatting through
	virtual void Wake(entt::entity creature) = 0;

	/// A fight the creature was in ended, won or lost: fighting satisfies the desire it is for, and its body pays for it
	virtual void FoughtFight(entt::entity creature, bool won) = 0;
	/// The creature tries a miracle at an object, as its casting pose's loop begins or in a fight: in a fight it pays
	/// stamina first; a try short of the sightings it needs fizzles; a miracle it can't cast frustrates it. Whether it
	/// was cast.
	virtual bool TryMiracle(entt::entity /*creature*/, MagicType /*type*/, entt::entity /*target*/) { return false; }
	/// A plan forced on the creature: the desire it serves, what it is done for, the action by its name in the game's
	/// table, the thing it is done to and the thing it is done with
	struct ForcedActivity
	{
		creature_desires::Desire desire {creature_desires::Desire::Fear};
		std::optional<entt::entity> activityObject;
		std::string_view action;
		entt::entity actionObject {entt::null};
		std::optional<entt::entity> instrument;
		/// How pressing the plan is: most often the most a score can be
		float score {std::numeric_limits<float>::max()};
		/// The agenda it carries out, in place of the one the action would make
		std::optional<std::vector<creature_mind::Step>> agenda;
		/// Whether the action's own test of whether it can be done now applies, as when the planner chooses it: a
		/// stroke's do-it-again asks it; a script's, a reaction's and the other forced plans do not
		bool checkedAsChosen {false};
		/// Whether it is remembered for the player's feedback as forced on it by its player: every forced plan but a
		/// reaction's (another creature, a flying thing, the hand picking something up, a fire)
		bool byPlayer {true};
		/// Whether what it was doing ends with it: a walk brakes to a stop and its body's action is cut short. When not
		/// (its player's order while it already walks where its player sent it), the walk and the body go on as they
		/// are, and the plan's first walk takes up the walk under way
		bool endsWhatItDoes {true};
	};
	/// The reaction the creature follows stops (its record refreshed), what it was doing stops as a failure and it
	/// carries out the plan instead: whether it could. A plan carried out is remembered for the player's feedback (unless
	/// nothing says why it wants it), and the desires the plan's desire opposes are held back. A stroke forces one to do
	/// again what it was stroked for.
	virtual bool ForceActivity(entt::entity /*creature*/, const ForcedActivity& /*plan*/) { return false; }
	/// What it was doing stops as a failure, the desire becomes fully dominant, and it plans that desire alone for the
	/// thing at once, choosing the action itself: whether it found a plan for it
	virtual bool ForceDesireOn(entt::entity /*creature*/, creature_desires::Desire /*desire*/, entt::entity /*thing*/)
	{
		return false;
	}
	/// Whether it carries out a plan forced on it that its mind waits on: while it does, its mind chooses nothing for
	/// itself
	[[nodiscard]] virtual bool IsCommanded(entt::entity /*creature*/) const { return false; }
	/// Whether the plan forced on it came of its player's action, as a god's hand forcing its creature's action marks it,
	/// and setting it
	[[nodiscard]] virtual bool IsForcedByPlayerAction(entt::entity /*creature*/) const { return false; }
	virtual void SetForcedByPlayerAction(entt::entity /*creature*/, bool /*forced*/) {}
	/// The god of the creature gives it an order, as the hand of a computer god does: the creature comes across the thing,
	/// a desire that was made dominant ends, and it does the action of the game's table (by its row) to the thing, for what
	/// the thing belongs to, for its desire to obey; a plan made is commanded and came of its player's action. Whether the
	/// action is in the table
	virtual bool ObeyGodOrder(entt::entity /*creature*/, uint32_t /*action*/, entt::entity /*object*/) { return false; }
	/// A desire made the creature's dominant one for some seconds: wanted as much as it can be, the others as little as
	/// any can be and held down, its bodily needs too only when asked
	virtual void MakeDesireDominant(entt::entity /*creature*/, creature_desires::Desire /*desire*/, float /*seconds*/,
	                                bool /*needsToo*/)
	{
	}
	/// The desire made dominant ends at once and every desire held down is let go
	virtual void EndDominantDesire(entt::entity /*creature*/) {}
	/// A computer god teaches the creature an ordinary skill or a miracle (by its kind and its row in the game's tables):
	/// it knows it at once and its sightings of a miracle do not change; a thing it did not know before shows the player
	/// the creature's lesson. A creature with no learning yet learns nothing
	virtual void LearnAction(entt::entity /*creature*/, uint32_t /*kind*/, uint32_t /*action*/) {}
	/// Whether the creature knows an ordinary skill or a miracle (by its kind and row); a creature with no learning yet
	/// knows nothing
	[[nodiscard]] virtual bool KnowsAction(entt::entity /*creature*/, uint32_t /*kind*/, uint32_t /*action*/) const
	{
		return false;
	}
	/// The player's hand gives the creature a thing: it drops the reaction it follows and what it was doing, turns to the
	/// camera at a point on the ground looking curious, and reaches to take the thing from the hand, with its left hand
	/// when asked; then its desires choose what to do with it. Whether it took the giving.
	virtual bool TakeFromHand(entt::entity /*creature*/, entt::entity /*object*/, bool /*leftHand*/, glm::vec2 /*camera*/)
	{
		return false;
	}
	/// Whether the creature is still about taking a thing from the hand: turning to the player or reaching for it
	[[nodiscard]] virtual bool IsTakingFromHand(entt::entity /*creature*/) const { return false; }
	/// Whether the creature's plan is the action of the game's table by that name
	[[nodiscard]] virtual bool PlansAction(entt::entity /*creature*/, std::string_view /*action*/) { return false; }
	/// Whether the creature is free to take up a reaction of a type, as the reactions ask it
	[[nodiscard]] virtual bool IsAvailableForReaction(entt::entity /*creature*/, uint8_t /*reaction*/) { return false; }
	/// Whether another creature seems friendly to the creature: the other creature is not angry with it or afraid of it,
	/// and the creature is not angry with the other
	[[nodiscard]] virtual bool SeemsFriendly(entt::entity /*creature*/, entt::entity /*other*/) { return false; }
	/// The same weighing, as the two minds' beliefs stand, without either taking a belief about the other (a readout)
	[[nodiscard]] virtual bool SeemsFriendlyNow(entt::entity /*creature*/, entt::entity /*other*/) const { return false; }
	/// For the debug tools: the creature knows a miracle (by its magic type) as if it had learnt it, and is told to cast
	/// one at a thing, going about it as it would by itself
	virtual void KnowMiracle(entt::entity /*creature*/, size_t /*miracle*/) {}
	/// For the debug tools: the creature knows an ordinary skill (by the game's known-about number: build, use a field,
	/// a totem, a storage pit, fish, dance) as if it had learnt it
	virtual void KnowSkill(entt::entity /*creature*/, size_t /*skill*/) {}
	virtual bool TellCast(entt::entity /*creature*/, MagicType /*type*/, entt::entity /*target*/) { return false; }

	/// How strongly the player last rewarded or punished the creature, and setting it back to 0
	[[nodiscard]] virtual float GetInteractionMagnitude(entt::entity /*creature*/) const { return 0.0f; }
	virtual void ClearInteractionMagnitude(entt::entity /*creature*/) {}
	/// How many times the creature has carried out an action (by the game's numbering) to its end
	[[nodiscard]] virtual uint32_t GetActionCount(entt::entity /*creature*/, uint32_t /*action*/) const { return 0; }
	/// The creature that set out to fight, as its plan to fight, is left the stronger after it: the fight counts as an
	/// action carried out to its end, unless a script controls the creature
	virtual void PerformedFight(entt::entity /*creature*/) {}
	/// A script makes a desire the creature's only one for some seconds, or takes it away again
	virtual void SetOnlyDesire(entt::entity /*creature*/, creature_desires::Desire /*desire*/, float /*seconds*/) {}
	virtual void ClearOnlyDesire(entt::entity /*creature*/) {}
	/// The thing the creature held is gone and its hand was emptied: its next look clears its agenda
	virtual void HeldThingGone(entt::entity /*creature*/) {}
	/// The creature is told to point out the lesson highlight about it, if there is one; whether one was found
	virtual bool PointOutHighlight(entt::entity /*creature*/) { return false; }
	/// The story moves the creature to a stage of growing up: its desires become the ones its stages so far bring at once,
	/// even for the stage it is at already, none stays held back, and it gives up its plan
	virtual void MoveToStage(entt::entity /*creature*/, uint32_t /*stage*/) {}
	/// The creature comes at once to find the other creature nicer by the change (nastier below 0), and learns from it
	/// about creatures like that one, as what a plan is for
	virtual void ChangeHowNice(entt::entity /*creature*/, entt::entity /*other*/, float /*change*/) {}
};

} // namespace openblack::ecs::systems
