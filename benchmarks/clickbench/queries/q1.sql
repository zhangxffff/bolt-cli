-- ClickBench Stage 03 seed slice.
-- Provenance: copied from apache/datafusion benchmarks/queries/clickbench/queries/q1.sql.
-- Original benchmark note: must set datafusion.execution.parquet.binary_as_string = true for hits_partitioned datasets.
-- set datafusion.execution.parquet.binary_as_string = true

SELECT COUNT(*) FROM hits WHERE "AdvEngineID" <> 0;

