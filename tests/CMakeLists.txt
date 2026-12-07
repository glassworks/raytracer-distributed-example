include(FetchContent)

# Catch2 is downloaded and built automatically on first configure.
FetchContent_Declare(
  Catch2
  GIT_REPOSITORY https://github.com/catchorg/Catch2.git
  GIT_TAG        v3.8.1
  GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(Catch2)

# Add new test files to this list as you write them.
add_executable(farm_tests
  farm/test_tiles.cpp
  farm/test_task_queue.cpp
  farm/test_farm.cpp
  image/test_image.cpp
  protocol/test_messages.cpp
)
target_link_libraries(farm_tests PRIVATE farm_core farm_warnings Catch2::Catch2WithMain)

# Registers each TEST_CASE with CTest individually.
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)
catch_discover_tests(farm_tests)
