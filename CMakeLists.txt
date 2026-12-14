cmake_minimum_required(VERSION 3.16)
project(split LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Core logic, kept free of I/O so it can be tested directly.
add_library(split_core
    src/ledger.cpp
    src/money.cpp
    src/settle.cpp
)
target_include_directories(split_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

if(MSVC)
    target_compile_options(split_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(split_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(split src/main.cpp)
target_link_libraries(split PRIVATE split_core)

enable_testing()

add_executable(split_tests tests/test_split.cpp)
target_link_libraries(split_tests PRIVATE split_core)
if(MSVC)
    target_compile_options(split_tests PRIVATE /W4 /permissive-)
else()
    target_compile_options(split_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME unit COMMAND split_tests)
add_test(NAME cli_flatmates
         COMMAND split ${CMAKE_CURRENT_SOURCE_DIR}/examples/flatmates.txt)
add_test(NAME cli_trip
         COMMAND split ${CMAKE_CURRENT_SOURCE_DIR}/examples/trip.txt)
