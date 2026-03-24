#!/usr/bin/env python3
"""Minimal ClickBench harness scaffold for bolt-cli Stage 03.

This module intentionally stays small. It loads a repo-local snapshot of the
first ClickBench query slice, rewrites benchmark-specific setup into one-shot
SQL, runs bolt-cli, and classifies JSON responses into the benchmark buckets
used by the roadmap.
"""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
import time
from dataclasses import asdict, dataclass
from enum import Enum
from pathlib import Path
from typing import Any, Iterable


HITS_VIEW_SQL = """WITH hits AS (
  SELECT * EXCEPT (\"EventDate\"),
         CAST(CAST(\"EventDate\" AS INTEGER) AS DATE) AS \"EventDate\"
  FROM hits_raw
)
"""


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
    requires_hits_view: bool
    dataset_alias: str
    expected_bucket: BenchmarkBucket
    dataset_format: str
    notes: str


@dataclass(frozen=True)
class BenchmarkResult:
    """Single harness result row for the machine-readable ledger."""

    query_id: int
    name: str
    sql_file: str
    bucket: BenchmarkBucket
    status: str
    category: str | None
    planner: str | None
    exit_code: int
    duration_ms: float
    dataset: str
    rewritten_sql: str
    diagnostics: list[dict[str, Any]]
    message: str


def _load_json(path: Path) -> dict[str, Any]:
    return json.loads(path.read_text(encoding="utf-8"))


def load_query_definitions(manifest_path: Path) -> list[QueryDefinition]:
    """Load query definitions from the repo-local ClickBench manifest."""

    manifest = _load_json(manifest_path)
    dataset_format = str(manifest.get("dataset_format", "parquet"))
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
                requires_hits_view=bool(entry.get("requires_hits_view", False)),
                dataset_alias=str(entry.get("dataset_alias", "hits_raw")),
                expected_bucket=BenchmarkBucket(str(entry.get("expected_bucket", "runtime_gap"))),
                dataset_format=dataset_format,
                notes=str(entry.get("notes", "")),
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


def render_query(query: QueryDefinition) -> str:
    """Rewrite ClickBench setup into one-shot SQL consumable by bolt-cli."""

    if not query.requires_hits_view:
        return query.sql
    return f"{HITS_VIEW_SQL}{query.sql}"


def build_command(cli_path: Path, dataset_path: Path, query: QueryDefinition) -> list[str]:
    """Build the bolt-cli command line for a single query."""

    return [
        str(cli_path),
        "--format",
        "json",
        "--table",
        f"{query.dataset_alias}={dataset_path}",
        render_query(query),
    ]


def _parse_response(stdout: str, stderr: str, exit_code: int) -> dict[str, Any]:
    try:
        parsed = json.loads(stdout)
        if isinstance(parsed, dict):
            return parsed
    except json.JSONDecodeError:
        pass
    return {
        "status": "error",
        "category": "converter_gap",
        "planner": "bolt-cli",
        "message": stderr.strip() or stdout.strip() or f"bolt-cli exited with code {exit_code}",
        "diagnostics": [],
    }


def run_query(cli_path: Path, dataset_path: Path, query: QueryDefinition) -> BenchmarkResult:
    """Execute one ClickBench query through bolt-cli and collect a ledger row."""

    command = build_command(cli_path, dataset_path, query)
    started = time.perf_counter()
    completed = subprocess.run(command, capture_output=True, text=True, check=False)
    duration_ms = (time.perf_counter() - started) * 1000.0
    response = _parse_response(completed.stdout, completed.stderr, completed.returncode)
    bucket = classify_bolt_output(response)
    diagnostics = response.get("diagnostics")
    if not isinstance(diagnostics, list):
        diagnostics = []

    return BenchmarkResult(
        query_id=query.query_id,
        name=query.name,
        sql_file=query.sql_file.name,
        bucket=bucket,
        status=str(response.get("status", "error")),
        category=(None if response.get("category") is None else str(response.get("category"))),
        planner=(None if response.get("planner") is None else str(response.get("planner"))),
        exit_code=completed.returncode,
        duration_ms=round(duration_ms, 3),
        dataset=str(dataset_path),
        rewritten_sql=render_query(query),
        diagnostics=[item for item in diagnostics if isinstance(item, dict)],
        message=str(response.get("message", "")),
    )


def write_ledger(output_path: Path, results: list[BenchmarkResult]) -> None:
    """Write the machine-readable ClickBench ledger."""

    payload = {
        "query_count": len(results),
        "results": [
            {
                **asdict(result),
                "bucket": result.bucket.value,
            }
            for result in results
        ],
    }
    output_path.write_text(json.dumps(payload, indent=2, sort_keys=True), encoding="utf-8")


def _format_query_listing(queries: Iterable[QueryDefinition]) -> str:
    lines = []
    for query in queries:
        lines.append(f"{query.query_id}\t{query.name}\t{query.sql_file.name}")
    return "\n".join(lines)


def _select_queries(
    queries: list[QueryDefinition], query_id: int | None, run_all: bool
) -> list[QueryDefinition]:
    if run_all:
        return queries
    if query_id is None:
        raise ValueError("run requires --query-id or --all")
    for query in queries:
        if query.query_id == query_id:
            return [query]
    raise ValueError(f"unknown query id: {query_id}")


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

    run_parser = subparsers.add_parser("run", help="Run seed ClickBench queries through bolt-cli.")
    run_parser.add_argument("--bolt-cli", type=Path, required=True, help="Path to bolt-cli binary.")
    run_parser.add_argument("--dataset", type=Path, required=True, help="Path to ClickBench Parquet dataset.")
    selection = run_parser.add_mutually_exclusive_group(required=True)
    selection.add_argument("--query-id", type=int, help="Single query id from the manifest.")
    selection.add_argument("--all", action="store_true", help="Run all queries in the manifest.")
    run_parser.add_argument("--output", type=Path, help="Optional path for the JSON ledger artifact.")

    return parser


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)

    queries = load_query_definitions(args.manifest)

    if args.command == "list":
        print(_format_query_listing(queries))
        return 0

    if args.command == "classify":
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

    selected_queries = _select_queries(queries, args.query_id, args.all)
    results = [run_query(args.bolt_cli, args.dataset, query) for query in selected_queries]
    payload = {
        "query_count": len(results),
        "results": [
            {
                **asdict(result),
                "bucket": result.bucket.value,
            }
            for result in results
        ],
    }
    if args.output is not None:
        write_ledger(args.output, results)
    print(json.dumps(payload, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
