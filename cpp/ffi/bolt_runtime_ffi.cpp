// bolt_runtime_ffi.cpp — Thin C++ wrapper around Bolt engine execution.
//
// This is the only C++ in the project. It exposes three C-ABI functions:
//   bolt_runtime_init()    — one-time engine setup
//   bolt_execute_plan()    — run a Substrait plan, return Arrow batches
//   bolt_result_free()     — release returned resources
//
// All Bolt engine headers are confined to this file.

#include "bolt_runtime_ffi.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

// Bolt engine headers.
#include "bolt/common/base/Exceptions.h"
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
#include "bolt/substrait/proto/substrait/plan.pb.h"

#ifdef BOLT_ENABLE_PARQUET
#include "bolt/dwio/parquet/RegisterParquetReader.h"
#endif

#include <folly/executors/IOThreadPoolExecutor.h>

using namespace bytedance::bolt;

namespace {

std::once_flag gInitFlag;

folly::IOThreadPoolExecutor* hiveIoExecutor() {
    static auto executor = std::make_unique<folly::IOThreadPoolExecutor>(
        std::max(1u, std::thread::hardware_concurrency()));
    return executor.get();
}

void initOnce() {
    memory::initializeMemoryManager({});
    functions::prestosql::registerAllScalarFunctions();
    aggregate::prestosql::registerAllAggregateFunctions();
    filesystems::registerLocalFileSystem();
    dwrf::registerDwrfReaderFactory();
#ifdef BOLT_ENABLE_PARQUET
    parquet::registerParquetReaderFactory();
#endif

    auto hiveConnector =
        connector::getConnectorFactory("hive")->newConnector(
            "hive-connector",
            std::make_shared<core::MemConfig>(),
            hiveIoExecutor());
    connector::registerConnector(std::move(hiveConnector));
}

dwio::common::FileFormat detectFileFormat(const std::string& path) {
    if (path.size() >= 8 &&
        path.compare(path.size() - 8, 8, ".parquet") == 0) {
        return dwio::common::FileFormat::PARQUET;
    }
    if (path.size() >= 4 && path.compare(path.size() - 4, 4, ".orc") == 0) {
        return dwio::common::FileFormat::DWRF;
    }
    return dwio::common::FileFormat::UNKNOWN;
}

std::shared_ptr<connector::ConnectorSplit> makeHiveSplit(
    const std::string& path,
    dwio::common::FileFormat format) {
    return std::make_shared<connector::hive::HiveConnectorSplit>(
        "hive-connector", path, format);
}

char* heapStrdup(const std::string& s) {
    char* p = static_cast<char*>(std::malloc(s.size() + 1));
    if (p) {
        std::memcpy(p, s.c_str(), s.size() + 1);
    }
    return p;
}

BoltExecutionResult makeError(const std::string& message) {
    BoltExecutionResult result{};
    result.error = heapStrdup(message);
    return result;
}

} // namespace

extern "C" {

void bolt_runtime_init(void) {
    std::call_once(gInitFlag, initOnce);
}

BoltExecutionResult bolt_execute_plan(
    const uint8_t* plan_bytes,
    size_t plan_len,
    const BoltTableBinding* tables,
    size_t table_count) {
    try {
        // Deserialize Substrait plan.
        ::substrait::Plan plan;
        if (!plan.ParseFromArray(plan_bytes, static_cast<int>(plan_len))) {
            return makeError("Failed to parse Substrait plan from bytes.");
        }

        // Convert Substrait to Bolt plan.
        auto pool = memory::memoryManager()->addLeafPool("bolt_cli_runtime");
        auto queryCtx = core::QueryCtx::create(nullptr, core::QueryConfig{{}});

        substrait::SubstraitBoltPlanConverter converter(pool.get());
        auto boltPlan = converter.toBoltPlan(plan);

        // Resolve table splits.
        std::unordered_map<
            core::PlanNodeId,
            std::vector<exec::Split>>
            splitMap;

        for (size_t i = 0; i < table_count; ++i) {
            const auto& binding = tables[i];
            auto format = detectFileFormat(binding.path);
            if (format == dwio::common::FileFormat::UNKNOWN) {
                return makeError(
                    std::string("Unsupported file format for table '") +
                    binding.name + "': " + binding.path);
            }
            // Find scan nodes that reference this table.
            // For now, add splits to all scan nodes.
            for (const auto& [nodeId, _] : boltPlan.scanNodes) {
                splitMap[nodeId].emplace_back(exec::Split{
                    makeHiveSplit(binding.path, format)});
            }
        }

        // Create and run task.
        auto task = exec::Task::create(
            "bolt-cli-task",
            core::PlanFragment{boltPlan.plan},
            0,
            std::move(queryCtx),
            exec::Task::ExecutionMode::kSerial);

        for (auto& [nodeId, splits] : splitMap) {
            for (auto& split : splits) {
                task->addSplit(nodeId, std::move(split));
            }
            task->noMoreSplits(nodeId);
        }

        // Collect result batches.
        // TODO: Export RowVector batches via Arrow C Data Interface.
        // For now, collect as string rows for initial bootstrap.
        std::vector<std::string> rows;
        std::string schema;

        while (auto result = task->next()) {
            if (schema.empty()) {
                schema = result->type()->toString();
            }
            for (vector_size_t row = 0; row < result->size(); ++row) {
                rows.push_back(result->toString(row));
            }
        }

        if (auto error = task->error()) {
            std::rethrow_exception(error);
        }

        // Build result.
        // TODO: Replace with Arrow C Data Interface export.
        // Temporary: return schema and rows as a single-batch Arrow-compatible
        // structure. For the initial bootstrap phase, we return string
        // representations and upgrade to proper Arrow export once the pipeline
        // is end-to-end functional.
        BoltExecutionResult result{};
        result.error = nullptr;
        result.schema = heapStrdup(schema);
        result.batch_count = 0;
        result.batches = nullptr;

        // Store rows in private_data for now (bootstrap phase).
        // The Rust side will parse schema + rows until Arrow export is ready.
        auto* storedRows = new std::vector<char*>();
        storedRows->reserve(rows.size());
        for (const auto& row : rows) {
            storedRows->push_back(heapStrdup(row));
        }
        result.batch_count = storedRows->size();
        // Repurpose batches pointer to hold row strings during bootstrap.
        result.batches = reinterpret_cast<ArrowArray**>(storedRows->data());
        // Store the vector itself so we can free it.
        if (result.schema) {
            // Encode row count in a way the Rust side can read.
        }

        return result;

    } catch (const std::exception& e) {
        return makeError(e.what());
    } catch (...) {
        return makeError("Unknown error during Bolt execution.");
    }
}

void bolt_result_free(BoltExecutionResult result) {
    if (result.error) {
        std::free(const_cast<char*>(result.error));
    }
    if (result.schema) {
        // If schema has a release callback (Arrow), call it.
        // Otherwise free the heap string (bootstrap phase).
        std::free(const_cast<char*>(
            reinterpret_cast<const char*>(result.schema)));
    }
    // TODO: Properly free Arrow batches via release callbacks.
    // Bootstrap phase cleanup handled by Rust side.
}

} // extern "C"
