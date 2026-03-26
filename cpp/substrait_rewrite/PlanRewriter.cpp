/*
 * Copyright (c) Facebook, Inc. and its affiliates.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 * --------------------------------------------------------------------------
 * Copyright (c) ByteDance Ltd. and/or its affiliates.
 * SPDX-License-Identifier: Apache-2.0
 *
 * This file has been modified by ByteDance Ltd. and/or its affiliates on
 * 2026-03-27.
 *
 * Original file was released under the Apache License 2.0,
 * with the full license text available at:
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * This modified file is released under the same license.
 * --------------------------------------------------------------------------
 */

#include "PlanRewriter.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace bytedance::bolt::tool::cli::substrait_rewrite {
namespace {

constexpr std::array<std::string_view, 5> kAggregateFunctionNames = {
    "count",
    "sum",
    "min",
    "max",
    "avg",
};

struct RewriteContext {
  std::unordered_map<std::string, uint32_t> nameToAnchor;
  std::unordered_map<uint32_t, std::string> anchorToName;
  std::unordered_map<uint32_t, ::substrait::extensions::SimpleExtensionDeclaration_ExtensionFunction*> anchorToExtension;
  std::unordered_map<std::string, uint32_t> aggregateAnchorsByName;
  std::unordered_map<std::string, uint32_t> scalarAnchorsByFingerprint;
  std::vector<std::string> unboundAggregateNames;
  std::size_t nextUnboundAggregateName{0};
  std::vector<uint32_t> missingScalarAnchors;
  std::size_t nextMissingScalarAnchor{0};
};

bool trySetOutputTypeFromArgument(
    const ::substrait::Expression& arg,
    const std::vector<::substrait::Type>& inputTypes,
    ::substrait::Type* outputType);

void normalizeScalarFunction(
    ::substrait::Expression_ScalarFunction* scalarFunction,
    RewriteContext& context);

std::string canonicalFunctionName(std::string_view name) {
  if (name == "to_timestamp_seconds") {
    return "from_unixtime";
  }
  if (name == "add") {
    return "plus";
  }
  if (name == "subtract") {
    return "minus";
  }
  if (name == "equal") {
    return "eq";
  }
  if (name == "not_equal") {
    return "neq";
  }
  return std::string(name);
}

bool isAggregateFunction(std::string_view name) {
  return std::find(
             kAggregateFunctionNames.begin(),
             kAggregateFunctionNames.end(),
             name) != kAggregateFunctionNames.end();
}

std::string aggregateFunctionLookupName(std::string_view name) {
  const auto separator = name.find(':');
  if (separator == std::string_view::npos) {
    return std::string(name);
  }

  const auto baseName = name.substr(0, separator);
  if (isAggregateFunction(baseName)) {
    return std::string(baseName);
  }

  return std::string(name);
}

void collectReadFieldTypes(
    const ::substrait::Rel& rel,
    std::vector<::substrait::Type>* fieldTypes) {
  if (fieldTypes == nullptr) {
    return;
  }

  switch (rel.rel_type_case()) {
    case ::substrait::Rel::kProject: {
      std::vector<::substrait::Type> inputTypes;
      if (rel.project().has_input()) {
        collectReadFieldTypes(rel.project().input(), &inputTypes);
      }
      std::vector<::substrait::Type> expressionTypes;
      expressionTypes.reserve(rel.project().expressions_size());
      for (const auto& expression : rel.project().expressions()) {
        ::substrait::Type expressionType;
        if (trySetOutputTypeFromArgument(expression, inputTypes, &expressionType)) {
          expressionTypes.push_back(expressionType);
        } else {
          expressionTypes.emplace_back();
        }
      }

      fieldTypes->clear();
      if (rel.project().has_common() &&
          rel.project().common().has_emit() &&
          rel.project().common().emit().output_mapping_size() > 0) {
        const auto& outputMapping = rel.project().common().emit().output_mapping();
        const bool looksLikeExpressionOnlyEmit =
            !expressionTypes.empty() &&
            outputMapping.size() == expressionTypes.size() &&
            std::all_of(
                outputMapping.begin(),
                outputMapping.end(),
                [&](int32_t outputIndex) {
                  return outputIndex > 0 &&
                      outputIndex <= static_cast<int32_t>(expressionTypes.size());
                });

        for (const auto outputIndex : rel.project().common().emit().output_mapping()) {
          if (looksLikeExpressionOnlyEmit) {
            fieldTypes->push_back(expressionTypes[outputIndex - 1]);
            continue;
          }

          if (outputIndex >= 0 &&
              outputIndex < static_cast<int32_t>(inputTypes.size())) {
            fieldTypes->push_back(inputTypes[outputIndex]);
            continue;
          }

          const auto combinedExpressionIndex =
              outputIndex - static_cast<int32_t>(inputTypes.size());
          if (combinedExpressionIndex >= 0 &&
              combinedExpressionIndex < static_cast<int32_t>(expressionTypes.size())) {
            fieldTypes->push_back(expressionTypes[combinedExpressionIndex]);
          }
        }
      } else {
        fieldTypes->insert(fieldTypes->end(), inputTypes.begin(), inputTypes.end());
        fieldTypes->insert(
            fieldTypes->end(), expressionTypes.begin(), expressionTypes.end());
      }
      return;
    }
    case ::substrait::Rel::kFilter: {
      if (rel.filter().has_input()) {
        collectReadFieldTypes(rel.filter().input(), fieldTypes);
      }
      return;
    }
    case ::substrait::Rel::kFetch: {
      if (rel.fetch().has_input()) {
        collectReadFieldTypes(rel.fetch().input(), fieldTypes);
      }
      return;
    }
    case ::substrait::Rel::kSort: {
      if (rel.sort().has_input()) {
        collectReadFieldTypes(rel.sort().input(), fieldTypes);
      }
      return;
    }
    case ::substrait::Rel::kAggregate: {
      if (rel.aggregate().has_input()) {
        collectReadFieldTypes(rel.aggregate().input(), fieldTypes);
      }
      return;
    }
    case ::substrait::Rel::kRead: {
      if (!rel.read().has_base_schema()) {
        return;
      }
      const auto& namedSchema = rel.read().base_schema();
      if (!namedSchema.has_struct_()) {
        return;
      }
      fieldTypes->clear();
      fieldTypes->reserve(namedSchema.struct_().types_size());
      for (const auto& type : namedSchema.struct_().types()) {
        fieldTypes->push_back(type);
      }
      return;
    }
    default:
      return;
  }
}

void collectExtensionsAndAnchors(
    ::substrait::Plan& plan,
    RewriteContext& context) {
  uint32_t nextAnchor = 1;
  std::unordered_set<uint32_t> usedAnchors;
  usedAnchors.reserve(plan.extensions_size());

  for (const auto& extension : plan.extensions()) {
    if (!extension.has_extension_function()) {
      continue;
    }
    const auto& extensionFunction = extension.extension_function();
    const auto name = canonicalFunctionName(extensionFunction.name());
    if (name.empty()) {
      continue;
    }
    const auto lookupName = aggregateFunctionLookupName(name);
    const bool aggregate = isAggregateFunction(lookupName);
    const auto anchor = extensionFunction.function_anchor();
    if (anchor == 0) {
      continue;
    }
    context.nameToAnchor[lookupName] = anchor;
    context.anchorToName[anchor] = lookupName;
    context.anchorToExtension[anchor] =
        const_cast<::substrait::extensions::SimpleExtensionDeclaration_ExtensionFunction*>(
            &extensionFunction);
    if (aggregate) {
      context.aggregateAnchorsByName[lookupName] = anchor;
    }
    usedAnchors.insert(anchor);
    nextAnchor = std::max(nextAnchor, anchor + 1);
  }

  auto chooseAnchor = [&](std::string_view name) -> uint32_t {
    const auto lookupName = aggregateFunctionLookupName(name);
    if (auto it = context.nameToAnchor.find(lookupName);
        it != context.nameToAnchor.end()) {
      return it->second;
    }
    uint32_t assigned = nextAnchor;
    ++nextAnchor;
    while (usedAnchors.count(assigned) != 0) {
      ++assigned;
    }
    usedAnchors.insert(assigned);
    context.nameToAnchor[lookupName] = assigned;
    context.anchorToName[assigned] = lookupName;
    return assigned;
  };

  for (auto& extension : *plan.mutable_extensions()) {
    if (!extension.has_extension_function()) {
      continue;
    }
    auto* extensionFunction = extension.mutable_extension_function();
    const auto name = canonicalFunctionName(extensionFunction->name());
    if (name.empty()) {
      continue;
    }
    const auto lookupName = aggregateFunctionLookupName(name);
    const bool aggregate = isAggregateFunction(lookupName);
    extensionFunction->set_name(name);
    const auto finalAnchor = chooseAnchor(name);
    if (extensionFunction->function_anchor() == 0) {
      if (aggregate) {
        context.unboundAggregateNames.push_back(lookupName);
      } else {
        context.missingScalarAnchors.push_back(finalAnchor);
      }
    }
    extensionFunction->set_function_anchor(finalAnchor);
    context.nameToAnchor[lookupName] = finalAnchor;
    context.anchorToName[finalAnchor] = lookupName;
    context.anchorToExtension[finalAnchor] = extensionFunction;
    if (aggregate) {
      context.aggregateAnchorsByName[lookupName] = finalAnchor;
    }
  }
}

bool isLikelyCountMeasure(const ::substrait::AggregateFunction& measure) {
  if (measure.arguments().size() != 1) {
    return false;
  }
  const auto& arg = measure.arguments(0).value();
  if (!arg.has_literal()) {
    return false;
  }
  return arg.literal().has_i64() && arg.literal().i64() == 1;
}

bool isSupportedAggregateMeasure(
    const ::substrait::AggregateFunction& measure,
    RewriteContext& context,
    std::string_view* functionName) {
  if (functionName == nullptr) {
    return false;
  }

  if (measure.function_reference() != 0) {
    const auto it = context.anchorToName.find(measure.function_reference());
    if (it == context.anchorToName.end()) {
      return false;
    }

    const auto& name = it->second;
    if (!isAggregateFunction(name)) {
      return false;
    }

    *functionName = name;
    return true;
  }

  if (isLikelyCountMeasure(measure)) {
    const auto it = context.aggregateAnchorsByName.find("count");
    if (it == context.aggregateAnchorsByName.end()) {
      return false;
    }

    *functionName = "count";
    return true;
  }

  if (context.unboundAggregateNames.size() == 1) {
    const auto& name = context.unboundAggregateNames.front();
    if (!isAggregateFunction(name)) {
      return false;
    }
    *functionName = name;
    return true;
  }

  if (context.nextUnboundAggregateName < context.unboundAggregateNames.size()) {
    const auto& name =
        context.unboundAggregateNames[context.nextUnboundAggregateName++];
    if (!isAggregateFunction(name)) {
      return false;
    }
    *functionName = name;
    return true;
  }

  return false;
}

bool isSimpleSelection(const ::substrait::Expression& expression) {
  return expression.has_selection() && expression.selection().has_direct_reference() &&
      expression.selection().direct_reference().has_struct_field();
}

bool isSimpleAggregateArgument(const ::substrait::Expression& expression) {
  return expression.has_literal() || isSimpleSelection(expression);
}

std::optional<std::string> substraitTypeSignature(
    const ::substrait::Type& type) {
  switch (type.kind_case()) {
    case ::substrait::Type::kBool:
      return "bool";
    case ::substrait::Type::kI8:
      return "i8";
    case ::substrait::Type::kI16:
      return "i16";
    case ::substrait::Type::kI32:
      return "i32";
    case ::substrait::Type::kI64:
      return "i64";
    case ::substrait::Type::kFp32:
      return "fp32";
    case ::substrait::Type::kFp64:
      return "fp64";
    case ::substrait::Type::kString:
      return "str";
    case ::substrait::Type::kDate:
      return "date";
    default:
      return std::nullopt;
  }
}

std::optional<std::string> inferExpressionTypeSignature(
    const ::substrait::Expression& expression,
    const std::vector<::substrait::Type>& inputTypes) {
  if (expression.has_cast()) {
    return substraitTypeSignature(expression.cast().type());
  }
  if (expression.has_literal()) {
    const auto& literal = expression.literal();
    if (literal.has_boolean()) {
      return "bool";
    }
    if (literal.has_i8()) {
      return "i8";
    }
    if (literal.has_i16()) {
      return "i16";
    }
    if (literal.has_i32()) {
      return "i32";
    }
    if (literal.has_i64()) {
      return "i64";
    }
    if (literal.has_fp32()) {
      return "fp32";
    }
    if (literal.has_fp64()) {
      return "fp64";
    }
    if (literal.has_string()) {
      return "str";
    }
    return std::nullopt;
  }
  if (!expression.has_selection()) {
    return std::nullopt;
  }
  const auto& selection = expression.selection();
  if (!selection.has_direct_reference() ||
      !selection.direct_reference().has_struct_field()) {
    return std::nullopt;
  }
  const auto field = selection.direct_reference().struct_field().field();
  if (field < 0 || field >= static_cast<int>(inputTypes.size())) {
    return std::nullopt;
  }
  return substraitTypeSignature(inputTypes[field]);
}

std::optional<std::string> literalStringValue(
    const ::substrait::Expression& expression) {
  if (!expression.has_literal() || !expression.literal().has_string()) {
    return std::nullopt;
  }
  return expression.literal().string();
}

std::string expressionFingerprint(const ::substrait::Expression& expression);

std::string scalarFunctionFingerprint(
    const ::substrait::Expression_ScalarFunction& scalarFunction) {
  std::string fingerprint{"sf("};
  fingerprint += std::to_string(scalarFunction.arguments_size());
  for (const auto& argument : scalarFunction.arguments()) {
    fingerprint.push_back('|');
    fingerprint += expressionFingerprint(argument.value());
  }
  fingerprint.push_back(')');
  return fingerprint;
}

std::string literalFingerprint(const ::substrait::Expression_Literal& literal) {
  if (literal.has_null()) {
    return "null";
  }
  if (literal.has_boolean()) {
    return literal.boolean() ? "bool:true" : "bool:false";
  }
  if (literal.has_i8()) {
    return "i8:" + std::to_string(literal.i8());
  }
  if (literal.has_i16()) {
    return "i16:" + std::to_string(literal.i16());
  }
  if (literal.has_i32()) {
    return "i32:" + std::to_string(literal.i32());
  }
  if (literal.has_i64()) {
    return "i64:" + std::to_string(literal.i64());
  }
  if (literal.has_fp32()) {
    return "fp32:" + std::to_string(literal.fp32());
  }
  if (literal.has_fp64()) {
    return "fp64:" + std::to_string(literal.fp64());
  }
  if (literal.has_string()) {
    return "string:" + literal.string();
  }
  if (literal.has_var_char()) {
    return "varchar:" + literal.var_char().value();
  }
  if (literal.has_fixed_char()) {
    return "char:" + literal.fixed_char();
  }
  if (literal.has_date()) {
    return "date:" + std::to_string(literal.date());
  }
  if (literal.has_timestamp()) {
    return "timestamp:" + std::to_string(literal.timestamp());
  }
  return "literal:unknown";
}

std::string expressionFingerprint(const ::substrait::Expression& expression) {
  if (expression.has_literal()) {
    return "lit(" + literalFingerprint(expression.literal()) + ")";
  }
  if (expression.has_selection()) {
    const auto& selection = expression.selection();
    if (selection.has_direct_reference() &&
        selection.direct_reference().has_struct_field()) {
      return "sel(" +
          std::to_string(selection.direct_reference().struct_field().field()) +
          ")";
    }
    return "sel(unknown)";
  }
  if (expression.has_scalar_function()) {
    return scalarFunctionFingerprint(expression.scalar_function());
  }
  if (expression.has_cast()) {
    std::string fingerprint{"cast("};
    fingerprint += expressionFingerprint(expression.cast().input());
    fingerprint += "->";
    if (const auto typeSig = substraitTypeSignature(expression.cast().type());
        typeSig.has_value()) {
      fingerprint += *typeSig;
    } else {
      fingerprint += "unknown";
    }
    fingerprint.push_back(')');
    return fingerprint;
  }
  if (expression.has_if_then()) {
    return "ifthen(" + std::to_string(expression.if_then().ifs_size()) + ")";
  }
  return "expr:unknown";
}

bool isBooleanPredicateFunction(std::string_view functionName) {
  return functionName == "and" || functionName == "eq" ||
      functionName == "neq" ||
      functionName == "like" || functionName == "lt" ||
      functionName == "lte" || functionName == "gt" ||
      functionName == "gte";
}

bool isIntegralTypeSignature(std::string_view signature) {
  return signature == "i8" || signature == "i16" || signature == "i32" ||
      signature == "i64";
}

bool isStringTypeSignature(std::string_view signature) {
  return signature == "str";
}

bool isComparisonFunction(std::string_view functionName) {
  return functionName == "eq" || functionName == "neq" ||
      functionName == "lt" || functionName == "lte" ||
      functionName == "gt" || functionName == "gte";
}

void wrapExpressionInI64Cast(::substrait::Expression* expression);
void wrapExpressionInStringCast(::substrait::Expression* expression);

void normalizeIntegralBinaryArguments(
    std::string_view functionName,
    ::substrait::Expression_ScalarFunction* scalarFunction) {
  if (scalarFunction == nullptr || scalarFunction->arguments_size() != 2) {
    return;
  }

  if (!(functionName == "plus" || functionName == "minus" ||
        isComparisonFunction(functionName))) {
    return;
  }

  const auto lhsSignature =
      inferExpressionTypeSignature(scalarFunction->arguments(0).value(), {});
  const auto rhsSignature =
      inferExpressionTypeSignature(scalarFunction->arguments(1).value(), {});

  const auto lhsKnownNonIntegral =
      lhsSignature.has_value() && !isIntegralTypeSignature(*lhsSignature);
  const auto rhsKnownNonIntegral =
      rhsSignature.has_value() && !isIntegralTypeSignature(*rhsSignature);
  if (lhsKnownNonIntegral || rhsKnownNonIntegral) {
    return;
  }

  const auto lhsIntegral =
      lhsSignature.has_value() && isIntegralTypeSignature(*lhsSignature);
  const auto rhsIntegral =
      rhsSignature.has_value() && isIntegralTypeSignature(*rhsSignature);
  if (!lhsIntegral && !rhsIntegral) {
    return;
  }

  wrapExpressionInI64Cast(scalarFunction->mutable_arguments(0)->mutable_value());
  wrapExpressionInI64Cast(scalarFunction->mutable_arguments(1)->mutable_value());
  if (functionName == "plus" || functionName == "minus") {
    scalarFunction->mutable_output_type()->mutable_i64()->set_nullability(
        ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
  }
}

void ensureBooleanOutputType(::substrait::Expression_ScalarFunction* scalarFunction) {
  if (scalarFunction == nullptr || scalarFunction->has_output_type()) {
    return;
  }
  scalarFunction->mutable_output_type()->mutable_bool_()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
}

void ensureI32OutputType(::substrait::Expression_ScalarFunction* scalarFunction) {
  if (scalarFunction == nullptr || scalarFunction->has_output_type()) {
    return;
  }
  scalarFunction->mutable_output_type()->mutable_i32()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
}

void ensureI64OutputType(::substrait::Expression_ScalarFunction* scalarFunction) {
  if (scalarFunction == nullptr || scalarFunction->has_output_type()) {
    return;
  }
  scalarFunction->mutable_output_type()->mutable_i64()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
}

void ensureStringOutputType(
    ::substrait::Expression_ScalarFunction* scalarFunction) {
  if (scalarFunction == nullptr || scalarFunction->has_output_type()) {
    return;
  }
  auto* outputType = scalarFunction->mutable_output_type()->mutable_string();
  outputType->set_type_variation_reference(2);
  outputType->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
}

void wrapExpressionInFp64Cast(::substrait::Expression* expression) {
  if (expression == nullptr) {
    return;
  }

  ::substrait::Expression input;
  input.Swap(expression);

  auto* cast = expression->mutable_cast();
  cast->mutable_input()->Swap(&input);
  cast->mutable_type()->mutable_fp64()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
}

void wrapExpressionInI64Cast(::substrait::Expression* expression) {
  if (expression == nullptr) {
    return;
  }

  ::substrait::Expression input;
  input.Swap(expression);

  auto* cast = expression->mutable_cast();
  cast->mutable_input()->Swap(&input);
  cast->mutable_type()->mutable_i64()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
}

void wrapExpressionInStringCast(::substrait::Expression* expression) {
  if (expression == nullptr) {
    return;
  }

  ::substrait::Expression input;
  input.Swap(expression);

  auto* cast = expression->mutable_cast();
  cast->mutable_input()->Swap(&input);
  cast->mutable_type()->mutable_string()->set_type_variation_reference(2);
  cast->mutable_type()->mutable_string()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
}

void renameExtension(
    RewriteContext& context,
    uint32_t anchor,
    std::string_view name) {
  if (anchor == 0 || name.empty()) {
    return;
  }

  context.nameToAnchor[std::string(name)] = anchor;
  context.anchorToName[anchor] = std::string(name);

  const auto extensionIt = context.anchorToExtension.find(anchor);
  if (extensionIt != context.anchorToExtension.end() &&
      extensionIt->second != nullptr) {
    extensionIt->second->set_name(std::string(name));
  }
}

std::optional<std::string> datePartToFunctionName(std::string_view part) {
  std::string normalizedPart{part};
  std::transform(
      normalizedPart.begin(),
      normalizedPart.end(),
      normalizedPart.begin(),
      [](unsigned char ch) { return std::tolower(ch); });
  if (
      normalizedPart == "minute" || normalizedPart == "hour" ||
      normalizedPart == "second" || normalizedPart == "day" ||
      normalizedPart == "month" || normalizedPart == "year") {
    return normalizedPart;
  }
  return std::nullopt;
}

std::optional<uint32_t> findMissingScalarAnchorByName(
    const RewriteContext& context,
    const std::vector<std::string_view>& candidateNames) {
  for (const auto anchor : context.missingScalarAnchors) {
    const auto nameIt = context.anchorToName.find(anchor);
    if (nameIt == context.anchorToName.end()) {
      continue;
    }
    if (std::find(
            candidateNames.begin(),
            candidateNames.end(),
            nameIt->second) != candidateNames.end()) {
      return anchor;
    }
  }
  return std::nullopt;
}

std::optional<uint32_t> findSingleMatchingScalarAnchorByName(
    const RewriteContext& context,
    const std::vector<std::string_view>& candidateNames) {
  std::optional<uint32_t> matchedAnchor;
  for (const auto anchor : context.missingScalarAnchors) {
    const auto nameIt = context.anchorToName.find(anchor);
    if (nameIt == context.anchorToName.end()) {
      continue;
    }
    if (std::find(
            candidateNames.begin(),
            candidateNames.end(),
            nameIt->second) == candidateNames.end()) {
      continue;
    }
    if (matchedAnchor.has_value() && *matchedAnchor != anchor) {
      return std::nullopt;
    }
    matchedAnchor = anchor;
  }
  return matchedAnchor;
}

std::optional<uint32_t> findSingleExistingScalarAnchorByName(
    const RewriteContext& context,
    const std::vector<std::string_view>& candidateNames) {
  std::optional<uint32_t> matchedAnchor;
  for (const auto& [anchor, name] : context.anchorToName) {
    if (isAggregateFunction(name)) {
      continue;
    }
    if (std::find(candidateNames.begin(), candidateNames.end(), name) ==
        candidateNames.end()) {
      continue;
    }
    if (matchedAnchor.has_value() && *matchedAnchor != anchor) {
      return std::nullopt;
    }
    matchedAnchor = anchor;
  }
  return matchedAnchor;
}

std::optional<uint32_t> pickMissingScalarAnchor(
    const ::substrait::Expression_ScalarFunction& scalarFunction,
    const RewriteContext& context) {
  if (scalarFunction.arguments_size() == 1) {
    if (auto anchor = findMissingScalarAnchorByName(
            context, {"from_unixtime", "to_timestamp_seconds"})) {
      return anchor;
    }
  }

  if (scalarFunction.arguments_size() == 2) {
    if (auto anchor = findSingleExistingScalarAnchorByName(
            context, {"plus", "add", "minus", "subtract"})) {
      return anchor;
    }

    if (const auto part = literalStringValue(scalarFunction.arguments(0).value());
        part.has_value()) {
      if (const auto targetName = datePartToFunctionName(*part);
          targetName.has_value()) {
        if (auto anchor = findMissingScalarAnchorByName(
                context, {"date_part", *targetName})) {
          return anchor;
        }
      }
    }

    if (auto anchor = findSingleMatchingScalarAnchorByName(
            context, {"eq", "equal", "neq", "not_equal", "like"})) {
      return anchor;
    }

    if (auto anchor = findSingleMatchingScalarAnchorByName(
            context, {"plus", "add", "minus", "subtract"})) {
      return anchor;
    }
  }

  if (context.missingScalarAnchors.size() == 1) {
    return context.missingScalarAnchors.front();
  }

  return std::nullopt;
}

bool hasStringLikeArgument(
    const ::substrait::Expression_ScalarFunction& scalarFunction) {
  for (const auto& argument : scalarFunction.arguments()) {
    if (const auto signature =
            inferExpressionTypeSignature(argument.value(), {});
        signature.has_value() && isStringTypeSignature(*signature)) {
      return true;
    }
    if (literalStringValue(argument.value()).has_value()) {
      return true;
    }
  }
  return false;
}

void normalizeStringUnaryArgument(
    std::string_view functionName,
    ::substrait::Expression_ScalarFunction* scalarFunction) {
  if (scalarFunction == nullptr || scalarFunction->arguments_size() != 1) {
    return;
  }
  if (functionName != "length") {
    return;
  }
  wrapExpressionInStringCast(scalarFunction->mutable_arguments(0)->mutable_value());
}

void normalizeStringLeadingArgument(
    std::string_view functionName,
    ::substrait::Expression_ScalarFunction* scalarFunction) {
  if (scalarFunction == nullptr || scalarFunction->arguments_size() < 1) {
    return;
  }
  if (functionName != "regexp_replace") {
    return;
  }
  wrapExpressionInStringCast(scalarFunction->mutable_arguments(0)->mutable_value());
}

void normalizeStringBinaryArguments(
    std::string_view functionName,
    ::substrait::Expression_ScalarFunction* scalarFunction) {
  if (scalarFunction == nullptr || scalarFunction->arguments_size() != 2) {
    return;
  }
  if (!(functionName == "eq" || functionName == "neq" || functionName == "like")) {
    return;
  }
  if (!hasStringLikeArgument(*scalarFunction)) {
    return;
  }
  wrapExpressionInStringCast(scalarFunction->mutable_arguments(0)->mutable_value());
  wrapExpressionInStringCast(scalarFunction->mutable_arguments(1)->mutable_value());
}

void normalizeKnownScalarOutputType(
    std::string_view functionName,
    ::substrait::Expression_ScalarFunction* scalarFunction) {
  if (functionName == "regexp_replace") {
    ensureStringOutputType(scalarFunction);
    return;
  }
  if (
      functionName == "length" || functionName == "char_length" ||
      functionName == "character_length" || functionName == "bit_length" ||
      functionName == "octet_length") {
    ensureI64OutputType(scalarFunction);
  }
}

int32_t estimateOutputColumnCount(const ::substrait::Rel& rel) {
  switch (rel.rel_type_case()) {
    case ::substrait::Rel::kProject: {
      if (rel.project().has_common() && rel.project().common().has_emit()) {
        return rel.project().common().emit().output_mapping_size();
      }
      return estimateOutputColumnCount(rel.project().input()) +
          rel.project().expressions_size();
    }
    case ::substrait::Rel::kFilter:
      return estimateOutputColumnCount(rel.filter().input());
    case ::substrait::Rel::kFetch:
      return estimateOutputColumnCount(rel.fetch().input());
    case ::substrait::Rel::kSort:
      return estimateOutputColumnCount(rel.sort().input());
    case ::substrait::Rel::kAggregate:
      return rel.aggregate().grouping_expressions_size() + rel.aggregate().measures_size();
    case ::substrait::Rel::kRead: {
      if (rel.read().has_base_schema() && rel.read().base_schema().has_struct_()) {
        return rel.read().base_schema().struct_().types_size();
      }
      return 0;
    }
    default:
      return 0;
  }
}

::substrait::Expression makeSelectionExpression(int32_t fieldIndex) {
  ::substrait::Expression expression;
  auto* selection = expression.mutable_selection();
  selection->mutable_root_reference();
  selection->mutable_direct_reference()->mutable_struct_field()->set_field(fieldIndex);
  return expression;
}

void normalizeExpression(
    ::substrait::Expression* expression,
    RewriteContext& context) {
  if (expression == nullptr) {
    return;
  }

  if (expression->has_scalar_function()) {
    normalizeScalarFunction(expression->mutable_scalar_function(), context);
    return;
  }

  if (expression->has_cast()) {
    normalizeExpression(expression->mutable_cast()->mutable_input(), context);
    return;
  }

  if (expression->has_if_then()) {
    auto* ifThen = expression->mutable_if_then();
    for (auto& clause : *ifThen->mutable_ifs()) {
      normalizeExpression(clause.mutable_if_(), context);
      normalizeExpression(clause.mutable_then(), context);
    }
    if (ifThen->has_else_()) {
      normalizeExpression(ifThen->mutable_else_(), context);
    }
    return;
  }

  if (expression->has_switch_expression()) {
    auto* switchExpression = expression->mutable_switch_expression();
    if (switchExpression->has_match()) {
      normalizeExpression(switchExpression->mutable_match(), context);
    }
    for (auto& clause : *switchExpression->mutable_ifs()) {
      normalizeExpression(clause.mutable_then(), context);
    }
    if (switchExpression->has_else_()) {
      normalizeExpression(switchExpression->mutable_else_(), context);
    }
    return;
  }

  if (expression->has_singular_or_list()) {
    auto* singularOrList = expression->mutable_singular_or_list();
    if (singularOrList->has_value()) {
      normalizeExpression(singularOrList->mutable_value(), context);
    }
    for (auto& option : *singularOrList->mutable_options()) {
      normalizeExpression(&option, context);
    }
    return;
  }

  if (expression->has_multi_or_list()) {
    auto* multiOrList = expression->mutable_multi_or_list();
    for (auto& value : *multiOrList->mutable_value()) {
      normalizeExpression(&value, context);
    }
    for (auto& option : *multiOrList->mutable_options()) {
      for (auto& field : *option.mutable_fields()) {
        normalizeExpression(&field, context);
      }
    }
  }
}

void remapReadProjectionSelections(
    ::substrait::Expression* expression,
    const ::substrait::ReadRel& readRel) {
  if (expression == nullptr) {
    return;
  }

  if (readRel.has_projection() && readRel.projection().has_select()) {
    const auto projectedFieldCount =
        readRel.projection().select().struct_items_size();
    std::function<bool(const ::substrait::Expression&)> hasOutOfRangeSelection =
        [&](const ::substrait::Expression& candidate) -> bool {
      if (candidate.has_selection()) {
        const auto& selection = candidate.selection();
        if (selection.has_direct_reference() &&
            selection.direct_reference().has_struct_field()) {
          const auto field =
              selection.direct_reference().struct_field().field();
          return field < 0 || field >= projectedFieldCount;
        }
        return false;
      }
      if (candidate.has_scalar_function()) {
        for (const auto& argument : candidate.scalar_function().arguments()) {
          if (hasOutOfRangeSelection(argument.value())) {
            return true;
          }
        }
        return false;
      }
      if (candidate.has_cast()) {
        return hasOutOfRangeSelection(candidate.cast().input());
      }
      if (candidate.has_if_then()) {
        for (const auto& clause : candidate.if_then().ifs()) {
          if (hasOutOfRangeSelection(clause.if_()) ||
              hasOutOfRangeSelection(clause.then())) {
            return true;
          }
        }
        return candidate.if_then().has_else_() &&
            hasOutOfRangeSelection(candidate.if_then().else_());
      }
      return false;
    };

    if (hasOutOfRangeSelection(*expression)) {
      return;
    }
  }

  if (expression->has_selection()) {
    auto* selection = expression->mutable_selection();
    if (selection->has_root_reference() &&
        selection->has_direct_reference() &&
        selection->direct_reference().has_struct_field() &&
        readRel.has_projection() &&
        readRel.projection().has_select()) {
      auto* structField = selection->mutable_direct_reference()->mutable_struct_field();
      const auto projectedField = structField->field();
      const auto& select = readRel.projection().select();
      if (projectedField >= 0 && projectedField < select.struct_items_size()) {
        structField->set_field(select.struct_items(projectedField).field());
      }
    }
    return;
  }

  if (expression->has_scalar_function()) {
    auto* scalar = expression->mutable_scalar_function();
    for (auto& argument : *scalar->mutable_arguments()) {
      remapReadProjectionSelections(argument.mutable_value(), readRel);
    }
    return;
  }

  if (expression->has_cast()) {
    remapReadProjectionSelections(expression->mutable_cast()->mutable_input(), readRel);
  }
}

const ::substrait::ReadRel* findProjectedReadInput(const ::substrait::Rel& rel) {
  switch (rel.rel_type_case()) {
    case ::substrait::Rel::kRead:
      return &rel.read();
    case ::substrait::Rel::kFilter:
      return rel.filter().has_input()
          ? findProjectedReadInput(rel.filter().input())
          : nullptr;
    case ::substrait::Rel::kFetch:
      return rel.fetch().has_input()
          ? findProjectedReadInput(rel.fetch().input())
          : nullptr;
    case ::substrait::Rel::kSort:
      return rel.sort().has_input()
          ? findProjectedReadInput(rel.sort().input())
          : nullptr;
    default:
      return nullptr;
  }
}

void normalizeReadRel(
    ::substrait::ReadRel* readRel,
    RewriteContext& context) {
  if (readRel == nullptr) {
    return;
  }

  if (readRel->has_filter()) {
    remapReadProjectionSelections(readRel->mutable_filter(), *readRel);
    normalizeExpression(readRel->mutable_filter(), context);
  }

  if (readRel->has_best_effort_filter()) {
    remapReadProjectionSelections(readRel->mutable_best_effort_filter(), *readRel);
    normalizeExpression(readRel->mutable_best_effort_filter(), context);
  }
}

void remapSelectionsForProjectedReadInput(
    ::substrait::Expression* expression,
    const ::substrait::Rel& inputRel) {
  if (expression == nullptr) {
    return;
  }

  if (const auto* readRel = findProjectedReadInput(inputRel);
      readRel != nullptr) {
    remapReadProjectionSelections(expression, *readRel);
  }
}

void normalizeScalarFunction(
    ::substrait::Expression_ScalarFunction* scalarFunction,
    RewriteContext& context) {
  if (scalarFunction == nullptr) {
    return;
  }

  for (auto& argument : *scalarFunction->mutable_arguments()) {
    normalizeExpression(argument.mutable_value(), context);
  }

  if (scalarFunction->function_reference() == 0) {
    const auto fingerprint = scalarFunctionFingerprint(*scalarFunction);
    const auto cachedAnchorIt =
        context.scalarAnchorsByFingerprint.find(fingerprint);
    if (cachedAnchorIt != context.scalarAnchorsByFingerprint.end()) {
      scalarFunction->set_function_reference(cachedAnchorIt->second);
    } else
    if (const auto anchor = pickMissingScalarAnchor(*scalarFunction, context)) {
      scalarFunction->set_function_reference(*anchor);
      context.scalarAnchorsByFingerprint.emplace(fingerprint, *anchor);
    }
  }

  const auto functionReference = scalarFunction->function_reference();
  if (functionReference == 0) {
    return;
  }

  const auto anchorNameIt = context.anchorToName.find(functionReference);
  if (anchorNameIt == context.anchorToName.end()) {
    return;
  }

  const auto& functionName = anchorNameIt->second;
  const auto isBooleanPredicate = isBooleanPredicateFunction(functionName);
  normalizeStringUnaryArgument(functionName, scalarFunction);
  normalizeStringLeadingArgument(functionName, scalarFunction);
  normalizeStringBinaryArguments(functionName, scalarFunction);
  if (isBooleanPredicate) {
    ensureBooleanOutputType(scalarFunction);
  }
  normalizeKnownScalarOutputType(functionName, scalarFunction);
  normalizeIntegralBinaryArguments(functionName, scalarFunction);
  if (isBooleanPredicate) {
    return;
  }
  if (functionName == "from_unixtime" && scalarFunction->arguments_size() == 1) {
    auto* value = scalarFunction->mutable_arguments(0)->mutable_value();
    const auto signature = inferExpressionTypeSignature(*value, {});
    if (!signature.has_value() || *signature != "fp64") {
      wrapExpressionInFp64Cast(value);
    }
    return;
  }

  if (functionName == "minus" && scalarFunction->arguments_size() == 2) {
    return;
  }

  if (functionName != "date_part" || scalarFunction->arguments_size() != 2) {
    return;
  }

  const auto part = literalStringValue(scalarFunction->arguments(0).value());
  if (!part.has_value()) {
    return;
  }

  const auto targetName = datePartToFunctionName(*part);
  if (!targetName.has_value()) {
    return;
  }

  auto targetAnchorIt = context.nameToAnchor.find(*targetName);
  uint32_t targetAnchor =
      (targetAnchorIt == context.nameToAnchor.end()) ? functionReference : targetAnchorIt->second;
  if (targetAnchor == 0) {
    return;
  }

  renameExtension(context, targetAnchor, *targetName);
  scalarFunction->set_function_reference(targetAnchor);

  ::substrait::Expression extractedArgument;
  extractedArgument.Swap(scalarFunction->mutable_arguments(1)->mutable_value());
  scalarFunction->clear_arguments();
  auto* arg = scalarFunction->add_arguments();
  arg->mutable_value()->Swap(&extractedArgument);
  scalarFunction->mutable_output_type()->mutable_i64()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED);

  return;
}

void materializeGroupingExpressions(
    ::substrait::AggregateRel* aggregateRel,
    RewriteContext& context) {
  if (aggregateRel == nullptr || !aggregateRel->has_input()) {
    return;
  }

  bool needsProject = false;
  for (auto& grouping : *aggregateRel->mutable_groupings()) {
    for (auto& groupingExpression : *grouping.mutable_grouping_expressions()) {
      remapSelectionsForProjectedReadInput(
          &groupingExpression, aggregateRel->input());
      if (!isSimpleSelection(groupingExpression)) {
        needsProject = true;
        break;
      }
    }
    if (needsProject) {
      break;
    }
  }
  if (!needsProject) {
    return;
  }

  const auto inputColumnCount = estimateOutputColumnCount(aggregateRel->input());
  if (inputColumnCount <= 0) {
    return;
  }

  ::substrait::Rel originalInput;
  originalInput.Swap(aggregateRel->mutable_input());

  ::substrait::ProjectRel projectRel;
  projectRel.mutable_input()->Swap(&originalInput);

  for (int32_t field = 0; field < inputColumnCount; ++field) {
    auto selection = makeSelectionExpression(field);
    projectRel.add_expressions()->CopyFrom(selection);
  }

  int32_t nextField = inputColumnCount;
  for (auto& grouping : *aggregateRel->mutable_groupings()) {
    for (auto& groupingExpression : *grouping.mutable_grouping_expressions()) {
      if (isSimpleSelection(groupingExpression)) {
        continue;
      }
      normalizeExpression(&groupingExpression, context);
      auto* materialized = projectRel.add_expressions();
      materialized->CopyFrom(groupingExpression);
      auto selection = makeSelectionExpression(nextField);
      groupingExpression.CopyFrom(selection);
      ++nextField;
    }
  }

  aggregateRel->clear_grouping_expressions();
  for (const auto& grouping : aggregateRel->groupings()) {
    for (const auto& groupingExpression : grouping.grouping_expressions()) {
      aggregateRel->add_grouping_expressions()->CopyFrom(groupingExpression);
    }
  }

  auto* emit = projectRel.mutable_common()->mutable_emit();
  emit->clear_output_mapping();
  for (int index = 0; index < projectRel.expressions_size(); ++index) {
    emit->add_output_mapping(inputColumnCount + index);
  }

  aggregateRel->mutable_input()->mutable_project()->Swap(&projectRel);
}

void materializeAggregateArguments(
    ::substrait::AggregateRel* aggregateRel,
    RewriteContext& context) {
  if (aggregateRel == nullptr || !aggregateRel->has_input()) {
    return;
  }

  std::vector<::substrait::Type> inputTypes;
  collectReadFieldTypes(aggregateRel->input(), &inputTypes);

  for (auto& measure : *aggregateRel->mutable_measures()) {
    if (!measure.has_measure()) {
      continue;
    }
    for (auto& argument : *measure.mutable_measure()->mutable_arguments()) {
      remapSelectionsForProjectedReadInput(
          argument.mutable_value(), aggregateRel->input());
    }
  }

  auto aggregateContext = context;
  bool needsProject = false;
  for (const auto& measure : aggregateRel->measures()) {
    if (!measure.has_measure()) {
      continue;
    }
    std::string_view functionName;
    const auto isSupported =
        isSupportedAggregateMeasure(measure.measure(), aggregateContext, &functionName);
    for (const auto& argument : measure.measure().arguments()) {
      const auto signature = inferExpressionTypeSignature(argument.value(), inputTypes);
      if (!isSimpleAggregateArgument(argument.value()) ||
          (isSupported && functionName != "count" &&
           signature.has_value() &&
           (*signature == "i8" || *signature == "i16" || *signature == "i32" ||
            *signature == "i64"))) {
        needsProject = true;
        break;
      }
    }
    if (needsProject) {
      break;
    }
  }
  if (!needsProject) {
    return;
  }

  const auto inputColumnCount = estimateOutputColumnCount(aggregateRel->input());
  if (inputColumnCount <= 0) {
    return;
  }

  aggregateContext = context;

  ::substrait::Rel originalInput;
  originalInput.Swap(aggregateRel->mutable_input());

  ::substrait::ProjectRel projectRel;
  projectRel.mutable_input()->Swap(&originalInput);

  for (int32_t field = 0; field < inputColumnCount; ++field) {
    auto selection = makeSelectionExpression(field);
    projectRel.add_expressions()->CopyFrom(selection);
  }

  int32_t nextField = inputColumnCount;
  for (auto& measure : *aggregateRel->mutable_measures()) {
    if (!measure.has_measure()) {
      continue;
    }
    std::string_view functionName;
    const auto isSupported =
        isSupportedAggregateMeasure(measure.measure(), aggregateContext, &functionName);
    for (auto& argument : *measure.mutable_measure()->mutable_arguments()) {
      auto* value = argument.mutable_value();
      remapSelectionsForProjectedReadInput(value, aggregateRel->input());
      normalizeExpression(value, context);
      const auto signature = inferExpressionTypeSignature(*value, inputTypes);
      if (isSupported && functionName == "avg" && signature.has_value() &&
          (*signature == "i8" || *signature == "i16" || *signature == "i32" ||
           *signature == "i64")) {
        wrapExpressionInFp64Cast(value);
      }
      if (isSimpleAggregateArgument(*value)) {
        continue;
      }
      auto* materialized = projectRel.add_expressions();
      materialized->CopyFrom(*value);
      auto selection = makeSelectionExpression(nextField);
      value->CopyFrom(selection);
      ++nextField;
    }
  }

  auto* emit = projectRel.mutable_common()->mutable_emit();
  emit->clear_output_mapping();
  for (int index = 0; index < projectRel.expressions_size(); ++index) {
    emit->add_output_mapping(inputColumnCount + index);
  }

  aggregateRel->mutable_input()->mutable_project()->Swap(&projectRel);
}

void annotateAggregateFunctionSignatures(
    ::substrait::AggregateRel* aggregateRel,
    RewriteContext& context) {
  if (aggregateRel == nullptr) {
    return;
  }

  auto signatureContext = context;

  std::vector<::substrait::Type> inputTypes;
  collectReadFieldTypes(aggregateRel->input(), &inputTypes);

  for (auto& measure : *aggregateRel->mutable_measures()) {
    if (!measure.has_measure()) {
      continue;
    }

    std::string_view functionName;
    if (!isSupportedAggregateMeasure(
            measure.measure(), signatureContext, &functionName)) {
      continue;
    }

    if (functionName == "count" || measure.measure().arguments_size() != 1) {
      continue;
    }

    uint32_t anchor = measure.measure().function_reference();
    if (anchor == 0) {
      const auto it = context.aggregateAnchorsByName.find(std::string(functionName));
      if (it == context.aggregateAnchorsByName.end()) {
        continue;
      }
      anchor = it->second;
    }

    const auto signature = inferExpressionTypeSignature(
        measure.measure().arguments(0).value(), inputTypes);
    if (!signature.has_value()) {
      continue;
    }

    const auto extensionIt = context.anchorToExtension.find(anchor);
    if (extensionIt == context.anchorToExtension.end() ||
        extensionIt->second == nullptr) {
      continue;
    }

    auto* extension = extensionIt->second;
    if (extension->name().find(':') != std::string::npos) {
      continue;
    }
    extension->set_name(std::string(functionName) + ":" + *signature);
  }
}

void setNumericOutputType(
    const ::substrait::Type& sourceType,
    ::substrait::Type* outputType) {
  *outputType = sourceType;
}

bool trySetOutputTypeFromArgument(
    const ::substrait::Expression& arg,
    const std::vector<::substrait::Type>& inputTypes,
    ::substrait::Type* outputType) {
  if (arg.has_literal()) {
    const auto& literal = arg.literal();
    if (literal.has_i64()) {
      outputType->mutable_i64()->set_nullability(
          ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
      return true;
    }
    if (literal.has_i32()) {
      outputType->mutable_i32()->set_nullability(
          ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
      return true;
    }
    if (literal.has_i16()) {
      outputType->mutable_i16()->set_nullability(
          ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
      return true;
    }
    if (literal.has_fp64()) {
      outputType->mutable_fp64()->set_nullability(
          ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
      return true;
    }
    if (literal.has_fp32()) {
      outputType->mutable_fp32()->set_nullability(
          ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
      return true;
    }
    if (literal.has_string()) {
      outputType->mutable_string()->set_type_variation_reference(2);
      outputType->mutable_string()->set_nullability(
          ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
      return true;
    }
    if (literal.has_boolean()) {
      outputType->mutable_bool_()->set_nullability(
          ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
      return true;
    }
    return false;
  }

  if (arg.has_selection()) {
    const auto& selection = arg.selection();
    if (!selection.has_direct_reference() ||
        !selection.direct_reference().has_struct_field()) {
      return false;
    }
    const auto field = selection.direct_reference().struct_field().field();
    if (field < 0 || field >= static_cast<int>(inputTypes.size())) {
      return false;
    }
    *outputType = inputTypes[field];
    return true;
  }

  if (arg.has_cast()) {
    *outputType = arg.cast().type();
    return true;
  }

  if (arg.has_scalar_function() && arg.scalar_function().has_output_type()) {
    *outputType = arg.scalar_function().output_type();
    return true;
  }

  return false;
}

void setAggregateOutputType(
    uint32_t functionReference,
    const std::vector<::substrait::Type>& inputTypes,
    const ::substrait::AggregateFunction& measure,
    const RewriteContext& context,
    ::substrait::Type* outputType) {
  if (outputType == nullptr) {
    return;
  }
  const auto it = context.anchorToName.find(functionReference);
  const auto& functionName = (it == context.anchorToName.end())
      ? std::string_view{}
      : std::string_view(it->second);

  if (functionName == "count") {
    outputType->mutable_i64()->set_nullability(
        ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
    return;
  }
  if (functionName == "avg") {
    outputType->mutable_fp64()->set_nullability(
        ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
    return;
  }
  if (!measure.arguments().empty() &&
      trySetOutputTypeFromArgument(
          measure.arguments(0).value(), inputTypes, outputType)) {
      return;
  }

  if (
      functionName == "sum" || functionName == "min" || functionName == "max") {
    outputType->mutable_fp64()->set_nullability(
        ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
    return;
  }

  outputType->mutable_i64()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
}

void rewriteAggregateMeausres(
    ::substrait::AggregateRel* aggregateRel,
    RewriteContext& context) {
  if (aggregateRel == nullptr) {
    return;
  }
  std::vector<::substrait::Type> inputTypes;
  collectReadFieldTypes(aggregateRel->input(), &inputTypes);

  std::unordered_map<uint32_t, std::size_t> usedCount;
  usedCount.reserve(aggregateRel->measures_size());

  for (int index = 0; index < aggregateRel->measures_size(); ++index) {
    const auto& measure = aggregateRel->measures(index);
    if (!measure.has_measure()) {
      continue;
    }
    if (measure.measure().function_reference() != 0) {
      ++usedCount[measure.measure().function_reference()];
    }
  }

  for (int index = 0; index < aggregateRel->measures_size(); ++index) {
    if (!aggregateRel->measures(index).has_measure()) {
      continue;
    }
    auto* measure = aggregateRel->mutable_measures(index)->mutable_measure();
    for (auto& argument : *measure->mutable_arguments()) {
      remapSelectionsForProjectedReadInput(
          argument.mutable_value(), aggregateRel->input());
      normalizeExpression(argument.mutable_value(), context);
    }
    if (aggregateRel->measures(index).has_filter()) {
      remapSelectionsForProjectedReadInput(
          aggregateRel->mutable_measures(index)->mutable_filter(),
          aggregateRel->input());
      normalizeExpression(
          aggregateRel->mutable_measures(index)->mutable_filter(), context);
      continue;
    }

    std::string_view functionName;
    if (!isSupportedAggregateMeasure(*measure, context, &functionName)) {
      continue;
    }

    if (functionName == "count" && isLikelyCountMeasure(*measure)) {
      measure->clear_arguments();
    }

    if (measure->function_reference() == 0) {
      const auto anchorIt = context.aggregateAnchorsByName.find(
          std::string(functionName));
      if (anchorIt == context.aggregateAnchorsByName.end()) {
        continue;
      }
      measure->set_function_reference(anchorIt->second);
      ++usedCount[anchorIt->second];
    }

    measure->set_phase(
        ::substrait::AGGREGATION_PHASE_INITIAL_TO_RESULT);
    if (!measure->has_output_type() || functionName == "avg") {
      setAggregateOutputType(
          measure->function_reference(),
          inputTypes,
          *measure,
          context,
          measure->mutable_output_type());
    }
  }
}

void rewriteRel(
    ::substrait::Rel* rel,
    RewriteContext& context) {
  if (rel == nullptr) {
    return;
  }
  switch (rel->rel_type_case()) {
    case ::substrait::Rel::kProject:
      for (auto& expression : *rel->mutable_project()->mutable_expressions()) {
        remapSelectionsForProjectedReadInput(
            &expression, rel->project().input());
        normalizeExpression(&expression, context);
      }
      rewriteRel(rel->mutable_project()->mutable_input(), context);
      return;
    case ::substrait::Rel::kFilter:
      if (rel->filter().has_input()) {
        remapSelectionsForProjectedReadInput(
            rel->mutable_filter()->mutable_condition(), rel->filter().input());
      }
      normalizeExpression(rel->mutable_filter()->mutable_condition(), context);
      rewriteRel(rel->mutable_filter()->mutable_input(), context);
      return;
    case ::substrait::Rel::kFetch:
      rewriteRel(rel->mutable_fetch()->mutable_input(), context);
      return;
    case ::substrait::Rel::kSort:
      for (auto& sortField : *rel->mutable_sort()->mutable_sorts()) {
        remapSelectionsForProjectedReadInput(
            sortField.mutable_expr(), rel->sort().input());
        normalizeExpression(sortField.mutable_expr(), context);
      }
      rewriteRel(rel->mutable_sort()->mutable_input(), context);
      return;
    case ::substrait::Rel::kAggregate:
      materializeGroupingExpressions(rel->mutable_aggregate(), context);
      materializeAggregateArguments(rel->mutable_aggregate(), context);
      annotateAggregateFunctionSignatures(rel->mutable_aggregate(), context);
      rewriteAggregateMeausres(rel->mutable_aggregate(), context);
      rewriteRel(rel->mutable_aggregate()->mutable_input(), context);
      return;
    case ::substrait::Rel::kRead:
      normalizeReadRel(rel->mutable_read(), context);
      return;
    case ::substrait::Rel::REL_TYPE_NOT_SET:
    default:
      return;
  }
}

} // namespace

void PlanRewriter::rewrite(::substrait::Plan& plan) {
  RewriteContext context;
  collectExtensionsAndAnchors(plan, context);
  for (auto& relation : *plan.mutable_relations()) {
    switch (relation.rel_type_case()) {
      case ::substrait::PlanRel::kRoot:
        rewriteRel(relation.mutable_root()->mutable_input(), context);
        break;
      case ::substrait::PlanRel::kRel:
        rewriteRel(relation.mutable_rel(), context);
        break;
      default:
        break;
    }
  }
}

} // namespace bytedance::bolt::tool::cli::substrait_rewrite
