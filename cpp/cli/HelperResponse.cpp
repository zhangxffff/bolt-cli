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

#include "HelperResponse.h"
#include "bolt/common/base/Exceptions.h"

#include <folly/json.h>

namespace bytedance::bolt::tool::cli {
namespace {

std::string requireStringField(
    const folly::dynamic& obj,
    std::string_view fieldName) {
  const auto key = std::string(fieldName);
  BOLT_USER_CHECK(
      obj.find(key) != obj.items().end(),
      "Helper response is missing required field '{}'.",
      fieldName);
  const auto& value = obj.at(key);
  BOLT_USER_CHECK(
      value.isString(),
      "Helper response field '{}' must be a string.",
      fieldName);
  return value.asString();
}

std::optional<std::string> extractOptionalStringField(
    const folly::dynamic& obj,
    std::string_view fieldName) {
  const auto key = std::string(fieldName);
  if (obj.find(key) == obj.items().end()) {
    return std::nullopt;
  }

  const auto& value = obj.at(key);
  BOLT_USER_CHECK(
      value.isString(),
      "Helper response field '{}' must be a string when present.",
      fieldName);
  return value.asString();
}

} // namespace

ParsedHelperResponse parseHelperResponseJson(std::string_view json) {
  const auto parsed = folly::parseJson(std::string(json));
  BOLT_USER_CHECK(parsed.isObject(), "Helper response must be a JSON object.");

  ParsedHelperResponse response;
  response.rawJson = std::string(json);
  response.status = requireStringField(parsed, "status");
  response.planner = extractOptionalStringField(parsed, "planner").value_or("");
  response.message = extractOptionalStringField(parsed, "message").value_or("");
  response.substraitPlanBase64 =
      extractOptionalStringField(parsed, "substrait_plan_base64");
  return response;
}

std::string makeProtocolErrorResponse(std::string_view message) {
  folly::dynamic error = folly::dynamic::object;
  error["status"] = "error";
  error["category"] = "protocol_error";
  error["planner"] = "bolt-cli";
  error["message"] = std::string(message);
  return folly::toJson(error) + "\n";
}

} // namespace bytedance::bolt::tool::cli
