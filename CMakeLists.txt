cmake_minimum_required(VERSION 3.24)
project(tetris_game LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(FetchContent)
include(CTest)

add_library(tetris_warnings INTERFACE)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(tetris_warnings INTERFACE -Wall -Wextra -Wpedantic -Werror)
endif()

add_subdirectory(engine)
add_subdirectory(frontends/sfml)
add_subdirectory(frontends/terminal)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
