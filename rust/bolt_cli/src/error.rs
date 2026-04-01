use serde_json::Value;

use bolt_frontend::compat::Diagnostic;

/// Structured error type for the bolt-cli pipeline.
#[derive(Debug)]
pub enum CliError {
    /// SQL planning failed (DataFusion frontend).
    Planning { sql: String, message: String },

    /// Protocol/serialization error.
    Protocol { message: String },

    /// Substrait plan uses unsupported relations.
    CompatibilityGap { diagnostics: Vec<Diagnostic> },

    /// Bolt engine runtime error.
    Runtime { message: String },
}

impl CliError {
    /// Produce a JSON error response matching the bolt-cli contract.
    pub fn to_json_response(&self) -> String {
        let mut response = serde_json::Map::new();
        response.insert("status".into(), Value::String("error".into()));

        match self {
            CliError::Planning { message, .. } => {
                response.insert("category".into(), Value::String("frontend_gap".into()));
                response.insert(
                    "planner".into(),
                    Value::String("datafusion-substrait".into()),
                );
                response.insert("message".into(), Value::String(message.clone()));
            }
            CliError::Protocol { message } => {
                response.insert("category".into(), Value::String("protocol_error".into()));
                response.insert("planner".into(), Value::String("bolt-cli".into()));
                response.insert("message".into(), Value::String(message.clone()));
            }
            CliError::CompatibilityGap { diagnostics } => {
                response.insert(
                    "category".into(),
                    Value::String("compatibility_gap".into()),
                );
                response.insert("planner".into(), Value::String("bolt-cli".into()));
                response.insert(
                    "message".into(),
                    Value::String(format!(
                        "{} compatibility issue(s) found.",
                        diagnostics.len()
                    )),
                );
                let diag_json: Vec<Value> = diagnostics
                    .iter()
                    .map(|d| serde_json::to_value(d).unwrap_or(Value::Null))
                    .collect();
                response.insert("diagnostics".into(), Value::Array(diag_json));
            }
            CliError::Runtime { message } => {
                response.insert("category".into(), Value::String("runtime_error".into()));
                response.insert("planner".into(), Value::String("bolt-runtime".into()));
                response.insert("message".into(), Value::String(message.clone()));
            }
        }

        serde_json::to_string(&Value::Object(response)).unwrap_or_default() + "\n"
    }
}

impl std::fmt::Display for CliError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            CliError::Planning { message, .. } => write!(f, "{message}"),
            CliError::Protocol { message } => write!(f, "{message}"),
            CliError::CompatibilityGap { diagnostics } => {
                write!(f, "{} compatibility issue(s)", diagnostics.len())
            }
            CliError::Runtime { message } => write!(f, "{message}"),
        }
    }
}

impl std::error::Error for CliError {}
