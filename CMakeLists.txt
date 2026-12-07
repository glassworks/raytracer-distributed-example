cmake_minimum_required(VERSION 3.25)
project(farm_example VERSION 0.1.0 LANGUAGES CXX)

include(FetchContent)

# LodePNG reads and writes the images. Downloaded on first configure, and
# pinned to a commit because it has no releases.
FetchContent_Declare(
  lodepng
  GIT_REPOSITORY https://github.com/lvandeve/lodepng.git
  GIT_TAG        7b2893e35891c0c85bee5595caafaf3c2044b409
)
FetchContent_MakeAvailable(lodepng)
add_library(lodepng STATIC ${lodepng_SOURCE_DIR}/lodepng.cpp)
target_include_directories(lodepng PUBLIC ${lodepng_SOURCE_DIR})

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # for clangd / IDE tooling

# A thread per connected worker, in the controller.
find_package(Threads REQUIRED)

# Warnings: one place, applied to our own targets only.
add_library(farm_warnings INTERFACE)
target_compile_options(farm_warnings INTERFACE -Wall -Wextra -Wpedantic)

# All real code lives in a library so that tests and the app share it.
add_library(farm_core
    src/image/image.cpp
    src/farm/tiles.cpp
    src/farm/task_queue.cpp
    src/protocol/messages.cpp
    src/net/connection.cpp
    src/console/console.cpp
    src/controller/controller.cpp
    src/worker/worker.cpp
)
target_include_directories(farm_core PUBLIC src)
target_link_libraries(farm_core PRIVATE farm_warnings lodepng PUBLIC Threads::Threads)

add_executable(farm src/main.cpp)
target_link_libraries(farm PRIVATE farm_core farm_warnings)

# Tests
option(FARM_BUILD_TESTS "Build the unit tests" ON)
if(FARM_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
