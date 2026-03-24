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

#include "HelperClient.h"
#include "bolt/common/base/Exceptions.h"

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <string_view>

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <fmt/format.h>

namespace bytedance::bolt::tool::cli {
namespace {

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

void writeAll(int fd, std::string_view data) {
  std::size_t written{0};
  while (written < data.size()) {
    const auto result = ::write(
        fd, data.data() + written, static_cast<unsigned long>(data.size() - written));
    BOLT_USER_CHECK_NE(result, -1, "Failed writing helper request: {}", strerror(errno));
    written += static_cast<std::size_t>(result);
  }
}

std::string readAll(int fd) {
  std::string output;
  char buffer[4096];
  while (true) {
    const auto bytes = ::read(fd, buffer, sizeof(buffer));
    BOLT_USER_CHECK_NE(bytes, -1, "Failed reading helper response: {}", strerror(errno));
    if (bytes == 0) {
      break;
    }
    output.append(buffer, static_cast<std::size_t>(bytes));
  }
  return output;
}

} // namespace

std::string HelperClient::buildRequestJson(const HelperRequest& request) {
  std::string tablesJson{"["};
  for (std::size_t index{0}; index < request.tables.size(); ++index) {
    if (index > 0) {
      tablesJson += ",";
    }
    const auto& table = request.tables.at(index);
    tablesJson += fmt::format(
        "{{\"name\":\"{}\",\"path\":\"{}\"}}",
        escapeJsonString(table.name),
        escapeJsonString(table.path));
  }
  tablesJson += "]";

  return fmt::format(
      "{{\"version\":1,\"sql\":\"{}\",\"dump_substrait\":{},\"tables\":{}}}",
      escapeJsonString(request.sql),
      request.dumpSubstrait ? "true" : "false",
      tablesJson);
}

std::string HelperClient::invoke(
    const std::string& helperBinaryPath,
    const HelperRequest& request) const {
  int stdinPipe[2];
  int stdoutPipe[2];
  BOLT_USER_CHECK_EQ(::pipe(stdinPipe), 0, "Failed creating helper stdin pipe: {}", strerror(errno));
  BOLT_USER_CHECK_EQ(::pipe(stdoutPipe), 0, "Failed creating helper stdout pipe: {}", strerror(errno));

  const auto closeFd = [](int fd) {
    if (fd >= 0) {
      ::close(fd);
    }
  };

  const auto pid = ::fork();
  BOLT_USER_CHECK_NE(pid, -1, "Failed forking helper process: {}", strerror(errno));

  if (pid == 0) {
    ::dup2(stdinPipe[0], STDIN_FILENO);
    ::dup2(stdoutPipe[1], STDOUT_FILENO);
    closeFd(stdinPipe[0]);
    closeFd(stdinPipe[1]);
    closeFd(stdoutPipe[0]);
    closeFd(stdoutPipe[1]);
    ::execl(helperBinaryPath.c_str(), helperBinaryPath.c_str(), nullptr);
    _exit(127);
  }

  closeFd(stdinPipe[0]);
  closeFd(stdoutPipe[1]);

  const auto requestJson = buildRequestJson(request);
  writeAll(stdinPipe[1], requestJson);
  closeFd(stdinPipe[1]);

  auto response = readAll(stdoutPipe[0]);
  closeFd(stdoutPipe[0]);

  int status{0};
  BOLT_USER_CHECK_EQ(
      ::waitpid(pid, &status, 0),
      pid,
      "Failed waiting for helper process: {}",
      strerror(errno));
  BOLT_USER_CHECK(
      WIFEXITED(status),
      "Helper process terminated unexpectedly: {}",
      helperBinaryPath);
  BOLT_USER_CHECK_EQ(
      WEXITSTATUS(status),
      0,
      "Helper process exited with status {}: {}",
      WEXITSTATUS(status),
      helperBinaryPath);

  if (response.empty() || response.back() != '\n') {
    response.push_back('\n');
  }

  return response;
}

} // namespace bytedance::bolt::tool::cli
