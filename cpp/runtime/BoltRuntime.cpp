#include "runtime/BoltRuntime.h"

#include "bolt/common/file/FileSystems.h"
#include "bolt/common/memory/Memory.h"
#include "bolt/connectors/Connector.h"
#include "bolt/connectors/hive/HiveConnector.h"
#include "bolt/connectors/hive/HiveConnectorSplit.h"
#include "bolt/core/PlanFragment.h"
#include "bolt/core/QueryCtx.h"
#include "bolt/dwio/dwrf/RegisterDwrfReader.h"
#include "bolt/exec/Split.h"
#include "bolt/exec/Task.h"
#include "bolt/functions/prestosql/aggregates/RegisterAggregateFunctions.h"
#include "bolt/functions/prestosql/registration/RegistrationFunctions.h"
#include "bolt/substrait/SubstraitToBoltPlan.h"

#ifdef BOLT_ENABLE_PARQUET
#include "bolt/dwio/parquet/RegisterParquetReader.h"
#endif

#include <folly/executors/IOThreadPoolExecutor.h>

#include <cctype>
#include <algorithm>
#include <limits>
#include <mutex>
#include <thread>
#include <unordered_map>

namespace bytedance::bolt::tool::cli::runtime {
namespace {

constexpr std::string_view kHiveConnectorId{"test-hive"};
constexpr std::string_view kParquetExtension{".parquet"};
constexpr std::string_view kOrcExtension{".orc"};

dwio::common::FileFormat detectFileFormat(std::string_view path) {
  std::string normalizedPath(path);
  std::transform(
      normalizedPath.begin(),
      normalizedPath.end(),
      normalizedPath.begin(),
      [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });

  if (normalizedPath.size() >= kParquetExtension.size() &&
      normalizedPath.substr(
          normalizedPath.size() - kParquetExtension.size()) ==
          kParquetExtension) {
    return dwio::common::FileFormat::PARQUET;
  }

  if (normalizedPath.size() >= kOrcExtension.size() &&
      normalizedPath.substr(normalizedPath.size() - kOrcExtension.size()) ==
          kOrcExtension) {
    return dwio::common::FileFormat::DWRF;
  }

  BOLT_USER_FAIL(
      "Unsupported table binding '{}'. Expected a parquet or orc file.",
      path);
}

struct LocalTableBinding {
  std::string path;
  dwio::common::FileFormat format;
};

std::string makeQualifiedTableName(const ::substrait::ReadRel_NamedTable& table) {
  BOLT_USER_CHECK_GT(
      table.names_size(), 0, "Substrait named table is missing names.");

  std::string qualifiedName;
  for (int index{0}; index < table.names_size(); ++index) {
    if (!qualifiedName.empty()) {
      qualifiedName.append(".");
    }
    qualifiedName.append(table.names(index));
  }
  return qualifiedName;
}

const LocalTableBinding& resolveBinding(
    const ::substrait::ReadRel_NamedTable& namedTable,
    const std::unordered_map<std::string, LocalTableBinding>& bindings) {
  const auto qualifiedName = makeQualifiedTableName(namedTable);
  if (const auto it = bindings.find(qualifiedName); it != bindings.end()) {
    return it->second;
  }

  const auto leafName = namedTable.names(namedTable.names_size() - 1);
  if (const auto it = bindings.find(leafName); it != bindings.end()) {
    return it->second;
  }

  BOLT_USER_FAIL(
      "Missing --table binding for Substrait named table '{}'.",
      qualifiedName);
}

void bindNamedTablesToLocalFiles(
    ::substrait::ReadRel* readRel,
    const std::unordered_map<std::string, LocalTableBinding>& bindings) {
  if (!readRel->has_named_table() || readRel->has_local_files() ||
      readRel->has_virtual_table()) {
    return;
  }

  const auto& binding = resolveBinding(readRel->named_table(), bindings);
  auto* file = readRel->mutable_local_files()->add_items();
  file->set_uri_file(binding.path);
  file->set_partition_index(0);
  file->set_start(0);
  file->set_length(std::numeric_limits<uint64_t>::max());

  switch (binding.format) {
    case dwio::common::FileFormat::PARQUET:
      file->mutable_parquet();
      break;
    case dwio::common::FileFormat::DWRF:
      file->mutable_orc();
      break;
    default:
      BOLT_USER_FAIL(
          "Unsupported file format for bound table '{}'.", binding.path);
  }

  readRel->clear_named_table();
}

void bindNamedTablesToLocalFiles(
    ::substrait::Rel* rel,
    const std::unordered_map<std::string, LocalTableBinding>& bindings) {
  auto extractLiteralI64 = [](const ::substrait::Expression& expression,
                              std::string_view label) -> int64_t {
    BOLT_USER_CHECK(
        expression.has_literal() && expression.literal().has_i64(),
        "Stage 02 only supports FetchRel {} as i64 literals.",
        label);
    return expression.literal().i64();
  };

  if (rel->has_read()) {
    bindNamedTablesToLocalFiles(rel->mutable_read(), bindings);
    return;
  }
  if (rel->has_project()) {
    bindNamedTablesToLocalFiles(rel->mutable_project()->mutable_input(), bindings);
    return;
  }
  if (rel->has_filter()) {
    bindNamedTablesToLocalFiles(rel->mutable_filter()->mutable_input(), bindings);
    return;
  }
  if (rel->has_fetch()) {
    auto* fetch = rel->mutable_fetch();
    if (fetch->has_count_expr()) {
      fetch->set_count(extractLiteralI64(fetch->count_expr(), "countExpr"));
      fetch->clear_count_expr();
    }
    if (fetch->has_offset_expr()) {
      fetch->set_offset(extractLiteralI64(fetch->offset_expr(), "offsetExpr"));
      fetch->clear_offset_expr();
    }
    bindNamedTablesToLocalFiles(fetch->mutable_input(), bindings);
    return;
  }
  if (rel->has_sort()) {
    bindNamedTablesToLocalFiles(rel->mutable_sort()->mutable_input(), bindings);
    return;
  }
  if (rel->has_aggregate()) {
    bindNamedTablesToLocalFiles(
        rel->mutable_aggregate()->mutable_input(), bindings);
    return;
  }
}

folly::IOThreadPoolExecutor* hiveIoExecutor() {
  static auto executor = std::make_unique<folly::IOThreadPoolExecutor>(
      std::max(1u, std::thread::hardware_concurrency()));
  return executor.get();
}

void ensureRuntimeInitialized() {
  static std::once_flag once;
  std::call_once(once, []() {
    if (!memory::MemoryManager::testInstance()) {
      memory::initializeMemoryManager(memory::MemoryManager::Options{});
    }

    functions::prestosql::registerAllScalarFunctions();
    aggregate::prestosql::registerAllAggregateFunctions();
    filesystems::registerLocalFileSystem();
    dwrf::registerDwrfReaderFactory();
#ifdef BOLT_ENABLE_PARQUET
    parquet::registerParquetReaderFactory();
#endif

    if (!connector::hasConnectorFactory(connector::kHiveConnectorName)) {
      connector::registerConnectorFactory(
          std::make_shared<connector::hive::HiveConnectorFactory>());
    }

    if (!connector::isConnectorRegistered(std::string(kHiveConnectorId))) {
      auto hiveConnector =
          connector::getConnectorFactory(connector::kHiveConnectorName)
              ->newConnector(
                  std::string(kHiveConnectorId),
                  std::make_shared<config::ConfigBase>(
                      std::unordered_map<std::string, std::string>()),
                  hiveIoExecutor());
      connector::registerConnector(hiveConnector);
    }
  });
}

std::shared_ptr<connector::hive::HiveConnectorSplit> makeHiveSplit(
    std::string_view path,
    dwio::common::FileFormat format,
    uint64_t start,
    uint64_t length) {
  std::string normalizedPath(path);
  if (!normalizedPath.empty() && normalizedPath.front() == '/') {
    normalizedPath = "file:" + normalizedPath;
  }

  return std::make_shared<connector::hive::HiveConnectorSplit>(
      std::string(kHiveConnectorId),
      normalizedPath,
      format,
      start,
      length);
}

void addSplitsToTask(
    exec::Task* task,
    const core::PlanNodePtr& planNode,
    const std::unordered_map<
        core::PlanNodeId,
        std::shared_ptr<substrait::SubstraitBoltPlanConverter::SplitInfo>>&
        splitInfos) {
  for (const auto& planNodeId : planNode->leafPlanNodeIds()) {
    const auto it = splitInfos.find(planNodeId);
    if (it == splitInfos.end()) {
      continue;
    }

    const auto& splitInfo = it->second;
    BOLT_USER_CHECK_EQ(
        splitInfo->paths.size(),
        splitInfo->starts.size(),
        "Substrait split metadata is inconsistent for plan node '{}'.",
        planNodeId);
    BOLT_USER_CHECK_EQ(
        splitInfo->paths.size(),
        splitInfo->lengths.size(),
        "Substrait split metadata is inconsistent for plan node '{}'.",
        planNodeId);

    for (std::size_t index{0}; index < splitInfo->paths.size(); ++index) {
      task->addSplit(
          planNodeId,
          exec::Split{makeHiveSplit(
              splitInfo->paths.at(index),
              splitInfo->format,
              splitInfo->starts.at(index),
              splitInfo->lengths.at(index))});
    }
    task->noMoreSplits(planNodeId);
  }
}

} // namespace

::substrait::Plan bindNamedTablesToLocalFiles(
    const ::substrait::Plan& inputPlan,
    const std::vector<TableBinding>& tableBindings) {
  ::substrait::Plan boundPlan = inputPlan;
  std::unordered_map<std::string, LocalTableBinding> bindings;
  bindings.reserve(tableBindings.size());
  for (const auto& binding : tableBindings) {
    const auto [it, inserted] = bindings.emplace(
        binding.name,
        LocalTableBinding{binding.path, detectFileFormat(binding.path)});
    BOLT_USER_CHECK(
        inserted,
        "Duplicate --table binding for '{}'.",
        binding.name);
  }

  for (int index{0}; index < boundPlan.relations_size(); ++index) {
    auto* relation = boundPlan.mutable_relations(index);
    if (relation->has_root()) {
      bindNamedTablesToLocalFiles(relation->mutable_root()->mutable_input(), bindings);
    }
  }

  return boundPlan;
}

ExecutionResult BoltRuntime::execute(
    const ::substrait::Plan& inputPlan,
    const std::vector<TableBinding>& tableBindings) const {
  ensureRuntimeInitialized();

  auto pool = memory::memoryManager()->addLeafPool("bolt_cli_runtime");
  auto boundPlan = bindNamedTablesToLocalFiles(inputPlan, tableBindings);
  substrait::SubstraitBoltPlanConverter converter(pool.get());
  auto planNode = converter.toBoltPlan(boundPlan);

  auto task = exec::Task::create(
      "bolt_cli_runtime_task",
      core::PlanFragment{planNode},
      0,
      core::QueryCtx::create(),
      exec::Task::ExecutionMode::kSerial);

  addSplitsToTask(task.get(), planNode, converter.splitInfos());

  ExecutionResult result;
  result.schema = planNode->outputType()->toString();

  while (task->isRunning()) {
    ContinueFuture future;
    auto batch = task->next(&future);
    if (batch != nullptr) {
      for (vector_size_t row{0}; row < batch->size(); ++row) {
        result.rows.emplace_back(batch->toString(row));
      }
      continue;
    }

    if (!future.valid()) {
      continue;
    }

    std::move(future).wait();
  }

  if (auto error = task->error()) {
    std::rethrow_exception(error);
  }

  return result;
}

} // namespace bytedance::bolt::tool::cli::runtime
