add_library(
  bolt_cli_base
  STATIC
  cli/CliRunner.cpp
  cli/HelperClient.cpp
  cli/HelperResponse.cpp
  runtime/BoltRuntime.cpp
  substrait_rewrite/PlanRewriter.cpp
  substrait_compat/Diagnostics.cpp
  substrait_compat/Validator.cpp
)
target_include_directories(
  bolt_cli_base
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
         ${CMAKE_CURRENT_SOURCE_DIR}/cli
)
target_link_libraries(
  bolt_cli_base
  PUBLIC bolt::bolt_engine
         gflags::gflags
)

add_executable(bolt_cli cli/Main.cpp)
target_link_libraries(bolt_cli PRIVATE bolt_cli_base)
target_compile_definitions(
  bolt_cli
  PRIVATE BOLT_CLI_BUILD_HELPER_PATH="${BOLT_CLI_RUST_HELPER_OUTPUT}"
)
set_target_properties(bolt_cli PROPERTIES OUTPUT_NAME "bolt-cli")
add_dependencies(bolt_cli bolt_datafusion_frontend_build)

if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
