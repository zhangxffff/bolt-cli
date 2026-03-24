from __future__ import annotations

from pathlib import Path
import unittest

from benchmarks.clickbench.clickbench import (
    BenchmarkBucket,
    classify_bolt_output,
    load_query_definitions,
)


class ClickBenchHarnessTest(unittest.TestCase):
    def setUp(self) -> None:
        self.repo_root = Path(__file__).resolve().parents[3]
        self.manifest_path = (
            self.repo_root / "benchmarks" / "clickbench" / "queries" / "manifest.json"
        )

    def test_loads_seed_query_slice(self) -> None:
        queries = load_query_definitions(self.manifest_path)

        self.assertEqual([0, 1, 2], [query.query_id for query in queries])
        self.assertEqual("count_all_hits", queries[0].name)
        self.assertIn("SELECT COUNT(*) FROM hits;", queries[0].sql)
        self.assertIn("Provenance: copied from apache/datafusion", queries[0].sql)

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

