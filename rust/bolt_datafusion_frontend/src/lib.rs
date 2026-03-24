use serde::{Deserialize, Serialize};

#[derive(Debug, Deserialize, Serialize)]
pub struct TableBinding {
    pub name: String,
    pub path: String,
}

#[derive(Debug, Deserialize, Serialize)]
pub struct HelperRequest {
    pub version: u32,
    pub sql: String,
    pub dump_substrait: bool,
    pub tables: Vec<TableBinding>,
}

#[derive(Debug, Serialize)]
pub struct HelperResponse<'a> {
    pub status: &'a str,
    pub planner: &'a str,
    pub message: &'a str,
    pub request: &'a HelperRequest,
}

pub fn handle_request_json(input: &str) -> Result<String, String> {
    let request: HelperRequest =
        serde_json::from_str(input).map_err(|error| format!("invalid request json: {error}"))?;

    serde_json::to_string(&HelperResponse {
        status: "ok",
        planner: "stub",
        message: "bolt_datafusion_frontend stage02 stub",
        request: &request,
    })
    .map_err(|error| format!("failed to serialize helper response: {error}"))
}

#[cfg(test)]
mod tests {
    use serde_json::Value;

    use super::handle_request_json;

    #[test]
    fn echoes_structured_request_fields() {
        let response = handle_request_json(
            r#"{
                "version": 1,
                "sql": "SELECT 1",
                "dump_substrait": true,
                "tables": [
                    {"name": "hits", "path": "/tmp/hits.parquet"},
                    {"name": "users", "path": "/tmp/users.orc"}
                ]
            }"#,
        )
        .expect("structured request should succeed");

        let json: Value =
            serde_json::from_str(&response).expect("response should be valid json");
        assert_eq!("ok", json["status"]);
        assert_eq!("stub", json["planner"]);
        assert_eq!("SELECT 1", json["request"]["sql"]);
        assert_eq!(true, json["request"]["dump_substrait"]);
        assert_eq!("hits", json["request"]["tables"][0]["name"]);
        assert_eq!("/tmp/users.orc", json["request"]["tables"][1]["path"]);
    }
}
