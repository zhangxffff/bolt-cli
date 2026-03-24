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

#include <gflags/gflags.h>
#include <glog/logging.h>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

DEFINE_string(
    format,
    "table",
    "Result format for bolt-cli foundation skeleton. Supported values: table, json.");
DEFINE_string(
    datafusion_frontend_binary,
    "",
    "Optional override for the Rust DataFusion frontend helper binary path.");
DEFINE_bool(
    dump_substrait,
    false,
    "Dump Substrait output when the CLI implementation is available.");

namespace {
constexpr std::string_view kBuildHelperPath = BOLT_CLI_BUILD_HELPER_PATH;
}

int main(int argc, char** argv) {
  google::InitGoogleLogging(argv[0]);
  FLAGS_logtostderr = 1;
  FLAGS_minloglevel = google::FATAL;
  FLAGS_stderrthreshold = google::FATAL;

  gflags::SetUsageMessage(
      "bolt-cli \"<sql>\" [--table name=path ...] [--format table|json] [--dump_substrait]");

  std::vector<std::string> rawArgs;
  rawArgs.reserve(argc);
  for (int i = 0; i < argc; ++i) {
    rawArgs.emplace_back(argv[i]);
  }

  const auto extracted = bytedance::bolt::tool::cli::extractTableBindings(rawArgs);
  auto filteredArgs = extracted.argv;
  std::vector<char*> filteredArgv;
  filteredArgv.reserve(filteredArgs.size());
  for (auto& arg : filteredArgs) {
    filteredArgv.push_back(arg.data());
  }

  auto filteredArgc = static_cast<int>(filteredArgv.size());
  auto* filteredArgvData = filteredArgv.data();
  gflags::ParseCommandLineFlags(
      &filteredArgc, &filteredArgvData, true);

  std::vector<std::string> args;
  args.reserve(filteredArgc);
  for (int i = 0; i < filteredArgc; ++i) {
    args.emplace_back(filteredArgvData[i]);
  }

  bytedance::bolt::tool::cli::CliConfig config;
  config.format = FLAGS_format;
  config.helperBinaryPath = FLAGS_datafusion_frontend_binary;
  config.buildHelperBinaryPath = std::string(kBuildHelperPath);
  config.dumpSubstrait = FLAGS_dump_substrait;
  config.tableBindings = extracted.tableBindings;

  bytedance::bolt::tool::cli::CliRunner runner{std::move(config)};
  const auto exitCode = runner.run(args);
  google::ShutdownGoogleLogging();
  return exitCode;
}
