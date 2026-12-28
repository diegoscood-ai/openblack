/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "Camera.h"

#include <algorithm>
#include <chrono>
#include <span>
#include <string>

#include <entt/core/hashed_string.hpp>

#include "3D/CameraPath.h"
#include "3D/LandIslandInterface.h"
#include "3D/TempleInteriorInterface.h"
#include "Camera/BookmarkPulse.h"
#include "Camera/Camera.h"
#include "Camera/CameraChecks.h"
#include "Camera/CameraDrag.h"
#include "Camera/CameraHelp.h"
#include "Camera/CameraModeStack.h"
#include "Camera/CameraModel.h"
#include "Camera/CameraPathControl.h"
#include "Camera/CameraZones.h"
#include "Camera/DefaultWorldCameraModel.h"
#include "Camera/FieldOfView.h"
#include "Camera/KeyboardMoveSpeed.h"
#include "Camera/PlayerCameraScript.h"
#include "Camera/ScriptCamera.h"
#include "Camera/TempleCameraModel.h"
#include "ECS/CameraDomes.h"
#include "ECS/Components/CameraBookmark.h"
#include "ECS/Registry.h"
#include "ECS/Systems/CameraBookmarkSystemInterface.h"
#include "ECS/Systems/CameraPathSystemInterface.h"
#include "ECS/Systems/CameraStackInterface.h"
#include "ECS/Systems/CameraZoneSystemInterface.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "ECS/Systems/LeashSystemInterface.h"
#include "GameClock.h"
#include "Gui/HandToolTipRules.h"
#include "Help/HelpProfile.h"
#include "Input/GameActionMapInterface.h"
#include "Input/GameCursor.h"
#include "Input/InterfaceActive.h"
#include "Locator.h"
#include "Particles/LightSheet.h"
#include "Particles/Rules/Forest.h"
#include "Resources/ResourcesInterface.h"

namespace openblack::debug::gui
{

namespace
{
const char* TopName(camera_checks::Top top)
{
	switch (top)
	{
	case camera_checks::Top::Player:
		return "the player's";
	case camera_checks::Top::Follow:
		return "Creature Mode's follow";
	case camera_checks::Top::Path:
		return "a placed path";
	case camera_checks::Top::Interaction:
		return "the creature interaction's camera";
	case camera_checks::Top::Dual:
		return "a dual camera";
	case camera_checks::Top::Script:
		return "a script's camera mode";
	case camera_checks::Top::Dance:
		return "the dance camera";
	}
	return "unknown";
}

const char* KindName(camera_stack::StackedMode::Kind kind)
{
	using Kind = camera_stack::StackedMode::Kind;
	switch (kind)
	{
	case Kind::Script:
		return "a script's camera mode";
	case Kind::Dual:
		return "a dual camera";
	case Kind::Interaction:
		return "the creature interaction's camera";
	case Kind::Player:
		return "a new player's mode";
	case Kind::Path:
		return "a placed path";
	case Kind::Follow:
		return "Creature Mode's follow";
	case Kind::Dance:
		return "the dance camera";
	}
	return "unknown";
}
} // namespace

Camera::Camera() noexcept
    : Window("Camera", ImVec2(50.0f, 25.0f))
    , _selectedCameraPath(entt::hashed_string("cam"))
{
}

void Camera::Draw() noexcept
{
	// The cursor the middle button's turn or both buttons hold, and the game's cursor the hand is drawn at, which stays
	// with it while it is held
	if (Locator::gameActionSystem::has_value())
	{
		const auto& actions = Locator::gameActionSystem::value();
		const auto held = actions.GetMousePosition();
		const auto game = input::GameCursor();
		ImGui::Text("Cursor held: %s at (%u, %u), the hand's cursor (%d, %d)", actions.IsCursorFrozen() ? "yes" : "no", held.x,
		            held.y, game.x, game.y);
	}
	// The zones' fence the player's camera is kept inside: the file, the inclusion distance the scripts read and how
	// many times the camera was put back
	{
		const auto& script = player_camera::Get();
		const bool zones = Locator::cameraZoneSystem::has_value();
		ImGui::Text("Camera zone: %s, fence %s, inclusion distance %g, put back %u times",
		            zones && !Locator::cameraZoneSystem::value().GetFileName().empty()
		                ? Locator::cameraZoneSystem::value().GetFileName().c_str()
		                : "none",
		            zones && Locator::cameraZoneSystem::value().GetZones().fenceOn ? "on" : "off",
		            static_cast<double>(script.inclusionDistance), script.fenceHits);
		// The force field along the fence: its brightest point, and a pulse of light where the camera is, as a hit makes
		if (zones)
		{
			auto& zoneSystem = Locator::cameraZoneSystem::value();
			if (const auto* field = zoneSystem.GetForceField(); field != nullptr)
			{
				const auto lit = std::span(field->Strengths()).first(field->Points().size());
				const float brightest = lit.empty() ? 0.0f : std::ranges::max(lit);
				ImGui::Text("Force field: %zu points, brightest %.3f", lit.size(), static_cast<double>(brightest));
				if (Locator::camera::has_value() && ImGui::Button("Pulse the force field where the camera is"))
				{
					zoneSystem.PulseForceField(Locator::camera::value().GetModel().GetTargetOrigin());
				}
			}
		}
	}
	// How far the player's camera is from the map's middle across the ground, and the disc it is kept inside
	if (Locator::camera::has_value() && Locator::terrainSystem::has_value())
	{
		const auto disc = camera_zones::MapDiscFor(Locator::terrainSystem::value().GetCellsPerSide());
		const auto across = camera_zones::AcrossFromMiddle(disc, Locator::camera::value().GetModel().GetTargetOrigin());
		ImGui::Text("Camera across the ground from the map's middle: %.1f, kept within %.0f", static_cast<double>(across),
		            static_cast<double>(disc.radius));
		// The disc's step rounds the origin and the focus every frame; its last change of them
		if (const auto* world = dynamic_cast<const DefaultWorldCameraModel*>(&Locator::camera::value().GetModel()))
		{
			const auto& rounding = world->GetLastMiddleRounding();
			ImGui::Text("Last rounding through the map's middle: origin (%g, %g, %g), focus (%g, %g, %g)",
			            static_cast<double>(rounding.origin.x), static_cast<double>(rounding.origin.y),
			            static_cast<double>(rounding.origin.z), static_cast<double>(rounding.focus.x),
			            static_cast<double>(rounding.focus.y), static_cast<double>(rounding.focus.z));
			// The largest move's step: how far it last held the origin back, and in how many frames it has
			const auto& held = world->GetLastHeldMove();
			ImGui::Text("Largest move: held back %.1f last, in %u frames", static_cast<double>(held.heldBack), held.frames);
			// A turn's point: how far the point it turns about last was from where the camera looked, and in how many
			// frames
			const auto& turn = world->GetLastTurnPoint();
			ImGui::Text("Turn's point: %.2f from the view last, in %u frames", static_cast<double>(turn.apart), turn.frames);
			// The land probe and the cylinders: what last pushed the camera, of how many exclusions near it, and the
			// domes over the creatures and temples there are
			const auto& kept = world->GetLastGroundKeep();
			const size_t domes = Locator::entitiesRegistry::has_value()
			                         ? ecs::camera_domes::Exclusions(Locator::entitiesRegistry::value()).size()
			                         : 0;
			ImGui::Text("Kept off the ground: %u probe points (on domes %u), %u cylinders, of %zu near, in %u frames; "
			            "%zu domes",
			            static_cast<unsigned>(kept.points), static_cast<unsigned>(kept.onDomes),
			            static_cast<unsigned>(kept.cylinders), kept.nearby, kept.frames, domes);
		}
	}
	// Inside the temple: how far the room's camera has come toward a close look, how far along the curve to it its aim
	// is in a room of pictures, and how long the camera was last given to ease onto its aim
	if (Locator::camera::has_value())
	{
		if (const auto* temple = dynamic_cast<const TempleCameraModel*>(&Locator::camera::value().GetModel()))
		{
			const float blend = temple->GetSubMeshZoom();
			ImGui::Text("Temple close look: %s, blend %.3f, aim along the curve %.3f, easing in %.3f s",
			            temple->IsLookingAtSubMesh() ? "looking" : "not looking", static_cast<double>(blend),
			            static_cast<double>(TempleCameraModel::CloseLookAlong(blend)),
			            static_cast<double>(temple->GetEaseTime()));
			// the main room's lean: its aim, and how far the lean from the screen's edges or the pool has ramped up
			ImGui::Text("Temple main room lean: aim %.3f, edge ramp %.3f", static_cast<double>(temple->GetLeanTarget()),
			            static_cast<double>(temple->GetEdgeRamp()));
		}
	}
	// What GET_CAMERA_POSITION would give the scripts now: the drawn camera, or the point outside the world inside the
	// citadel
	if (Locator::camera::has_value())
	{
		const auto read = script_camera::ReadCameraPoint(Locator::camera::value().GetOrigin(), game_clock::IsInsideCitadel());
		ImGui::Text("The scripts read the camera's position as (%g, %g, %g)", static_cast<double>(read.x),
		            static_cast<double>(read.y), static_cast<double>(read.z));
	}
	// Where the player's camera casts its rays to the land from: the view the camera's last update left, which a command
	// that put the camera since leaves where it was
	if (Locator::camera::has_value())
	{
		const auto& camera = Locator::camera::value();
		const auto kept = camera.GetKeptView().eye;
		ImGui::Text("The player's camera casts its rays from (%g, %g, %g)%s", static_cast<double>(kept.x),
		            static_cast<double>(kept.y), static_cast<double>(kept.z),
		            kept != camera.GetEye() ? ", not from the camera put since" : "");
	}
	// What POS_FIELD_OF_VIEW would give the scripts now for the camera's focus: never on the screen inside the citadel
	if (Locator::camera::has_value())
	{
		ImGui::Text("The scripts see the camera's focus on the screen: %s",
		            field_of_view::PosInView(Locator::camera::value().GetFocus()) ? "yes" : "no");
	}
	// What GAME_THING_CAN_VIEW_CAMERA would give the scripts now for player one's creature, at the 180 degrees the
	// scripts ask for
	if (Locator::camera::has_value() && Locator::leashSystem::has_value())
	{
		if (const auto creature = Locator::leashSystem::value().PlayersCreature(PlayerNames::PLAYER_ONE); creature.has_value())
		{
			ImGui::Text("Player one's creature can see the camera within 180 degrees: %s",
			            field_of_view::ThingCanViewCamera(*creature, 180.0f) ? "yes" : "no");
		}
	}
	DrawCameraHelp();
	DrawCameraControls();
	DrawBookmarks();
	DrawModeStack();
	if (!Locator::cameraPathSystem::has_value() || !Locator::resources::has_value())
	{
		ImGui::TextUnformatted("No camera path system");
		return;
	}
	auto& cameraPathSystem = Locator::cameraPathSystem::value();
	const float fontSize = ImGui::GetFontSize();
	ImGui::BeginChild("cameraPaths", ImVec2(fontSize * 10.0f, 0));

	const ImGuiWindowFlags flags = ImGuiWindowFlags_MenuBar;
	DrawCameraResourceList();
	ImGui::EndChild();
	ImGui::SameLine();
	ImGui::BeginChild("cameraPathControls", ImVec2(0, 0), ImGuiChildFlags_Borders, flags);
	if (ImGui::BeginMenuBar())
	{
		ImGui::TextUnformatted("Controls");
		ImGui::EndMenuBar();
	}
	if (ImGui::Button("Run"))
	{
		// Inside the temple a path is relative to the temple, so the camera starts from it
		if (Locator::temple::has_value() && Locator::temple::value().Active() && Locator::camera::has_value())
		{
			Locator::camera::value().SetOrigin(Locator::temple::value().GetPosition());
		}
		cameraPathSystem.Start(_selectedCameraPath);
	}
	ImGui::SameLine();
	if (ImGui::Button("Stop"))
	{
		cameraPathSystem.Stop();
	}
	ImGui::SameLine();
	const bool paused = cameraPathSystem.IsPaused();
	if (ImGui::Button(paused ? "Resume" : "Pause"))
	{
		if (paused)
		{
			cameraPathSystem.Play();
		}
		else
		{
			cameraPathSystem.Pause();
		}
	}

	DrawControls();
	DrawPlacedPath();
	DrawHandToolTip();
	ImGui::EndChild();
}

void Camera::DrawCameraHelp()
{
	if (!ImGui::CollapsingHeader("The camera help"))
	{
		return;
	}
	const auto yesNo = [](bool on) { return on ? "yes" : "no"; };
	// A double click waits here, through its button's letting go, until the camera takes it
	if (Locator::gameActionSystem::has_value())
	{
		const auto& actions = Locator::gameActionSystem::value();
		ImGui::Text("A double click waiting: %s", yesNo(actions.Get(input::UnbindableActionMap::DOUBLE_CLICK)));
		// Which press of its quick row the last double click was: the system pairs a row's presses two by two
		ImGui::Text("The last double click was press %u of its row", static_cast<unsigned>(actions.GetLastDoubleClickPress()));
		// The mouse's own movement this frame, without the jumps of the pointer the game put, and the pointer now
		const auto moved = actions.GetMouseDelta();
		const auto pointer = actions.GetPointerPosition();
		ImGui::Text("The mouse moved (%d, %d) this frame; the pointer is at (%d, %d)", moved.x, moved.y, pointer.x, pointer.y);
	}
	// What the player's camera told the camera help in its last update: whether that update had its own frame's
	// controls, where their input came from and what it reported
	const auto* world = Locator::camera::has_value()
	                        ? dynamic_cast<const DefaultWorldCameraModel*>(&Locator::camera::value().GetModel())
	                        : nullptr;
	if (world == nullptr)
	{
		ImGui::TextUnformatted("Another camera has the view: the player's camera tells the camera help nothing");
	}
	else if (const auto& heard = world->GetLastHelpHeard(); !heard.controls)
	{
		ImGui::TextUnformatted("Last update: no controls of its own frame (a script's camera, a hand demo or a camera path "
		                       "had the camera, or it had just been handed over), so nothing heard");
	}
	else
	{
		using help_profile::CameraInput;
		using help_profile::CameraReason;
		const auto from = [&heard](CameraInput input) { return (heard.inputs & static_cast<uint32_t>(input)) != 0; };
		ImGui::Text("Last update's input (0x%02X): keys %s, the land gripped %s, both buttons %s, the wheel %s, the middle "
		            "button %s",
		            heard.inputs, yesNo(from(CameraInput::Keyboard)), yesNo(from(CameraInput::MouseButton)),
		            yesNo(from(CameraInput::BothMouseButtons)), yesNo(from(CameraInput::WheelSpin)),
		            yesNo(from(CameraInput::WheelDown)));
		const auto made = std::span(heard.reports.reasons).first(heard.reports.count);
		const auto reported = [&made](CameraReason reason) { return std::ranges::find(made, reason) != made.end(); };
		ImGui::Text("Last update's reports: zoom %s, turn %s (right %s, left %s), tilt %s", yesNo(reported(CameraReason::Zoom)),
		            yesNo(reported(CameraReason::Rotate)), yesNo(reported(CameraReason::RotateCW)),
		            yesNo(reported(CameraReason::RotateCCW)), yesNo(reported(CameraReason::Pitch)));
	}
	// The counts the scripts read (GET_TOTAL_EVENTS): the game turns in which each happened
	if (Locator::scriptState::has_value())
	{
		using help_profile::Event;
		const auto turns = [](Event event) {
			return static_cast<double>(help_profile::TotalEvents(static_cast<int32_t>(event)).value_or(0.0f));
		};
		ImGui::Text("Turns counted: turn %g (right %g, left %g), tilt %g, zoom %g, drag %g", turns(Event::Rotate),
		            turns(Event::RotateCW), turns(Event::RotateCCW), turns(Event::Pitch), turns(Event::Zoom),
		            turns(Event::Drag));
		// the camera's middle on the land, from the turn's own test and from the land texts
		ImGui::Text("Turns counted: look at land %g", turns(Event::LookAtLand));
		// The clock the times since are read by, back to 0 at each map clear
		ImGui::Text("Help profile clock: %u ms", help_profile::AccumulatedTime());
	}
}

void Camera::DrawCameraControls()
{
	if (!ImGui::CollapsingHeader("The player camera's controls"))
	{
		return;
	}
	const auto* world = Locator::camera::has_value()
	                        ? dynamic_cast<const DefaultWorldCameraModel*>(&Locator::camera::value().GetModel())
	                        : nullptr;
	if (world == nullptr)
	{
		ImGui::TextUnformatted("Another camera has the view");
		return;
	}
	// The frames a script's camera, a hand demo or a camera path had the camera as they began, or the model was handed
	// it: no controls are read, and nothing read before moves the camera then
	ImGui::Text("Frames whose controls were not read: %u", world->GetFramesWithoutControls());
	// After a drag given up or at the fence every control but the wheel is dropped until a frame with none of them; the
	// zoom asked for in the last frame, the wheel's included
	const auto cues = world->GetHandCues();
	ImGui::Text("Held back after a drag given up or at the fence: %s, zoom asked for %g",
	            cues.icons.has_value() && cues.icons->blocked ? "yes" : "no",
	            cues.icons.has_value() ? static_cast<double>(cues.icons->zoom) : 0.0);
	// The land gripped as the hand's state reads it: the hand is in its camera state while it is
	ImGui::Text("Land gripped for the hand's camera state: %s", cues.landGripped ? "yes" : "no");
	// The end of a script's camera control makes the player's camera again: how many times, and the game turn of the last
	const auto& restarts = world->GetRestarts();
	ImGui::Text("Restarted on a script's camera end: %u times, the last in game turn %u", restarts.count, restarts.lastTurn);
	// The push scroll: on with the profile's push scrolling and the camera help's edge scroll feature, in full screen;
	// the camera's own cursor, which runs on past an edge the pointer stands at, and the speed it gives
	const auto edge = world->GetEdgeScroll();
	ImGui::Text("Push scroll: %s, its cursor (%d, %d), inside across %s and down %s, speed %.2f across, %.2f up and "
	            "down, turn %.2f",
	            edge.enabled ? "on" : "off (needs push scrolling, the edge scroll feature and full screen)", edge.cursor.x,
	            edge.cursor.y, edge.insideX ? "yes" : "no", edge.insideY ? "yes" : "no", static_cast<double>(edge.speed.x),
	            static_cast<double>(edge.speed.y), static_cast<double>(edge.speed.z));
	// the real pointer held at the screen's edge, so the mouse's movement still runs the push scroll's cursor on
	const bool edgeHeld = Locator::gameActionSystem::has_value() && Locator::gameActionSystem::value().IsPointerHeldAtEdge();
	ImGui::Text("Pointer held at the edge for the push scroll: %s", edgeHeld ? "yes" : "no");
	// The camera's easing slows to 1.5 s when it starts again and quickens to 0.3 s over its first 1.5 s; a watch of a
	// fight starts it again, and a flight's start sets it as it sets the time since the flight began
	ImGui::Text("Easing time: %.2f s, since the flight began: %.2f s, watching a fight: %s",
	            static_cast<double>(std::chrono::duration<float>(world->GetEasingTime()).count()),
	            static_cast<double>(world->GetFlightSeconds()), world->IsWatchingFight() ? "yes" : "no");
	// The turn, tilt and movement keys held now, each pair added up as the camera adds them (both of a pair held: 0)
	if (Locator::gameActionSystem::has_value())
	{
		const auto& actions = Locator::gameActionSystem::value();
		ImGui::Text("Turn keys: %+.0f, tilt keys: %+.0f, forwards keys: %+.0f, sideways keys: %+.0f",
		            static_cast<double>(KeyPairInput(actions.Get(input::BindableActionMap::ROTATE_LEFT),
		                                             actions.Get(input::BindableActionMap::ROTATE_RIGHT))),
		            static_cast<double>(KeyPairInput(actions.Get(input::BindableActionMap::TILT_DOWN),
		                                             actions.Get(input::BindableActionMap::TILT_UP))),
		            static_cast<double>(KeyPairInput(actions.Get(input::BindableActionMap::MOVE_FORWARDS),
		                                             actions.Get(input::BindableActionMap::MOVE_BACKWARDS))),
		            static_cast<double>(KeyPairInput(actions.Get(input::BindableActionMap::MOVE_RIGHT),
		                                             actions.Get(input::BindableActionMap::MOVE_LEFT))));
	}
}

void Camera::DrawBookmarks()
{
	if (!ImGui::CollapsingHeader("The bookmarks' pulse"))
	{
		return;
	}
	if (!Locator::cameraBookmarkSystem::has_value())
	{
		ImGui::TextUnformatted("No bookmarks");
		return;
	}
	const auto& bookmarks = Locator::cameraBookmarkSystem::value();
	const auto& pulse = bookmarks.GetPulse();
	ImGui::Text("Pulse time: %d ms of %d, width %.4f, height %.4f", pulse.timeMs, bookmark_pulse::k_PeriodMs,
	            static_cast<double>(pulse.width), static_cast<double>(pulse.height));
	if (pulse.width > 0.0f)
	{
		const auto halfSize = bookmark_pulse::MarkerHalfSize(pulse);
		ImGui::Text("A marker's half width %.4f, half height %.4f", static_cast<double>(halfSize.x),
		            static_cast<double>(halfSize.y));
	}
	ImGui::Text("Current bookmark %d, followed %s", bookmarks.GetCurrent() + 1,
	            bookmarks.GetFollowed().has_value() ? std::to_string(*bookmarks.GetFollowed() + 1).c_str() : "none");
	// Tab alone keeps the town it flew to last, by its number
	if (const auto town = bookmarks.GetLastTown(); town.has_value())
	{
		ImGui::Text("Tab flew last to town %u", *town);
	}
	else
	{
		ImGui::TextUnformatted("Tab has flown to no town on this land");
	}
	const auto& registry = Locator::entitiesRegistry::value();
	for (size_t i = 0; const auto entity : bookmarks.GetBookmarks())
	{
		const auto* bookmark =
		    registry.Valid(entity) ? registry.TryGet<const ecs::components::CameraBookmark>(entity) : nullptr;
		const bool set = bookmark != nullptr && bookmark->position.has_value();
		ImGui::Text("Bookmark %zu: %s", i + 1, set ? "on the land" : "not set");
		++i;
	}
}

void Camera::DrawModeStack()
{
	if (!ImGui::CollapsingHeader("The camera's stack of modes"))
	{
		return;
	}
	if (!Locator::cameraStack::has_value())
	{
		ImGui::TextUnformatted("No camera stack");
		return;
	}
	ImGui::Text("Current mode: %s", TopName(camera_checks::CurrentTop()));
	const auto& stack = Locator::cameraStack::value().Modes();
	ImGui::Text("Places taken: %zu of %zu (the script camera's modes and the player's own %zu, the paths and the follow %zu)",
	            stack.Places() + stack.OtherCount(), camera_stack::ModeStack::k_Places, stack.Places(), stack.OtherCount());
	// The script camera's modes, the bottom first, each with its place in the push order: the mode pushed last, whatever
	// its owner, is the current one
	ImGui::Text("The script camera's modes: %zu", stack.Size());
	std::size_t i = 0;
	for (const auto& mode : stack.Modes())
	{
		ImGui::Text("  %zu: %s, pushed %llu%s", i + 1, KindName(mode.kind), static_cast<unsigned long long>(mode.pushed),
		            mode.dead ? ", dead" : "");
		++i;
	}
	// The placed paths', the follows' and the dance cameras' entries, the lowest first
	ImGui::Text("The paths', the follows' and the dance cameras' entries: %zu", stack.OtherCount());
	i = 0;
	for (const auto& entry : stack.OtherEntries())
	{
		if (entry.kind == camera_stack::StackedMode::Kind::Path)
		{
			ImGui::Text("  %zu: path %016llx, pushed %llu%s", i + 1, static_cast<unsigned long long>(entry.path),
			            static_cast<unsigned long long>(entry.pushed), entry.under != 0 ? ", under a new player's mode" : "");
		}
		else if (entry.kind == camera_stack::StackedMode::Kind::Dance)
		{
			// the dance it holds the view on, and whether it has ended (the turn's check deletes it)
			ImGui::Text("  %zu: the dance camera of dance %u, pushed %llu%s", i + 1,
			            static_cast<unsigned>(entt::to_integral(entry.dance)), static_cast<unsigned long long>(entry.pushed),
			            entry.dead ? ", ended" : "");
		}
		else
		{
			ImGui::Text("  %zu: %s %llu, pushed %llu", i + 1, KindName(entry.kind),
			            static_cast<unsigned long long>(entry.follow), static_cast<unsigned long long>(entry.pushed));
		}
		++i;
	}
}

void Camera::DrawHandToolTip()
{
	if (!ImGui::CollapsingHeader("The hand's tooltip over the land"))
	{
		return;
	}
	namespace hand_tooltips = ecs::systems::hand_tooltips;
	if (Locator::handSystem::has_value())
	{
		ImGui::Text("Hand state: %d", Locator::handSystem::value().GetInterfaceHandState());
	}
	// over a thing the hand can pick up, the script's limits show the land's tooltips in place of its own
	const auto interfaceFlags = interface_active::GetFlags();
	ImGui::Text("The interface flags: 0x%X (the scripts limit the interface: %s)", static_cast<unsigned>(interfaceFlags),
	            (interfaceFlags & 2u) != 0 ? "yes" : "no");
	const uint32_t tricons = Locator::camera::has_value() ? Locator::camera::value().GetModel().GetHandCues().tricons : 0;
	const auto features = static_cast<uint32_t>(camera_help::GetEnabledFeatures());
	const auto yesNo = [](bool on) { return on ? "yes" : "no"; };
	ImGui::Text("The camera hints: tilt %s, turn %s", yesNo((tricons & camera_drag::tricon::k_Pitch) != 0),
	            yesNo((tricons & camera_drag::tricon::k_Rotate) != 0));
	ImGui::Text("The scripts allow: tilt %s, turn %s, zoom %s, the land grab and the movement keys %s",
	            yesNo((features & camera_drag::feature::k_Pitch) != 0), yesNo((features & camera_drag::feature::k_Rotate) != 0),
	            yesNo((features & camera_drag::feature::k_Zoom) != 0), yesNo((features & camera_drag::feature::k_Strafe) != 0));
	const auto view = help_profile::PlayerCameraView();
	if (view.has_value())
	{
		ImGui::Text("The player's camera: the middle of the screen on the land %s, %.2f from it, pitch %.3f",
		            yesNo(view->screenCentreOnLand), static_cast<double>(view->headingDistance),
		            static_cast<double>(view->pitch));
	}
	else
	{
		ImGui::TextUnformatted("The player's camera: none (another camera has the view, or the help is not told)");
	}
	// what the land texts give for these facts, with no fish under the hand
	const auto tip = hand_tooltips::LandToolTip({
	    .tricons = tricons,
	    .features = features,
	    .centreOnLand = view.has_value() && view->screenCentreOnLand,
	    .centreDistance = view.has_value() ? view->headingDistance : 0.0f,
	    .pitch = view.has_value() ? view->pitch : 0.0f,
	});
	ImGui::Text("The land text: 0x%X, button %d, arrows 0x%X", tip.text, tip.action, tip.align);
}

void Camera::DrawPlacedPath()
{
	if (!ImGui::CollapsingHeader("Placed path"))
	{
		return;
	}
	auto& cameraPathSystem = Locator::cameraPathSystem::value();
	ImGui::Text("Holds the camera: %s", cameraPathSystem.HoldsCamera() ? "yes" : "no");
	ImGui::Text("Under the creature interaction's camera: %s", cameraPathSystem.IsCovered() ? "yes" : "no");
	const auto placed = cameraPathSystem.CurrentPlaced();
	if (!placed.has_value())
	{
		ImGui::TextUnformatted("No placed path");
		return;
	}
	ImGui::Text("Owner: %016llx", static_cast<unsigned long long>(placed->owner));
	// before it plays, what is left of the camera's glide onto the path
	float glideLeft = 0.0f;
	if (placed->glided && !placed->playing && Locator::camera::has_value())
	{
		const auto& zoomer = Locator::camera::value().GetOriginZoomer().axis[0];
		glideLeft = std::max(zoomer.duration - zoomer.time, 0.0f);
	}
	ImGui::Text("Glide left (seconds): %.2f of %.2f", glideLeft, camera_path::PlacedGlideSeconds(placed->pauseSeconds));
	ImGui::Text("Path time (milliseconds): %d", placed->pathMilliseconds);
	ImGui::Text("Playing: %s", placed->playing ? "yes" : "no");
	// the particle that placed it, if it is one: the last frame its draw reached
	const auto watches = particles::forest_camera::Watches();
	const auto watch = std::ranges::find(watches, placed->owner, &particles::forest_camera::Watch::owner);
	if (watch != watches.end())
	{
		ImGui::Text("Last frame drawn: %d of %d", watch->drawnFrame, camera_path::k_FramesPerCycle - 1);
	}
	else
	{
		ImGui::TextUnformatted("Last frame drawn: no particle");
	}
	if (ImGui::Button("Release"))
	{
		cameraPathSystem.Release(placed->owner);
	}
}

void Camera::DrawControls()
{
	auto const& cameraPaths = Locator::resources::value().GetCameraPaths();
	const auto& cameraPath = cameraPaths.Handle(_selectedCameraPath);
	if (cameraPath)
	{
		ImGui::BeginChild("cameraPathControls");
		const auto& pointCount = cameraPath->GetPoints().size();
		ImGui::Text("Points: %zu", pointCount);
		auto duration = std::chrono::duration<unsigned int, std::milli>(cameraPath->GetDuration()).count();
		ImGui::Text("Duration (milliseconds): %u", duration);
		ImGui::EndChild();
	}
	else
	{
		ImGui::Text("No paths selected");
	}
}

void Camera::DrawCameraResourceList()
{
	auto meshSize = ImGui::GetItemRectSize();
	const ImGuiWindowFlags flags = ImGuiWindowFlags_MenuBar;
	const bool isChildVisible =
	    ImGui::BeginChild("cameraPathList", ImVec2(meshSize.x, meshSize.y), ImGuiChildFlags_Borders, flags);
	if (ImGui::BeginMenuBar())
	{
		ImGui::TextUnformatted("Camera Paths");
		ImGui::EndMenuBar();
	}
	if (isChildVisible)
	{
		auto const& cameraPaths = Locator::resources::value().GetCameraPaths();
		cameraPaths.Each([this](entt::id_type id, const CameraPath& cameraPath) {
			const auto& name = cameraPath.GetDebugName();
			if (ImGui::Selectable(!name.empty() ? name.c_str() : "unnamed path", id == _selectedCameraPath))
			{
				_selectedCameraPath = id;
			}
		});
	}
	ImGui::EndChild();
}

void Camera::Update() noexcept {}

void Camera::ProcessEventOpen([[maybe_unused]] const SDL_Event& event) noexcept {}

void Camera::ProcessEventAlways([[maybe_unused]] const SDL_Event& event) noexcept {}

} // namespace openblack::debug::gui
