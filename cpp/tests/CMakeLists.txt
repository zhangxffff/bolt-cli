add_executable(bolt_cli_test CliRunnerTest.cpp)
target_link_libraries(bolt_cli_test PRIVATE bolt_cli_base GTest::gtest_main)

add_test(
  NAME bolt_cli_test
  COMMAND bolt_cli_test
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

