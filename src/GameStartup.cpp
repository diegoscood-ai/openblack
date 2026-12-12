/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The screens the game shows as it starts, before it loads the rest: the logos, the pre-intro and the tips screen,
// which stays up while the game and each land load. Wiki:
// docs/wiki/video/playback.md#startup-and-loading-screen.

#include <array>
#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <SDL.h>
#include <bgfx/bgfx.h>
#include <spdlog/spdlog.h>

#include "Audio/Audio.h"
#include "Audio/Engine/MusicBank.h"
#include "Audio/Engine/MusicEngine.h"
#include "Audio/Engine/MusicStream.h"
#include "Debug/FixedClock.h"
#include "Debug/LaunchFrameShot.h"
#include "ECS/Systems/MagicSystemInterface.h"
#include "ECS/Systems/PlayerProfileSystemInterface.h"
#include "Engine/GpuCommands.h"
#include "EngineConfig.h"
#include "FileSystem/FileSystemInterface.h"
#include "Game.h"
#include "GameClock.h"
#include "Graphics/RendererInterface.h"
#include "Gui/GameInterface.h"
#include "Gui/LoadingScreen.h"
#include "Gui/LoadingScreenRules.h"
#include "Gui/MenuBackdrop.h"
#include "Gui/SkirmishBox.h"
#include "Gui/SkirmishBoxRules.h"
#include "Gui/StartupRules.h"
#include "Gui/TextDatabase.h"
#include "Input/FixedMouse.h"
#include "Input/InputReplay.h"
#include "Input/RealInput.h"
#include "Locator.h"
#include "Magic/Hand/HandCasting.h"
#include "Video/StillPicture.h"
#include "Video/VideoPlayer.h"
#include "Visual/RenderPass.h"
#include "Windowing/WindowingInterface.h"

using namespace openblack;

namespace
{
/// The films, in the game's Data folder
constexpr std::string_view k_LogoFilm = "logo.bik";
constexpr std::string_view k_PreIntroFilm = "pre_intro.bik";
/// The pre-intro's music, played with it from its own bank
constexpr std::string_view k_TrailerMusic = "audio/music/intro/trailer.sad";
/// A pre-intro frame waits for its time 0.5 ms at a time, at most this many times, and is then shown anyway
constexpr auto k_FrameWaitPoll = std::chrono::microseconds(500);
constexpr int32_t k_FrameWaitPolls = 50000;
/// The colour the screen is cleared to between the game's own frames, and the game's
constexpr uint32_t k_StartupClearColour = 0x000000ff;
constexpr uint32_t k_GameClearColour = graphics::k_BackgroundColour;

/// What the player did since the last frame
struct StartupInput
{
	/// The window is being closed
	bool quit {false};
};

/// Takes the keys and mouse buttons the player pressed and let go, which the game takes no notice of while these screens
/// show, into the screens' reading of them (`held`, in their order). Every other event stays for the game, a close of
/// the window included: the game then ends at its first frame
StartupInput TakeStartupInput(startup::HeldInput& held)
{
	SDL_PumpEvents();
	StartupInput input;
	std::array<SDL_Event, 16> events {};
	for (;;)
	{
		const int keys = SDL_PeepEvents(events.data(), static_cast<int>(events.size()), SDL_GETEVENT, SDL_KEYDOWN, SDL_KEYUP);
		for (int i = 0; i < keys; ++i)
		{
			const auto& event = events.at(static_cast<size_t>(i));
			if (event.type == SDL_KEYDOWN)
			{
				held.KeyDown(event.key.keysym.scancode == SDL_SCANCODE_ESCAPE);
			}
			else
			{
				held.KeyUp();
			}
		}
		const int buttons = SDL_PeepEvents(events.data(), static_cast<int>(events.size()), SDL_GETEVENT, SDL_MOUSEBUTTONDOWN,
		                                   SDL_MOUSEBUTTONUP);
		for (int i = 0; i < buttons; ++i)
		{
			const auto& event = events.at(static_cast<size_t>(i));
			if (event.button.button == SDL_BUTTON_LEFT || event.button.button == SDL_BUTTON_RIGHT)
			{
				held.Button(event.button.button == SDL_BUTTON_LEFT, event.type == SDL_MOUSEBUTTONDOWN);
			}
		}
		if (keys <= 0 && buttons <= 0)
		{
			break;
		}
	}
	input.quit = SDL_PeepEvents(nullptr, 0, SDL_PEEKEVENT, SDL_QUIT, SDL_QUIT) > 0;
	return input;
}

/// Takes the keys and mouse buttons and forgets them, as the game clears its input
StartupInput TakeStartupInput()
{
	startup::HeldInput forgotten;
	return TakeStartupInput(forgotten);
}

/// A film of the game's Data folder, none when it isn't there
std::optional<std::filesystem::path> FindFilm(std::string_view name)
{
	const auto& fileSystem = Locator::filesystem::value();
	const auto path = fileSystem.GetPath<filesystem::Path::Data>() / name;
	if (!fileSystem.Exists(path))
	{
		return std::nullopt;
	}
	return path;
}

/// Milliseconds since the program started, as the game counts frames with
uint32_t Milliseconds()
{
	return SDL_GetTicks();
}
} // namespace

bool Game::HasPlayerProfiles() noexcept
{
	return Locator::playerProfileSystem::has_value() && Locator::playerProfileSystem::value().GetProfileCount() > 0;
}

void Game::AskForNewPlayer()
{
	if (!Locator::playerProfileSystem::has_value())
	{
		return;
	}
	auto& profiles = Locator::playerProfileSystem::value();
	if (profiles.GetProfileCount() > 0)
	{
		return;
	}
	if (!_interface || !Locator::windowing::has_value() || Locator::config::value().graphicsBackend == GraphicsBackend::Noop ||
	    _startupClosing)
	{
		// With no box to ask in (no window, or one being closed) nobody can answer: the game goes on with no profile,
		// playing the creature-file setting's creature, and nothing is written; the next start asks again
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "No player has a profile, and there is no box to ask in: none is made");
		return;
	}
	SPDLOG_LOGGER_INFO(spdlog::get("game"), "No player has a profile: asking the new player for their name");
	SDL_StartTextInput();
	_interface->ShowNewPlayerBox(false, [&profiles](std::u16string_view name) { return profiles.CheckNewName(name); });
	gui::menu_backdrop::Fade fade;
	auto last = Milliseconds();
	bool closing = false;
	while (!gui::menu_backdrop::FadeOver(fade) && !closing)
	{
		const auto now = Milliseconds();
		const auto frame = static_cast<int>(now - last);
		last = now;
		auto& box = _interface->GetNewPlayerBox();
		const auto resolution = static_cast<glm::u16vec2>(Locator::windowing::value().GetSize());
		SDL_Event event;
		while (SDL_PollEvent(&event) != 0)
		{
			if (event.type == SDL_QUIT)
			{
				closing = true;
				break;
			}
			_interface->ProcessNewPlayerBoxEvent(event, resolution);
		}
		// The profile is made as the box is answered
		if (const auto answer = box.TakeAnswer(); answer.has_value())
		{
			profiles.CreateProfile(answer->name, answer->symbol);
		}
		gui::menu_backdrop::StepFade(fade, !box.IsActive(), frame);
		glm::ivec2 mouse {0, 0};
		SDL_GetMouseState(&mouse.x, &mouse.y);
		PresentStartupFrame([this, mouse, frame, now, &fade](glm::u16vec2 size) {
			_interface->DrawNewPlayerScreen(size, mouse, now, static_cast<float>(frame), fade.alpha);
		});
	}
	SDL_StopTextInput();
	if (closing)
	{
		// The window is being closed: the game ends at its first frame, with no profile made, so that the next start
		// asks again. The close stays for the game, as during the other start-up screens
		_startupClosing = true;
		SDL_Event quit {};
		quit.type = SDL_QUIT;
		SDL_PushEvent(&quit);
	}
	if (const auto profile = profiles.GetCurrentProfile(); profile.has_value())
	{
		_interface->SetPlayerProfile(gui::ToUtf16(profile->name), gui::ToUtf16(profile->creatureName), profile->symbol,
		                             profile->settings);
		RefreshPlayersPage();
		ApplyPlayerSettings(profile->settings);
	}
}

std::optional<std::filesystem::path> Game::AskForSkirmishLand()
{
	if (!_interface || !Locator::windowing::has_value() || Locator::config::value().graphicsBackend == GraphicsBackend::Noop ||
	    _startupClosing)
	{
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "There is no box to ask for the skirmish's land in: the story starts");
		return std::nullopt;
	}
	// The box reads the folder each time it opens, so that a land added meanwhile shows too
	auto& fileSystem = Locator::filesystem::value();
	std::vector<std::u16string> fileNames;
	fileSystem.Iterate(fileSystem.GetPath<filesystem::Path::Playgrounds>(), false,
	                   [&fileNames](const std::filesystem::path& file) { fileNames.push_back(file.filename().u16string()); });
	_skirmishLands = gui::skirmish_box::ListLands(fileNames);
	std::vector<std::u16string> names;
	names.reserve(_skirmishLands.size());
	for (const auto& land : _skirmishLands)
	{
		names.push_back(land.titleText.has_value() ? std::u16string(_interface->GetTexts().Get(*land.titleText)) : land.stem);
	}
	SPDLOG_LOGGER_INFO(spdlog::get("game"), "The skirmish box shows {} lands", names.size());
	// (debug) each land as the list shows it, in its order
	for (size_t i = 0; i < names.size(); ++i)
	{
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "The skirmish box: land {}: {}", i + 1, gui::ToUtf8(names.at(i)));
	}
	_interface->ShowSkirmishBox(std::move(names));
	gui::menu_backdrop::Fade fade;
	// The box runs its own frames between two games, and takes the input as the game's frames take it: the window's
	// events through the test runs' filters, then a recording's events due at the box's frame. Its frames go by the
	// fixed step of a run of the checks, as the game's do, else by the wall clock
	const bool fixedStep = fixed_clock::Enabled();
	auto last = fixedStep ? game_clock::TickCount() : Milliseconds();
	// The pointer drawn is the real one, but in the runs that read no real pointer, where it is the last place the box's
	// own events put it
	const bool realPointer = !input::FixedMouse().has_value() && !input::IgnoreRealInput() && !input::replay::IsPlaying();
	glm::ivec2 pointer {0, 0};
	uint32_t boxFrame = 0;
	bool closing = false;
	bool back = false;
	std::optional<std::filesystem::path> picked;
	while (!gui::menu_backdrop::FadeOver(fade) && !closing)
	{
		if (fixedStep)
		{
			fixed_clock::AdvanceFrame();
		}
		const auto now = fixedStep ? game_clock::TickCount() : Milliseconds();
		const auto frame = static_cast<int>(now - last);
		last = now;
		auto& box = _interface->GetSkirmishBox();
		const auto resolution = static_cast<glm::u16vec2>(Locator::windowing::value().GetSize());
		const auto take = [this, &pointer, resolution](const SDL_Event& event) {
			pointer = input::PointerAfter(pointer, event);
			_interface->ProcessSkirmishBoxEvent(event, resolution);
		};
		SDL_Event event;
		while (SDL_PollEvent(&event) != 0)
		{
			if (event.type == SDL_QUIT)
			{
				closing = true;
				break;
			}
			if (!input::DropRealEvent(event.type, input::FixedMouse().has_value(), input::IgnoreRealInput()) &&
			    input::replay::TakeRealEvent(event, boxFrame))
			{
				take(event);
			}
		}
		if (!closing)
		{
			for (const auto& recorded : input::replay::DueEvents(boxFrame))
			{
				take(recorded);
			}
			input::replay::EndIfPlayedOut(boxFrame);
		}
		if (const auto answer = box.TakeAnswer();
		    answer.choice == gui::SkirmishBox::Choice::Start && answer.land.has_value() && *answer.land < _skirmishLands.size())
		{
			picked = fileSystem.GetPath<filesystem::Path::Playgrounds>() / _skirmishLands.at(*answer.land).fileName;
		}
		else if (answer.choice == gui::SkirmishBox::Choice::Back)
		{
			back = true;
		}
		gui::menu_backdrop::StepFade(fade, !box.IsActive(), frame);
		if (realPointer)
		{
			SDL_GetMouseState(&pointer.x, &pointer.y);
		}
		PresentStartupFrame([this, pointer, frame, now, &fade](glm::u16vec2 size) {
			_interface->DrawNewPlayerScreen(size, pointer, now, static_cast<float>(frame), fade.alpha);
		});
		++boxFrame;
	}
	// (test runs) a recording playing plays on in the game after the box, the box's frames counted
	input::replay::CountAgainFrom(boxFrame);
	if (closing)
	{
		// The window is being closed: the game ends at its first frame, as during the other start-up screens
		_startupClosing = true;
		SDL_Event quit {};
		quit.type = SDL_QUIT;
		SDL_PushEvent(&quit);
		return std::nullopt;
	}
	// Back goes back to the story: the next start reloads the automatic save, with the main menu over it, and starts the
	// story afresh only when there is none to read
	_autoSaveAsked = startup::AutoSaveAskedAfterSkirmishBox(back && !picked.has_value());
	SPDLOG_LOGGER_INFO(spdlog::get("game"), "The skirmish box: {}",
	                   picked.has_value()
	                       ? "Start Game on " + picked->generic_string()
	                       : std::string(_autoSaveAsked ? "Back to the story, from the automatic save" : "Back to the story"));
	return picked;
}

void Game::PresentStartupFrame(const std::function<void(glm::u16vec2 resolution)>& draw)
{
	auto& renderer = Locator::rendererInterface::value();
	const auto resolution = static_cast<glm::u16vec2>(Locator::windowing::value().GetSize());
	// Each frame starts from black
	renderer.ConfigureView(graphics::RenderPass::Main, resolution, k_StartupClearColour);
	bgfx::touch(static_cast<bgfx::ViewId>(graphics::RenderPass::Main));
	draw(resolution);
	// (debug) a start-up screen's frame is a frame of the launch too, so the launch frame's shot can be of it
	if (const auto shot = launch_frame_shot::Due(); shot.has_value())
	{
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "Requesting a screenshot of a start-up screen's frame...");
		renderer.RequestScreenshot(*shot);
	}
	renderer.Frame();
}

void Game::PresentSavingBanner(uint32_t slot)
{
	// As the game draws its banner it clears the frame's time: what reads it before the next frame's time is taken, the
	// rest of the turn's power-up pass after a quick save, has none
	if (Locator::magicSystem::has_value())
	{
		magic::hand_casting::OnSavingBanner();
	}
	// Only between the game's frames: a save asked while a frame is being drawn (the debug bar's) shows none. The
	// banner is drawn over the frame on the screen, so only while it is kept (every frame is while a profile is kept)
	if (!_loadingScreen || !Locator::windowing::has_value() || Locator::windowing::value().IsMinimised() ||
	    engine::gpu::CurrentPhase() == engine::gpu::Phase::Draw)
	{
		return;
	}
	const auto resolution = static_cast<glm::u16vec2>(Locator::windowing::value().GetSize());
	const bool darkened = loading::SavingDarkens(slot);
	const bool shown = Locator::rendererInterface::value().PresentOverShownFrame(
	    [this, resolution, darkened]() { _loadingScreen->DrawSaving(resolution, darkened); });
	spdlog::get("game")->debug("Saving banner for slot {}: {}", slot,
	                           shown ? (darkened ? "shown, the screen darkened" : "shown")
	                                 : "not shown, the frame is not kept");
}

void Game::PlayStartupScreens()
{
	if (!Locator::windowing::has_value() || Locator::config::value().graphicsBackend == GraphicsBackend::Noop)
	{
		return;
	}
	_loadingScreen = gui::LoadingScreen::Create();
	if (!_loadingScreen)
	{
		return;
	}
	if (!_skipLogos && !PlayLogoScreens())
	{
		_startupClosing = true;
	}
}

void Game::ContinueStartupScreens()
{
	if (!_loadingScreen || _startupClosing)
	{
		return;
	}
	if (startup::PlaysPreIntro(_preIntro, HasPlayerProfiles()) && !PlayPreIntro())
	{
		_startupClosing = true;
		return;
	}
	StartTipOfTheDay();
	// Setting the game up starts the loading time again
	_loadingScreen->GetClock().Reset();
}

bool Game::PlayLogoScreens()
{
	const auto film = FindFilm(k_LogoFilm);
	if (!film)
	{
		return true;
	}
	// The input is cleared before the stills: only Escape or the left or right mouse button cuts one short, and each
	// press acted on is forgotten
	bool closing = TakeStartupInput().quit;
	startup::HeldInput held;
	for (int32_t still = 0; still < startup::k_LogoStills && !closing; ++still)
	{
		// The film is opened again for each still, at its frame
		const auto picture = video::ReadStill(*film, static_cast<uint32_t>(still));
		startup::LogoStill logo;
		auto last = Milliseconds();
		while (!logo.Ended() && !closing)
		{
			const auto now = Milliseconds();
			closing = TakeStartupInput(held).quit;
			const bool pressed = held.LogoPressed();
			if (pressed)
			{
				held.Clear();
			}
			const auto alpha = logo.Frame(static_cast<int32_t>(now - last), pressed);
			last = now;
			PresentStartupFrame([this, &picture, alpha, still](glm::u16vec2 resolution) {
				if (picture)
				{
					// Over the whole screen from a pixel before its top left corner
					_loadingScreen->DrawPicture(resolution, picture->rgba, {picture->width, picture->height},
					                            static_cast<uint32_t>(still),
					                            {.x = -1, .y = -1, .width = resolution.x, .height = resolution.y}, alpha);
				}
			});
		}
	}
	// What was pressed during the logos is forgotten
	TakeStartupInput();
	return !closing;
}
bool Game::PlayPreIntro()
{
	const auto path = FindFilm(k_PreIntroFilm);
	if (!path)
	{
		return true;
	}
	auto film = video::VideoFile::Open(*path);
	if (!film)
	{
		return true;
	}
	// The trailer's music plays with it, at full volume, once, from its own bank
	std::unique_ptr<audio::MusicBank> trailer;
	if (auto* music = audio::music::Get(); music != nullptr)
	{
		try
		{
			trailer = audio::MusicBank::Register(
			    Locator::filesystem::value().FindPath(std::filesystem::path(std::string(k_TrailerMusic))));
		}
		catch (const std::exception& e)
		{
			SPDLOG_LOGGER_WARN(spdlog::get("audio"), "music: {}: {}", k_TrailerMusic, e.what());
		}
		if (trailer)
		{
			music->With([&trailer](audio::MusicEngine& engine) {
				engine.NoteBankRegistered(*trailer);
				audio::MusicPlayOptions options;
				options.bank = trailer.get();
				options.volume = startup::k_TrailerMusicVolume;
				options.startChunk = startup::k_TrailerMusicStartChunk;
				engine.Play(options);
			});
		}
	}

	const auto start = Milliseconds();
	const auto frameCount = static_cast<int32_t>(film->FrameCount());
	int32_t shown = 0;
	// Only Escape, held as a frame ends, stops it; the mouse buttons do not
	startup::HeldInput held;
	bool closing = false;
	do
	{
		// Each frame waits until it is due by the film's own pace, 0.5 ms at a time and at most 50000 times, and is
		// never skipped
		for (int32_t poll = 0; poll < k_FrameWaitPolls && !closing; ++poll)
		{
			const auto due = video::FramesDue(Milliseconds() - start, film->FpsNumerator(), film->FpsDenominator());
			if (static_cast<int32_t>(due) > shown)
			{
				break;
			}
			closing = TakeStartupInput(held).quit;
			std::this_thread::sleep_for(k_FrameWaitPoll);
		}
		film->Decode(static_cast<uint32_t>(shown));
		++shown;
		PresentStartupFrame([this, &film](glm::u16vec2 resolution) {
			_loadingScreen->DrawPicture(resolution, film->GetRgba(), {film->Width(), film->Height()}, film->GetSerial(),
			                            {.x = 0, .y = 0, .width = resolution.x, .height = resolution.y}, 255);
		});
		closing = TakeStartupInput(held).quit || closing;
	} while (startup::PreIntroGoesOn(shown, frameCount, held.EscapeHeld()) && !closing);

	// The music is cut off with it
	audio::MusicStop(startup::k_TrailerMusicStopFade);
	trailer.reset();
	TakeStartupInput();
	return !closing;
}

void Game::StartTipOfTheDay()
{
	if (!_loadingScreen)
	{
		return;
	}
	_loadingScreen->PrepareTip(Milliseconds(), HasPlayerProfiles());
	// with the loading screens off, the tip is picked but nothing is drawn
	if (_tipFadedIn || !Locator::config::value().drawLoadingScreens)
	{
		return;
	}
	// The first time, the screen fades in over about a second; this holds everything up
	_tipFadedIn = true;
	float fade = 0.0f;
	auto last = Milliseconds();
	while (fade < 1.0f && !_startupClosing)
	{
		PresentStartupFrame([this, fade](glm::u16vec2 resolution) { _loadingScreen->DrawTips(resolution, fade, 0.0f); });
		const auto now = Milliseconds();
		fade = startup::NextTipFade(fade, static_cast<int32_t>(now - last));
		last = now;
		_startupClosing = TakeStartupInput().quit;
	}
}

void Game::BeginLoadingScreen(loading::LoadingClock::Mode look)
{
	// A new game made after the last one went makes its screen again
	if (!_loadingScreen && Locator::windowing::has_value() && Locator::config::value().graphicsBackend != GraphicsBackend::Noop)
	{
		_loadingScreen = gui::LoadingScreen::Create();
	}
	if (!_loadingScreen)
	{
		return;
	}
	if (look == loading::LoadingClock::Mode::Tips)
	{
		// A load without a tip picks a new one
		if (!_loadingScreen->HasTipPicture())
		{
			StartTipOfTheDay();
		}
	}
	else
	{
		// A script's map counts its own time
		_loadingScreen->GetClock().Reset();
	}
	_loadingLook = look;
}

void Game::RenderLoadingFrame()
{
	if (!_loadingScreen || !_loadingLook || !_loadingScreen->TipShowing())
	{
		return;
	}
	auto& clock = _loadingScreen->GetClock();
	const auto look = *_loadingLook;
	if (!clock.Tick(Milliseconds(), look))
	{
		return;
	}
	// Nothing is drawn while the window is minimised, nor with the loading screens off, but the time still counts
	if (!Locator::windowing::value().IsMinimised() && Locator::config::value().drawLoadingScreens)
	{
		const float progress = clock.Progress();
		const auto time = clock.Time();
		PresentStartupFrame([this, look, progress, time](glm::u16vec2 resolution) {
			if (look == loading::LoadingClock::Mode::Tips)
			{
				_loadingScreen->DrawTips(resolution, 1.0f, progress);
			}
			else if (const auto alpha = loading::PleaseWaitAlpha(time); alpha > 0)
			{
				// Black until the load has taken five seconds, then the banner fades in
				_loadingScreen->DrawPleaseWait(resolution, alpha);
			}
		});
	}
	// The window stays responsive; its events are left for the game
	SDL_PumpEvents();
}

void Game::EndLoadingScreen()
{
	if (!_loadingScreen || !_loadingLook)
	{
		return;
	}
	const auto look = *_loadingLook;
	_loadingLook.reset();
	// After the tips screen its tip goes before the game's first frame; the last loading frame stays up until then
	if (loading::ClearsTipAtTheEnd(look))
	{
		_loadingScreen->ClearTip();
	}
	Locator::rendererInterface::value().ConfigureView(
	    graphics::RenderPass::Main, static_cast<glm::u16vec2>(Locator::windowing::value().GetSize()), k_GameClearColour);
}
