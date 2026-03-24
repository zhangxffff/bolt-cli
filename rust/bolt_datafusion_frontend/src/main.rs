use std::io::{self, Read};

#[tokio::main(flavor = "current_thread")]
async fn main() {
    let mut request = String::new();
    io::stdin()
        .read_to_string(&mut request)
        .expect("failed to read stdin");

    match bolt_datafusion_frontend::handle_request_json(&request).await {
        Ok(response) => println!("{response}"),
        Err(error) => {
            let response = serde_json::json!({
                "status": "error",
                "planner": "datafusion-substrait",
                "message": error,
            });
            eprintln!("{response}");
            std::process::exit(1);
        }
    }
}
