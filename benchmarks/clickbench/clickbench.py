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
import re
import subprocess
import sys
import time
from dataclasses import dataclass
from datetime import datetime, timezone
from enum import Enum
from pathlib import Path
from typing import Any, Iterable


HITS_VIEW_SQL = """WITH hits AS (
  SELECT * EXCEPT (\"EventDate\"),
         CAST(CAST(\"EventDate\" AS INTEGER) AS DATE) AS \"EventDate\"
  FROM hits_raw
)
"""

LEDGER_TOP_LEVEL_FIELDS = (
    "bolt_cli",
    "corpus_mode",
    "corpus_source",
    "dataset",
    "generated_at",
    "query_count",
    "reference_commit",
    "summary",
    "results",
)

LEDGER_RESULT_FIELDS = (
    "query_id",
    "name",
    "sql_file",
    "bucket",
    "status",
    "category",
    "planner",
    "exit_code",
    "duration_ms",
    "dataset",
    "rewritten_sql",
    "diagnostics",
    "message",
)

_FRONTEND_GAP_MESSAGE_PREFIX = "failed to plan SQL "


class BenchmarkBucket(str, Enum):
    PASS = "pass"
    FRONTEND_GAP = "frontend_gap"
    COMPATIBILITY_GAP = "compatibility_gap"
    CONVERTER_GAP = "converter_gap"
    RUNTIME_GAP = "runtime_gap"
    TIMEOUT = "timeout"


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


def _strip_clickbench_directives(sql: str) -> str:
    lines = []
    for line in sql.splitlines():
        if line.lstrip().startswith("--"):
            continue
        lines.append(line)
    return "\n".join(lines).strip()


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
                sql=_strip_clickbench_directives(sql_file.read_text(encoding="utf-8")),
                provenance=str(entry["provenance"]),
                requires_hits_view=bool(entry.get("requires_hits_view", False)),
                dataset_alias=str(entry.get("dataset_alias", "hits_raw")),
                expected_bucket=BenchmarkBucket(str(entry.get("expected_bucket", "runtime_gap"))),
                dataset_format=dataset_format,
                notes=str(entry.get("notes", "")),
            )
        )
    return definitions


def load_upstream_query_definitions(
    query_dir: Path,
    dataset_format: str,
) -> list[QueryDefinition]:
    """Scan the upstream ClickBench query directory into harness definitions."""

    definitions: list[QueryDefinition] = []
    for sql_file in sorted(query_dir.glob("q*.sql"), key=lambda path: int(path.stem[1:])):
        match = re.fullmatch(r"q(\d+)", sql_file.stem)
        if match is None:
            continue
        query_id = int(match.group(1))
        definitions.append(
            QueryDefinition(
                query_id=query_id,
                name=sql_file.stem,
                sql_file=sql_file.resolve(),
                sql=_strip_clickbench_directives(sql_file.read_text(encoding="utf-8")),
                provenance=f"Scanned from upstream ClickBench query dir {query_dir}",
                requires_hits_view=True,
                dataset_alias="hits_raw",
                expected_bucket=BenchmarkBucket.RUNTIME_GAP,
                dataset_format=dataset_format,
                notes="Full-corpus upstream scan.",
            )
        )
    return definitions


def load_corpus(
    manifest_path: Path,
    corpus_mode: str,
    upstream_query_dir: Path | None = None,
) -> list[QueryDefinition]:
    """Load either the seed manifest corpus or the upstream full corpus."""

    if corpus_mode == "seed":
        return load_query_definitions(manifest_path)
    if corpus_mode != "full":
        raise ValueError(f"unsupported corpus mode: {corpus_mode}")
    if upstream_query_dir is None:
        raise ValueError("full corpus mode requires --upstream-query-dir")
    manifest = _load_json(manifest_path)
    dataset_format = str(manifest.get("dataset_format", "parquet"))
    return load_upstream_query_definitions(upstream_query_dir, dataset_format=dataset_format)


def _build_corpus_source(
    manifest_path: Path,
    corpus_mode: str,
    upstream_query_dir: Path | None = None,
) -> tuple[dict[str, Any], str | None]:
    manifest = _load_json(manifest_path)
    source = manifest.get("source")
    if not isinstance(source, dict):
        source = {}
    corpus_source = dict(source)
    if corpus_mode == "seed":
        corpus_source["manifest"] = str(manifest_path)
    elif upstream_query_dir is not None:
        corpus_source["query_dir"] = str(upstream_query_dir)
    return corpus_source, (
        None if corpus_source.get("reference_commit") is None else str(corpus_source["reference_commit"])
    )


def _classify_category(category: str | None) -> BenchmarkBucket | None:
    if category == "compatibility_gap":
        return BenchmarkBucket.COMPATIBILITY_GAP
    if category == "runtime_error":
        return BenchmarkBucket.RUNTIME_GAP
    if category == "protocol_error":
        return BenchmarkBucket.CONVERTER_GAP
    if category == "frontend_gap":
        return BenchmarkBucket.FRONTEND_GAP
    if category == "timeout":
        return BenchmarkBucket.TIMEOUT
    return None


def _matches_frontend_gap_rule(parsed: dict[str, Any]) -> bool:
    """Keep frontend_gap stable until Stage 02 emits it directly."""

    if parsed.get("planner") != "datafusion-substrait":
        return False
    if parsed.get("category") is not None:
        return False
    message = parsed.get("message")
    return isinstance(message, str) and message.startswith(_FRONTEND_GAP_MESSAGE_PREFIX)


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

    message = str(parsed.get("message", ""))

    if _matches_frontend_gap_rule(parsed):
        return BenchmarkBucket.FRONTEND_GAP

    if (
        "Failed to parse Substrait plan returned by helper" in message
        or "Helper response must be a JSON object" in message
        or "Helper response is missing required field" in message
    ):
        return BenchmarkBucket.CONVERTER_GAP

    return BenchmarkBucket.CONVERTER_GAP


def _serialize_result_row(result: BenchmarkResult) -> dict[str, Any]:
    row = {
        "query_id": result.query_id,
        "name": result.name,
        "sql_file": result.sql_file,
        "bucket": result.bucket.value,
        "status": result.status,
        "category": result.category,
        "planner": result.planner,
        "exit_code": result.exit_code,
        "duration_ms": result.duration_ms,
        "dataset": result.dataset,
        "rewritten_sql": result.rewritten_sql,
        "diagnostics": result.diagnostics,
        "message": result.message,
    }
    return {field: row[field] for field in LEDGER_RESULT_FIELDS}


def render_query(query: QueryDefinition) -> str:
    """Rewrite ClickBench setup into one-shot SQL consumable by bolt-cli."""

    query_sql = _strip_clickbench_directives(query.sql)
    if not query.requires_hits_view:
        return query_sql
    return f"{HITS_VIEW_SQL}{query_sql}"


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


def run_query(
    cli_path: Path,
    dataset_path: Path,
    query: QueryDefinition,
    *,
    timeout_seconds: float | None = None,
) -> BenchmarkResult:
    """Execute one ClickBench query through bolt-cli and collect a ledger row."""

    command = build_command(cli_path, dataset_path, query)
    started = time.perf_counter()
    try:
        completed = subprocess.run(
            command,
            capture_output=True,
            text=True,
            check=False,
            timeout=timeout_seconds,
        )
    except subprocess.TimeoutExpired:
        duration_ms = (time.perf_counter() - started) * 1000.0
        timeout_label = (
            f"{timeout_seconds:.3f}s" if timeout_seconds is not None else "configured timeout"
        )
        return BenchmarkResult(
            query_id=query.query_id,
            name=query.name,
            sql_file=query.sql_file.name,
            bucket=BenchmarkBucket.TIMEOUT,
            status="error",
            category="timeout",
            planner="bolt-cli",
            exit_code=124,
            duration_ms=round(duration_ms, 3),
            dataset=str(dataset_path),
            rewritten_sql=render_query(query),
            diagnostics=[],
            message=f"query timed out after {timeout_label}",
        )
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


def build_summary(results: list[BenchmarkResult]) -> dict[str, Any]:
    """Build stable aggregate indexes for ClickBench burn-down tracking."""

    bucket_query_ids: dict[str, list[int]] = {}
    diagnostic_code_query_ids: dict[str, set[int]] = {}
    aggregate_front_query_ids: set[int] = set()
    query_buckets: dict[str, str] = {}
    runtime_filter_fronts: dict[str, set[int]] = {}

    for result in results:
        bucket = result.bucket.value
        bucket_query_ids.setdefault(bucket, []).append(result.query_id)
        query_buckets[str(result.query_id)] = bucket

        seen_codes: set[str] = set()
        for diagnostic in result.diagnostics:
            code = diagnostic.get("code")
            if not isinstance(code, str) or not code:
                continue
            seen_codes.add(code)

        for code in seen_codes:
            diagnostic_code_query_ids.setdefault(code, set()).add(result.query_id)
            if (
                result.bucket == BenchmarkBucket.COMPATIBILITY_GAP
                and code == "unsupported_rel.aggregate"
            ):
                aggregate_front_query_ids.add(result.query_id)

        if result.bucket == BenchmarkBucket.RUNTIME_GAP:
            match = re.search(r"filter name '([^']+)'", result.message)
            if match is not None:
                filter_name = match.group(1).lower()
                if filter_name in {"equal", "not_equal", "like"}:
                    runtime_filter_fronts.setdefault(filter_name, set()).add(result.query_id)

    sorted_bucket_query_ids = {
        bucket: sorted(query_ids)
        for bucket, query_ids in sorted(bucket_query_ids.items())
    }
    sorted_diagnostic_code_query_ids = {
        code: sorted(query_ids)
        for code, query_ids in sorted(diagnostic_code_query_ids.items())
    }
    repair_priority: list[dict[str, Any]] = []
    if aggregate_front_query_ids:
        repair_priority.append(
            {
                "bucket": BenchmarkBucket.COMPATIBILITY_GAP.value,
                "diagnostic_codes": ["unsupported_rel.aggregate"],
                "front": "aggregate",
                "label": "aggregate-driven compatibility_gap",
                "query_count": len(aggregate_front_query_ids),
                "query_ids": sorted(aggregate_front_query_ids),
                "rank": 1,
            }
        )
    if runtime_filter_fronts:
        runtime_query_ids = sorted(
            {
                query_id
                for query_ids in runtime_filter_fronts.values()
                for query_id in query_ids
            }
        )
        repair_priority.append(
            {
                "bucket": BenchmarkBucket.RUNTIME_GAP.value,
                "filter_names": {
                    filter_name: sorted(query_ids)
                    for filter_name, query_ids in sorted(runtime_filter_fronts.items())
                },
                "front": "filter",
                "label": "equal / not_equal / like driven runtime_gap",
                "query_count": len(runtime_query_ids),
                "query_ids": runtime_query_ids,
                "rank": len(repair_priority) + 1,
            }
        )

    return {
        "bucket_counts": {
            bucket: len(query_ids)
            for bucket, query_ids in sorted_bucket_query_ids.items()
        },
        "bucket_query_ids": sorted_bucket_query_ids,
        "diagnostic_code_counts": {
            code: len(query_ids)
            for code, query_ids in sorted_diagnostic_code_query_ids.items()
        },
        "diagnostic_code_query_ids": sorted_diagnostic_code_query_ids,
        "repair_priority": repair_priority,
        "query_buckets": {
            query_id: query_buckets[query_id]
            for query_id in sorted(query_buckets, key=int)
        },
    }


def build_ledger_payload(
    results: list[BenchmarkResult],
    *,
    corpus_mode: str,
    corpus_source: dict[str, Any],
    reference_commit: str | None,
    dataset_path: Path,
    bolt_cli: Path,
    generated_at: str | None = None,
) -> dict[str, Any]:
    """Build the machine-readable ClickBench ledger payload."""

    payload = {
        "bolt_cli": str(bolt_cli),
        "corpus_mode": corpus_mode,
        "corpus_source": corpus_source,
        "dataset": str(dataset_path),
        "generated_at": (
            generated_at
            if generated_at is not None
            else datetime.now(timezone.utc).replace(microsecond=0).isoformat().replace("+00:00", "Z")
        ),
        "query_count": len(results),
        "reference_commit": reference_commit,
        "summary": build_summary(results),
        "results": [_serialize_result_row(result) for result in results],
    }
    return {field: payload[field] for field in LEDGER_TOP_LEVEL_FIELDS}


def write_ledger(
    output_path: Path,
    results: list[BenchmarkResult],
    *,
    corpus_mode: str,
    corpus_source: dict[str, Any],
    reference_commit: str | None,
    dataset_path: Path,
    bolt_cli: Path,
    generated_at: str | None = None,
) -> None:
    """Write the machine-readable ClickBench ledger."""

    payload = build_ledger_payload(
        results,
        corpus_mode=corpus_mode,
        corpus_source=corpus_source,
        reference_commit=reference_commit,
        dataset_path=dataset_path,
        bolt_cli=bolt_cli,
        generated_at=generated_at,
    )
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
    parser.add_argument(
        "--corpus-mode",
        choices=("seed", "full"),
        default="seed",
        help="Select the repo-local seed corpus or scan the full upstream query directory.",
    )
    parser.add_argument(
        "--upstream-query-dir",
        type=Path,
        help="Path to the upstream ClickBench query directory when --corpus-mode=full.",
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
    run_parser.add_argument(
        "--timeout-seconds",
        type=float,
        help="Optional per-query timeout for bolt-cli execution.",
    )
    selection = run_parser.add_mutually_exclusive_group(required=True)
    selection.add_argument("--query-id", type=int, help="Single query id from the manifest.")
    selection.add_argument("--all", action="store_true", help="Run all queries in the manifest.")
    run_parser.add_argument("--output", type=Path, help="Optional path for the JSON ledger artifact.")

    return parser


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)

    if args.command == "list":
        queries = load_corpus(args.manifest, args.corpus_mode, args.upstream_query_dir)
        print(_format_query_listing(queries))
        return 0

    if args.command == "classify":
        queries = load_corpus(args.manifest, args.corpus_mode, args.upstream_query_dir)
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
                    "corpus_mode": args.corpus_mode,
                    "query_count": len(queries),
                    "manifest": str(args.manifest),
                },
                sort_keys=True,
            )
        )
        return 0

    queries = load_corpus(args.manifest, args.corpus_mode, args.upstream_query_dir)
    selected_queries = _select_queries(queries, args.query_id, args.all)
    results = [
        run_query(
            args.bolt_cli,
            args.dataset,
            query,
            timeout_seconds=args.timeout_seconds,
        )
        for query in selected_queries
    ]
    corpus_source, reference_commit = _build_corpus_source(
        args.manifest,
        args.corpus_mode,
        args.upstream_query_dir,
    )
    payload = build_ledger_payload(
        results,
        corpus_mode=args.corpus_mode,
        corpus_source=corpus_source,
        reference_commit=reference_commit,
        dataset_path=args.dataset,
        bolt_cli=args.bolt_cli,
    )
    if args.output is not None:
        write_ledger(
            args.output,
            results,
            corpus_mode=args.corpus_mode,
            corpus_source=corpus_source,
            reference_commit=reference_commit,
            dataset_path=args.dataset,
            bolt_cli=args.bolt_cli,
        )
    print(json.dumps(payload, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
