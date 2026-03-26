from __future__ import annotations

import json
from pathlib import Path
import stat
import tempfile
import unittest

from benchmarks.clickbench.clickbench import (
    BenchmarkBucket,
    BenchmarkResult,
    QueryDefinition,
    build_ledger_payload,
    build_command,
    classify_bolt_output,
    load_corpus,
    load_query_definitions,
    load_upstream_query_definitions,
    render_query,
    run_query,
    write_ledger,
)


class ClickBenchHarnessTest(unittest.TestCase):
    def setUp(self) -> None:
        self.repo_root = Path(__file__).resolve().parents[3]
        self.manifest_path = (
            self.repo_root / "benchmarks" / "clickbench" / "queries" / "manifest.json"
        )
        self.upstream_query_dir = Path(
            "/home/zhangxffff/Workspace/datafusion/benchmarks/queries/clickbench/queries"
        )
        self.dataset_path = Path("/tmp/hits.parquet")
        self.cli_path = Path("/tmp/bolt-cli")

    def test_loads_seed_query_slice(self) -> None:
        queries = load_query_definitions(self.manifest_path)

        self.assertEqual([0, 19, 2], [query.query_id for query in queries])
        self.assertEqual("count_all_hits", queries[0].name)
        self.assertEqual("point_lookup_user", queries[1].name)
        self.assertIn('SELECT "UserID" FROM hits WHERE "UserID" = 435090932899640449;', queries[1].sql)
        self.assertTrue(queries[0].requires_hits_view)
        self.assertEqual("hits_raw", queries[0].dataset_alias)
        self.assertEqual(BenchmarkBucket.COMPATIBILITY_GAP, queries[0].expected_bucket)
        self.assertEqual(BenchmarkBucket.RUNTIME_GAP, queries[1].expected_bucket)
        self.assertEqual("parquet", queries[0].dataset_format)

    def test_load_corpus_defaults_to_seed_manifest(self) -> None:
        queries = load_corpus(self.manifest_path, corpus_mode="seed")

        self.assertEqual([0, 19, 2], [query.query_id for query in queries])

    def test_full_corpus_requires_upstream_query_dir(self) -> None:
        with self.assertRaisesRegex(ValueError, "requires --upstream-query-dir"):
            load_corpus(self.manifest_path, corpus_mode="full")

    def test_scans_full_upstream_query_directory(self) -> None:
        queries = load_upstream_query_definitions(
            self.upstream_query_dir,
            dataset_format="parquet",
        )

        self.assertEqual(43, len(queries))
        self.assertEqual(list(range(43)), [query.query_id for query in queries])
        self.assertEqual("q0", queries[0].name)
        self.assertEqual("q42.sql", queries[-1].sql_file.name)
        self.assertTrue(queries[0].requires_hits_view)
        self.assertEqual("hits_raw", queries[0].dataset_alias)
        self.assertEqual(BenchmarkBucket.RUNTIME_GAP, queries[0].expected_bucket)
        self.assertEqual("parquet", queries[0].dataset_format)
        self.assertEqual("SELECT COUNT(*) FROM hits;", queries[0].sql)

    def test_renders_hits_view_prelude_for_seed_queries(self) -> None:
        query = QueryDefinition(
            query_id=0,
            name="count_all_hits",
            sql_file=Path("q0.sql"),
            sql="SELECT COUNT(*) FROM hits;",
            provenance="test",
            requires_hits_view=True,
            dataset_alias="hits_raw",
            expected_bucket=BenchmarkBucket.COMPATIBILITY_GAP,
            dataset_format="parquet",
            notes="seed",
        )

        rendered = render_query(query)

        self.assertIn("WITH hits AS", rendered)
        self.assertIn('FROM hits_raw', rendered)
        self.assertIn('CAST(CAST("EventDate" AS INTEGER) AS DATE)', rendered)
        self.assertTrue(rendered.rstrip().endswith("SELECT COUNT(*) FROM hits;"))

    def test_builds_bolt_cli_command_for_rewritten_query(self) -> None:
        query = QueryDefinition(
            query_id=19,
            name="point_lookup_user",
            sql_file=Path("q19.sql"),
            sql='SELECT "UserID" FROM hits WHERE "UserID" = 435090932899640449;',
            provenance="test",
            requires_hits_view=True,
            dataset_alias="hits_raw",
            expected_bucket=BenchmarkBucket.RUNTIME_GAP,
            dataset_format="parquet",
            notes="seed",
        )

        command = build_command(self.cli_path, self.dataset_path, query)

        self.assertEqual(str(self.cli_path), command[0])
        self.assertEqual(
            [
                "--format",
                "json",
                "--table",
                f"hits_raw={self.dataset_path}",
            ],
            command[1:5],
        )
        self.assertIn("WITH hits AS", command[-1])
        self.assertIn('SELECT "UserID" FROM hits WHERE "UserID" = 435090932899640449;', command[-1])

    def test_builds_bolt_cli_command_for_full_query_without_upstream_directives(self) -> None:
        query = QueryDefinition(
            query_id=0,
            name="q0",
            sql_file=Path("q0.sql"),
            sql='-- set datafusion.execution.parquet.binary_as_string = true\nSELECT COUNT(*) FROM hits;',
            provenance="upstream",
            requires_hits_view=True,
            dataset_alias="hits_raw",
            expected_bucket=BenchmarkBucket.RUNTIME_GAP,
            dataset_format="parquet",
            notes="full",
        )

        command = build_command(self.cli_path, self.dataset_path, query)

        self.assertEqual(str(self.cli_path), command[0])
        self.assertIn("WITH hits AS", command[-1])
        self.assertIn("SELECT COUNT(*) FROM hits;", command[-1])
        self.assertNotIn("binary_as_string", command[-1])

    def test_writes_machine_readable_ledger(self) -> None:
        results = [
            BenchmarkResult(
                query_id=0,
                name="count_all_hits",
                sql_file="q0.sql",
                bucket=BenchmarkBucket.COMPATIBILITY_GAP,
                status="error",
                category="compatibility_gap",
                planner="datafusion-substrait",
                exit_code=1,
                duration_ms=12.5,
                dataset=str(self.dataset_path),
                rewritten_sql="WITH hits AS (...) SELECT COUNT(*) FROM hits;",
                diagnostics=[{"code": "unsupported_rel.aggregate"}],
                message="aggregate not supported",
            ),
            BenchmarkResult(
                query_id=2,
                name="aggregate_hits",
                sql_file="q2.sql",
                bucket=BenchmarkBucket.COMPATIBILITY_GAP,
                status="error",
                category="compatibility_gap",
                planner="datafusion-substrait",
                exit_code=1,
                duration_ms=11.0,
                dataset=str(self.dataset_path),
                rewritten_sql="WITH hits AS (...) SELECT COUNT(*) FROM hits GROUP BY 1;",
                diagnostics=[
                    {"code": "unsupported_rel.aggregate"},
                    {"code": "unsupported_rel.aggregate"},
                    {"code": "unsupported_expr.scalar_function"},
                ],
                message="aggregate grouped plan not supported",
            ),
            BenchmarkResult(
                query_id=19,
                name="point_lookup_user",
                sql_file="q19.sql",
                bucket=BenchmarkBucket.RUNTIME_GAP,
                status="error",
                category="runtime_error",
                planner="datafusion-substrait",
                exit_code=1,
                duration_ms=9.25,
                dataset=str(self.dataset_path),
                rewritten_sql='WITH hits AS (...) SELECT "UserID" FROM hits WHERE "UserID" = 1;',
                diagnostics=[],
                message="filter runtime failure",
            ),
        ]

        payload = build_ledger_payload(
            results,
            corpus_mode="full",
            corpus_source={
                "repository": "https://github.com/apache/datafusion",
                "query_dir": str(self.upstream_query_dir),
            },
            reference_commit="52.2.0",
            dataset_path=self.dataset_path,
            bolt_cli=self.cli_path,
            generated_at="2026-03-24T00:00:00Z",
        )

        self.assertEqual(
            {
                "bucket_counts": {
                    "compatibility_gap": 2,
                    "runtime_gap": 1,
                },
                "bucket_query_ids": {
                    "compatibility_gap": [0, 2],
                    "runtime_gap": [19],
                },
                "diagnostic_code_counts": {
                    "unsupported_expr.scalar_function": 1,
                    "unsupported_rel.aggregate": 2,
                },
                "diagnostic_code_query_ids": {
                    "unsupported_expr.scalar_function": [2],
                    "unsupported_rel.aggregate": [0, 2],
                },
                "repair_priority": [
                    {
                        "bucket": "compatibility_gap",
                        "diagnostic_codes": ["unsupported_rel.aggregate"],
                        "front": "aggregate",
                        "label": "aggregate-driven compatibility_gap",
                        "query_count": 2,
                        "query_ids": [0, 2],
                        "rank": 1,
                    },
                ],
                "query_buckets": {
                    "0": "compatibility_gap",
                    "2": "compatibility_gap",
                    "19": "runtime_gap",
                },
            },
            payload["summary"],
        )
        self.assertEqual(3, payload["query_count"])
        self.assertEqual("full", payload["corpus_mode"])
        self.assertEqual("52.2.0", payload["reference_commit"])
        self.assertEqual(str(self.dataset_path), payload["dataset"])
        self.assertEqual(str(self.cli_path), payload["bolt_cli"])
        self.assertEqual("2026-03-24T00:00:00Z", payload["generated_at"])
        self.assertEqual("compatibility_gap", payload["results"][0]["bucket"])
        self.assertEqual(
            [
                {"code": "unsupported_rel.aggregate"},
                {"code": "unsupported_rel.aggregate"},
                {"code": "unsupported_expr.scalar_function"},
            ],
            payload["results"][1]["diagnostics"],
        )
        self.assertEqual("unsupported_rel.aggregate", payload["results"][0]["diagnostics"][0]["code"])

    def test_freezes_machine_readable_ledger_contract_fields(self) -> None:
        results = [
            BenchmarkResult(
                query_id=19,
                name="point_lookup_user",
                sql_file="q19.sql",
                bucket=BenchmarkBucket.RUNTIME_GAP,
                status="error",
                category="runtime_error",
                planner="datafusion-substrait",
                exit_code=1,
                duration_ms=9.25,
                dataset=str(self.dataset_path),
                rewritten_sql='WITH hits AS (...) SELECT "UserID" FROM hits WHERE "UserID" = 1;',
                diagnostics=[],
                message="filter runtime failure",
            )
        ]

        payload = build_ledger_payload(
            results,
            corpus_mode="full",
            corpus_source={
                "repository": "https://github.com/apache/datafusion",
                "query_dir": str(self.upstream_query_dir),
            },
            reference_commit="52.2.0",
            dataset_path=self.dataset_path,
            bolt_cli=self.cli_path,
            generated_at="2026-03-24T00:00:00Z",
        )

        self.assertEqual(
            [
                "bolt_cli",
                "corpus_mode",
                "corpus_source",
                "dataset",
                "generated_at",
                "query_count",
                "reference_commit",
                "summary",
                "results",
            ],
            list(payload.keys()),
        )
        self.assertEqual(
            [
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
            ],
            list(payload["results"][0].keys()),
        )

    def test_builds_repair_priority_runtime_fronts_from_full_ledger(self) -> None:
        results = [
            BenchmarkResult(
                query_id=0,
                name="count_all_hits",
                sql_file="q0.sql",
                bucket=BenchmarkBucket.COMPATIBILITY_GAP,
                status="error",
                category="compatibility_gap",
                planner="datafusion-substrait",
                exit_code=1,
                duration_ms=12.5,
                dataset=str(self.dataset_path),
                rewritten_sql="WITH hits AS (...) SELECT COUNT(*) FROM hits;",
                diagnostics=[{"code": "unsupported_rel.aggregate"}],
                message="aggregate not supported",
            ),
            BenchmarkResult(
                query_id=19,
                name="point_lookup_user",
                sql_file="q19.sql",
                bucket=BenchmarkBucket.RUNTIME_GAP,
                status="error",
                category="runtime_error",
                planner="datafusion-substrait",
                exit_code=1,
                duration_ms=9.25,
                dataset=str(self.dataset_path),
                rewritten_sql='WITH hits AS (...) SELECT "UserID" FROM hits WHERE "UserID" = 1;',
                diagnostics=[],
                message="Reason: Substrait conversion not supported for filter name 'equal'",
            ),
            BenchmarkResult(
                query_id=23,
                name="search_phrase",
                sql_file="q23.sql",
                bucket=BenchmarkBucket.RUNTIME_GAP,
                status="error",
                category="runtime_error",
                planner="datafusion-substrait",
                exit_code=1,
                duration_ms=9.75,
                dataset=str(self.dataset_path),
                rewritten_sql='WITH hits AS (...) SELECT * FROM hits WHERE "SearchPhrase" LIKE \'%foo%\';',
                diagnostics=[],
                message="Reason: Substrait conversion not supported for filter name 'like'",
            ),
            BenchmarkResult(
                query_id=24,
                name="non_mobile_hits",
                sql_file="q24.sql",
                bucket=BenchmarkBucket.RUNTIME_GAP,
                status="error",
                category="runtime_error",
                planner="datafusion-substrait",
                exit_code=1,
                duration_ms=10.1,
                dataset=str(self.dataset_path),
                rewritten_sql='WITH hits AS (...) SELECT * FROM hits WHERE "MobilePhoneModel" <> \'\';',
                diagnostics=[],
                message="Reason: Substrait conversion not supported for filter name 'not_equal'",
            ),
        ]

        payload = build_ledger_payload(
            results,
            corpus_mode="full",
            corpus_source={
                "repository": "https://github.com/apache/datafusion",
                "query_dir": str(self.upstream_query_dir),
            },
            reference_commit="52.2.0",
            dataset_path=self.dataset_path,
            bolt_cli=self.cli_path,
            generated_at="2026-03-24T00:00:00Z",
        )

        self.assertEqual(
            [
                {
                    "bucket": "compatibility_gap",
                    "diagnostic_codes": ["unsupported_rel.aggregate"],
                    "front": "aggregate",
                    "label": "aggregate-driven compatibility_gap",
                    "query_count": 1,
                    "query_ids": [0],
                    "rank": 1,
                },
                {
                    "bucket": "runtime_gap",
                    "filter_names": {
                        "equal": [19],
                        "like": [23],
                        "not_equal": [24],
                    },
                    "front": "filter",
                    "label": "equal / not_equal / like driven runtime_gap",
                    "query_count": 3,
                    "query_ids": [19, 23, 24],
                    "rank": 2,
                },
            ],
            payload["summary"]["repair_priority"],
        )

    def test_write_ledger_persists_top_level_run_metadata(self) -> None:
        results = [
            BenchmarkResult(
                query_id=2,
                name="aggregate_hits",
                sql_file="q2.sql",
                bucket=BenchmarkBucket.COMPATIBILITY_GAP,
                status="error",
                category="compatibility_gap",
                planner="datafusion-substrait",
                exit_code=1,
                duration_ms=8.5,
                dataset=str(self.dataset_path),
                rewritten_sql="WITH hits AS (...) SELECT COUNT(*) FROM hits;",
                diagnostics=[],
                message="aggregate not supported",
            )
        ]

        with tempfile.TemporaryDirectory() as temp_dir:
            output_path = Path(temp_dir) / "clickbench-ledger.json"

            write_ledger(
                output_path,
                results,
                corpus_mode="seed",
                corpus_source={"manifest": str(self.manifest_path)},
                reference_commit="52.2.0",
                dataset_path=self.dataset_path,
                bolt_cli=self.cli_path,
                generated_at="2026-03-24T00:00:00Z",
            )
            payload = json.loads(output_path.read_text(encoding="utf-8"))

        self.assertEqual("seed", payload["corpus_mode"])
        self.assertEqual(str(self.dataset_path), payload["dataset"])
        self.assertEqual(str(self.cli_path), payload["bolt_cli"])
        self.assertEqual("2026-03-24T00:00:00Z", payload["generated_at"])
        self.assertEqual(
            {
                "bucket_counts": {
                    "compatibility_gap": 1,
                },
                "bucket_query_ids": {
                    "compatibility_gap": [2],
                },
                "diagnostic_code_counts": {},
                "diagnostic_code_query_ids": {},
                "repair_priority": [],
                "query_buckets": {
                    "2": "compatibility_gap",
                },
            },
            payload["summary"],
        )

    def test_classifies_current_json_contract_buckets(self) -> None:
        self.assertEqual(
            BenchmarkBucket.PASS,
            classify_bolt_output('{"status":"ok","planner":"datafusion-substrait"}'),
        )
        self.assertEqual(
            BenchmarkBucket.COMPATIBILITY_GAP,
            classify_bolt_output(
                '{"status":"error","category":"compatibility_gap","planner":"datafusion-substrait"}'
            ),
        )
        self.assertEqual(
            BenchmarkBucket.CONVERTER_GAP,
            classify_bolt_output(
                '{"status":"error","category":"protocol_error","planner":"bolt-cli"}'
            ),
        )
        self.assertEqual(
            BenchmarkBucket.RUNTIME_GAP,
            classify_bolt_output(
                '{"status":"error","category":"runtime_error","planner":"datafusion-substrait"}'
            ),
        )
        self.assertEqual(
            BenchmarkBucket.FRONTEND_GAP,
            classify_bolt_output(
                '{"status":"error","planner":"datafusion-substrait","message":"failed to plan SQL \'SELECT 1\'"}'
            ),
        )
        self.assertEqual(
            BenchmarkBucket.CONVERTER_GAP,
            classify_bolt_output(
                '{"status":"error","planner":"datafusion-substrait","message":"helper returned an uncategorized planner failure"}'
            ),
        )
        self.assertEqual(
            BenchmarkBucket.TIMEOUT,
            classify_bolt_output(
                '{"status":"error","category":"timeout","planner":"bolt-cli","message":"query timed out after 20.0s"}'
            ),
        )

    def test_run_query_marks_timeout_bucket(self) -> None:
        query = QueryDefinition(
            query_id=23,
            name="q23",
            sql_file=Path("q23.sql"),
            sql='SELECT * FROM hits WHERE "URL" LIKE \'%google%\';',
            provenance="test",
            requires_hits_view=True,
            dataset_alias="hits_raw",
            expected_bucket=BenchmarkBucket.RUNTIME_GAP,
            dataset_format="parquet",
            notes="timeout",
        )

        with tempfile.TemporaryDirectory() as temp_dir:
            cli_path = Path(temp_dir) / "slow-bolt-cli"
            cli_path.write_text(
                "#!/usr/bin/env python3\n"
                "import time\n"
                "time.sleep(1)\n",
                encoding="utf-8",
            )
            cli_path.chmod(cli_path.stat().st_mode | stat.S_IXUSR)

            result = run_query(
                cli_path,
                self.dataset_path,
                query,
                timeout_seconds=0.05,
            )

        self.assertEqual(BenchmarkBucket.TIMEOUT, result.bucket)
        self.assertEqual("timeout", result.category)
        self.assertEqual(124, result.exit_code)
        self.assertIn("timed out", result.message)


if __name__ == "__main__":
    unittest.main()
