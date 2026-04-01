use bolt_runtime::ExecutionResult;
use serde_json::Value;

use crate::error::CliError;

/// Format execution results for output.
pub fn format(
    mode: &str,
    result: &ExecutionResult,
    substrait_json: Option<&Value>,
) -> Result<String, CliError> {
    match mode {
        "table" => format_table(result),
        "json" => format_json(result, substrait_json),
        _ => Err(CliError::Protocol {
            message: format!("Unsupported output format: {mode}"),
        }),
    }
}

fn format_table(result: &ExecutionResult) -> Result<String, CliError> {
    let mut out = String::new();
    for row in &result.rows {
        out.push_str(row);
        out.push('\n');
    }
    Ok(out)
}

fn format_json(
    result: &ExecutionResult,
    substrait_json: Option<&Value>,
) -> Result<String, CliError> {
    let mut response = serde_json::Map::new();
    response.insert("status".into(), Value::String("ok".into()));
    response.insert(
        "planner".into(),
        Value::String("datafusion-substrait".into()),
    );
    response.insert("runtime".into(), Value::String("bolt".into()));
    response.insert("schema".into(), Value::String(result.schema.clone()));
    response.insert(
        "row_count".into(),
        Value::Number(serde_json::Number::from(result.rows.len())),
    );
    response.insert(
        "rows".into(),
        Value::Array(result.rows.iter().map(|r| Value::String(r.clone())).collect()),
    );

    if let Some(plan_json) = substrait_json {
        response.insert("substrait_plan_json".into(), plan_json.clone());
    }

    let json_str = serde_json::to_string(&Value::Object(response))
        .map_err(|e| CliError::Protocol {
            message: format!("Failed to serialize JSON response: {e}"),
        })?;
    Ok(json_str + "\n")
}
