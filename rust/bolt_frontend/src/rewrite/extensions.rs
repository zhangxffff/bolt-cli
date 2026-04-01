use std::collections::HashSet;

use substrait::proto::extensions::simple_extension_declaration::MappingType;
use substrait::proto::Plan;

use super::functions::canonical_function_name;
use super::RewriteContext;

const AGGREGATE_FUNCTIONS: &[&str] = &["count", "sum", "min", "max", "avg"];

pub fn is_aggregate_function(name: &str) -> bool {
    let base = aggregate_function_lookup_name(name);
    AGGREGATE_FUNCTIONS.contains(&base.as_str())
}

pub fn aggregate_function_lookup_name(name: &str) -> String {
    match name.find(':') {
        Some(pos) => {
            let base = &name[..pos];
            if AGGREGATE_FUNCTIONS.contains(&base) {
                base.to_string()
            } else {
                name.to_string()
            }
        }
        None => name.to_string(),
    }
}

/// Collect all extension function declarations, canonicalize names, and assign
/// anchors. Populates the RewriteContext for use by later rewrite passes.
pub fn collect_extensions_and_anchors(plan: &mut Plan, ctx: &mut RewriteContext) {
    let mut next_anchor: u32 = 1;
    let mut used_anchors = HashSet::new();

    // First pass: collect existing declarations.
    for ext in &plan.extensions {
        if let Some(MappingType::ExtensionFunction(ref func)) = ext.mapping_type {
            let name = canonical_function_name(&func.name);
            if name.is_empty() {
                continue;
            }
            let lookup = aggregate_function_lookup_name(&name);
            let anchor = func.function_anchor;
            if anchor == 0 {
                continue;
            }
            ctx.name_to_anchor.insert(lookup.clone(), anchor);
            ctx.anchor_to_name.insert(anchor, lookup.clone());
            if is_aggregate_function(&lookup) {
                ctx.aggregate_anchors_by_name.insert(lookup, anchor);
            }
            used_anchors.insert(anchor);
            next_anchor = next_anchor.max(anchor + 1);
        }
    }

    let mut choose_anchor = |name: &str| -> u32 {
        let lookup = aggregate_function_lookup_name(name);
        if let Some(&existing) = ctx.name_to_anchor.get(&lookup) {
            return existing;
        }
        let mut assigned = next_anchor;
        next_anchor += 1;
        while used_anchors.contains(&assigned) {
            assigned += 1;
            next_anchor = assigned + 1;
        }
        used_anchors.insert(assigned);
        ctx.name_to_anchor.insert(lookup.clone(), assigned);
        ctx.anchor_to_name.insert(assigned, lookup);
        assigned
    };

    // Second pass: normalize names and assign anchors.
    for ext in &mut plan.extensions {
        if let Some(MappingType::ExtensionFunction(ref mut func)) = ext.mapping_type {
            let name = canonical_function_name(&func.name);
            if name.is_empty() {
                continue;
            }
            let lookup = aggregate_function_lookup_name(&name);
            let is_agg = is_aggregate_function(&lookup);
            func.name = name.clone();
            let final_anchor = choose_anchor(&name);

            if func.function_anchor == 0 {
                if is_agg {
                    ctx.unbound_aggregate_names.push(lookup.clone());
                } else {
                    ctx.missing_scalar_anchors.push(final_anchor);
                }
            }

            func.function_anchor = final_anchor;
            ctx.name_to_anchor.insert(lookup.clone(), final_anchor);
            ctx.anchor_to_name.insert(final_anchor, lookup.clone());
            if is_agg {
                ctx.aggregate_anchors_by_name.insert(lookup, final_anchor);
            }
        }
    }
}
