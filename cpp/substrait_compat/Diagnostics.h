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

#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace bytedance::bolt::tool::cli::substrait_compat {

struct CompatibilityDiagnostic {
  std::string category;
  std::string code;
  std::string message;
  std::string planPath;
};

CompatibilityDiagnostic makeCompatibilityDiagnostic(
    std::string_view code,
    std::string_view message,
    std::string_view planPath);

std::string makeCompatibilityErrorResponse(
    std::string_view planner,
    const std::vector<CompatibilityDiagnostic>& diagnostics);

} // namespace bytedance::bolt::tool::cli::substrait_compat
