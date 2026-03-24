-- ClickBench Stage 03 seed slice.
-- Provenance: copied from apache/datafusion benchmarks/queries/clickbench/queries/q2.sql.
-- Original benchmark note: must set datafusion.execution.parquet.binary_as_string = true for hits_partitioned datasets.
-- set datafusion.execution.parquet.binary_as_string = true

SELECT SUM("AdvEngineID"), COUNT(*), AVG("ResolutionWidth") FROM hits;

