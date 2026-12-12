/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <functional>
#include <vector>

#include <glm/vec2.hpp>

#include "3D/MapCoords.h"
#include "CameraModel.h"
#include "CameraPan.h"
#include "CameraZones.h"
#include "Common/Zoomer.h"
#include "FightWatch.h"
#include "Help/HelpProfile.h"

class TestDefaultCameraModel;
class TestDefaultCameraModel_single_line_Test;

namespace openblack
{
class LandIslandInterface;
namespace ecs::systems
{
class PickingSystemInterface;
}

class DefaultWorldCameraModel final: public CameraModel, public camera::FightWatch
{
	enum class Mode : std::uint8_t
	{
		Cartesian,
		Polar,
		ArcBall,
		DraggingLandscape,
		FlyingToPoint,
	};

public:
	/// How big a fighter is across, for watching a fight: its radius
	using FighterRadius = std::function<float(entt::entity)>;

	/// The fighters' radii are the objects' own
	DefaultWorldCameraModel();
	explicit DefaultWorldCameraModel(FighterRadius fighterRadius);
	/// A camera taking over from another one keeps its pose: it looks from origin at focus, as it was left
	DefaultWorldCameraModel(glm::vec3 origin, glm::vec3 focus);
	~DefaultWorldCameraModel() final;

	std::optional<CameraInterpolationUpdateInfo> Update(std::chrono::microseconds dt, const Camera& camera) final;
	void HandleActions(std::chrono::microseconds dt) final;
	void SkipActions() final;
	void Restart() final;
	/// Leaving the citadel: started again as Reinitialise does, with no flight and no count of restarts
	void StartAgain(bool keepFight) final { Reinitialise(keepFight); }
	[[nodiscard]] bool MouseInUse() const final { return _mouseInUse; }
	/// The player's mode current again after a dual camera over it: started again as Restart, with a watched fight
	/// kept while both fighters are there, then a flight from `cameraOrigin` back to the view the camera had when this
	/// model last moved it, rising 0.1 per metre across the land
	void Resume(glm::vec3 cameraOrigin) final;
	/// A copy of this mode as it is, its view, its fight and the rest of its state, kept under a new player's mode
	[[nodiscard]] std::unique_ptr<CameraModel> KeptUnder() const final;
	void SetFlight(glm::vec3 origin, glm::vec3 focus) final;
	void PlaceAt(glm::vec3 origin, glm::vec3 focus) final;
	/// Finds again how far ahead the land is from the view the camera shows, as a press of the mouse does, and returns
	/// it: the single tap of the temple key looks that far ahead
	float RefreshClickDistance(const Camera& camera);
	/// A flight to a place that rises over the land by its own share of the way across: the temple and realm keys' 0.4,
	/// the single tap's 0 (SetFlight's flights rise 0.3)
	void FlyToPlace(glm::vec3 origin, glm::vec3 focus, float rise);
	/// The camera's woosh G_Woosh_01..04 (the flights to a place, the double click's and the watched fight's)
	static void PlayWoosh();
	[[nodiscard]] glm::vec3 GetTargetOrigin() const final;
	/// Whether the last update's camera input counted for the camera help (any camera input, the land grip, the middle
	/// button or both buttons): a followed bookmark is no longer followed after it
	[[nodiscard]] bool InputCountsForHelp() const { return _dragCountsForHelp; }
	/// Whether the camera drops every control until all are let go: a drag given up, or the fence that put it back
	[[nodiscard]] bool DropsControls() const { return _dragGivenUp || _fenceHeldBack; }
	[[nodiscard]] glm::vec3 GetTargetFocus() const final;
	/// The last change the map disc's step made to the origin (when it did not bring it back) and to the focus by
	/// rounding them, for the debug window
	struct MiddleRounding
	{
		glm::vec3 origin {0.0f};
		glm::vec3 focus {0.0f};
	};
	[[nodiscard]] const MiddleRounding& GetLastMiddleRounding() const { return _lastMiddleRounding; }
	/// How far the largest move last held the origin back, and how many frames it has held, for the debug window
	struct HeldMove
	{
		float heldBack {0.0f};
		uint32_t frames {0};
	};
	[[nodiscard]] const HeldMove& GetLastHeldMove() const { return _lastHeldMove; }
	/// How far the point a turn turns about last was from where the camera looked as that frame began, and in how many
	/// frames the two were apart, for the debug window
	struct TurnPoint
	{
		float apart {0.0f};
		uint32_t frames {0};
	};
	[[nodiscard]] const TurnPoint& GetLastTurnPoint() const { return _lastTurnPoint; }
	/// What the land probe last did: how many of its points pushed the camera, how many off a dome, how many cylinders
	/// pushed it, how many exclusions were near, and in how many frames it has pushed, for the debug window
	struct GroundKeep
	{
		uint8_t points {0};
		uint8_t onDomes {0};
		uint8_t cylinders {0};
		size_t nearby {0};
		uint32_t frames {0};
	};
	[[nodiscard]] const GroundKeep& GetLastGroundKeep() const { return _lastGroundKeep; }
	/// What the camera help heard of the player's controls in the last update, for the debug window
	struct HelpHeard
	{
		/// The update had the controls of its own frame; not when they were skipped as the frame began (a script's
		/// camera, a hand demo or a camera path had the camera) or the model had just been given the camera
		bool controls {false};
		/// Where the frame's camera input came from, as the camera help's input mask (help_profile::CameraInput)
		uint32_t inputs {0};
		/// The reports of the player's turn, tilt and zoom
		help_profile::PlayerCameraReports reports;
	};
	[[nodiscard]] const HelpHeard& GetLastHelpHeard() const { return _lastHelpHeard; }
	/// The frames whose controls were not read (a script's camera, a hand demo or a camera path had the camera, or the
	/// model was handed it), in which nothing read before moves the camera, for the debug window
	[[nodiscard]] uint32_t GetFramesWithoutControls() const { return _framesWithoutControls; }
	/// The time the camera's easing has run since it last started again (a new camera, a fight's watch, a flight's start
	/// or its last leg), and the time since the flight began, for the debug window
	[[nodiscard]] std::chrono::microseconds GetEasingTime() const { return _elapsedTime; }
	[[nodiscard]] float GetFlightSeconds() const { return _flightSeconds; }
	/// How many times the end of a script's camera control made the player's camera again, and the game turn of the last,
	/// for the debug window
	struct Restarts
	{
		uint32_t count {0};
		uint32_t lastTurn {0};
	};
	[[nodiscard]] const Restarts& GetRestarts() const { return _restarts; }
	/// The push scroll (edge_scroll), for the debug window: whether it works, the camera's own cursor, whether the
	/// pointer is inside the screen each way, and the speed across, up and down and the turn
	struct EdgeScrollState
	{
		bool enabled {false};
		glm::ivec2 cursor {0, 0};
		bool insideX {true};
		bool insideY {true};
		glm::vec3 speed {0.0f};
	};
	[[nodiscard]] EdgeScrollState GetEdgeScroll() const;
	[[nodiscard]] HandCues GetHandCues() const final;
	[[nodiscard]] std::optional<ScreenCentre> GetScreenCentre() const final;
	[[nodiscard]] camera::FightWatch* GetFightWatch() final { return this; }
	[[nodiscard]] const camera::FightWatch* GetFightWatch() const final { return this; }

	// Watching a creature fight
	void StartFight(entt::entity fighterA, entt::entity fighterB, glm::vec3 arenaCentre, float arenaRadius,
	                entt::entity arena) final;
	void EndFightNow() final;
	void EndFight() final;
	[[nodiscard]] bool IsWatchingFight() const final { return _fight.watching; }
	/// While it watches a fight in an arena, the player can gesture as the camera turns round the fighters
	[[nodiscard]] bool LetsPlayerGestureWhileMoving() const final { return _fight.watching && _fight.arena.has_value(); }
	[[nodiscard]] std::optional<entt::entity> GetWatchedFighter() const final
	{
		return _fight.watching && _fight.arena.has_value() ? std::optional(_fight.arena->fighterA) : std::nullopt;
	}
	[[nodiscard]] bool WantToQuitFight(glm::vec3 arenaCentre, float arenaRadius) const final;
	/// Where a drag of the land takes the camera, stopped 3 short of the land in its way from the camera at the grip,
	/// or of the sea where that line meets it within 7500 across from the drawn camera
	[[nodiscard]] static camera_pan::CameraPlace StopPanShortOfLand(const ecs::systems::PickingSystemInterface& picking,
	                                                                const camera_pan::CameraPlace& place,
	                                                                glm::vec3 originAtGrip, glm::vec3 drawnCamera);

private:
	void UpdateCameraInterpolationValues(const Camera& camera);
	void UpdateRaycastHitPoints(const Camera& camera);
	void UpdateFocusDistance();
	/// Follows a drag of the land while it is held: what it turns into, from where it was pressed and how the mouse
	/// moves
	void HandleDrag(bool held);
	/// Leaves the camera as a frame with nothing held leaves it: no turn, tilt, zoom or move, the land let go of, no hold,
	/// no self-tilt and the mode of a frame without input
	void DropControls();
	/// What the drag of the land does once it is decided: pans, turns the camera round the edge with the cursor held on
	/// a ring, or tilts it. Gives the mode the camera takes for it; until it is decided, the camera stays put
	[[nodiscard]] Mode FollowDrag();
	/// The height the mouse controls measure by, the cinema bars' picture's while they are in
	[[nodiscard]] static int ViewHeight(glm::ivec2 screenSize);
	/// The game runs in a window, which brings the hints of the very bottom and the top nearer the middle
	[[nodiscard]] static bool Windowed();

	/// A frame that tilts the camera (outside the turn about the mouse) puts it back where it was heading at the frame's
	/// start
	void UpdateMode(const Camera& camera, glm::vec3 eulerAngles, float zoomDelta, glm::uvec2 mouseCurrent,
	                glm::vec3 originAtFrameStart);
	void UpdateModeCartesian();
	void UpdateModePolar(glm::vec3 eulerAngles, bool recalculatePoint);
	void UpdateModeArcBall(glm::vec3 eulerAngles, glm::u16vec2 mouseCurrent, float xFov);
	/// Drags the land gripped, or gives the drag up when the land was gripped too far ahead
	/// @return The drag was given up this frame
	bool UpdateModeDragging(const Camera& camera, glm::u16vec2 mouseCurrent);
	/// The double click's flight to the object under the hand, else to the island's land under the mouse. After a drag
	/// given up it goes to the same point, 1000 from it, keeping the camera's heading, with the pitch held between pi / 8
	/// and 10 pi / 21.
	void UpdateModeFlying(glm::vec3 eulerAngles, bool afterGivenUpDrag = false);
	/// The camera help's report of the double click's flight, on an object or on the land, also made by the flight after
	/// a drag given up
	static void ReportFlightToHand(bool onObject);
	/// The map position of the object under the hand, none without one
	[[nodiscard]] static std::optional<map_coords::MapCoords> ObjectUnderHand();
	/// The creature under the hand, anyone's, that a double click's flight then follows
	[[nodiscard]] static std::optional<entt::entity> CreatureUnderHand();
	/// Where the clear view goes, from the view the camera has as Ctrl and Shift are pressed
	void PlanClearView();
	/// The object the clear view looks at, while it is there: its place on the land
	[[nodiscard]] static std::optional<glm::vec3> ClearViewObjectPlace(entt::entity object);

	/// A flight from the camera's current origin to a new place, through the middle point CharterFlight makes with the
	/// rise, and the woosh when the new place is farther than 100 x 1.5
	void FlyTo(const LandIslandInterface& land, glm::vec3 origin, glm::vec3 focus, float rise);
	/// Restart's and Resume's start again: with `keepFight` a watched fight whose fighters are both there is kept
	void Reinitialise(bool keepFight);
	/// Both fighters of the watched fight's arena are there
	[[nodiscard]] bool FightersThere() const;

	/// The features the scripts allow, less the double click's flight while a fight is watched
	[[nodiscard]] uint32_t CameraFeatures() const;
	/// A watched fight's time running out after it is over, and its arena going
	void UpdateFightWatch(std::chrono::microseconds dt);
	/// Whether the land is dragged away from the arena long enough after the last flight to stop watching
	[[nodiscard]] bool DraggedAwayFromFight() const;
	/// Turns the camera's watch round the fighters this frame, after the player's turn and tilt; false, and nothing
	/// moved, without both fighters
	bool FollowFight(float zoomDelta, float seconds);

	/// Updates the model's focus point parameters after a change in position or focus point of view; the distance ahead is
	/// taken from the origin, and moved towards the focus distance by the pitch from the origin to the focus
	void UpdateFocusPointInteractionParameters(glm::vec3 origin, glm::vec3 focus, const Camera& camera);
	/// Modifies the given Euler angles based on the rotate Around and keyboard Move Deltas for rotation and zoom.
	/// @param eulerAngles A reference representing Euler angles (yaw, pitch, roll) to be adjusted. Roll is always 0.
	void TiltZoom(glm::vec3& eulerAngles, float scalingFactor, float zoomDelta);
	/// How far a unit of zoom input moves the camera, growing with the camera's height above its focus
	[[nodiscard]] float GetZoomScale() const;
	/// Computes the harmonic mean of the distances from a point of origin to a set of points determined by raycasting in screen
	/// space.
	///
	/// The function casts 16 rays from the center of the screen to vertically distributed points on the screen.
	/// The harmonic mean of these distances is then calculated by averaging their reciprocals and taking the reciprocal of that
	/// average.
	///
	/// @return The harmonic mean of the distances from the origin to each hit point.
	[[nodiscard]] float GetVerticalLineInverseDistanceWeighingRayCast(const Camera& camera, glm::vec3 origin) const;

	void ComputeDistanceFromBoundY();
	/// The lowest height, the map's disc and the largest move, after the fence: the fence having put the camera back
	/// counts as the origin adjusted, as theirs do. The largest move holds the origin to its distance from where it was
	/// heading at the frame's start only when `holdsMove` (not in a frame that sets a flight, orbits a watched fight or
	/// zooms)
	bool ConstrainCamera(std::chrono::microseconds dt, const Camera& camera, bool putBackByFence, float groundAtFrameStart,
	                     bool keepsFocus, glm::vec3 originAtFrameStart, bool holdsMove);
	/// The lowest height and the slide under the highest, from the land under the camera before the frame's moves, then
	/// what it looks at set again along its view unless the frame keeps it
	/// @return Whether the camera was lifted or slid.
	bool ConstrainAltitude(float groundAtFrameStart, bool keepsFocus);
	/// Corrects distance of the camera from the island
	/// @return If a modification to the camera position was applied.
	bool ConstrainDisc();
	/// Outside the zones' fence the camera is put back inside it, what it looks at and the point it turns about moving
	/// with it; it shakes, sounds out of bounds and drops the controls until they are let go (except while turning by a
	/// drag round the edge, which it is put further in for). Also gives the scripts' inclusion distance. Whether it
	/// was put back
	bool KeepInsideFence(glm::vec3 originAtFrameStart, const Camera& camera);
	/// Before the fence, with the exclusions near where the camera was heading at the frame's start (the zones' and the
	/// domes over the creatures and temples): out of the cylinders while the zones keep the camera out of their
	/// exclusions, then off the land and the domes by the land probe (camera_zones::PushOffTheGround), each push a hit of
	/// the ground or an exclusion for the camera help in a frame of the player's input. Whether it was pushed
	bool KeepOffTheGround(glm::vec3 originAtFrameStart);
	/// The exclusions the camera is kept out of: the zones', then the domes the game puts over things
	[[nodiscard]] static std::vector<camera_zones::Exclusion> CameraExclusions(const camera_zones::Zones& zones);

	[[nodiscard]] glm::vec3 GetTargetForwardVector() const;

	[[nodiscard]] std::optional<CameraInterpolationUpdateInfo>
	ComputeUpdateReturnInfo(bool originHasBeenAdjusted, bool focusMoved, std::chrono::microseconds t);

	Mode _mode = Mode::Cartesian;
	Mode _modePrev = _mode;

	// Values from camera state where the camera has interpolated to.
	glm::vec3 _currentOrigin = glm::vec3(0.0f, 0.0f, 0.0f);
	glm::vec3 _currentFocus = glm::vec3(0.0f, 0.0f, 0.0f);

	// Values from target camera state which the camera may interpolate to. Not the current camera state.
	glm::vec3 _targetOrigin = glm::vec3(0.0f, 0.0f, 0.0f);
	glm::vec3 _targetFocus = glm::vec3(0.0f, 0.0f, 0.0f);
	float _arcBallRadius = 0.0f;

	std::optional<glm::vec3> _screenSpaceMouseRaycastHit;
	std::optional<glm::vec3> _screenSpaceMouseRaycastHitAtClick;
	std::optional<glm::vec3> _screenSpaceCenterRaycastHit;
	/// The map position of the object under the hand as the flight of this frame starts, which it goes to
	std::optional<map_coords::MapCoords> _doubleClickObject;
	/// The creature the double click's flight follows once it is set, unless it watches a fight instead
	std::optional<entt::entity> _doubleClickCreature;

	// State of input Action
	glm::vec3 _rotateAroundDelta = glm::vec3(0.0f, 0.0f, 0.0f);
	glm::vec2 _keyBoardMoveDelta = glm::vec2(0.0f, 0.0f);
	std::optional<glm::vec3> _handPosition;

	float _focusDistance = 0.0f;
	/// This frame's update set a flight, which the largest move does not hold
	bool _flightSetThisFrame {false};
	float _distanceFromBoundY = 0.0f;

	// Estimate of camera to island geometry
	float _averageIslandDistance = 0.0f;

	// Updated at the start of a click+drag or keyboard input
	// Only useful for interaction.
	float _originFocusDistanceAtInteractionStart = 0.0f;
	glm::vec3 _originToHandPlaneNormal = glm::vec3(0.0f, 0.0f, 0.0f);
	glm::vec3 _originAtClick = glm::vec3(0.0f, 0.0f, 0.0f);
	float _alignmentAtInteractionStart = 0.0f;
	glm::vec3 _focusAtClick = glm::vec3(0.0f, 0.0f, 0.0f);
	glm::u16vec2 _mouseAtClick = glm::u16vec2(0.0f, 0.0f);
	std::chrono::microseconds _elapsedTime = std::chrono::microseconds::zero();
	std::optional<FlightPath> _flightPath;

	/// What the camera lets the player do, as the scripts allow it, read where the controls and the update use it
	uint32_t _features {camera_drag::k_DefaultFeatures};
	/// The camera hints where the cursor is, with nothing dragged
	uint32_t _tricons {camera_drag::tricon::k_Idle};
	/// What the helper icons by the hand are picked from this frame, once the controls are handled
	hand_tricons::WorldCameraFrame _iconFrame;
	/// A drag of the land, what it turns into, and where the cursor is held dragging round the edge
	bool _dragging {false};
	camera_drag::DragClassifier _drag;
	glm::ivec2 _ringCursor {0, 0};
	/// The turn (x) and the tilt (y) inputs a drag round the edge or up and down gave this frame, which the camera help
	/// does not count as the player's turning and tilting
	glm::vec2 _dragTurnAndTilt {0.0f, 0.0f};
	/// Where the land was gripped as the drag was pressed: the camera then, the cursor, the plane the land is dragged
	/// across, whether there was land under the cursor and how far ahead it was
	struct LandGrip
	{
		glm::vec3 origin;
		glm::vec3 focus;
		glm::u16vec2 cursor;
		camera_pan::GripPlane plane;
		bool land;
		float depth;
	};
	std::optional<LandGrip> _landGrip;
	/// A drag gripping land too far ahead was given up: every control is dropped until all are let go
	bool _dragGivenUp {false};
	/// The fence put the camera back: every control is dropped until all are let go
	bool _fenceHeldBack {false};
	/// Whether this frame's limits moved what the camera looks at (the probe's push away from it, the fence, the focus
	/// fix of a flight or fight, the slide under the highest, the map's disc): the easing doubles for it
	bool _limitsMovedFocus {false};
	/// This frame moves the camera, or the grip, the middle button or both buttons are held with the mouse moved more
	/// than 2 pixels: only then does a pan count as a drag for the camera help
	bool _dragCountsForHelp {false};
	/// The controls were read for this frame's update, and where the frame's input came from as the camera help's input
	/// mask. The camera help hears them in that update only: not in a later one when the controls were skipped
	bool _controlsRead {false};
	uint32_t _helpInputs {0};
	/// What the camera help heard in the last update, for the debug window only
	HelpHeard _lastHelpHeard;
	/// The frames whose controls were not read, for the debug window only
	uint32_t _framesWithoutControls {0};
	/// The updates since the camera was last placed (a load, a restart), for the trace's camera line every 300 of them
	uint32_t _traceFrames {0};
	/// The restarts at the end of a script's camera control, for the debug window only
	Restarts _restarts;
	/// What the map disc's step last rounded, for the debug window only
	MiddleRounding _lastMiddleRounding;
	HeldMove _lastHeldMove;
	TurnPoint _lastTurnPoint;
	GroundKeep _lastGroundKeep;
	/// Both buttons turn the camera once the mouse has moved far enough across
	camera_drag::TwoButtonTurn _twoButtonTurn;
	/// How far the clear view of Ctrl and Shift held together has come, easing in and out over half a second
	Zoomer _clearView;
	/// The clear view's two views: the camera's as it began, and the close view of the object under the hand as it
	/// began, else of the hand's point, which needs the hand over the land; the distance, heading and pitch it is seen
	/// from
	struct ClearViewPlan
	{
		glm::vec3 fromOrigin {0.0f};
		glm::vec3 fromFocus {0.0f};
		/// The object under the hand as the clear view began, followed while it is there and let go of once it is gone
		std::optional<entt::entity> object;
		std::optional<glm::vec3> point;
		float distance {0.0f};
		float heading {0.0f};
		float pitch {0.0f};
		std::optional<glm::vec3> toOrigin;
		glm::vec3 toFocus {0.0f};
	};
	ClearViewPlan _clearViewPlan;
	/// Where the clear view put the hand this frame: on its object's place on the land, while it follows one
	std::optional<glm::vec3> _clearViewHandPlace;
	/// The camera tilts itself towards the self-tilting pitch this frame; the player's own tilt was dropped for it
	bool _autoTilting {false};
	/// Nothing is gripped and nothing is done with the camera this frame
	bool _idleMouse {true};
	/// Time spent handling the controls, for timing the start of a drag
	std::chrono::microseconds _controlsTime {std::chrono::microseconds::zero()};
	/// The land is gripped, this frame and the one before, and gripped with no other camera control this frame
	bool _gripping {false};
	bool _grippedBefore {false};
	bool _gripOnly {false};
	/// The land gripped as the frame's input mask gives it, the middle button and both buttons letting go of it
	/// (HandCues::landGripped)
	bool _landGripped {false};
	/// The land is gripped with a turn, tilt or zoom of the camera this frame: the camera turns about the land under
	/// the cursor and the drag waits, to start again once the other input stops (camera_drag::GripWithCameraInput)
	bool _gripWithCameraInput {false};
	/// The helper icons the movement keys' modifiers offer this frame, as camera_drag::tricon
	uint32_t _keyIconHints {0};
	/// The push scroll (edge_scroll): the speed across, up and down and the turn, the camera's own cursor that runs on
	/// past the screen's edges, whether the pointer was inside the screen each way at the last update, and whether a
	/// mouse button of the camera's was held as the controls were read
	glm::vec3 _edgeScrollSpeed {0.0f};
	glm::ivec2 _edgeCursor {0, 0};
	bool _edgeInsideX {true};
	bool _edgeInsideY {true};
	bool _cameraButtonsHeld {false};
	/// The mode's mouse status at its last update was not none (MouseInUse)
	bool _mouseInUse {false};
	/// The push scroll works now: the profile's push scrolling, the camera help's edge scroll feature, full screen
	[[nodiscard]] bool EdgeScrollEnabled() const;
	/// A frame's push of the mouse past the screen's edge, as the controls are read (before the land's grip of the frame)
	void PushEdgeScroll(float seconds);
	/// An update's move and turn by the push scroll's speed, and its dying away
	void UpdateEdgeScroll(const Camera& camera, glm::vec3& eulerAngles, float seconds);
	/// Seconds since the camera's last flight began, which a drag away from a watched fight waits for. A short double
	/// click flight starts it at 0.75 and the flight after a drag given up at 0.01
	float _flightSeconds {0.0f};

	/// A fight the camera watches: the fighters and their arena; how far out (in the second fighter's radii), turned and
	/// tilted the camera is; how long it lingers once the fight is over; how long it has been over an arena; and
	/// whether the fight is on, over and lingering, or ended. The focus and the turn follow the fighters, set at once on
	/// the first frame
	enum class FightStatus : uint8_t
	{
		On,
		Lingering,
		Ended,
	};
	struct FightArena
	{
		entt::entity fighterA;
		entt::entity fighterB;
		glm::vec3 centre;
		float radius;
		/// The arena as a thing of the game's list, which the watch asks is still available
		entt::entity thing;
	};
	struct FightWatchState
	{
		bool watching {false};
		std::optional<FightArena> arena;
		float yaw {0.0f};
		float pitch {0.0f};
		float distance {0.0f};
		int32_t lingerLeftMs {0};
		int32_t overArenaMs {0};
		FightStatus status {FightStatus::On};
		bool firstFrame {false};
		/// The seconds the camera takes to the orbit's place this frame; 0 when the orbit did not run
		float easeSeconds {0.0f};
		Zoomer turn;
		Zoomer3 focus;
	};
	FightWatchState _fight;
	FighterRadius _fighterRadius;

	// For unit testing
	friend TestDefaultCameraModel;
	friend TestDefaultCameraModel_single_line_Test;
};
} // namespace openblack
