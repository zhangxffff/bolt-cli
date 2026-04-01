use substrait::proto::Rel;

use super::aggregates;
use super::functions::normalize_expression;
use super::RewriteContext;

/// Recursively rewrite a relation tree for Bolt compatibility.
pub fn rewrite_rel(rel: &mut Rel, ctx: &mut RewriteContext) {
    let Some(ref mut rel_type) = rel.rel_type else {
        return;
    };

    match rel_type {
        substrait::proto::rel::RelType::Project(project) => {
            // Normalize project expressions.
            for expr in &mut project.expressions {
                normalize_expression(expr, &[], ctx);
            }
            // Recurse into input.
            if let Some(ref mut input) = project.input {
                rewrite_rel(input, ctx);
            }
        }

        substrait::proto::rel::RelType::Filter(filter) => {
            if let Some(ref mut condition) = filter.condition {
                normalize_expression(condition, &[], ctx);
            }
            if let Some(ref mut input) = filter.input {
                rewrite_rel(input, ctx);
            }
        }

        substrait::proto::rel::RelType::Fetch(fetch) => {
            if let Some(ref mut input) = fetch.input {
                rewrite_rel(input, ctx);
            }
        }

        substrait::proto::rel::RelType::Sort(sort) => {
            for field in &mut sort.sorts {
                if let Some(ref mut expr) = field.expr {
                    normalize_expression(expr, &[], ctx);
                }
            }
            if let Some(ref mut input) = sort.input {
                rewrite_rel(input, ctx);
            }
        }

        substrait::proto::rel::RelType::Aggregate(agg) => {
            aggregates::materialize_grouping_expressions(agg, ctx);
            aggregates::materialize_aggregate_arguments(agg, ctx);
            aggregates::annotate_aggregate_signatures(agg, ctx);
            aggregates::rewrite_aggregate_measures(&mut agg.measures, ctx);
            if let Some(ref mut input) = agg.input {
                rewrite_rel(input, ctx);
            }
        }

        substrait::proto::rel::RelType::Read(read) => {
            // Normalize filter expressions on read relations.
            if let Some(ref mut filter) = read.filter {
                normalize_expression(filter, &[], ctx);
            }
            if let Some(ref mut filter) = read.best_effort_filter {
                normalize_expression(filter, &[], ctx);
            }
        }

        // Other relation types pass through without modification.
        _ => {}
    }
}
