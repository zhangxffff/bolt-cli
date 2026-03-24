from __future__ import annotations

import json
from pathlib import Path
import unittest

from benchmarks.clickbench.clickbench import (
    BenchmarkBucket,
    BenchmarkResult,
    QueryDefinition,
    build_command,
    classify_bolt_output,
    load_query_definitions,
    render_query,
    write_ledger,
)


class ClickBenchHarnessTest(unittest.TestCase):
    def setUp(self) -> None:
        self.repo_root = Path(__file__).resolve().parents[3]
        self.manifest_path = (
            self.repo_root / "benchmarks" / "clickbench" / "queries" / "manifest.json"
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

    def test_writes_machine_readable_ledger(self) -> None:
        output_path = Path("/tmp/clickbench-ledger-test.json")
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
            )
        ]

        write_ledger(output_path, results)
        payload = json.loads(output_path.read_text(encoding="utf-8"))

        self.assertEqual(1, payload["query_count"])
        self.assertEqual("compatibility_gap", payload["results"][0]["bucket"])
        self.assertEqual("unsupported_rel.aggregate", payload["results"][0]["diagnostics"][0]["code"])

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


if __name__ == "__main__":
    unittest.main()
