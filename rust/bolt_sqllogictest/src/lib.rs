use std::fs;
use std::path::Path;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{mpsc, Arc};
use std::thread;

use serde::{Deserialize, Serialize};

// --- Public types ---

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
    pub expected_outcome: OutcomeExpectation,
    pub expected_rows: Vec<String>,
}

#[derive(Debug, Serialize)]
pub struct RunReport {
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
    pub fixture: String,
    pub line_number: usize,
    pub sql: String,
    pub expected_outcome: OutcomeExpectation,
    pub actual_category: Option<OutcomeCategory>,
    pub matched: bool,
    pub message: Option<String>,
}

// --- Fixture parsing ---

pub fn parse_fixture(content: &str) -> Vec<FixtureCase> {
    let mut cases = Vec::new();
    let lines: Vec<&str> = content.lines().collect();
    let mut i = 0;

    while i < lines.len() {
        let line = lines[i].trim();

        if line.starts_with("statement ") {
            let expectation = parse_expectation(&line["statement ".len()..]);
            i += 1;
            if i < lines.len() {
                let sql = lines[i].trim().to_string();
                cases.push(FixtureCase::Statement(StatementCase {
                    line_number: i,
                    sql,
                    expected_outcome: expectation,
                }));
            }
        } else if line.starts_with("query ") {
            let rest = &line["query ".len()..];
            let parts: Vec<&str> = rest.splitn(2, ' ').collect();
            let output_spec = parts.first().unwrap_or(&"").to_string();
            let expectation = if parts.len() > 1 {
                parse_expectation(parts[1])
            } else {
                OutcomeExpectation::Pass
            };

            i += 1;
            let mut sql = String::new();
            while i < lines.len() && !lines[i].starts_with("----") && !lines[i].trim().is_empty() {
                if !sql.is_empty() {
                    sql.push(' ');
                }
                sql.push_str(lines[i].trim());
                i += 1;
            }

            let mut expected_rows = Vec::new();
            if i < lines.len() && lines[i].starts_with("----") {
                i += 1;
                while i < lines.len() && !lines[i].trim().is_empty() {
                    expected_rows.push(lines[i].to_string());
                    i += 1;
                }
            }

            cases.push(FixtureCase::Query(QueryCase {
                line_number: i.saturating_sub(expected_rows.len() + 1),
                sql,
                output_spec,
                expected_outcome: expectation,
                expected_rows,
            }));
            continue;
        }

        i += 1;
    }

    cases
}

fn parse_expectation(s: &str) -> OutcomeExpectation {
    let token = s.split_whitespace().next().unwrap_or("");
    match token {
        "ok" | "pass" => OutcomeExpectation::Pass,
        "error" => OutcomeExpectation::Error,
        "frontend_gap" => OutcomeExpectation::FrontendGap,
        "compatibility_gap" => OutcomeExpectation::CompatibilityGap,
        "runtime_error" => OutcomeExpectation::RuntimeError,
        "protocol_error" => OutcomeExpectation::ProtocolError,
        _ => OutcomeExpectation::UnknownError,
    }
}

// --- Test execution ---

/// Run all .slt fixtures at the given path (file or directory).
pub fn run_fixtures(fixture_path: &str, jobs: usize) -> Result<RunReport, String> {
    let path = Path::new(fixture_path);
    let mut fixture_files = Vec::new();

    if path.is_file() {
        fixture_files.push(path.to_path_buf());
    } else if path.is_dir() {
        collect_slt_files(path, &mut fixture_files);
        fixture_files.sort();
    } else {
        return Err(format!("Fixture path not found: {fixture_path}"));
    }

    let mut all_cases: Vec<(String, FixtureCase)> = Vec::new();
    for file in &fixture_files {
        let content = fs::read_to_string(file)
            .map_err(|e| format!("Failed to read {}: {e}", file.display()))?;
        let fixture_name = file.to_string_lossy().to_string();
        for case in parse_fixture(&content) {
            all_cases.push((fixture_name.clone(), case));
        }
    }

    let results = if jobs <= 1 {
        all_cases
            .iter()
            .enumerate()
            .map(|(i, (fixture, case))| run_case(i, fixture, case))
            .collect()
    } else {
        run_cases_parallel(&all_cases, jobs)
    };

    let passed = results.iter().filter(|r| r.matched).count();
    Ok(RunReport {
        fixture: fixture_path.to_string(),
        summary: RunSummary {
            total_cases: results.len(),
            passed_cases: passed,
            failed_cases: results.len() - passed,
        },
        results,
    })
}

fn collect_slt_files(dir: &Path, out: &mut Vec<std::path::PathBuf>) {
    if let Ok(entries) = fs::read_dir(dir) {
        for entry in entries.flatten() {
            let path = entry.path();
            if path.is_dir() {
                collect_slt_files(&path, out);
            } else if path.extension().and_then(|e| e.to_str()) == Some("slt") {
                out.push(path);
            }
        }
    }
}

fn run_case(index: usize, fixture: &str, case: &FixtureCase) -> CaseReport {
    let (line_number, sql, expected) = match case {
        FixtureCase::Statement(s) => (s.line_number, &s.sql, s.expected_outcome),
        FixtureCase::Query(q) => (q.line_number, &q.sql, q.expected_outcome),
    };

    // Execute via library mode (direct pipeline call, no subprocess).
    let rt = tokio::runtime::Builder::new_current_thread()
        .enable_all()
        .build()
        .expect("tokio runtime");

    let result = rt.block_on(bolt_cli::pipeline::run(sql, &[], "json", false));

    let (category, message) = match &result {
        Ok(_) => (Some(OutcomeCategory::Pass), None),
        Err(err) => {
            let cat = match err {
                bolt_cli::error::CliError::Planning { .. } => OutcomeCategory::FrontendGap,
                bolt_cli::error::CliError::Protocol { .. } => OutcomeCategory::ProtocolError,
                bolt_cli::error::CliError::CompatibilityGap { .. } => {
                    OutcomeCategory::CompatibilityGap
                }
                bolt_cli::error::CliError::Runtime { .. } => OutcomeCategory::RuntimeError,
            };
            (Some(cat), Some(err.to_string()))
        }
    };

    let matched = match (expected, &category) {
        (OutcomeExpectation::Pass, Some(OutcomeCategory::Pass)) => true,
        (OutcomeExpectation::Error, Some(c)) if *c != OutcomeCategory::Pass => true,
        (OutcomeExpectation::FrontendGap, Some(OutcomeCategory::FrontendGap)) => true,
        (OutcomeExpectation::CompatibilityGap, Some(OutcomeCategory::CompatibilityGap)) => true,
        (OutcomeExpectation::RuntimeError, Some(OutcomeCategory::RuntimeError)) => true,
        (OutcomeExpectation::ProtocolError, Some(OutcomeCategory::ProtocolError)) => true,
        _ => false,
    };

    CaseReport {
        case_id: format!("case_{index}"),
        fixture: fixture.to_string(),
        line_number,
        sql: sql.to_string(),
        expected_outcome: expected,
        actual_category: category,
        matched,
        message,
    }
}

fn run_cases_parallel(cases: &[(String, FixtureCase)], jobs: usize) -> Vec<CaseReport> {
    let index = Arc::new(AtomicUsize::new(0));
    let (tx, rx) = mpsc::channel();

    let cases = Arc::new(cases.to_vec());
    let mut handles = Vec::new();

    for _ in 0..jobs.min(cases.len()) {
        let index = Arc::clone(&index);
        let tx = tx.clone();
        let cases = Arc::clone(&cases);
        handles.push(thread::spawn(move || {
            loop {
                let i = index.fetch_add(1, Ordering::SeqCst);
                if i >= cases.len() {
                    break;
                }
                let (ref fixture, ref case) = cases[i];
                let report = run_case(i, fixture, case);
                tx.send((i, report)).ok();
            }
        }));
    }
    drop(tx);

    let mut results: Vec<(usize, CaseReport)> = rx.into_iter().collect();
    for h in handles {
        h.join().ok();
    }
    results.sort_by_key(|(i, _)| *i);
    results.into_iter().map(|(_, r)| r).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_statement_ok() {
        let input = "statement ok\nSELECT 1;\n";
        let cases = parse_fixture(input);
        assert_eq!(cases.len(), 1);
        match &cases[0] {
            FixtureCase::Statement(s) => {
                assert_eq!(s.sql, "SELECT 1;");
                assert_eq!(s.expected_outcome, OutcomeExpectation::Pass);
            }
            _ => panic!("expected statement"),
        }
    }

    #[test]
    fn parses_statement_error() {
        let input = "statement error\nSELEKT 1;\n";
        let cases = parse_fixture(input);
        assert_eq!(cases.len(), 1);
        match &cases[0] {
            FixtureCase::Statement(s) => {
                assert_eq!(s.expected_outcome, OutcomeExpectation::Error);
            }
            _ => panic!("expected statement"),
        }
    }

    #[test]
    fn parses_query_with_expected_rows() {
        let input = "query I\nSELECT 1\n----\n1\n";
        let cases = parse_fixture(input);
        assert_eq!(cases.len(), 1);
        match &cases[0] {
            FixtureCase::Query(q) => {
                assert_eq!(q.sql, "SELECT 1");
                assert_eq!(q.expected_rows, vec!["1"]);
            }
            _ => panic!("expected query"),
        }
    }
}
