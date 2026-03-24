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

#include <filesystem>
#include <fstream>

#include <gtest/gtest.h>

using namespace bytedance::bolt::tool::cli;

namespace {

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

TEST_F(CliRunnerTest, runReturnsSuccessAndEmitsJsonStub) {
  CliConfig config;
  config.format = "json";
  config.buildHelperBinaryPath =
      touch(tempDir_ / "release" / "bolt_datafusion_frontend").string();
  CliRunner runner{config};

  testing::internal::CaptureStdout();
  const auto exitCode =
      runner.run({"/tmp/bin/bolt-cli", "SELECT \"x\"\nFROM t"});
  const auto output = testing::internal::GetCapturedStdout();

  EXPECT_EQ(0, exitCode);
  EXPECT_NE(std::string::npos, output.find("\"status\":\"stub\""));
  EXPECT_NE(std::string::npos, output.find("\"format\":\"json\""));
  EXPECT_NE(std::string::npos, output.find("SELECT \\\"x\\\"\\nFROM t"));
}

} // namespace
