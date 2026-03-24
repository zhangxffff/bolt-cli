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
 * 2026-03-23.
 *
 * Original file was released under the Apache License 2.0,
 * with the full license text available at:
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * This modified file is released under the same license.
 * --------------------------------------------------------------------------
 */

#include "CliRunner.h"
#include "bolt/common/base/Exceptions.h"

#include <cstdint>
#include <filesystem>
#include <iostream>

#include <fmt/format.h>

namespace bytedance::bolt::tool::cli {
namespace {

constexpr std::string_view kTableFormat{"table"};
constexpr std::string_view kJsonFormat{"json"};
constexpr std::string_view kInstalledHelperSuffix{
    "libexec/bolt-cli/bolt_datafusion_frontend"};

bool isSupportedFormat(std::string_view format) {
  return format == kTableFormat || format == kJsonFormat;
}

std::string escapeJsonString(std::string_view value) {
  std::string escaped;
  escaped.reserve(value.size());

  for (const unsigned char ch : value) {
    switch (ch) {
      case '\\':
        escaped += "\\\\";
        break;
      case '"':
        escaped += "\\\"";
        break;
      case '\b':
        escaped += "\\b";
        break;
      case '\f':
        escaped += "\\f";
        break;
      case '\n':
        escaped += "\\n";
        break;
      case '\r':
        escaped += "\\r";
        break;
      case '\t':
        escaped += "\\t";
        break;
      default:
        if (ch < 0x20) {
          escaped += fmt::format("\\u{:04x}", static_cast<std::uint32_t>(ch));
        } else {
          escaped.push_back(static_cast<char>(ch));
        }
        break;
    }
  }

  return escaped;
}

} // namespace

CliInvocation CliRunner::makeInvocation(
    const std::vector<std::string>& argv) const {
  BOLT_USER_CHECK_GE(argv.size(), 2, "Missing SQL statement.");
  BOLT_USER_CHECK_EQ(
      argv.size(), 2, "Unexpected positional arguments after SQL statement.");
  BOLT_USER_CHECK(
      isSupportedFormat(config_.format),
      "Unsupported output format: {}",
      config_.format);

  CliInvocation invocation;
  invocation.executablePath = argv.front();
  invocation.sql = argv.at(1);
  invocation.format = config_.format;
  invocation.dumpSubstrait = config_.dumpSubstrait;
  invocation.helperBinaryPath = resolveHelperBinary(
      invocation.executablePath,
      config_.helperBinaryPath,
      config_.buildHelperBinaryPath);
  return invocation;
}

std::string CliRunner::resolveHelperBinary(
    std::string_view executablePath,
    std::string_view flagHelperBinaryPath,
    std::string_view buildHelperBinaryPath) {
  if (!flagHelperBinaryPath.empty()) {
    return std::string(flagHelperBinaryPath);
  }

  if (!buildHelperBinaryPath.empty() &&
      std::filesystem::exists(buildHelperBinaryPath)) {
    return std::string(buildHelperBinaryPath);
  }

  const auto executable =
      std::filesystem::path(executablePath).lexically_normal();
  const auto installedHelper =
      executable.parent_path().parent_path() / kInstalledHelperSuffix;
  return installedHelper.lexically_normal().string();
}

int CliRunner::run(const std::vector<std::string>& argv) const {
  const auto invocation = makeInvocation(argv);
  if (invocation.format == kJsonFormat) {
    std::cout << fmt::format(
        "{{\"status\":\"stub\",\"sql\":\"{}\",\"format\":\"{}\",\"helper_binary_path\":\"{}\",\"dump_substrait\":{}}}\n",
        escapeJsonString(invocation.sql),
        escapeJsonString(invocation.format),
        escapeJsonString(invocation.helperBinaryPath),
        invocation.dumpSubstrait ? "true" : "false");
  } else {
    std::cout << fmt::format(
        "bolt-cli foundation skeleton is ready.\nSQL: {}\nformat: {}\nhelper: {}\n",
        invocation.sql,
        invocation.format,
        invocation.helperBinaryPath);
    if (invocation.dumpSubstrait) {
      std::cout << "Substrait: {}\n";
    }
  }
  return 0;
}

} // namespace bytedance::bolt::tool::cli
