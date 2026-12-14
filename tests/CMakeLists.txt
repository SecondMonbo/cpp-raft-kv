include(FetchContent)

set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.14.0
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(googletest)

add_executable(codec_test codec_test.cpp)
target_compile_options(codec_test PRIVATE -Wall -Wextra)
target_link_libraries(codec_test PRIVATE raftkv_core GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(codec_test)
