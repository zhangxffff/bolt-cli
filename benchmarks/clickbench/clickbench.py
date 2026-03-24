#!/usr/bin/env python3
"""Minimal ClickBench harness scaffold for bolt-cli Stage 03.

This module intentionally stays small. It loads a repo-local snapshot of the
first ClickBench query slice, and it classifies bolt-cli JSON responses into
the benchmark buckets used by the roadmap.
"""

from __future__ import annotations

import argparse
import json
import sys
from dataclasses import dataclass
from enum import Enum
from pathlib import Path
from typing import Any, Iterable


class BenchmarkBucket(str, Enum):
    PASS = "pass"
    FRONTEND_GAP = "frontend_gap"
    COMPATIBILITY_GAP = "compatibility_gap"
    CONVERTER_GAP = "converter_gap"
    RUNTIME_GAP = "runtime_gap"


@dataclass(frozen=True)
class QueryDefinition:
    """Single ClickBench query loaded from the repo-local snapshot."""

    query_id: int
    name: str
    sql_file: Path
    sql: str
    provenance: str


def _load_json(path: Path) -> dict[str, Any]:
    return json.loads(path.read_text(encoding="utf-8"))


def load_query_definitions(manifest_path: Path) -> list[QueryDefinition]:
    """Load query definitions from the repo-local ClickBench manifest."""

    manifest = _load_json(manifest_path)
    definitions: list[QueryDefinition] = []
    for entry in manifest.get("queries", []):
        sql_file = (manifest_path.parent / entry["sql_file"]).resolve()
        definitions.append(
            QueryDefinition(
                query_id=int(entry["id"]),
                name=str(entry["name"]),
                sql_file=sql_file,
                sql=sql_file.read_text(encoding="utf-8").strip(),
                provenance=str(entry["provenance"]),
            )
        )
    return definitions


def _classify_category(category: str | None) -> BenchmarkBucket | None:
    if category == "compatibility_gap":
        return BenchmarkBucket.COMPATIBILITY_GAP
    if category == "runtime_error":
        return BenchmarkBucket.RUNTIME_GAP
    if category == "protocol_error":
        return BenchmarkBucket.CONVERTER_GAP
    if category == "frontend_gap":
        return BenchmarkBucket.FRONTEND_GAP
    return None


def classify_bolt_output(payload: str | dict[str, Any]) -> BenchmarkBucket:
    """Classify a bolt-cli JSON response into the benchmark bucket set."""

    parsed: Any
    if isinstance(payload, str):
        try:
            parsed = json.loads(payload)
        except json.JSONDecodeError:
            return BenchmarkBucket.CONVERTER_GAP
    else:
        parsed = payload

    if not isinstance(parsed, dict):
        return BenchmarkBucket.CONVERTER_GAP

    if parsed.get("status") == "ok":
        return BenchmarkBucket.PASS

    category = _classify_category(parsed.get("category"))
    if category is not None:
        return category

    planner = parsed.get("planner")
    message = str(parsed.get("message", ""))

    if planner == "datafusion-substrait":
        return BenchmarkBucket.FRONTEND_GAP

    if (
        "Failed to parse Substrait plan returned by helper" in message
        or "Helper response must be a JSON object" in message
        or "Helper response is missing required field" in message
    ):
        return BenchmarkBucket.CONVERTER_GAP

    return BenchmarkBucket.CONVERTER_GAP


def _format_query_listing(queries: Iterable[QueryDefinition]) -> str:
    lines = []
    for query in queries:
        lines.append(f"{query.query_id}\t{query.name}\t{query.sql_file.name}")
    return "\n".join(lines)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description="ClickBench scaffold utility")
    parser.add_argument(
        "--manifest",
        type=Path,
        default=Path(__file__).with_name("queries") / "manifest.json",
        help="Path to the ClickBench manifest snapshot.",
    )

    subparsers = parser.add_subparsers(dest="command", required=True)

    subparsers.add_parser("list", help="List loaded query definitions")

    classify_parser = subparsers.add_parser(
        "classify",
        help="Classify a bolt-cli JSON response using the stage 03 buckets.",
    )
    classify_parser.add_argument(
        "--response-file",
        type=Path,
        help="Path to a bolt-cli JSON response. Reads stdin when omitted.",
    )

    return parser


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)

    queries = load_query_definitions(args.manifest)

    if args.command == "list":
        print(_format_query_listing(queries))
        return 0

    response_text = (
        args.response_file.read_text(encoding="utf-8")
        if args.response_file is not None
        else sys.stdin.read()
    )
    bucket = classify_bolt_output(response_text)
    print(
        json.dumps(
            {
                "bucket": bucket.value,
                "query_count": len(queries),
                "manifest": str(args.manifest),
            },
            sort_keys=True,
        )
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

