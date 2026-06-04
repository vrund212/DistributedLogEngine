cmake_minimum_required(VERSION 3.10)
project(DistributedLogEngine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(DistributedLogEngineCore
    src/FileReader.cpp
    src/LogParser.cpp
    src/Metrics.cpp
    src/ThreadPool.cpp
    src/Benchmark.cpp
    src/JsonUtils.cpp
    src/CliOptions.cpp
)

target_include_directories(DistributedLogEngineCore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_executable(DistributedLogEngine
    src/main.cpp
)

target_link_libraries(DistributedLogEngine PRIVATE DistributedLogEngineCore)

if (MSVC)
    target_compile_options(DistributedLogEngineCore PRIVATE /W4 /permissive-)
    target_compile_options(DistributedLogEngine PRIVATE /W4 /permissive-)
else()
    target_compile_options(DistributedLogEngineCore PRIVATE -Wall -Wextra -pedantic)
    target_compile_options(DistributedLogEngine PRIVATE -Wall -Wextra -pedantic)
endif()

if (CMAKE_COMPILER_IS_GNUCXX AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9)
    target_link_libraries(DistributedLogEngineCore PUBLIC stdc++fs)
endif()

enable_testing()

add_executable(DistributedLogEngineTests
    tests/unit_tests.cpp
)

target_link_libraries(DistributedLogEngineTests PRIVATE DistributedLogEngineCore)

if (MSVC)
    target_compile_options(DistributedLogEngineTests PRIVATE /W4 /permissive-)
else()
    target_compile_options(DistributedLogEngineTests PRIVATE -Wall -Wextra -pedantic)
endif()

add_test(NAME DistributedLogEngineTests COMMAND DistributedLogEngineTests)
set_tests_properties(DistributedLogEngineTests PROPERTIES
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)
