use serde::Deserialize;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum OutcomeCategory {
    Pass,
    FrontendGap,
    CompatibilityGap,
    RuntimeError,
    ProtocolError,
    UnknownError,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct CliOutcome {
    pub category: OutcomeCategory,
    pub planner: Option<String>,
    pub status: String,
    pub message: Option<String>,
}

#[derive(Debug, Deserialize)]
struct RawCliOutcome {
    status: String,
    #[serde(default)]
    category: Option<String>,
    #[serde(default)]
    planner: Option<String>,
    #[serde(default)]
    message: Option<String>,
}

pub fn classify_cli_output(payload: &str) -> Result<CliOutcome, serde_json::Error> {
    let raw: RawCliOutcome = serde_json::from_str(payload)?;
    let category = if raw.status == "ok" {
        OutcomeCategory::Pass
    } else {
        classify_error_category(raw.category.as_deref(), raw.planner.as_deref(), raw.message.as_deref())
    };

    Ok(CliOutcome {
        category,
        planner: raw.planner,
        status: raw.status,
        message: raw.message,
    })
}

fn classify_error_category(
    category: Option<&str>,
    planner: Option<&str>,
    message: Option<&str>,
) -> OutcomeCategory {
    match category {
        Some("compatibility_gap") => OutcomeCategory::CompatibilityGap,
        Some("runtime_error") => OutcomeCategory::RuntimeError,
        Some("protocol_error") => OutcomeCategory::ProtocolError,
        Some("frontend_gap") => OutcomeCategory::FrontendGap,
        Some(_) => OutcomeCategory::UnknownError,
        None => {
            if planner == Some("datafusion-substrait") {
                return OutcomeCategory::FrontendGap;
            }

            if let Some(message) = message {
                if message.contains("Failed to parse Substrait plan returned by helper")
                    || message.contains("Helper response must be a JSON object")
                    || message.contains("Helper response is missing required field")
                {
                    return OutcomeCategory::ProtocolError;
                }
            }

            OutcomeCategory::UnknownError
        }
    }
}

#[cfg(test)]
mod tests {
    use super::{classify_cli_output, OutcomeCategory};

    #[test]
    fn classifies_success_payload_as_pass() {
        let outcome = classify_cli_output(r#"{"status":"ok","planner":"datafusion-substrait"}"#)
            .expect("success payload should parse");
        assert_eq!(OutcomeCategory::Pass, outcome.category);
    }

    #[test]
    fn classifies_known_error_categories() {
        let compatibility = classify_cli_output(
            r#"{"status":"error","category":"compatibility_gap","planner":"datafusion-substrait"}"#,
        )
        .expect("compatibility payload should parse");
        assert_eq!(OutcomeCategory::CompatibilityGap, compatibility.category);

        let runtime = classify_cli_output(
            r#"{"status":"error","category":"runtime_error","planner":"datafusion-substrait"}"#,
        )
        .expect("runtime payload should parse");
        assert_eq!(OutcomeCategory::RuntimeError, runtime.category);

        let protocol = classify_cli_output(
            r#"{"status":"error","category":"protocol_error","planner":"bolt-cli"}"#,
        )
        .expect("protocol payload should parse");
        assert_eq!(OutcomeCategory::ProtocolError, protocol.category);
    }

    #[test]
    fn infers_frontend_gap_from_planner_side_failures() {
        let outcome = classify_cli_output(
            r#"{"status":"error","planner":"datafusion-substrait","message":"failed to plan SQL 'SELECT 1'"}"#,
        )
        .expect("frontend payload should parse");
        assert_eq!(OutcomeCategory::FrontendGap, outcome.category);
    }
}
