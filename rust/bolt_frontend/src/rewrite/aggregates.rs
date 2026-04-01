use substrait::proto::aggregate_rel::Measure;
use substrait::proto::r#type::Kind;
use substrait::proto::{AggregateRel, Type};

use super::extensions::is_aggregate_function;
use super::functions::normalize_expression;
use super::types;
use super::RewriteContext;

/// Materialize complex grouping expressions by inserting a ProjectRel above the
/// aggregate input. Simple field selections stay as-is; complex expressions are
/// moved to the project and replaced with selections into the project output.
pub fn materialize_grouping_expressions(agg: &mut AggregateRel, ctx: &mut RewriteContext) {
    let has_complex = agg.groupings.iter().any(|g| {
        g.grouping_expressions
            .iter()
            .any(|e| !is_simple_selection(e))
    });
    if !has_complex {
        // Normalize grouping expressions in place.
        for grouping in &mut agg.groupings {
            for expr in &mut grouping.grouping_expressions {
                normalize_expression(expr, &[], ctx);
            }
        }
        return;
    }

    // TODO: Insert ProjectRel above input with complex expressions.
    // For now, normalize expressions in place.
    for grouping in &mut agg.groupings {
        for expr in &mut grouping.grouping_expressions {
            normalize_expression(expr, &[], ctx);
        }
    }
}

/// Materialize complex aggregate arguments by inserting a ProjectRel above the
/// aggregate input. Literal and simple-selection arguments stay as-is.
pub fn materialize_aggregate_arguments(agg: &mut AggregateRel, ctx: &mut RewriteContext) {
    let has_complex = agg.measures.iter().any(|m| {
        m.measure.as_ref().map_or(false, |f| {
            f.arguments.iter().any(|a| {
                a.arg_type
                    .as_ref()
                    .map_or(false, |at| match at {
                        substrait::proto::function_argument::ArgType::Value(e) => {
                            !is_simple_aggregate_argument(e)
                        }
                        _ => false,
                    })
            })
        })
    });
    if !has_complex {
        return;
    }

    // TODO: Insert ProjectRel for complex arguments.
    // For now, normalize in place.
    for measure in &mut agg.measures {
        if let Some(ref mut func) = measure.measure {
            for arg in &mut func.arguments {
                if let Some(substrait::proto::function_argument::ArgType::Value(ref mut e)) =
                    arg.arg_type
                {
                    normalize_expression(e, &[], ctx);
                }
            }
        }
    }
}

/// Annotate aggregate function extension names with type signatures.
/// e.g., "sum" → "sum:i64", "avg" → "avg:fp64".
pub fn annotate_aggregate_signatures(agg: &mut AggregateRel, ctx: &mut RewriteContext) {
    for measure in &mut agg.measures {
        if let Some(ref func) = measure.measure {
            let name = ctx
                .anchor_to_name
                .get(&func.function_reference)
                .cloned()
                .unwrap_or_default();

            if !is_aggregate_function(&name) || name == "count" || name.contains(':') {
                continue;
            }

            // Infer type from first argument.
            let sig = func
                .arguments
                .first()
                .and_then(|a| match &a.arg_type {
                    Some(substrait::proto::function_argument::ArgType::Value(e)) => {
                        types::infer_expression_type_signature(e, &[])
                    }
                    _ => None,
                });

            if let Some(sig) = sig {
                let new_name = format!("{name}:{sig}");
                if let Some(anchor) = ctx.name_to_anchor.get(&name).copied() {
                    ctx.anchor_to_name.insert(anchor, new_name);
                }
            }
        }
    }
}

/// Rewrite aggregate measures: set phases, output types, and handle count(1).
pub fn rewrite_aggregate_measures(measures: &mut [Measure], ctx: &mut RewriteContext) {
    for measure in measures.iter_mut() {
        if let Some(ref mut func) = measure.measure {
            let name = ctx
                .anchor_to_name
                .get(&func.function_reference)
                .cloned()
                .unwrap_or_default();
            let base_name = name.split(':').next().unwrap_or(&name);

            // Handle count(1): clear arguments.
            if base_name == "count" && is_likely_count_measure(func) {
                func.arguments.clear();
            }

            // Set phase to INITIAL_TO_RESULT.
            func.phase = substrait::proto::aggregate_function::AggregationPhase::InitialToResult
                as i32;

            // Set output type.
            match base_name {
                "count" => {
                    func.output_type = Some(Type {
                        kind: Some(Kind::I64(substrait::proto::r#type::I64 {
                            nullability: substrait::proto::r#type::Nullability::Required as i32,
                            type_variation_reference: 0,
                        })),
                    });
                }
                "avg" => {
                    func.output_type = Some(Type {
                        kind: Some(Kind::Fp64(substrait::proto::r#type::Fp64 {
                            nullability: substrait::proto::r#type::Nullability::Required as i32,
                            type_variation_reference: 0,
                        })),
                    });
                }
                _ => {
                    // For sum/min/max: infer from first argument or default.
                    if func.output_type.is_none() {
                        func.output_type = Some(Type {
                            kind: Some(Kind::Fp64(substrait::proto::r#type::Fp64 {
                                nullability: substrait::proto::r#type::Nullability::Required
                                    as i32,
                                type_variation_reference: 0,
                            })),
                        });
                    }
                }
            }

            // Normalize argument expressions.
            for arg in &mut func.arguments {
                if let Some(substrait::proto::function_argument::ArgType::Value(ref mut e)) =
                    arg.arg_type
                {
                    normalize_expression(e, &[], ctx);
                }
            }
        }
    }
}

fn is_simple_selection(expr: &substrait::proto::Expression) -> bool {
    matches!(
        expr.rex_type,
        Some(substrait::proto::expression::RexType::Selection(_))
    )
}

fn is_simple_aggregate_argument(expr: &substrait::proto::Expression) -> bool {
    matches!(
        expr.rex_type,
        Some(substrait::proto::expression::RexType::Literal(_))
            | Some(substrait::proto::expression::RexType::Selection(_))
    )
}

fn is_likely_count_measure(func: &substrait::proto::AggregateFunction) -> bool {
    if func.arguments.len() != 1 {
        return false;
    }
    match &func.arguments[0].arg_type {
        Some(substrait::proto::function_argument::ArgType::Value(expr)) => match &expr.rex_type {
            Some(substrait::proto::expression::RexType::Literal(lit)) => {
                matches!(
                    lit.literal_type,
                    Some(substrait::proto::expression::literal::LiteralType::I64(1))
                )
            }
            _ => false,
        },
        _ => false,
    }
}
