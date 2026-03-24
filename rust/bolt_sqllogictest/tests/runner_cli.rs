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

fn write_stub_cli(test_dir: &TestDir) -> PathBuf {
    let script_path = test_dir.path.join("fake-bolt-cli.sh");
    fs::write(
        &script_path,
        r#"#!/bin/sh
printf '%s\n' '{"status":"ok","planner":"datafusion-substrait","message":"planned"}'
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
        fs::set_permissions(&script_path, permissions)
            .expect("stub cli should be executable");
    }

    script_path
}

#[test]
fn binary_runs_fixture_and_prints_machine_readable_report() {
    let test_dir = TestDir::new();
    let cli_path = write_stub_cli(&test_dir);
    let fixture_path =
        PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("fixtures").join("smoke.slt");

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
    assert_eq!(report["results"][0]["expected_category"], "pass");
    assert_eq!(report["results"][0]["actual_category"], "pass");
    assert_eq!(report["results"][0]["matched"], true);
}
