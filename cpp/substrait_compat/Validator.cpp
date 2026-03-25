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
 * 2026-03-24.
 *
 * Original file was released under the Apache License 2.0,
 * with the full license text available at:
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * This modified file is released under the same license.
 * --------------------------------------------------------------------------
 */

#include "substrait_compat/Validator.h"

#include <fmt/format.h>

namespace bytedance::bolt::tool::cli::substrait_compat {
namespace {

CompatibilityDiagnostic unsupportedRelDiagnostic(
    std::string_view relName,
    std::string_view planPath) {
  return makeCompatibilityDiagnostic(
      fmt::format("unsupported_rel.{}", relName),
      fmt::format(
          "{} relations are not yet supported by the Stage 02 bolt-cli runtime.",
          relName),
      planPath);
}

std::string relTypeName(::substrait::Rel::RelTypeCase relTypeCase) {
  switch (relTypeCase) {
    case ::substrait::Rel::kRead:
      return "read";
    case ::substrait::Rel::kFilter:
      return "filter";
    case ::substrait::Rel::kFetch:
      return "fetch";
    case ::substrait::Rel::kAggregate:
      return "aggregate";
    case ::substrait::Rel::kSort:
      return "sort";
    case ::substrait::Rel::kJoin:
      return "join";
    case ::substrait::Rel::kProject:
      return "project";
    case ::substrait::Rel::kSet:
      return "set";
    case ::substrait::Rel::kExtensionSingle:
      return "extension_single";
    case ::substrait::Rel::kExtensionMulti:
      return "extension_multi";
    case ::substrait::Rel::kExtensionLeaf:
      return "extension_leaf";
    case ::substrait::Rel::kCross:
      return "cross";
    case ::substrait::Rel::kHashJoin:
      return "hash_join";
    case ::substrait::Rel::kMergeJoin:
      return "merge_join";
    case ::substrait::Rel::kExchange:
      return "exchange";
    case ::substrait::Rel::kExpand:
      return "expand";
    case ::substrait::Rel::kWrite:
      return "write";
    case ::substrait::Rel::kDdl:
      return "ddl";
    case ::substrait::Rel::kReference:
      return "reference";
    case ::substrait::Rel::kUpdate:
      return "update";
    case ::substrait::Rel::kNestedLoopJoin:
      return "nested_loop_join";
    case ::substrait::Rel::kWindow:
      return "window";
    case ::substrait::Rel::REL_TYPE_NOT_SET:
      return "missing";
  }
  return "unknown";
}

void validateRel(
    const ::substrait::Rel& rel,
    std::string_view path,
    std::vector<CompatibilityDiagnostic>& diagnostics) {
  switch (rel.rel_type_case()) {
    case ::substrait::Rel::kRead:
      return;
    case ::substrait::Rel::kProject:
      validateRel(rel.project().input(), fmt::format("{}.project.input", path), diagnostics);
      return;
    case ::substrait::Rel::kFetch:
      validateRel(rel.fetch().input(), fmt::format("{}.fetch.input", path), diagnostics);
      return;
    case ::substrait::Rel::kFilter:
      validateRel(rel.filter().input(), fmt::format("{}.filter.input", path), diagnostics);
      return;
    case ::substrait::Rel::kSort:
      validateRel(rel.sort().input(), fmt::format("{}.sort.input", path), diagnostics);
      return;
    case ::substrait::Rel::kAggregate:
      validateRel(
          rel.aggregate().input(),
          fmt::format("{}.aggregate.input", path),
          diagnostics);
      return;
    case ::substrait::Rel::REL_TYPE_NOT_SET:
      diagnostics.emplace_back(
          unsupportedRelDiagnostic("missing", path));
      return;
    default:
      diagnostics.emplace_back(unsupportedRelDiagnostic(
          relTypeName(rel.rel_type_case()),
          fmt::format("{}.{}", path, relTypeName(rel.rel_type_case()))));
      return;
  }
}

void validatePlanRel(
    const ::substrait::PlanRel& planRel,
    std::string_view path,
    std::vector<CompatibilityDiagnostic>& diagnostics) {
  switch (planRel.rel_type_case()) {
    case ::substrait::PlanRel::kRoot:
      validateRel(
          planRel.root().input(), fmt::format("{}.root.input", path), diagnostics);
      return;
    case ::substrait::PlanRel::kRel:
      validateRel(planRel.rel(), fmt::format("{}.rel", path), diagnostics);
      return;
    case ::substrait::PlanRel::REL_TYPE_NOT_SET:
      diagnostics.emplace_back(
          makeCompatibilityDiagnostic(
              "unsupported_plan_rel.missing",
              "Plan relation is missing its rel/root payload.",
              path));
      return;
  }
}

} // namespace

std::vector<CompatibilityDiagnostic> CompatibilityValidator::validate(
    const ::substrait::Plan& plan) const {
  std::vector<CompatibilityDiagnostic> diagnostics;
  for (int index{0}; index < plan.relations_size(); ++index) {
    validatePlanRel(
        plan.relations(index),
        fmt::format("relations[{}]", index),
        diagnostics);
  }
  return diagnostics;
}

} // namespace bytedance::bolt::tool::cli::substrait_compat
