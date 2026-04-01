use std::env;

fn main() {
    // Link the C++ FFI static library built by CMake.
    let ffi_lib_dir =
        env::var("BOLT_FFI_LIB_DIR").unwrap_or_else(|_| "../_build/cpp/ffi".to_string());
    println!("cargo:rustc-link-search=native={ffi_lib_dir}");
    println!("cargo:rustc-link-lib=static=bolt_runtime_ffi");

    // Link Conan-provided Bolt engine and transitive dependencies.
    if let Ok(conan_lib_dir) = env::var("BOLT_CONAN_LIB_DIR") {
        println!("cargo:rustc-link-search=native={conan_lib_dir}");
    }

    // C++ standard library.
    println!("cargo:rustc-link-lib=stdc++");

    // Re-run if the C++ library changes.
    println!("cargo:rerun-if-env-changed=BOLT_FFI_LIB_DIR");
    println!("cargo:rerun-if-env-changed=BOLT_CONAN_LIB_DIR");
}
