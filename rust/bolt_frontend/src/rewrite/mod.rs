pub mod aggregates;
pub mod extensions;
pub mod functions;
pub mod relations;
pub mod types;

use std::collections::HashMap;

use substrait::proto::Plan;

/// Shared context accumulated during plan rewriting.
pub struct RewriteContext {
    pub name_to_anchor: HashMap<String, u32>,
    pub anchor_to_name: HashMap<u32, String>,
    pub aggregate_anchors_by_name: HashMap<String, u32>,
    pub scalar_anchors_by_fingerprint: HashMap<String, u32>,
    pub unbound_aggregate_names: Vec<String>,
    pub next_unbound_aggregate: usize,
    pub missing_scalar_anchors: Vec<u32>,
    pub next_missing_scalar: usize,
}

impl RewriteContext {
    pub fn new() -> Self {
        Self {
            name_to_anchor: HashMap::new(),
            anchor_to_name: HashMap::new(),
            aggregate_anchors_by_name: HashMap::new(),
            scalar_anchors_by_fingerprint: HashMap::new(),
            unbound_aggregate_names: Vec::new(),
            next_unbound_aggregate: 0,
            missing_scalar_anchors: Vec::new(),
            next_missing_scalar: 0,
        }
    }
}

/// Rewrite a Substrait plan for Bolt engine compatibility.
///
/// This is the top-level entry point that replaces the C++ PlanRewriter.
/// It operates on the protobuf plan in place, applying:
///   1. Extension anchor collection and normalization
///   2. Function name canonicalization
///   3. Type coercion and output type annotation
///   4. Aggregate materialization, signature annotation, and phase setting
///   5. Relation-level structural transformations
pub fn rewrite(plan: &mut Plan) {
    let mut ctx = RewriteContext::new();
    extensions::collect_extensions_and_anchors(plan, &mut ctx);
    for relation in &mut plan.relations {
        if let Some(rel_type) = &mut relation.rel_type {
            match rel_type {
                substrait::proto::plan_rel::RelType::Rel(rel) => {
                    relations::rewrite_rel(rel, &mut ctx);
                }
                substrait::proto::plan_rel::RelType::Root(root) => {
                    if let Some(input) = &mut root.input {
                        relations::rewrite_rel(input, &mut ctx);
                    }
                }
            }
        }
    }
}
