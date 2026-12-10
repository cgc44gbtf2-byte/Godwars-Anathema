#!/usr/bin/env python3
"""Help coverage: every listed command has a help entry, help files load in
order, and no help keyword hides a hybrid topic served by hybrid/help.c."""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "Genesis/src"
AREA = ROOT / "Genesis/area"
HELP_FILES = ["main.hlp", "class.hlp", "clan.hlp", "immref.hlp", "olc.hlp", "commands.hlp"]
# Commands answered elsewhere: ' is a SAY shortcut; selfbrid is a hybrid topic.
ANSWERED_ELSEWHERE = {"'", "selfbrid"}
HYBRID_TOPICS = {"HYBRID", "HYBRIDS", "SELFBRID"}


def help_entries(name):
    text = (AREA / name).read_text(encoding="latin-1")
    pos = text.index("#HELPS") + len("#HELPS")
    head = re.compile(r"\s*(-?\d+)\s+([^~]*)~")
    entries = []
    while True:
        m = head.match(text, pos)
        assert m, f"{name}: bad help header near {text[pos:pos + 60]!r}"
        if m.group(2).strip() == "$":
            return entries
        end = text.index("~", m.end())
        entries.append((int(m.group(1)), m.group(2).strip(), text[m.end():end]))
        pos = end + 1


def keywords(field):
    return [k.strip("'").upper() for k in re.findall(r"'[^']*'|\S+", field)]


def command_names():
    text = (SRC / "interp.c").read_text(encoding="latin-1")
    table = text[text.index("const\tstruct\tcmd_type\tcmd_table") if "const\tstruct\tcmd_type\tcmd_table" in text
                 else text.index("cmd_table"):]
    return re.findall(r'^\s*\{\s*"((?:[^"\\]|\\.)*)"\s*,\s*do_', table, re.M)


def command_groups():
    text = (SRC / "command_groups.c").read_text(encoding="latin-1")
    names = re.findall(r'\{\s*"([^"]+)",\s*CLASS_\w+\s*\}', text)
    rows = re.findall(r'\{\s*"((?:[^"\\]|\\.)*)",\s*(\d+)\s*\}', text)
    return {n.encode().decode("unicode_escape"): names[int(g)] for n, g in rows}


def hybrid_names():
    text = (SRC / "classes/hybrid/registry.c").read_text(encoding="latin-1")
    return [n.upper() for n in re.findall(r'\{\s*\d+,\s*"([^"]+)"', text)]


class HelpCoverage(unittest.TestCase):
    def setUp(self):
        self.keys = {}
        for name in HELP_FILES:
            for level, field, _ in help_entries(name):
                for k in keywords(field):
                    self.keys.setdefault(k, (name, level))

    def test_area_list_and_save_list_load_every_help_file(self):
        listed = (AREA / "area.lst").read_text().split()
        self.assertEqual(listed[:len(HELP_FILES)], HELP_FILES)
        olc = (SRC / "olc.c").read_text(encoding="latin-1")
        # "asave list" writes area.lst from this table before the areas.
        listed_by_asave = olc[olc.index("help_files[] = {"):].split("};", 1)[0]
        for name in HELP_FILES:
            self.assertIn(f'"{name}"', listed_by_asave)

    def test_every_listed_command_has_help(self):
        groups = command_groups()
        missing = []
        for raw in command_names():
            name = raw.encode().decode("unicode_escape")
            if groups.get(name) == "Hidden" or name in ANSWERED_ELSEWHERE:
                continue
            if name.upper() not in self.keys:
                missing.append(name)
        self.assertEqual(missing, [])

    def test_staff_help_is_not_readable_by_players(self):
        groups = command_groups()
        for name, (where, level) in ((n, self.keys[n.upper()]) for n, g in groups.items()
                                     if g in ("Staff", "Building") and n.upper() in self.keys):
            if where == "commands.hlp":
                self.fail(f"staff command {name} documented in the player file")

    def test_hybrid_topics_stay_reachable(self):
        for topic in HYBRID_TOPICS | set(hybrid_names()):
            hits = [k for k in self.keys if k.startswith(topic)]
            self.assertEqual(hits, [], f"help keyword hides hybrid topic {topic}")

    def test_index_topic_lists_command_groups(self):
        self.assertIn("HELP INDEX", self.keys)
        index = next(t for name in HELP_FILES for _, f, t in help_entries(name)
                     if "HELP INDEX" in keywords(f))
        for group in ("movement", "communication", "vampire", "elementalist", "shared"):
            self.assertIn(group, index)


if __name__ == "__main__":
    unittest.main()
