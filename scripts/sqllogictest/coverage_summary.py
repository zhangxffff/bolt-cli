#!/usr/bin/env python3
"""Build deterministic sqllogictest coverage summaries.

This helper merges one or more sample and broad measurement payloads into a
single round summary. It intentionally stays lightweight and repo-local so it
can be used before runner support exists.

Input contract
--------------
Each input file must contain JSON in one of these shapes:

1. A per-scope object:

   {
     "scope": "sample" | "broad",
     "cases": 12,
     "runnable_cases": 10,
     "passed_cases": 3,
     "failed_cases": 7,
     "skipped_cases": 2,
     "classified_failures": [{"reason": "parse_error", "count": 5}],
     "top_failure_reasons": ["parse_error"],
     "artifacts": ["path/to/artifact"]
   }

2. A round summary object that already contains `sample` and/or `broad`
   sections with the same fields.

The script aggregates numeric fields, unions artifact paths, and sorts all
collection output deterministically.
"""

from __future__ import annotations

import argparse
import json
from collections import Counter
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Iterable


NUMERIC_FIELDS = (
    "cases",
    "runnable_cases",
    "passed_cases",
    "failed_cases",
    "skipped_cases",
)


@dataclass
class ScopeSummary:
    cases: int = 0
    runnable_cases: int = 0
    passed_cases: int = 0
    failed_cases: int = 0
    skipped_cases: int = 0
    classified_failures: Counter = field(default_factory=Counter)
    top_failure_reasons: Counter = field(default_factory=Counter)
    artifacts: set[str] = field(default_factory=set)

    def add_payload(self, payload: dict[str, Any]) -> None:
        for field_name in NUMERIC_FIELDS:
            value = payload.get(field_name, 0)
            if value is None:
                value = 0
            self.__dict__[field_name] += int(value)

        for item in _coerce_sequence(payload.get("classified_failures")):
            reason = _extract_reason(item)
            if reason:
                self.classified_failures[reason] += _extract_count(item)

        for item in _coerce_sequence(payload.get("top_failure_reasons")):
            reason = _extract_reason(item)
            if reason:
                self.top_failure_reasons[reason] += _extract_count(item)

        for artifact in _coerce_sequence(payload.get("artifacts")):
            self.artifacts.add(str(artifact))

    def as_dict(self) -> dict[str, Any]:
        return {
            "cases": self.cases,
            "runnable_cases": self.runnable_cases,
            "passed_cases": self.passed_cases,
            "failed_cases": self.failed_cases,
            "skipped_cases": self.skipped_cases,
            "classified_failures": _sorted_reason_counts(self.classified_failures),
            "top_failure_reasons": _sorted_reason_counts(self.top_failure_reasons),
            "artifacts": sorted(self.artifacts),
        }


def _coerce_sequence(value: Any) -> list[Any]:
    if value is None:
        return []
    if isinstance(value, list):
        return value
    return [value]


def _extract_reason(item: Any) -> str:
    if isinstance(item, str):
        return item
    if isinstance(item, dict):
        for key in ("reason", "name", "type", "label"):
            value = item.get(key)
            if value:
                return str(value)
    return ""


def _extract_count(item: Any) -> int:
    if isinstance(item, dict):
        for key in ("count", "cases", "value"):
            value = item.get(key)
            if value is not None:
                return int(value)
    return 1


def _sorted_reason_counts(counter: Counter) -> list[dict[str, Any]]:
    return [
        {"reason": reason, "count": count}
        for reason, count in sorted(counter.items(), key=lambda item: (-item[1], item[0]))
        if count > 0
    ]


def _load_json(path: Path) -> Any:
    with path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _collect_scope_inputs(items: Iterable[dict[str, Any]], scope_name: str) -> ScopeSummary:
    summary = ScopeSummary()
    for item in items:
        payload = item.get(scope_name)
        if payload is not None:
            if not isinstance(payload, dict):
                raise SystemExit(f"{scope_name} payload must be a JSON object in {item!r}")
            summary.add_payload(payload)
    return summary


def _collect_files(paths: list[Path], scope_name: str) -> ScopeSummary:
    summary = ScopeSummary()
    for path in paths:
        payload = _load_json(path)
        if isinstance(payload, dict) and payload.get("scope") == scope_name:
            summary.add_payload(payload)
        elif isinstance(payload, dict) and scope_name in payload:
            summary.add_payload(payload[scope_name])
        elif isinstance(payload, list):
            for item in payload:
                if not isinstance(item, dict):
                    raise SystemExit(f"{path}: list items must be JSON objects")
                if item.get("scope", scope_name) == scope_name:
                    summary.add_payload(item)
        else:
            raise SystemExit(
                f"{path}: expected a scoped object, round summary object, or list of scoped objects"
            )
    return summary


def _merge_scope_summaries(*summaries: ScopeSummary) -> ScopeSummary:
    merged = ScopeSummary()
    for summary in summaries:
        merged.cases += summary.cases
        merged.runnable_cases += summary.runnable_cases
        merged.passed_cases += summary.passed_cases
        merged.failed_cases += summary.failed_cases
        merged.skipped_cases += summary.skipped_cases
        merged.classified_failures.update(summary.classified_failures)
        merged.top_failure_reasons.update(summary.top_failure_reasons)
        merged.artifacts.update(summary.artifacts)
    return merged


def build_summary(round_id: str, target_patterns: list[str], sample: ScopeSummary, broad: ScopeSummary) -> dict[str, Any]:
    target_patterns = sorted(dict.fromkeys(target_patterns))
    overall = broad if broad.cases > 0 else sample
    return {
        "schema_version": 1,
        "round_id": round_id,
        "target_patterns": target_patterns,
        "sample_cases": sample.cases,
        "broad_cases": broad.cases,
        "runnable_cases": overall.runnable_cases,
        "passed_cases": overall.passed_cases,
        "failed_cases": overall.failed_cases,
        "skipped_cases": overall.skipped_cases,
        "classified_failures": overall.as_dict()["classified_failures"],
        "top_failure_reasons": overall.as_dict()["top_failure_reasons"],
        "new_supported_patterns": [],
        "new_todo_patterns": [],
        "artifacts": sorted(sample.artifacts | broad.artifacts),
        "sample": sample.as_dict(),
        "broad": broad.as_dict(),
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--round-id", required=True, help="Round identifier, for example 001.")
    parser.add_argument(
        "--target-pattern",
        action="append",
        default=[],
        dest="target_patterns",
        help="Target pattern id. May be repeated.",
    )
    parser.add_argument(
        "--sample",
        action="append",
        default=[],
        type=Path,
        help="Sample measurement payload path. May be repeated.",
    )
    parser.add_argument(
        "--broad",
        action="append",
        default=[],
        type=Path,
        help="Broad measurement payload path. May be repeated.",
    )
    parser.add_argument("--output", required=True, type=Path, help="Summary output path.")
    args = parser.parse_args()

    sample = _collect_files(args.sample, "sample")
    broad = _collect_files(args.broad, "broad")
    summary = build_summary(args.round_id, args.target_patterns, sample, broad)

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", encoding="utf-8") as handle:
        json.dump(summary, handle, indent=2, sort_keys=True)
        handle.write("\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
