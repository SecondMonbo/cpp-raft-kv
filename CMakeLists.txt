cmake_minimum_required(VERSION 3.20)
project(cpp_raft_kv LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE) 
   set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
endif()

# 第三方依赖 
include(FetchContent)

set(CRC32C_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(CRC32C_BUILD_BENCHMARKS OFF CACHE BOOL "" FORCE)
set(CRC32C_USE_GLOG OFF CACHE BOOL "" FORCE)
set(CRC32C_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    crc32c
    GIT_REPOSITORY https://github.com/google/crc32c.git
    GIT_TAG        1.1.2
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(crc32c)

# 本项目
add_library(raftkv_core src/Codec.cpp)
target_include_directories(raftkv_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(raftkv_core PRIVATE -Wall -Wextra)
target_link_libraries(raftkv_core PUBLIC crc32c)

add_executable(raftkv src/main.cpp)
target_compile_options(raftkv PRIVATE -Wall -Wextra)
target_link_libraries(raftkv PRIVATE raftkv_core)

enable_testing()
add_subdirectory(tests)
