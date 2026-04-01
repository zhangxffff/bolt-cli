CONAN_OUTPUT    ?= _build
CMAKE_PRESET   ?= conan-release
CARGO_MANIFEST  = rust/Cargo.toml

.PHONY: build clean test

build:
	conan install . --build=missing --output-folder=$(CONAN_OUTPUT) -o *:shared=False
	cmake --preset $(CMAKE_PRESET)
	cmake --build --preset $(CMAKE_PRESET) --target bolt_runtime_ffi
	BOLT_FFI_LIB_DIR=$(CONAN_OUTPUT)/cpp/ffi \
	BOLT_CONAN_LIB_DIR=$(CONAN_OUTPUT) \
	cargo build --manifest-path $(CARGO_MANIFEST) --release

test:
	cargo test --manifest-path $(CARGO_MANIFEST) --workspace

clean:
	rm -rf $(CONAN_OUTPUT) rust/target
