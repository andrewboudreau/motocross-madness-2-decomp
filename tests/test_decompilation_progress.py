import importlib.util
import json
import unittest
import tempfile
from collections import Counter
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "decompilation_progress", ROOT / "tools" / "decompilation_progress.py"
)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


def sample_config():
    return {
        "as_of": "2000-01-01",
        "retail_sha256": "abc",
        "retail_text_bytes": 1048576,
        "retail_source_paths": 100,
        "rtti_types": 20,
        "vc6_selected_targets": 4,
        "vc6_exact_targets": 3,
        "vc6_case_count": 5,
        "vc6_profile": "vc6_o2_mt",
        "reviewed_commit": "abc",
        "notes": "Test note.",
        "linked_census": {"as_of": "2000-01-02", "build": "build-x", "revision": "abcdef01",
                          "functions": 10, "exact": 8, "bytes": 1000, "exact_bytes": 750},
        "linked_census_all_sizes": {"as_of": "2000-01-02", "build": "build-x", "revision": "abcdef01",
                                    "functions": 12, "exact": 10, "bytes": 1040, "exact_bytes": 790},
        "physics": {"exact": 6, "comparisons": 7},
        "live_runs": "Not run.",
    }


class DecompilationProgressTests(unittest.TestCase):
    def test_repository_counts_both_canonical_trees_and_excludes_samples(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for name in ('src/krusty2/A.cpp', 'src/krusty2/nested/B.cpp',
                         'src/krusty2/core/B.h', 'samples/C.cpp', 'generated/D.cpp'):
                p = root / name
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_text('// one line\n', encoding='utf-8')
            self.assertEqual(MODULE.repository_counts(root),
                             {'cpp_files': 2, 'header_files': 1, 'source_lines': 3})

    def test_render_labels_selected_target_percentage(self):
        config = sample_config()
        text = MODULE.render(
            config, {"cpp_files": 2, "header_files": 3, "source_lines": 40}
        )
        self.assertIn("3 of 4 selected function targets (75.0%)", text)
        self.assertIn("not 75.0% of MCM2", text)
        self.assertIn("1.00 MiB", text)
        self.assertIn("5 cases", text)
        self.assertNotIn("Reconstructed files / retail", text)
        # The linked census leads, at 32 bytes and at every size.
        self.assertIn("**8 of 10 bound functions of 32 bytes or more (75.0% of their bytes)**", text)
        self.assertIn("**10 / 12; 790 of 1,040 bytes (76.0%)**", text)
        self.assertIn("**6 / 7** strict exact", text)
        for exact, selected in ((1, 0), (5, 4), (-1, 4)):
            with self.subTest(exact=exact, selected=selected):
                config.update(vc6_exact_targets=exact, vc6_selected_targets=selected)
                with self.assertRaises(ValueError):
                    MODULE.render(config, {})
        config = sample_config()
        config["linked_census"]["exact_bytes"] = 1001
        with self.assertRaises(ValueError):
            MODULE.render(config, {})

    def test_the_tree_gives_units_and_nonexact_kinds(self):
        counts = {"cpp_files": 2, "header_files": 3, "source_lines": 40, "translation_units": 2,
                  "nonexact": Counter({"structural": 1, "scheduling": 2})}
        text = MODULE.render(sample_config(), counts)
        self.assertIn("| Nonexact linked functions | **3**: 2 scheduling, 1 structural |", text)
        self.assertIn("| Translation units | **2** |", text)
        readme = MODULE.render_readme(sample_config(), counts)
        self.assertTrue(readme.startswith(MODULE.README_BEGIN) and readme.endswith(MODULE.README_END + "\n"))
        self.assertIn("## Status (2000-01-02)", readme)
        self.assertIn("| Source build | 2/2 translation units compile and link", readme)
        self.assertIn("750 of 1,000 bytes (75.0%); 3 differ |", readme)
        self.assertIn("| Live runs | Not run. |", readme)

    def test_the_readme_status_section_is_generated(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "config").mkdir()
            (root / "config" / "decompilation_progress.json").write_text(json.dumps(sample_config()),
                                                                          encoding="utf-8")
            (root / "docs").mkdir()
            (root / "docs" / "DECOMPILATION_PROGRESS.md").write_text(MODULE.expected_document(root),
                                                                     encoding="utf-8")
            readme = root / "README.md"
            readme.write_text("# Title\n", encoding="utf-8")
            self.assertIn("no status section", MODULE.staleness(root))
            readme.write_text(f"# Title\n\n{MODULE.README_BEGIN}\nold\n{MODULE.README_END}\n\nAfter.\n",
                              encoding="utf-8")
            self.assertIn("-old", MODULE.staleness(root))
            readme.write_text(MODULE.expected_readme(root), encoding="utf-8")
            self.assertIsNone(MODULE.staleness(root))
            text = readme.read_text(encoding="utf-8")
            self.assertTrue(text.startswith("# Title\n\n" + MODULE.README_BEGIN))
            self.assertTrue(text.endswith(MODULE.README_END + "\n\nAfter.\n"))

    def test_a_strict_census_report_updates_its_snapshot(self):
        rows = [{"score": 1.0, "retail_bytes": 40}, {"score": 0.9, "retail_bytes": 60}]
        with tempfile.TemporaryDirectory() as directory:
            report = Path(directory) / "report.json"
            report.write_text(json.dumps(rows), encoding="utf-8")
            meta = {"build": "build-x", "source_revision": "abcdef01", "strict": True, "min_size": 32,
                    "libraries": False}
            for size, key in ((32, "linked_census"), (0, "linked_census_all_sizes")):
                meta["min_size"] = size
                (Path(directory) / "census.json").write_text(json.dumps(meta), encoding="utf-8")
                self.assertEqual(MODULE.census_snapshot(report, "2000-01-03"), (key, {
                    "as_of": "2000-01-03", "build": "build-x", "revision": "abcdef01",
                    "functions": 2, "exact": 1, "bytes": 100, "exact_bytes": 40}))
            for change in ({"strict": False}, {"min_size": 64}, {"libraries": True}):
                with self.subTest(change=change):
                    (Path(directory) / "census.json").write_text(json.dumps(dict(meta, **change)),
                                                                 encoding="utf-8")
                    with self.assertRaises(ValueError):
                        MODULE.census_snapshot(report, "2000-01-03")

    def test_staleness_tracks_canonical_source_changes(self):
        config = (ROOT / "config" / "decompilation_progress.json").read_text(encoding="utf-8")
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for name, text in (("config/decompilation_progress.json", config),
                               ("src/krusty2/A.cpp", "// one line\n")):
                p = root / name
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_text(text, encoding="utf-8")
            page = root / "docs" / "DECOMPILATION_PROGRESS.md"
            page.parent.mkdir(parents=True)
            self.assertIn("+# Decompilation progress", MODULE.staleness(root))
            page.write_text(MODULE.expected_document(root), encoding="utf-8")
            self.assertIsNone(MODULE.staleness(root))
            (root / "src" / "krusty2" / "B.h").write_text("// header\n", encoding="utf-8")
            diff = MODULE.staleness(root)
            self.assertIn("-| Canonical reconstructed headers | **0**", diff)
            self.assertIn("+| Canonical reconstructed headers | **1**", diff)


if __name__ == "__main__":
    unittest.main()
