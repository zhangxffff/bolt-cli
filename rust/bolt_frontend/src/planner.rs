use std::path::Path;
use std::sync::Arc;

use datafusion::execution::SessionStateBuilder;
use datafusion::functions::datetime::date_part;
use datafusion::logical_expr::expr::ScalarFunction;
use datafusion::logical_expr::planner::{ExprPlanner, PlannerResult};
use datafusion::logical_expr::Expr;
use datafusion::prelude::{ParquetReadOptions, SessionConfig, SessionContext};

use crate::{PlanError, TableBinding};

/// Custom expression planner for Spark-dialect functions.
#[derive(Debug, Default)]
struct SparkHelperPlanner;

impl ExprPlanner for SparkHelperPlanner {
    fn plan_extract(
        &self,
        args: Vec<Expr>,
    ) -> datafusion::error::Result<PlannerResult<Vec<Expr>>> {
        Ok(PlannerResult::Planned(Expr::ScalarFunction(
            ScalarFunction::new_udf(date_part(), args),
        )))
    }
}

/// Create a DataFusion session context with Spark function support.
pub fn make_session_context() -> Result<SessionContext, PlanError> {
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
        .map_err(|e| PlanError::SessionSetup(format!("failed to register spark functions: {e}")))?;
    Ok(ctx)
}

fn detect_table_format(path: &str) -> Result<&str, PlanError> {
    Path::new(path)
        .extension()
        .and_then(|ext| ext.to_str())
        .map(|ext| ext.to_ascii_lowercase())
        .ok_or_else(|| {
            PlanError::Planning(format!(
                "Unsupported table format for '{path}'. Expected a file extension like .parquet."
            ))
        })
        .and_then(|ext| match ext.as_str() {
            "parquet" => Ok("parquet"),
            _ => Err(PlanError::Planning(format!(
                "Unsupported table format for '{path}'. Expected .parquet."
            ))),
        })
}

/// Register table bindings as Parquet data sources in the session.
pub async fn register_tables(
    ctx: &SessionContext,
    tables: &[TableBinding],
) -> Result<(), PlanError> {
    for table in tables {
        detect_table_format(&table.path)?;
        ctx.register_parquet(&table.name, &table.path, ParquetReadOptions::default())
            .await
            .map_err(|e| {
                PlanError::Planning(format!(
                    "Failed to register table '{}' from '{}': {e}",
                    table.name, table.path
                ))
            })?;
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn enables_binary_as_string() {
        let ctx = make_session_context().expect("session context should be built");
        assert!(ctx.state().config().options().execution.parquet.binary_as_string);
    }

    #[test]
    fn rejects_unsupported_extensions() {
        assert!(detect_table_format("/tmp/data.csv").is_err());
        assert!(detect_table_format("/tmp/data.orc").is_err());
    }

    #[test]
    fn accepts_parquet() {
        assert_eq!(detect_table_format("/tmp/data.parquet").unwrap(), "parquet");
    }
}
