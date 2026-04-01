use std::process;

use clap::Parser;

use bolt_cli::error::CliError;
use bolt_cli::pipeline;

#[derive(Parser)]
#[command(name = "bolt-cli", about = "SQL execution via Bolt engine")]
struct Args {
    /// SQL statement to execute.
    sql: String,

    /// Table binding in name=path format. Repeatable.
    #[arg(long = "table", value_parser = parse_table_binding)]
    tables: Vec<bolt_frontend::TableBinding>,

    /// Output format: table or json.
    #[arg(long, default_value = "table")]
    format: String,

    /// Include Substrait plan JSON in output.
    #[arg(long)]
    dump_substrait: bool,
}

fn parse_table_binding(s: &str) -> Result<bolt_frontend::TableBinding, String> {
    let pos = s
        .find('=')
        .ok_or_else(|| format!("Invalid table binding '{s}'. Expected <name>=<path>."))?;
    if pos == 0 || pos + 1 >= s.len() {
        return Err(format!(
            "Invalid table binding '{s}'. Expected <name>=<path>."
        ));
    }
    Ok(bolt_frontend::TableBinding {
        name: s[..pos].to_string(),
        path: s[pos + 1..].to_string(),
    })
}

fn main() {
    let args = Args::parse();

    let rt = tokio::runtime::Builder::new_current_thread()
        .enable_all()
        .build()
        .expect("failed to create tokio runtime");

    let result = rt.block_on(pipeline::run(
        &args.sql,
        &args.tables,
        &args.format,
        args.dump_substrait,
    ));

    match result {
        Ok(output) => {
            print!("{output}");
        }
        Err(err) => {
            print!("{}", err.to_json_response());
            process::exit(1);
        }
    }
}
