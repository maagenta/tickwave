cmake_minimum_required(VERSION 3.16)
project(tickwave LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# A sanitizer for every target, to run the tests under it: thread (the tests that call from two
# threads, TESTING §3), address or undefined. Off by default.
set(TICKWAVE_SANITIZE "" CACHE STRING "Sanitizer to build with: thread, address, undefined, or empty")
if(TICKWAVE_SANITIZE)
    add_compile_options(-fsanitize=${TICKWAVE_SANITIZE} -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=${TICKWAVE_SANITIZE})
endif()

add_library(tickwave STATIC src/ClickLibrary.cpp src/FitLength.cpp src/Metronome.cpp src/Pattern.cpp
    src/PitchShift.cpp src/Resample.cpp src/SoundSet.cpp)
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

# tickwave_sync: optional. Where the music is at a frame, from the marks (ADR-0045). It makes no
# sound and needs nothing of the engine but its headers, so it builds alone: a web page loads it
# as a small WebAssembly module, without the engine.
add_library(tickwave_sync STATIC src/Sync.cpp)
target_include_directories(tickwave_sync PUBLIC include)
target_compile_options(tickwave_sync PRIVATE -Wall -Wextra -Wpedantic)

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

# The sound: SoundSet, setSound() and its preparation (ADR-0028 to ADR-0031).
add_executable(tickwave_sound_tests tests/SoundTest.cpp)
target_link_libraries(tickwave_sound_tests PRIVATE tickwave Threads::Threads)
target_compile_options(tickwave_sound_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME sound COMMAND tickwave_sound_tests)

# The master volume, the mixer and the limiter (ENGINE §5).
add_executable(tickwave_mix_tests tests/MixTest.cpp)
target_link_libraries(tickwave_mix_tests PRIVATE tickwave)
target_compile_options(tickwave_mix_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME mix COMMAND tickwave_mix_tests)

# Previews, only while stopped (ADR-0023).
add_executable(tickwave_preview_tests tests/PreviewTest.cpp)
target_link_libraries(tickwave_preview_tests PRIVATE tickwave Threads::Threads)
target_compile_options(tickwave_preview_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME preview COMMAND tickwave_preview_tests)

# The prepared sound kept between launches (ADR-0038).
add_executable(tickwave_saved_sound_tests tests/SavedSoundTest.cpp)
target_link_libraries(tickwave_saved_sound_tests PRIVATE tickwave)
target_compile_options(tickwave_saved_sound_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME saved_sound COMMAND tickwave_saved_sound_tests)

# The speed trainer's step, setTempoAt (ADR-0022).
add_executable(tickwave_tempo_step_tests tests/TempoStepTest.cpp)
target_link_libraries(tickwave_tempo_step_tests PRIVATE tickwave)
target_compile_options(tickwave_tempo_step_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME tempo_step COMMAND tickwave_tempo_step_tests)

# 10 000 blocks with everything that can change while render() runs, and no allocation (R2).
add_executable(tickwave_allocation_tests tests/AllocationTest.cpp)
target_link_libraries(tickwave_allocation_tests PRIVATE tickwave)
target_compile_options(tickwave_allocation_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME allocation COMMAND tickwave_allocation_tests)

# The timing arithmetic and every click on its frame (ENGINE §4, ADR-0044, NF-1).
add_executable(tickwave_timing_tests tests/TimingTest.cpp)
target_link_libraries(tickwave_timing_tests PRIVATE tickwave)
target_compile_options(tickwave_timing_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME timing COMMAND tickwave_timing_tests)

# tickwave_sync alone: marks written by hand. It links tickwave_sync and Pattern.cpp, for
# Pattern::parse, and not the engine, which proves the library builds without it.
add_executable(tickwave_sync_alone_tests tests/SyncAloneTest.cpp src/Pattern.cpp)
target_link_libraries(tickwave_sync_alone_tests PRIVATE tickwave_sync)
target_compile_options(tickwave_sync_alone_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME sync_alone COMMAND tickwave_sync_alone_tests)

# Where the music is at a frame, checked against the clicks tickwave renders (ADR-0045).
add_executable(tickwave_sync_tests tests/SyncTest.cpp)
target_link_libraries(tickwave_sync_tests PRIVATE tickwave_sync tickwave)
target_compile_options(tickwave_sync_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME sync COMMAND tickwave_sync_tests)

add_executable(tickwave_ogg_tests tests/OggDecoderTest.cpp)
target_link_libraries(tickwave_ogg_tests PRIVATE tickwave_ogg)
target_compile_definitions(tickwave_ogg_tests PRIVATE
    TICKWAVE_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
add_test(NAME ogg_decoder COMMAND tickwave_ogg_tests)
