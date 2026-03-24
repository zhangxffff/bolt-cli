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

#include "CliRunner.h"
#include "bolt/common/encode/Base64.h"
#include "bolt/substrait/proto/substrait/plan.pb.h"
#include "substrait_compat/Validator.h"

#include <filesystem>
#include <fstream>

#include <fmt/format.h>
#include <gtest/gtest.h>

using namespace bytedance::bolt::tool::cli;
using namespace bytedance::bolt::tool::cli::substrait_compat;

namespace {

std::string encodePlan(const ::substrait::Plan& plan) {
  std::string serialized;
  EXPECT_TRUE(plan.SerializeToString(&serialized));
  return bytedance::bolt::encoding::Base64::encode(
      serialized.data(), serialized.size());
}

::substrait::Plan makeProjectReadPlan() {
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
  return plan;
}

::substrait::Plan makeAggregatePlan() {
  ::substrait::Plan plan;
  auto* root = plan.add_relations()->mutable_root();
  root->add_names("agg");

  auto* aggregate = root->mutable_input()->mutable_aggregate();
  aggregate->add_measures()->mutable_measure()->set_function_reference(1);

  auto* read = aggregate->mutable_input()->mutable_read();
  read->mutable_base_schema()->mutable_struct_()->set_nullability(
      ::substrait::Type_Nullability_NULLABILITY_REQUIRED);
  read->mutable_virtual_table()->add_values();
  return plan;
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

class CompatibilityValidatorTest : public ::testing::Test {
 protected:
  void SetUp() override {
    tempDir_ = std::filesystem::temp_directory_path() /
        std::filesystem::path("bolt-cli-compat-test");
    std::filesystem::remove_all(tempDir_);
    std::filesystem::create_directories(tempDir_);
  }

  void TearDown() override {
    std::filesystem::remove_all(tempDir_);
  }

  std::filesystem::path tempDir_;
};

TEST_F(CompatibilityValidatorTest, acceptsProjectReadPlan) {
  CompatibilityValidator validator;
  const auto diagnostics = validator.validate(makeProjectReadPlan());
  EXPECT_TRUE(diagnostics.empty());
}

TEST_F(CompatibilityValidatorTest, rejectsAggregatePlan) {
  CompatibilityValidator validator;
  const auto diagnostics = validator.validate(makeAggregatePlan());

  ASSERT_EQ(1, diagnostics.size());
  EXPECT_EQ("unsupported_rel.aggregate", diagnostics.front().code);
  EXPECT_EQ("compatibility_gap", diagnostics.front().category);
  EXPECT_NE(
      std::string::npos,
      diagnostics.front().planPath.find("relations[0].root.input.aggregate"));
}

TEST_F(
    CompatibilityValidatorTest,
    runEmitsCompatibilityDiagnosticsForUnsupportedPlan) {
  const auto helperPath = writeExecutable(
      tempDir_ / "bin" / "bolt_datafusion_frontend_aggregate",
      fmt::format(
          "#!/usr/bin/env bash\n"
          "set -euo pipefail\n"
          "cat >/dev/null\n"
          "printf '%s\\n' '{}'\n",
          fmt::format(
              "{{\"status\":\"ok\",\"planner\":\"datafusion-substrait\",\"message\":\"planned\",\"logical_plan\":\"Aggregate\",\"substrait_plan_base64\":\"{}\"}}",
              encodePlan(makeAggregatePlan()))));

  CliConfig config;
  config.format = "json";
  config.helperBinaryPath = helperPath.string();
  CliRunner runner{config};

  testing::internal::CaptureStdout();
  const auto exitCode = runner.run({"/tmp/bin/bolt-cli", "SELECT count(*) FROM t"});
  const auto output = testing::internal::GetCapturedStdout();

  EXPECT_EQ(1, exitCode);
  EXPECT_NE(std::string::npos, output.find("\"status\":\"error\""));
  EXPECT_NE(std::string::npos, output.find("\"compatibility_gap\""));
  EXPECT_NE(
      std::string::npos, output.find("\"unsupported_rel.aggregate\""));
}

} // namespace
