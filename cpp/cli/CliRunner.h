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

#pragma once

#include "HelperClient.h"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bytedance::bolt::tool::cli {

struct CliConfig {
  std::string format{"table"};
  std::string helperBinaryPath;
  std::string buildHelperBinaryPath;
  bool dumpSubstrait{false};
  std::vector<TableBinding> tableBindings;
};

struct CliInvocation {
  std::string executablePath;
  std::string sql;
  std::string format;
  std::string helperBinaryPath;
  bool dumpSubstrait{false};
  std::vector<TableBinding> tableBindings;
};

struct ExtractedTableBindings {
  std::vector<std::string> argv;
  std::vector<TableBinding> tableBindings;
};

TableBinding parseTableBinding(std::string_view spec);

ExtractedTableBindings extractTableBindings(
    const std::vector<std::string>& argv);

class CliRunner {
 public:
  explicit CliRunner(CliConfig config) : config_(std::move(config)) {}

  CliInvocation makeInvocation(const std::vector<std::string>& argv) const;

  static std::string resolveHelperBinary(
      std::string_view executablePath,
      std::string_view flagHelperBinaryPath = "",
      std::string_view buildHelperBinaryPath = "");

  int run(const std::vector<std::string>& argv) const;

 private:
  CliConfig config_;
};

} // namespace bytedance::bolt::tool::cli
