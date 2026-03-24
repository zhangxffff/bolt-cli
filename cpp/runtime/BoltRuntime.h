#pragma once

#include "cli/HelperClient.h"
#include "bolt/substrait/proto/substrait/plan.pb.h"

#include <string>
#include <vector>

namespace bytedance::bolt::tool::cli::runtime {

struct ExecutionResult {
  std::string schema;
  std::vector<std::string> rows;
};

::substrait::Plan bindNamedTablesToLocalFiles(
    const ::substrait::Plan& inputPlan,
    const std::vector<TableBinding>& tableBindings);

class BoltRuntime {
 public:
  ExecutionResult execute(
      const ::substrait::Plan& inputPlan,
      const std::vector<TableBinding>& tableBindings) const;
};

} // namespace bytedance::bolt::tool::cli::runtime
