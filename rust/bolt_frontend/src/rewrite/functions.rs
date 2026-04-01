use substrait::proto::expression::ScalarFunction;
use substrait::proto::Expression;

use super::types;
use super::RewriteContext;

/// Canonicalize DataFusion function names to Bolt equivalents.
pub fn canonical_function_name(name: &str) -> String {
    match name {
        "to_timestamp_seconds" => "from_unixtime".to_string(),
        "add" => "plus".to_string(),
        "subtract" => "minus".to_string(),
        "equal" => "eq".to_string(),
        "not_equal" => "neq".to_string(),
        _ => name.to_string(),
    }
}

pub fn is_boolean_predicate(name: &str) -> bool {
    matches!(name, "and" | "or" | "not" | "eq" | "neq" | "like" | "lt" | "lte" | "gt" | "gte")
}

pub fn is_comparison(name: &str) -> bool {
    matches!(name, "eq" | "neq" | "lt" | "lte" | "gt" | "gte")
}

const STRING_LENGTH_FUNCTIONS: &[&str] = &[
    "length",
    "char_length",
    "character_length",
    "bit_length",
    "octet_length",
];

/// Normalize a scalar function: coerce argument types, set output types, and
/// handle special-case transformations (date_part, from_unixtime).
pub fn normalize_scalar_function(
    func: &mut ScalarFunction,
    input_types: &[substrait::proto::Type],
    ctx: &mut RewriteContext,
) {
    // Recursively normalize arguments first.
    for arg in &mut func.arguments {
        if let Some(substrait::proto::function_argument::ArgType::Value(ref mut expr)) =
            arg.arg_type
        {
            normalize_expression(expr, input_types, ctx);
        }
    }

    // Resolve function name from anchor.
    let name = ctx
        .anchor_to_name
        .get(&func.function_reference)
        .cloned()
        .unwrap_or_default();

    // Boolean predicates: ensure bool output type.
    if is_boolean_predicate(&name) {
        types::ensure_bool_output_type(func);
    }

    // String length functions: coerce arg to string, set i64 output.
    if STRING_LENGTH_FUNCTIONS.contains(&name.as_str()) {
        types::wrap_unary_string_arg(func);
        types::ensure_i64_output_type(func);
    }

    // regexp_replace: coerce first arg to string, set string output.
    if name == "regexp_replace" {
        types::wrap_leading_string_arg(func);
        types::ensure_string_output_type(func);
    }

    // Binary comparison/arithmetic: integral coercion.
    if func.arguments.len() == 2
        && (name == "plus" || name == "minus" || is_comparison(&name))
    {
        types::normalize_integral_binary_args(&name, func);
    }

    // String binary comparison: coerce both to string.
    if func.arguments.len() == 2
        && (is_comparison(&name) || name == "like")
        && types::has_string_like_argument(func)
    {
        types::wrap_binary_string_args(func);
    }

    // from_unixtime: coerce arg to fp64.
    if name == "from_unixtime" && func.arguments.len() == 1 {
        if let Some(arg) = func.arguments.first_mut() {
            if let Some(substrait::proto::function_argument::ArgType::Value(ref mut expr)) =
                arg.arg_type
            {
                let sig = types::infer_expression_type_signature(expr, &[]);
                if sig.as_deref() != Some("fp64") {
                    types::wrap_expression_in_fp64_cast(expr);
                }
            }
        }
    }

    // date_part transformation: date_part('year', ts) → year(ts).
    if name == "date_part" && func.arguments.len() == 2 {
        transform_date_part(func, ctx);
    }
}

/// Transform date_part('part', expr) into a single-argument call to the
/// corresponding extractor function (year, month, day, hour, minute, second).
fn transform_date_part(func: &mut ScalarFunction, ctx: &mut RewriteContext) {
    let part_name = func
        .arguments
        .first()
        .and_then(|arg| match &arg.arg_type {
            Some(substrait::proto::function_argument::ArgType::Value(expr)) => {
                types::literal_string_value(expr)
            }
            _ => None,
        })
        .map(|s| s.to_ascii_lowercase());

    let target_function = match part_name.as_deref() {
        Some("year") => "year",
        Some("month") => "month",
        Some("day") => "day",
        Some("hour") => "hour",
        Some("minute") => "minute",
        Some("second") => "second",
        _ => return,
    };

    // Find or assign anchor for the target function.
    let anchor = if let Some(&a) = ctx.name_to_anchor.get(target_function) {
        a
    } else {
        return;
    };

    func.function_reference = anchor;
    // Remove the part-name literal argument, keeping only the timestamp.
    if func.arguments.len() == 2 {
        func.arguments.remove(0);
    }
    types::ensure_i64_output_type(func);
}

/// Recursively normalize an expression tree.
pub fn normalize_expression(
    expr: &mut Expression,
    input_types: &[substrait::proto::Type],
    ctx: &mut RewriteContext,
) {
    if let Some(ref mut rex_type) = expr.rex_type {
        match rex_type {
            substrait::proto::expression::RexType::ScalarFunction(ref mut func) => {
                normalize_scalar_function(func, input_types, ctx);
            }
            substrait::proto::expression::RexType::Cast(ref mut cast) => {
                if let Some(ref mut input) = cast.input {
                    normalize_expression(input, input_types, ctx);
                }
            }
            substrait::proto::expression::RexType::IfThen(ref mut if_then) => {
                for clause in &mut if_then.ifs {
                    if let Some(ref mut cond) = clause.r#if {
                        normalize_expression(cond, input_types, ctx);
                    }
                    if let Some(ref mut then) = clause.then {
                        normalize_expression(then, input_types, ctx);
                    }
                }
                if let Some(ref mut else_expr) = if_then.r#else {
                    normalize_expression(else_expr, input_types, ctx);
                }
            }
            substrait::proto::expression::RexType::SingularOrList(ref mut sol) => {
                if let Some(ref mut value) = sol.value {
                    normalize_expression(value, input_types, ctx);
                }
                for opt in &mut sol.options {
                    normalize_expression(opt, input_types, ctx);
                }
            }
            _ => {}
        }
    }
}
