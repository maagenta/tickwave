cmake_minimum_required(VERSION 3.16)
project(tickwave LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(tickwave STATIC src/ClickLibrary.cpp src/Metronome.cpp src/Pattern.cpp)
target_include_directories(tickwave PUBLIC include)
target_compile_options(tickwave PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()
add_executable(tickwave_tests tests/ClickLibraryTest.cpp)
target_link_libraries(tickwave_tests PRIVATE tickwave)
add_test(NAME click_library COMMAND tickwave_tests)
