pub mod compat;
pub mod planner;
pub mod rewrite;

use prost::Message;
use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Deserialize, Serialize)]
pub struct TableBinding {
    pub name: String,
    pub path: String,
}

/// Plan a SQL statement into a Substrait plan.
///
/// Registers the given tables as Parquet sources, parses and optimizes the SQL
/// via DataFusion, and converts the result to a Substrait protobuf plan.
pub async fn plan_sql(
    sql: &str,
    tables: &[TableBinding],
) -> Result<substrait::proto::Plan, PlanError> {
    let ctx = planner::make_session_context()?;
    planner::register_tables(&ctx, tables).await?;

    let dataframe = ctx
        .sql(sql)
        .await
        .map_err(|e| PlanError::Planning(format!("failed to plan SQL '{sql}': {e}")))?;
    let logical_plan = dataframe
        .into_optimized_plan()
        .map_err(|e| PlanError::Planning(format!("failed to optimize SQL '{sql}': {e}")))?;

    let substrait_plan =
        datafusion_substrait::logical_plan::producer::to_substrait_plan(&logical_plan, &ctx.state())
            .map_err(|e| {
                PlanError::SubstraitConversion(format!(
                    "failed to convert SQL '{sql}' to Substrait: {e}"
                ))
            })?;

    // The producer returns an Arc<Plan>; clone out the owned plan.
    Ok(substrait_plan.as_ref().clone())
}

/// Rewrite a Substrait plan for Bolt engine compatibility.
pub fn rewrite_plan(plan: &mut substrait::proto::Plan) {
    rewrite::rewrite(plan);
}

/// Validate that a Substrait plan uses only Bolt-supported relations.
pub fn validate_plan(plan: &substrait::proto::Plan) -> Result<(), Vec<compat::Diagnostic>> {
    let diagnostics = compat::validate(plan);
    if diagnostics.is_empty() {
        Ok(())
    } else {
        Err(diagnostics)
    }
}

/// Serialize a Substrait plan to protobuf bytes.
pub fn encode_plan(plan: &substrait::proto::Plan) -> Vec<u8> {
    plan.encode_to_vec()
}

/// Serialize a Substrait plan to JSON (for --dump_substrait).
pub fn plan_to_json(plan: &substrait::proto::Plan) -> Result<serde_json::Value, String> {
    serde_json::to_value(plan).map_err(|e| format!("failed to serialize Substrait JSON: {e}"))
}

#[derive(Debug)]
pub enum PlanError {
    Planning(String),
    SubstraitConversion(String),
    SessionSetup(String),
}

impl std::fmt::Display for PlanError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            PlanError::Planning(msg) => write!(f, "{msg}"),
            PlanError::SubstraitConversion(msg) => write!(f, "{msg}"),
            PlanError::SessionSetup(msg) => write!(f, "{msg}"),
        }
    }
}

impl std::error::Error for PlanError {}
