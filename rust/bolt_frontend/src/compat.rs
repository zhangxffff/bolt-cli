use serde::Serialize;
use substrait::proto::{Plan, Rel};

#[derive(Debug, Clone, Serialize)]
pub struct Diagnostic {
    pub category: String,
    pub code: String,
    pub message: String,
    pub plan_path: String,
}

/// Validate that a Substrait plan uses only Bolt-supported relation types.
pub fn validate(plan: &Plan) -> Vec<Diagnostic> {
    let mut diagnostics = Vec::new();
    for (i, relation) in plan.relations.iter().enumerate() {
        if let Some(ref rel_type) = relation.rel_type {
            match rel_type {
                substrait::proto::plan_rel::RelType::Rel(rel) => {
                    validate_rel(rel, &format!("relations[{i}]"), &mut diagnostics);
                }
                substrait::proto::plan_rel::RelType::Root(root) => {
                    if let Some(ref input) = root.input {
                        validate_rel(input, &format!("relations[{i}].root.input"), &mut diagnostics);
                    }
                }
            }
        }
    }
    diagnostics
}

fn validate_rel(rel: &Rel, path: &str, diagnostics: &mut Vec<Diagnostic>) {
    let Some(ref rel_type) = rel.rel_type else {
        return;
    };

    match rel_type {
        substrait::proto::rel::RelType::Read(_) => {}
        substrait::proto::rel::RelType::Project(p) => {
            if let Some(ref input) = p.input {
                validate_rel(input, &format!("{path}.project.input"), diagnostics);
            }
        }
        substrait::proto::rel::RelType::Filter(f) => {
            if let Some(ref input) = f.input {
                validate_rel(input, &format!("{path}.filter.input"), diagnostics);
            }
        }
        substrait::proto::rel::RelType::Fetch(f) => {
            if let Some(ref input) = f.input {
                validate_rel(input, &format!("{path}.fetch.input"), diagnostics);
            }
        }
        substrait::proto::rel::RelType::Sort(s) => {
            if let Some(ref input) = s.input {
                validate_rel(input, &format!("{path}.sort.input"), diagnostics);
            }
        }
        substrait::proto::rel::RelType::Aggregate(a) => {
            if let Some(ref input) = a.input {
                validate_rel(input, &format!("{path}.aggregate.input"), diagnostics);
            }
        }

        // Unsupported relation types.
        substrait::proto::rel::RelType::Join(_) => {
            diagnostics.push(Diagnostic {
                category: "compatibility_gap".into(),
                code: "unsupported_rel.join".into(),
                message: "Join relations are not yet supported by the Bolt engine.".into(),
                plan_path: format!("{path}.join"),
            });
        }
        substrait::proto::rel::RelType::Set(_) => {
            diagnostics.push(Diagnostic {
                category: "compatibility_gap".into(),
                code: "unsupported_rel.set".into(),
                message: "Set operations (union, intersect, except) are not yet supported.".into(),
                plan_path: format!("{path}.set"),
            });
        }
        substrait::proto::rel::RelType::Window(_) => {
            diagnostics.push(Diagnostic {
                category: "compatibility_gap".into(),
                code: "unsupported_rel.window".into(),
                message: "Window relations are not yet supported.".into(),
                plan_path: format!("{path}.window"),
            });
        }
        _ => {
            diagnostics.push(Diagnostic {
                category: "compatibility_gap".into(),
                code: "unsupported_rel.unknown".into(),
                message: format!("Unsupported relation type at {path}."),
                plan_path: path.to_string(),
            });
        }
    }
}
