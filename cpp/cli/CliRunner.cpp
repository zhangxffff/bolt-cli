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

#include <filesystem>
#include <iostream>

namespace bytedance::bolt::tool::cli {
namespace {

constexpr std::string_view kTableFormat{"table"};
constexpr std::string_view kJsonFormat{"json"};
constexpr std::string_view kInstalledHelperSuffix{
    "libexec/bolt-cli/bolt_datafusion_frontend"};
constexpr std::string_view kTableFlag{"--table"};
constexpr std::string_view kTableFlagPrefix{"--table="};

bool isSupportedFormat(std::string_view format) {
  return format == kTableFormat || format == kJsonFormat;
}

} // namespace

TableBinding parseTableBinding(std::string_view spec) {
  const auto delimiter = spec.find('=');
  BOLT_USER_CHECK_NE(
      delimiter,
      std::string_view::npos,
      "Invalid table binding '{}'. Expected <name>=<path>.",
      spec);
  BOLT_USER_CHECK_GT(
      delimiter,
      0,
      "Invalid table binding '{}'. Expected <name>=<path>.",
      spec);
  BOLT_USER_CHECK_LT(
      delimiter + 1,
      spec.size(),
      "Invalid table binding '{}'. Expected <name>=<path>.",
      spec);

  TableBinding binding;
  binding.name = std::string(spec.substr(0, delimiter));
  binding.path = std::string(spec.substr(delimiter + 1));
  return binding;
}

ExtractedTableBindings extractTableBindings(const std::vector<std::string>& argv) {
  ExtractedTableBindings extracted;
  if (argv.empty()) {
    return extracted;
  }

  extracted.argv.reserve(argv.size());
  extracted.argv.emplace_back(argv.front());

  for (std::size_t index{1}; index < argv.size(); ++index) {
    const auto& arg = argv.at(index);
    if (arg == kTableFlag) {
      BOLT_USER_CHECK_LT(
          index + 1, argv.size(), "Missing value for --table.");
      extracted.tableBindings.emplace_back(parseTableBinding(argv.at(index + 1)));
      ++index;
      continue;
    }

    if (arg.rfind(kTableFlagPrefix.data(), 0) == 0) {
      extracted.tableBindings.emplace_back(
          parseTableBinding(arg.substr(kTableFlagPrefix.size())));
      continue;
    }

    extracted.argv.emplace_back(arg);
  }

  return extracted;
}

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
  invocation.tableBindings = config_.tableBindings;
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
  HelperRequest request;
  request.sql = invocation.sql;
  request.dumpSubstrait = invocation.dumpSubstrait;
  request.tables = invocation.tableBindings;

  HelperClient helperClient;
  const auto response = helperClient.invoke(invocation.helperBinaryPath, request);
  if (invocation.format == kJsonFormat) {
    std::cout << response;
  } else {
    std::cout << response;
  }
  return 0;
}

} // namespace bytedance::bolt::tool::cli
