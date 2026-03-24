use std::env;
use std::path::PathBuf;
use std::process;

fn main() {
    match run() {
        Ok(exit_code) => process::exit(exit_code),
        Err(message) => {
            eprintln!("{message}");
            process::exit(2);
        }
    }
}

fn run() -> Result<i32, String> {
    let args = parse_args(env::args().skip(1))?;
    let report = bolt_sqllogictest::run_fixture_with_jobs(&args.bolt_cli, &args.fixture, args.jobs)
        .map_err(|error| error.to_string())?;
    println!(
        "{}",
        serde_json::to_string_pretty(&report)
            .map_err(|error| format!("failed to serialize report: {error}"))?
    );
    Ok(if report.summary.failed_cases == 0 {
        0
    } else {
        1
    })
}

struct Args {
    bolt_cli: PathBuf,
    fixture: PathBuf,
    jobs: usize,
}

fn parse_args<I>(mut args: I) -> Result<Args, String>
where
    I: Iterator<Item = String>,
{
    let mut bolt_cli = None;
    let mut fixture = None;
    let mut jobs = 1;

    while let Some(argument) = args.next() {
        match argument.as_str() {
            "--bolt-cli" => {
                let value = args
                    .next()
                    .ok_or_else(|| "missing value for --bolt-cli".to_string())?;
                bolt_cli = Some(PathBuf::from(value));
            }
            "--fixture" => {
                let value = args
                    .next()
                    .ok_or_else(|| "missing value for --fixture".to_string())?;
                fixture = Some(PathBuf::from(value));
            }
            "--jobs" => {
                let value = args
                    .next()
                    .ok_or_else(|| "missing value for --jobs".to_string())?;
                jobs = value
                    .parse::<usize>()
                    .ok()
                    .filter(|jobs| *jobs > 0)
                    .ok_or_else(|| "--jobs must be a positive integer".to_string())?;
            }
            "--help" | "-h" => {
                return Err(
                    "usage: bolt_sqllogictest --bolt-cli <path> --fixture <path> [--jobs <N>]"
                        .to_string(),
                );
            }
            other => {
                return Err(format!("unexpected argument `{other}`"));
            }
        }
    }

    Ok(Args {
        bolt_cli: bolt_cli.ok_or_else(|| "missing required --bolt-cli".to_string())?,
        fixture: fixture.ok_or_else(|| "missing required --fixture".to_string())?,
        jobs,
    })
}
