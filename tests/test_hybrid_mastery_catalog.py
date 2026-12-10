"""Original native mastery inventory: no conversion and no native cap changes."""
import hashlib
import re
import unittest
from test_class_layout import ROOT, SRC, make_values
from bugfix_sweep_source import sweep_text, sweep_bytes


class HybridMasteryCatalog(unittest.TestCase):
    def test_real_engine_suite_and_module(self):
        self.assertIn("Genesis/src/classes/hybrid/mastery.c", make_values(ROOT, "ENGINE_SOURCES"))
        self.assertIn("tests/test_hybrid_mastery", make_values(ROOT, "TESTS"))
        text = (ROOT / "tests/test_hybrid_mastery.c").read_text()
        for symbol in ("do_discipline", "do_gifts", "do_advance", "do_spheres",
                       "do_arete", "do_principles", "do_monklearn", "do_increase",
                       "do_colors", "do_element", "do_prayer", "do_dragonskill",
                       "hybrid_build_count()==32", "LONG_MIN", "LONG_MAX",
                       "memcmp", "number_range", "player_load_failed"):
            self.assertIn(symbol, text)
        self.assertNotRegex(text, r"\b(?:void|long|int|bool)\s+(?:do_\w+|get_\w+)\s*\(")

    def test_read_only_not_effective_ranks(self):
        text = (SRC / "classes/hybrid/mastery.c").read_text()
        self.assertNotRegex(text, r"\b(?:get_\w+|raw_stat|char_stat|do_\w+|"
                            r"hybrid_player_(?:attach|commit)|hybrid_training_commit|"
                            r"fopen|fwrite|rename|SET_BIT|REMOVE_BIT|WAIT_STATE|"
                            r"number_range|number_percent|alloc_perm|str_dup)\s*\(")
        self.assertNotRegex(text, r"\b(?:ch|p|pc)->[\w\[\].> -]+(?:\+\+|--|[+\-]=)")
        for fragment in ("HYBRID_DEFAULT_QUEST_COST", "player_load_failed", "hybrid_present",
                         "!r.numeric.review", "!r.mastery.review", "default:return 0;",
                         "Conversion remains disabled.", "count>=HYBRID_MASTERY_ITEMS"):
            self.assertIn(fragment, text)

    def test_all_native_trainers_and_cap_policies_unchanged(self):
        hashes = {
            "clan.c": "7998a94b2d35e434e6979f4c5a16acf316155e1a",
            "classes/dragon/dragon.c": "d49760816c58db4303b9bf7200e2b52fa4b87016",
            "classes/drow/drow.c": "7e844520f4580f784b9d81538e8f4eae5c314853",
            "classes/elemental/elemental.c": "90fa65b2627a1f25c9ef29de916427dfb33aa074",
            "classes/highlander/highland.c": "4556c381e7ae9dfcdba82b0526237b43d86c25fa",
            "classes/mage/mage.c": "1c21a771559e734d81496509ba4f3aacd8722850",
            "classes/monk/monk.c": "051fe16da87e9b7647c819512e833893c22762b0",
            "classes/ninja/ninja.c": "34629867a429749bdf5b90ee7388415115833cea",
            "classes/sorcerer/sorcerer.c": "e44a6b703dbf47456776c2207ac4ee70ff7e8956",
            "classes/werewolf/werewolf.c": "7dc28aead30f5407cc3ec2f3e2c657ed0fe0c788",
            "classes/hybrid/specialization.c": "0a657acaaa18ded6364851fcd7bdf51655f8b839",
        }
        for path, expected in hashes.items():
            data = sweep_bytes(SRC / path)
            from werewolf_source import without_werewolf_stage
            data = without_werewolf_stage(data.decode()).encode()
            if path == "classes/monk/monk.c":
                from class_help_source import without_class_help
                data = without_class_help(data.decode()).encode()
            if path == "classes/highlander/highland.c":
                text = data.decode().replace(
                    '    if (ch && ch->class != CLASS_HIGHLANDER &&\n'
                    '        hybrid_power_parent(ch, CLASS_HIGHLANDER))\n'
                    '    {\n'
                    '        stc("Use selfbrid highland to view and train your '
                    'secondary paths.\\n\\r", ch);\n'
                    '        return;\n'
                    '    }\n', '', 1)
                lunge = text.index("void do_lunge")
                before, after = text[:lunge], text[lunge:]
                after = after.replace(
                    "if (!hybrid_power_parent(ch, CLASS_HIGHLANDER))",
                    "if (!IS_HIGHLANDER(ch))", 1)
                after = after.replace(
                    "hybrid_power_rank(ch, CLASS_HIGHLANDER, "
                    "HYBRID_TRAIN_HIGHLAND,\n"
                    "                          HIGH_ABILITY)",
                    "get_highland(ch, HIGH_ABILITY)", 1)
                text = before + after
                data = text.encode()
            if path == "clan.c":
                from scry_source import without_scry_stage
                data = without_scry_stage(data.decode()).encode()
            if path == "classes/drow/drow.c":
                # Reverse only the reviewed Acid Bolt adapter and callback guard.
                # Keep the complete older file hash, including every native trainer.
                from drow_poison_source import without_drow_poison_stage
                text = without_drow_poison_stage(data.decode())
                start = text.index("void do_acidbolt(")
                end = text.index("void do_faeriefire(", start)
                body = text[start:end]
                changes = (
                    ("    ROOM_INDEX_DATA *combat_room;\n\n"
                     "    if (ch == NULL || IS_NPC(ch) || ch->pcdata == NULL || ch->in_room == NULL)\n"
                     "        return;\n", ""),
                    ("if (!hybrid_power_parent(ch,CLASS_DROW))", "if (!IS_DROW(ch))"),
                    ("if (!hybrid_power_drow(ch,DROW_ACID))", "if (!get_drow(ch, DROW_ACID))"),
                    ("    combat_room = ch->in_room;\n", ""),
                    ("    if (combat_character_in_room(combat_room, ch)) WAIT_STATE(ch, 8);",
                     "    WAIT_STATE(ch, 8);"),
                )
                for current, original in changes:
                    self.assertEqual(body.count(current), 1, current)
                    body = body.replace(current, original, 1)
                data = (text[:start] + body + text[end:]).encode()
            if path == "classes/mage/mage.c":
                # Exclude only the separately reviewed Gargoyle forced-form fix;
                # keep the full native trainer and cap-policy source hash intact.
                text = data.decode()
                gargoyle_form_fix = (
                    "    /* A forced form change wins over a Gargoyle's voluntary stone state.\n"
                    "     * Clear the statue bit before applying the pig form so it cannot become\n"
                    "     * active again when the temporary polymorph expires. */\n"
                    "    REMOVE_BIT(victim->polyaff, POLY_GARGOYLE_STATUE);\n\n"
                )
                self.assertEqual(text.count(gargoyle_form_fix), 1)
                data = text.replace(gargoyle_form_fix, "", 1).encode()
            self.assertEqual(hashlib.sha1(b"blob " + str(len(data)).encode() +
                                         b"\0" + data).hexdigest(), expected, path)

    def test_learnable_unlock_inventory_matches_native_commands(self):
        drow = (SRC / "classes/drow/drow.c").read_text()
        native = drow[drow.index("void do_prayer("):drow.index("void do_prayer(")+6000]
        grants = re.findall(r"\{grant = (DROW_\w+); cost = \d+;\}", native)
        self.assertEqual(len(set(grants)), 17)
        self.assertNotIn("DROW_GLOBE", grants)
        dragon = (SRC / "classes/dragon/dragon.c").read_text()
        skills = re.findall(r"skill = (DRAG_\w+);", dragon)
        self.assertEqual(len(set(skills)), 13)
        self.assertNotIn("DRAG_WINGSOUT", skills)

    def test_class_menu_not_a_converter(self):
        source = sweep_text(SRC / "classes/hybrid/selfbrid.c")
        self.assertEqual(source.count("hybrid_mastery_show(ch)"), 1)
        self.assertLess(source.index("if (!hybrid || !hybrid_has_parent(hybrid, ch->class))"),
                        source.index("hybrid_mastery_show(ch)"))
        self.assertNotRegex(source, r"\b(?:hybrid_player_commit|hybrid_player_attach|"
                            r"do_autoclass|hybrid_secondary_initialize)\s*\(")
        self.assertIn("conversion is not enabled", source)
        before = source.replace('#include "mastery.h"\n', "", 1).replace(
            '#include "highlander_training.h"\n', "", 1).replace(
            "    hybrid_mastery_show(ch);\n", "", 1)
        before = before.replace(
            "    if (hybrid_highlander_training_command(ch, argument)) return;\n", "", 1)
        before = before.replace('#include "drow_training.h"\n', "", 1).replace(
            "    if (hybrid_drow_training_command(ch, argument)) return;\n", "", 1)
        data = before.encode()
        self.assertEqual(hashlib.sha1(b"blob " + str(len(data)).encode() +
                                     b"\0" + data).hexdigest(),
                         "682477bd07a8b05ee45e176350a5a632c956a3af")
        # The old numeric report changes only its now-stale status sentence.
        before = sweep_text(SRC / "classes/hybrid/readiness.c").replace(
            "Class/build power mastery is reported separately; safe conversion is still pending.",
            "Class/build power mastery and safe conversion are still pending.", 1)
        data = before.encode()
        self.assertEqual(hashlib.sha1(b"blob " + str(len(data)).encode() +
                                     b"\0" + data).hexdigest(),
                         "0737842987439b3f02f0ea24c1f32f004e63cae5")

    def test_scope_and_live_save_versions_documented(self):
        text = " ".join((ROOT / "docs/HYBRIDS.md").read_text().split())
        for fragment in ("Original-class mastery preview", "staff-only Ancient Wyrm",
                         "one full branch", "not conversion authorization",
                         "Record4/save epoch3/handoff2", "unavailable disciplines",
                         "50,000 QP", "Original-parent"):
            self.assertTrue(fragment in text, fragment)


if __name__ == "__main__":
    unittest.main()
