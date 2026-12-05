/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <array>
#include <chrono>
#include <optional>
#include <string>
#include <vector>

#include <entt/fwd.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "3D/MapCoords.h"
#include "ECS/Systems/MagicSystemInterface.h"
#include "Enums.h"

namespace openblack::ecs
{
struct PhysicsEntry;
struct ImpactInfo;
} // namespace openblack::ecs

namespace openblack::ecs::systems
{

/// (debug) What the cursor's pick took this frame and its view depth (the debug bar's readout)
struct PickReadout
{
	entt::entity object {entt::null};
	float viewDepth {0.0f};
};

/// The grab's wait, for the debug readouts: the thing the press took hold of, how long the press has lasted, whether the
/// tug hold still keeps it out of the hand, and whether it is a standing tree's pull
struct GrabReadout
{
	entt::entity object;
	uint32_t elapsedMs {0};
	bool tugHold {false};
	bool tree {false};
};
/// The values of the hand's interface status that a saved game keeps (docs/wiki/engine/saved-games.md#the-saves-in-play):
/// the synced place and hand, the camera the hand sync last gave, the throw's data, the hand's movement of the last
/// turn and the object in the hand
struct SavedHandStatus
{
	/// The place the status was synced to
	map_coords::MapCoords syncedPlace {};
	/// The throw's velocity, its angular velocity, the hand's position and its angles
	glm::vec3 throwVelocity {0.0f};
	glm::vec3 throwAngular {0.0f};
	glm::vec3 throwHandPosition {0.0f};
	glm::vec3 throwAngles {0.0f};
	/// The turns the last unlocked apply was held
	int32_t unlockTurnsHeld {0};
	/// The turns the hand has stayed within one unit
	uint32_t stillTurns {0};
	/// The synced hand, and the camera's eye and focus the sync gave
	glm::vec3 syncedHand {0.0f};
	glm::vec3 cameraPosition {0.0f};
	glm::vec3 cameraFocus {0.0f};
	/// The synced hand at the last turn's end, and that turn's move
	glm::vec3 turnHand {0.0f};
	glm::vec3 turnDelta {0.0f};
	/// The hand's speed, heading and turning rate, its velocity and its sideways acceleration
	float turnSpeed {0.0f};
	float turnHeading {0.0f};
	float turnRate {0.0f};
	glm::vec3 turnVelocity {0.0f};
	float turnSideAcceleration {0.0f};
	/// The object in the hand
	std::optional<entt::entity> held;

	bool operator==(const SavedHandStatus&) const = default;
};

/// What a saved game keeps of the drawn hand holding an object (docs/wiki/engine/saved-games.md#the-saves-in-play): the
/// object, how it is held, how far it hangs below the hand and whether it was already drawn sorted before the hand
/// took it
struct SavedDrawnHand
{
	std::optional<entt::entity> held;
	HoldType holdType {HoldType::None};
	float lowering {0.0f};
	bool hadNeedsSorting {false};

	bool operator==(const SavedDrawnHand&) const = default;
};

/// What a save writes of the drawn hand as it is now: its state, what it holds and how (the hold type, how far the
/// object hangs and whether it was drawn sorted before the hand took it), where the hand is, and, while a miracle's
/// effect plays in the hand, whether that effect is drawn at the hand's bone
struct DrawnHandNow
{
	int32_t state {1};
	std::optional<entt::entity> held;
	HoldType holdType {HoldType::None};
	float lowering {0.0f};
	bool hadNeedsSorting {false};
	std::optional<glm::vec3> place;
	std::optional<bool> effectAtBone;

	bool operator==(const DrawnHandNow&) const = default;
};

/// The land (or sea) under the cursor, as the hand and the interface each find it
struct CursorLand
{
	/// The land the hand's distance from the view comes from
	std::optional<glm::vec3> hand;
	/// The land the interface weighs the objects under the cursor against
	std::optional<glm::vec3> interface;
	/// The cursor's pixel on the near plane: with no land under the cursor, a hand holding with its spring on goes its
	/// reach along the line from the eye through it
	glm::vec3 nearPoint {0.0f};
};

class HandSystemInterface
{
public:
	virtual ~HandSystemInterface() = default;

	enum class Side : uint8_t
	{
		Left,
		Right,
		_Count
	};
	virtual bool Initialize() noexcept = 0;
	[[nodiscard]] virtual std::array<entt::entity, static_cast<size_t>(Side::_Count)> GetPlayerHands() const noexcept = 0;
	[[nodiscard]] virtual std::array<std::optional<glm::vec3>, static_cast<size_t>(Side::_Count)>
	GetPlayerHandPositions() const noexcept = 0;
	/// Each frame the hands catch up with their player's alignment once it has moved far enough, and blend their skin
	/// again as they go into or out of the player's influence. The point picked under the cursor and whether it is held
	/// (see hand_morph::NextPoint) are not read yet: the influence is tested at the hand's interaction point.
	virtual void UpdateAlignmentMorph(std::optional<map_coords::MapCoords> picked, bool holdPoint) = 0;

	/// Places the player hand for this frame.
	/// @param groundPoint point of the landscape under the cursor (nullopt when the cursor is in the sky).
	/// @param cameraForward camera view direction; the fingers point along it projected on the ground.
	/// @param gripping true while the land is gripped: the fingertips stay dug into the grab point.
	virtual void Place(std::optional<glm::vec3> groundPoint, glm::vec3 cameraForward, bool gripping,
	                   std::chrono::microseconds dt) noexcept = 0;

	/// Picks the object under the cursor ray and returns the point on the mouse ray where the hand goes this frame, at
	/// the distance of the surface under the cursor smoothed by the hand distance Zoomer. land is the landscape (or sea)
	/// point under the cursor, the hand's and the interface's. gripping: the land is held (camera drag), only the
	/// landscape counts.
	[[nodiscard]] virtual std::optional<glm::vec3> ResolveCursorPoint(const glm::vec3& origin, const glm::vec3& direction,
	                                                                  CursorLand land, bool gripping,
	                                                                  std::chrono::microseconds dt) noexcept = 0;
	/// The hand's state change, first in the frame's hand: the required state, the old state's exit, the new one's
	/// enter (the hide of the invisible state) and the start of the state blend. Called before ResolveCursorPoint and
	/// the interface's frame pass, which then see this frame's state
	virtual void PrepareState() noexcept = 0;
	/// The hand shown again, as a miracle's camera path's cleanup asks: a hand the invisible state hid is drawn again (as
	/// last placed, and its shadow with it) and the front end's pointer goes off, until that state is left; a shown hand
	/// is left as it is
	virtual void ShowAgain() noexcept {}
	/// Advances the hand animation (hh.HBN). mouseDelta is the cursor motion in pixels since the last frame.
	/// actionHeld: the action (right) button; pressing it over an object picks it up, releasing drops it.
	virtual void Update(std::chrono::microseconds dt, glm::vec2 mouseDelta, bool gripping, bool actionHeld) noexcept = 0;
	/// The Action button was double clicked this frame; the next Update takes it, in the idle hand in place of the
	/// action press (the leash's tie)
	virtual void ActionDoubleClick() noexcept = 0;
	/// The Action button's double click pressed the action this frame while it was already held; the next Update takes
	/// it as the action's press
	virtual void ActionPressedWhileHeld() noexcept {}
	/// Whether the grab button alone is held (not the middle button, which grips too), for the next Update
	virtual void SetGrabHeld([[maybe_unused]] bool held) noexcept {}
	/// A save's input reset: the action and the grip held now count as held from before, so the next Update takes no
	/// new press of them, and an Action press while held not yet taken is forgotten
	virtual void ForgetNewPresses([[maybe_unused]] bool actionHeld, [[maybe_unused]] bool gripping) noexcept {}
	/// The camera's edge turn has put the cursor back on its ring: the next time the hand's state is updated, the empty
	/// hand shows turning the camera and the hand's up stands towards the camera's focus
	virtual void TurnAtRingCursor() noexcept {}
	/// The action pressed with a spell seed in the hand, as the button's press does it: armed until the release, cast
	/// at once, kept casting while held, or failed. Until ReleaseSeedAction the hand's Update counts the action as held.
	/// None when nothing happened, or with no seed in the hand
	[[nodiscard]] virtual MagicSystemInterface::HandResult PressSeedAction() noexcept = 0;
	/// The action released with a spell seed in the hand, as the button's release does it: an armed seed is cast, one
	/// cast while held is let go. None when nothing happened
	[[nodiscard]] virtual MagicSystemInterface::HandResult ReleaseSeedAction() noexcept = 0;
	/// Object currently held by the player hand, if any.
	[[nodiscard]] virtual std::optional<entt::entity> GetHeldObject() const noexcept = 0;
	/// The hand lets go of the object as it does when something done with it says it leaves the hand: only while it is
	/// the hand's first object, its reactions made available again, the hand emptied without physics. Whether it did
	virtual bool ReleaseFromHand(entt::entity object) noexcept = 0;
	/// Whether a thing is marked as in the hand: the held object, until its throw from the hand takes the mark off just
	/// before the physics start, though the hand still lists it until the throw is applied
	[[nodiscard]] virtual bool IsInMagicHand(entt::entity object) const noexcept
	{
		const auto held = GetHeldObject();
		return held.has_value() && *held == object;
	}
	/// Whether a thing is in the hand's locked select (pressed and held on, from the start packet that took it until its
	/// end packet is applied, a scoop that took nothing included): a creature, a totem, a field, a fish farm or a pile
	[[nodiscard]] virtual bool IsInLockedSelect(entt::entity /*object*/) const noexcept { return false; }
	/// The object of the hand's locked select action, from the press until the select's end is sent (the debug readout)
	[[nodiscard]] virtual std::optional<entt::entity> GetLockedSelectObject() const noexcept { return std::nullopt; }
	/// Whether the hand's interface holds a locked select: the creature locked for the hand, or the interface's locked
	/// object (any locked select's, from its start packet until its end packet, or until the turn's pass ends it)
	[[nodiscard]] virtual bool HoldsLockedSelect() const noexcept { return false; }
	/// Whether the interface's flag that a creature is locked for its hand is set: from a creature's start packet until a
	/// creature's end packet, which a creature gone while locked never gets
	[[nodiscard]] virtual bool IsCreatureLockedForHand() const noexcept { return false; }
	/// The object under the hand as the interface keeps it for the frame: the object it kept as the hand's previous frame
	/// left it (copied as the hand's frame starts, before the cursor is looked under again), kept through an action in
	/// progress such as the land grip; none over the land, when a screen object takes the cursor, and once the object is
	/// destroyed or can no longer be interacted with. The camera's controls, which run before the hand's frame, read the
	/// object found two hand frames before
	[[nodiscard]] virtual std::optional<entt::entity> GetCursorObject() const noexcept = 0;
	/// The roots of uprooted trees falling to the ground, the newest first, as the frame's draw takes them
	[[nodiscard]] virtual std::vector<entt::entity> FallingRootsNewestFirst() const { return {}; }
	/// The hand takes the object (a spell seed from the magic code)
	virtual void PlaceObjectInMagicHand(entt::entity entity) noexcept = 0;
	/// The player who owned what the hand last picked up, recorded at the pick-up (the interface's own record, which
	/// every deposit of that interface carries); none until something records one
	[[nodiscard]] virtual std::optional<PlayerNames> GetSourceOwner() const noexcept = 0;
	/// Space in the hand (and no hand action locked)
	[[nodiscard]] virtual bool IsHandReadyForObject() const noexcept = 0;
	/// The held object leaves the hand with no velocity (packet 0x1D, thrown from the hand with no speed); a spell seed
	/// goes back to its worship site or is deleted
	virtual void ForceDropHeld() noexcept = 0;
	/// The action in progress ends (a seed that becomes ready ends its press)
	virtual void EndAction() noexcept = 0;
	// The physics of trees, dead trees and pots, which the physics class hooks call
	/// A tree or dead tree hitting a wood store turns into wood. False when it went into the store
	virtual bool TreeReactToImpact(entt::entity entity, ecs::PhysicsEntry& po) = 0;
	/// A tree's end of physics: planted again, or a DeadTree. The entity that stays
	virtual entt::entity TreeEndPhysics(entt::entity entity, ecs::PhysicsEntry& po) = 0;
	/// Every frame while a tree moves: its roots follow it
	virtual void TreeMoved(entt::entity entity) = 0;
	/// The sound of a tree put down gently on land
	virtual void TreeDropSound(entt::entity entity) = 0;
	/// A thrown pot or pile hitting a store or a pot of its type goes into it. False when it went
	virtual bool PotReactToImpact(entt::entity entity, ecs::PhysicsEntry& po, const ecs::ImpactInfo& impact) = 0;
	/// A pot's end of physics: a hand pot on land becomes a pile. The entity that stays, or entt::null. throwerPlayer:
	/// the pile is put down from the interface of the player its physics record names (PhysicsEntry::throwerPlayer: who
	/// threw it, directly or through what struck it); none: from no interface, for a pot knocked by what nobody threw, or
	/// one a particle system lets go of, which has no physics record to name one
	virtual entt::entity PotEndPhysics(entt::entity entity, std::optional<PlayerNames> throwerPlayer) = 0;
	/// A box (the escape menu, the SkipBox, a debug window) takes the input this frame: the action ends with its state's
	/// end, and the buttons the box took from the hand send nothing
	virtual void BoxTakesInput() noexcept = 0;
	/// The help system took the click (it cut a text short): the action ends as on a box's frame, with its state's end,
	/// and the press it ended sends no release to the hand. Unlike a box, the buttons stay and the hand goes on
	virtual void TextTakesClick() noexcept = 0;
	/// For a spell cast from this hand: the point under the hand, the hand, the camera's forward and the hand's velocity
	virtual void GetSpellInfo(glm::vec3& interfacePos, glm::vec3& handPos, glm::vec3& cameraForward,
	                          glm::vec3& velocity) const noexcept = 0;
	/// The hand's scale (set from its distance to the view)
	[[nodiscard]] virtual float GetHandScale() const noexcept = 0;
	/// The player hand's model position and matrix
	[[nodiscard]] virtual glm::mat4 GetHandMatrix() const noexcept = 0;
	/// The hand's reach (1800 to begin with), at most 1800; SET_INTERFACE_INTERACTION sets it (75 for JUST_GRAB)
	virtual void SetHandReach(float metres) noexcept = 0;
	[[nodiscard]] virtual float GetHandReach() const noexcept = 0;
	/// The game turns the hand has stayed still: its moves since it last moved, added up, still shorter than one unit.
	/// A creature looking at its player's camera stops once the hand has stayed still too long
	[[nodiscard]] virtual uint32_t GetStillTurns() const noexcept = 0;
	/// The object tapped or clicked in the last 15 s (the hand's HandClicked); entt::null when none or it no longer
	/// exists
	[[nodiscard]] virtual entt::entity GetClickedObject() const noexcept = 0;
	/// The interface's action point: the land or the object the hand is acting on, as the last draw or the action in
	/// progress left it; none until it is first set
	[[nodiscard]] virtual std::optional<glm::vec3> GetActionPoint() const noexcept = 0;
	/// The place the interface status was synced to at the last turn
	[[nodiscard]] virtual map_coords::MapCoords GetSyncedPlace() const noexcept = 0;
	/// The interface's object as it keeps it from frame to frame (the action collide's object): the object under the
	/// cursor while no action is in progress, kept through one; none without one
	[[nodiscard]] virtual std::optional<entt::entity> GetActionObject() const noexcept { return std::nullopt; }
	/// The interface's hand part, once a turn right after game_packets::DispatchQueuedPackets
	virtual void ProcessTurn() noexcept = 0;
	/// The hand's turn update, its hold part (step 28, magic::ProcessHandTurn): the hand lets go of an object that is
	/// no longer available, and forgets a released one that is gone
	virtual void GameTurnUpdate() noexcept = 0;
	/// The object the render hand holds, from the press until it is thrown; the status's GetHeldObject only from the
	/// 0x13. The draw's hand-held readers (shadows, reflection) ask this one
	[[nodiscard]] virtual std::optional<entt::entity> GetRenderHandObject() const noexcept = 0;
	/// The object the hand's shadow carries: the render hand's object from its pick-up or swap when it is drawn in the
	/// hand (a seed only with its magic's model drawn in the hand), until it is let go or the map is cleared. A load
	/// puts the object back in the hand without a pick-up, so the hand's shadow carries nothing then
	[[nodiscard]] virtual std::optional<entt::entity> GetShadowCarriedObject() const noexcept = 0;
	/// The spell seed whose effect plays in the drawn hand: from its power-up in the hand until it leaves the hand, is
	/// gone or its effect ends; none for a level with no effect in the hand, and none by default
	[[nodiscard]] virtual std::optional<entt::entity> GetSpellInHand() const noexcept { return std::nullopt; }
	/// The drawn hand as a save writes it; none from a hand that keeps no drawn hand
	[[nodiscard]] virtual std::optional<DrawnHandNow> GetDrawnHandNow() const noexcept { return std::nullopt; }
	/// A hand demo's record sets the hand's throw block (velocity, angular velocity, HandPos, angles) before its message
	virtual void SetThrowBlock(const std::array<float, 12>& block) noexcept = 0;
	/// At every land load: the last released object, the locked select and the apply gate; at a new game also the
	/// interface status (the synced hand, the turn motion, the last-sent values, the throw data and the record of who
	/// owned what the hand last picked up), which a land change keeps
	virtual void ResetTurnState(bool newGame) noexcept = 0;
	/// The map's clear's pass of the interface status, after ResetTurnState, with every thing of the last land deleted:
	/// the hand's movement once more, then what the hand keeps of its player's influence past the border (a new game's
	/// made afresh), the locked select let go, and a held object taken out of the hand with its out-of-hand calls (a
	/// seed's last seed type, its icon's charge, the hand's bracelets and tribe's ring)
	virtual void ProcessStatusAtClearMap([[maybe_unused]] bool newGame) noexcept {}
	/// The values of the interface status a save writes for the hand's player; none from a hand that keeps no status
	[[nodiscard]] virtual std::optional<SavedHandStatus> GetSavedStatus() const noexcept { return std::nullopt; }
	/// A saved game's load: the interface status made again with the saved values, the rest as a new status leaves
	/// them, then the action ended, as the load's interface starts in its normal state
	virtual void RestoreSavedStatus([[maybe_unused]] const SavedHandStatus& status) noexcept {}
	/// A saved game's load, after the status: the drawn hand holds its saved object again, as it was held, with no
	/// pick-up call
	virtual void RestoreSavedDrawnHand([[maybe_unused]] const SavedDrawnHand& drawn) noexcept {}
	/// A saved game's load: the drawn hand is put back where the save left it, the place it is put at without the lift a
	/// turning pose draws it with, whatever it holds
	virtual void RestoreSavedHandPlace([[maybe_unused]] glm::vec3 place) noexcept {}
	/// The synced hand's velocity, units per second (the landscape's hand wind reads it)
	[[nodiscard]] virtual glm::vec3 GetTurnHandVelocity() const noexcept = 0;
	/// The synced hand of this turn, as the player's interface status keeps it from the turn's start (nothing before
	/// any turn): what another player's mind reads as where the player is
	[[nodiscard]] virtual glm::vec3 GetTurnHand() const noexcept { return glm::vec3(0.0f); }
	/// The camera's eye the player's interface status keeps: the one the last hand and camera sync packet carried,
	/// applied at a turn's start (so the camera of a turn before), or the one over a new citadel; the origin until the
	/// first. None from a hand that keeps no status
	[[nodiscard]] virtual std::optional<glm::vec3> GetSyncedCameraPosition() const noexcept { return std::nullopt; }
	/// The player's new citadel is looked at: the interface status's camera looks down at `focus`, the citadel's place,
	/// from over it, and the synced hand of this turn is there, where the next turn's move is measured from
	virtual void LookAtCitadel([[maybe_unused]] glm::vec3 focus) noexcept {}
	/// The interface's action state, by the original's number (ecs::hand_validate), for the debug readouts
	[[nodiscard]] virtual int32_t GetActionStateNumber() const noexcept { return 0; }
	/// The grab's wait while the action state is the grab (13), for the debug readouts; none otherwise
	[[nodiscard]] virtual std::optional<GrabReadout> GetGrabReadout() const noexcept { return std::nullopt; }
	/// Whether the tied leash's rope took this frame's pick under the hand, for the debug readouts
	[[nodiscard]] virtual bool IsRopeUnderHand() const noexcept { return false; }
	/// The interface's hand state of the last turn: GET_HAND_STATE 413
	[[nodiscard]] virtual int32_t GetInterfaceHandState() const noexcept = 0;
	/// Once a turn, before the tooltips: the hand state GetInterfaceHandState (GET_HAND_STATE) and the tooltips read
	virtual void UpdateInterfaceHandState() noexcept = 0;
	/// From the «Did you know?» bubble's draw: a screen object under the mouse offers itself with its depth into the
	/// pending collide; the nearest wins (a tie keeps the first). While the hand grips one nothing changes and it
	/// returns true; else true when it was taken
	[[nodiscard]] virtual bool OfferScreenObject(uint32_t id, float depth) noexcept = 0;
	/// The screen object under the hand this frame (last frame's offer)
	[[nodiscard]] virtual std::optional<uint32_t> ScreenObjectUnderHand() const noexcept = 0;
	/// The screen object under the hand while the hand grips it (action state 17 BUBBLE GRIP, hand state 0x1D): the
	/// bubble scrolls with the mouse
	[[nodiscard]] virtual std::optional<uint32_t> DraggedScreenObject() const noexcept = 0;
	/// The interface's hover point: this frame's land under the cursor, none when the cursor finds no land (never an
	/// object)
	[[nodiscard]] virtual std::optional<glm::vec3> GetHoverLandPoint() const noexcept = 0;
	/// Objects thrown by the hand that are still in flight (the original's physics objects)
	[[nodiscard]] virtual std::vector<entt::entity> GetThrownObjects() const noexcept = 0;
	/// Animated global bone matrices of the player hand, or nullptr when hh.HBN is not loaded.
	[[nodiscard]] virtual const std::vector<glm::mat4>* GetBoneMatrices() const noexcept = 0;
	/// What the camera's helper icons by the hand read of the hand this frame: whether its state shows the camera icons
	/// (the empty hand and the camera's; holding something unless it scoops; not the creature's, the tug's, the totem's,
	/// an animation's, the temple's or a hidden hand), whether it is in its player's influence and whether there is
	/// something under it. A hand that is not the game's shows them, in the influence, over nothing
	struct CameraIconFacts
	{
		bool showsCameraIcons {true};
		bool inInfluence {true};
		bool overObject {false};
		/// How many turns' hand states held the red cross back: each new one holds it back for a quarter of a second
		uint32_t crossHoldBacks {0};
		/// The buttons a hand demo's mouse lights: the move and action presses the hand took, until what they started
		/// ended (hand_tricons::StepLitButtons)
		bool moveLit {false};
		bool actionLit {false};
	};
	[[nodiscard]] virtual CameraIconFacts GetCameraIconFacts() const noexcept { return {}; }
	/// Where the cursor's image is pinned, in the window's pixels from the top left: while the hand holds a totem, first
	/// where the mouse was, then on the hand. None while it is not pinned. The game draws no cursor image while the hand
	/// is shown, so the pin is seen only in the debug readout
	[[nodiscard]] virtual std::optional<glm::ivec2> GetCursorPin() const noexcept { return std::nullopt; }
	/// The hand's draw preparation stopped this frame after its state change (hidden, a box with the mouse, the interface
	/// inactive): the hand keeps its last pose and place. For the debug readout
	[[nodiscard]] virtual bool IsDrawPreparationStopped() const noexcept { return false; }
	/// The hand's draw this frame goes on past its mesh to its effects, what it keeps of its influence past the border
	/// and the spell in it (hand_detail::DrawsHandEffects)
	[[nodiscard]] virtual bool DrawsHandEffects() const noexcept { return false; }
	/// What DrawsHandEffects is decided by, as text, for the virtual influence's trace
	[[nodiscard]] virtual std::string DescribeHandEffectsDraw() const { return {}; }
	/// The front end's pointer is drawn at the mouse because the hand is hidden, with no box holding the mouse (a box
	/// draws its own)
	[[nodiscard]] virtual bool ShowsHiddenHandPointer() const noexcept { return false; }
	/// The hand's distance from the eye along the mouse ray (its distance zoomer), which does not move while the draw
	/// preparation is stopped. For the debug readout
	[[nodiscard]] virtual float GetHandDistance() const noexcept { return 0.0f; }
	/// The creature state's own distance from the eye along the mouse ray (its distance zoomer). For the debug readout
	[[nodiscard]] virtual float GetCreatureHandDistance() const noexcept { return 0.0f; }
	/// (debug) Whether the hand's land point stopped short of the land by the hand's own size this frame
	[[nodiscard]] virtual bool SubtractsHandSize() const noexcept { return false; }
	/// (debug) The distance from the eye to the offered creature's take point the holding hand took its scale from this
	/// frame, if it did
	[[nodiscard]] virtual std::optional<float> GetTakePointDistance() const noexcept { return std::nullopt; }
	/// The creature state's palm, the up its hand is turned by (the debug readout)
	[[nodiscard]] virtual glm::vec3 GetCreaturePalm() const noexcept { return glm::vec3(0.0f, 1.0f, 0.0f); }
	/// (debug) The empty hand's up as its normal state last eased it: the land's, or over a felt face the lean back from it
	[[nodiscard]] virtual glm::vec3 GetNormalUp() const noexcept { return glm::vec3(0.0f, 1.0f, 0.0f); }
	/// (debug) What the cursor's pick took this frame and its view depth; nothing when it took nothing
	[[nodiscard]] virtual std::optional<PickReadout> GetPickReadout() const noexcept { return std::nullopt; }
	/// (debug) The pick-up reaction the hand made last, 0 before any
	[[nodiscard]] virtual uint32_t GetPickUpReaction() const noexcept { return 0; }
	/// The temple state's own distance from the eye along the mouse ray (its distance zoomer). For the debug readout
	[[nodiscard]] virtual float GetCitadelHandDistance() const noexcept { return 0.0f; }
	/// The mouse ray's direction the hand was last placed along. For the debug readout
	[[nodiscard]] virtual glm::vec3 GetMouseRayDirection() const noexcept { return {0.0f, 0.0f, 1.0f}; }
	[[nodiscard]] virtual std::vector<std::string> GetAnimationNames() const noexcept = 0;
	[[nodiscard]] virtual const std::string& GetCurrentAnimation() const noexcept = 0;
	/// The clip's time and its lean ranges' times as the hand last filled its bones, in ms, none where it did not lean
	struct ClipTimes
	{
		int32_t clipMs {0};
		std::optional<int32_t> sidewaysMs;
		std::optional<int32_t> forwardsMs;
	};
	/// For the debug readout
	[[nodiscard]] virtual ClipTimes GetClipTimes() const noexcept { return {}; }
	/// The drawn pose's bones in the world, as the hand last finished and blended them; none before the first
	[[nodiscard]] virtual const std::vector<glm::mat4>* GetWorldBoneMatrices() const noexcept { return nullptr; }
	/// Forces a C node for debugging; an empty name returns control to the gameplay state machine.
	virtual void SetAnimationOverride(const std::string& name) noexcept = 0;
	/// The hand plays `clip` once, pinned upright at `point` (the play-animation state); a call
	/// during the clip moves the point and keeps the time
	virtual void StartFixedPosAnimation(const std::string& clip, glm::vec3 point) noexcept = 0;
};
} // namespace openblack::ecs::systems
