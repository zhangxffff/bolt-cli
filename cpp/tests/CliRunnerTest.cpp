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
#include "bolt/common/base/BoltException.h"
#include "bolt/common/encode/Base64.h"
#include "bolt/substrait/proto/substrait/plan.pb.h"

#include <filesystem>
#include <fstream>
#include <sstream>

#include <fmt/format.h>
#include <gtest/gtest.h>

using namespace bytedance::bolt::tool::cli;

namespace {

std::string encodeProjectReadPlan() {
  ::substrait::Plan plan;
  auto* root = plan.add_relations()->mutable_root();
  root->add_names("expr");

  auto* project = root->mutable_input()->mutable_project();
  project->mutable_common()->mutable_emit()->add_output_mapping(0);
  project->add_expressions()->mutable_literal()->set_i64(1);

  auto* read = project->mutable_input()->mutable_read();
  read->mutable_base_schema()->mutable_struct_()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
  read->mutable_virtual_table()->add_values();

  std::string serialized;
  EXPECT_TRUE(plan.SerializeToString(&serialized));
  return bytedance::bolt::encoding::Base64::encode(
      serialized.data(), serialized.size());
}

std::string encodeNamedTableReadPlan() {
  ::substrait::Plan plan;
  auto* root = plan.add_relations()->mutable_root();
  root->add_names("value");

  auto* read = root->mutable_input()->mutable_read();
  read->mutable_base_schema()->add_names("value");
  read->mutable_base_schema()->mutable_struct_()->add_types()->mutable_i64();
  read->mutable_base_schema()->mutable_struct_()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
  read->mutable_named_table()->add_names("data");

  std::string serialized;
  EXPECT_TRUE(plan.SerializeToString(&serialized));
  return bytedance::bolt::encoding::Base64::encode(
      serialized.data(), serialized.size());
}

std::string encodeGarbagePlanPayload() {
  constexpr std::string_view kGarbagePayload{"not-a-valid-substrait-plan"};
  return bytedance::bolt::encoding::Base64::encode(
      kGarbagePayload.data(), kGarbagePayload.size());
}

template <typename Fn>
void expectUserError(Fn&& fn, std::string_view needle) {
  try {
    fn();
    FAIL() << "Expected BoltUserError containing: " << needle;
  } catch (const bytedance::bolt::BoltUserError& error) {
    EXPECT_NE(std::string(error.what()).find(needle), std::string::npos);
  }
}

class CliRunnerTest : public ::testing::Test {
 protected:
  void SetUp() override {
    tempDir_ = std::filesystem::temp_directory_path() /
        std::filesystem::path("bolt-cli-runner-test");
    std::filesystem::remove_all(tempDir_);
    std::filesystem::create_directories(tempDir_);
  }

  void TearDown() override {
    std::filesystem::remove_all(tempDir_);
  }

  std::filesystem::path touch(const std::filesystem::path& path) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path);
    out << "stub";
    return path;
  }

  std::filesystem::path writeExecutable(
      const std::filesystem::path& path,
      std::string_view contents) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path);
    out << contents;
    out.close();
    std::filesystem::permissions(
        path,
        std::filesystem::perms::owner_read |
            std::filesystem::perms::owner_write |
            std::filesystem::perms::owner_exec,
        std::filesystem::perm_options::replace);
    return path;
  }

  std::string readFile(const std::filesystem::path& path) const {
    std::ifstream in(path);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
  }

  std::filesystem::path tempDir_;
};

TEST_F(CliRunnerTest, requiresSqlStatement) {
  CliRunner runner{CliConfig{}};
  expectUserError(
      [&]() { runner.makeInvocation({"/tmp/bolt-cli"}); },
      "Missing SQL statement");
}

TEST_F(CliRunnerTest, rejectsUnexpectedPositionalArguments) {
  CliRunner runner{CliConfig{}};
  expectUserError(
      [&]() { runner.makeInvocation({"/tmp/bolt-cli", "SELECT 1", "extra"}); },
      "Unexpected positional arguments");
}

TEST_F(CliRunnerTest, rejectsUnsupportedFormats) {
  CliConfig config;
  config.format = "csv";
  CliRunner runner{config};
  expectUserError(
      [&]() { runner.makeInvocation({"/tmp/bolt-cli", "SELECT 1"}); },
      "Unsupported output format: csv");
}

TEST_F(CliRunnerTest, prefersExplicitHelperOverride) {
  CliConfig config;
  config.helperBinaryPath = "/opt/custom/helper";
  config.buildHelperBinaryPath = touch(tempDir_ / "build" / "helper").string();

  CliRunner runner{config};
  const auto invocation =
      runner.makeInvocation({"/tmp/bin/bolt-cli", "SELECT 1"});

  EXPECT_EQ("/opt/custom/helper", invocation.helperBinaryPath);
}

TEST_F(CliRunnerTest, usesBuildHelperWhenItExists) {
  CliConfig config;
  config.buildHelperBinaryPath =
      touch(tempDir_ / "release" / "bolt_datafusion_frontend").string();

  CliRunner runner{config};
  const auto invocation =
      runner.makeInvocation({"/tmp/bin/bolt-cli", "SELECT 1"});

  EXPECT_EQ(config.buildHelperBinaryPath, invocation.helperBinaryPath);
}

TEST_F(CliRunnerTest, fallsBackToInstalledHelperLayout) {
  CliRunner runner{CliConfig{}};
  const auto invocation =
      runner.makeInvocation({"/opt/bolt-cli/bin/bolt-cli", "SELECT 1"});

  EXPECT_EQ(
      "/opt/bolt-cli/libexec/bolt-cli/bolt_datafusion_frontend",
      invocation.helperBinaryPath);
}

TEST_F(CliRunnerTest, runEscapesSqlInStructuredHelperRequest) {
  const auto requestCapturePath = tempDir_ / "captured-request-escaped.json";
  const auto helperPath = writeExecutable(
      tempDir_ / "bin" / "bolt_datafusion_frontend_escaped",
      fmt::format(
          "#!/usr/bin/env bash\n"
          "set -euo pipefail\n"
          "cat > \"{}\"\n"
          "printf '%s\\n' "
          "'{{\"status\":\"ok\",\"planner\":\"stub\",\"message\":\"helper invoked\"}}'\n",
          requestCapturePath.string()));

  CliConfig config;
  config.format = "json";
  config.helperBinaryPath = helperPath.string();
  CliRunner runner{config};

  testing::internal::CaptureStdout();
  const auto exitCode =
      runner.run({"/tmp/bin/bolt-cli", "SELECT \"x\"\nFROM t"});
  const auto output = testing::internal::GetCapturedStdout();

  EXPECT_EQ(0, exitCode);
  EXPECT_EQ(
      "{\"status\":\"ok\",\"planner\":\"stub\",\"message\":\"helper invoked\"}\n",
      output);

  const auto request = readFile(requestCapturePath);
  EXPECT_NE(std::string::npos, request.find("SELECT \\\"x\\\"\\nFROM t"));
}

TEST_F(CliRunnerTest, runInvokesHelperWithStructuredRequest) {
  const auto requestCapturePath = tempDir_ / "captured-request.json";
  const auto helperPath = writeExecutable(
      tempDir_ / "bin" / "bolt_datafusion_frontend",
      fmt::format(
          "#!/usr/bin/env bash\n"
          "set -euo pipefail\n"
          "cat > \"{}\"\n"
          "printf '%s\\n' "
          "'{{\"status\":\"ok\",\"planner\":\"stub\",\"message\":\"helper invoked\"}}'\n",
          requestCapturePath.string()));

  CliConfig config;
  config.format = "json";
  config.helperBinaryPath = helperPath.string();
  config.dumpSubstrait = true;
  CliRunner runner{config};

  testing::internal::CaptureStdout();
  const auto exitCode = runner.run({"/tmp/bin/bolt-cli", "SELECT 1"});
  const auto output = testing::internal::GetCapturedStdout();

  EXPECT_EQ(0, exitCode);
  EXPECT_EQ(
      "{\"status\":\"ok\",\"planner\":\"stub\",\"message\":\"helper invoked\"}\n",
      output);

  const auto request = readFile(requestCapturePath);
  EXPECT_NE(std::string::npos, request.find("\"sql\":\"SELECT 1\""));
  EXPECT_NE(std::string::npos, request.find("\"dump_substrait\":true"));
  EXPECT_NE(std::string::npos, request.find("\"tables\":[]"));
}

TEST_F(CliRunnerTest, runExecutesSupportedPlanAndAppendsRuntimeRows) {
  const auto helperPath = writeExecutable(
      tempDir_ / "bin" / "bolt_datafusion_frontend_values",
      fmt::format(
          "#!/usr/bin/env bash\n"
          "set -euo pipefail\n"
          "cat >/dev/null\n"
          "printf '%s\\n' '{}'\n",
          fmt::format(
              "{{\"status\":\"ok\",\"planner\":\"datafusion-substrait\",\"message\":\"planned\",\"substrait_plan_base64\":\"{}\"}}",
              encodeProjectReadPlan())));

  CliConfig config;
  config.format = "json";
  config.helperBinaryPath = helperPath.string();
  CliRunner runner{config};

  testing::internal::CaptureStdout();
  const auto exitCode = runner.run({"/tmp/bin/bolt-cli", "SELECT 1"});
  const auto output = testing::internal::GetCapturedStdout();

  EXPECT_EQ(0, exitCode);
  EXPECT_NE(std::string::npos, output.find("\"runtime\":\"bolt\""));
  EXPECT_NE(std::string::npos, output.find("\"row_count\":1"));
  EXPECT_NE(std::string::npos, output.find("\"rows\":["));
}

TEST_F(CliRunnerTest, runPreservesSubstraitJsonWhenDumpRequested) {
  const auto helperPath = writeExecutable(
      tempDir_ / "bin" / "bolt_datafusion_frontend_dump",
      fmt::format(
          "#!/usr/bin/env bash\n"
          "set -euo pipefail\n"
          "cat >/dev/null\n"
          "printf '%s\\n' '{}'\n",
          fmt::format(
              "{{\"status\":\"ok\",\"planner\":\"datafusion-substrait\",\"message\":\"planned\",\"substrait_plan_base64\":\"{}\",\"substrait_plan_json\":\"{{\\\"relations\\\":[]}}\"}}",
              encodeProjectReadPlan())));

  CliConfig config;
  config.format = "json";
  config.helperBinaryPath = helperPath.string();
  config.dumpSubstrait = true;
  CliRunner runner{config};

  testing::internal::CaptureStdout();
  const auto exitCode = runner.run({"/tmp/bin/bolt-cli", "SELECT 1"});
  const auto output = testing::internal::GetCapturedStdout();

  EXPECT_EQ(0, exitCode);
  EXPECT_NE(std::string::npos, output.find("\"runtime\":\"bolt\""));
  EXPECT_NE(
      std::string::npos,
      output.find("\"substrait_plan_json\":\"{\\\"relations\\\":[]}\""));
}

TEST_F(CliRunnerTest, runEmitsRuntimeErrorForMissingTableBinding) {
  const auto helperPath = writeExecutable(
      tempDir_ / "bin" / "bolt_datafusion_frontend_named_table",
      fmt::format(
          "#!/usr/bin/env bash\n"
          "set -euo pipefail\n"
          "cat >/dev/null\n"
          "printf '%s\\n' '{}'\n",
          fmt::format(
              "{{\"status\":\"ok\",\"planner\":\"datafusion-substrait\",\"message\":\"planned\",\"substrait_plan_base64\":\"{}\"}}",
              encodeNamedTableReadPlan())));

  CliConfig config;
  config.format = "json";
  config.helperBinaryPath = helperPath.string();
  CliRunner runner{config};

  testing::internal::CaptureStdout();
  const auto exitCode =
      runner.run({"/tmp/bin/bolt-cli", "SELECT * FROM data"});
  const auto output = testing::internal::GetCapturedStdout();

  EXPECT_EQ(1, exitCode);
  EXPECT_NE(std::string::npos, output.find("\"category\":\"runtime_error\""));
  EXPECT_NE(
      std::string::npos,
      output.find("Missing --table binding for Substrait named table"));
}

TEST_F(CliRunnerTest, runEmitsProtocolErrorForInvalidSubstraitPayload) {
  const auto helperPath = writeExecutable(
      tempDir_ / "bin" / "bolt_datafusion_frontend_invalid_plan",
      fmt::format(
          "#!/usr/bin/env bash\n"
          "set -euo pipefail\n"
          "cat >/dev/null\n"
          "printf '%s\\n' '{}'\n",
          fmt::format(
              "{{\"status\":\"ok\",\"planner\":\"datafusion-substrait\",\"message\":\"planned\",\"substrait_plan_base64\":\"{}\"}}",
              encodeGarbagePlanPayload())));

  CliConfig config;
  config.format = "json";
  config.helperBinaryPath = helperPath.string();
  CliRunner runner{config};

  testing::internal::CaptureStdout();
  const auto exitCode = runner.run({"/tmp/bin/bolt-cli", "SELECT 1"});
  const auto output = testing::internal::GetCapturedStdout();

  EXPECT_EQ(1, exitCode);
  EXPECT_NE(std::string::npos, output.find("\"category\":\"protocol_error\""));
  EXPECT_NE(
      std::string::npos,
      output.find("Failed to parse Substrait plan returned by helper"));
}

TEST_F(CliRunnerTest, extractsRepeatableTableBindingsFromCommandLine) {
  const auto parsed = extractTableBindings(
      {"/tmp/bin/bolt-cli",
       "--table",
       "hits=/tmp/hits.parquet",
       "--format=json",
       "SELECT 1",
       "--table=users=/tmp/users.orc"});

  ASSERT_EQ(2, parsed.tableBindings.size());
  EXPECT_EQ("hits", parsed.tableBindings.at(0).name);
  EXPECT_EQ("/tmp/hits.parquet", parsed.tableBindings.at(0).path);
  EXPECT_EQ("users", parsed.tableBindings.at(1).name);
  EXPECT_EQ("/tmp/users.orc", parsed.tableBindings.at(1).path);

  ASSERT_EQ(3, parsed.argv.size());
  EXPECT_EQ("/tmp/bin/bolt-cli", parsed.argv.at(0));
  EXPECT_EQ("--format=json", parsed.argv.at(1));
  EXPECT_EQ("SELECT 1", parsed.argv.at(2));
}

TEST_F(CliRunnerTest, rejectsInvalidTableBindingSpecs) {
  expectUserError(
      [&]() { extractTableBindings({"/tmp/bin/bolt-cli", "--table", "missing-separator"}); },
      "Invalid table binding");
  expectUserError(
      [&]() { extractTableBindings({"/tmp/bin/bolt-cli", "--table", "name="}); },
      "Invalid table binding");
  expectUserError(
      [&]() { extractTableBindings({"/tmp/bin/bolt-cli", "--table"}); },
      "Missing value for --table");
}

} // namespace
