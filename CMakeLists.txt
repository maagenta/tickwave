cmake_minimum_required(VERSION 3.16)
project(tickwave LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(tickwave STATIC src/ClickLibrary.cpp src/FitLength.cpp src/Metronome.cpp src/Pattern.cpp
    src/PitchShift.cpp)
target_include_directories(tickwave PUBLIC include)
# Signalsmith Stretch: header-only, copied as is (third_party/signalsmith/README.md). SYSTEM, so
# tickwave's strict warnings do not apply to code that is not ours. PitchShift.cpp and FitLength.cpp
# use it.
target_include_directories(tickwave SYSTEM PRIVATE third_party/signalsmith)
target_compile_options(tickwave PRIVATE -Wall -Wextra -Wpedantic)

# stb_vorbis: Ogg Vorbis decoder, copied as is (third_party/stb_vorbis/README.md).
# Built apart so tickwave's strict warnings do not apply to code that is not ours.
add_library(stb_vorbis STATIC third_party/stb_vorbis/stb_vorbis.c)
target_include_directories(stb_vorbis SYSTEM INTERFACE third_party/stb_vorbis)
target_compile_definitions(stb_vorbis PUBLIC
    STB_VORBIS_NO_STDIO               # reads from memory only
    STB_VORBIS_NO_PUSHDATA_API        # decodes whole files only
    STB_VORBIS_NO_INTEGER_CONVERSION) # float output only
target_compile_options(stb_vorbis PRIVATE -w)
if(NOT APPLE AND NOT WIN32)
    target_link_libraries(stb_vorbis PRIVATE m)
endif()

# tickwave_ogg: optional. Turns an Ogg Vorbis file into mono floats; Metronome does not need it.
add_library(tickwave_ogg STATIC src/OggDecoder.cpp)
target_include_directories(tickwave_ogg PUBLIC include)
target_link_libraries(tickwave_ogg PRIVATE stb_vorbis)
target_compile_options(tickwave_ogg PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()
add_executable(tickwave_tests tests/ClickLibraryTest.cpp)
target_link_libraries(tickwave_tests PRIVATE tickwave)
add_test(NAME click_library COMMAND tickwave_tests)

add_executable(tickwave_pitch_tests tests/PitchShiftTest.cpp)
target_link_libraries(tickwave_pitch_tests PRIVATE tickwave)
add_test(NAME pitch_shift COMMAND tickwave_pitch_tests)

# The marks and the timer (ADR-0021), Mute bars/beats (ADR-0025) and presets inside one run
# (ADR-0020). The marks test reads them from a second thread.
find_package(Threads REQUIRED)

add_executable(tickwave_marks_tests tests/MarksTest.cpp)
target_link_libraries(tickwave_marks_tests PRIVATE tickwave Threads::Threads)
target_compile_options(tickwave_marks_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME marks COMMAND tickwave_marks_tests)

add_executable(tickwave_mute_tests tests/MuteTest.cpp)
target_link_libraries(tickwave_mute_tests PRIVATE tickwave)
target_compile_options(tickwave_mute_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME mute COMMAND tickwave_mute_tests)

add_executable(tickwave_preset_tests tests/PresetTest.cpp)
target_link_libraries(tickwave_preset_tests PRIVATE tickwave)
target_compile_options(tickwave_preset_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME preset COMMAND tickwave_preset_tests)

# One channel and each sound in several lengths (ADR-0037).
add_executable(tickwave_one_channel_tests tests/OneChannelTest.cpp)
target_link_libraries(tickwave_one_channel_tests PRIVATE tickwave)
target_compile_options(tickwave_one_channel_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME one_channel COMMAND tickwave_one_channel_tests)

add_executable(tickwave_ogg_tests tests/OggDecoderTest.cpp)
target_link_libraries(tickwave_ogg_tests PRIVATE tickwave_ogg)
target_compile_definitions(tickwave_ogg_tests PRIVATE
    TICKWAVE_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
add_test(NAME ogg_decoder COMMAND tickwave_ogg_tests)
