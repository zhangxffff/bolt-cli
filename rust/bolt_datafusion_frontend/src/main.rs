use std::io::{self, Read};

fn main() {
    let mut request = String::new();
    io::stdin()
        .read_to_string(&mut request)
        .expect("failed to read stdin");

    let response = serde_json::json!({
        "status": "stub",
        "message": "bolt_datafusion_frontend foundation stub",
        "request_preview": request.trim(),
    });
    println!("{response}");
}
