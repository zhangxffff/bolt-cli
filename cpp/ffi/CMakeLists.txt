add_library(bolt_runtime_ffi STATIC bolt_runtime_ffi.cpp)

target_include_directories(bolt_runtime_ffi PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(bolt_runtime_ffi PUBLIC bolt::bolt_engine)
