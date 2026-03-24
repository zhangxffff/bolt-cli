use std::fs;
use std::path::PathBuf;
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
    let fixture_dir = PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .join("fixtures")
        .join("curated");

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
