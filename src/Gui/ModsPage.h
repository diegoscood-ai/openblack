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

#include <algorithm>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include "ModLog.h"
#include "ModSdk/ModRefusal.h"

// The Mods page's tree of mods (docs/wiki/sdk/mods.md#the-mods-tab): a mod that requires another is shown under it,
// as pure functions of which mods require which. Not a page of the original
namespace openblack::gui::mods_page
{

/// The mod id a `requires` entry names: its text up to the first space or comparison (`grass >= 1.0` names grass)
[[nodiscard]] std::string_view RequiredId(std::string_view entry);

/// The mods' texts read once for each folder and language, and read again only when their files change: `stamp` is what
/// the files are now (their times and sizes, as the caller sees them), `read` reads them. The Mods tab's list is made
/// again on every switch, so without it every mod's text files, and its libraries' for each mod, were read each time
class TextsCache
{
public:
	using Texts = std::map<std::string, std::string>;
	[[nodiscard]] const Texts& Get(const std::string& folder, std::string_view language, uint64_t stamp,
	                               const std::function<Texts()>& read);

private:
	struct Kept
	{
		uint64_t stamp {0};
		Texts texts;
	};
	std::map<std::pair<std::string, std::string>, Kept, std::less<>> _kept;
};

/// A mod's texts in the game's language for its Mods tab page: its own, and for a setting's text it has not
/// (`setting.<id>`, a list's `setting.<list>.<field>`), the first of the mods it requires that has it, in their order, so
/// that the settings a library puts on every page (the nature's wind and hand bend) show in the library's words
[[nodiscard]] std::map<std::string, std::string>
WithRequiredTexts(std::map<std::string, std::string> own, std::span<const std::map<std::string, std::string>> required);

/// The Mods page's list scrolled: the first of `rows` rows shown, `shown` at a time, kept from 0 to the last start
/// that still fills the list (0 when they all fit)
[[nodiscard]] constexpr size_t ClampScroll(int64_t first, size_t rows, size_t shown)
{
	const auto most = rows > shown ? static_cast<int64_t>(rows - shown) : int64_t {0};
	return static_cast<size_t>(std::clamp(first, int64_t {0}, most));
}
/// The rows shown from a scroll: [first, end) of `rows`, the scroll clamped first
struct RowRange
{
	size_t first {0};
	size_t end {0};

	bool operator==(const RowRange&) const = default;
};
[[nodiscard]] constexpr RowRange ShownRows(size_t rows, size_t shown, int64_t first)
{
	const auto start = ClampScroll(first, rows, shown);
	return {.first = start, .end = std::min(rows, start + shown)};
}

/// For each mod, the mod that keeps it from running: the first it requires that is switched off or is itself kept
/// from running, by index; nothing when every mod it requires runs (a cycle keeps none of its mods)
[[nodiscard]] std::vector<std::optional<size_t>> BlockedBy(const std::vector<std::vector<size_t>>& required,
                                                           const std::vector<bool>& enabled);

/// A list setting on a mod's settings page: its name, its items in their order, and for each item its fields' settings,
/// by index, in their order
struct SettingsList
{
	std::string name;
	std::vector<std::string> items;
	std::vector<std::vector<size_t>> fields;
};

/// A mod's settings page's groups: the settings that stand alone, by index, and the lists, in the order first met
struct SettingsPlan
{
	std::vector<size_t> alone;
	std::vector<SettingsList> lists;
};

/// The groups of a mod's settings by their names: a name `<list>.<item>.<field>` is a list's (no other name has a dot)
[[nodiscard]] SettingsPlan PlanSettings(std::span<const std::string> names);

/// Where a settings page's columns are, across the 800-wide menu (the labels from x 60): the labels' end, the controls, and a
/// slider's value after its control; beside a list's preview (the 200-wide box at x 560) the controls are narrower and every
/// column ends before the box
struct SettingsColumns
{
	int labelRight {410};
	int controlLeft {420};
	int controlRight {700};
	int valueLeft {710};
	int valueRight {790};
};
/// The preview's box: its left edge and its side
inline constexpr int k_PreviewBoxLeft = 560;
inline constexpr int k_PreviewBoxSide = 200;
/// The room a slider's value needs, for three digits and a sign
inline constexpr int k_ValueWidth = 60;
[[nodiscard]] SettingsColumns ColumnsOf(bool besidePreview);

/// The settings page's rows, down the 600-high menu: the first from y 120, a row 48 apart, every row ending by y 520,
/// above the page's buttons (Back, Previous and Next, from y 530)
inline constexpr int k_SettingsTop = 120;
inline constexpr int k_SettingsRowSpacing = 48;
inline constexpr int k_SettingsBottom = 520;
inline constexpr int k_PageButtonsTop = 530;

/// A page of a mod's settings: the settings alone it shows, by their indices, and the lists, by their places in
/// SettingsPlan::lists, each with the range of its fields it shows ([first, end) of an item's fields, every item alike)
struct SettingsPage
{
	struct Fields
	{
		size_t first {0};
		size_t end {0};

		bool operator==(const Fields&) const = default;
	};
	std::vector<size_t> alone;
	std::vector<size_t> lists;
	std::vector<Fields> fields;

	bool operator==(const SettingsPage&) const = default;
};

/// A list's item picker: the item `by` steps on from `picked` of `count`, round from the last to the first and back
[[nodiscard]] constexpr size_t StepItem(size_t picked, size_t count, int by)
{
	if (count == 0)
	{
		return 0;
	}
	const auto items = static_cast<int64_t>(count);
	const auto at = (static_cast<int64_t>(std::min(picked, count - 1)) + (by % items) + items) % items;
	return static_cast<size_t>(at);
}
/// The picker's label: the item's name and its place, "Grass 1  3 / 42"
[[nodiscard]] std::u16string PickerLabel(std::u16string_view name, size_t picked, size_t count);
/// A list item's name as its picker shows it when its mod gives it no text: its words apart and its first letter a
/// capital (`meadow_grass_1`, a kind named by its file, is "Meadow grass 1")
[[nodiscard]] std::string ReadableName(std::string_view item);

/// The height a list's `field`-th field takes: the tallest of its items' (`heights` by setting index)
[[nodiscard]] int FieldHeight(const SettingsList& list, size_t field, std::span<const int> heights);

/// A mod's settings in pages `pageHeight` high: the settings alone in their order, each its height (`heights`, by
/// setting index), a page full going on to the next; then each list on a page of its own, its picker row
/// (`pickerHeight`) and then its fields; the fields that do not fit go on to the next page, under the picker again. A
/// setting taller than a page has a page to itself. At least one page
/// With sections (a mod that declares headings): `headings` marks the settings alone that are a section's heading, by
/// setting index; a heading goes on to the next page with the setting under it rather than end a page, and a section
/// that goes on past a page's end has its heading again at the next page's top; each list has a heading of its own,
/// `listHeading` high, over its picker (0 for none)
[[nodiscard]] std::vector<SettingsPage> PagesOf(const SettingsPlan& plan, std::span<const int> heights, int pickerHeight,
                                                int pageHeight, const std::vector<bool>& headings = {}, int listHeading = 0);

/// Where a page's rows go from y `top`: each setting shown by its top (every item's field of one place at the same
/// top), each list's picker row by its top, and the first y below them all
struct PageLayout
{
	std::vector<std::pair<size_t, int>> settingTops;
	std::vector<std::pair<size_t, int>> pickerTops;
	/// each list's heading's top, above its picker, with `listHeading` above 0
	std::vector<std::pair<size_t, int>> listHeadingTops;
	int bottom {0};
};
[[nodiscard]] PageLayout LayOut(const SettingsPlan& plan, const SettingsPage& page, std::span<const int> heights,
                                int pickerHeight, int top, int listHeading = 0);
/// A section's heading row on the settings page
inline constexpr int k_SectionHeight = 40;

/// A set's checkboxes: on rows of their own under the set's label, from k_SetIndent past the labels' column to the
/// right edge, each box k_SetBoxSide square with its value's name beside it on the right. As many columns as the widest
/// name leaves room for, from one to k_SetColumns
inline constexpr size_t k_SetColumns = 4;
inline constexpr int k_SetBoxSide = 25;
inline constexpr int k_SetLabelGap = 10;
inline constexpr int k_SetIndent = 10;
/// The set's label row, and each row of its boxes
inline constexpr int k_SetLabelRow = 40;
inline constexpr int k_SetRowSpacing = 32;
[[nodiscard]] constexpr size_t SetColumnsFor(int room, int widestLabel)
{
	const int fit = room / (k_SetBoxSide + widestLabel + k_SetLabelGap);
	return fit < 1 ? size_t {1} : std::min(static_cast<size_t>(fit), k_SetColumns);
}
/// The rows a set's checkboxes take, `columns` a row
[[nodiscard]] constexpr size_t SetRows(size_t values, size_t columns = k_SetColumns)
{
	return values == 0 ? 1 : (values + columns - 1) / columns;
}
/// The height a set takes on the page: its label row and its boxes' rows
[[nodiscard]] constexpr int SetHeight(size_t values, size_t columns)
{
	return k_SetLabelRow + (static_cast<int>(SetRows(values, columns)) * k_SetRowSpacing);
}
/// A set's box: its top left corner
struct BoxPlace
{
	int left {0};
	int top {0};

	bool operator==(const BoxPlace&) const = default;
};
/// The set's boxes of a set whose row starts at `top`, between `left` and `right`
[[nodiscard]] std::vector<BoxPlace> PlaceSet(size_t values, size_t columns, int left, int right, int top);

/// The Mods page's own words (not the original's, not a mod's), in English and in Spanish
enum class Words : uint8_t
{
	Title,
	Settings,
	FromTheNextGame,
	SwitchedOff,
	CannotRun,
	AlsoSwitchedOn,
	IsALibraryThat,
	NeedsSwitchThatOff,
	Overrides,
	AlsoChangedBy,
	WinsByLoadOrder,
	MoreConflicts,
	Next,
	Previous,
	DetailNeeds,
	DetailNeededBy,
	DetailOnlineEvery,
	DetailOnlineClient,
	DetailOnlineOffline,
	DetailConflicts,
	DetailCannotRun,
	DetailCost,
	MarkConflict,
	DetailLeftOut,
	StatusMissing,
	StatusRestartOn,
	StatusRestartOff,
	StatusNextLand,
	DebugButton,
	ExportButton,
	DebugHeading,
	DebugNothing,
	Exported,
	SourceRenamed,
	SourceDefault,
	SourceMod,
	SourceType,
	Edited,
	NotEdited,
	CostLight,
	CostMedium,
	CostHeavy,
	CostPerTurn,
	ReasonNotOn,
	ReasonVersion,
	ReasonNoVersion,
	ReasonRefused,
	ReasonCycle,
	ReasonEntry,
	ReasonManifest,
	ReasonApi,
	ReasonClientPlay,
	ReasonClientFile,
	_count
};
/// The words in a language by its code (helptext::LanguageCode): Spanish for `es`, English for any other
[[nodiscard]] std::u16string_view WordsOf(Words words, std::string_view language);

/// The loader's reason a mod is refused (ModRefusal), in the language's words, its mod ids, ranges, versions and
/// file put in; empty when it is not refused
[[nodiscard]] std::u16string RefusalReasonOf(const ModRefusal& refusal, std::string_view language);

/// A mod's conflict mark on its row: "overrides X, also changed by Y; Z wins by load order", then " (+N more)" for its
/// other conflicts, in the language's words
[[nodiscard]] std::u16string ConflictLineOf(std::u16string_view thing, std::span<const std::u16string> others,
                                            std::u16string_view winner, size_t more, std::string_view language);

/// The Mods page's title, "Mods" in every language and mode (the loader's own details are the debug panel's)
[[nodiscard]] std::u16string TitleOf(std::string_view language);

/// A mod's cost as the Mods tab's panel says it in normal mode: light under 0.2 ms a turn, medium under 1 ms (the
/// mods' report's slow line), heavy from it; the exact figures only in debug mode
[[nodiscard]] std::u16string_view CostWordOf(double averageMilliseconds, std::string_view language);
/// A mod's cost line on the Mods tab's panel, all in the language's words: in normal mode its word (CostWordOf), none
/// without a time; in debug mode the word, then its time a turn and its scripts' memory, then the memory the memory rows
/// charge it ("Ligero: 0.000 ms por turno, Lua 100.6 KiB; 1.5 MB"), each part only when known
[[nodiscard]] std::u16string CostTextOf(std::optional<double> averageMilliseconds, std::optional<double> luaKiB,
                                        std::optional<double> memoryMB, bool debug, std::string_view language);

/// The Mods tab's list, one flat list in the mods folder's order: each mod's row is its picture, its switch, its name
/// with a mark for a conflict (Words::MarkConflict), and its status icon (RowStatusOf)
[[nodiscard]] std::u16string ListRowOf(std::u16string_view name, bool conflict, std::string_view language);

/// A mod's row's status and why, in the page's words, as its icon's tooltip shows it
/// The colours of a mod's row by its status: a stop's row red, a restart's yellow, its
/// name in that colour and a soft band of it behind the row; an Ok row and a switched-off one keep the page's own
struct RowColours
{
	std::optional<glm::vec4> text;
	std::optional<glm::vec4> band;

	bool operator==(const RowColours&) const = default;
};
[[nodiscard]] RowColours RowColoursOf(mod_log::Status status);

struct RowStatus
{
	mod_log::Status status {mod_log::Status::Off};
	std::u16string reason;

	bool operator==(const RowStatus&) const = default;
};
/// A row's status now, as the player switches mods: an error while a mod it needs (`blocker`, its name) is off or
/// cannot run, or while the load order refuses it (`refused`, why); a restart while its switch differs from what runs
/// (`active`); nothing while it is off; else an error when it said one at the start (`atStartError`, its first), a
/// warning while one of its hooks stopped alone (`hookStopped`, its line) or a `play` setting changed waits for the
/// next land (`playPending`), or all well. The page's own form of mod_log::StatusOf
[[nodiscard]] RowStatus RowStatusOf(bool enabled, bool active, std::optional<std::u16string_view> blocker,
                                    std::u16string_view refused, std::u16string_view atStartError,
                                    std::u16string_view hookStopped, bool playPending, std::string_view language);

/// A mod's (or the loader's, by its name) status and the lines it said, for the Mods tab's debug panel
struct DebugGroup
{
	std::u16string name;
	RowStatus status;
	std::vector<mod_log::Line> lines;
};
/// A row of the debug panel: a mod's name, or one of its errors or warnings under it
struct DebugEntry
{
	std::u16string text;
	bool heading {false};
	mod_log::Severity severity {mod_log::Severity::Info};
	/// the group (its index in the list given) it belongs to
	size_t group {0};

	bool operator==(const DebugEntry&) const = default;
};
/// Whether the Mods tab shows its Debug button: always in debug mode, in normal mode
/// only while some mod's row has a stop or a warning sign (an error, or a restart waited for); none with no mods
[[nodiscard]] bool ShowsDebugButton(bool debugMode, std::span<const RowStatus> statuses);

/// The debug panel's rows: each group with an error or a warning, its name, then its status's reason when it has an
/// error (an error) or waits for a restart (a warning), then those lines (`ERROR` or `WARNING` before each, the
/// technical words kept in every language), the other lines left out; none when no group has one
[[nodiscard]] std::vector<DebugEntry> DebugEntriesOf(std::span<const DebugGroup> groups);

/// What the Mods tab's panel shows of the mod picked in the list
struct ModDetail
{
	std::u16string name;
	std::u16string version;
	std::u16string author;
	std::u16string description;
	/// the mods it requires, and those of the list that require it, by their names
	std::vector<std::u16string> needs;
	std::vector<std::u16string> neededBy;
	/// its role in an online game: 0 every player needs it, 1 this computer's alone, 2 not in online games; and
	/// whether its mod.txt gives it (the panel says nothing of it otherwise)
	int online {0};
	bool onlineGiven {false};
	/// what it changes that another switched-on mod changes too (ConflictLineOf), empty for none
	std::u16string conflict;
	/// why it cannot run (the load order's refusal, or a mod it needs switched off), empty when it can
	std::u16string broken;
	/// its cost and memory, as the mods' report gives them, empty before any
	std::u16string cost;
	/// its files the game left out, each "<file>: <why>" (a retexture mod's pictures of another shape)
	std::vector<std::u16string> leftOut;
};
/// The panel's text: its title (the name), its byline (the version and the author), the description, the labels of its
/// two rows of icons (what it needs, what needs it; the icons are the mods' pictures, their names in a tooltip), then a
/// line each for its online part (when its mod.txt gives one), its conflicts, why it cannot run and its cost, the empty
/// ones left out
struct DetailText
{
	std::u16string title;
	std::u16string byline;
	std::u16string description;
	std::u16string needsLabel;
	std::u16string neededByLabel;
	std::vector<std::u16string> needs;
	std::vector<std::u16string> neededBy;
	std::vector<std::u16string> lines;
};
[[nodiscard]] DetailText DetailOf(const ModDetail& mod, std::string_view language);

/// Where the Mods tab's list and panel stand on the 800 by 600 page: the list on the left with its scroll bar; the
/// panel on the right, top to bottom: the title, the byline, the picture centred, the rows of icons, the lines, the
/// description (its scroll bar right of the panel) and the settings button
struct TabLayout
{
	int listRight;
	int barLeft;
	int panelLeft;
	int panelRight;
	int titleTop;
	int titleSize;
	int bylineSize;
	int pictureSide;
	int iconSide;
	int iconSpacing;
	int iconLabelWidth;
	int lineSpacing;
	int textSize;
	int settingsTop;
};
inline constexpr TabLayout k_TabLayout {.listRight = 430,
                                        .barLeft = 436,
                                        .panelLeft = 466,
                                        .panelRight = 746,
                                        .titleTop = 104,
                                        .titleSize = 30,
                                        .bylineSize = 18,
                                        .pictureSide = 104,
                                        .iconSide = 34,
                                        .iconSpacing = 38,
                                        .iconLabelWidth = 120,
                                        .lineSpacing = 24,
                                        .textSize = 20,
                                        .settingsTop = 500};

/// The panel's places for a mod with `needs` and `neededBy` icons and `lines` lines: each row of icons as many as fit
/// right of its label, a row more for the rest; the lines that fit above the settings button; the description's rows
/// under them, none when no room is left
struct PanelPlan
{
	int bylineTop {0};
	int pictureLeft {0};
	int pictureTop {0};
	/// the icon `n` of each row, its top left corner
	std::vector<glm::ivec2> needs;
	std::vector<glm::ivec2> neededBy;
	/// the labels' tops, none for an empty row
	std::optional<int> needsTop;
	std::optional<int> neededByTop;
	std::vector<int> lineTops;
	int descriptionTop {0};
	size_t descriptionRows {0};
};
[[nodiscard]] PanelPlan PlanPanel(size_t needs, size_t neededBy, size_t lines);

/// The first row of a description of `rows` wrapped rows shown `shown` at a time, scrolled to `first`: kept so the last
/// page is full
[[nodiscard]] size_t ClampDescription(int64_t first, size_t rows, size_t shown);

/// The picture of a mod with no preview.png: a square of `side` texels in red, green, blue and alpha, row by row, a
/// dark grey with a lighter frame two texels wide and a lighter diamond in its middle
[[nodiscard]] std::vector<uint8_t> DefaultPreview(uint32_t side);

} // namespace openblack::gui::mods_page
