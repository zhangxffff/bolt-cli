use substrait::proto::expression::{Literal, ScalarFunction};
use substrait::proto::r#type::Kind;
use substrait::proto::{Expression, Type};

/// Infer a short type signature string from an expression.
pub fn infer_expression_type_signature(
    expr: &Expression,
    input_types: &[Type],
) -> Option<String> {
    match expr.rex_type.as_ref()? {
        substrait::proto::expression::RexType::Cast(cast) => {
            substrait_type_signature(cast.r#type.as_ref()?)
        }
        substrait::proto::expression::RexType::Literal(lit) => literal_type_signature(lit),
        substrait::proto::expression::RexType::Selection(sel) => {
            let field = sel
                .reference_type
                .as_ref()
                .and_then(|rt| match rt {
                    substrait::proto::expression::field_reference::ReferenceType::DirectReference(dr) => {
                        dr.reference_type.as_ref().and_then(|r| match r {
                            substrait::proto::expression::reference_segment::ReferenceType::StructField(sf) => Some(sf.field as usize),
                            _ => None,
                        })
                    }
                    _ => None,
                })?;
            if field < input_types.len() {
                substrait_type_signature(&input_types[field])
            } else {
                None
            }
        }
        _ => None,
    }
}

pub fn substrait_type_signature(ty: &Type) -> Option<String> {
    match ty.kind.as_ref()? {
        Kind::Bool(_) => Some("bool".into()),
        Kind::I8(_) => Some("i8".into()),
        Kind::I16(_) => Some("i16".into()),
        Kind::I32(_) => Some("i32".into()),
        Kind::I64(_) => Some("i64".into()),
        Kind::Fp32(_) => Some("fp32".into()),
        Kind::Fp64(_) => Some("fp64".into()),
        Kind::String(_) => Some("str".into()),
        Kind::Date(_) => Some("date".into()),
        _ => None,
    }
}

fn literal_type_signature(lit: &Literal) -> Option<String> {
    match lit.literal_type.as_ref()? {
        substrait::proto::expression::literal::LiteralType::Boolean(_) => Some("bool".into()),
        substrait::proto::expression::literal::LiteralType::I8(_) => Some("i8".into()),
        substrait::proto::expression::literal::LiteralType::I16(_) => Some("i16".into()),
        substrait::proto::expression::literal::LiteralType::I32(_) => Some("i32".into()),
        substrait::proto::expression::literal::LiteralType::I64(_) => Some("i64".into()),
        substrait::proto::expression::literal::LiteralType::Fp32(_) => Some("fp32".into()),
        substrait::proto::expression::literal::LiteralType::Fp64(_) => Some("fp64".into()),
        substrait::proto::expression::literal::LiteralType::String(_) => Some("str".into()),
        _ => None,
    }
}

pub fn literal_string_value(expr: &Expression) -> Option<String> {
    match expr.rex_type.as_ref()? {
        substrait::proto::expression::RexType::Literal(lit) => match lit.literal_type.as_ref()? {
            substrait::proto::expression::literal::LiteralType::String(s) => Some(s.clone()),
            _ => None,
        },
        _ => None,
    }
}

pub fn is_integral_type(sig: &str) -> bool {
    matches!(sig, "i8" | "i16" | "i32" | "i64")
}

fn nullability_required() -> i32 {
    substrait::proto::r#type::Nullability::Required as i32
}

// --- Output type setters ---

pub fn ensure_bool_output_type(func: &mut ScalarFunction) {
    if func.output_type.is_some() {
        return;
    }
    func.output_type = Some(Type {
        kind: Some(Kind::Bool(substrait::proto::r#type::Boolean {
            nullability: nullability_required(),
            type_variation_reference: 0,
        })),
    });
}

pub fn ensure_i64_output_type(func: &mut ScalarFunction) {
    if func.output_type.is_some() {
        return;
    }
    func.output_type = Some(Type {
        kind: Some(Kind::I64(substrait::proto::r#type::I64 {
            nullability: nullability_required(),
            type_variation_reference: 0,
        })),
    });
}

pub fn ensure_string_output_type(func: &mut ScalarFunction) {
    if func.output_type.is_some() {
        return;
    }
    func.output_type = Some(Type {
        kind: Some(Kind::String(substrait::proto::r#type::String {
            nullability: nullability_required(),
            type_variation_reference: 2,
        })),
    });
}

// --- Cast wrappers ---

pub fn wrap_expression_in_fp64_cast(expr: &mut Expression) {
    let input = std::mem::take(expr);
    *expr = Expression {
        rex_type: Some(substrait::proto::expression::RexType::Cast(Box::new(
            substrait::proto::expression::Cast {
                input: Some(Box::new(input)),
                r#type: Some(Type {
                    kind: Some(Kind::Fp64(substrait::proto::r#type::Fp64 {
                        nullability: nullability_required(),
                        type_variation_reference: 0,
                    })),
                }),
                failure_behavior: 0,
            },
        ))),
    };
}

pub fn wrap_expression_in_i64_cast(expr: &mut Expression) {
    let input = std::mem::take(expr);
    *expr = Expression {
        rex_type: Some(substrait::proto::expression::RexType::Cast(Box::new(
            substrait::proto::expression::Cast {
                input: Some(Box::new(input)),
                r#type: Some(Type {
                    kind: Some(Kind::I64(substrait::proto::r#type::I64 {
                        nullability: nullability_required(),
                        type_variation_reference: 0,
                    })),
                }),
                failure_behavior: 0,
            },
        ))),
    };
}

pub fn wrap_expression_in_string_cast(expr: &mut Expression) {
    let input = std::mem::take(expr);
    *expr = Expression {
        rex_type: Some(substrait::proto::expression::RexType::Cast(Box::new(
            substrait::proto::expression::Cast {
                input: Some(Box::new(input)),
                r#type: Some(Type {
                    kind: Some(Kind::String(substrait::proto::r#type::String {
                        nullability: nullability_required(),
                        type_variation_reference: 2,
                    })),
                }),
                failure_behavior: 0,
            },
        ))),
    };
}

// --- Argument coercion helpers ---

pub fn normalize_integral_binary_args(name: &str, func: &mut ScalarFunction) {
    if func.arguments.len() != 2 {
        return;
    }
    if !(name == "plus" || name == "minus" || super::functions::is_comparison(name)) {
        return;
    }

    let lhs_sig = func.arguments[0]
        .arg_type
        .as_ref()
        .and_then(|at| match at {
            substrait::proto::function_argument::ArgType::Value(e) => {
                infer_expression_type_signature(e, &[])
            }
            _ => None,
        });
    let rhs_sig = func.arguments[1]
        .arg_type
        .as_ref()
        .and_then(|at| match at {
            substrait::proto::function_argument::ArgType::Value(e) => {
                infer_expression_type_signature(e, &[])
            }
            _ => None,
        });

    let lhs_known_non_integral = lhs_sig.as_deref().map_or(false, |s| !is_integral_type(s));
    let rhs_known_non_integral = rhs_sig.as_deref().map_or(false, |s| !is_integral_type(s));
    if lhs_known_non_integral || rhs_known_non_integral {
        return;
    }

    let lhs_integral = lhs_sig.as_deref().map_or(false, is_integral_type);
    let rhs_integral = rhs_sig.as_deref().map_or(false, is_integral_type);
    if !lhs_integral && !rhs_integral {
        return;
    }

    for arg in &mut func.arguments {
        if let Some(substrait::proto::function_argument::ArgType::Value(ref mut e)) =
            arg.arg_type
        {
            wrap_expression_in_i64_cast(e);
        }
    }

    if name == "plus" || name == "minus" {
        func.output_type = Some(Type {
            kind: Some(Kind::I64(substrait::proto::r#type::I64 {
                nullability: nullability_required(),
                type_variation_reference: 0,
            })),
        });
    }
}

pub fn has_string_like_argument(func: &ScalarFunction) -> bool {
    func.arguments.iter().any(|arg| {
        arg.arg_type
            .as_ref()
            .and_then(|at| match at {
                substrait::proto::function_argument::ArgType::Value(e) => {
                    infer_expression_type_signature(e, &[])
                }
                _ => None,
            })
            .as_deref()
            == Some("str")
    })
}

pub fn wrap_unary_string_arg(func: &mut ScalarFunction) {
    if let Some(arg) = func.arguments.first_mut() {
        if let Some(substrait::proto::function_argument::ArgType::Value(ref mut e)) =
            arg.arg_type
        {
            wrap_expression_in_string_cast(e);
        }
    }
}

pub fn wrap_leading_string_arg(func: &mut ScalarFunction) {
    wrap_unary_string_arg(func);
}

pub fn wrap_binary_string_args(func: &mut ScalarFunction) {
    for arg in &mut func.arguments {
        if let Some(substrait::proto::function_argument::ArgType::Value(ref mut e)) =
            arg.arg_type
        {
            wrap_expression_in_string_cast(e);
        }
    }
}
