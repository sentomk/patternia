#!/usr/bin/env python3
"""Unit tests for scripts/coverage_report.py."""

from __future__ import annotations

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPTS_DIR = Path(__file__).resolve().parent
if str(SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPTS_DIR))

import coverage_report as cr  # noqa: E402


class CoverageReportTests(unittest.TestCase):
    def test_parse_lcov_normalizes_paths_and_merges_hits(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve()
            lcov_text = "\n".join(
                [
                    "TN:",
                    f"SF:{root / 'include/ptn/core.hpp'}",
                    "DA:10,2",
                    "DA:11,0",
                    "DA:12,1,deadbeef",
                    "end_of_record",
                    f"SF:{root / 'include/ptn/core.hpp'}",
                    "DA:11,3",
                    "DA:13,0",
                    "end_of_record",
                    "SF:/usr/include/c++/vector",
                    "DA:1,5",
                    "end_of_record",
                ]
            )
            parsed = cr.parse_lcov(lcov_text, repo_root=root)
            self.assertEqual(
                parsed,
                {"include/ptn/core.hpp": {10: 2, 11: 3, 12: 1, 13: 0}},
            )

    def test_parse_unified_diff_handles_cpp_plus_plus_and_context(self) -> None:
        diff_text = "\n".join(
            [
                "diff --git a/include/ptn/range.hpp b/include/ptn/range.hpp",
                "--- a/include/ptn/range.hpp",
                "+++ b/include/ptn/range.hpp",
                "@@ -10,0 +11,3 @@",
                "+int a = 1;",
                "+++a;",
                "+---a;",
                "@@ -20,2 +23,3 @@",
                " int keep = 0;",
                "-int old_v = 1;",
                "+int new_v = 2;",
                "+int extra = 3;",
                "diff --git a/include/ptn/deleted.hpp b/include/ptn/deleted.hpp",
                "--- a/include/ptn/deleted.hpp",
                "+++ /dev/null",
                "@@ -1,2 +0,0 @@",
                "-int gone = 1;",
                "-int gone2 = 2;",
            ]
        )
        changed = cr.parse_unified_diff(diff_text)
        self.assertEqual(
            changed,
            {"include/ptn/range.hpp": {11, 12, 13, 24, 25}},
        )

    def test_compute_patch_coverage_and_ordering(self) -> None:
        lcov = {
            "include/ptn/a.hpp": {1: 1, 2: 0, 3: 1},
            "include/ptn/b.hpp": {10: 0, 11: 0, 12: 0, 13: 4},
        }
        changed = {
            "include/ptn/a.hpp": {1, 2, 99},  # line 99 non-coverable comment
            "include/ptn/b.hpp": {10, 11, 12, 13},
            "docs/index.md": {1, 2, 3},
        }
        patch = cr.compute_patch_coverage(lcov, changed)
        self.assertEqual(patch["covered"], 2)
        self.assertEqual(patch["coverable"], 6)
        self.assertAlmostEqual(patch["percent"], 33.3333, places=4)
        self.assertEqual([f["path"] for f in patch["files"]], [
            "include/ptn/b.hpp",
            "include/ptn/a.hpp",
        ])
        self.assertEqual(patch["files"][0]["uncovered_lines"], [10, 11, 12])
        self.assertEqual(patch["files"][1]["uncovered_lines"], [2])

    def test_zero_coverable_patch_lines(self) -> None:
        lcov = {"include/ptn/a.hpp": {1: 1}}
        changed = {"README.md": {1, 2}}
        patch = cr.compute_patch_coverage(lcov, changed)
        self.assertEqual(
            patch,
            {"covered": 0, "coverable": 0, "percent": None, "files": []},
        )

    def test_compress_line_ranges(self) -> None:
        self.assertEqual(
            cr.compress_line_ranges([12, 13, 18, 12, 14]),
            "12-14, 18",
        )
        self.assertEqual(
            cr.compress_line_ranges([1, 3, 5, 7], max_ranges=2),
            "1, 3 (+2 more ranges)",
        )

    def test_cli_end_to_end_pr_and_main(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            root = Path(td).resolve()
            lcov_path = root / "coverage.info"
            llvm_path = root / "llvm.json"
            diff_path = root / "pr.diff"
            summary_out = root / "out" / "coverage-summary.json"
            badge_out = root / "out" / "badge.json"
            md_out = root / "out" / "README.md"

            lcov_path.write_text(
                "\n".join(
                    [
                        f"SF:{root / 'include/ptn/match.hpp'}",
                        "DA:10,5",
                        "DA:11,0",
                        "DA:12,0",
                        "end_of_record",
                    ]
                )
                + "\n",
                encoding="utf-8",
            )
            llvm_path.write_text(
                json.dumps(
                    {
                        "data": [
                            {
                                "files": [
                                    {
                                        "filename": str(root / "include/ptn/match.hpp"),
                                        "summary": {
                                            "lines": {"covered": 95, "count": 100},
                                            "regions": {"covered": 90, "count": 100},
                                            "functions": {"covered": 19, "count": 20},
                                        },
                                    }
                                ],
                                "totals": {
                                    "lines": {"covered": 95, "count": 100},
                                    "regions": {"covered": 90, "count": 100},
                                    "functions": {"covered": 19, "count": 20},
                                },
                            }
                        ]
                    }
                ),
                encoding="utf-8",
            )
            diff_path.write_text(
                "\n".join(
                    [
                        "diff --git a/include/ptn/match.hpp b/include/ptn/match.hpp",
                        "--- a/include/ptn/match.hpp",
                        "+++ b/include/ptn/match.hpp",
                        "@@ -9,0 +10,3 @@",
                        "+return x;",
                        "+if (x < 0)",
                        "+  return -x;",
                    ]
                )
                + "\n",
                encoding="utf-8",
            )

            rc = cr.main(
                [
                    "--lcov",
                    str(lcov_path),
                    "--llvm-summary",
                    str(llvm_path),
                    "--repo-root",
                    str(root),
                    "--sha",
                    "deadbeef1234",
                    "--base-sha",
                    "cafebabe5678",
                    "--diff-file",
                    str(diff_path),
                    "--summary-out",
                    str(summary_out),
                    "--badge-out",
                    str(badge_out),
                    "--markdown-out",
                    str(md_out),
                ]
            )
            self.assertEqual(rc, 0)

            summary = json.loads(summary_out.read_text(encoding="utf-8"))
            self.assertEqual(summary["schema_version"], 1)
            self.assertEqual(summary["sha"], "deadbeef1234")
            self.assertEqual(summary["base_sha"], "cafebabe5678")
            self.assertEqual(summary["totals"]["lines"]["percent"], 95.0)
            self.assertEqual(summary["totals"]["regions"]["percent"], 90.0)
            self.assertEqual(summary["totals"]["functions"]["percent"], 95.0)
            self.assertEqual(summary["patch"]["covered"], 1)
            self.assertEqual(summary["patch"]["coverable"], 3)
            self.assertEqual(
                summary["patch"]["files"][0]["uncovered_lines"], [11, 12]
            )

            badge = json.loads(badge_out.read_text(encoding="utf-8"))
            self.assertEqual(
                badge,
                {
                    "schemaVersion": 1,
                    "label": "coverage",
                    "message": "95.0%",
                    "color": "brightgreen",
                },
            )

            md = md_out.read_text(encoding="utf-8")
            self.assertIn("include/ptn/match.hpp", md)
            self.assertIn("11-12", md)

            # Main branch run (no diff) includes file breakdown and omits patch.
            md_main = root / "out" / "MAIN.md"
            summary_main = root / "out" / "main-summary.json"
            rc2 = cr.main(
                [
                    "--lcov",
                    str(lcov_path),
                    "--llvm-summary",
                    str(llvm_path),
                    "--repo-root",
                    str(root),
                    "--sha",
                    "deadbeef1234",
                    "--summary-out",
                    str(summary_main),
                    "--markdown-out",
                    str(md_main),
                ]
            )
            self.assertEqual(rc2, 0)
            s2 = json.loads(summary_main.read_text(encoding="utf-8"))
            self.assertNotIn("patch", s2)
            self.assertIn("### File Breakdown", md_main.read_text(encoding="utf-8"))

    def test_git_diff_integration(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            repo = Path(td).resolve()
            subprocess.run(["git", "init", "-q", "-b", "main", str(repo)], check=True)
            subprocess.run(
                ["git", "-C", str(repo), "config", "user.name", "Test"], check=True
            )
            subprocess.run(
                ["git", "-C", str(repo), "config", "user.email", "test@example.invalid"],
                check=True,
            )
            hdr = repo / "include" / "a.hpp"
            hdr.parent.mkdir(parents=True, exist_ok=True)
            hdr.write_text("int f() {\n  return 1;\n}\n", encoding="utf-8")
            subprocess.run(["git", "-C", str(repo), "add", "."], check=True)
            subprocess.run(
                ["git", "-C", str(repo), "commit", "-qm", "init"], check=True
            )
            hdr.write_text(
                "int f(int x) {\n  if (x > 0)\n    return x;\n  return 0;\n}\n",
                encoding="utf-8",
            )
            subprocess.run(["git", "-C", str(repo), "add", "."], check=True)
            subprocess.run(
                ["git", "-C", str(repo), "commit", "-qm", "branch"], check=True
            )

            diff_text = cr.run_git_diff(repo, "HEAD^1", "HEAD")
            changed = cr.parse_unified_diff(diff_text)
            self.assertEqual(changed, {"include/a.hpp": {1, 2, 3, 4}})


if __name__ == "__main__":
    unittest.main()
