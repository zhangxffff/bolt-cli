use std::path::Path;
use std::sync::Arc;

use base64::engine::general_purpose::STANDARD;
use base64::Engine;
use datafusion::execution::SessionStateBuilder;
use datafusion::functions::datetime::date_part;
use datafusion::logical_expr::expr::ScalarFunction;
use datafusion::logical_expr::planner::{ExprPlanner, PlannerResult};
use datafusion::logical_expr::Expr;
use datafusion::prelude::{ParquetReadOptions, SessionConfig, SessionContext};
use datafusion_substrait::logical_plan::producer::to_substrait_plan;
use prost::Message;
use serde::{Deserialize, Serialize};

#[derive(Debug, Deserialize, Serialize)]
pub struct TableBinding {
    pub name: String,
    pub path: String,
}

#[derive(Debug, Deserialize, Serialize)]
pub struct HelperRequest {
    pub version: u32,
    pub sql: String,
    pub dump_substrait: bool,
    pub tables: Vec<TableBinding>,
}

#[derive(Debug, Serialize)]
pub struct HelperResponse<'a> {
    pub status: &'a str,
    pub planner: &'a str,
    pub message: &'a str,
    pub request: &'a HelperRequest,
    pub logical_plan: String,
    pub substrait_plan_base64: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub substrait_plan_json: Option<serde_json::Value>,
}

#[derive(Debug, Default)]
struct SparkHelperPlanner;

impl ExprPlanner for SparkHelperPlanner {
    fn plan_extract(&self, args: Vec<Expr>) -> datafusion::error::Result<PlannerResult<Vec<Expr>>> {
        Ok(PlannerResult::Planned(Expr::ScalarFunction(
            ScalarFunction::new_udf(date_part(), args),
        )))
    }
}

fn detect_table_format(path: &str) -> Result<&str, String> {
    Path::new(path)
        .extension()
        .and_then(|extension| extension.to_str())
        .map(|extension| extension.to_ascii_lowercase())
        .ok_or_else(|| {
            format!(
                "Unsupported table format for '{}'. Expected a file extension like .parquet.",
                path
            )
        })
        .and_then(|extension| match extension.as_str() {
            "parquet" => Ok("parquet"),
            "orc" => Err(format!(
                "Unsupported table format for '{}': ORC is not available in the current Stage 02 DataFusion planner path.",
                path
            )),
            _ => Err(format!(
                "Unsupported table format for '{}'. Expected parquet in the current Stage 02 DataFusion planner path.",
                path
            )),
        })
}

async fn register_tables(ctx: &SessionContext, request: &HelperRequest) -> Result<(), String> {
    for table in &request.tables {
        match detect_table_format(&table.path)? {
            "parquet" => ctx
                .register_parquet(&table.name, &table.path, ParquetReadOptions::default())
                .await
                .map_err(|error| {
                    format!(
                        "Failed to register table '{}' from '{}': {error}",
                        table.name, table.path
                    )
                })?,
            _ => unreachable!("detect_table_format only returns known formats"),
        }
    }

    Ok(())
}

fn make_session_context() -> Result<SessionContext, String> {
    let mut config = SessionConfig::new();
    config.options_mut().execution.parquet.binary_as_string = true;

    let mut state_builder = SessionStateBuilder::new()
        .with_config(config)
        .with_default_features();
    state_builder
        .expr_planners()
        .get_or_insert_with(Vec::new)
        .insert(0, Arc::new(SparkHelperPlanner));

    let mut ctx = SessionContext::new_with_state(state_builder.build());
    datafusion_spark::register_all(&mut ctx)
        .map_err(|error| format!("failed to register spark functions: {error}"))?;
    Ok(ctx)
}

pub async fn handle_request_json(input: &str) -> Result<String, String> {
    let request: HelperRequest =
        serde_json::from_str(input).map_err(|error| format!("invalid request json: {error}"))?;

    let ctx = make_session_context()?;
    register_tables(&ctx, &request).await?;

    let dataframe = ctx
        .sql(&request.sql)
        .await
        .map_err(|error| format!("failed to plan SQL '{}': {error}", request.sql))?;
    let logical_plan = dataframe
        .into_optimized_plan()
        .map_err(|error| format!("failed to optimize SQL '{}': {error}", request.sql))?;
    let logical_plan_text = format!("{logical_plan}");

    let substrait_plan = to_substrait_plan(&logical_plan, &ctx.state()).map_err(|error| {
        format!(
            "failed to convert SQL '{}' to Substrait: {error}",
            request.sql
        )
    })?;
    let substrait_plan_base64 = STANDARD.encode(substrait_plan.as_ref().encode_to_vec());
    let substrait_plan_json = if request.dump_substrait {
        Some(
            serde_json::to_value(substrait_plan.as_ref())
                .map_err(|error| format!("failed to serialize Substrait JSON: {error}"))?,
        )
    } else {
        None
    };

    serde_json::to_string(&HelperResponse {
        status: "ok",
        planner: "datafusion-substrait",
        message: "bolt_datafusion_frontend stage02 planner result",
        request: &request,
        logical_plan: logical_plan_text,
        substrait_plan_base64,
        substrait_plan_json,
    })
    .map_err(|error| format!("failed to serialize helper response: {error}"))
}

#[cfg(test)]
mod tests {
    use std::sync::Arc;

    use datafusion::arrow::array::Int32Array;
    use datafusion::arrow::datatypes::{DataType, Field, Schema};
    use datafusion::arrow::record_batch::RecordBatch;
    use datafusion::dataframe::DataFrameWriteOptions;
    use datafusion::prelude::SessionContext;
    use serde_json::Value;
    use tempfile::TempDir;

    use super::{handle_request_json, make_session_context};

    async fn make_test_parquet() -> (TempDir, String) {
        let temp_dir = TempDir::new().expect("temp dir should be created");
        let path = temp_dir.path().join("data.parquet");
        let schema = Arc::new(Schema::new(vec![Field::new(
            "value",
            DataType::Int32,
            true,
        )]));
        let batch = RecordBatch::try_new(schema, vec![Arc::new(Int32Array::from(vec![1, 2, 3]))])
            .expect("record batch should be built");
        let ctx = SessionContext::new();
        let dataframe = ctx
            .read_batch(batch)
            .expect("batch dataframe should be created");
        dataframe
            .write_parquet(
                path.to_str().expect("utf8 path"),
                DataFrameWriteOptions::new(),
                None,
            )
            .await
            .expect("parquet should be written");
        (temp_dir, path.to_str().expect("utf8 path").to_string())
    }

    #[test]
    fn enables_binary_as_string_for_clickbench_hits() {
        let ctx = make_session_context().expect("session context should be built");
        assert!(ctx
            .state()
            .config()
            .options()
            .execution
            .parquet
            .binary_as_string);
    }

    #[tokio::test]
    async fn plans_select_1_to_substrait() {
        let response = handle_request_json(
            r#"{
                "version": 1,
                "sql": "SELECT 1",
                "dump_substrait": true,
                "tables": []
            }"#,
        )
        .await
        .expect("structured request should succeed");

        let json: Value = serde_json::from_str(&response).expect("response should be valid json");
        assert_eq!("ok", json["status"]);
        assert_eq!("datafusion-substrait", json["planner"]);
        assert_eq!("SELECT 1", json["request"]["sql"]);
        assert_eq!(true, json["request"]["dump_substrait"]);
        assert!(json["logical_plan"]
            .as_str()
            .expect("logical_plan should be a string")
            .contains("Projection"));
        assert!(json.get("substrait_plan_json").is_some());
        assert!(!json["substrait_plan_base64"]
            .as_str()
            .expect("base64 plan should be present")
            .is_empty());
    }

    #[tokio::test]
    async fn registers_parquet_tables_before_planning() {
        let (_temp_dir, parquet_path) = make_test_parquet().await;
        let response = handle_request_json(&format!(
            r#"{{
                "version": 1,
                "sql": "SELECT value FROM data",
                "dump_substrait": false,
                "tables": [
                    {{"name": "data", "path": "{}"}}
                ]
            }}"#,
            parquet_path
        ))
        .await
        .expect("parquet query should be planned");

        let json: Value = serde_json::from_str(&response).expect("response should be valid json");
        assert!(json["logical_plan"]
            .as_str()
            .expect("logical_plan should be a string")
            .contains("TableScan"));
        assert_eq!("data", json["request"]["tables"][0]["name"]);
    }

    #[tokio::test]
    async fn rejects_unsupported_table_extensions() {
        let error = handle_request_json(
            r#"{
                "version": 1,
                "sql": "SELECT 1",
                "dump_substrait": false,
                "tables": [
                    {"name": "bad", "path": "/tmp/bad.csv"}
                ]
            }"#,
        )
        .await
        .expect_err("csv should not be accepted in stage 02");

        assert!(error.contains("Unsupported table format"));
    }

    #[tokio::test]
    async fn plans_spark_bit_count_queries() {
        let response = handle_request_json(
            r#"{
                "version": 1,
                "sql": "SELECT bit_count(7::BIGINT)",
                "dump_substrait": false,
                "tables": []
            }"#,
        )
        .await
        .expect("bit_count should be available in the helper planner");

        let json: Value = serde_json::from_str(&response).expect("response should be valid json");
        assert_eq!("ok", json["status"]);
        assert!(json["logical_plan"]
            .as_str()
            .expect("logical_plan should be a string")
            .contains("bit_count"));
    }

    #[tokio::test]
    async fn plans_spark_shift_queries() {
        let response = handle_request_json(
            r#"{
                "version": 1,
                "sql": "SELECT shiftright(8::BIGINT, 3::INT)",
                "dump_substrait": false,
                "tables": []
            }"#,
        )
        .await
        .expect("shiftright should be available in the helper planner");

        let json: Value = serde_json::from_str(&response).expect("response should be valid json");
        assert_eq!("ok", json["status"]);
        assert!(json["logical_plan"]
            .as_str()
            .expect("logical_plan should be a string")
            .contains("shiftright"));
    }

    #[tokio::test]
    async fn plans_spark_sha2_queries() {
        let response = handle_request_json(
            r#"{
                "version": 1,
                "sql": "SELECT sha2('Spark', 256::INT)",
                "dump_substrait": false,
                "tables": []
            }"#,
        )
        .await
        .expect("sha2 should be available in the helper planner");

        let json: Value = serde_json::from_str(&response).expect("response should be valid json");
        assert_eq!("ok", json["status"]);
        assert!(json["logical_plan"]
            .as_str()
            .expect("logical_plan should be a string")
            .contains("sha2"));
    }

    #[tokio::test]
    async fn plans_spark_rint_queries() {
        let response = handle_request_json(
            r#"{
                "version": 1,
                "sql": "SELECT rint(12.3456)",
                "dump_substrait": false,
                "tables": []
            }"#,
        )
        .await
        .expect("rint should be available in the helper planner");

        let json: Value = serde_json::from_str(&response).expect("response should be valid json");
        assert_eq!("ok", json["status"]);
        assert!(json["logical_plan"]
            .as_str()
            .expect("logical_plan should be a string")
            .contains("rint"));
    }

    #[tokio::test]
    async fn plans_spark_extract_queries() {
        let response = handle_request_json(
            r#"{
                "version": 1,
                "sql": "SELECT extract(minute FROM timestamp '2000-01-01T01:02:03Z')",
                "dump_substrait": false,
                "tables": []
            }"#,
        )
        .await
        .expect("extract should be available in the helper planner");

        let json: Value = serde_json::from_str(&response).expect("response should be valid json");
        assert_eq!("ok", json["status"]);
        assert!(json["logical_plan"]
            .as_str()
            .expect("logical_plan should be a string")
            .contains("date_part"));
    }
}
