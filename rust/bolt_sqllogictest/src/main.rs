use std::env;
use std::process;

fn main() {
    let args: Vec<String> = env::args().collect();
    let parsed = match parse_args(&args[1..]) {
        Ok(a) => a,
        Err(e) => {
            eprintln!("Error: {e}");
            eprintln!("Usage: bolt_sqllogictest --fixture <path> [--jobs <n>]");
            process::exit(2);
        }
    };

    let report = match bolt_sqllogictest::run_fixtures(&parsed.fixture, parsed.jobs) {
        Ok(r) => r,
        Err(e) => {
            eprintln!("Error: {e}");
            process::exit(1);
        }
    };

    println!(
        "{}",
        serde_json::to_string_pretty(&report).expect("report should serialize")
    );

    if report.summary.failed_cases > 0 {
        process::exit(1);
    }
}

struct RunArgs {
    fixture: String,
    jobs: usize,
}

fn parse_args(args: &[String]) -> Result<RunArgs, String> {
    let mut fixture = None;
    let mut jobs = 1usize;
    let mut i = 0;
    while i < args.len() {
        match args[i].as_str() {
            "--fixture" => {
                i += 1;
                fixture = Some(
                    args.get(i)
                        .ok_or("Missing value for --fixture")?
                        .clone(),
                );
            }
            "--jobs" => {
                i += 1;
                jobs = args
                    .get(i)
                    .ok_or("Missing value for --jobs")?
                    .parse()
                    .map_err(|_| "Invalid --jobs value")?;
            }
            other => return Err(format!("Unknown argument: {other}")),
        }
        i += 1;
    }
    Ok(RunArgs {
        fixture: fixture.ok_or("--fixture is required")?,
        jobs: jobs.clamp(1, 12),
    })
}
