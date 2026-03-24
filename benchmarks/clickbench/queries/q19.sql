-- ClickBench Stage 03 seed slice.
-- Provenance: copied from apache/datafusion benchmarks/queries/clickbench/queries/q19.sql.
-- Original benchmark note: must set datafusion.execution.parquet.binary_as_string = true for hits_partitioned datasets.
-- set datafusion.execution.parquet.binary_as_string = true

SELECT "UserID" FROM hits WHERE "UserID" = 435090932899640449;
