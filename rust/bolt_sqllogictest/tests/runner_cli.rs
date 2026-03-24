use std::fs;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::time::{SystemTime, UNIX_EPOCH};

use serde_json::Value;

struct TestDir {
    path: PathBuf,
}

impl TestDir {
    fn new() -> Self {
        let unique = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .expect("system time should be after epoch")
            .as_nanos();
        let path = std::env::temp_dir().join(format!("bolt-sqllogictest-{unique}"));
        fs::create_dir_all(&path).expect("test dir should be created");
        Self { path }
    }
}

impl Drop for TestDir {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.path);
    }
}

fn write_fixture(test_dir: &TestDir, name: &str, contents: &str) -> PathBuf {
    let fixture_path = test_dir.path.join(name);
    fs::write(&fixture_path, contents).expect("fixture should be written");
    fixture_path
}

fn write_fixture_dir(test_dir: &TestDir, name: &str, fixtures: &[(&str, &str)]) -> PathBuf {
    let fixture_dir = test_dir.path.join(name);
    fs::create_dir_all(&fixture_dir).expect("fixture dir should be created");
    for (fixture_name, contents) in fixtures {
        fs::write(fixture_dir.join(fixture_name), contents).expect("fixture should be written");
    }
    fixture_dir
}

fn write_stub_cli(test_dir: &TestDir) -> PathBuf {
    let script_path = test_dir.path.join("fake-bolt-cli.sh");
    fs::write(
        &script_path,
        r#"#!/bin/sh
sql="$3"
case "$sql" in
  "SELECT 1;")
    printf '%s\n' '{"status":"ok","planner":"datafusion-substrait","message":"planned"}'
    ;;
  "SELECT 1")
    printf '%s\n' '{"status":"ok","planner":"datafusion-substrait","message":"planned"}'
    ;;
  "SELECT 1+2, 3/4, cos(0)")
    printf '%s\n' '{"status":"ok","planner":"datafusion-substrait","message":"planned"}'
    ;;
  "SELECT rowsort_fixture()")
    printf '%s\n' '{"status":"ok","planner":"datafusion-substrait","message":"planned","rows":["2","1"]}'
    ;;
  "SELEKT 1;")
    printf '%s\n' '{"status":"error","category":"unknown_error","planner":"bolt-cli","message":"parse error"}'
    ;;
  "SELECT compatibility_gap();")
    printf '%s\n' '{"status":"error","category":"compatibility_gap","planner":"datafusion-substrait","message":"unsupported aggregate","diagnostics":[{"code":"unsupported_rel.aggregate"}]}'
    ;;
  "SELECT runtime_error();")
    printf '%s\n' '{"status":"error","category":"runtime_error","planner":"bolt-cli","message":"runtime failure"}'
    ;;
  "SELECT protocol_error();")
    printf '%s\n' '{"status":"error","category":"protocol_error","planner":"bolt-cli","message":"helper contract failure"}'
    ;;
  *)
    printf '%s\n' '{"status":"error","category":"unknown_error","planner":"bolt-cli","message":"unexpected sql"}'
    ;;
esac
"#,
    )
    .expect("stub cli should be written");

    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;

        let mut permissions = fs::metadata(&script_path)
            .expect("stub cli metadata should exist")
            .permissions();
        permissions.set_mode(0o755);
        fs::set_permissions(&script_path, permissions).expect("stub cli should be executable");
    }

    script_path
}

fn write_parallel_observing_cli(test_dir: &TestDir) -> PathBuf {
    let script_path = test_dir.path.join("parallel-observing-cli.py");
    fs::write(
        &script_path,
        r#"#!/usr/bin/env python3
import fcntl
import json
import os
import sys
import time


def update_state(state_path: str, delta: int) -> None:
    with open(state_path, "a+", encoding="utf-8") as handle:
        fcntl.flock(handle, fcntl.LOCK_EX)
        handle.seek(0)
        raw = handle.read().strip()
        current, max_seen = (0, 0) if not raw else map(int, raw.split(","))
        current += delta
        max_seen = max(max_seen, current)
        handle.seek(0)
        handle.truncate()
        handle.write(f"{current},{max_seen}")
        handle.flush()
        os.fsync(handle.fileno())
        fcntl.flock(handle, fcntl.LOCK_UN)


sql = sys.argv[3]
state_path = os.environ["BOLT_SQLLOGICTEST_STATE"]
sleep_by_sql = {
    "SELECT slow_a;": 0.30,
    "SELECT slow_b;": 0.10,
    "SELECT slow_c;": 0.20,
}
sleep_secs = sleep_by_sql.get(sql, float(os.environ.get("BOLT_SQLLOGICTEST_SLEEP_SECS", "0")))

update_state(state_path, 1)
try:
    if sleep_secs > 0:
        time.sleep(sleep_secs)
finally:
    update_state(state_path, -1)

print(json.dumps({"status": "ok", "planner": "datafusion-substrait", "message": "planned"}))
"#,
    )
    .expect("stub cli should be written");

    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;

        let mut permissions = fs::metadata(&script_path)
            .expect("stub cli metadata should exist")
            .permissions();
        permissions.set_mode(0o755);
        fs::set_permissions(&script_path, permissions).expect("stub cli should be executable");
    }

    script_path
}

fn initialize_parallel_state(test_dir: &TestDir) -> PathBuf {
    let state_path = test_dir.path.join("parallel-state.txt");
    fs::write(&state_path, "0,0").expect("parallel state should be initialized");
    state_path
}

fn read_max_parallelism(state_path: &Path) -> usize {
    let contents = fs::read_to_string(state_path).expect("parallel state should be readable");
    let (_, max_seen) = contents
        .trim()
        .split_once(',')
        .expect("parallel state should contain current and max");
    max_seen
        .parse::<usize>()
        .expect("parallel max should be numeric")
}

#[test]
fn binary_runs_query_basic_fixture_and_prints_machine_readable_report() {
    let test_dir = TestDir::new();
    let cli_path = write_stub_cli(&test_dir);
    let fixture_path = PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .join("fixtures")
        .join("curated")
        .join("query_basic.slt");

    let binary_path = std::env::var("CARGO_BIN_EXE_bolt_sqllogictest")
        .expect("cargo should provide the bolt_sqllogictest binary path");

    let output = Command::new(binary_path)
        .arg("--bolt-cli")
        .arg(&cli_path)
        .arg("--fixture")
        .arg(&fixture_path)
        .output()
        .expect("binary should run");

    assert!(
        output.status.success(),
        "runner should exit successfully: stdout={}, stderr={}",
        String::from_utf8_lossy(&output.stdout),
        String::from_utf8_lossy(&output.stderr)
    );

    let report: Value =
        serde_json::from_slice(&output.stdout).expect("runner should print valid json");

    assert_eq!(report["fixtures"].as_array().map(Vec::len), Some(1));
    assert_eq!(
        report["fixtures"][0]["fixture"],
        fixture_path.display().to_string()
    );
    assert_eq!(report["fixtures"][0]["summary"]["total_cases"], 2);
    assert_eq!(report["fixtures"][0]["summary"]["passed_cases"], 2);
    assert_eq!(report["fixtures"][0]["summary"]["failed_cases"], 0);
    assert_eq!(report["fixtures"][0]["summary"]["known_failure_cases"], 0);
    assert_eq!(
        report["fixtures"][0]["summary"]["unexpected_failure_cases"],
        0
    );

    assert_eq!(report["summary"]["total_cases"], 2);
    assert_eq!(report["summary"]["passed_cases"], 2);
    assert_eq!(report["summary"]["failed_cases"], 0);
    assert_eq!(report["summary"]["known_failure_cases"], 0);
    assert_eq!(report["summary"]["unexpected_failure_cases"], 0);
    assert_eq!(report["summary"]["category_counts"]["pass"], 2);
    assert_eq!(report["summary"]["category_counts"]["frontend_gap"], 0);
    assert_eq!(report["summary"]["category_counts"]["compatibility_gap"], 0);
    assert_eq!(report["summary"]["category_counts"]["runtime_error"], 0);
    assert_eq!(report["summary"]["category_counts"]["protocol_error"], 0);
    assert_eq!(report["summary"]["category_counts"]["unknown_error"], 0);

    assert_eq!(report["results"].as_array().map(Vec::len), Some(2));
    assert_eq!(
        report["results"][0]["fixture"],
        fixture_path.display().to_string()
    );
    assert_eq!(report["results"][0]["expected_category"], "pass");
    assert_eq!(report["results"][0]["actual_category"], "pass");
    assert_eq!(report["results"][0]["matched"], true);
    assert_eq!(report["results"][0]["sql"], "SELECT 1");

    assert_eq!(report["results"][1]["expected_category"], "pass");
    assert_eq!(report["results"][1]["actual_category"], "pass");
    assert_eq!(report["results"][1]["matched"], true);
    assert_eq!(report["results"][1]["sql"], "SELECT 1+2, 3/4, cos(0)");
}

#[test]
fn binary_runs_query_rowsort_fixture_and_sorts_rows_before_compare() {
    let test_dir = TestDir::new();
    let cli_path = write_stub_cli(&test_dir);
    let fixture_path = PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .join("fixtures")
        .join("curated")
        .join("query_rowsort.slt");

    let binary_path = std::env::var("CARGO_BIN_EXE_bolt_sqllogictest")
        .expect("cargo should provide the bolt_sqllogictest binary path");

    let output = Command::new(binary_path)
        .arg("--bolt-cli")
        .arg(&cli_path)
        .arg("--fixture")
        .arg(&fixture_path)
        .output()
        .expect("binary should run");

    assert!(
        output.status.success(),
        "runner should exit successfully: stdout={}, stderr={}",
        String::from_utf8_lossy(&output.stdout),
        String::from_utf8_lossy(&output.stderr)
    );

    let report: Value =
        serde_json::from_slice(&output.stdout).expect("runner should print valid json");
    assert_eq!(report["summary"]["total_cases"], 1);
    assert_eq!(report["summary"]["passed_cases"], 1);
    assert_eq!(report["summary"]["failed_cases"], 0);
    assert_eq!(report["results"][0]["sql"], "SELECT rowsort_fixture()");
    assert_eq!(report["results"][0]["matched"], true);
}

#[test]
fn binary_rejects_non_positive_jobs() {
    let test_dir = TestDir::new();
    let cli_path = write_stub_cli(&test_dir);
    let fixture_path = PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .join("fixtures")
        .join("smoke.slt");
    let binary_path = std::env::var("CARGO_BIN_EXE_bolt_sqllogictest")
        .expect("cargo should provide the bolt_sqllogictest binary path");

    let output = Command::new(binary_path)
        .arg("--bolt-cli")
        .arg(&cli_path)
        .arg("--fixture")
        .arg(&fixture_path)
        .arg("--jobs")
        .arg("0")
        .output()
        .expect("binary should run");

    assert_eq!(output.status.code(), Some(2));
    assert!(
        String::from_utf8_lossy(&output.stderr).contains("--jobs must be a positive integer"),
        "stderr should explain invalid jobs: stdout={}, stderr={}",
        String::from_utf8_lossy(&output.stdout),
        String::from_utf8_lossy(&output.stderr)
    );
}

#[test]
fn binary_runs_fixture_and_prints_machine_readable_report() {
    let test_dir = TestDir::new();
    let cli_path = write_stub_cli(&test_dir);
    let fixture_path = PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .join("fixtures")
        .join("smoke.slt");

    let binary_path = std::env::var("CARGO_BIN_EXE_bolt_sqllogictest")
        .expect("cargo should provide the bolt_sqllogictest binary path");

    let output = Command::new(binary_path)
        .arg("--bolt-cli")
        .arg(&cli_path)
        .arg("--fixture")
        .arg(&fixture_path)
        .output()
        .expect("binary should run");

    assert!(
        output.status.success(),
        "runner should exit successfully: stdout={}, stderr={}",
        String::from_utf8_lossy(&output.stdout),
        String::from_utf8_lossy(&output.stderr)
    );

    let report: Value =
        serde_json::from_slice(&output.stdout).expect("runner should print valid json");

    assert_eq!(report["fixtures"].as_array().map(Vec::len), Some(1));
    assert_eq!(
        report["fixtures"][0]["fixture"],
        fixture_path.display().to_string()
    );
    assert_eq!(report["fixtures"][0]["summary"]["total_cases"], 5);
    assert_eq!(
        report["results"][0]["fixture"],
        fixture_path.display().to_string()
    );
    assert_eq!(report["summary"]["total_cases"], 5);
    assert_eq!(report["summary"]["passed_cases"], 5);
    assert_eq!(report["summary"]["failed_cases"], 0);
    assert_eq!(report["summary"]["known_failure_cases"], 2);
    assert_eq!(report["summary"]["unexpected_failure_cases"], 0);
    assert_eq!(report["summary"]["category_counts"]["pass"], 1);
    assert_eq!(report["summary"]["category_counts"]["frontend_gap"], 0);
    assert_eq!(report["summary"]["category_counts"]["compatibility_gap"], 1);
    assert_eq!(report["summary"]["category_counts"]["runtime_error"], 1);
    assert_eq!(report["summary"]["category_counts"]["protocol_error"], 1);
    assert_eq!(report["summary"]["category_counts"]["unknown_error"], 1);

    assert_eq!(report["results"][0]["expected_category"], "pass");
    assert_eq!(report["results"][0]["actual_category"], "pass");
    assert_eq!(report["results"][0]["matched"], true);

    assert_eq!(report["results"][1]["expected_category"], "error");
    assert_eq!(report["results"][1]["actual_category"], "unknown_error");
    assert_eq!(report["results"][1]["matched"], true);

    assert_eq!(
        report["results"][2]["expected_category"],
        "compatibility_gap"
    );
    assert_eq!(report["results"][2]["actual_category"], "compatibility_gap");
    assert_eq!(
        report["results"][2]["known_failure"]["reason"],
        "smoke_compatibility_gap"
    );
    assert_eq!(report["results"][2]["known_failure"]["matched"], true);

    assert_eq!(report["results"][4]["expected_category"], "protocol_error");
    assert_eq!(report["results"][4]["actual_category"], "protocol_error");
    assert_eq!(
        report["results"][4]["known_failure"]["reason"],
        "smoke_protocol_error"
    );
    assert_eq!(report["results"][4]["known_failure"]["matched"], true);
}

#[test]
fn binary_runs_fixture_directory_and_reports_per_fixture_summaries() {
    let test_dir = TestDir::new();
    let cli_path = write_stub_cli(&test_dir);
    let source_curated_dir = PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .join("fixtures")
        .join("curated");
    let fixture_dir = test_dir.path.join("curated-smoke");
    fs::create_dir_all(&fixture_dir).expect("fixture dir should be created");
    for fixture_name in ["baseline.slt", "diagnostics.slt", "query_basic.slt"] {
        fs::copy(source_curated_dir.join(fixture_name), fixture_dir.join(fixture_name))
            .expect("fixture should be copied");
    }
    fs::copy(
        source_curated_dir.join("diagnostics.known_failures.json"),
        fixture_dir.join("diagnostics.known_failures.json"),
    )
    .expect("known-failures sidecar should be copied");

    let binary_path = std::env::var("CARGO_BIN_EXE_bolt_sqllogictest")
        .expect("cargo should provide the bolt_sqllogictest binary path");

    let output = Command::new(binary_path)
        .arg("--bolt-cli")
        .arg(&cli_path)
        .arg("--fixture")
        .arg(&fixture_dir)
        .output()
        .expect("binary should run");

    assert!(
        output.status.success(),
        "runner should exit successfully: stdout={}, stderr={}",
        String::from_utf8_lossy(&output.stdout),
        String::from_utf8_lossy(&output.stderr)
    );

    let report: Value =
        serde_json::from_slice(&output.stdout).expect("runner should print valid json");

    assert_eq!(report["fixture"], fixture_dir.display().to_string());
    assert_eq!(report["summary"]["total_cases"], 7);
    assert_eq!(report["summary"]["passed_cases"], 7);
    assert_eq!(report["summary"]["failed_cases"], 0);
    assert_eq!(report["summary"]["known_failure_cases"], 2);
    assert_eq!(report["summary"]["unexpected_failure_cases"], 0);
    assert_eq!(report["summary"]["category_counts"]["pass"], 3);

    assert_eq!(report["fixtures"].as_array().map(Vec::len), Some(3));

    assert_eq!(
        report["fixtures"][0]["fixture"],
        fixture_dir.join("baseline.slt").display().to_string()
    );
    assert_eq!(report["fixtures"][0]["summary"]["total_cases"], 2);
    assert_eq!(report["fixtures"][0]["summary"]["passed_cases"], 2);

    assert_eq!(
        report["fixtures"][1]["fixture"],
        fixture_dir.join("diagnostics.slt").display().to_string()
    );
    assert_eq!(report["fixtures"][1]["summary"]["total_cases"], 3);
    assert_eq!(report["fixtures"][1]["summary"]["known_failure_cases"], 2);
    assert_eq!(
        report["fixtures"][2]["fixture"],
        fixture_dir.join("query_basic.slt").display().to_string()
    );
    assert_eq!(report["fixtures"][2]["summary"]["total_cases"], 2);
    assert_eq!(report["fixtures"][2]["summary"]["passed_cases"], 2);

    assert_eq!(report["results"].as_array().map(Vec::len), Some(7));
    assert_eq!(
        report["results"][0]["fixture"],
        fixture_dir.join("baseline.slt").display().to_string()
    );
    assert_eq!(
        report["results"][2]["fixture"],
        fixture_dir.join("diagnostics.slt").display().to_string()
    );
    assert_eq!(
        report["results"][2]["known_failure"]["reason"],
        "curated_compatibility_gap"
    );
    assert_eq!(
        report["results"][4]["known_failure"]["reason"],
        "curated_protocol_error"
    );
    assert_eq!(
        report["results"][5]["fixture"],
        fixture_dir.join("query_basic.slt").display().to_string()
    );
    assert_eq!(report["results"][5]["sql"], "SELECT 1");
    assert_eq!(report["results"][6]["sql"], "SELECT 1+2, 3/4, cos(0)");
}

#[test]
fn binary_runs_single_fixture_unchanged_with_jobs_flag() {
    let test_dir = TestDir::new();
    let cli_path = write_stub_cli(&test_dir);
    let fixture_path = PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .join("fixtures")
        .join("curated")
        .join("query_basic.slt");
    let binary_path = std::env::var("CARGO_BIN_EXE_bolt_sqllogictest")
        .expect("cargo should provide the bolt_sqllogictest binary path");

    let output = Command::new(binary_path)
        .arg("--bolt-cli")
        .arg(&cli_path)
        .arg("--fixture")
        .arg(&fixture_path)
        .arg("--jobs")
        .arg("4")
        .output()
        .expect("binary should run");

    assert!(
        output.status.success(),
        "runner should exit successfully: stdout={}, stderr={}",
        String::from_utf8_lossy(&output.stdout),
        String::from_utf8_lossy(&output.stderr)
    );

    let report: Value =
        serde_json::from_slice(&output.stdout).expect("runner should print valid json");
    assert_eq!(report["fixtures"].as_array().map(Vec::len), Some(1));
    assert_eq!(
        report["fixtures"][0]["fixture"],
        fixture_path.display().to_string()
    );
    assert_eq!(report["results"].as_array().map(Vec::len), Some(2));
    assert_eq!(report["summary"]["passed_cases"], 2);
}

#[test]
fn binary_runs_fixture_directory_in_parallel_and_merges_output_in_sorted_order() {
    let test_dir = TestDir::new();
    let cli_path = write_parallel_observing_cli(&test_dir);
    let state_path = initialize_parallel_state(&test_dir);
    let fixture_dir = write_fixture_dir(
        &test_dir,
        "parallel-fixtures",
        &[
            ("b.slt", "statement ok\nSELECT slow_b;\n"),
            ("c.slt", "statement ok\nSELECT slow_c;\n"),
            ("a.slt", "statement ok\nSELECT slow_a;\n"),
        ],
    );
    let binary_path = std::env::var("CARGO_BIN_EXE_bolt_sqllogictest")
        .expect("cargo should provide the bolt_sqllogictest binary path");

    let output = Command::new(binary_path)
        .arg("--bolt-cli")
        .arg(&cli_path)
        .arg("--fixture")
        .arg(&fixture_dir)
        .arg("--jobs")
        .arg("3")
        .env("BOLT_SQLLOGICTEST_STATE", &state_path)
        .output()
        .expect("binary should run");

    assert!(
        output.status.success(),
        "runner should exit successfully: stdout={}, stderr={}",
        String::from_utf8_lossy(&output.stdout),
        String::from_utf8_lossy(&output.stderr)
    );

    assert!(
        read_max_parallelism(&state_path) > 1,
        "expected more than one fixture file to run concurrently"
    );

    let report: Value =
        serde_json::from_slice(&output.stdout).expect("runner should print valid json");

    assert_eq!(
        report["fixtures"][0]["fixture"],
        fixture_dir.join("a.slt").display().to_string()
    );
    assert_eq!(
        report["fixtures"][1]["fixture"],
        fixture_dir.join("b.slt").display().to_string()
    );
    assert_eq!(
        report["fixtures"][2]["fixture"],
        fixture_dir.join("c.slt").display().to_string()
    );
    assert_eq!(
        report["results"][0]["fixture"],
        fixture_dir.join("a.slt").display().to_string()
    );
    assert_eq!(
        report["results"][1]["fixture"],
        fixture_dir.join("b.slt").display().to_string()
    );
    assert_eq!(
        report["results"][2]["fixture"],
        fixture_dir.join("c.slt").display().to_string()
    );
}

#[test]
fn binary_caps_directory_parallelism_at_twelve_jobs() {
    let test_dir = TestDir::new();
    let cli_path = write_parallel_observing_cli(&test_dir);
    let state_path = initialize_parallel_state(&test_dir);
    let fixture_specs = (0..13)
        .map(|index| {
            (
                format!("fixture_{index:02}.slt"),
                format!("statement ok\nSELECT {index};\n"),
            )
        })
        .collect::<Vec<_>>();
    let fixture_refs = fixture_specs
        .iter()
        .map(|(name, contents)| (name.as_str(), contents.as_str()))
        .collect::<Vec<_>>();
    let fixture_dir = write_fixture_dir(&test_dir, "capped-fixtures", &fixture_refs);
    let binary_path = std::env::var("CARGO_BIN_EXE_bolt_sqllogictest")
        .expect("cargo should provide the bolt_sqllogictest binary path");

    let output = Command::new(binary_path)
        .arg("--bolt-cli")
        .arg(&cli_path)
        .arg("--fixture")
        .arg(&fixture_dir)
        .arg("--jobs")
        .arg("99")
        .env("BOLT_SQLLOGICTEST_STATE", &state_path)
        .env("BOLT_SQLLOGICTEST_SLEEP_SECS", "0.25")
        .output()
        .expect("binary should run");

    assert!(
        output.status.success(),
        "runner should exit successfully: stdout={}, stderr={}",
        String::from_utf8_lossy(&output.stdout),
        String::from_utf8_lossy(&output.stderr)
    );
    assert_eq!(read_max_parallelism(&state_path), 12);

    let report: Value =
        serde_json::from_slice(&output.stdout).expect("runner should print valid json");
    assert_eq!(report["fixtures"].as_array().map(Vec::len), Some(13));
    assert_eq!(report["results"].as_array().map(Vec::len), Some(13));
}

#[test]
fn binary_preserves_serial_directory_mode_when_jobs_is_one() {
    let test_dir = TestDir::new();
    let cli_path = write_parallel_observing_cli(&test_dir);
    let state_path = initialize_parallel_state(&test_dir);
    let fixture_dir = write_fixture_dir(
        &test_dir,
        "serial-fixtures",
        &[
            ("a.slt", "statement ok\nSELECT slow_a;\n"),
            ("b.slt", "statement ok\nSELECT slow_b;\n"),
            ("c.slt", "statement ok\nSELECT slow_c;\n"),
        ],
    );
    let binary_path = std::env::var("CARGO_BIN_EXE_bolt_sqllogictest")
        .expect("cargo should provide the bolt_sqllogictest binary path");

    let output = Command::new(binary_path)
        .arg("--bolt-cli")
        .arg(&cli_path)
        .arg("--fixture")
        .arg(&fixture_dir)
        .arg("--jobs")
        .arg("1")
        .env("BOLT_SQLLOGICTEST_STATE", &state_path)
        .output()
        .expect("binary should run");

    assert!(
        output.status.success(),
        "runner should exit successfully: stdout={}, stderr={}",
        String::from_utf8_lossy(&output.stdout),
        String::from_utf8_lossy(&output.stderr)
    );
    assert_eq!(read_max_parallelism(&state_path), 1);
}

#[test]
fn binary_reports_runner_side_contract_failures_in_stable_schema() {
    let test_dir = TestDir::new();
    let cli_path = test_dir.path.join("invalid-json-cli.sh");
    fs::write(
        &cli_path,
        r#"#!/bin/sh
printf '%s\n' 'not-json'
"#,
    )
    .expect("stub cli should be written");

    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;

        let mut permissions = fs::metadata(&cli_path)
            .expect("stub cli metadata should exist")
            .permissions();
        permissions.set_mode(0o755);
        fs::set_permissions(&cli_path, permissions).expect("stub cli should be executable");
    }

    let fixture_path = write_fixture(
        &test_dir,
        "contract_failure.slt",
        "statement ok\nSELECT 1;\n",
    );

    let binary_path = std::env::var("CARGO_BIN_EXE_bolt_sqllogictest")
        .expect("cargo should provide the bolt_sqllogictest binary path");

    let output = Command::new(binary_path)
        .arg("--bolt-cli")
        .arg(&cli_path)
        .arg("--fixture")
        .arg(&fixture_path)
        .output()
        .expect("binary should run");

    assert_eq!(output.status.code(), Some(1));

    let report: Value =
        serde_json::from_slice(&output.stdout).expect("runner should print valid json");

    assert_eq!(report["summary"]["total_cases"], 1);
    assert_eq!(report["summary"]["passed_cases"], 0);
    assert_eq!(report["summary"]["failed_cases"], 1);
    assert_eq!(report["summary"]["known_failure_cases"], 0);
    assert_eq!(report["summary"]["unexpected_failure_cases"], 1);
    assert_eq!(report["summary"]["category_counts"]["pass"], 0);
    assert_eq!(report["summary"]["category_counts"]["frontend_gap"], 0);
    assert_eq!(report["summary"]["category_counts"]["compatibility_gap"], 0);
    assert_eq!(report["summary"]["category_counts"]["runtime_error"], 0);
    assert_eq!(report["summary"]["category_counts"]["protocol_error"], 0);
    assert_eq!(report["summary"]["category_counts"]["unknown_error"], 0);

    assert_eq!(report["results"][0]["expected_category"], "pass");
    assert_eq!(report["results"][0]["actual_category"], Value::Null);
    assert_eq!(report["results"][0]["matched"], false);
    assert_eq!(
        report["results"][0]["failure_reason"],
        "invalid_json_contract"
    );
    assert_eq!(report["results"][0]["known_failure"], Value::Null);
}
