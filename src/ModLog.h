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

#include <deque>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// What the mod loader and the mods' scripts said, mod by mod, for the debug Mods window and the run's mods_report.txt
/// (docs/wiki/sdk/mods.md#the-mods-debug-window). Pure, tested without the game
namespace openblack::mod_log
{

enum class Severity : uint8_t
{
	Info,
	Warning,
	Error,
};

[[nodiscard]] std::string_view NameOf(Severity severity);

/// A line's severity from its words: an error when it says a mod or a file is refused, fails, does not read or load,
/// or is a Lua error (a stack traceback, `attempt to`); a warning when something is ignored, left out, not read or not
/// found; else information
[[nodiscard]] Severity SeverityOf(std::string_view text);

/// The mod a line is about when it does not say: the first of `ids` it starts with, followed by `:` or a space (a
/// thing's id `<mod>:<name>` or `<mod> ...`); empty for none
[[nodiscard]] std::string ModOf(std::string_view text, std::span<const std::string> ids);

struct Line
{
	Severity severity {Severity::Info};
	std::string text;

	bool operator==(const Line&) const = default;
};

/// The lines by mod (an empty id for the loader's own), each mod's last k_MostPerMod kept, the older ones counted
class Buffer
{
public:
	static constexpr size_t k_MostPerMod = 500;

	void Add(const std::string& mod, Severity severity, std::string text);
	/// A mod's lines, oldest first; only its errors when `errorsOnly`
	[[nodiscard]] std::vector<Line> Of(std::string_view mod, bool errorsOnly = false) const;
	/// How many of a mod's lines were dropped for newer ones
	[[nodiscard]] size_t DroppedOf(std::string_view mod) const;
	/// How many of a mod's lines are errors, of those kept
	[[nodiscard]] size_t ErrorsOf(std::string_view mod) const;

private:
	struct Kept
	{
		std::deque<Line> lines;
		size_t dropped {0};
	};
	std::map<std::string, Kept, std::less<>> _mods;
};

/// A mod as the report shows it
struct ModReport
{
	std::string id;
	std::string name;
	std::string version;
	/// on, off, refused (with why) or greyed (switched on, a mod it requires off)
	std::string state;
	/// its settings, `name = value`, in the order declared
	std::vector<std::string> settings;
	/// what it registered: plant kinds, variants, the events it answers
	std::vector<std::string> things;
	/// what it changes that another switched-on mod changes too, one line each (mod_conflicts)
	std::vector<std::string> conflicts;
	/// its scripts' time a turn, average and most, in microseconds, and its Lua memory in KiB; none without scripts
	bool hasStats {false};
	double averageMicros {0.0};
	double mostMicros {0.0};
	double memoryKiB {0.0};
	/// the plant kinds it defines
	size_t plantKinds {0};
};

/// A mod's cost, as the debug Mods window and mods_report.txt list them: its scripts' time a turn (they run on the
/// game's turns, not on drawn frames), average and most in microseconds, its Lua memory, its plant kinds and their share
/// of all the mods' kinds (the plants' drawn share until the plants' pass counts each kind drawn), and whether its
/// average is over k_SlowMicros
inline constexpr double k_SlowMicros = 1000.0;
struct CostRow
{
	std::string id;
	double averageMicros {0.0};
	double mostMicros {0.0};
	double memoryKiB {0.0};
	size_t plantKinds {0};
	double kindShare {0.0};
	bool slow {false};

	bool operator==(const CostRow&) const = default;
};
/// The mods with scripts or plant kinds, the costliest first: by their average a turn, then their most, then their
/// plant kinds, then their ids
[[nodiscard]] std::vector<CostRow> CostRows(std::span<const ModReport> mods);
/// The rows as the report's lines: a heading, a line a mod, then a `slow:` line for each over k_SlowMicros; nothing
/// without rows
[[nodiscard]] std::string CostText(std::span<const CostRow> rows);

/// The report's text: each mod's heading, state, settings, things, stats and lines (only its errors when `errorsOnly`),
/// then the loader's own lines; one plain text, the same in the window, on the clipboard and in mods_report.txt
[[nodiscard]] std::string ReportText(std::span<const ModReport> mods, const Buffer& log, bool errorsOnly);

/// The run's mods_report.txt, beside its log file: in the log file's folder, or the working folder when the log goes
/// to the console (stdout, logcat) or nowhere
inline constexpr std::string_view k_ReportFile = "mods_report.txt";
[[nodiscard]] std::filesystem::path ReportPathBeside(const std::filesystem::path& logFile);

/// A mod's status, on the Mods tab and in the profile's report: switched off; loaded and running; switched on or off
/// since this start (a restart applies it); or it cannot load (a mod it needs missing or off, a refused file or
/// manifest, a Lua error)
enum class Status : uint8_t
{
	Off,
	Ok,
	Restart,
	Error,
};
/// The status's word in the report (OFF, OK, RESTART, ERROR) and its mark (none, ✅, ⚠️, ⛔, in UTF-8)
[[nodiscard]] std::string_view WordOf(Status status);
[[nodiscard]] std::string_view MarkOf(Status status);

/// A mod's status and why, one line ("Missing: grass", "Restart to apply (switched on)", its first error)
struct StatusOfMod
{
	Status status {Status::Off};
	std::string reason;

	bool operator==(const StatusOfMod&) const = default;
};
/// A mod's status from its switch (`enabled`), whether it runs in this game (`active`), why the load order refuses it
/// (`refused`, empty when it does not) and its log lines: a refusal or an error line is an error (its reason the
/// refusal, a missing mod named as "Missing: <id>", else the first error), a switch changed since the start a restart
[[nodiscard]] StatusOfMod StatusOf(bool enabled, bool active, std::string_view refused, std::span<const Line> lines);

/// A mod as the profile's report lists it
struct ProfileMod
{
	std::string id;
	std::string version;
	bool enabled {false};
	StatusOfMod status;
};
/// How many of the loader's own last lines the profile's report keeps
inline constexpr size_t k_ReportLogLines = 40;
/// The profile's mods_report.txt (the player's, written at every start): "all mods OK" alone when every mod is off or
/// running and none said an error or a warning; else the date and the versions, a line a mod (its mark, its word, id,
/// version, on or off, why), every mod's errors and warnings, and the loader's own last k_ReportLogLines lines
[[nodiscard]] std::string ProfileReportText(std::string_view date, std::string_view versions, std::span<const ProfileMod> mods,
                                            const Buffer& log);
/// The profile's dated copies to delete once `made` is added (`existing`, the folder's mods_report_<stamp>.txt files):
/// the oldest beyond `keep`, by their names (the stamp sorts by date)
inline constexpr size_t k_ReportCopies = 5;
[[nodiscard]] std::vector<std::string> CopiesToDelete(std::vector<std::string> existing, std::string_view made,
                                                      size_t keep = k_ReportCopies);

} // namespace openblack::mod_log
