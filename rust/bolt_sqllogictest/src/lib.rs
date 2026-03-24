use std::fmt;
use std::fs;
use std::io;
use std::path::Path;
use std::process::Command;

use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "snake_case")]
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

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Fixture {
    pub cases: Vec<StatementCase>,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct StatementCase {
    pub line_number: usize,
    pub sql: String,
    pub expected_category: OutcomeCategory,
}

#[derive(Debug, Serialize)]
pub struct SmokeRunReport {
    pub bolt_cli: String,
    pub fixture: String,
    pub summary: RunSummary,
    pub results: Vec<CaseReport>,
}

#[derive(Debug, Serialize)]
pub struct RunSummary {
    pub total_cases: usize,
    pub passed_cases: usize,
    pub failed_cases: usize,
}

#[derive(Debug, Serialize)]
pub struct CaseReport {
    pub case_id: String,
    pub line_number: usize,
    pub sql: String,
    pub expected_category: OutcomeCategory,
    pub actual_category: Option<OutcomeCategory>,
    pub matched: bool,
    pub status: Option<String>,
    pub planner: Option<String>,
    pub message: Option<String>,
    pub exit_code: Option<i32>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub failure_reason: Option<String>,
}

#[derive(Debug)]
pub enum FixtureError {
    Io(io::Error),
    Parse { line_number: usize, message: String },
}

impl fmt::Display for FixtureError {
    fn fmt(&self, formatter: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::Io(error) => write!(formatter, "failed to read fixture: {error}"),
            Self::Parse {
                line_number,
                message,
            } => write!(formatter, "fixture parse error at line {line_number}: {message}"),
        }
    }
}

impl std::error::Error for FixtureError {}

impl From<io::Error> for FixtureError {
    fn from(error: io::Error) -> Self {
        Self::Io(error)
    }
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
        classify_error_category(
            raw.category.as_deref(),
            raw.planner.as_deref(),
            raw.message.as_deref(),
        )
    };

    Ok(CliOutcome {
        category,
        planner: raw.planner,
        status: raw.status,
        message: raw.message,
    })
}

pub fn load_fixture(path: &Path) -> Result<Fixture, FixtureError> {
    let contents = fs::read_to_string(path)?;
    parse_fixture(&contents)
}

pub fn run_fixture(cli_path: &Path, fixture_path: &Path) -> Result<SmokeRunReport, FixtureError> {
    let fixture = load_fixture(fixture_path)?;
    let results = fixture
        .cases
        .iter()
        .map(|case| run_case(cli_path, case))
        .collect::<Vec<_>>();
    let passed_cases = results.iter().filter(|report| report.matched).count();
    let total_cases = results.len();

    Ok(SmokeRunReport {
        bolt_cli: cli_path.display().to_string(),
        fixture: fixture_path.display().to_string(),
        summary: RunSummary {
            total_cases,
            passed_cases,
            failed_cases: total_cases.saturating_sub(passed_cases),
        },
        results,
    })
}

fn parse_fixture(contents: &str) -> Result<Fixture, FixtureError> {
    let lines = contents.lines().collect::<Vec<_>>();
    let mut cases = Vec::new();
    let mut index = 0;

    while index < lines.len() {
        let line = lines[index].trim();
        let line_number = index + 1;

        if line.is_empty() || line.starts_with('#') {
            index += 1;
            continue;
        }

        let mut parts = line.split_whitespace();
        let directive = parts.next().unwrap_or_default();
        if directive != "statement" {
            return Err(FixtureError::Parse {
                line_number,
                message: format!("unsupported directive `{directive}`"),
            });
        }

        let expectation = parts.next().ok_or_else(|| FixtureError::Parse {
            line_number,
            message: "statement directive requires an expectation".to_string(),
        })?;

        if parts.next().is_some() {
            return Err(FixtureError::Parse {
                line_number,
                message: "statement directive accepts exactly one expectation token".to_string(),
            });
        }

        let expected_category =
            parse_expected_category(expectation).ok_or_else(|| FixtureError::Parse {
                line_number,
                message: format!("unsupported expectation `{expectation}`"),
            })?;

        index += 1;
        let mut sql_lines = Vec::new();
        while index < lines.len() {
            let sql_line = lines[index];
            if sql_line.trim().is_empty() {
                break;
            }
            sql_lines.push(sql_line.trim_end());
            index += 1;
        }

        if sql_lines.is_empty() {
            return Err(FixtureError::Parse {
                line_number,
                message: "statement block is missing SQL".to_string(),
            });
        }

        cases.push(StatementCase {
            line_number,
            sql: sql_lines.join("\n"),
            expected_category,
        });

        while index < lines.len() && lines[index].trim().is_empty() {
            index += 1;
        }
    }

    if cases.is_empty() {
        return Err(FixtureError::Parse {
            line_number: 1,
            message: "fixture does not contain any statement cases".to_string(),
        });
    }

    Ok(Fixture { cases })
}

fn parse_expected_category(token: &str) -> Option<OutcomeCategory> {
    match token {
        "ok" | "pass" => Some(OutcomeCategory::Pass),
        "frontend_gap" => Some(OutcomeCategory::FrontendGap),
        "compatibility_gap" => Some(OutcomeCategory::CompatibilityGap),
        "runtime_error" => Some(OutcomeCategory::RuntimeError),
        "protocol_error" => Some(OutcomeCategory::ProtocolError),
        "unknown_error" => Some(OutcomeCategory::UnknownError),
        _ => None,
    }
}

fn run_case(cli_path: &Path, case: &StatementCase) -> CaseReport {
    match Command::new(cli_path)
        .arg("--format")
        .arg("json")
        .arg(&case.sql)
        .output()
    {
        Ok(output) => build_case_report(
            case,
            output.status.code(),
            &String::from_utf8_lossy(&output.stdout),
            &String::from_utf8_lossy(&output.stderr),
        ),
        Err(error) => CaseReport {
            case_id: format!("statement:{}", case.line_number),
            line_number: case.line_number,
            sql: case.sql.clone(),
            expected_category: case.expected_category,
            actual_category: None,
            matched: false,
            status: None,
            planner: None,
            message: Some(error.to_string()),
            exit_code: None,
            failure_reason: Some("spawn_error".to_string()),
        },
    }
}

fn build_case_report(
    case: &StatementCase,
    exit_code: Option<i32>,
    stdout: &str,
    stderr: &str,
) -> CaseReport {
    match classify_cli_output(stdout) {
        Ok(outcome) => {
            let matched = outcome.category == case.expected_category;
            CaseReport {
                case_id: format!("statement:{}", case.line_number),
                line_number: case.line_number,
                sql: case.sql.clone(),
                expected_category: case.expected_category,
                actual_category: Some(outcome.category),
                matched,
                status: Some(outcome.status),
                planner: outcome.planner,
                message: outcome.message,
                exit_code,
                failure_reason: if matched {
                    None
                } else {
                    Some("expectation_mismatch".to_string())
                },
            }
        }
        Err(error) => CaseReport {
            case_id: format!("statement:{}", case.line_number),
            line_number: case.line_number,
            sql: case.sql.clone(),
            expected_category: case.expected_category,
            actual_category: None,
            matched: false,
            status: None,
            planner: None,
            message: Some(non_empty_message(stderr, stdout, &error.to_string())),
            exit_code,
            failure_reason: Some("invalid_json_contract".to_string()),
        },
    }
}

fn non_empty_message(stderr: &str, stdout: &str, fallback: &str) -> String {
    if !stderr.trim().is_empty() {
        return stderr.trim().to_string();
    }
    if !stdout.trim().is_empty() {
        return stdout.trim().to_string();
    }
    fallback.to_string()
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
    use std::path::Path;

    use super::{
        build_case_report, classify_cli_output, load_fixture, OutcomeCategory, StatementCase,
    };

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

    #[test]
    fn loads_statement_cases_from_fixture_file() {
        let fixture = load_fixture(Path::new(concat!(
            env!("CARGO_MANIFEST_DIR"),
            "/fixtures/smoke.slt"
        )))
        .expect("fixture should load");

        assert_eq!(fixture.cases.len(), 1);
        assert_eq!(fixture.cases[0].line_number, 3);
        assert_eq!(fixture.cases[0].sql, "SELECT 1;");
        assert_eq!(fixture.cases[0].expected_category, OutcomeCategory::Pass);
    }

    #[test]
    fn reports_invalid_json_as_contract_failure() {
        let case = StatementCase {
            line_number: 9,
            sql: "SELECT 1;".to_string(),
            expected_category: OutcomeCategory::Pass,
        };

        let report = build_case_report(&case, Some(7), "not-json", "cli exploded");

        assert_eq!(report.actual_category, None);
        assert_eq!(report.exit_code, Some(7));
        assert_eq!(
            report.failure_reason.as_deref(),
            Some("invalid_json_contract")
        );
        assert!(!report.matched);
        assert_eq!(report.message.as_deref(), Some("cli exploded"));
    }
}
