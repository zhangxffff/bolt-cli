use std::collections::HashMap;
use std::fmt;
use std::fs;
use std::io;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{mpsc, Arc};
use std::thread;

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

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum OutcomeExpectation {
    Pass,
    Error,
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
    pub cases: Vec<FixtureCase>,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum FixtureCase {
    Statement(StatementCase),
    Query(QueryCase),
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct StatementCase {
    pub line_number: usize,
    pub sql: String,
    pub expected_outcome: OutcomeExpectation,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct QueryCase {
    pub line_number: usize,
    pub sql: String,
    pub output_spec: String,
    pub sort_mode: QuerySortMode,
    pub expected_outcome: OutcomeExpectation,
    pub expected_rows: Vec<String>,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum QuerySortMode {
    None,
    RowSort,
}

#[derive(Debug, Clone, PartialEq, Eq, Deserialize)]
pub struct KnownFailureCatalog {
    #[serde(default)]
    pub cases: Vec<KnownFailureCase>,
}

#[derive(Debug, Clone, PartialEq, Eq, Deserialize)]
pub struct KnownFailureCase {
    pub sql: String,
    pub expected_outcome: OutcomeExpectation,
    pub reason: String,
}

#[derive(Debug, Serialize)]
pub struct SmokeRunReport {
    pub bolt_cli: String,
    pub fixture: String,
    pub summary: RunSummary,
    pub results: Vec<CaseReport>,
    pub fixtures: Vec<FixtureRunReport>,
}

#[derive(Debug, Serialize)]
pub struct FixtureRunReport {
    pub fixture: String,
    pub summary: RunSummary,
    pub results: Vec<CaseReport>,
}

#[derive(Debug, Serialize)]
pub struct RunSummary {
    pub total_cases: usize,
    pub passed_cases: usize,
    pub failed_cases: usize,
    pub known_failure_cases: usize,
    pub unexpected_failure_cases: usize,
    pub category_counts: CategoryCounts,
}

#[derive(Debug, Default, Serialize)]
pub struct CategoryCounts {
    pub pass: usize,
    pub frontend_gap: usize,
    pub compatibility_gap: usize,
    pub runtime_error: usize,
    pub protocol_error: usize,
    pub unknown_error: usize,
}

#[derive(Debug, Clone, Serialize)]
pub struct CaseReport {
    pub case_id: String,
    pub fixture: String,
    pub line_number: usize,
    pub sql: String,
    #[serde(rename = "expected_category")]
    pub expected_outcome: OutcomeExpectation,
    pub actual_category: Option<OutcomeCategory>,
    pub matched: bool,
    pub status: Option<String>,
    pub planner: Option<String>,
    pub message: Option<String>,
    pub exit_code: Option<i32>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub known_failure: Option<KnownFailureReport>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub failure_reason: Option<String>,
}

#[derive(Debug, Clone, Serialize)]
pub struct KnownFailureReport {
    pub reason: String,
    #[serde(rename = "expected_category")]
    pub expected_outcome: OutcomeExpectation,
    pub matched: bool,
}

#[derive(Debug)]
pub enum FixtureError {
    Io(io::Error),
    Parse { line_number: usize, message: String },
    KnownFailureMetadata { message: String },
}

impl fmt::Display for FixtureError {
    fn fmt(&self, formatter: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::Io(error) => write!(formatter, "failed to read fixture: {error}"),
            Self::Parse {
                line_number,
                message,
            } => write!(
                formatter,
                "fixture parse error at line {line_number}: {message}"
            ),
            Self::KnownFailureMetadata { message } => {
                write!(formatter, "known-failure metadata error: {message}")
            }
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
    #[serde(default)]
    rows: Option<Vec<String>>,
}

const MAX_PARALLEL_FIXTURE_JOBS: usize = 12;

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

pub fn load_known_failures_for_fixture(path: &Path) -> Result<KnownFailureCatalog, FixtureError> {
    let metadata_path = known_failure_path(path);
    if !metadata_path.exists() {
        return Ok(KnownFailureCatalog { cases: Vec::new() });
    }

    let contents = fs::read_to_string(&metadata_path)?;
    serde_json::from_str(&contents).map_err(|error| FixtureError::KnownFailureMetadata {
        message: format!("failed to parse {}: {error}", metadata_path.display()),
    })
}

pub fn run_fixture(cli_path: &Path, fixture_path: &Path) -> Result<SmokeRunReport, FixtureError> {
    run_fixture_with_jobs(cli_path, fixture_path, 1)
}

pub fn run_fixture_with_jobs(
    cli_path: &Path,
    fixture_path: &Path,
    jobs: usize,
) -> Result<SmokeRunReport, FixtureError> {
    let fixture_paths = resolve_fixture_paths(fixture_path)?;
    let fixtures = if fixture_path.is_dir() {
        run_directory_fixtures(cli_path, fixture_paths, jobs)?
    } else {
        run_fixture_paths_serially(cli_path, fixture_paths)?
    };
    let results = fixtures
        .iter()
        .flat_map(|fixture| fixture.results.iter().cloned())
        .collect::<Vec<_>>();

    Ok(SmokeRunReport {
        bolt_cli: cli_path.display().to_string(),
        fixture: fixture_path.display().to_string(),
        summary: summarize_results(&results),
        results,
        fixtures,
    })
}

fn run_directory_fixtures(
    cli_path: &Path,
    fixture_paths: Vec<PathBuf>,
    jobs: usize,
) -> Result<Vec<FixtureRunReport>, FixtureError> {
    let effective_jobs = effective_jobs(jobs, fixture_paths.len());
    if effective_jobs == 1 {
        return run_fixture_paths_serially(cli_path, fixture_paths);
    }

    let cli_path = cli_path.to_path_buf();
    let fixture_paths = Arc::new(fixture_paths);
    let next_index = Arc::new(AtomicUsize::new(0));
    let (sender, receiver) = mpsc::channel();
    let mut workers = Vec::with_capacity(effective_jobs);

    for _ in 0..effective_jobs {
        let cli_path = cli_path.clone();
        let fixture_paths = Arc::clone(&fixture_paths);
        let next_index = Arc::clone(&next_index);
        let sender = sender.clone();
        workers.push(thread::spawn(move || loop {
            let index = next_index.fetch_add(1, Ordering::Relaxed);
            if index >= fixture_paths.len() {
                break;
            }

            let result = run_single_fixture(&cli_path, &fixture_paths[index]);
            if sender.send((index, result)).is_err() {
                break;
            }
        }));
    }
    drop(sender);

    let mut ordered_reports = std::iter::repeat_with(|| None)
        .take(fixture_paths.len())
        .collect::<Vec<_>>();
    let mut first_error = None;

    for _ in 0..fixture_paths.len() {
        let (index, result) = receiver
            .recv()
            .expect("parallel fixture worker channel should remain open");
        match result {
            Ok(report) => ordered_reports[index] = Some(report),
            Err(error) if first_error.is_none() => first_error = Some(error),
            Err(_) => {}
        }
    }

    for worker in workers {
        worker
            .join()
            .expect("parallel fixture worker should not panic");
    }

    if let Some(error) = first_error {
        return Err(error);
    }

    Ok(ordered_reports
        .into_iter()
        .map(|report| report.expect("every fixture should produce a report"))
        .collect())
}

fn effective_jobs(requested_jobs: usize, fixture_count: usize) -> usize {
    requested_jobs
        .max(1)
        .min(MAX_PARALLEL_FIXTURE_JOBS)
        .min(fixture_count)
}

fn run_fixture_paths_serially(
    cli_path: &Path,
    fixture_paths: Vec<PathBuf>,
) -> Result<Vec<FixtureRunReport>, FixtureError> {
    fixture_paths
        .into_iter()
        .map(|fixture_path| run_single_fixture(cli_path, &fixture_path))
        .collect()
}

fn run_single_fixture(
    cli_path: &Path,
    fixture_path: &Path,
) -> Result<FixtureRunReport, FixtureError> {
    let fixture = load_fixture(fixture_path)?;
    let known_failures = load_known_failures_for_fixture(fixture_path)?;
    let known_failures_by_sql = known_failures
        .cases
        .iter()
        .map(|case| (case.sql.as_str(), case))
        .collect::<HashMap<_, _>>();
    let fixture_name = fixture_path.display().to_string();
    let fixture_results = fixture
        .cases
        .iter()
        .map(|case| {
            run_case(
                cli_path,
                &fixture_name,
                case,
                known_failures_by_sql.get(case.sql()).copied(),
            )
        })
        .collect::<Vec<_>>();
    let fixture_summary = summarize_results(&fixture_results);

    Ok(FixtureRunReport {
        fixture: fixture_name,
        summary: fixture_summary,
        results: fixture_results,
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
        match directive {
            "statement" => {
                let expectation = parts.next().ok_or_else(|| FixtureError::Parse {
                    line_number,
                    message: "statement directive requires an expectation".to_string(),
                })?;

                let expected_outcome =
                    parse_expected_outcome(expectation).ok_or_else(|| FixtureError::Parse {
                        line_number,
                        message: format!("unsupported expectation `{expectation}`"),
                    })?;

                index += 1;
                let sql_lines = collect_block_until_blank(&lines, &mut index);
                if sql_lines.is_empty() {
                    return Err(FixtureError::Parse {
                        line_number,
                        message: "statement block is missing SQL".to_string(),
                    });
                }

                cases.push(FixtureCase::Statement(StatementCase {
                    line_number,
                    sql: sql_lines.join("\n"),
                    expected_outcome,
                }));
            }
            "query" => {
                let output_spec = parts.next().ok_or_else(|| FixtureError::Parse {
                    line_number,
                    message: "query directive requires an output spec".to_string(),
                })?;
                let extra_tokens = parts.collect::<Vec<_>>();
                let mut sort_mode = QuerySortMode::None;
                let expected_outcome = if output_spec == "error" {
                    OutcomeExpectation::Error
                } else {
                    match extra_tokens.as_slice() {
                        [] => {}
                        ["rowsort"] => sort_mode = QuerySortMode::RowSort,
                        ["rowsort", ..] => sort_mode = QuerySortMode::RowSort,
                        _ => {
                            return Err(FixtureError::Parse {
                                line_number,
                                message:
                                    "query directive supports only the basic unsorted form in round 001"
                                        .to_string(),
                            });
                        }
                    }
                    OutcomeExpectation::Pass
                };

                index += 1;
                let sql_lines = if expected_outcome == OutcomeExpectation::Error {
                    collect_block_until_blank(&lines, &mut index)
                } else {
                    collect_block_until_separator(&lines, &mut index)
                };
                if sql_lines.is_empty() {
                    return Err(FixtureError::Parse {
                        line_number,
                        message: "query block is missing SQL".to_string(),
                    });
                }

                if expected_outcome == OutcomeExpectation::Pass
                    && (index >= lines.len() || lines[index].trim() != "----")
                {
                    return Err(FixtureError::Parse {
                        line_number,
                        message: "query block is missing the `----` separator".to_string(),
                    });
                }

                let expected_rows = if expected_outcome == OutcomeExpectation::Pass {
                    index += 1;
                    collect_block_until_blank(&lines, &mut index)
                        .into_iter()
                        .map(normalize_query_row)
                        .collect::<Vec<_>>()
                } else {
                    Vec::new()
                };

                cases.push(FixtureCase::Query(QueryCase {
                    line_number,
                    sql: sql_lines.join("\n"),
                    output_spec: output_spec.to_string(),
                    sort_mode,
                    expected_outcome,
                    expected_rows,
                }));
            }
            _ => {
                return Err(FixtureError::Parse {
                    line_number,
                    message: format!("unsupported directive `{directive}`"),
                });
            }
        }

        while index < lines.len() && lines[index].trim().is_empty() {
            index += 1;
        }
    }

    if cases.is_empty() {
        return Err(FixtureError::Parse {
            line_number: 1,
            message: "fixture does not contain any supported cases".to_string(),
        });
    }

    Ok(Fixture { cases })
}

fn collect_block_until_blank(lines: &[&str], index: &mut usize) -> Vec<String> {
    let mut block = Vec::new();
    while *index < lines.len() {
        let line = lines[*index];
        if line.trim().is_empty() {
            break;
        }
        block.push(line.trim_end().to_string());
        *index += 1;
    }
    block
}

fn collect_block_until_separator(lines: &[&str], index: &mut usize) -> Vec<String> {
    let mut block = Vec::new();
    while *index < lines.len() {
        let line = lines[*index];
        if line.trim() == "----" {
            break;
        }
        block.push(line.trim_end().to_string());
        *index += 1;
    }
    block
}

fn parse_expected_outcome(token: &str) -> Option<OutcomeExpectation> {
    match token {
        "ok" | "pass" => Some(OutcomeExpectation::Pass),
        "error" => Some(OutcomeExpectation::Error),
        "frontend_gap" => Some(OutcomeExpectation::FrontendGap),
        "compatibility_gap" => Some(OutcomeExpectation::CompatibilityGap),
        "runtime_error" => Some(OutcomeExpectation::RuntimeError),
        "protocol_error" => Some(OutcomeExpectation::ProtocolError),
        "unknown_error" => Some(OutcomeExpectation::UnknownError),
        _ => None,
    }
}

fn run_case(
    cli_path: &Path,
    fixture: &str,
    case: &FixtureCase,
    known_failure: Option<&KnownFailureCase>,
) -> CaseReport {
    let sql = case.sql().to_string();
    match Command::new(cli_path)
        .arg("--format")
        .arg("json")
        .arg(&sql)
        .output()
    {
        Ok(output) => build_case_report(
            fixture,
            case,
            output.status.code(),
            &String::from_utf8_lossy(&output.stdout),
            &String::from_utf8_lossy(&output.stderr),
            known_failure,
        ),
        Err(error) => CaseReport {
            case_id: case.case_id(),
            fixture: fixture.to_string(),
            line_number: case.line_number(),
            sql,
            expected_outcome: case.expected_outcome(),
            actual_category: None,
            matched: false,
            status: None,
            planner: None,
            message: Some(error.to_string()),
            exit_code: None,
            known_failure: build_known_failure_report(known_failure, None),
            failure_reason: Some("spawn_error".to_string()),
        },
    }
}

fn build_case_report(
    fixture: &str,
    case: &FixtureCase,
    exit_code: Option<i32>,
    stdout: &str,
    stderr: &str,
    known_failure: Option<&KnownFailureCase>,
) -> CaseReport {
    match parse_raw_cli_outcome(stdout, stderr) {
        Ok(outcome) => {
            let actual_category = Some(classify_raw_outcome(&outcome));
            let matched = match case {
                FixtureCase::Statement(statement) => {
                    statement.expected_outcome.matches(actual_category)
                }
                FixtureCase::Query(query) => {
                    if query.expected_outcome == OutcomeExpectation::Pass {
                        actual_category == Some(OutcomeCategory::Pass)
                            && query_matches_expected_rows(query, outcome.rows.as_deref())
                    } else {
                        query.expected_outcome.matches(actual_category)
                    }
                }
            };
            CaseReport {
                case_id: case.case_id(),
                fixture: fixture.to_string(),
                line_number: case.line_number(),
                sql: case.sql().to_string(),
                expected_outcome: case.expected_outcome(),
                actual_category,
                matched,
                status: Some(outcome.status),
                planner: outcome.planner,
                message: outcome.message,
                exit_code,
                known_failure: build_known_failure_report(known_failure, actual_category),
                failure_reason: if matched {
                    None
                } else {
                    Some(match case {
                        FixtureCase::Statement(_) => "expectation_mismatch".to_string(),
                        FixtureCase::Query(_) => "result_mismatch".to_string(),
                    })
                },
            }
        }
        Err(error) => CaseReport {
            case_id: case.case_id(),
            fixture: fixture.to_string(),
            line_number: case.line_number(),
            sql: case.sql().to_string(),
            expected_outcome: case.expected_outcome(),
            actual_category: None,
            matched: false,
            status: None,
            planner: None,
            message: Some(non_empty_message(stderr, stdout, &error.to_string())),
            exit_code,
            known_failure: build_known_failure_report(known_failure, None),
            failure_reason: Some("invalid_json_contract".to_string()),
        },
    }
}

fn parse_raw_cli_outcome(stdout: &str, stderr: &str) -> Result<RawCliOutcome, serde_json::Error> {
    parse_raw_cli_outcome_payload(stdout).or_else(|stdout_error| {
        if stderr.trim().is_empty() {
            return Err(stdout_error);
        }
        parse_raw_cli_outcome_payload(stderr)
    })
}

fn parse_raw_cli_outcome_payload(payload: &str) -> Result<RawCliOutcome, serde_json::Error> {
    let mut deserializer = serde_json::Deserializer::from_str(payload);
    RawCliOutcome::deserialize(&mut deserializer)
}

fn build_known_failure_report(
    known_failure: Option<&KnownFailureCase>,
    actual_category: Option<OutcomeCategory>,
) -> Option<KnownFailureReport> {
    known_failure.map(|known_failure| KnownFailureReport {
        reason: known_failure.reason.clone(),
        expected_outcome: known_failure.expected_outcome,
        matched: known_failure.expected_outcome.matches(actual_category),
    })
}

fn classify_raw_outcome(raw: &RawCliOutcome) -> OutcomeCategory {
    if raw.status == "ok" {
        return OutcomeCategory::Pass;
    }
    classify_error_category(
        raw.category.as_deref(),
        raw.planner.as_deref(),
        raw.message.as_deref(),
    )
}

fn query_matches_expected_rows(query: &QueryCase, actual_rows: Option<&[String]>) -> bool {
    match actual_rows {
        Some(rows) => {
            let mut actual_rows = rows.iter().map(normalize_query_row).collect::<Vec<_>>();
            if query.sort_mode == QuerySortMode::RowSort {
                actual_rows.sort();
            }
            actual_rows == query.expected_rows
        }
        None => true,
    }
}

fn normalize_query_row(row: impl AsRef<str>) -> String {
    let row = row.as_ref().trim();
    if let Some(normalized_array) = normalize_velox_array_row(row) {
        return normalized_array;
    }
    let without_braces = row
        .strip_prefix('{')
        .and_then(|value| value.strip_suffix('}'))
        .unwrap_or(row);
    let normalized = without_braces
        .split(',')
        .flat_map(|value| value.split_whitespace())
        .collect::<Vec<_>>()
        .join(" ");
    if normalized.is_empty() {
        return "(empty)".to_string();
    }
    if normalized == "null" {
        return "NULL".to_string();
    }
    normalized
}

fn normalize_velox_array_row(row: &str) -> Option<String> {
    let payload = velox_counted_array_payload(row)?;
    Some(format!("[{}]", normalize_velox_array_items(payload)))
}

fn velox_counted_array_payload(row: &str) -> Option<&str> {
    let inner = row
        .strip_prefix('{')
        .and_then(|value| value.strip_suffix('}'))
        .unwrap_or(row);
    let marker = " elements starting at ";
    let marker_index = inner.find(marker)?;
    let payload = inner[marker_index + marker.len()..]
        .split_once(' ')
        .map(|(_, value)| value)?;
    payload.strip_prefix('{')?.strip_suffix('}')
}

fn normalize_velox_array_items(payload: &str) -> String {
    let payload = payload.trim();
    if payload.is_empty() {
        return String::new();
    }

    split_top_level_items(payload)
        .into_iter()
        .map(normalize_velox_array_item)
        .collect::<Vec<_>>()
        .join(" ")
}

fn split_top_level_items(payload: &str) -> Vec<&str> {
    let mut items = Vec::new();
    let mut brace_depth = 0usize;
    let mut start = 0usize;
    let bytes = payload.as_bytes();
    let mut index = 0usize;

    while index < bytes.len() {
        match bytes[index] {
            b'{' => brace_depth += 1,
            b'}' => brace_depth = brace_depth.saturating_sub(1),
            b',' if brace_depth == 0 => {
                let next_is_space = bytes.get(index + 1) == Some(&b' ');
                if next_is_space {
                    items.push(payload[start..index].trim());
                    start = index + 2;
                    index += 1;
                }
            }
            _ => {}
        }
        index += 1;
    }

    items.push(payload[start..].trim());
    items
}

fn normalize_velox_array_item(item: &str) -> String {
    let item = item.trim();
    if item.eq_ignore_ascii_case("null") {
        return "NULL".to_string();
    }
    if let Some(payload) = velox_counted_array_payload(item) {
        return format!("[{}]", normalize_velox_array_items(payload));
    }
    if let Some(inner) = item.strip_prefix('{').and_then(|value| value.strip_suffix('}')) {
        return format!("[{}]", normalize_velox_array_items(inner));
    }
    item.to_string()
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

fn resolve_fixture_paths(fixture_path: &Path) -> Result<Vec<PathBuf>, FixtureError> {
    if !fixture_path.is_dir() {
        return Ok(vec![fixture_path.to_path_buf()]);
    }

    let mut pending = vec![fixture_path.to_path_buf()];
    let mut fixture_paths = Vec::new();

    while let Some(directory) = pending.pop() {
        let mut entries = fs::read_dir(&directory)?
            .map(|entry| entry.map(|entry| entry.path()))
            .collect::<Result<Vec<_>, _>>()?;
        entries.sort();
        for path in entries {
            if path.is_dir() {
                pending.push(path);
                continue;
            }
            if path.is_file() && path.extension().is_some_and(|ext| ext == "slt") {
                fixture_paths.push(path);
            }
        }
    }
    fixture_paths.sort();

    if fixture_paths.is_empty() {
        return Err(FixtureError::Parse {
            line_number: 1,
            message: format!(
                "fixture directory {} does not contain any .slt files",
                fixture_path.display()
            ),
        });
    }

    Ok(fixture_paths)
}

fn known_failure_path(fixture_path: &Path) -> std::path::PathBuf {
    fixture_path.with_extension("known_failures.json")
}

fn summarize_results(results: &[CaseReport]) -> RunSummary {
    let passed_cases = results.iter().filter(|report| report.matched).count();
    let total_cases = results.len();
    let known_failure_cases = results
        .iter()
        .filter(|report| report.known_failure.is_some())
        .count();
    let unexpected_failure_cases = results
        .iter()
        .filter(|report| {
            !report.matched
                && !report
                    .known_failure
                    .as_ref()
                    .is_some_and(|known_failure| known_failure.matched)
        })
        .count();
    let mut category_counts = CategoryCounts::default();
    for report in results {
        if let Some(category) = report.actual_category {
            category_counts.record(category);
        }
    }

    RunSummary {
        total_cases,
        passed_cases,
        failed_cases: total_cases.saturating_sub(passed_cases),
        known_failure_cases,
        unexpected_failure_cases,
        category_counts,
    }
}

impl CategoryCounts {
    fn record(&mut self, category: OutcomeCategory) {
        match category {
            OutcomeCategory::Pass => self.pass += 1,
            OutcomeCategory::FrontendGap => self.frontend_gap += 1,
            OutcomeCategory::CompatibilityGap => self.compatibility_gap += 1,
            OutcomeCategory::RuntimeError => self.runtime_error += 1,
            OutcomeCategory::ProtocolError => self.protocol_error += 1,
            OutcomeCategory::UnknownError => self.unknown_error += 1,
        }
    }
}

impl OutcomeExpectation {
    fn matches(self, actual_category: Option<OutcomeCategory>) -> bool {
        match self {
            Self::Pass => actual_category == Some(OutcomeCategory::Pass),
            Self::Error => matches!(
                actual_category,
                Some(category) if category != OutcomeCategory::Pass
            ),
            Self::FrontendGap => actual_category == Some(OutcomeCategory::FrontendGap),
            Self::CompatibilityGap => actual_category == Some(OutcomeCategory::CompatibilityGap),
            Self::RuntimeError => actual_category == Some(OutcomeCategory::RuntimeError),
            Self::ProtocolError => actual_category == Some(OutcomeCategory::ProtocolError),
            Self::UnknownError => actual_category == Some(OutcomeCategory::UnknownError),
        }
    }
}

impl FixtureCase {
    fn case_id(&self) -> String {
        match self {
            Self::Statement(case) => format!("statement:{}", case.line_number),
            Self::Query(case) => format!("query:{}", case.line_number),
        }
    }

    fn line_number(&self) -> usize {
        match self {
            Self::Statement(case) => case.line_number,
            Self::Query(case) => case.line_number,
        }
    }

    fn sql(&self) -> &str {
        match self {
            Self::Statement(case) => &case.sql,
            Self::Query(case) => &case.sql,
        }
    }

    fn expected_outcome(&self) -> OutcomeExpectation {
        match self {
            Self::Statement(case) => case.expected_outcome,
            Self::Query(case) => case.expected_outcome,
        }
    }
}

#[cfg(test)]
mod tests {
    use std::fs;
    use std::path::Path;

    use super::{
        build_case_report, classify_cli_output, load_fixture, load_known_failures_for_fixture,
        normalize_query_row, parse_fixture, resolve_fixture_paths, FixtureCase,
        OutcomeCategory, OutcomeExpectation, QueryCase, QuerySortMode, StatementCase,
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

        assert_eq!(fixture.cases.len(), 5);
        assert!(matches!(
            &fixture.cases[0],
            FixtureCase::Statement(StatementCase {
                line_number: 3,
                sql,
                expected_outcome: OutcomeExpectation::Pass,
            }) if sql == "SELECT 1;"
        ));
        assert!(matches!(
            &fixture.cases[1],
            FixtureCase::Statement(StatementCase {
                expected_outcome: OutcomeExpectation::Error,
                ..
            })
        ));
        assert!(matches!(
            &fixture.cases[2],
            FixtureCase::Statement(StatementCase {
                expected_outcome: OutcomeExpectation::CompatibilityGap,
                ..
            })
        ));
        assert!(matches!(
            &fixture.cases[3],
            FixtureCase::Statement(StatementCase {
                expected_outcome: OutcomeExpectation::RuntimeError,
                ..
            })
        ));
        assert!(matches!(
            &fixture.cases[4],
            FixtureCase::Statement(StatementCase {
                expected_outcome: OutcomeExpectation::ProtocolError,
                ..
            })
        ));
    }

    #[test]
    fn accepts_statement_error_directives_with_trailing_message_tokens() {
        let fixture = parse_fixture(
            r#"
statement error Utf8 is not a boolean or null
SELECT if('x', 10.5, 20);
"#,
        )
        .expect("statement error fixture should parse");

        assert_eq!(fixture.cases.len(), 1);
        assert!(matches!(
            &fixture.cases[0],
            FixtureCase::Statement(StatementCase {
                expected_outcome: OutcomeExpectation::Error,
                sql,
                ..
            }) if sql == "SELECT if('x', 10.5, 20);"
        ));
    }

    #[test]
    fn loads_query_cases_from_fixture_file() {
        let fixture = load_fixture(Path::new(concat!(
            env!("CARGO_MANIFEST_DIR"),
            "/fixtures/curated/query_basic.slt"
        )))
        .expect("fixture should load");

        assert_eq!(fixture.cases.len(), 2);
        assert!(matches!(
            &fixture.cases[0],
            FixtureCase::Query(QueryCase {
                line_number: 3,
                sql,
                output_spec,
                sort_mode,
                expected_rows,
                expected_outcome: OutcomeExpectation::Pass,
            }) if sql == "SELECT 1"
                && output_spec == "I"
                && *sort_mode == QuerySortMode::None
                && expected_rows == &vec!["1".to_string()]
        ));
        assert!(matches!(
            &fixture.cases[1],
            FixtureCase::Query(QueryCase {
                sql,
                output_spec,
                sort_mode,
                expected_rows,
                expected_outcome: OutcomeExpectation::Pass,
                ..
            }) if sql == "SELECT 1+2, 3/4, cos(0)"
                && output_spec == "IIR"
                && *sort_mode == QuerySortMode::None
                && expected_rows == &vec!["3 0 1".to_string()]
        ));
    }

    #[test]
    fn loads_rowsort_query_cases_from_fixture_file() {
        let fixture = load_fixture(Path::new(concat!(
            env!("CARGO_MANIFEST_DIR"),
            "/fixtures/curated/query_rowsort.slt"
        )))
        .expect("fixture should load");

        assert_eq!(fixture.cases.len(), 1);
        assert!(matches!(
            &fixture.cases[0],
            FixtureCase::Query(QueryCase {
                sql,
                output_spec,
                sort_mode,
                expected_rows,
                expected_outcome: OutcomeExpectation::Pass,
                ..
            }) if sql == "SELECT rowsort_fixture()"
                && output_spec == "I"
                && *sort_mode == QuerySortMode::RowSort
                && expected_rows == &vec!["1".to_string(), "2".to_string()]
        ));
    }

    #[test]
    fn accepts_rowsort_query_directives_with_trailing_label_tokens() {
        let fixture = parse_fixture(
            r#"
query I rowsort label-4
SELECT 1
----
1
"#,
        )
        .expect("rowsort query with label should parse");

        assert_eq!(fixture.cases.len(), 1);
        assert!(matches!(
            &fixture.cases[0],
            FixtureCase::Query(QueryCase {
                sql,
                output_spec,
                sort_mode,
                expected_rows,
                expected_outcome: OutcomeExpectation::Pass,
                ..
            }) if sql == "SELECT 1"
                && output_spec == "I"
                && *sort_mode == QuerySortMode::RowSort
                && expected_rows == &vec!["1".to_string()]
        ));
    }

    #[test]
    fn accepts_query_error_directives_with_trailing_message_tokens() {
        let fixture = parse_fixture(
            r#"
query error DataFusion error: execution failed
SELECT slice([1, 2, 3, 4], 2, -2);
"#,
        )
        .expect("query error fixture should parse");

        assert_eq!(fixture.cases.len(), 1);
        assert!(matches!(
            &fixture.cases[0],
            FixtureCase::Query(QueryCase {
                expected_outcome: OutcomeExpectation::Error,
                sql,
                expected_rows,
                ..
            }) if sql == "SELECT slice([1, 2, 3, 4], 2, -2);" && expected_rows.is_empty()
        ));
    }

    #[test]
    fn loads_known_failures_from_fixture_sidecar() {
        let known_failures = load_known_failures_for_fixture(Path::new(concat!(
            env!("CARGO_MANIFEST_DIR"),
            "/fixtures/smoke.slt"
        )))
        .expect("known failures should load");

        assert_eq!(known_failures.cases.len(), 2);
        assert_eq!(known_failures.cases[0].sql, "SELECT compatibility_gap();");
        assert_eq!(
            known_failures.cases[0].expected_outcome,
            OutcomeExpectation::CompatibilityGap
        );
        assert_eq!(known_failures.cases[0].reason, "smoke_compatibility_gap");
        assert_eq!(known_failures.cases[1].sql, "SELECT protocol_error();");
        assert_eq!(
            known_failures.cases[1].expected_outcome,
            OutcomeExpectation::ProtocolError
        );
    }

    #[test]
    fn reports_invalid_json_as_contract_failure() {
        let case = FixtureCase::Statement(StatementCase {
            line_number: 9,
            sql: "SELECT 1;".to_string(),
            expected_outcome: OutcomeExpectation::Pass,
        });

        let report = build_case_report(
            "fixture.slt",
            &case,
            Some(7),
            "not-json",
            "cli exploded",
            None,
        );

        assert_eq!(report.actual_category, None);
        assert_eq!(report.fixture, "fixture.slt");
        assert_eq!(report.exit_code, Some(7));
        assert_eq!(
            report.failure_reason.as_deref(),
            Some("invalid_json_contract")
        );
        assert!(!report.matched);
        assert_eq!(report.message.as_deref(), Some("cli exploded"));
    }

    #[test]
    fn query_error_cases_match_error_categories_without_rows() {
        let case = FixtureCase::Query(QueryCase {
            line_number: 7,
            sql: "SELECT explode_error();".to_string(),
            output_spec: "error".to_string(),
            sort_mode: QuerySortMode::None,
            expected_outcome: OutcomeExpectation::Error,
            expected_rows: Vec::new(),
        });

        let report = build_case_report(
            "fixture.slt",
            &case,
            Some(1),
            r#"{"status":"error","category":"runtime_error","planner":"datafusion-substrait","message":"boom"}"#,
            "",
            None,
        );

        assert_eq!(report.actual_category, Some(OutcomeCategory::RuntimeError));
        assert!(report.matched);
        assert_eq!(report.failure_reason, None);
    }

    #[test]
    fn query_error_cases_salvage_json_prefix_before_crash_text() {
        let case = FixtureCase::Query(QueryCase {
            line_number: 9,
            sql: "SELECT missing_table();".to_string(),
            output_spec: "error".to_string(),
            sort_mode: QuerySortMode::None,
            expected_outcome: OutcomeExpectation::Error,
            expected_rows: Vec::new(),
        });

        let report = build_case_report(
            "fixture.slt",
            &case,
            Some(1),
            "{\"status\":\"error\",\"planner\":\"datafusion-substrait\",\"message\":\"failed to plan SQL 'SELECT missing_table()': table not found\"}\nterminate called after throwing an instance of 'bytedance::bolt::BoltUserError'\n",
            "",
            None,
        );

        assert_eq!(report.actual_category, Some(OutcomeCategory::FrontendGap));
        assert!(report.matched);
        assert_eq!(report.failure_reason, None);
    }

    #[test]
    fn query_error_cases_salvage_json_prefix_from_stderr_before_crash_text() {
        let case = FixtureCase::Query(QueryCase {
            line_number: 10,
            sql: "SELECT unsupported_feature();".to_string(),
            output_spec: "error".to_string(),
            sort_mode: QuerySortMode::None,
            expected_outcome: OutcomeExpectation::Error,
            expected_rows: Vec::new(),
        });

        let report = build_case_report(
            "fixture.slt",
            &case,
            Some(1),
            "",
            "{\"status\":\"error\",\"planner\":\"datafusion-substrait\",\"message\":\"failed to plan SQL 'SELECT unsupported_feature()': unsupported feature\"}\nterminate called after throwing an instance of 'bytedance::bolt::BoltUserError'\n",
            None,
        );

        assert_eq!(report.actual_category, Some(OutcomeCategory::FrontendGap));
        assert!(report.matched);
        assert_eq!(report.failure_reason, None);
    }

    #[test]
    fn statement_error_matches_any_cli_error_category() {
        let case = FixtureCase::Statement(StatementCase {
            line_number: 11,
            sql: "SELEKT 1;".to_string(),
            expected_outcome: OutcomeExpectation::Error,
        });

        let report = build_case_report(
            "fixture.slt",
            &case,
            Some(1),
            r#"{"status":"error","category":"unknown_error","planner":"bolt-cli","message":"parse error"}"#,
            "",
            None,
        );

        assert!(report.matched);
        assert_eq!(report.actual_category, Some(OutcomeCategory::UnknownError));
        assert_eq!(report.expected_outcome, OutcomeExpectation::Error);
    }

    #[test]
    fn normalizes_bolt_json_rows_to_sqllogictest_shape() {
        assert_eq!(normalize_query_row("{3, 0, 1}"), "3 0 1");
        assert_eq!(normalize_query_row("1"), "1");
        assert_eq!(normalize_query_row("{}"), "(empty)");
        assert_eq!(normalize_query_row("{null}"), "NULL");
        assert_eq!(
            normalize_query_row("{2 elements starting at 0 {123, 123}}"),
            "[123 123]"
        );
        assert_eq!(
            normalize_query_row(
                "{3 elements starting at 0 {{123, 123}, {123, 123}, {123, 123}}}"
            ),
            "[[123 123] [123 123] [123 123]]"
        );
        assert_eq!(normalize_query_row("{0 elements starting at 0 {}}"), "[]");
        assert_eq!(
            normalize_query_row("{2 elements starting at 0 {{NULL}, {NULL}}}"),
            "[[NULL] [NULL]]"
        );
        assert_eq!(
            normalize_query_row(
                "{2 elements starting at 0 {2 elements starting at 0 {123, 123}, 2 elements starting at 2 {123, 123}}}"
            ),
            "[[123 123] [123 123]]"
        );
    }

    #[test]
    fn rowsort_queries_match_after_sorting_actual_rows() {
        let case = QueryCase {
            line_number: 3,
            sql: "SELECT rowsort_fixture()".to_string(),
            output_spec: "I".to_string(),
            sort_mode: QuerySortMode::RowSort,
            expected_outcome: OutcomeExpectation::Pass,
            expected_rows: vec!["1".to_string(), "2".to_string()],
        };

        let report = build_case_report(
            "fixture.slt",
            &FixtureCase::Query(case),
            Some(0),
            r#"{"status":"ok","planner":"datafusion-substrait","rows":["2","1"]}"#,
            "",
            None,
        );

        assert!(report.matched);
        assert_eq!(report.actual_category, Some(OutcomeCategory::Pass));
    }

    #[test]
    fn resolves_curated_fixture_directory_in_sorted_order() {
        let temp_root = std::env::temp_dir().join(format!(
            "bolt-sqllogictest-resolve-{}",
            std::process::id()
        ));
        let _ = fs::remove_dir_all(&temp_root);
        fs::create_dir_all(temp_root.join("nested")).expect("nested fixture dir should exist");
        fs::write(temp_root.join("b.slt"), "statement ok\nSELECT 1;\n")
            .expect("root fixture should be written");
        fs::write(
            temp_root.join("nested").join("a.slt"),
            "statement ok\nSELECT 2;\n",
        )
        .expect("nested fixture should be written");
        fs::write(temp_root.join("nested").join("ignore.txt"), "ignored")
            .expect("non-fixture should be written");

        let fixture_paths =
            resolve_fixture_paths(&temp_root).expect("fixture directory should resolve");

        assert_eq!(fixture_paths.len(), 2);
        let relative_paths = fixture_paths
            .iter()
            .map(|path| {
                path.strip_prefix(&temp_root)
                    .expect("fixture path should remain under temp root")
                    .to_string_lossy()
                    .to_string()
            })
            .collect::<Vec<_>>();
        assert_eq!(relative_paths, vec!["b.slt".to_string(), "nested/a.slt".to_string()]);

        fs::remove_dir_all(&temp_root).expect("temp fixture dir should be removed");
    }
}
