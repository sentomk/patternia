#!/usr/bin/env python3
"""Generate structured coverage summaries, Shields.io badge JSON, and Markdown.

Reads LLVM source-based coverage outputs (``llvm-cov export -format=lcov`` and
``llvm-cov export -format=text -summary-only``) plus an optional unified git
diff for pull requests, then writes:

  - ``coverage-summary.json`` (schema_version 1, consumed by Yanogawa and
    published to the ``coverage-data`` branch as ``summary.json``)
  - ``badge.json`` (Shields.io dynamic endpoint badge)
  - ``README.md`` (human-readable summary for ``$GITHUB_STEP_SUMMARY`` and the
    ``coverage-data`` orphan branch)
"""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
from pathlib import Path
from typing import Any

HUNK_RE = re.compile(r"^@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@")


def normalize_repo_path(raw_path: str, repo_root: Path | None) -> str | None:
    """Return a normalized repo-relative POSIX path, or None if outside root."""
    if not raw_path:
        return None
    cleaned = raw_path.strip().replace("\\", "/")
    if repo_root is not None:
        root_resolved = repo_root.resolve()
        candidate = Path(cleaned)
        if candidate.is_absolute():
            try:
                rel = candidate.resolve().relative_to(root_resolved)
            except ValueError:
                return None
            cleaned = rel.as_posix()
    while cleaned.startswith("./"):
        cleaned = cleaned[2:]
    if cleaned.startswith("/") or cleaned == "" or cleaned == ".":
        return None
    return cleaned


def parse_lcov(text: str, repo_root: Path | None = None) -> dict[str, dict[int, int]]:
    """Parse LCOV ``SF:`` / ``DA:`` records into ``{path: {line: hits}}``."""
    files: dict[str, dict[int, int]] = {}
    current_file: str | None = None

    for raw_line in text.splitlines():
        line = raw_line.strip()
        if line.startswith("SF:"):
            current_file = normalize_repo_path(line[3:], repo_root)
            if current_file is not None and current_file not in files:
                files[current_file] = {}
        elif line == "end_of_record":
            current_file = None
        elif line.startswith("DA:") and current_file is not None:
            parts = line[3:].split(",")
            if len(parts) < 2:
                continue
            try:
                lineno = int(parts[0])
                hits = int(parts[1])
            except ValueError:
                continue
            if lineno < 1 or hits < 0:
                continue
            file_hits = files[current_file]
            file_hits[lineno] = file_hits.get(lineno, 0) + hits

    return files


def _metric_entry(covered: int, count: int) -> dict[str, Any]:
    pct = round((covered / count) * 100.0, 4) if count > 0 else 0.0
    return {
        "covered": covered,
        "count": count,
        "percent": pct,
    }


def parse_llvm_summary(
    payload: dict[str, Any], repo_root: Path | None = None
) -> tuple[dict[str, dict[str, Any]], list[dict[str, Any]]]:
    """Extract project totals and per-file summaries from llvm-cov JSON."""
    entries = payload.get("data")
    if not isinstance(entries, list) or not entries:
        raise ValueError("llvm-cov summary JSON missing non-empty 'data' list")

    agg: dict[str, list[int]] = {
        "lines": [0, 0],
        "regions": [0, 0],
        "functions": [0, 0],
    }
    file_rows: dict[str, dict[str, list[int]]] = {}

    for entry in entries:
        if not isinstance(entry, dict):
            continue
        totals = entry.get("totals")
        if isinstance(totals, dict):
            for key in ("lines", "regions", "functions"):
                m = totals.get(key)
                if isinstance(m, dict):
                    agg[key][0] += int(m.get("covered", 0))
                    agg[key][1] += int(m.get("count", 0))

        files = entry.get("files")
        if isinstance(files, list):
            for fobj in files:
                if not isinstance(fobj, dict):
                    continue
                rel = normalize_repo_path(str(fobj.get("filename", "")), repo_root)
                summary = fobj.get("summary")
                if rel is None or not isinstance(summary, dict):
                    continue
                bucket = file_rows.setdefault(
                    rel,
                    {"lines": [0, 0], "regions": [0, 0], "functions": [0, 0]},
                )
                for key in ("lines", "regions", "functions"):
                    m = summary.get(key)
                    if isinstance(m, dict):
                        bucket[key][0] += int(m.get("covered", 0))
                        bucket[key][1] += int(m.get("count", 0))

    totals_out = {
        key: _metric_entry(vals[0], vals[1]) for key, vals in agg.items()
    }
    files_out = [
        {
            "path": path,
            "lines": _metric_entry(metrics["lines"][0], metrics["lines"][1]),
            "regions": _metric_entry(
                metrics["regions"][0], metrics["regions"][1]
            ),
            "functions": _metric_entry(
                metrics["functions"][0], metrics["functions"][1]
            ),
        }
        for path, metrics in file_rows.items()
    ]
    files_out.sort(key=lambda r: (r["lines"]["percent"], r["path"]))
    return totals_out, files_out


def totals_from_lcov(lcov: dict[str, dict[int, int]]) -> dict[str, dict[str, Any]]:
    """Fallback project line totals derived directly from LCOV DA records."""
    covered = 0
    count = 0
    for line_hits in lcov.values():
        count += len(line_hits)
        covered += sum(1 for hits in line_hits.values() if hits > 0)
    return {"lines": _metric_entry(covered, count)}


def parse_unified_diff(diff_text: str) -> dict[str, set[int]]:
    """Parse added/modified new-side line numbers per repo-relative path."""
    changed: dict[str, set[int]] = {}
    current_file: str | None = None
    remaining_old = 0
    remaining_new = 0
    new_line = 0

    for line in diff_text.splitlines():
        if remaining_old > 0 or remaining_new > 0:
            if line.startswith("+"):
                if current_file is not None:
                    changed.setdefault(current_file, set()).add(new_line)
                new_line += 1
                remaining_new -= 1
                continue
            if line.startswith("-"):
                remaining_old -= 1
                continue
            if line.startswith(" "):
                new_line += 1
                remaining_old -= 1
                remaining_new -= 1
                continue
            if line.startswith("\\"):
                continue
            # Unexpected header inside hunk: exit hunk mode and fall through.
            remaining_old = 0
            remaining_new = 0

        if line.startswith("diff --git "):
            current_file = None
        elif line.startswith("+++ "):
            target = line[4:].strip()
            if target == "/dev/null":
                current_file = None
            else:
                if target.startswith("b/"):
                    target = target[2:]
                current_file = normalize_repo_path(target, None)
        else:
            m = HUNK_RE.match(line)
            if m:
                remaining_old = int(m.group(2)) if m.group(2) is not None else 1
                new_line = int(m.group(3))
                remaining_new = int(m.group(4)) if m.group(4) is not None else 1

    return changed


def compute_patch_coverage(
    lcov: dict[str, dict[int, int]], changed_lines: dict[str, set[int]]
) -> dict[str, Any]:
    """Intersect changed PR lines with LCOV executable lines."""
    file_entries: list[dict[str, Any]] = []
    total_covered = 0
    total_coverable = 0

    for path in sorted(changed_lines.keys()):
        lcov_lines = lcov.get(path)
        if not lcov_lines:
            continue
        coverable = sorted(ln for ln in changed_lines[path] if ln in lcov_lines)
        if not coverable:
            continue
        uncovered = [ln for ln in coverable if lcov_lines[ln] == 0]
        covered = len(coverable) - len(uncovered)
        total_covered += covered
        total_coverable += len(coverable)
        file_entries.append(
            {
                "path": path,
                "covered": covered,
                "coverable": len(coverable),
                "uncovered_lines": uncovered,
            }
        )

    file_entries.sort(key=lambda f: (-len(f["uncovered_lines"]), f["path"]))
    percent = (
        round((total_covered / total_coverable) * 100.0, 4)
        if total_coverable > 0
        else None
    )
    return {
        "covered": total_covered,
        "coverable": total_coverable,
        "percent": percent,
        "files": file_entries,
    }


def compress_line_ranges(lines: list[int], max_ranges: int = 12) -> str:
    """Compress sorted line numbers into compact ranges like ``42-44, 51``."""
    nums = sorted({int(n) for n in lines if int(n) >= 1})
    if not nums:
        return ""
    ranges: list[str] = []
    overflow = 0
    start = prev = nums[0]

    def emit(a: int, b: int) -> None:
        nonlocal overflow
        if len(ranges) < max_ranges:
            ranges.append(f"{a}" if a == b else f"{a}-{b}")
        else:
            overflow += 1

    for n in nums[1:]:
        if n == prev + 1:
            prev = n
        else:
            emit(start, prev)
            start = prev = n
    emit(start, prev)

    text = ", ".join(ranges)
    if overflow > 0:
        text += f" (+{overflow} more ranges)"
    return text


def badge_color(percent: float) -> str:
    if percent >= 90.0:
        return "brightgreen"
    if percent >= 80.0:
        return "green"
    if percent >= 70.0:
        return "yellowgreen"
    if percent >= 60.0:
        return "yellow"
    if percent >= 50.0:
        return "orange"
    return "red"


def build_badge(totals: dict[str, dict[str, Any]]) -> dict[str, Any]:
    metric = totals.get("lines") or totals.get("regions") or totals.get("functions")
    pct = float(metric["percent"]) if metric else 0.0
    return {
        "schemaVersion": 1,
        "label": "coverage",
        "message": f"{pct:.1f}%",
        "color": badge_color(pct),
    }


def render_markdown(
    summary: dict[str, Any], file_summaries: list[dict[str, Any]] | None = None
) -> str:
    lines: list[str] = ["## Coverage Report", ""]
    sha = summary.get("sha")
    if sha:
        lines.append(f"Commit: `{str(sha)[:12]}`")
        lines.append("")

    lines.append("| Metric | Covered | Total | Coverage |")
    lines.append("| --- | ---: | ---: | ---: |")
    totals = summary.get("totals", {})
    for key, label in (
        ("lines", "Lines"),
        ("regions", "Regions"),
        ("functions", "Functions"),
    ):
        m = totals.get(key)
        if isinstance(m, dict):
            lines.append(
                f"| {label} | {m['covered']} | {m['count']} | {m['percent']:.2f}% |"
            )

    patch = summary.get("patch")
    if isinstance(patch, dict):
        if patch["coverable"] > 0:
            pct_str = f"{patch['percent']:.2f}%"
        else:
            pct_str = "n/a"
        lines.append(
            f"| Patch | {patch['covered']} | {patch['coverable']} | {pct_str} |"
        )

        unc_rows = [f for f in patch.get("files", []) if f.get("uncovered_lines")]
        if unc_rows:
            lines.extend(["", "### Uncovered Patch Lines", ""])
            for f in unc_rows[:20]:
                rng = compress_line_ranges(f["uncovered_lines"])
                lines.append(
                    f"- `{f['path']}` ({f['covered']}/{f['coverable']} covered): lines `{rng}`"
                )
            if len(unc_rows) > 20:
                lines.append(f"- (+{len(unc_rows) - 20} more files)")

    if file_summaries:
        lines.extend(
            [
                "",
                "### File Breakdown",
                "",
                "| File | Lines | Regions | Functions |",
                "| --- | ---: | ---: | ---: |",
            ]
        )
        for row in file_summaries:
            lines.append(
                f"| `{row['path']}` "
                f"| {row['lines']['percent']:.2f}% ({row['lines']['covered']}/{row['lines']['count']}) "
                f"| {row['regions']['percent']:.2f}% "
                f"| {row['functions']['percent']:.2f}% |"
            )

    lines.append("")
    return "\n".join(lines)


def run_git_diff(repo_root: Path, base_ref: str, head_ref: str) -> str:
    proc = subprocess.run(
        [
            "git",
            "-C",
            str(repo_root),
            "-c",
            "core.quotepath=false",
            "diff",
            "--unified=0",
            "--no-renames",
            "--no-color",
            base_ref,
            head_ref,
        ],
        check=True,
        capture_output=True,
        text=True,
    )
    return proc.stdout


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Build coverage-summary.json, Shields.io badge.json, and Markdown."
    )
    parser.add_argument("--lcov", required=True, help="Path to LCOV coverage.info")
    parser.add_argument(
        "--llvm-summary",
        help="Path to llvm-cov export -format=text -summary-only JSON",
    )
    parser.add_argument(
        "--repo-root",
        default=".",
        help="Repository root used to normalize source file paths",
    )
    parser.add_argument("--sha", default="", help="Head commit SHA")
    parser.add_argument("--base-sha", default="", help="Base commit SHA (PRs)")
    parser.add_argument("--diff-file", help="Path to a precomputed unified diff")
    parser.add_argument(
        "--git-diff-base", help="Git base ref for computing PR diff"
    )
    parser.add_argument(
        "--git-diff-head",
        default="HEAD",
        help="Git head ref for computing PR diff (default: HEAD)",
    )
    parser.add_argument(
        "--summary-out", required=True, help="Output path for coverage-summary.json"
    )
    parser.add_argument("--badge-out", help="Optional output path for badge.json")
    parser.add_argument(
        "--markdown-out", help="Optional output path for Markdown summary"
    )
    args = parser.parse_args(argv)

    repo_root = Path(args.repo_root).resolve()
    lcov_text = Path(args.lcov).read_text(encoding="utf-8")
    lcov = parse_lcov(lcov_text, repo_root=repo_root)

    file_summaries: list[dict[str, Any]] | None = None
    if args.llvm_summary:
        llvm_payload = json.loads(
            Path(args.llvm_summary).read_text(encoding="utf-8")
        )
        totals, file_summaries = parse_llvm_summary(
            llvm_payload, repo_root=repo_root
        )
    else:
        totals = totals_from_lcov(lcov)

    summary: dict[str, Any] = {
        "schema_version": 1,
        "totals": totals,
    }
    if args.sha:
        summary["sha"] = args.sha
    if args.base_sha:
        summary["base_sha"] = args.base_sha

    diff_text: str | None = None
    if args.diff_file:
        diff_text = Path(args.diff_file).read_text(encoding="utf-8")
    elif args.git_diff_base:
        diff_text = run_git_diff(repo_root, args.git_diff_base, args.git_diff_head)

    if diff_text is not None:
        changed = parse_unified_diff(diff_text)
        summary["patch"] = compute_patch_coverage(lcov, changed)

    summary_path = Path(args.summary_out)
    summary_path.parent.mkdir(parents=True, exist_ok=True)
    summary_path.write_text(
        json.dumps(summary, indent=2) + "\n", encoding="utf-8"
    )

    if args.badge_out:
        badge_path = Path(args.badge_out)
        badge_path.parent.mkdir(parents=True, exist_ok=True)
        badge_path.write_text(
            json.dumps(build_badge(totals), indent=2) + "\n", encoding="utf-8"
        )

    if args.markdown_out:
        md_path = Path(args.markdown_out)
        md_path.parent.mkdir(parents=True, exist_ok=True)
        md_path.write_text(
            render_markdown(
                summary,
                file_summaries=None if diff_text is not None else file_summaries,
            ),
            encoding="utf-8",
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
