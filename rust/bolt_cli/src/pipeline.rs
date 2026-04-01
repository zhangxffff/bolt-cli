use prost::Message;

use bolt_frontend::TableBinding;

use crate::error::CliError;
use crate::output;

/// Run the full query pipeline: plan → rewrite → validate → execute → format.
pub async fn run(
    sql: &str,
    tables: &[TableBinding],
    format: &str,
    dump_substrait: bool,
) -> Result<String, CliError> {
    // 1. Plan SQL to Substrait.
    let mut plan = bolt_frontend::plan_sql(sql, tables)
        .await
        .map_err(|e| CliError::Planning {
            sql: sql.to_string(),
            message: e.to_string(),
        })?;

    // 2. Rewrite Substrait plan for Bolt compatibility.
    bolt_frontend::rewrite_plan(&mut plan);

    // 3. Validate compatibility.
    bolt_frontend::validate_plan(&plan).map_err(|diags| CliError::CompatibilityGap {
        diagnostics: diags,
    })?;

    // 4. Optionally capture Substrait JSON before execution.
    let substrait_json = if dump_substrait {
        Some(bolt_frontend::plan_to_json(&plan).map_err(|e| CliError::Protocol {
            message: e,
        })?)
    } else {
        None
    };

    // 5. Execute via Bolt engine FFI.
    let plan_bytes = plan.encode_to_vec();
    let runtime_tables: Vec<bolt_runtime::TableBinding> = tables
        .iter()
        .map(|t| bolt_runtime::TableBinding {
            name: t.name.clone(),
            path: t.path.clone(),
        })
        .collect();

    let result =
        bolt_runtime::execute_plan(&plan_bytes, &runtime_tables).map_err(|e| CliError::Runtime {
            message: e.to_string(),
        })?;

    // 6. Format output.
    output::format(format, &result, substrait_json.as_ref())
}
