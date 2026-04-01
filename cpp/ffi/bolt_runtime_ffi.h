// bolt_runtime_ffi.h — C-ABI interface for Bolt engine execution.
//
// Rust calls these functions to execute Substrait plans via the Bolt engine.
// Results are returned as Arrow C Data Interface structs for zero-copy
// cross-language data exchange.

#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Arrow C Data Interface structs.
// Defined inline to avoid requiring arrow headers on the Rust side.

struct ArrowSchema {
    const char* format;
    const char* name;
    const char* metadata;
    int64_t flags;
    int64_t n_children;
    struct ArrowSchema** children;
    struct ArrowSchema* dictionary;
    void (*release)(struct ArrowSchema*);
    void* private_data;
};

struct ArrowArray {
    int64_t length;
    int64_t null_count;
    int64_t offset;
    int64_t n_buffers;
    int64_t n_children;
    const void** buffers;
    struct ArrowArray** children;
    struct ArrowArray* dictionary;
    void (*release)(struct ArrowArray*);
    void* private_data;
};

struct BoltTableBinding {
    const char* name;
    const char* path;
};

struct BoltExecutionResult {
    struct ArrowSchema* schema;
    struct ArrowArray** batches;
    size_t batch_count;
    const char* error; // NULL on success, heap-allocated message on failure.
};

// Initialize the Bolt runtime. Must be called once before any execute calls.
void bolt_runtime_init(void);

// Execute a Substrait plan and return Arrow record batches.
//
// plan_bytes: serialized protobuf Substrait Plan.
// plan_len:   byte length of plan_bytes.
// tables:     array of table name/path bindings.
// table_count: length of tables array.
//
// On success: schema and batches are populated, error is NULL.
// On failure: error is a heap-allocated message, schema/batches are NULL.
//
// Caller must call bolt_result_free() on the returned result.
struct BoltExecutionResult bolt_execute_plan(
    const uint8_t* plan_bytes,
    size_t plan_len,
    const struct BoltTableBinding* tables,
    size_t table_count);

// Free a BoltExecutionResult returned by bolt_execute_plan.
void bolt_result_free(struct BoltExecutionResult result);

#ifdef __cplusplus
}
#endif
