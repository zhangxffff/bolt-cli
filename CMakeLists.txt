cmake_minimum_required(VERSION 3.26)
project(bolt-cli-ffi LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(bolt REQUIRED)

add_subdirectory(cpp/ffi)
