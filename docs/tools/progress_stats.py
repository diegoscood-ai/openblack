"""Progress counts for the dashboard page.

Reads the progress pages and the project's tables and writes the dashboard that GitHub and the viewer show:

* the feature progress: every file listed in wiki/project/progress/INDEX.md, its rows counted by the progress tools'
  rule (progress_rows.py: the second column is the status, done, chosen, partial NN%, inferred or pending; the older
  "todo" counts as pending, and "n/a" and "device" (only a force-feedback device reaches it, user 2026-10-27) are
  counted apart). A file that is not there is taken from its INDEX row instead.
  The rows are grouped by progress_groups.py: the families, save and load, the story by land, the parked online rows
  and the done rows with and without a test. The page has three parts, each with its own score and bars: the base
  game (every row but the two below), the SDK (the rows of wiki/project/progress/sdk/, the Lua mod SDK) and online
  (the parked online rows, grouped by the base family of the domain they come from);
* raffclar's work in our tree: wiki/project/raffclar-status.tsv, one row per pull request merged into his current
  master (and one for his commits outside any pull request), each in, partial, pending or n/a;
* the refactor: the "Progress counts" table of wiki/project/refactor-conventions.md, whose "Test files" row it
  rewrites from the test sources under test/ (files, test cases and executables);
* the milestones: the table of wiki/project/milestones.md;
* the fork's open issues: with --issues <file>, a JSON-lines export of them (one object per issue: n, l labels, ids
  row ids), turned into wiki/project/issues.json (area label -> issue numbers, row id -> issue number, and which labels
  each dashboard bar links to). Without it the committed issues.json is used as it is.

It rewrites the static section of wiki/project/dashboard.md (between the dashboard:static markers), the bars it
links to (one small SVG file each in wiki/project/bars, rewritten only when its numbers change), the generated part of
wiki/project/raffclar-status.md, the progress block of the repository's README.md (between its progress:start and
progress:end markers) and the issue links of port-audit.md's open rows (the port audit is kept as history). Run it
after any of the sources change:

    python -I docs/tools/progress_stats.py                     (--json also prints the counts)
    python -I docs/tools/progress_stats.py --issues <file.jsonl>  (also refreshes issues.json)
    python -I docs/tools/progress_stats.py --raffclar <clone>   (also reads his master from a clone of his tree:
                                                                 raffclar.json, and new pull requests into the table)

Paths are relative to docs/, the folder above this script, so it runs from any directory.
"""

from __future__ import annotations

import datetime
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path

sys.dont_write_bytecode = True  # no __pycache__ beside the docs
sys.path.insert(0, str(Path(__file__).resolve().parent))
import progress_groups as groups  # noqa: E402
import progress_rows as rows  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
PROJECT = ROOT / "wiki" / "project"
PROGRESS = PROJECT / "progress"
INDEX = PROGRESS / "INDEX.md"
PORT = PROJECT / "port-audit.md"
REFACTOR = PROJECT / "refactor-conventions.md"
DASHBOARD = PROJECT / "dashboard.md"
ISSUES_OUT = PROJECT / "issues.json"
RAFFCLAR_OUT = PROJECT / "raffclar.json"
RAFFCLAR_REF, UPSTREAM_REF = "refs/remotes/raffclar/master", "refs/remotes/origin/master"

FORK = "https://github.com/diegoscood-ai/openblack"
STATUSES = rows.STATUSES
START, END = "<!-- dashboard:static -->", "<!-- /dashboard:static -->"

# Each progress domain has a label of its own on the fork, area:<domain> (its folder's name), which its issue link and
# count use (domain_labels, below). These are the older, coarser area labels a domain also links to while an open issue
# carries one of them without any domain's own label, that is until that issue is sorted. Each port area links to the
# labels of AREA_LABELS.
DOMAIN_LABELS = {
    "animal": ["area:animals"], "audio": ["area:audio"], "building": ["area:buildings"], "camera": ["area:camera"],
    "creature": ["area:creature"], "engine": ["area:engine"], "gesture": ["area:magic"],
    "hand": ["area:hand"], "interface": ["area:interface"], "miracles": ["area:magic"], "nature": ["area:trees"],
    "ocean": ["area:rendering"], "physics": ["area:physics", "area:particles"], "rendering": ["area:rendering"],
    "resources": ["area:engine"], "scripts": ["area:script"], "sky": ["area:rendering"], "story": ["area:script"],
    "temple": ["area:buildings"], "terrain": ["area:rendering"], "town": ["area:town"], "video": ["area:video"],
    "villager": ["area:villagers"], "weather": ["area:weather"], "worship": ["area:villagers"],
}
# The readable name each progress domain (a folder of progress/) is shown under; issues.json keeps it, with the
# families (FAMILIES, below).
DOMAIN_NAMES = {
    "animal": "Animals", "audio": "Sound and music", "building": "Buildings", "camera": "Camera",
    "creature": "Creature", "easter_eggs": "Easter eggs", "engine": "Engine and files",
    "gesture": "Gestures", "hand": "The hand", "interface": "Interface", "miracles": "Miracles",
    "multiplayer": "Skirmish and multiplayer lands", "nature": "Nature", "ocean": "Ocean", "pc_integration": "PC integration",
    "physics": "Physics", "rendering": "Rendering", "resources": "Food, wood and resources", "rival_gods": "Rival gods",
    "scripts": "Scripts", "sky": "Sky", "story": "Story", "temple": "Temple", "terrain": "Terrain", "town": "Towns",
    "vanilla_bugs": "Vanilla bugs", "video": "Video", "villager": "Villagers", "weather": "Weather",
    "worship": "Worship and belief",
}
AREA_LABELS = {
    "Creature, magic and camera": ["area:creature", "area:magic", "area:camera"],
    "Renderer and interface": ["area:rendering", "area:interface", "area:editor", "area:video", "area:weather"],
    "Villagers, scripts, hand and audio": ["area:villagers", "area:script", "area:hand", "area:audio",
                                           "area:particles", "area:town", "area:buildings"],
    "Testbed, physics and animals": ["area:testbed", "area:physics", "area:animals", "area:trees"],
    "Coordination": ["area:engine"],
}
# "What is left" that is all accepted exceptions, or only partly so.
ACCEPTED = re.compile(r"^(required by|all of them out of scope)", re.I)
PARTLY = re.compile(r"on purpose|out of scope|required by", re.I)


def cells(line: str) -> list[str]:
    return [c.strip() for c in line.strip().strip("|").split("|")]


def slug(text: str) -> str:
    """GitHub's heading anchor (github-slugger), for a heading seen once on its page."""
    text = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", text).lower()
    return re.sub(r"[^\w\- ]", "", text).replace(" ", "-")


def display_name(domain: str) -> str:
    """A domain's readable name; a folder not in DOMAIN_NAMES gets its own name with spaces."""
    return DOMAIN_NAMES.get(domain) or domain.replace("_", " ").capitalize()


def score(c: dict) -> int:
    return rows.score(c)


# ---------- feature progress ----------


BUGS_RX = re.compile(r"\*\*Bugs: (\d+) \(soft-locks and lost progress: (\d+)\)\*\*")
COUNTED = (*rows.KEYS, "other", "bugs", "softlocks")


def file_rows(text: str):
    """Each table row of a progress file as (heading, cells, parsed status): the status by the progress tools' rule
    (progress_rows.py), or None for a value of a Status column that is no status. The heading is the section's
    (the last ## or deeper heading above the row, without its #s)."""
    status_col, heading = None, None
    for line in text.splitlines():
        if line.startswith("##"):
            heading = line.lstrip("#").strip()
        if not line.startswith("|"):
            status_col = None
            continue
        row = cells(line)
        low = [x.lower() for x in row]
        if "status" in low:
            status_col = low.index("status")
            continue
        if re.fullmatch(r":?-+:?", row[0]):
            continue
        parsed = rows.parse(row[1]) if len(row) >= 3 else None
        if parsed:
            yield heading, row, parsed
        elif status_col is not None and status_col < len(row) and row[status_col]:
            yield heading, row, None


def count_file(path: Path) -> dict:
    """Rows by status, the progress tools' rule (progress_rows.py); values of a Status column that are no status go to
    'other'. A bug log's "**Bugs: N (soft-locks and lost progress: S)**" line (vanilla_bugs_count.py writes it) gives
    bugs and softlocks."""
    c = rows.empty()
    c["other"] = 0
    text = path.read_text(encoding="utf-8")
    m = BUGS_RX.search(text)
    c["bugs"], c["softlocks"] = (int(m.group(1)), int(m.group(2))) if m else (0, 0)
    for _, _, parsed in file_rows(text):
        if parsed:
            rows.add(c, *parsed)
        else:
            c["other"] += 1
    return c


# ---------- the dashboard's groups (the rules are in progress_groups.py) ----------


# A done row's evidence: with a test, proven in play, both (counted in each of the two), and with neither (untested).
EVIDENCE_KEYS = ("tested", "played", "both", "untested")


def group_count() -> dict:
    c = rows.empty()
    c.update(tested=0, played=0, both=0, untested=0)
    return c


def add_count(into: dict, other: dict) -> None:
    rows.merge(into, other)
    for k in EVIDENCE_KEYS:
        into[k] += other.get(k, 0)


class Grouper:
    """Where each row is counted on the dashboard: (family key, member key), and for a story row its land and kind."""

    def __init__(self):
        self.lands = groups.StoryLands(PROGRESS)
        self.suites = groups.test_suites(TESTS)
        self.buckets: dict[tuple[str, str], dict] = {}
        self.story: dict[tuple[str, str], dict] = {}  # (land, kind) -> counts
        self.titles: dict[str, str] = {}  # each file's title, from its INDEX row

    def where(self, domain: str, rel: str, heading: str | None, behaviour: str) -> tuple[str, str]:
        if groups.is_sdk(rel):
            return SDK_FAMILY["key"], rel
        if groups.is_online(rel, heading):
            return PARKED_FAMILY["key"], rel
        if groups.is_save(rel, behaviour):
            return SAVE_FAMILY_KEY, groups.save_half(behaviour)
        if domain == "story":
            return STORY_FAMILY_KEY, self.lands.land(rel, heading)
        return DOMAIN_FAMILY.get(domain, OTHER_FAMILY["key"]), domain

    def add(self, domain: str, rel: str, heading: str | None, behaviour: str, c: dict) -> None:
        key = self.where(domain, rel, heading, behaviour)
        add_count(self.buckets.setdefault(key, group_count()), c)
        if key[0] == STORY_FAMILY_KEY:
            add_count(self.story.setdefault((key[1], self.lands.kind(rel)), group_count()), c)

    def add_file(self, domain: str, rel: str, title: str, path: Path | None, index_counts: dict) -> None:
        """A file's rows, one by one; a file that is not there counts its INDEX row whole (its done rows untested)."""
        self.titles[rel] = title
        if path is None:
            c = group_count()
            add_count(c, index_counts)
            c["untested"] = c["done"]
            self.add(domain, rel, None, "", c)
            return
        for heading, row, parsed in file_rows(path.read_text(encoding="utf-8")):
            if not parsed:
                continue
            c = group_count()
            rows.add(c, *parsed)
            if parsed[0] == "done":
                notes = " | ".join(row[2:])
                test, play = groups.tested(notes, self.suites), groups.played(notes)
                c["tested"] += test
                c["played"] += play
                c["both"] += test and play
                c["untested"] += not (test or play)
            self.add(domain, rel, heading, row[0], c)


def index_row(row: list[str]) -> dict:
    """A file's counts from its INDEX row (| File | Rows | Done | Chosen | Partial | Inferred | Pending | Score |), the
    partial cell "N (S done, M not measured)" as progress_index_regen.py writes it."""
    c = rows.empty()
    c.update(other=0, bugs=0, softlocks=0)

    def num(x: str) -> int:
        return int(re.match(r"\d*", x).group(0) or 0)

    c["done"], c["chosen"], c["inferred"], c["pending"] = num(row[2]), num(row[3]), num(row[5]), num(row[6])
    c["partial"] = num(row[4])
    m = re.search(r"\(([\d.]+) done(?:, (\d+) not measured)?\)", row[4])
    if m:
        c["partialDone"] = float(m.group(1))
        c["partialMeasured"] = c["partial"] - int(m.group(2) or 0)
    return c


def features() -> dict:
    """The rows of every progress file: by domain as the files have them, and as the dashboard groups them (Grouper:
    the families' members, the story's lands and the parked online rows). The overall count leaves the parked rows
    out."""
    domains, order, current = {}, [], None
    grouper = Grouper()
    for line in INDEX.read_text(encoding="utf-8").splitlines():
        m = re.match(r"## \[([^\]]+)\]\([^)]*\)(.*)", line)
        if m:
            current = m.group(1)
            order.append(current)
            # the fixed <a id="<domain>"> that progress_index_regen.py writes above each heading
            domains[current] = {"name": current, "title": display_name(current), "anchor": current, "files": 0,
                                "fromIndex": 0, **dict.fromkeys(COUNTED, 0)}
            continue
        m = re.match(r"\| \[([^\]]*)\]\(([^)]+\.md)\) \|", line)
        if not (m and current):
            continue
        row = cells(line)
        path = PROGRESS / m.group(2)
        d = domains[current]
        d["files"] += 1
        if path.is_file():
            c = count_file(path)
        else:
            d["fromIndex"] += 1
            c = index_row(row)
        for k in COUNTED:
            d[k] += c[k]
        grouper.add_file(current, m.group(2), m.group(1), path if path.is_file() else None, c)
    # the SDK's folder is a part of its own: none of its rows or files counts in the base game's overall
    sdk_domain = domains.pop(groups.SDK_FOLDER, None)
    order = [n for n in order if n in domains]
    overall = {k: sum(d[k] for d in domains.values()) for k in (*COUNTED, "files", "fromIndex")}
    counted_buckets = [c for (fam, _), c in grouper.buckets.items() if fam not in APART]
    for k in (*rows.KEYS, *EVIDENCE_KEYS):
        overall[k] = sum(c[k] for c in counted_buckets)
    for d in (*domains.values(), overall):
        d["score"] = score(d)
        d["rows"] = rows.counted(d)
    ranked = sorted((domains[n] for n in order), key=lambda d: (-d["score"], order.index(d["name"])))
    # a domain with no feature rows is left out; one that logs the original's bugs gets its own line
    logs = [d for d in ranked if not d["rows"] and d["bugs"]]
    parked = total_of([c for (fam, _), c in grouper.buckets.items() if fam == PARKED_FAMILY["key"]])
    sdk = total_of([c for (fam, _), c in grouper.buckets.items() if fam == SDK_FAMILY["key"]])
    sdk["files"] = sdk_domain["files"] if sdk_domain else 0
    return {"overall": overall, "domains": [d for d in ranked if d["rows"]], "bugLogs": logs, "parked": parked,
            "sdk": sdk, "buckets": grouper.buckets, "story": grouper.story, "titles": grouper.titles}


# ---------- port audit ----------


def port() -> dict:
    text = PORT.read_text(encoding="utf-8")
    areas, total = [], None
    for line in text.splitlines():
        m = re.match(r"\| (\*\*)?([^|*]+?)(\*\*)? \| (\*\*)?(\d+)(\*\*)? \| (\*\*)?(\d+)(\*\*)? \| (\*\*)?(\d+)(\*\*)? \|", line)
        if not m:
            continue
        entry = {"area": m.group(2), "rows": int(m.group(5)), "closed": int(m.group(8)), "open": int(m.group(11))}
        if entry["area"] == "All":
            total = entry
        else:
            entry["anchor"] = slug(entry["area"])
            areas.append(entry)
    # the open-row list, per area heading, to check the table against it
    listed, area = {}, None
    for line in text.split("## Open rows", 1)[-1].splitlines():
        if line.startswith("### "):
            area = line[4:].strip()
            listed[area] = []
        elif area and (m := re.match(r"- \*\*([^*]+)\*\*", line)):
            listed[area].append(m.group(1))
    problems = []
    if total is None:
        total = {"area": "All", "rows": sum(a["rows"] for a in areas), "closed": sum(a["closed"] for a in areas),
                 "open": sum(a["open"] for a in areas)}
    for a in areas:
        if a["rows"] != a["closed"] + a["open"]:
            problems.append(f"{a['area']}: {a['rows']} rows is not {a['closed']} closed + {a['open']} open")
        if len(listed.get(a["area"], [])) != a["open"]:
            problems.append(f"{a['area']}: the table says {a['open']} open, the list has {len(listed.get(a['area'], []))}")
    for k in ("rows", "closed", "open"):
        if total[k] != sum(a[k] for a in areas):
            problems.append(f"the All row's {k} is not the sum of the areas")
    return {"areas": areas, "total": total, "openIds": listed, "problems": problems}


# ---------- refactor ----------


def exception(pct: float | None, left: str) -> str:
    """'all' when what is left stays on purpose, 'part' when some of it does, '' otherwise."""
    if pct is None or pct >= 100:
        return ""
    return "all" if ACCEPTED.search(left) else "part" if PARTLY.search(left) else ""


def refactor() -> dict:
    text = REFACTOR.read_text(encoding="utf-8")
    section = text.split("### Progress counts", 1)[-1]
    metrics, header = [], None
    for line in section.splitlines():
        if line.startswith("#"):
            break
        if not line.startswith("|"):
            continue
        row = cells(line)
        if header is None:
            header = [h.lower() for h in row]
            continue
        if re.fullmatch(r":?-+:?", row[0]):
            continue
        get = lambda name: row[header.index(name)] if name in header and header.index(name) < len(row) else ""
        done = get("done")
        m = re.search(r"(\d+(?:\.\d+)?)\s*%", done)
        left = get("what is left")
        pct = float(m.group(1)) if m else None
        metrics.append({"what": row[0], "short": get("short name"), "before": get("before"), "now": get("now"),
                        "done": done, "pct": pct, "left": left, "exception": exception(pct, left)})
    return {"metrics": metrics}


TESTS = ROOT.parent / "test"
TEST_MACRO = re.compile(r"^\s*(?:TEST|TEST_F|TEST_P|TYPED_TEST|TYPED_TEST_P)\(", re.M)
TEST_EXE = re.compile(r"^(?:openblack_setup_test_group|add_executable)\(", re.M)


def test_counts() -> dict | None:
    """The test sources under test/: files with a test, test cases written (gtest macros) and executables built."""
    if not TESTS.is_dir():
        return None
    files = cases = 0
    for path in sorted(TESTS.rglob("*")):
        if path.suffix in (".cpp", ".h") and path.is_file():
            n = len(TEST_MACRO.findall(path.read_text(encoding="utf-8", errors="replace")))
            files += n > 0
            cases += n
    cmake = TESTS / "CMakeLists.txt"
    exes = len(TEST_EXE.findall(cmake.read_text(encoding="utf-8"))) if cmake.is_file() else 0
    return {"files": files, "cases": cases, "executables": exes}


def link_test_row() -> bool:
    """Write the counted test sources into the "Test files" row of the refactor table. How many tests run and pass is
    not kept in the repository (each test run's log has it), so the row gives none."""
    t = test_counts()
    if not t:
        return False
    text = REFACTOR.read_text(encoding="utf-8")
    row = (f"| Test files | 151 | {t['files']} | — | {t['cases']} test cases in {t['files']} files under `test/`, built "
           f"into {t['executables']} executables; 46 tests gained a synthetic twin. Counted from the sources by "
           "`docs/tools/progress_stats.py`; how many pass is in each test run's log |")
    new, n = re.subn(r"(?m)^\| Test files \|.*\|$", lambda _: row, text, count=1)
    return bool(n) and write_if_changed(REFACTOR, new)

# ---------- raffclar's work in our tree ----------


STATUS_TSV = PROJECT / "raffclar-status.tsv"
STATUS_MD = PROJECT / "raffclar-status.md"
STATUS_START, STATUS_END = "<!-- raffclar-status:static -->", "<!-- /raffclar-status:static -->"
RAFF_STATUSES = ("in", "partial", "pending", "n/a")
RAFFCLAR_PR = "https://github.com/raffclar/openblack/pull/{n}"
# Why a pull request is not taken (n/a), from the start of its evidence; the first match names it.
NA_GROUPS = [
    ("online play and services, parked until the end (user, 2026-10-24)", re.compile(r"^online, parked", re.I)),
    ("his deviations from the original, not chosen by us", re.compile(r"^his deviation", re.I)),
    ("force-feedback device behaviour, not ported (user, 2026-10-27)", re.compile(r"^device", re.I)),
    ("developer tools and behaviour the original does not have", re.compile(r"^not in the original", re.I)),
    ("his inspector and MCP adapter, parked by decision C-1", re.compile(r"inspector", re.I)),
    ("his own docs pages", re.compile(r"^docs only", re.I)),
    ("reverts", re.compile(r"revert", re.I)),
    ("formatting", re.compile(r"^formatting", re.I)),
    ("CI and build tooling", re.compile(r".")),
]


def raffclar_status() -> dict:
    """The rows of raffclar-status.tsv, their counts and the measure: (ported + half of partial) / (all - n/a - own).
    What we have our own version of and what is not taken are left out of the count, as only what we took from him is
    measured (user, 2026-11-04)."""
    rows = []
    if STATUS_TSV.is_file():
        for line in STATUS_TSV.read_text(encoding="utf-8").splitlines():
            if not line.strip() or line.startswith("#") or line.startswith("pr\t"):
                continue
            cols = (line.split("\t") + [""] * 5)[:5]
            rows.append(dict(zip(("pr", "title", "date", "status", "evidence"), cols)))
    counts = {k: sum(1 for r in rows if r["status"] == k) for k in RAFF_STATUSES}
    counts["other"] = len(rows) - sum(counts[k] for k in RAFF_STATUSES)
    # an "in" row says how it came in: "ported:" (our commit took his code) or "own:" (ours does the same)
    counts["ported"] = sum(1 for r in rows if r["status"] == "in" and r["evidence"].startswith("ported"))
    counts["own"] = counts["in"] - counts["ported"]
    counts["all"] = len(rows)
    counted = len(rows) - counts["n/a"] - counts["own"]
    reasons = {}
    for r in rows:
        if r["status"] == "n/a":
            label = next(lab for lab, rx in NA_GROUPS if rx.search(r["evidence"]))
            reasons[label] = reasons.get(label, 0) + 1
    return {"rows": rows, "counts": counts, "counted": counted,
            "score": round(100 * (counts["ported"] + 0.5 * counts["partial"]) / counted) if counted else 0,
            "naReasons": sorted(reasons.items(), key=lambda x: -x[1])}


def raffclar(repo: str) -> dict:
    """His master from a local clone with his master at refs/remotes/raffclar/master: the tip, the base on upstream
    openblack, and the pull requests merged since that base (number, date, title)."""
    git = lambda *args: subprocess.run(["git", "-C", repo, *args], capture_output=True, text=True, check=True,
                                       encoding="utf-8", errors="replace").stdout.strip()
    base = git("merge-base", RAFFCLAR_REF, UPSTREAM_REF)
    head, head_date = git("log", "-1", "--format=%H %cI", RAFFCLAR_REF).split()
    prs = {}
    for rec in git("log", "--merges", "--format=%x1e%cs%x00%s%x00%b", f"{base}..{RAFFCLAR_REF}").split("\x1e"):
        if "\x00" not in rec:
            continue
        date, subj, body = rec.strip("\n").split("\x00", 2)
        m = re.match(r"Merge pull request #(\d+) from (\S+)", subj)
        if m:
            title = next((x.strip() for x in body.splitlines() if x.strip()), m.group(2))
            title = re.sub(r"^batch [a-z]+ \((.+)\)$", r"\1", re.sub(r"^Merge train \d+: ", "", title))
            prs[int(m.group(1))] = (date, title.replace("\t", " ")[:160])
    return {"base": base[:8], "head": head[:8], "headDate": head_date[:10], "computed": datetime.date.today().isoformat(),
            "pullRequests": len(prs), "prs": prs}


def add_new_prs(prs: dict) -> bool:
    """Append the pull requests of his master that the table does not have yet, as pending."""
    if not STATUS_TSV.is_file():
        return False
    text = STATUS_TSV.read_text(encoding="utf-8")
    known = {line.split("\t", 1)[0] for line in text.splitlines()}
    new = [f"{n}\t{t}\t{d}\tpending\tnew on his master; not classified yet" for n, (d, t) in sorted(prs.items())
           if str(n) not in known]
    if not new:
        return False
    lines = text.rstrip("\n").split("\n")
    # keep the direct-commit item last
    tail = [x for x in lines if x.startswith("direct\t")]
    body = [x for x in lines if not x.startswith("direct\t")]
    return write_if_changed(STATUS_TSV, "\n".join(body + new + tail) + "\n")


def load_raffclar() -> dict | None:
    return json.loads(RAFFCLAR_OUT.read_text(encoding="utf-8")) if RAFFCLAR_OUT.is_file() else None


def pr_cell(pr: str) -> str:
    return f"[#{pr}]({RAFFCLAR_PR.format(n=pr)})" if pr.isdigit() else "—"


def na_line(rs: dict) -> str:
    return "; ".join(f"{label} ({n})" for label, n in rs["naReasons"])


def status_section(rs: dict, rf: dict | None, bars: "Bars") -> str:
    """The generated part of raffclar-status.md: the measure, the counts and the list by status."""
    c = rs["counts"]
    tip = f" at `{rf['head']}` ({rf['headDate']})" if rf else ""
    out = [STATUS_START, "", raffclar_bar(rs, bars, prefix=""), "",
           f"**{rs['score']}%** of the pull requests on his master{tip} that we take from him are in our tree: "
           f"(ported + half of partial) / (all − n/a − our own version) = ({c['ported']} + {c['partial']}/2) / "
           f"({c['all']} − {c['n/a']} − {c['own']}). The pull requests we have our own version of and those not "
           f"taken are not counted.", "",
           "| Status | Pull requests | What it means |", "|---|---:|---|",
           f"| In | {c['in']} | All of it is in our tree: {c['ported']} ported (our commit took his code), "
           f"{c['own']} our own version (ours does the same) |",
           f"| Partial | {c['partial']} | Some of it is in our tree |",
           f"| Pending | {c['pending']} | None of it is in our tree yet |",
           f"| n/a | {c['n/a']} | Not taken: {na_line(rs)} |",
           f"| **All** | **{c['all']}** | |"]
    if c["other"]:
        out.append(f"\n{c['other']} rows have another status; fix them in raffclar-status.tsv.")
    names = {"partial": "Partial", "pending": "Pending", "in": "In", "n/a": "Not taken (n/a)"}
    for st in ("partial", "pending", "in", "n/a"):
        rows = [r for r in rs["rows"] if r["status"] == st]
        out += ["", f'<a id="{bar_slug(names[st])}"></a>', "", f"### {names[st]} ({len(rows)})", "",
                "| PR | Title | Merged | Evidence |", "|---|---|---|---|"]
        esc = lambda s: s.replace("|", "\\|")
        out += [f"| {pr_cell(r['pr'])} | {esc(r['title'])} | {r['date']} | {esc(r['evidence'])} |" for r in rows]
    out += ["", STATUS_END]
    return "\n".join(out)


def write_status_page(rs: dict, rf: dict | None, bars: "Bars") -> bool:
    if not STATUS_MD.is_file():
        return False
    text = STATUS_MD.read_text(encoding="utf-8")
    if STATUS_START not in text or STATUS_END not in text:
        return False
    before, _, rest = text.partition(STATUS_START)
    _, _, after = rest.partition(STATUS_END)
    return write_if_changed(STATUS_MD, before + status_section(rs, rf, bars) + after)


# ---------- milestones ----------


MILESTONES = PROJECT / "milestones.md"


def milestones() -> list[dict]:
    """The rows of milestones.md's table, newest first: date, the milestone (a link into the page) and its commit."""
    if not MILESTONES.is_file():
        return []
    text = MILESTONES.read_text(encoding="utf-8")
    table = text.split("<!-- milestones:table -->", 1)[-1].split("<!-- /milestones:table -->", 1)[0]
    out = []
    for line in table.splitlines():
        row = cells(line) if line.startswith("|") else []
        if len(row) >= 3 and re.fullmatch(r"\d{4}-\d{2}-\d{2}", row[0]):
            out.append({"date": row[0], "what": row[1], "commit": row[2]})
    return sorted(out, key=lambda m: m["date"], reverse=True)


def milestone_lines(ms: list[dict], n: int) -> list[str]:
    """The latest n milestones as list lines; the links point into milestones.md."""
    fix = lambda s: re.sub(r"\]\(#", "](milestones.md#", s)
    return [f"- **{m['date']}** · {fix(m['what'])}" for m in ms[:n]]


# ---------- issues ----------


def own_label(domain: str) -> str:
    """A progress domain's own label on the fork."""
    return f"area:{domain}"


def domain_labels(labels: dict[str, list[int]]) -> dict[str, list[str]]:
    """The labels each progress domain's issue link and count use: its own label, and also each older label of
    DOMAIN_LABELS that an open issue carries without any domain's own label (the fallback until it is sorted)."""
    domains = sorted({*DOMAIN_NAMES, *DOMAIN_LABELS})
    sorted_issues = {n for d in domains for n in labels.get(own_label(d), [])}
    return {d: [own_label(d), *(lab for lab in DOMAIN_LABELS.get(d, [])
                                if lab != own_label(d) and set(labels.get(lab, [])) - sorted_issues)]
            for d in domains}


def issues(source: Path | None) -> dict:
    if source is None:
        if ISSUES_OUT.is_file():
            # the issue numbers stay as last exported; the bar-to-label table and the names come from this script
            last = json.loads(ISSUES_OUT.read_text(encoding="utf-8"))
            return {**last, "domains": domain_labels(last.get("labels", {})), "areas": AREA_LABELS,
                    "names": DOMAIN_NAMES, "families": FAMILIES}
        source = Path()
    labels, rows = {}, {}
    if source.is_file():
        for line in source.read_text(encoding="utf-8").splitlines():
            if not line.strip():
                continue
            item = json.loads(line)
            for label in item.get("l", []):
                labels.setdefault(label, []).append(item["n"])
            for rid in item.get("ids", []):
                rows.setdefault(rid, item["n"])
    for v in labels.values():
        v.sort(reverse=True)
    return {"fork": FORK, "labels": dict(sorted(labels.items())), "rows": dict(sorted(rows.items())),
            "domains": domain_labels(labels), "areas": AREA_LABELS, "names": DOMAIN_NAMES, "families": FAMILIES}


def issues_query(label_list: list[str]) -> str:
    return f"{FORK}/issues?q=is:issue+is:open+label:{','.join(label_list)}"


def issue_count(iss: dict, label_list: list[str]) -> int:
    return len({n for lab in label_list for n in iss["labels"].get(lab, [])})


# ---------- static Markdown ----------


# The domains grouped into families, in the order the dashboard shows them; a domain in none of them goes to "Other".
# Save and load has no domain of its own: its rows come from every domain (progress_groups.py), and so do the parked
# online rows, which no score counts (user, 2026-10-24).
FAMILIES = [
    {"key": "world", "name": "World", "icon": "🌍",
     "domains": ["terrain", "sky", "ocean", "weather", "nature", "physics", "resources"]},
    {"key": "creature", "name": "Creature", "icon": "🐉", "domains": ["creature"]},
    {"key": "people", "name": "Villagers, towns and animals", "icon": "🏘️",
     "domains": ["villager", "animal", "town", "building", "worship"]},
    {"key": "player", "name": "Player and interface", "icon": "✋",
     "domains": ["hand", "gesture", "miracles", "camera", "interface", "temple", "multiplayer"]},
    {"key": "story", "name": "Story", "icon": "📜", "domains": ["story", "scripts", "rival_gods", "easter_eggs"]},
    {"key": "save", "name": "Save and load", "icon": "💾", "domains": []},
    {"key": "engine", "name": "Engine", "icon": "⚙️", "domains": ["engine", "rendering", "audio", "video", "pc_integration"]},
]
OTHER_FAMILY = {"key": "other", "name": "Other", "icon": "📦", "domains": []}
PARKED_FAMILY = {"key": "online", "name": "Online, parked", "icon": "⏸️", "domains": []}
# The SDK's rows (progress_groups.is_sdk): a part of their own, like the parked online rows, outside the base score.
SDK_FAMILY = {"key": "sdk", "name": "SDK", "icon": "🧩", "domains": []}
APART = (PARKED_FAMILY["key"], SDK_FAMILY["key"])
SAVE_FAMILY_KEY, STORY_FAMILY_KEY = "save", "story"
DOMAIN_FAMILY = {d: fam["key"] for fam in FAMILIES for d in fam["domains"]}
# The save and load family's three parts (progress_groups.save_half) and the page they link to.
SAVE_PAGE = "engine/saving_and_loading.md"
SAVE_HALVES = {"loading": "Loading a save", "saving": "Writing a save",
               "both": "Kept in the save (one row for both halves)"}
# Where each land's line links: its land page, the tutorial island's page, or the story's part of the index.
LAND_PAGES = {**{f"Land {n}": f"story/land_{n}.md" for n in range(1, 6)}, "Tutorial island": "story/tutorial_island.md"}
STORY_KINDS = (("gold", "Gold scrolls"), ("silver", "Silver scrolls"), ("other", "The rest"))
# The section icons: the features, raffclar's work in our tree and the code clean-up; the SDK and online parts.
ICON_FEATURES, ICON_UNIFY, ICON_REFACTOR = "🎮", "🔀", "🧹"
ICON_SDK, ICON_ONLINE = SDK_FAMILY["icon"], "🌐"
# Where the SDK's progress pages and its wiki section are (the links are written only once they exist).
SDK_PROGRESS = PROGRESS / groups.SDK_FOLDER
SDK_WIKI = ROOT / "wiki" / "sdk"
ONLINE_WIKI = ROOT / "wiki" / "online" / "README.md"

# Coloured squares, the text fallback of every bar (its alt text): done, chosen, the partial rows' share, inferred,
# pending, and what stays on purpose.
DONE, CHOSEN, PARTIAL, INFERRED, PENDING, KEPT = "🟩", "🟢", "🟨", "🟪", "⬜", "🟧"
LEGEND = (f"{DONE} done · {CHOSEN} chosen (done the way the user chose) · {PARTIAL} partial (the share done) · "
          f"{INFERRED} inferred (not checked against the original; counts 0) · {PENDING} pending")

# The bars are small SVG files in wiki/project/bars, which GitHub draws as images: a rounded bar with the done, partial
# and pending (or kept) parts in colour and the percentage inside. The colours read on light and dark pages alike:
# the pending part is a see-through grey, light on a light page and dark on a dark one.
BARS = PROJECT / "bars"
BAR_SMALL, BAR_BIG = (160, 18, 11), (360, 26, 14)  # width, height, font size
SEG_FILL = {"done": "#2da44e", "chosen": "#116329", "partial": "url(#p)", "inferred": "#a371f7", "kept": "url(#k)"}
PATTERNS = {
    "partial": '<pattern id="p" width="6" height="6" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">'
               '<rect width="6" height="6" fill="#d4a72c"/><rect width="3" height="6" fill="#eac54f"/></pattern>',
    "kept": '<pattern id="k" width="6" height="6" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">'
            '<rect width="6" height="6" fill="#e16f24"/><rect width="3" height="6" fill="#fb8f44"/></pattern>',
}


SQUARES = {"done": DONE, "chosen": CHOSEN, "partial": PARTIAL, "inferred": INFERRED, "kept": KEPT}


def text_bar(parts: list[tuple[str, float]], width: int = 10, rest: str = PENDING) -> str:
    """A row of 10 squares, each part rounded on the running total: the alt text of a bar."""
    out, total, used = "", 0.0, 0
    for kind, frac in parts:
        total += frac
        n = max(0, min(width - used, round(total * width) - used))
        out += SQUARES[kind] * n
        used += n
    return out + rest * (width - used)


def svg_bar(parts: list[tuple[str, float]], label: str, title: str, size: tuple[int, int, int]) -> str:
    """The SVG text of one bar; parts are (kind, fraction) in order, the rest of the bar is pending. Deterministic:
    the same numbers always give the same bytes."""
    w, h, font = size
    used = sorted({k for k, f in parts if f > 0 and k in PATTERNS})
    rects, x = [], 0.0
    for kind, frac in parts:
        if frac <= 0:
            continue
        seg = min(w - x, frac * w)
        rects.append(f'<rect x="{x:.1f}" width="{seg:.1f}" height="{h}" fill="{SEG_FILL[kind]}"/>')
        x += seg
    r = h / 2
    esc = lambda s: s.replace("&", "&amp;").replace("<", "&lt;").replace('"', "&quot;")
    return "\n".join([
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" role="img" '
        f'aria-label="{esc(title)}">',
        f"<title>{esc(title)}</title>",
        "<style>.t{fill:#8c959f;fill-opacity:.32}.e{fill:none;stroke:#8c959f;stroke-opacity:.7}"
        f".l{{font:700 {font}px -apple-system,'Segoe UI',Helvetica,Arial,sans-serif;fill:#fff;stroke:#1f2328;"
        "stroke-opacity:.65;stroke-width:3px;stroke-linejoin:round;paint-order:stroke}"
        "</style>",
        f'<defs><clipPath id="c"><rect width="{w}" height="{h}" rx="{r:g}"/></clipPath>'
        + "".join(PATTERNS[k] for k in used) + "</defs>",
        f'<g clip-path="url(#c)"><rect class="t" width="{w}" height="{h}"/>' + "".join(rects) + "</g>",
        f'<rect class="e" x=".5" y=".5" width="{w - 1}" height="{h - 1}" rx="{r - .5:g}"/>',
        f'<text class="l" x="{w / 2:g}" y="{h / 2 + font * .36:.1f}" text-anchor="middle">{esc(label)}</text>',
        "</svg>", ""])


class Bars:
    """The bars a run draws: each one a file of wiki/project/bars, linked from the page as an image."""

    def __init__(self):
        self.files: dict[str, str] = {}

    def image(self, name: str, parts: list[tuple[str, float]], label: str, title: str, big: bool = False,
              rest: str = PENDING, prefix: str = "") -> str:
        """The Markdown image of a bar (its alt text the squares and the label), and the file it needs. The link ends in
        a version query, a short hash of the file, so that a browser that keeps the old image fetches the new one."""
        svg = svg_bar(parts, label, title, BAR_BIG if big else BAR_SMALL)
        self.files[f"{name}.svg"] = svg
        version = hashlib.sha1(svg.encode("utf-8")).hexdigest()[:8]
        shown = [(k, f) for k, f in parts if not (k == "kept" and rest == KEPT)]
        return f"![{text_bar(shown, rest=rest)} {label}]({prefix}bars/{name}.svg?v={version})"

    def write(self) -> list[Path]:
        """Write the bars that changed and remove the ones no longer drawn; returns the files touched."""
        BARS.mkdir(exist_ok=True)
        touched = [BARS / n for n, text in sorted(self.files.items()) if write_if_changed(BARS / n, text)]
        for old in sorted(BARS.glob("*.svg")):
            if old.name not in self.files:
                old.unlink()
                touched.append(old)
        return touched


def bar_slug(text: str) -> str:
    """A bar's file name from a readable name: lower case, letters and digits joined by hyphens, cut after a whole
    word to at most 40 characters."""
    s = re.sub(r"[^a-z0-9]+", "-", text.lower().replace("'", "")).strip("-")
    return s if len(s) <= 40 else s[:41].rsplit("-", 1)[0]


def issues_cell(iss: dict, label_list: list[str] | None) -> str:
    if not label_list:
        return ""
    n = issue_count(iss, label_list)
    return f"[{n} open]({issues_query(label_list)})" if n else ""


def pct(n: float, d: float) -> int:
    return round(100 * n / d) if d else 0


def active(c: dict) -> int:
    return rows.counted(c)


def feature_parts(c: dict) -> list[tuple[str, float]]:
    a = active(c) or 1
    return [("done", c["done"] / a), ("chosen", c["chosen"] / a), ("partial", c["partialDone"] / a),
            ("inferred", c["inferred"] / a)]


def partial_text(c: dict) -> str:
    """The partial rows, the share they add up to and how many are not measured yet."""
    left = c["partial"] - c["partialMeasured"]
    return (f"{c['partial']} partial ({pct(c['partialDone'], active(c))}% of the rows' worth"
            + (f", {left} not measured yet)" if left else ")"))


def feature_title(c: dict) -> str:
    return (f"{c['score']}%: {c['done']} done, {c['chosen']} chosen, {partial_text(c)}, {c['inferred']} inferred, "
            f"{c['pending']} pending")


def partial_cell(c: dict) -> str:
    """A table's partial cell: the rows and, when some are measured, the share they add up to."""
    if not c["partialMeasured"]:
        return f"{c['partial']}"
    return f"{c['partial']} ({c['partialDone']:.1f} done)"


def member(key: str, title: str, page: str, c: dict, bar: str, labels: list[str] | None = None) -> dict:
    """One line of the domain table: a domain, a land of the story, a half of save and load or a parked file."""
    m = {**c, "key": key, "title": title, "page": page, "bar": bar, "labels": labels}
    m["score"], m["rows"] = score(m), rows.counted(m)
    return m


def total_of(members: list[dict]) -> dict:
    t = group_count()
    for m in members:
        add_count(t, m)
    t["score"], t["rows"] = score(t), rows.counted(t)
    return t


def file_members(f: dict, key: str, prefix: str, folder: str = "") -> list[dict]:
    """One line per page of a part counted apart (online, the SDK), in path order; a bar's file is named from the
    page's path, without the part's own folder."""
    b = f["buckets"]
    return [member(rel, f["titles"].get(rel, rel), f"progress/{rel}", b[(key, rel)],
                   f"{prefix}-{bar_slug(rel.removeprefix(folder).removesuffix('.md'))}")
            for rel in sorted(r for k, r in b if k == key)]


def online_families(f: dict) -> list[dict]:
    """The online part's families: its pages grouped by the base family of the domain they belong to (the parked
    pages of the multiplayer domain under Player and interface, the creature's online sections under Creature, ...),
    in the base families' order; empty families are left out."""
    members = file_members(f, PARKED_FAMILY["key"], "online")
    out = []
    for fam in [*FAMILIES, OTHER_FAMILY]:
        mine = [m for m in members if DOMAIN_FAMILY.get(m["key"].split("/", 1)[0], OTHER_FAMILY["key"]) == fam["key"]]
        if mine:
            out.append({**fam, "members": mine, "total": total_of(mine), "slug": bar_slug(fam["name"]),
                        "parked": True})
    return out


def sdk_families(f: dict) -> list[dict]:
    """The SDK part's families: each sub-folder of progress/sdk/ with its pages, and each page that lies in the folder
    itself on its own, in path order."""
    members = file_members(f, SDK_FAMILY["key"], "sdk", f"{groups.SDK_FOLDER}/")
    out: dict[str, dict] = {}
    for m in members:
        fam = groups.sdk_family(m["key"])
        name = m["title"] if fam == m["key"] else display_name(fam)
        out.setdefault(fam, {**SDK_FAMILY, "key": fam, "name": name, "members": [], "parked": True})["members"].append(m)
    for fam in out.values():
        fam["total"] = total_of(fam["members"])
        fam["slug"] = bar_slug(fam["key"].removeprefix(f"{groups.SDK_FOLDER}/").removesuffix(".md"))
    return list(out.values())


def families(f: dict, iss: dict) -> list[dict]:
    """The base game's families with their members and their summed rows, in the dashboard's order; empty families
    are left out (the online and SDK rows are counted in their own parts, online_families and sdk_families). A
    family's domains come best score first; the story's lands come first, in their order; save and load has its
    halves."""
    b = f["buckets"]
    out = []
    for fam in [*FAMILIES, OTHER_FAMILY]:
        key = fam["key"]
        if key == SAVE_FAMILY_KEY:
            members = [member(h, SAVE_HALVES[h], f"progress/{SAVE_PAGE}", b[(key, h)], f"save-{h}")
                       for h in groups.HALVES if (key, h) in b]
        else:
            lands = [member(land, land, f"progress/{LAND_PAGES.get(land, 'INDEX.md#story')}", b[(key, land)],
                            f"story-{bar_slug(land)}") for land in groups.LANDS if (key, land) in b]
            doms = [member(d, display_name(d), f"progress/INDEX.md#{d}", b[(key, d)], f"features-{bar_slug(d)}",
                           iss["domains"].get(d, [own_label(d)]))
                    for d in sorted({r for k, r in b if k == key} - set(groups.LANDS))]
            members = lands + sorted(doms, key=lambda m: (-m["score"], m["key"]))
        if members:
            out.append({**fam, "members": members, "total": total_of(members), "slug": bar_slug(fam["name"]),
                        "parked": fam is PARKED_FAMILY})
    return out


def goals_of(r: dict) -> dict:
    """The refactor's goals (measures with a percentage): how many are reached and how many have only what stays on
    purpose left."""
    goals = [m for m in r["metrics"] if m["pct"] is not None]
    return {"goals": goals, "n": len(goals), "reached": sum(1 for m in goals if m["pct"] >= 100),
            "kept": sum(1 for m in goals if m["exception"] == "all")}


def raffclar_bar(rs: dict, bars: Bars, prefix: str = "") -> str:
    c, n = rs["counts"], rs["counted"] or 1
    return bars.image("raffclar-all", [("done", c["ported"] / n), ("partial", c["partial"] / n)], f"{rs['score']}%",
                      f"{rs['score']}%: {c['ported']} ported, {c['partial']} partial, {c['pending']} pending of "
                      f"{rs['counted']} pull requests ({c['n/a']} n/a and {c['own']} our own version not counted)",
                      big=True, prefix=prefix)


def cleanup_bar(r: dict, bars: Bars, prefix: str = "") -> str:
    g = goals_of(r)
    n = g["n"] or 1
    return bars.image("refactor-all", [("done", g["reached"] / n), ("kept", g["kept"] / n)], f"{g['reached']} of {g['n']}",
                      f"{g['reached']} of {g['n']} code goals reached, {g['kept']} more with only what stays on purpose "
                      "left", big=True, prefix=prefix)


def part_bar(name: str, c: dict, bars: Bars, big: bool = False, prefix: str = "") -> str:
    """A part's or a family's bar; a part with no rows yet says "0 of 0" rather than a score."""
    label = f"{c['score']}%" if active(c) else "0 of 0"
    title = feature_title(c) if active(c) else "no rows yet"
    return bars.image(name, feature_parts(c), label, title, big=big, prefix=prefix)


def part_figure(c: dict) -> str:
    """A part's figure in the opening line: its score and the rows it is taken over."""
    return f"{c['score']}% of {active(c)} rows" if active(c) else "0 of 0 rows"


def headline(f: dict, rs: dict, r: dict, bars: Bars, prefix: str = "") -> list[str]:
    """The top of the page: the three parts' figures in one line, then a big bar and one plain line each for the base
    game, the SDK and online, then raffclar's work and the code clean-up."""
    o, c, g, p, s = f["overall"], rs["counts"], goals_of(r), f["parked"], f["sdk"]
    apart = " The SDK's and online's rows are counted in their own parts, below, in no score of the base game."
    dev = o.get("device", 0)
    if dev:
        apart += (f" Force-feedback (haptic) devices are left out for good (user, 2026-10-27): their {dev} rows are "
                  "counted apart, in no score.")
    if active(s):
        sdk_line = (f"{s['done']} of the SDK's {active(s)} rows are done and {s['chosen']} done as the user chose; "
                    f"{partial_text(s)}; {s['inferred']} inferred, {s['pending']} pending.")
    else:
        sdk_line = ("0 of 0: the SDK's progress pages (`wiki/project/progress/sdk/`) have no rows yet; the part counts "
                    "them as soon as they are written.")
    online_line = (f"{p['done']} of online's {active(p)} rows are done; "
                   f"{partial_text(p)}; {p['inferred']} inferred, {p['pending']} pending. Online is parked "
                   "(user, 2026-10-24: online waits until the game works offline).")
    return [f"**{ICON_FEATURES} Base game {part_figure(o)}** · **{ICON_SDK} SDK {part_figure(s)}** · "
            f"**{ICON_ONLINE} Online {part_figure(p)}**: three parts, each counted on its own.", "",
            f"**{ICON_FEATURES} Base game: the features of the original**", "",
            bars.image("features-all", feature_parts(o), f"{o['score']}%", feature_title(o), big=True, prefix=prefix), "",
            f"{o['done']} of the original game's {active(o)} behaviours are done ({o['tested']} with a test, "
            f"{o['played']} proven in play, {o['both']} of them both, {o['untested']} with neither) and {o['chosen']} done as the user chose; "
            f"{partial_text(o)}; {o['inferred']} "
            f"inferred, not yet checked against the original.{apart}", "",
            f"**{ICON_SDK} SDK: the Lua mod SDK**", "",
            part_bar("sdk-all", s, bars, big=True, prefix=prefix), "",
            sdk_line, "",
            f"**{ICON_ONLINE} Online: network play and the online services**", "",
            part_bar("online-all", p, bars, big=True, prefix=prefix), "",
            online_line, "",
            f"**{ICON_UNIFY} raffclar's work in our tree**", "",
            raffclar_bar(rs, bars, prefix), "",
            f"{c['ported']} of the {rs['counted']} pull requests we take from him are in our tree, {c['partial']} more in "
            f"part ({c['own']} we have our own version of and {c['n/a']} not taken are not counted).", "",
            f"**{ICON_REFACTOR} Code clean-up**", "",
            cleanup_bar(r, bars, prefix), "",
            f"{g['reached']} of the {g['n']} code goals are reached; in {g['kept']} more, what is left stays on purpose."]


def count_cells(c: dict) -> str:
    """A table's count cells: done with a test, done proven in play, done with neither, chosen, partial, inferred,
    pending."""
    return (f"{c['tested']} | {c['played']} | {c['untested']} | {c['chosen']} | {partial_cell(c)} | {c['inferred']} | "
            f"{c['pending']}")


def kind_cell(c: dict | None) -> str:
    """A land's gold scroll, silver scroll or other rows: their score and how many there are."""
    return f"{score(c)}% of {rows.counted(c)}" if c and rows.counted(c) else "—"


def story_section(f: dict, iss: dict, bars: Bars) -> list[str]:
    """The story land by land: each land's rows, with its gold scrolls, silver scrolls and the rest apart."""
    story_issues = issues_cell(iss, iss["domains"].get("story", [own_label("story")])) or "none"
    out = ['<a id="the-story-land-by-land"></a>', "", "### 📜 The story, land by land", "",
           "The story domain's rows by the land they belong to: the land's page, the quests the gold and silver scroll "
           "indexes list under it, and the sections about that land alone; a row about several lands, or none, is "
           "across the lands. The scripts, the rival gods and the easter eggs are not split by land. The story's open "
           f"issues: {story_issues}.", "",
           "| Land | Progress | Rows | Gold scrolls | Silver scrolls | The rest |", "|---|---|---:|---:|---:|---:|"]
    for land in groups.LANDS:
        kinds = {k: f["story"].get((land, k)) for k, _ in STORY_KINDS}
        present = [c for c in kinds.values() if c]
        if not present:
            continue
        t = total_of(present)
        bar = bars.image(f"story-{bar_slug(land)}", feature_parts(t), f"{t['score']}%", feature_title(t))
        out.append(f"| [{land}](progress/{LAND_PAGES.get(land, 'INDEX.md#story')}) | {bar} | {t['rows']} | "
                   + " | ".join(kind_cell(kinds[k]) for k, _ in STORY_KINDS) + " |")
    out += ["", "*Playable, land by land*: not counted. A land is playable when every system it uses works, and the "
            "rows do not say which lands use which system, so that share cannot be read from them; each land's line "
            "counts its story rows only."]
    return out


TABLE_HEAD = ("| Family | Progress | Done, with a test | Done, in play | Done, neither | Chosen | Partial | Inferred | "
              "Pending |", "|---|---|---:|---:|---:|---:|---:|---:|---:|")
MEMBER_HEAD = ("| {what} | Progress | Done, with a test | Done, in play | Done, neither | Chosen | Partial | Inferred | "
               "Pending | Issues |", "|---|---|---:|---:|---:|---:|---:|---:|---:|---:|")


def family_rows(fams: list[dict], bars: Bars, prefix: str) -> list[str]:
    """A part's family table: one line and one bar per family (the bar files are <prefix><family slug>)."""
    out = list(TABLE_HEAD)
    for fam in fams:
        t = fam["total"]
        bar = part_bar(prefix + fam["slug"], t, bars)
        out.append(f"| {fam['icon']} {fam['name']} | {bar} | {count_cells(t)} |")
    return out


def member_rows(fams: list[dict], iss: dict, bars: Bars, what: str, icon_for=lambda fam: None) -> list[str]:
    """A part's line per member (a domain, a land, a half of save and load, a page), family by family."""
    out = [MEMBER_HEAD[0].format(what=what), MEMBER_HEAD[1]]
    for fam in fams:
        for m in fam["members"]:
            bar = bars.image(m["bar"], feature_parts(m), f"{m['score']}%", feature_title(m))
            icon = icon_for(fam)
            name = f"{icon} {m['title']}" if icon else m["title"]
            out.append(f"| [{name}]({m['page']}) | {bar} | {count_cells(m)} | {issues_cell(iss, m['labels'])} |")
    return out


def features_section(f: dict, iss: dict, bars: Bars) -> list[str]:
    out = ['<a id="base-game"></a>', '<a id="features-of-the-original"></a>', "",
           f"## {ICON_FEATURES} Base game: features of the original", "",
           "Each behaviour of the original game is one row of a [progress file](progress/INDEX.md): done, chosen (done "
           "the way the user chose), partial with the share done, inferred (written from an inference, not checked "
           "against the original) or pending. The score counts done and chosen as one, a partial row as its share, "
           "inferred and pending as nothing. A done row is *with a test* when its notes name one of the tests, and "
           "*in play* when they cite a played or real-input run; a row with both counts in each column, and *neither* "
           "counts the rest ([the rule](progress/README.md#how-the-dashboard-groups-the-rows)).", "", LEGEND, "",
           *family_rows(families(f, iss), bars, "family-")]
    fams = families(f, iss)
    out += ["", "Save and load gathers the rows about saved games from every domain, so each domain's line below counts "
            "the rest of its rows. The SDK's rows and the online rows are counted in their own parts "
            "([SDK](#sdk), [online](#online)), in no score of the base game.", "", *story_section(f, iss, bars), "",
            "<details><summary>Every domain</summary>", "",
            *member_rows(fams, iss, bars, "Domain", lambda fam: fam["icon"] if fam["key"] == SAVE_FAMILY_KEY else None)]
    for d in f["bugLogs"]:
        readme_md = PROGRESS / d["name"] / "README.md"
        page = f"progress/{d['name']}/README.md" if readme_md.is_file() else f"progress/INDEX.md#{d['anchor']}"
        out += ["", f"🐞 [{d['title']}]({page}): {d['bugs']} bugs of the original logged (not features, so no score)."]
    out += ["", "</details>", ""]
    return out


def sdk_section(f: dict, iss: dict, bars: Bars) -> list[str]:
    """The SDK part: its overall bar, a bar per family (a sub-folder or a page of progress/sdk/) and a line per page."""
    s = f["sdk"]
    wiki = "the [SDK section](../sdk/README.md)" if (SDK_WIKI / "README.md").is_file() else "the SDK section of the wiki"
    out = ['<a id="sdk"></a>', "", f"## {ICON_SDK} SDK", "",
           "The Lua SDK for code mods (user, 2026-12-10, [decisions](decisions.md)): what a mod can reach and change, "
           f"row by row, in the pages of `progress/sdk/`; how to write a mod is in {wiki}. The SDK is our own "
           "addition, not a behaviour of the original, so its rows count in this part only, by the same statuses and "
           "score as the base game's.", "",
           part_bar("sdk-all", s, bars, big=True), ""]
    fams = sdk_families(f)
    if not fams:
        return out + ["0 of 0: no SDK progress page has rows yet.", ""]
    out += [LEGEND, "", *family_rows(fams, bars, "sdk-family-"), "", "<details><summary>Every SDK page</summary>", "",
            *member_rows(fams, iss, bars, "Page"), "", "</details>", ""]
    return out


def online_section(f: dict, iss: dict, bars: Bars) -> list[str]:
    """The online part: its overall bar, a bar per base family its pages come from and a line per page."""
    p = f["parked"]
    survey = " What the decompilation and raffclar's tree hold for it: [the online survey](../online/README.md)."         if ONLINE_WIKI.is_file() else ""
    out = ['<a id="online"></a>', "", f"## {ICON_ONLINE} Online", "",
           "Network play, its rules, the online services and every row only a network game or the internet reaches, "
           "by the [online rules](progress/README.md#how-the-dashboard-groups-the-rows): whole pages, and the sections "
           "of offline pages whose heading starts \"Online\". Online is parked (user, 2026-10-24: it waits until the "
           f"game works offline), so these rows count in this part only.{survey}", "",
           part_bar("online-all", p, bars, big=True), ""]
    fams = online_families(f)
    if not fams:
        return out + ["0 of 0: no online rows.", ""]
    out += [LEGEND, "", "Each family holds the online pages and sections of the base family's domains.", "",
            *family_rows(fams, bars, "online-family-"), "", "<details><summary>Every online page</summary>", "",
            *member_rows(fams, iss, bars, "Page", lambda fam: PARKED_FAMILY["icon"]), "", "</details>", ""]
    return out


def static_section(f: dict, rs: dict, r: dict, iss: dict, rf: dict | None, ms: list[dict], bars: Bars) -> str:
    o, c = f["overall"], rs["counts"]
    out = [START, "", '<a id="where-we-are"></a>', "", "## 📊 Where we are", "", *headline(f, rs, r, bars), "",
           *features_section(f, iss, bars), *sdk_section(f, iss, bars), *online_section(f, iss, bars)]
    tip = f" (`{rf['head']}`, {rf['headDate']})" if rf else ""
    out += ['<a id="unification-with-raffclars-tree"></a>', '<a id="raffclars-work-in-our-tree"></a>', "",
            f"## {ICON_UNIFY} raffclar's work in our tree", "",
            f"Every pull request merged into his master{tip}, checked against our tree.", "",
            raffclar_bar(rs, bars), "",
            f"**{c['in']}** in ({c['ported']} ported, {c['own']} our own version) · **{c['partial']}** partial · **{c['pending']}** pending · **{c['n/a']}** n/a, not "
            f"taken: {na_line(rs)}.", "",
            "The list, pull request by pull request: [raffclar-status.md](raffclar-status.md).", "",
            '<a id="refactor"></a>', "", f"## {ICON_REFACTOR} Code clean-up", "",
            "How far the code follows the [code conventions](refactor-conventions.md#progress-counts); the notes on "
            "each goal are there.", "",
            f"{DONE} done · {KEPT} left on purpose · {PENDING} pending", "",
            "| Goal | Progress |", "|---|---|"]
    counts = []
    for m in r["metrics"]:
        name = m.get("short") or m["what"]
        if m["pct"] is None:
            counts.append(f"{name} {m['before']} → {m['now']}")
            continue
        kept = m["exception"] == "all"
        parts = [("done", m["pct"] / 100)] + ([("kept", 1 - m["pct"] / 100)] if kept else [])
        title = f"{m['done']} done" + (", the rest stays on purpose" if kept else "")
        bar = bars.image(f"refactor-{bar_slug(m['what'])}", parts, m["done"], title, rest=KEPT if kept else PENDING)
        out.append(f"| [{name}](refactor-conventions.md#progress-counts) | {bar} |")
    if counts:
        out += ["", "Also counted, with no goal: " + "; ".join(counts) + "."]
    if ms:
        out += ["", '<a id="milestones"></a>', "", "## 🏁 Milestones", "", *milestone_lines(ms, 6), "",
                "[All milestones](milestones.md)."]
    out += ["", END]
    return "\n".join(out)


README = PROJECT.parent.parent / "README.md"  # docs/README.md: what GitHub shows when the docs folder is opened


def reroot(text: str, base: str) -> str:
    """Every relative link and image of a section written for wiki/project, made relative to another folder."""
    import posixpath

    def one(m):
        target = m.group(1)
        if re.match(r"[a-z]+:|#", target):
            return m.group(0)
        return f"]({posixpath.normpath(posixpath.join(base, target))})"

    return re.sub(r"\]\(([^)]+)\)", one, text)


def readme(static: str) -> str:
    """docs/README.md for GitHub: how to read the wiki, then the dashboard's static copy with its links re-rooted."""
    body = reroot(static.replace(START, "").replace(END, ""), "wiki/project")
    # the three parts' entry points; a section not written yet is named, not linked
    sdk = ("the [SDK section](wiki/sdk/README.md)" if (SDK_WIKI / "README.md").is_file()
           else "the SDK section (`wiki/sdk/`, being written)")
    online = ("the [online survey](wiki/online/README.md)" if ONLINE_WIKI.is_file()
              else "the online survey (`wiki/online/`, being written)")
    return ("# openblack wiki\n\n"
            "How the original Black & White (v1.42) behaves, with addresses and formulas, and what openblack does.\n\n"
            "- **Read it:** open `docs/index.html` through `docs/open_wiki.bat` (Windows), or browse "
            "[the pages](SUMMARY.md) here.\n"
            "- **Start:** the [progress dashboard](wiki/project/dashboard.md) and "
            "[Reading this wiki](wiki/project/reading-the-wiki.md).\n"
            "- **Three parts:** the game's reconstruction ([its progress](wiki/project/dashboard.md#base-game)), "
            f"the Lua mod SDK ({sdk}, [its progress](wiki/project/dashboard.md#sdk)) and online play ({online}, "
            "[its progress](wiki/project/dashboard.md#online)), each counted on its own.\n\n"
            "*This page is written by `docs/tools/progress_stats.py`.*\n" + body.rstrip() + "\n")

# the repository's README (tracked as readme.md), the fork's front page on GitHub; found by name in any case
ROOT_README = next((q for q in sorted(ROOT.parent.iterdir()) if q.name.lower() == "readme.md"), ROOT.parent / "README.md")
ROOT_START, ROOT_END = "<!-- progress:start -->", "<!-- progress:end -->"

def root_block(f: dict, rs: dict, r: dict, ms: list[dict], bars: Bars) -> str:
    """The progress block of the repository's README.md: the three bars, the latest milestones and a link to the
    dashboard, with the same SVG files as the dashboard."""
    out = [ROOT_START, "", "### 📊 Progress of the reconstruction", "", *headline(f, rs, r, bars), ""]
    if ms:
        out += ["**🏁 Latest milestones**", "", *milestone_lines(ms, 5), ""]
    out += ["The detail is on the [progress dashboard](dashboard.md). *This block is written by "
            "`docs/tools/progress_stats.py`.*", "", ROOT_END]
    return reroot("\n".join(out), "docs/wiki/project")


def write_root_readme(block: str) -> bool:
    """Replace the block between the progress markers of the repository's README.md; nothing else of it changes."""
    if not ROOT_README.is_file():
        return False
    text = ROOT_README.read_text(encoding="utf-8")
    if ROOT_START not in text or ROOT_END not in text:
        return False
    before, _, rest = text.partition(ROOT_START)
    _, _, after = rest.partition(ROOT_END)
    return write_if_changed(ROOT_README, before + block + after)


def write_if_changed(path: Path, text: str) -> bool:
    old = path.read_text(encoding="utf-8") if path.is_file() else None
    if old == text:
        return False
    path.write_text(text, encoding="utf-8", newline="\n")
    return True


def link_open_rows(iss: dict) -> bool:
    """Give each open row of port-audit.md that has an issue its "#N" link (and drop stale ones)."""
    text = PORT.read_text(encoding="utf-8")
    head, sep, rest = text.partition("## Open rows")
    lines = []
    for line in rest.split("\n"):
        m = re.match(r"(- \*\*([^*]+)\*\*.*?)( \(\[#\d+\]\([^)]*\)\))?$", line)
        if m:
            line = m.group(1)
            n = iss["rows"].get(m.group(2))
            if n:
                line += f" ([#{n}]({FORK}/issues/{n}))"
        lines.append(line)
    return write_if_changed(PORT, head + sep + "\n".join(lines))

def main() -> int:
    sys.stdout.reconfigure(encoding="utf-8")
    source = None
    if "--issues" in sys.argv[1:]:
        at = sys.argv.index("--issues")
        if at + 1 >= len(sys.argv) or not Path(sys.argv[at + 1]).is_file():
            print("--issues needs the path of the issues export (JSON lines)", file=sys.stderr)
            return 2
        source = Path(sys.argv[at + 1])
    iss = issues(source)
    changed = []
    if write_if_changed(ISSUES_OUT, json.dumps(iss, indent=1) + "\n"):
        changed.append(ISSUES_OUT)
    if link_open_rows(iss):
        changed.append(PORT)
    if link_test_row():
        changed.append(REFACTOR)
    if "--raffclar" in sys.argv[1:]:
        at = sys.argv.index("--raffclar")
        if at + 1 >= len(sys.argv):
            print("--raffclar needs the path of a clone with the raffclar and origin remotes", file=sys.stderr)
            return 2
        his = raffclar(sys.argv[at + 1])
        if add_new_prs(his.pop("prs")):
            changed.append(STATUS_TSV)
        if write_if_changed(RAFFCLAR_OUT, json.dumps(his, indent=1) + "\n"):
            changed.append(RAFFCLAR_OUT)
    rf = load_raffclar()
    f, p, r, rs, ms = features(), port(), refactor(), raffclar_status(), milestones()
    text = DASHBOARD.read_text(encoding="utf-8")
    if START not in text or END not in text:
        print(f"{DASHBOARD} has no {START} ... {END} section", file=sys.stderr)
        return 1
    before, _, after = text.partition(START)
    _, _, after = after.partition(END)
    bars = Bars()
    static = static_section(f, rs, r, iss, rf, ms, bars)
    root = root_block(f, rs, r, ms, bars)
    if write_status_page(rs, rf, bars):
        changed.append(STATUS_MD)
    changed += bars.write()
    if write_root_readme(root):
        changed.append(ROOT_README)
    if write_if_changed(DASHBOARD, before + static + after):
        changed.append(DASHBOARD)
    if write_if_changed(README, readme(static)):
        changed.append(README)
    for problem in p["problems"]:
        print("port-audit.md:", problem, file=sys.stderr)
    if rs["counts"]["other"]:
        print(f"raffclar-status.tsv: {rs['counts']['other']} rows with a status other than "
              f"{', '.join(RAFF_STATUSES)}", file=sys.stderr)
    if "--json" in sys.argv[1:]:
        flat = {**f, "buckets": {"/".join(k): v for k, v in f["buckets"].items()},
                "story": {"/".join(k): v for k, v in f["story"].items()}}
        print(json.dumps({"features": flat, "raffclar": {k: v for k, v in rs.items() if k != "rows"}, "refactor": r,
                          "raffclarTip": rf, "milestones": ms}, indent=1, ensure_ascii=False))
    else:
        o, c = f["overall"], rs["counts"]
        print(f"features {o['score']}%: {o['done']} done, {o['chosen']} chosen, {o['partial']} partial "
              f"({o['partialMeasured']} measured, {o['partialDone']:.1f} done), {o['inferred']} inferred, "
              f"{o['pending']} pending, {o['n/a']} n/a, {o.get('device', 0)} device-only, "
              f"{o['other']} other, {o['files']} files ({o['fromIndex']} from INDEX); raffclar {rs['score']}%: "
              f"{c['in']} in, {c['partial']} partial, {c['pending']} pending, {c['n/a']} n/a of {c['all']}; "
              f"refactor {len(r['metrics'])} metrics; {len(ms)} milestones")
        s, on = f["sdk"], f["parked"]
        print(f"sdk {s['score']}%: {s['done']} done of {s['rows']} rows in {s['files']} files; "
              f"online {on['score']}%: {on['done']} done of {on['rows']} rows")
        for path in changed:
            print("wrote", path.relative_to(ROOT.parent))
    return 1 if p["problems"] or rs["counts"]["other"] else 0


if __name__ == "__main__":
    sys.exit(main())
