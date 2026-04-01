use std::ffi::{CStr, CString};
use std::sync::Once;

/// Table binding passed across FFI to the Bolt engine.
#[derive(Debug, Clone)]
pub struct TableBinding {
    pub name: String,
    pub path: String,
}

/// Result of executing a Substrait plan via the Bolt engine.
#[derive(Debug)]
pub struct ExecutionResult {
    pub schema: String,
    pub rows: Vec<String>,
    // TODO: Replace with Arrow RecordBatch once Arrow C Data Interface export
    // is implemented in the C++ FFI layer.
    // pub batches: Vec<arrow::record_batch::RecordBatch>,
}

/// Error from the Bolt runtime FFI layer.
#[derive(Debug)]
pub struct BoltError(pub String);

impl std::fmt::Display for BoltError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "{}", self.0)
    }
}

impl std::error::Error for BoltError {}

// --- FFI declarations ---

#[repr(C)]
struct FfiBoltTableBinding {
    name: *const std::ffi::c_char,
    path: *const std::ffi::c_char,
}

#[repr(C)]
struct FfiBoltExecutionResult {
    schema: *const std::ffi::c_char,
    batches: *mut *mut std::ffi::c_void,
    batch_count: usize,
    error: *const std::ffi::c_char,
}

extern "C" {
    fn bolt_runtime_init();
    fn bolt_execute_plan(
        plan_bytes: *const u8,
        plan_len: usize,
        tables: *const FfiBoltTableBinding,
        table_count: usize,
    ) -> FfiBoltExecutionResult;
    fn bolt_result_free(result: FfiBoltExecutionResult);
}

static INIT: Once = Once::new();

/// Initialize the Bolt runtime. Safe to call multiple times.
pub fn init() {
    INIT.call_once(|| unsafe {
        bolt_runtime_init();
    });
}

/// Execute a Substrait plan with the given table bindings.
///
/// The plan_bytes should be a serialized protobuf `substrait.Plan`.
pub fn execute_plan(
    plan_bytes: &[u8],
    tables: &[TableBinding],
) -> Result<ExecutionResult, BoltError> {
    init();

    // Convert table bindings to FFI structs.
    let c_names: Vec<CString> = tables
        .iter()
        .map(|t| CString::new(t.name.as_str()).unwrap())
        .collect();
    let c_paths: Vec<CString> = tables
        .iter()
        .map(|t| CString::new(t.path.as_str()).unwrap())
        .collect();
    let ffi_tables: Vec<FfiBoltTableBinding> = c_names
        .iter()
        .zip(c_paths.iter())
        .map(|(name, path)| FfiBoltTableBinding {
            name: name.as_ptr(),
            path: path.as_ptr(),
        })
        .collect();

    let result = unsafe {
        bolt_execute_plan(
            plan_bytes.as_ptr(),
            plan_bytes.len(),
            ffi_tables.as_ptr(),
            ffi_tables.len(),
        )
    };

    // Check for error.
    if !result.error.is_null() {
        let error_msg = unsafe { CStr::from_ptr(result.error) }
            .to_string_lossy()
            .into_owned();
        unsafe { bolt_result_free(result) };
        return Err(BoltError(error_msg));
    }

    // Extract schema.
    let schema = if result.schema.is_null() {
        String::new()
    } else {
        unsafe { CStr::from_ptr(result.schema) }
            .to_string_lossy()
            .into_owned()
    };

    // Extract rows (bootstrap phase: rows stored as char* in batches pointer).
    let mut rows = Vec::with_capacity(result.batch_count);
    for i in 0..result.batch_count {
        let row_ptr = unsafe { *result.batches.add(i) } as *const std::ffi::c_char;
        if !row_ptr.is_null() {
            let row = unsafe { CStr::from_ptr(row_ptr) }
                .to_string_lossy()
                .into_owned();
            rows.push(row);
        }
    }

    unsafe { bolt_result_free(result) };

    Ok(ExecutionResult { schema, rows })
}
