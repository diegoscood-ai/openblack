/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModsPage.h"

#include <algorithm>
#include <array>
#include <format>
#include <functional>
#include <initializer_list>
#include <iterator>

#include "TextDatabase.h"

namespace openblack::gui::mods_page
{

const TextsCache::Texts& TextsCache::Get(const std::string& folder, std::string_view language, uint64_t stamp,
                                         const std::function<Texts()>& read)
{
	auto [kept, made] = _kept.try_emplace({folder, std::string(language)});
	if (made || kept->second.stamp != stamp)
	{
		kept->second = {.stamp = stamp, .texts = read ? read() : Texts {}};
	}
	return kept->second.texts;
}

std::map<std::string, std::string> WithRequiredTexts(std::map<std::string, std::string> own,
                                                     std::span<const std::map<std::string, std::string>> required)
{
	constexpr std::string_view k_Setting = "setting.";
	for (const auto& texts : required)
	{
		for (const auto& [key, text] : texts)
		{
			if (key.starts_with(k_Setting))
			{
				own.try_emplace(key, text);
			}
		}
	}
	return own;
}

std::string_view RequiredId(std::string_view entry)
{
	const auto start = entry.find_first_not_of(" \t");
	if (start == std::string_view::npos)
	{
		return {};
	}
	entry.remove_prefix(start);
	return entry.substr(0, entry.find_first_of(" \t<>="));
}

std::vector<std::optional<size_t>> BlockedBy(const std::vector<std::vector<size_t>>& required, const std::vector<bool>& enabled)
{
	const size_t count = required.size();
	std::vector<std::optional<size_t>> blocked(count);
	// 0 not looked at, 1 being looked at (a cycle met there keeps nothing), 2 settled
	std::vector<uint8_t> state(count, 0);
	const std::function<void(size_t)> settle = [&](size_t mod) {
		state[mod] = 1;
		for (const auto other : required[mod])
		{
			if (other >= count || other == mod)
			{
				continue;
			}
			if (state[other] == 0)
			{
				settle(other);
			}
			const bool off = other >= enabled.size() || !enabled[other];
			if (off || (state[other] == 2 && blocked[other].has_value()))
			{
				blocked[mod] = other;
				break;
			}
		}
		state[mod] = 2;
	};
	for (size_t i = 0; i < count; ++i)
	{
		if (state[i] == 0)
		{
			settle(i);
		}
	}
	return blocked;
}

SettingsPlan PlanSettings(std::span<const std::string> names)
{
	SettingsPlan plan;
	for (size_t i = 0; i < names.size(); ++i)
	{
		const std::string_view name = names[i];
		const auto first = name.find('.');
		const auto second = first == std::string_view::npos ? std::string_view::npos : name.find('.', first + 1);
		if (second == std::string_view::npos)
		{
			plan.alone.push_back(i);
			continue;
		}
		const auto list = name.substr(0, first);
		const auto item = name.substr(first + 1, second - first - 1);
		auto found = std::ranges::find_if(plan.lists, [list](const SettingsList& kept) { return kept.name == list; });
		if (found == plan.lists.end())
		{
			plan.lists.push_back({.name = std::string(list)});
			found = std::prev(plan.lists.end());
		}
		auto at = std::ranges::find(found->items, item);
		if (at == found->items.end())
		{
			found->items.emplace_back(item);
			found->fields.emplace_back();
			at = std::prev(found->items.end());
		}
		found->fields.at(static_cast<size_t>(std::distance(found->items.begin(), at))).push_back(i);
	}
	return plan;
}

std::u16string_view WordsOf(Words words, std::string_view language)
{
	constexpr size_t k_Count = static_cast<size_t>(Words::_count);
	constexpr std::array<std::u16string_view, k_Count> k_English = {
	    u"Mods",
	    u"Settings",
	    u" (from the next game)",
	    u", switched off",
	    u", which cannot run",
	    u"Also switched on, needed by ",
	    u" is a library that ",
	    u" needs: switch that off first",
	    u"overrides ",
	    u", also changed by ",
	    u" wins by load order",
	    u" (+{n} more)",
	    u"Next",
	    u"Previous",
	    u"Needs: ",
	    u"Needed by: ",
	    u"Online: every player needs it",
	    u"Online: this computer only (presentation)",
	    u"Online: not in online games",
	    u"Conflicts: ",
	    u"Cannot run: ",
	    u"Cost: ",
	    u" (!)",
	    u"Left out: ",
	    u"Missing: ",
	    u"Restart to apply (switched on)",
	    u"Restart to apply (switched off)",
	    u"Applies from the next land",
	    u"Debug",
	    u"Export",
	    u"Errors and warnings",
	    u"No errors or warnings",
	    u"Exported: ",
	    u"Words: from its name (renamed)",
	    u"Words: the library's default",
	    u"Words: a mod's",
	    u"Words: none, its type's",
	    u"Edited",
	    u"As exported",
	    u"Light",
	    u"Medium",
	    u"Heavy",
	    u"ms a turn",
	    u"Needs {id}, which is not switched on",
	    u"Needs {id} {range}, but {id} is version {version}",
	    u"Needs {id} {range}, but {id} has no version",
	    u"Needs {id}, which cannot run",
	    u"In a loop of requires and load order: {detail}",
	    u"Its requires entry \"{detail}\" is not a mod id with an optional version range (such as \"grass >= 1.0\")",
	    u"Its mod.txt does not read: {detail}",
	    u"Written for API level {version}; the game's is {range}",
	    u"Says online: client, but changes play (affects: play, or no affects line)",
	    u"Says online: client, but replaces {detail}, which can change play (only pictures and sounds can be client)",
	};
	constexpr std::array<std::u16string_view, k_Count> k_Spanish = {
	    u"Mods",
	    u"Ajustes",
	    u" (desde la pr\u00f3xima partida)",
	    u", desactivado",
	    u", que no puede funcionar",
	    u"Tambi\u00e9n activados, los necesita ",
	    u" es una biblioteca que ",
	    u" necesita: desactiva ese antes",
	    u"cambia ",
	    u", que tambi\u00e9n cambia ",
	    u" gana por el orden de carga",
	    u" (+{n} m\u00e1s)",
	    u"Siguiente",
	    u"Anterior",
	    u"Necesita: ",
	    u"Lo necesitan: ",
	    u"En l\u00ednea: todos los jugadores lo necesitan",
	    u"En l\u00ednea: solo este equipo (presentaci\u00f3n)",
	    u"En l\u00ednea: no en partidas en l\u00ednea",
	    u"Conflictos: ",
	    u"No puede funcionar: ",
	    u"Coste: ",
	    u" (!)",
	    u"Descartado: ",
	    u"Falta: ",
	    u"Reinicia para aplicarlo (activado)",
	    u"Reinicia para aplicarlo (desactivado)",
	    u"Se aplica desde la pr\u00f3xima tierra",
	    u"Debug",
	    u"Exportar",
	    u"Errores y avisos",
	    u"Ni errores ni avisos",
	    u"Exportado: ",
	    u"Palabras: de su nombre (renombrada)",
	    u"Palabras: las de la biblioteca",
	    u"Palabras: las de un mod",
	    u"Palabras: ninguna, las de su tipo",
	    u"Editada",
	    u"Como se export\u00f3",
	    u"Ligero",
	    u"Medio",
	    u"Pesado",
	    u"ms por turno",
	    u"Necesita {id}, que no est\u00e1 activado",
	    u"Necesita {id} {range}, pero {id} es la versi\u00f3n {version}",
	    u"Necesita {id} {range}, pero {id} no tiene versi\u00f3n",
	    u"Necesita {id}, que no puede funcionar",
	    u"En un bucle de requisitos y orden de carga: {detail}",
	    u"Su requisito \"{detail}\" no es un id de mod con un rango de versiones opcional (como \"grass >= 1.0\")",
	    u"Su mod.txt no se puede leer: {detail}",
	    u"Escrito para el nivel de API {version}; el del juego es el {range}",
	    u"Dice online: client, pero cambia la partida (affects: play, o sin l\u00ednea affects)",
	    u"Dice online: client, pero reemplaza {detail}, que puede cambiar la partida (solo im\u00e1genes y sonidos pueden ser "
	    u"client)",
	};
	return (language == "es" ? k_Spanish : k_English).at(static_cast<size_t>(words));
}

std::u16string ListRowOf(std::u16string_view name, bool conflict, std::string_view language)
{
	std::u16string row(name);
	if (conflict)
	{
		row.append(WordsOf(Words::MarkConflict, language));
	}
	return row;
}

bool ShowsDebugButton(bool debugMode, std::span<const RowStatus> statuses)
{
	return debugMode || std::ranges::any_of(statuses, [](const RowStatus& one) {
		       return one.status == mod_log::Status::Error || one.status == mod_log::Status::Restart;
	       });
}

RowColours RowColoursOf(mod_log::Status status)
{
	switch (status)
	{
	case mod_log::Status::Error:
		return {.text = glm::vec4(1.0f, 0.45f, 0.4f, 1.0f), .band = glm::vec4(0.85f, 0.1f, 0.08f, 0.3f)};
	case mod_log::Status::Restart:
	case mod_log::Status::Warning:
		return {.text = glm::vec4(1.0f, 0.85f, 0.3f, 1.0f), .band = glm::vec4(0.9f, 0.7f, 0.05f, 0.25f)};
	default:
		return {};
	}
}

std::u16string RefusalReasonOf(const ModRefusal& refusal, std::string_view language)
{
	// each refusal's words on the page, in the enum's order (a kind added to ModRefusalKind does not build without one)
	constexpr std::array<std::pair<ModRefusalKind, Words>, 11> k_Reasons {{
	    {ModRefusalKind::None, Words::Title},
	    {ModRefusalKind::NotSwitchedOn, Words::ReasonNotOn},
	    {ModRefusalKind::OutOfRange, Words::ReasonVersion},
	    {ModRefusalKind::NoVersion, Words::ReasonNoVersion},
	    {ModRefusalKind::RequirementRefused, Words::ReasonRefused},
	    {ModRefusalKind::Cycle, Words::ReasonCycle},
	    {ModRefusalKind::BadEntry, Words::ReasonEntry},
	    {ModRefusalKind::Unreadable, Words::ReasonManifest},
	    {ModRefusalKind::ApiLevel, Words::ReasonApi},
	    {ModRefusalKind::ClientChangesPlay, Words::ReasonClientPlay},
	    {ModRefusalKind::ClientReplaces, Words::ReasonClientFile},
	}};
	static_assert(CoversEveryRefusal(k_Reasons), "every refusal has its words on the Mods page, in the enum's order");
	if (!refusal.Refused())
	{
		return {};
	}
	const auto words = k_Reasons.at(static_cast<size_t>(refusal.kind)).second;
	return FillRefusal(std::u16string(WordsOf(words, language)), refusal,
	                   [](const std::string& value) { return ToUtf16(value); });
}

RowStatus RowStatusOf(bool enabled, bool active, std::optional<std::u16string_view> blocker, std::u16string_view refused,
                      std::u16string_view atStartError, std::u16string_view hookStopped, bool playPending,
                      std::string_view language)
{
	if (enabled && blocker.has_value())
	{
		return {.status = mod_log::Status::Error,
		        .reason = std::u16string(WordsOf(Words::StatusMissing, language)).append(*blocker)};
	}
	if (enabled && !refused.empty())
	{
		return {.status = mod_log::Status::Error, .reason = std::u16string(refused)};
	}
	if (enabled != active)
	{
		return {.status = mod_log::Status::Restart,
		        .reason = std::u16string(WordsOf(enabled ? Words::StatusRestartOn : Words::StatusRestartOff, language))};
	}
	if (!enabled)
	{
		return {};
	}
	if (!atStartError.empty())
	{
		return {.status = mod_log::Status::Error, .reason = std::u16string(atStartError)};
	}
	if (!hookStopped.empty())
	{
		return {.status = mod_log::Status::Warning, .reason = std::u16string(hookStopped)};
	}
	if (playPending)
	{
		return {.status = mod_log::Status::Restart, .reason = std::u16string(WordsOf(Words::StatusNextLand, language))};
	}
	return {.status = mod_log::Status::Ok};
}

std::vector<DebugEntry> DebugEntriesOf(std::span<const DebugGroup> groups)
{
	std::vector<DebugEntry> entries;
	for (size_t group = 0; group < groups.size(); ++group)
	{
		bool named = false;
		const auto add = [&](mod_log::Severity severity, std::u16string_view said) {
			if (!named)
			{
				entries.push_back({.text = groups[group].name, .heading = true, .group = group});
				named = true;
			}
			std::u16string text(severity == mod_log::Severity::Error ? u"ERROR  " : u"WARNING  ");
			entries.push_back({.text = text.append(said), .severity = severity, .group = group});
		};
		const auto& status = groups[group].status;
		if (status.status == mod_log::Status::Error || status.status == mod_log::Status::Restart)
		{
			add(status.status == mod_log::Status::Error ? mod_log::Severity::Error : mod_log::Severity::Warning, status.reason);
		}
		for (const auto& line : groups[group].lines)
		{
			// the error its status already gives is not said twice
			if (const auto said = ToUtf16(line.text);
			    (line.severity == mod_log::Severity::Error || line.severity == mod_log::Severity::Warning) &&
			    !(status.status == mod_log::Status::Error && said == status.reason))
			{
				add(line.severity, said);
			}
		}
	}
	return entries;
}

DetailText DetailOf(const ModDetail& mod, std::string_view language)
{
	DetailText text;
	text.title = mod.name;
	text.byline = mod.version;
	if (!mod.author.empty())
	{
		text.byline.append(text.byline.empty() ? u"" : u" ").append(u"(").append(mod.author).append(u")");
	}
	text.description = mod.description;
	// the labels without their trailing space: the icons stand right of them
	const auto label = [language](Words words) {
		std::u16string words16(WordsOf(words, language));
		while (!words16.empty() && words16.back() == u' ')
		{
			words16.pop_back();
		}
		return words16;
	};
	text.needsLabel = label(Words::DetailNeeds);
	text.neededByLabel = label(Words::DetailNeededBy);
	text.needs = mod.needs;
	text.neededBy = mod.neededBy;
	// its online part as its manifest gives it, a line of its own; none when its mod.txt says nothing of it
	if (mod.onlineGiven)
	{
		text.lines.emplace_back(WordsOf(mod.online == 1   ? Words::DetailOnlineClient
		                                : mod.online == 2 ? Words::DetailOnlineOffline
		                                                  : Words::DetailOnlineEvery,
		                                language));
	}
	const auto labelled = [&text, language](Words words, const std::u16string& value) {
		if (!value.empty())
		{
			text.lines.push_back(std::u16string(WordsOf(words, language)).append(value));
		}
	};
	labelled(Words::DetailConflicts, mod.conflict);
	labelled(Words::DetailCannotRun, mod.broken);
	labelled(Words::DetailCost, mod.cost);
	for (const auto& file : mod.leftOut)
	{
		labelled(Words::DetailLeftOut, file);
	}
	return text;
}

PanelPlan PlanPanel(size_t needs, size_t neededBy, size_t lines)
{
	const auto& layout = k_TabLayout;
	constexpr int k_Gap = 4;
	PanelPlan plan;
	plan.bylineTop = layout.titleTop + layout.titleSize + 2;
	plan.pictureLeft = layout.panelLeft + ((layout.panelRight - layout.panelLeft - layout.pictureSide) / 2);
	plan.pictureTop = plan.bylineTop + layout.bylineSize + k_Gap;
	int y = plan.pictureTop + layout.pictureSide + (2 * k_Gap);
	// the room above the settings button
	const int bottom = layout.settingsTop - k_Gap;
	const auto perRow = static_cast<size_t>(
	    std::max(1, (layout.panelRight - layout.panelLeft - layout.iconLabelWidth + (layout.iconSpacing - layout.iconSide)) /
	                    layout.iconSpacing));
	const auto iconRows = [&](size_t count, std::optional<int>& labelTop, std::vector<glm::ivec2>& icons) {
		for (size_t n = 0; n < count; ++n)
		{
			const int rowTop = y + (static_cast<int>(n / perRow) * layout.iconSpacing);
			if (rowTop + layout.iconSide > bottom)
			{
				break;
			}
			if (n == 0)
			{
				labelTop = y;
			}
			icons.emplace_back(layout.panelLeft + layout.iconLabelWidth + (static_cast<int>(n % perRow) * layout.iconSpacing),
			                   rowTop);
		}
		if (!icons.empty())
		{
			y += static_cast<int>((icons.size() + perRow - 1) / perRow) * layout.iconSpacing;
		}
	};
	iconRows(needs, plan.needsTop, plan.needs);
	iconRows(neededBy, plan.neededByTop, plan.neededBy);
	for (size_t n = 0; n < lines && y + layout.lineSpacing <= bottom; ++n)
	{
		plan.lineTops.push_back(y);
		y += layout.lineSpacing;
	}
	plan.descriptionTop = y + k_Gap;
	plan.descriptionRows =
	    plan.descriptionTop < bottom ? static_cast<size_t>((bottom - plan.descriptionTop) / layout.lineSpacing) : 0;
	return plan;
}

size_t ClampDescription(int64_t first, size_t rows, size_t shown)
{
	return ClampScroll(first, rows, shown);
}

std::u16string ConflictLineOf(std::u16string_view thing, std::span<const std::u16string> others, std::u16string_view winner,
                              size_t more, std::string_view language)
{
	std::u16string line(WordsOf(Words::Overrides, language));
	line.append(thing).append(WordsOf(Words::AlsoChangedBy, language));
	for (size_t i = 0; i < others.size(); ++i)
	{
		line.append(i == 0 ? u"" : u", ").append(others[i]);
	}
	line.append(u"; ").append(winner).append(WordsOf(Words::WinsByLoadOrder, language));
	if (more > 0)
	{
		std::u16string tail(WordsOf(Words::MoreConflicts, language));
		const auto number = std::to_string(more);
		tail.replace(tail.find(u"{n}"), 3, std::u16string(number.begin(), number.end()));
		line.append(tail);
	}
	return line;
}

std::u16string TitleOf(std::string_view language)
{
	return std::u16string(WordsOf(Words::Title, language));
}

std::u16string_view CostWordOf(double averageMilliseconds, std::string_view language)
{
	constexpr double k_Light = 0.2;
	constexpr double k_Heavy = 1.0;
	return WordsOf(averageMilliseconds < k_Light   ? Words::CostLight
	               : averageMilliseconds < k_Heavy ? Words::CostMedium
	                                               : Words::CostHeavy,
	               language);
}

std::u16string CostTextOf(std::optional<double> averageMilliseconds, std::optional<double> luaKiB,
                          std::optional<double> memoryMB, bool debug, std::string_view language)
{
	// the figures are digits, a point and ASCII letters, widened as they are
	const auto widened = [](const std::string& ascii) { return std::u16string(ascii.begin(), ascii.end()); };
	std::u16string text;
	if (averageMilliseconds.has_value())
	{
		text = CostWordOf(*averageMilliseconds, language);
	}
	if (!debug)
	{
		return text;
	}
	std::u16string figures;
	if (averageMilliseconds.has_value())
	{
		figures = widened(std::format("{:.3f} ", *averageMilliseconds));
		figures += WordsOf(Words::CostPerTurn, language);
	}
	if (luaKiB.has_value())
	{
		figures += widened(std::format("{}Lua {:.1f} KiB", figures.empty() ? "" : ", ", *luaKiB));
	}
	if (memoryMB.has_value())
	{
		figures += widened(std::format("{}{:.1f} MB", figures.empty() ? "" : "; ", *memoryMB));
	}
	if (!figures.empty())
	{
		text += text.empty() ? figures : u": " + figures;
	}
	return text;
}

SettingsColumns ColumnsOf(bool besidePreview)
{
	if (!besidePreview)
	{
		return {};
	}
	// the value's room kept before the box, the controls in what is left after the labels
	constexpr int k_Gap = 10;
	constexpr int k_ValueRight = k_PreviewBoxLeft - k_Gap;
	constexpr int k_ValueLeft = k_ValueRight - k_ValueWidth;
	return {.labelRight = 300,
	        .controlLeft = 310,
	        .controlRight = k_ValueLeft - k_Gap,
	        .valueLeft = k_ValueLeft,
	        .valueRight = k_ValueRight};
}

std::u16string PickerLabel(std::u16string_view name, size_t picked, size_t count)
{
	std::u16string label(name);
	label += u"  ";
	const auto digits = std::to_string(picked + 1) + " / " + std::to_string(count);
	label.append(digits.begin(), digits.end());
	return label;
}

std::string ReadableName(std::string_view item)
{
	std::string name(item);
	std::ranges::replace(name, '_', ' ');
	if (!name.empty() && name.front() >= 'a' && name.front() <= 'z')
	{
		name.front() = static_cast<char>(name.front() - 'a' + 'A');
	}
	return name;
}

namespace
{
int HeightOf(std::span<const int> heights, size_t setting)
{
	return setting < heights.size() ? heights[setting] : k_SettingsRowSpacing;
}

size_t FieldCount(const SettingsList& list)
{
	size_t most = 0;
	for (const auto& fields : list.fields)
	{
		most = std::max(most, fields.size());
	}
	return most;
}
} // namespace

int FieldHeight(const SettingsList& list, size_t field, std::span<const int> heights)
{
	int most = 0;
	for (const auto& fields : list.fields)
	{
		if (field < fields.size())
		{
			most = std::max(most, HeightOf(heights, fields[field]));
		}
	}
	return most;
}

std::vector<SettingsPage> PagesOf(const SettingsPlan& plan, std::span<const int> heights, int pickerHeight, int pageHeight,
                                  const std::vector<bool>& headings, int listHeading)
{
	const auto isHeading = [&headings](size_t setting) { return setting < headings.size() && headings[setting]; };
	std::vector<SettingsPage> pages(1);
	int used = 0;
	// the heading of the section the settings alone are in, if any
	std::optional<size_t> section;
	for (size_t at = 0; at < plan.alone.size(); ++at)
	{
		const auto setting = plan.alone[at];
		const auto height = HeightOf(heights, setting);
		if (isHeading(setting))
		{
			// a heading keeps the setting under it on its page
			section = setting;
			const auto next =
			    at + 1 < plan.alone.size() && !isHeading(plan.alone[at + 1]) ? HeightOf(heights, plan.alone[at + 1]) : 0;
			if (used > 0 && used + height + next > pageHeight)
			{
				pages.emplace_back();
				used = 0;
			}
		}
		else if (used > 0 && used + height > pageHeight)
		{
			// the section goes on at the next page's top, under its heading again
			pages.emplace_back();
			used = 0;
			if (section.has_value())
			{
				pages.back().alone.push_back(*section);
				used = HeightOf(heights, *section);
			}
		}
		pages.back().alone.push_back(setting);
		used += height;
	}
	const auto listTop = pickerHeight + listHeading;
	for (size_t list = 0; list < plan.lists.size(); ++list)
	{
		const auto& shown = plan.lists[list];
		const auto count = FieldCount(shown);
		// a list on a fresh page, its fields under its heading and its picker; the fields past the page's end on the
		// next, under them again
		size_t first = 0;
		const auto open = [&pages, &used, &first, list, listTop](size_t from) {
			if (used > 0 || !pages.back().alone.empty() || !pages.back().lists.empty())
			{
				pages.emplace_back();
			}
			pages.back().lists.push_back(list);
			pages.back().fields.push_back({.first = from, .end = from});
			used = listTop;
			first = from;
		};
		open(0);
		for (size_t field = 0; field < count; ++field)
		{
			const auto height = FieldHeight(shown, field, heights);
			if (field > first && used + height > pageHeight)
			{
				open(field);
			}
			pages.back().fields.back().end = field + 1;
			used += height;
		}
	}
	return pages;
}

PageLayout LayOut(const SettingsPlan& plan, const SettingsPage& page, std::span<const int> heights, int pickerHeight, int top,
                  int listHeading)
{
	PageLayout layout;
	int y = top;
	for (const auto setting : page.alone)
	{
		layout.settingTops.emplace_back(setting, y);
		y += HeightOf(heights, setting);
	}
	for (size_t at = 0; at < page.lists.size(); ++at)
	{
		const auto& list = plan.lists.at(page.lists[at]);
		const auto range =
		    at < page.fields.size() ? page.fields[at] : SettingsPage::Fields {.first = 0, .end = FieldCount(list)};
		if (listHeading > 0)
		{
			layout.listHeadingTops.emplace_back(page.lists[at], y);
			y += listHeading;
		}
		layout.pickerTops.emplace_back(page.lists[at], y);
		y += pickerHeight;
		for (size_t field = range.first; field < range.end; ++field)
		{
			for (const auto& fields : list.fields)
			{
				if (field < fields.size())
				{
					layout.settingTops.emplace_back(fields[field], y);
				}
			}
			y += FieldHeight(list, field, heights);
		}
	}
	layout.bottom = y;
	return layout;
}

std::vector<BoxPlace> PlaceSet(size_t values, size_t columns, int left, int right, int top)
{
	std::vector<BoxPlace> places;
	const auto shown = std::max<size_t>(columns, 1);
	const int width = (right - left) / static_cast<int>(shown);
	for (size_t v = 0; v < values; ++v)
	{
		places.push_back({.left = left + (static_cast<int>(v % shown) * width),
		                  .top = top + k_SetLabelRow + (static_cast<int>(v / shown) * k_SetRowSpacing)});
	}
	return places;
}

std::vector<uint8_t> DefaultPreview(uint32_t side)
{
	// an open book on a dark ground in a light frame, the Serapeum Library's own picture of a mod with none
	constexpr std::array<uint8_t, 4> k_Back = {40, 44, 60, 255};
	constexpr std::array<uint8_t, 4> k_Light = {150, 150, 158, 255};
	constexpr std::array<uint8_t, 4> k_Page = {222, 205, 160, 255};
	constexpr std::array<uint8_t, 4> k_Spine = {110, 80, 50, 255};
	constexpr std::array<uint8_t, 4> k_Line = {150, 130, 95, 255};
	constexpr uint32_t k_Frame = 2;
	std::vector<uint8_t> rgba(static_cast<size_t>(side) * side * 4);
	// the book's places in hundredths of the side: its pages from 18 to 82 across and 25 to 78 down, the spine 48 to
	// 52, a line of writing every 8 hundredths from 34 to 70, a page's inner margin of 5
	const auto at = [side](uint32_t hundredths) { return side * hundredths / 100; };
	for (uint32_t y = 0; y < side; ++y)
	{
		for (uint32_t x = 0; x < side; ++x)
		{
			const bool frame = x < k_Frame || y < k_Frame || x + k_Frame >= side || y + k_Frame >= side;
			const bool book = x >= at(18) && x < at(82) && y >= at(25) && y < at(78);
			const bool spine = book && x >= at(48) && x < at(52);
			const bool written = book && !spine && y >= at(34) && y < at(70) && (y - at(34)) % std::max(at(8), 2u) == 0 &&
			                     x >= at(23) && x < at(77) && (x < at(45) || x >= at(55));
			const auto& colour = frame ? k_Light : spine ? k_Spine : written ? k_Line : book ? k_Page : k_Back;
			const size_t place = (static_cast<size_t>(y) * side + x) * 4;
			std::ranges::copy(colour, rgba.begin() + static_cast<std::ptrdiff_t>(place));
		}
	}
	return rgba;
}

} // namespace openblack::gui::mods_page
