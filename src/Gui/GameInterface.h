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
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <glm/vec2.hpp>

#include "Canvas.h"
#include "ChannelSelectorBox.h"
#include "Common/Zoomer.h"
#include "ConnectionBox.h"
#include "Creature/CreatureFightHud.h"
#include "Creature/CreatureStatusPanel.h"
#include "Dialog.h"
#include "DialogPainter.h"
#include "EndGameBox.h"
#include "FindGameBox.h"
#include "GameFont.h"
#include "GameMenu.h"
#include "LandInfoBox.h"
#include "MenuBackdrop.h"
#include "NewPlayerBox.h"
#include "RoomBox.h"
#include "SaveNameBox.h"
#include "SkipBox.h"
#include "SkirmishBox.h"
#include "StoryHistoryBox.h"
#include "TattooEditorDialog.h"
#include "TextDatabase.h"
#include "ToolTips.h"

union SDL_Event;

namespace openblack::graphics
{
class Texture2D;
}

namespace openblack::gui
{

/// Every dialog put away at once, as the bars coming in do. No box hears of it but through its own close: the menu
/// closes as it does when it is left, keeping what its page changed, and fades out. The tattoo editor closes with its box,
/// with neither OK nor Cancel, the tattoos as they are; the story history's buttons go too, but its owner shows them again
/// while the scroll is looked at. Nothing brings the menu back when the bars go
void HideAllDialogs(GameMenu& menu, TattooEditorDialog& tattooEditor, StoryHistoryBox& storyHistory,
                    ecs::systems::TattooEditorSystemInterface* editor);

/// The player leaves the temple: the story history's buttons go with it and the menu is no longer inside it, but no
/// dialog is put away, so options the options room opened stay up out on the land
void LeaveTemple(GameMenu& menu, StoryHistoryBox& storyHistory);

/// A land's script's message reaches the land information box. A start message puts every dialog away first, then gives
/// the box its title, which shows it with an empty list; any other message adds its text at the end of the box's list
void ApplyLandMessage(LandInfoBox& box, std::u16string text, bool start, const std::function<void()>& hideAllDialogs);

/// The game's own interface, drawn over the scene: for now the menu that Escape brings up.
///
/// It loads what Black & White's dialogs are made of: the texts of the info scripts, the font j0 and the front end
/// atlas, and takes the mouse and keyboard from the game while a dialog is open.
class GameInterface
{
public:
	/// Null when the game's files for it are missing
	/// The key the constructor takes: only GameInterface makes one, so only Create makes a GameInterface, through
	/// std::make_unique
	class Key
	{
		friend class GameInterface;
		Key() = default;
	};

	static std::unique_ptr<GameInterface> Create(std::u16string_view playerName, MenuSettings settings);
	/// The symbols the player picks from, made again from their files (the profile's own pictures pasted in,
	/// 3D/PlayerOwnSymbols.h). They stay as they were when the files cannot be read
	void ReloadSymbols();
	GameInterface(Key key, TextDatabase texts, GameFont font, std::shared_ptr<graphics::Texture2D> atlas,
	              std::unique_ptr<graphics::Texture2D> fontTexture, std::shared_ptr<graphics::Texture2D> symbols,
	              std::shared_ptr<graphics::Texture2D> mice, std::u16string_view playerName, MenuSettings settings);
	~GameInterface();

	/// Takes Escape, and every key press and mouse event while the menu is open. True when the event was taken.
	bool ProcessEvent(const SDL_Event& event, glm::u16vec2 resolution);
	/// What the player last chose in the menu, once
	GameMenu::Action TakeAction();
	/// Whether the menu's settings changed since last asked
	bool TakeSettingsChanged() { return _menu->TakeSettingsChanged(); }

	void Update(float deltaSeconds);
	/// The open dialogs and, over them, the pointer at the mouse; with `freePointer` (the mouse over a debug window, or
	/// the hand hidden) the pointer is drawn too
	void Draw(glm::u16vec2 resolution, glm::ivec2 mouse, uint32_t milliseconds, bool freePointer);

	[[nodiscard]] GameMenu& GetMenu() noexcept { return *_menu; }
	/// The tattoo editor's dialog, open while the tattoo editor is
	[[nodiscard]] TattooEditorDialog& GetTattooEditor() noexcept { return *_tattooEditor; }
	/// The buttons of the story history in the temple's library
	[[nodiscard]] StoryHistoryBox& GetStoryHistoryBox() noexcept { return *_storyHistoryBox; }
	[[nodiscard]] const StoryHistoryBox& GetStoryHistoryBox() const noexcept { return *_storyHistoryBox; }
	/// Every dialog put away at once, as the bars coming in do (gui::HideAllDialogs)
	void HideAllDialogs();
	/// The skip tutorial box at the start of a game: shown until answered
	void ShowSkipBox();
	/// (test hook) the SkipBox answered as its OK would
	void AnswerSkipBox(int32_t answer)
	{
		if (IsSkipBoxShown())
		{
			_skipBox.reset();
			_skipAnswer = answer;
		}
	}
	[[nodiscard]] bool IsSkipBoxShown() const noexcept { return _skipBox.has_value() && _skipBox->IsVisible(); }
	/// The game's own message box over play: the text and an OK, 500 by 200 in the middle of the screen, as the game
	/// tells a save it could not write. It takes the mouse and the keys pressed until its OK is clicked, Escape does not
	/// close it, and the game goes on under it; a new message replaces the one shown
	void ShowGameMessage(std::u16string text);
	/// The game's message that a save could not be written, "An error has occurred!"
	void ShowSaveProblem() { ShowGameMessage(std::u16string(_texts.Get("HELP_TEXT_DIALOG_ERRORHASOCCURED"))); }
	[[nodiscard]] bool IsGameMessageShown() const noexcept { return _gameMessage.has_value(); }
	/// Who asked the game's question, whose answer only it takes
	enum class QuestionAsker : uint8_t
	{
		/// F2's question, whether to go to the Gods' Playground
		Playground,
		/// The temple's save game room's questions, before a save over another, a load and a delete
		SaveGameRoom,
		/// Escape's question on the Gods' Playground, whether to leave it
		LeavePlayground,
		/// Escape's question once the game is over (input::game_over_escape)
		GameOver,
	};
	/// The game's question box over play: the text, a Yes with a left arrow and a No with a right arrow, as the message
	/// box lays them out, taking the input as the message box does until one is clicked
	void ShowGameQuestion(std::u16string text, QuestionAsker asker = QuestionAsker::Playground);
	/// The question's answer once given (true for Yes), then nothing; only to the one who asked it
	std::optional<bool> TakeGameQuestionAnswer(QuestionAsker asker = QuestionAsker::Playground)
	{
		if (_gameQuestionAsker != asker)
		{
			return std::nullopt;
		}
		return std::exchange(_gameQuestionAnswer, std::nullopt);
	}
	/// The save game room's name box over the temple, its name's box holding the name given (SaveNameBox)
	void ShowSaveNameBox(std::u16string_view name);
	/// The name box's answer, once: the name for OK, none inside for Cancel
	[[nodiscard]] std::optional<std::optional<std::u16string>> TakeSaveNameAnswer();
	/// Whether a box with a background panel takes the input: the menu while it is open (not while it fades out) or
	/// the SkipBox. The fight and creature panels and the input prompt icons are not drawn under it
	[[nodiscard]] bool IsBoxActive() const noexcept
	{
		return _menu->IsOpen() || IsSkipBoxShown() || IsGameMessageShown() || _newPlayerBox->IsActive() ||
		       _saveNameBox->IsActive() || _skirmishBox->IsActive() || MultiplayerScreenActive() || _landInfoBox->IsActive() ||
		       _endGameBox->IsOpen() || _boxOverGameFade.has_value();
	}

	/// Asks a new player for their name, over the front end's swirling backdrop; Cancel shows only when someone has a
	/// profile. checkName says whether a name may be taken
	void ShowNewPlayerBox(bool canCancel, NewPlayerBox::CheckName checkName);
	/// The new player's box during play, from the Players page: the screen goes to the front end's backdrop as on a
	/// first start
	void ShowNewPlayerBoxOverGame(bool canCancel, NewPlayerBox::CheckName checkName);
	/// The new player's box is up over the game, or its screen is fading
	/// The new player's box takes the mouse and the keyboard; true when it took the event
	bool ProcessNewPlayerBoxEvent(const SDL_Event& event, glm::u16vec2 resolution);
	bool ProcessSaveNameBoxEvent(const SDL_Event& event);
	[[nodiscard]] NewPlayerBox& GetNewPlayerBox() noexcept { return *_newPlayerBox; }
	/// The skirmish box before any land, over the front end's backdrop as the new player's box (DrawNewPlayerScreen
	/// draws both), listing the lands by these names
	void ShowSkirmishBox(std::vector<std::u16string> lands);
	[[nodiscard]] SkirmishBox& GetSkirmishBox() noexcept { return *_skirmishBox; }
	/// The skirmish box takes the mouse and the keyboard; true when it took the event
	bool ProcessSkirmishBoxEvent(const SDL_Event& event, glm::u16vec2 resolution);
	/// The first of the multiplayer screens, the box of the connections, over the front end's backdrop as the skirmish
	/// box (DrawNewPlayerScreen draws it), listing these lines
	void ShowConnectionBox(std::vector<std::u16string> lines);
	[[nodiscard]] ConnectionBox& GetConnectionBox() noexcept { return *_connectionBox; }
	/// The second of the multiplayer screens, where to find a game, drawn as the connection box
	void ShowFindGameBox();
	[[nodiscard]] FindGameBox& GetFindGameBox() noexcept { return *_findGameBox; }
	/// The third of the multiplayer screens, the games of the local network
	void ShowChannelSelector(std::vector<std::u16string> games, ChannelSelectorBox::PlayersOf playersOf);
	[[nodiscard]] ChannelSelectorBox& GetChannelSelector() noexcept { return *_channelSelector; }
	/// The game room, after joining a game
	void ShowRoomBox(RoomBox::View view);
	[[nodiscard]] RoomBox& GetRoomBox() noexcept { return *_roomBox; }
	/// The multiplayer screens' box up takes the mouse and the keyboard; true when it took the event
	bool ProcessMultiplayerScreensEvent(const SDL_Event& event, glm::u16vec2 resolution);
	/// A box of the multiplayer screens shows
	[[nodiscard]] bool MultiplayerScreenActive() const noexcept
	{
		return _connectionBox->IsActive() || _findGameBox->IsActive() || _channelSelector->IsActive() || _roomBox->IsActive();
	}
	/// A land's script gives the land information box its title, which shows it with an empty list, or a line of its
	/// list. The text is the one the box shows
	void ApplyLandMessage(std::u16string text, bool start);
	[[nodiscard]] LandInfoBox& GetLandInfoBox() noexcept { return *_landInfoBox; }
	/// The end box of a skirmish opens: it closes the menu and the game's message box
	void OpenEndGameBox(EndGameBox::Contents contents);
	[[nodiscard]] EndGameBox& GetEndGameBox() noexcept { return *_endGameBox; }
	/// The new player's screen: the backdrop, swirling on by the frame's milliseconds, the box and the pointer, under
	/// black of an alpha
	void DrawNewPlayerScreen(glm::u16vec2 resolution, glm::ivec2 mouse, uint32_t milliseconds, float frameMilliseconds,
	                         uint8_t black);
	/// The menu as the player's profile has it: greeting them, with their creature's name, symbol and options
	void SetPlayerProfile(std::u16string_view name, std::u16string_view creatureName, int symbol,
	                      const player_profiles::Settings& kept);
	/// The SkipBox's answer once given (its OK), then nothing
	std::optional<int32_t> TakeSkipAnswer() { return std::exchange(_skipAnswer, std::nullopt); }
	/// Whether the Escape key opened the menu over the game since this was last asked
	bool TakeMenuOpenedByKey() noexcept { return std::exchange(_menuOpenedByKey, false); }
	[[nodiscard]] const TextDatabase& GetTexts() const noexcept { return _texts; }
	/// The dialogs' font, which the temple's scrolls are written in too
	[[nodiscard]] const GameFont& GetFont() const noexcept { return _font; }
	/// The font's glyphs, their coverage in the texture's one channel
	[[nodiscard]] const graphics::Texture2D& GetFontTexture() const { return _font.GetTexture(); }

	/// Words shown over the screen, wrapped across the dialogs' 800 by 600 and 60 high from its top, as the temple's
	/// future room shows them
	struct Message
	{
		std::u16string text;
		float alpha;
	};
	void SetMessage(std::optional<Message> message) { _message = std::move(message); }

	/// Lines of words centred at the top of the screen, in black and again in yellow just right of and below, as the
	/// temple's challenge room titles the picture it looks at closely
	struct Caption
	{
		std::vector<std::u16string> lines;
		/// From 0 to 255
		uint8_t alpha;
		/// Words that start a line's height below the top line, broken into lines across the middle half of the screen.
		/// The temple's save game room writes the name of a save here.
		std::u16string details;
	};
	void SetCaption(std::optional<Caption> caption) { _caption = std::move(caption); }

	/// What the hand shows for what it is over
	[[nodiscard]] ToolTips& GetToolTips() noexcept { return _toolTips; }
	/// The creature's status panel shown this frame, or none. It shows its reward row when the values have a reward,
	/// and near the top of the screen without one, as while the camera follows a creature.
	void SetCreaturePanel(std::optional<creature_panel::Values> values) { _creaturePanel = values; }
	/// The fight's panel shown this frame, or none: each fighter's name over its health and stamina
	void SetFightPanel(std::optional<creature_fight_hud::Values> values) { _fightPanel = std::move(values); }
	/// The fight's panel and the creature's status panel are drawn in the renderer's end of the frame, as the original
	/// draws them: over the cinema bars and the dialogue, under the film and the screen fade
	/// (graphics::DrawSceneDesc's hooks). Neither while a dialog is open
	void DrawFightPanelLayer(glm::u16vec2 resolution);
	/// The scripts' clipping window and the words they write across the screen, the newest first, after the fight's
	/// panel; none while a video plays
	void DrawScriptTextLayer(glm::u16vec2 resolution);
	void DrawCreaturePanelLayer(glm::u16vec2 resolution);

private:
	/// The tattoo editor's dialog takes the mouse while it is open, and of the keyboard Enter and Escape
	bool ProcessTattooEditorEvent(const SDL_Event& event);
	/// Whether the tattoo editor that the menu's Players page opened stands in the menu's place
	[[nodiscard]] bool IsMenuCovered() const;
	/// The game's message box takes the mouse while it is shown; true when it took the event
	bool ProcessGameMessageEvent(const SDL_Event& event);
	/// The story history's buttons take the mouse only over a button; true when they took the event
	bool ProcessStoryHistoryEvent(const SDL_Event& event);
	/// The land information box takes the mouse and the keyboard while it is up; true when it took the event
	bool ProcessLandInfoBoxEvent(const SDL_Event& event);
	/// The end box takes the mouse and every key while it is open, Escape doing nothing; true when it took the event
	bool ProcessEndGameBoxEvent(const SDL_Event& event);
	/// The dialog opens with the tattoo editor and follows it every frame
	void UpdateTattooEditor(float deltaSeconds);
	/// The creature's status panel, at the left of the screen
	void DrawCreaturePanel(glm::u16vec2 resolution);
	/// The fight's panel, at the top left of the screen
	void DrawFightPanel(glm::u16vec2 resolution);
	/// A bar of the creature's panels: its framed box, its fill from its left (or its middle, with a line there)
	/// brightening towards where it ends, and shadows inside its frame. The bar is in the dialogs' space of the
	/// screen, and each corner of each of its parts goes to the screen on its own.
	void DrawStatBar(const creature_panel::Rect& bar, float fill, glm::u8vec3 colour, bool fromMiddle, glm::u16vec2 resolution);
	/// The caption at the top of the screen
	void DrawCaption(glm::u16vec2 resolution);
	/// The front end's swirling backdrop over the screen's 4:3 box, the swirls turning by the frame's milliseconds
	void DrawMenuBackdrop(glm::u16vec2 resolution, float frameMilliseconds);

	TextDatabase _texts;
	GameFont _font;
	std::shared_ptr<graphics::Texture2D> _atlas; ///< from the texture cache, as _symbols and _mice
	std::unique_ptr<graphics::Texture2D> _fontTexture;
	std::shared_ptr<graphics::Texture2D> _symbols;
	std::shared_ptr<graphics::Texture2D> _mice;
	Canvas _canvas;
	Canvas _pointerCanvas {graphics::RenderPass::Cursor};
	/// The panels' canvas, in the renderer's end of frame view, in its order there
	Canvas _panelCanvas {graphics::RenderPass::ScreenOverlay, Canvas::ViewUse::Shared};
	/// What the tattoo editor draws over the body it shows from the Players page
	Canvas _overCreatureCanvas {graphics::RenderPass::InterfaceOverCreatures};
	DialogPainter _painter;
	DialogPainter _panelPainter;
	DialogPainter _overCreaturePainter;
	std::unique_ptr<GameMenu> _menu;
	std::unique_ptr<TattooEditorDialog> _tattooEditor;
	std::unique_ptr<StoryHistoryBox> _storyHistoryBox;
	std::unique_ptr<NewPlayerBox> _newPlayerBox;
	std::unique_ptr<SkirmishBox> _skirmishBox;
	std::unique_ptr<ConnectionBox> _connectionBox;
	std::unique_ptr<FindGameBox> _findGameBox;
	std::unique_ptr<ChannelSelectorBox> _channelSelector;
	std::unique_ptr<RoomBox> _roomBox;
	std::unique_ptr<LandInfoBox> _landInfoBox;
	std::unique_ptr<EndGameBox> _endGameBox;
	std::unique_ptr<SaveNameBox> _saveNameBox;
	/// The front end's backdrop: its texture, repeating, its swirls and the two layers' texture coordinates
	std::shared_ptr<graphics::Texture2D> _backdrop;
	std::optional<menu_backdrop::Swirls> _backdropSwirls;
	std::array<menu_backdrop::Layer, menu_backdrop::k_Layers> _backdropLayers {};
	menu_backdrop::Pace _backdropPace;
	/// The clock when the backdrop was last drawn over the game, none while it isn't
	std::optional<uint32_t> _lastBackdropTicks;
	/// The black of the new player's box's screen over the game, from the Players page, while it is up or fading
	std::optional<menu_backdrop::Fade> _boxOverGameFade;
	/// Whether the left mouse button is down, while the tattoo editor's dialog has the mouse
	bool _leftButtonDown {false};
	GameMenu::Action _action {GameMenu::Action::None};
	std::optional<SkipBox> _skipBox;
	/// The game's own message box: its text and OK, fading in, and whether its OK was clicked
	struct GameMessage
	{
		std::unique_ptr<Dialog> box;
		Zoomer fade;
		bool answered {false};
		/// A question's answer, once one of its buttons is clicked
		std::optional<bool> answer;
	};
	std::optional<GameMessage> _gameMessage;
	/// The message box answered, drawn as it fades out; it takes no input
	std::optional<GameMessage> _leavingGameMessage;
	std::optional<bool> _gameQuestionAnswer;
	/// Who asked the question shown last
	QuestionAsker _gameQuestionAsker {QuestionAsker::Playground};
	std::optional<int32_t> _skipAnswer;
	bool _menuOpenedByKey {false};
	std::optional<Message> _message;
	std::optional<Caption> _caption;
	ToolTips _toolTips;
	std::optional<creature_panel::Values> _creaturePanel;
	std::optional<creature_fight_hud::Values> _fightPanel;
};

} // namespace openblack::gui
