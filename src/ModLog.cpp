/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModLog.h"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

namespace openblack::mod_log
{

std::string_view NameOf(Severity severity)
{
	switch (severity)
	{
	case Severity::Error:
		return "error";
	case Severity::Warning:
		return "warning";
	default:
		return "info";
	}
}

Severity SeverityOf(std::string_view text)
{
	constexpr std::array<std::string_view, 8> k_Errors = {"refused",         "fails",      "does not read",  "does not load",
	                                                      "stack traceback", "attempt to", "cannot be read", "error"};
	constexpr std::array<std::string_view, 6> k_Warnings = {"ignored",   "left out", "not read",
	                                                        "not found", "unknown",  "warning:"};
	const auto says = [text](std::string_view words) { return text.find(words) != std::string_view::npos; };
	// a line that says what it is (its first word, or the first after the mod's or the file's name and ": ") is that,
	// whatever words its message holds (a hook of a mod stopped alone is a warning, its error's words in it)
	const auto colon = text.find(": ");
	for (const auto start :
	     {std::string_view {text}, colon != std::string_view::npos ? text.substr(colon + 2) : std::string_view {}})
	{
		if (start.starts_with("warning:"))
		{
			return Severity::Warning;
		}
		if (start.starts_with("error:"))
		{
			return Severity::Error;
		}
	}
	if (std::ranges::any_of(k_Errors, says))
	{
		return Severity::Error;
	}
	if (std::ranges::any_of(k_Warnings, says))
	{
		return Severity::Warning;
	}
	return Severity::Info;
}

std::string ModOf(std::string_view text, std::span<const std::string> ids)
{
	for (const auto& id : ids)
	{
		if (!id.empty() && text.starts_with(id) && text.size() > id.size() &&
		    (text[id.size()] == ':' || text[id.size()] == ' '))
		{
			return id;
		}
	}
	return {};
}

void Buffer::Add(const std::string& mod, Severity severity, std::string text)
{
	auto& kept = _mods[mod];
	kept.lines.push_back({.severity = severity, .text = std::move(text)});
	if (kept.lines.size() > k_MostPerMod)
	{
		kept.lines.pop_front();
		++kept.dropped;
	}
}

std::vector<Line> Buffer::Of(std::string_view mod, bool errorsOnly) const
{
	std::vector<Line> lines;
	if (const auto found = _mods.find(mod); found != _mods.end())
	{
		for (const auto& line : found->second.lines)
		{
			if (!errorsOnly || line.severity == Severity::Error)
			{
				lines.push_back(line);
			}
		}
	}
	return lines;
}

size_t Buffer::DroppedOf(std::string_view mod) const
{
	const auto found = _mods.find(mod);
	return found != _mods.end() ? found->second.dropped : 0;
}

size_t Buffer::ErrorsOf(std::string_view mod) const
{
	const auto found = _mods.find(mod);
	if (found == _mods.end())
	{
		return 0;
	}
	return static_cast<size_t>(
	    std::ranges::count_if(found->second.lines, [](const Line& line) { return line.severity == Severity::Error; }));
}

std::filesystem::path ReportPathBeside(const std::filesystem::path& logFile)
{
	if (logFile.empty() || logFile == "stdout" || logFile == "logcat")
	{
		return std::filesystem::path(k_ReportFile);
	}
	return logFile.parent_path() / k_ReportFile;
}

std::vector<CostRow> CostRows(std::span<const ModReport> mods)
{
	std::vector<CostRow> rows;
	for (const auto& mod : mods)
	{
		if (!mod.hasStats)
		{
			continue;
		}
		rows.push_back({.id = mod.id,
		                .averageMicros = mod.averageMicros,
		                .mostMicros = mod.mostMicros,
		                .memoryKiB = mod.memoryKiB,
		                .slow = mod.averageMicros > k_SlowMicros});
	}
	std::ranges::stable_sort(rows, [](const CostRow& a, const CostRow& b) {
		if (a.averageMicros != b.averageMicros)
		{
			return a.averageMicros > b.averageMicros;
		}
		if (a.mostMicros != b.mostMicros)
		{
			return a.mostMicros > b.mostMicros;
		}
		return a.id < b.id;
	});
	return rows;
}

std::string CostText(std::span<const CostRow> rows)
{
	if (rows.empty())
	{
		return {};
	}
	std::string text = "== cost, the costliest first (ms a turn: the mods' scripts run on the game's turns)\n";
	for (const auto& row : rows)
	{
		text += std::format("  {}: {:.3f} ms a turn on average, {:.3f} at most; Lua {:.1f} KiB\n", row.id,
		                    row.averageMicros / 1000.0, row.mostMicros / 1000.0, row.memoryKiB);
	}
	for (const auto& row : rows)
	{
		if (row.slow)
		{
			text += std::format("slow: {} {:.3f} ms a turn on average, over {:.3f}\n", row.id, row.averageMicros / 1000.0,
			                    k_SlowMicros / 1000.0);
		}
	}
	return text;
}

std::string ReportText(std::span<const ModReport> mods, const Buffer& log, bool errorsOnly)
{
	std::string text;
	const auto lines = [&text, &log, errorsOnly](std::string_view mod) {
		for (const auto& line : log.Of(mod, errorsOnly))
		{
			text += std::format("  [{}] {}\n", NameOf(line.severity), line.text);
		}
		if (const auto dropped = log.DroppedOf(mod); dropped > 0)
		{
			text += std::format("  ({} older lines dropped)\n", dropped);
		}
	};
	for (const auto& mod : mods)
	{
		text += std::format("== {} {} ({}): {}\n", mod.name, mod.version, mod.id, mod.state);
		for (const auto& setting : mod.settings)
		{
			text += "  setting " + setting + "\n";
		}
		for (const auto& thing : mod.things)
		{
			text += "  has " + thing + "\n";
		}
		for (const auto& conflict : mod.conflicts)
		{
			text += "  conflict: " + conflict + "\n";
		}
		if (mod.hasStats)
		{
			text += std::format("  scripts {:.1f} us a turn on average, {:.1f} at most; Lua memory {:.1f} KiB\n",
			                    mod.averageMicros, mod.mostMicros, mod.memoryKiB);
		}
		lines(mod.id);
	}
	if (!log.Of("", errorsOnly).empty() || log.DroppedOf("") > 0)
	{
		text += "== the mod loader\n";
		lines("");
	}
	return text;
}

std::string_view WordOf(Status status)
{
	switch (status)
	{
	case Status::Ok:
		return "OK";
	case Status::Restart:
		return "RESTART";
	case Status::Warning:
		return "WARNING";
	case Status::Error:
		return "ERROR";
	default:
		return "OFF";
	}
}

std::string_view MarkOf(Status status)
{
	switch (status)
	{
	case Status::Ok:
		return "\xE2\x9C\x85";
	case Status::Restart:
	case Status::Warning:
		return "\xE2\x9A\xA0\xEF\xB8\x8F";
	case Status::Error:
		return "\xE2\x9B\x94";
	default:
		return "-";
	}
}

StatusOfMod StatusOf(bool enabled, bool active, std::string_view refused, std::span<const Line> lines)
{
	if (enabled && !refused.empty())
	{
		// the load order's "it requires <id>, which is not switched on" (or "is refused") names what is missing
		constexpr std::string_view k_Requires = "it requires ";
		if (refused.starts_with(k_Requires))
		{
			const auto rest = refused.substr(k_Requires.size());
			const auto end = rest.find_first_of(", ");
			if (refused.find("which is not switched on") != std::string_view::npos)
			{
				return {.status = Status::Error, .reason = "Missing: " + std::string(rest.substr(0, end))};
			}
		}
		return {.status = Status::Error, .reason = "Refused: " + std::string(refused)};
	}
	if (enabled != active)
	{
		return {.status = Status::Restart,
		        .reason = enabled ? "Restart to apply (switched on)" : "Restart to apply (switched off)"};
	}
	if (!enabled)
	{
		return {};
	}
	if (const auto error = std::ranges::find(lines, Severity::Error, &Line::severity); error != lines.end())
	{
		return {.status = Status::Error, .reason = error->text};
	}
	// one of its hooks stopped alone (an error of its own): it runs on without it
	if (const auto stopped = std::ranges::find_if(lines,
	                                              [](const Line& line) {
		                                              return line.severity == Severity::Warning &&
		                                                     line.text.find(k_HookStopped) != std::string::npos;
	                                              });
	    stopped != lines.end())
	{
		return {.status = Status::Warning, .reason = stopped->text};
	}
	return {.status = Status::Ok};
}

std::string ProfileReportText(std::string_view date, std::string_view versions, std::span<const ProfileMod> mods,
                              const Buffer& log)
{
	const auto saysSomething = [&log](std::string_view mod) {
		return std::ranges::any_of(log.Of(mod), [](const Line& line) { return line.severity != Severity::Info; });
	};
	const bool allWell = std::ranges::all_of(mods, [&](const ProfileMod& mod) {
		return (mod.status.status == Status::Ok || mod.status.status == Status::Off) && !saysSomething(mod.id);
	});
	if (allWell && !saysSomething(""))
	{
		return "all mods OK\n";
	}
	const auto on = std::ranges::count_if(mods, &ProfileMod::enabled);
	std::string text = std::format("openblack mods report {}\n{}\nmods: {}, {} on\n", date, versions, mods.size(), on);
	for (const auto& mod : mods)
	{
		text += std::format("  {} {:<8} {} {} {}{}\n", MarkOf(mod.status.status), WordOf(mod.status.status), mod.id,
		                    mod.version.empty() ? "-" : mod.version, mod.enabled ? "on" : "off",
		                    mod.status.reason.empty() ? std::string {} : "   " + mod.status.reason);
	}
	text += "errors and warnings:\n";
	for (const auto& mod : mods)
	{
		for (const auto& line : log.Of(mod.id))
		{
			if (line.severity != Severity::Info)
			{
				text += std::format("  {} {} {}\n", mod.id, NameOf(line.severity), line.text);
			}
		}
	}
	const auto own = log.Of("");
	text += std::format("loader log, last {} lines:\n", k_ReportLogLines);
	for (size_t i = own.size() > k_ReportLogLines ? own.size() - k_ReportLogLines : 0; i < own.size(); ++i)
	{
		text += "  " + own[i].text + "\n";
	}
	return text;
}

std::vector<std::string> CopiesToDelete(std::vector<std::string> existing, std::string_view made, size_t keep)
{
	if (std::ranges::find(existing, made) == existing.end())
	{
		existing.emplace_back(made);
	}
	std::ranges::sort(existing);
	std::vector<std::string> gone;
	for (size_t i = 0; i + keep < existing.size(); ++i)
	{
		gone.push_back(existing[i]);
	}
	return gone;
}

} // namespace openblack::mod_log
